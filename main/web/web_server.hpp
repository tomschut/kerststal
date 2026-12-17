#ifndef WEB_SERVER_HPP
#define WEB_SERVER_HPP
#include "../scenes/scene_handler.hpp"
#include <esp_app_desc.h>
#include <esp_http_server.h>
#include <esp_ota_ops.h>
#include <algorithm>
#include <esp_log.h>
#include <esp_system.h>
#include <sstream>
#include <string>

class WebServer {
public:
    explicit WebServer(SceneHandler* handler)
        : handler_(handler)
        , server_(nullptr)
    {
    }

    void start()
    {
        httpd_config_t config = HTTPD_DEFAULT_CONFIG();
        config.max_uri_handlers = 28; // default 8 is too few with the test pages
        // Phones keep idle keep-alive sockets open; without purging, the few sockets run out and
        // the pages hang until a reset. Drop the oldest socket instead.
        config.lru_purge_enable = true;
        config.max_open_sockets = 5; // LWIP has 10: 3 go to httpd itself, 1 to MQTT (off in test mode)
        config.stack_size = 8192; // default 4096 is tight for the stringstream handlers
        config.recv_wait_timeout = 3;
        config.send_wait_timeout = 3;
        if (httpd_start(&server_, &config) == ESP_OK) {
            register_uri("/", HTTP_GET, &WebServer::index_handler);
            register_uri("/play", HTTP_POST, &WebServer::play_handler);
            register_uri("/stop", HTTP_POST, &WebServer::stop_handler);
            register_uri("/playcounts", HTTP_GET, &WebServer::playcounts_handler);
            register_uri("/playcounts/reset", HTTP_POST, &WebServer::playcounts_reset_handler);
            register_uri("/status", HTTP_GET, &WebServer::status_handler);
            register_uri("/settings", HTTP_GET, &WebServer::settings_get_handler);
            register_uri("/settings", HTTP_POST, &WebServer::settings_post_handler);
            register_uri("/test", HTTP_GET, &WebServer::test_page_handler);
            register_uri("/test/mode", HTTP_POST, &WebServer::test_mode_handler);
            register_uri("/test/state", HTTP_GET, &WebServer::test_state_handler);
            register_uri("/test/speed", HTTP_POST, &WebServer::test_speed_handler);
            register_uri("/test/pulse", HTTP_POST, &WebServer::test_pulse_handler);
            register_uri("/test/zero", HTTP_POST, &WebServer::test_zero_handler);
            register_uri("/test/tt", HTTP_POST, &WebServer::test_tt_handler);
            register_uri("/test/angel/pulse", HTTP_POST, &WebServer::angel_pulse_handler);
            register_uri("/test/angel/limit", HTTP_POST, &WebServer::angel_limit_handler);
            register_uri("/test/angel/move", HTTP_POST, &WebServer::angel_move_handler);
            register_uri("/test/angel/bob", HTTP_POST, &WebServer::angel_bob_handler);
            register_uri("/test/angel/hold", HTTP_POST, &WebServer::angel_hold_handler);
            register_uri("/test/leds", HTTP_GET, &WebServer::leds_page_handler);
            register_uri("/test/leds/info", HTTP_GET, &WebServer::leds_info_handler);
            register_uri("/test/leds/set", HTTP_POST, &WebServer::leds_set_handler);
            register_uri("/test/leds/off", HTTP_POST, &WebServer::leds_off_handler);
            register_uri("/ota", HTTP_GET, &WebServer::ota_info_handler);
            register_uri("/ota", HTTP_POST, &WebServer::ota_upload_handler);
            ESP_LOGI("webserver", "Webserver started");
        }
    }

private:
    SceneHandler* handler_;
    httpd_handle_t server_;

    static esp_err_t play_handler(httpd_req_t* req)
    {
        auto* self = static_cast<WebServer*>(req->user_ctx);
        char query[32];
        int scene = -1;
        if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK) {
            char param[8];
            if (httpd_query_key_value(query, "scene", param, sizeof(param)) == ESP_OK) {
                scene = atoi(param);
            }
        }
        if (scene >= 0 && scene < self->handler_->nScenes()) {
            self->handler_->playScene(scene, false); // API start: not counted
            httpd_resp_sendstr(req, "OK");
        } else {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid scene");
        }
        return ESP_OK;
    }

    static esp_err_t stop_handler(httpd_req_t* req)
    {
        auto* self = static_cast<WebServer*>(req->user_ctx);
        self->handler_->stopScene();
        httpd_resp_sendstr(req, "Stopped");
        return ESP_OK;
    }

    static esp_err_t playcounts_handler(httpd_req_t* req)
    {
        auto* self = static_cast<WebServer*>(req->user_ctx);
        std::stringstream ss;
        ss << "[";
        for (int i = 0; i < self->handler_->nScenes(); ++i) {
            if (i > 0)
                ss << ",";
            ss << self->handler_->getPlayCount(i);
        }
        ss << "]";
        std::string json = ss.str();
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, json.c_str(), json.length());
        return ESP_OK;
    }

    // POST /playcounts/reset: all play counts back to 0 (also in NVS)
    static esp_err_t playcounts_reset_handler(httpd_req_t* req)
    {
        auto* self = static_cast<WebServer*>(req->user_ctx);
        self->handler_->resetPlayCounts();
        httpd_resp_sendstr(req, "OK");
        return ESP_OK;
    }

    // GET /settings -> {"saveCounts":true,"volume":25,"maxVolume":30}
    static esp_err_t settings_get_handler(httpd_req_t* req)
    {
        auto* self = static_cast<WebServer*>(req->user_ctx);
        std::ostringstream o;
        o << "{\"saveCounts\":" << (self->handler_->isSavingCounts() ? "true" : "false")
          << ",\"volume\":" << Scene::getMasterVolume() << ",\"maxVolume\":" << Scene::MAX_VOLUME << "}";
        httpd_resp_set_type(req, "application/json");
        httpd_resp_sendstr(req, o.str().c_str());
        return ESP_OK;
    }

    // POST /settings?saveCounts=0|1 and/or ?volume=0..30 (both kept in NVS)
    static esp_err_t settings_post_handler(httpd_req_t* req)
    {
        auto* self = static_cast<WebServer*>(req->user_ctx);
        int on = -1, vol = -1;
        bool hasCounts = query_int(req, "saveCounts", on);
        bool hasVol = query_int(req, "volume", vol);
        if ((!hasCounts && !hasVol) || (hasCounts && on != 0 && on != 1) || (hasVol && (vol < 0 || vol > Scene::MAX_VOLUME))) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "saveCounts must be 0 or 1, volume 0..30");
            return ESP_OK;
        }
        if (hasCounts)
            self->handler_->setSavingCounts(on == 1);
        if (hasVol) {
            Scene::setMasterVolume(vol);
            self->handler_->publishState();
        }
        httpd_resp_sendstr(req, "OK");
        return ESP_OK;
    }

    static esp_err_t status_handler(httpd_req_t* req)
    {
        auto* self = static_cast<WebServer*>(req->user_ctx);
        std::stringstream ss;
        ss << "{";
        ss << "\"playing\":" << (self->handler_->isScenePlaying() ? "true" : "false") << ",";
        ss << "\"currentScene\":"
           << (self->handler_->isScenePlaying() ? std::to_string(self->handler_->getCurrentScene()) : "-1");
        ss << "}";
        std::string json = ss.str();
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, json.c_str(), json.length());
        return ESP_OK;
    }

    // --- Test mode: drive servos by hand and set their zero points ---

    // Reads integer query parameter `key`; false if missing
    static bool query_int(httpd_req_t* req, const char* key, int& out)
    {
        char query[64];
        char param[12];
        if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK)
            return false;
        if (httpd_query_key_value(query, key, param, sizeof(param)) != ESP_OK)
            return false;
        out = atoi(param);
        return true;
    }

    // Checks test mode is on and `m` is a valid motor index; sends the error itself
    static bool test_motor_arg(WebServer* self, httpd_req_t* req, int& m)
    {
        if (!self->handler_->isTestMode()) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Test mode is off");
            return false;
        }
        if (!query_int(req, "m", m) || m < 0 || m >= Motors::count()) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid motor");
            return false;
        }
        return true;
    }

    static esp_err_t test_page_handler(httpd_req_t* req)
    {
        httpd_resp_set_type(req, "text/html");
        httpd_resp_send(req, test_html, HTTPD_RESP_USE_STRLEN);
        return ESP_OK;
    }

    static esp_err_t test_mode_handler(httpd_req_t* req)
    {
        auto* self = static_cast<WebServer*>(req->user_ctx);
        int on = 0;
        query_int(req, "on", on);
        // Switching waits for a playing scene to fade out (up to 10 s) and stops MQTT: never do that
        // in the web server task, it blocks every other request. The page polls /test/state.
        static volatile bool switching = false;
        if (switching) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Already switching");
            return ESP_OK;
        }
        switching = true;
        struct Arg { SceneHandler* h; bool on; };
        auto* arg = new Arg { self->handler_, on != 0 };
        if (xTaskCreate(
                [](void* p) {
                    auto* a = static_cast<Arg*>(p);
                    a->h->setTestMode(a->on);
                    delete a;
                    switching = false;
                    vTaskDelete(nullptr);
                },
                "test_mode_switch", 4096, arg, 5, nullptr)
            != pdPASS) {
            delete arg;
            switching = false;
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "No memory");
            return ESP_OK;
        }
        httpd_resp_sendstr(req, "OK");
        return ESP_OK;
    }

    static esp_err_t test_state_handler(httpd_req_t* req)
    {
        auto* self = static_cast<WebServer*>(req->user_ctx);
        Motors& motors = self->handler_->getMotors();
        std::stringstream ss;
        ss << "{\"testMode\":" << (self->handler_->isTestMode() ? "true" : "false")
           << ",\"reset\":" << (int)esp_reset_reason() << ",\"uptime\":" << (long)(esp_log_timestamp() / 1000)
           << ",\"motors\":[";
        for (int i = 0; i < Motors::count(); ++i) {
            if (i > 0)
                ss << ",";
            ss << "{\"zero\":" << motors.getMotor(i).getStopUs() << ",\"speed\":" << motors.getMotor(i).getSpeed()
               << "}";
        }
        auto servoJson = [&](AngelServo& a) {
            ss << "{\"bottom\":" << a.getBottomUs() << ",\"top\":" << a.getTopUs() << ",\"us\":" << a.getPulseUs()
               << ",\"pos\":" << (int)lroundf(a.getPosition()) << "}";
        };
        ss << "],\"tt\":" << motors.getTtMotor().getSpeed() << ",\"angel\":";
        servoJson(motors.getAngel());
        ss << ",\"arms\":[";
        for (int i = 0; i < Motors::armCount(); ++i) {
            if (i > 0)
                ss << ",";
            servoJson(motors.getArm(i));
        }
        ss << "]}";
        std::string json = ss.str();
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, json.c_str(), json.length());
        return ESP_OK;
    }

    // POST /test/speed?m=0&speed=-100..100 (uses the zero point + speed mapping)
    static esp_err_t test_speed_handler(httpd_req_t* req)
    {
        auto* self = static_cast<WebServer*>(req->user_ctx);
        int m, speed = 0;
        if (!test_motor_arg(self, req, m))
            return ESP_OK;
        query_int(req, "speed", speed);
        self->handler_->getMotors().getMotor(m).setSpeed(speed);
        httpd_resp_sendstr(req, "OK");
        return ESP_OK;
    }

    // POST /test/pulse?m=0&us=1000..2000 (raw pulse, to find the zero point)
    static esp_err_t test_pulse_handler(httpd_req_t* req)
    {
        auto* self = static_cast<WebServer*>(req->user_ctx);
        int m, us = 0;
        if (!test_motor_arg(self, req, m))
            return ESP_OK;
        if (!query_int(req, "us", us) || us < 1000 || us > 2000) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "us must be 1000..2000");
            return ESP_OK;
        }
        self->handler_->getMotors().getMotor(m).setPulseUs(us);
        httpd_resp_sendstr(req, "OK");
        return ESP_OK;
    }

    // POST /test/zero?m=0&us=1520 (save as this motor's stop pulse, kept in NVS)
    static esp_err_t test_zero_handler(httpd_req_t* req)
    {
        auto* self = static_cast<WebServer*>(req->user_ctx);
        int m, us = 0;
        if (!test_motor_arg(self, req, m))
            return ESP_OK;
        if (!query_int(req, "us", us) || us < 1000 || us > 2000) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "us must be 1000..2000");
            return ESP_OK;
        }
        Motors& motors = self->handler_->getMotors();
        motors.saveZeroPoint(m, us);
        motors.getMotor(m).stop();
        ESP_LOGI("webserver", "Motor %d zero point set to %d us", m, us);
        httpd_resp_sendstr(req, "OK");
        return ESP_OK;
    }

    // POST /test/tt?speed=-100..100 (0 = coast) or /test/tt?brake=1
    static esp_err_t test_tt_handler(httpd_req_t* req)
    {
        auto* self = static_cast<WebServer*>(req->user_ctx);
        if (!self->handler_->isTestMode()) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Test mode is off");
            return ESP_OK;
        }
        DcMotor& tt = self->handler_->getMotors().getTtMotor();
        int brake = 0, speed = 0;
        if (query_int(req, "brake", brake) && brake) {
            tt.brake();
        } else {
            query_int(req, "speed", speed);
            tt.setSpeed(speed);
        }
        httpd_resp_sendstr(req, "OK");
        return ESP_OK;
    }

    // --- Angel (180° servo on a spool) ---

    // Test mode must be on; `s` picks the servo (0 = angel, default; 1 / 2 = grandma's left / right
    // arm). Sends the error itself.
    static AngelServo* test_angel(WebServer* self, httpd_req_t* req)
    {
        if (!self->handler_->isTestMode()) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Test mode is off");
            return nullptr;
        }
        int sv = 0;
        query_int(req, "s", sv);
        if (sv < 0 || sv >= Motors::positionalCount()) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid servo");
            return nullptr;
        }
        return &self->handler_->getMotors().getPositional(sv);
    }

    // Reads `us` in the angel's pulse range; sends the error itself
    static bool angel_us_arg(httpd_req_t* req, int& us)
    {
        if (!query_int(req, "us", us) || us < ANGEL_PULSE_MIN_US || us > ANGEL_PULSE_MAX_US) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "us must be 500..2500");
            return false;
        }
        return true;
    }

    // POST /test/angel/pulse?us=500..2500 (raw pulse, to find the ends)
    static esp_err_t angel_pulse_handler(httpd_req_t* req)
    {
        AngelServo* angel = test_angel(static_cast<WebServer*>(req->user_ctx), req);
        int us;
        if (!angel || !angel_us_arg(req, us))
            return ESP_OK;
        angel->setPulseUs(us);
        httpd_resp_sendstr(req, "OK");
        return ESP_OK;
    }

    // POST /test/angel/limit?end=0|1&us=.. (0 = bottom, 1 = top; kept in NVS)
    static esp_err_t angel_limit_handler(httpd_req_t* req)
    {
        AngelServo* angel = test_angel(static_cast<WebServer*>(req->user_ctx), req);
        int end = -1, us;
        if (!angel || !angel_us_arg(req, us))
            return ESP_OK;
        if (!query_int(req, "end", end) || (end != 0 && end != 1)) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "end must be 0 (bottom) or 1 (top)");
            return ESP_OK;
        }
        angel->saveLimit(end == 1, us);
        angel->setPulseUs(us); // stays put; position is recomputed against the new limits
        httpd_resp_sendstr(req, "OK");
        return ESP_OK;
    }

    // POST /test/angel/move?pos=0..100&ms=0 (ms 0 = default speed)
    static esp_err_t angel_move_handler(httpd_req_t* req)
    {
        AngelServo* angel = test_angel(static_cast<WebServer*>(req->user_ctx), req);
        int pos = 0, ms = 0;
        if (!angel)
            return ESP_OK;
        query_int(req, "pos", pos);
        query_int(req, "ms", ms);
        angel->moveTo(pos, ms > 0 ? ms : 0);
        httpd_resp_sendstr(req, "OK");
        return ESP_OK;
    }

    // POST /test/angel/bob?lo=0..100&hi=0..100&period=ms
    static esp_err_t angel_bob_handler(httpd_req_t* req)
    {
        AngelServo* angel = test_angel(static_cast<WebServer*>(req->user_ctx), req);
        int lo = 0, hi = 100, period = 3000;
        if (!angel)
            return ESP_OK;
        query_int(req, "lo", lo);
        query_int(req, "hi", hi);
        query_int(req, "period", period);
        angel->bob(lo, hi, period > 0 ? period : 3000);
        httpd_resp_sendstr(req, "OK");
        return ESP_OK;
    }

    // POST /test/angel/hold (stop where it is)
    static esp_err_t angel_hold_handler(httpd_req_t* req)
    {
        AngelServo* angel = test_angel(static_cast<WebServer*>(req->user_ctx), req);
        if (!angel)
            return ESP_OK;
        angel->hold();
        httpd_resp_sendstr(req, "OK");
        return ESP_OK;
    }

    // --- LED strip test ---

    static esp_err_t leds_page_handler(httpd_req_t* req)
    {
        httpd_resp_set_type(req, "text/html");
        httpd_resp_send(req, leds_html, HTTPD_RESP_USE_STRLEN);
        return ESP_OK;
    }

    // GET /test/leds/info -> {"testMode":..,"count":..}
    static esp_err_t leds_info_handler(httpd_req_t* req)
    {
        auto* self = static_cast<WebServer*>(req->user_ctx);
        std::string json = std::string("{\"testMode\":") + (self->handler_->isTestMode() ? "true" : "false")
            + ",\"count\":" + std::to_string(self->handler_->getStrip().numLEDs) + "}";
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, json.c_str(), json.length());
        return ESP_OK;
    }

    // POST /test/leds/set?from=0&to=238&r=..&g=..&b=..&br=0..255 (LEDs from..to lit, the rest off)
    static esp_err_t leds_set_handler(httpd_req_t* req)
    {
        auto* self = static_cast<WebServer*>(req->user_ctx);
        if (!self->handler_->isTestMode()) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Test mode is off");
            return ESP_OK;
        }
        Lights& strip = self->handler_->getStrip();
        int from = 0, to = strip.numLEDs - 1, r = 255, g = 255, b = 255, br = 255;
        query_int(req, "from", from);
        query_int(req, "to", to);
        query_int(req, "r", r);
        query_int(req, "g", g);
        query_int(req, "b", b);
        query_int(req, "br", br);
        from = std::max(0, std::min(from, strip.numLEDs - 1));
        to = std::max(from, std::min(to, strip.numLEDs - 1));
        auto color = std::make_tuple((uint8_t)std::clamp(r, 0, 255), (uint8_t)std::clamp(g, 0, 255),
            (uint8_t)std::clamp(b, 0, 255));
        const std::tuple<uint8_t, uint8_t, uint8_t> black { 0, 0, 0 };
        if (!self->handler_->lockStrip(500)) {
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "LED strip busy");
            return ESP_OK;
        }
        for (int i = 0; i < strip.numLEDs; ++i) {
            bool on = i >= from && i <= to;
            strip.setLed(i, on ? color : black, on ? br : 0, false);
        }
        strip.refresh();
        self->handler_->unlockStrip();
        httpd_resp_sendstr(req, "OK");
        return ESP_OK;
    }

    static esp_err_t leds_off_handler(httpd_req_t* req)
    {
        auto* self = static_cast<WebServer*>(req->user_ctx);
        if (!self->handler_->isTestMode()) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Test mode is off");
            return ESP_OK;
        }
        if (!self->handler_->lockStrip(500)) {
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "LED strip busy");
            return ESP_OK;
        }
        self->handler_->getStrip().turnOff();
        self->handler_->unlockStrip();
        httpd_resp_sendstr(req, "OK");
        return ESP_OK;
    }

    // --- OTA ---

    // Which firmware runs: slot and build time
    static esp_err_t ota_info_handler(httpd_req_t* req)
    {
        const esp_partition_t* running = esp_ota_get_running_partition();
        const esp_app_desc_t* app = esp_app_get_description();
        std::ostringstream o;
        o << "{\"partition\":\"" << (running ? running->label : "?") << "\",\"built\":\"" << app->date << " "
          << app->time << "\",\"version\":\"" << app->version << "\"}";
        httpd_resp_set_type(req, "application/json");
        httpd_resp_sendstr(req, o.str().c_str());
        return ESP_OK;
    }

    // Upload a firmware .bin as the raw request body: written to the other app slot, checked,
    // made the boot slot, then the ESP restarts into it
    static esp_err_t ota_upload_handler(httpd_req_t* req)
    {
        static const char* TAG = "OTA";
        auto* self = static_cast<WebServer*>(req->user_ctx);
        const esp_partition_t* target = esp_ota_get_next_update_partition(nullptr);
        if (!target) {
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "No OTA slot (old partition table: flash once over USB)");
            return ESP_FAIL;
        }
        if (req->content_len == 0 || req->content_len > target->size) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Empty or too large");
            return ESP_FAIL;
        }
        ESP_LOGW(TAG, "Receiving %u bytes into %s", (unsigned)req->content_len, target->label);
        self->handler_->stopScene();

        esp_ota_handle_t ota = 0;
        if (esp_ota_begin(target, OTA_WITH_SEQUENTIAL_WRITES, &ota) != ESP_OK) {
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "OTA begin failed");
            return ESP_FAIL;
        }
        char buf[2048];
        size_t left = req->content_len;
        int timeouts = 0;
        while (left > 0) {
            int r = httpd_req_recv(req, buf, std::min(left, sizeof(buf)));
            if (r == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 5)
                continue;
            if (r <= 0 || esp_ota_write(ota, buf, r) != ESP_OK) {
                esp_ota_abort(ota);
                ESP_LOGE(TAG, "Upload failed with %u bytes to go", (unsigned)left);
                httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Upload failed");
                return ESP_FAIL;
            }
            timeouts = 0;
            left -= r;
        }
        esp_err_t err = esp_ota_end(ota); // checks the image
        if (err == ESP_OK)
            err = esp_ota_set_boot_partition(target);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Image rejected: %s", esp_err_to_name(err));
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Not a valid firmware image");
            return ESP_FAIL;
        }
        ESP_LOGW(TAG, "Update written to %s, restarting", target->label);
        httpd_resp_sendstr(req, "OK, restarting");
        vTaskDelay(pdMS_TO_TICKS(500));
        esp_restart();
        return ESP_OK;
    }

    static esp_err_t index_handler(httpd_req_t* req)
    {
        httpd_resp_set_type(req, "text/html");
        httpd_resp_send(req, index_html, HTTPD_RESP_USE_STRLEN);
        return ESP_OK;
    }

    void register_uri(const char* uri, httpd_method_t method, esp_err_t (*handler)(httpd_req_t*))
    {
        httpd_uri_t config = {};
        config.uri = uri;
        config.method = method;
        config.handler = handler;
        config.user_ctx = this;
        httpd_register_uri_handler(server_, &config);
    }

    static constexpr const char* index_html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>Kerststal 2026</title>
  <style>
    body { font-family:sans-serif; background:#fffbe6; margin:0; text-align:center; }
    h1 { font-size:1.3em; margin:1em 0 0.5em 0; }
    button {
      width:90vw; max-width:340px; margin:0.7em auto; display:block;
      font-size:1.3em; padding:1.2em 0; border-radius:1em; border:none;
      background:#ffe082; color:#333; font-weight:bold;
    }
    #stopBtn { background:#ffb3b3; color:#900; }
    .vol { display:flex; align-items:center; justify-content:center; gap:0.8em; margin:1em auto 0.3em; font-size:1.2em; }
    .vol button { width:3em; margin:0; padding:0.5em 0; display:inline-block; font-size:1.4em; background:#c8e6c9; }
    .vol b { min-width:2em; }
    #volSlider { width:90vw; max-width:340px; }
    pre { background:#fff; border-radius:0.5em; padding:0.5em; font-size:1em; margin:1em auto; max-width:340px; }
  </style>
</head>
<body>
  <h1>Kerststal 2026 Scene Controller</h1>
  <button onclick="fetch('/play?scene=0',{method:'POST'}).then(updateStatus)">Snowman (Sia)</button>
  <button onclick="fetch('/play?scene=1',{method:'POST'}).then(updateStatus)">Grandma Got Run Over</button>
  <button onclick="fetch('/play?scene=2',{method:'POST'}).then(updateStatus)">Winter Wonderland (Andr&eacute;)</button>
  <button id="stopBtn" onclick="fetch('/stop',{method:'POST'}).then(updateStatus)">Stop Scene</button>
  <div class="vol">
    <span>Volume</span>
    <button onclick="setVol(vol - 2)">&minus;</button>
    <b id="volVal">&hellip;</b>
    <button onclick="setVol(vol + 2)">+</button>
  </div>
  <input type="range" id="volSlider" min="0" max="30" oninput="showVol(+this.value)" onchange="setVol(+this.value)">
  <script>
    let vol = 25;
    function showVol(v) {
      document.getElementById('volVal').textContent = v;
      document.getElementById('volSlider').value = v;
    }
    function setVol(v) {
      vol = Math.max(0, Math.min(30, v));
      showVol(vol);
      fetch('/settings?volume=' + vol, {method:'POST'});
    }
    fetch('/settings').then(r => r.json()).then(j => { vol = j.volume; showVol(vol); });
  </script>
  <pre id="status"></pre>
  <p><a href="/test">Motor test mode</a></p>
  <script>
    async function updateStatus() {
      let res = await fetch('/status');
      let json = await res.json();
      document.getElementById('status').textContent = JSON.stringify(json, null, 2);
    }
    setInterval(updateStatus, 1000);
    updateStatus();
  </script>
  <h2>Play Counts</h2>
  <pre id="playcounts"></pre>
  <button style="background:#eee;color:#333;font-size:1em;padding:0.7em 0"
    onclick="if (confirm('Reset all play counts to 0?')) fetch('/playcounts/reset',{method:'POST'}).then(updatePlayCounts)">Reset counts</button>
  <script>
    async function updatePlayCounts() {
      let res = await fetch('/playcounts');
      let json = await res.json();
      document.getElementById('playcounts').textContent = JSON.stringify(json, null, 2);
    }
    setInterval(updatePlayCounts, 5000);
    updatePlayCounts();
  </script>
  <h2>Settings</h2>
  <label><input type="checkbox" id="saveCounts"
    onchange="fetch('/settings?saveCounts='+(this.checked?1:0),{method:'POST'})">
    Keep play counts after a reboot</label>
  <script>
    fetch('/settings').then(r => r.json()).then(j => document.getElementById('saveCounts').checked = j.saveCounts);
  </script>
  <h2>Firmware update</h2>
  <pre id="fw"></pre>
  <input type="file" id="bin" accept=".bin">
  <button id="upload" style="background:#b3d9ff;color:#035" onclick="upload()">Upload firmware</button>
  <pre id="otaStatus"></pre>
  <script>
    function showFw() {
      fetch('/ota').then(r => r.json()).then(j =>
        document.getElementById('fw').textContent = 'Running ' + j.partition + ', built ' + j.built);
    }
    showFw();
    function upload() {
      const f = document.getElementById('bin').files[0];
      const st = document.getElementById('otaStatus');
      if (!f) { st.textContent = 'Choose a .bin first'; return; }
      const x = new XMLHttpRequest();
      x.open('POST', '/ota');
      x.upload.onprogress = e => st.textContent = 'Uploading ' + Math.round(100 * e.loaded / e.total) + ' %';
      x.onload = () => {
        st.textContent = x.status == 200 ? 'Done, restarting...' : 'Failed: ' + x.responseText;
        if (x.status == 200) setTimeout(() => { showFw(); st.textContent = 'Restarted'; }, 12000);
      };
      x.onerror = () => st.textContent = 'Upload failed (connection)';
      x.send(f);
    }
  </script>
</body>
</html>
)rawliteral";
    static constexpr const char* test_html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>Kerststal motor test</title>
  <style>
    body { font-family:sans-serif; background:#fffbe6; margin:0 auto; max-width:420px; padding:0 0.7em; }
    h1 { font-size:1.3em; text-align:center; }
    .card { background:#fff; border-radius:0.8em; padding:0.7em 1em; margin:0.8em 0; }
    .card.off { opacity:0.4; pointer-events:none; }
    h2 { font-size:1.1em; margin:0.2em 0 0.5em 0; }
    label { display:block; margin-top:0.5em; font-size:0.9em; }
    input[type=range] { width:100%; }
    .row { display:flex; gap:0.4em; margin-top:0.4em; }
    button { flex:1; font-size:1em; padding:0.7em 0; border-radius:0.6em; border:none; background:#ffe082; font-weight:bold; }
    button.stop { background:#ffb3b3; color:#900; }
    #mode { width:100%; font-size:1.2em; padding:0.9em 0; }
    .small { font-size:0.85em; color:#555; }
  </style>
</head>
<body>
  <h1>Motor test mode</h1>
  <button id="mode" onclick="toggleMode()">...</button>
  <p class="small">In test mode scenes and buttons are blocked. Find the zero point with the pulse slider
  (the middle of the range where the servo stands still), then press "Save as zero".</p>
  <div class="card" id="angelcard">
    <h2>Angel <span class="small">180° servo, PCA ch 0</span></h2>
    <p class="small">Move the angel with the pulse slider. At its lowest point press "Set bottom",
    at its highest "Set top". Either order works, whichever way the spool winds.</p>
    <p class="small">Bottom <b id="abot">-</b> us, top <b id="atop">-</b> us</p>
    <label>Raw pulse <b id="apv">-</b> us</label>
    <input type="range" id="apulse" min="500" max="2500" step="5"
      oninput="document.getElementById('apv').textContent=this.value; send('ap', '/test/angel/pulse?us='+this.value)">
    <div class="row">
      <button onclick="angelNudge(-10)">-10</button>
      <button onclick="angelNudge(10)">+10</button>
    </div>
    <div class="row">
      <button onclick="angelLimit(0)">Set bottom</button>
      <button onclick="angelLimit(1)">Set top</button>
    </div>
    <label>Position <b id="aposv">-</b> % <span class="small">(eased move, 0 = bottom)</span></label>
    <input type="range" id="apos" min="0" max="100" value="100"
      oninput="document.getElementById('aposv').textContent=this.value" onchange="angelMove(this.value)">
    <div class="row">
      <button onclick="angelMove(0)">Bottom</button>
      <button onclick="angelMove(50)">Middle</button>
      <button onclick="angelMove(100)">Top</button>
    </div>
    <div class="row">
      <button onclick="post('/test/angel/bob?lo=65&hi=100&period=4000')">Float gently</button>
      <button onclick="post('/test/angel/bob?lo=20&hi=50&period=3000')">Float low</button>
      <button onclick="post('/test/angel/bob?lo=0&hi=100&period=1400')">Full beat</button>
    </div>
    <div class="row"><button class="stop" onclick="post('/test/angel/hold')">Hold here</button></div>
  </div>
  <div id="motors"></div>
  <div id="arms"></div>
  <div class="card" id="ttcard">
    <h2>Ice track <span class="small">TT motor, DRV8833, D23 / D2</span></h2>
    <label>Speed <b id="ttv">0</b> <span class="small">(1 = 30 % duty, minus = reverse)</span></label>
    <input type="range" id="ttspeed" min="-100" max="100" value="0"
      oninput="document.getElementById('ttv').textContent=this.value" onchange="tt(this.value)">
    <div class="row">
      <button onclick="tt(-100)">Rev full</button>
      <button onclick="tt(-30)">Rev slow</button>
      <button onclick="tt(30)">Fwd slow</button>
      <button onclick="tt(100)">Fwd full</button>
    </div>
    <div class="row">
      <button class="stop" onclick="tt(0)">Stop (coast)</button>
      <button class="stop" onclick="ttBrake()">Brake</button>
    </div>
  </div>
  <p class="small" id="reset"></p>
  <p class="small"><a href="/test/leds">LED strip test</a> · <a href="/">Back</a></p>
  <script>
    const names = ['Snowman']; // continuous servo, PCA channel 1
    const armNames = ['Grandma left arm', 'Grandma right arm']; // PCA channel 2, 3 (servo s = 1, 2)
    let testMode = false;

    // fetch with a timeout, so a lost request never hangs the page
    async function req(url, method = 'POST') {
      const ctl = new AbortController();
      const t = setTimeout(() => ctl.abort(), 3000);
      try { return await fetch(url, {method, signal: ctl.signal, cache: 'no-store'}); }
      finally { clearTimeout(t); }
    }
    function post(url) { return req(url).catch(() => {}); }
    // Sliders: one request in flight; newer values for the same control replace older ones, so
    // dragging never floods the ESP (it only has a few sockets)
    const pending = new Map();
    let busy = false;
    function send(key, url) { pending.set(key, url); pump(); }
    async function pump() {
      if (busy) return;
      busy = true;
      while (pending.size) {
        const [k, u] = pending.entries().next().value;
        pending.delete(k);
        await post(u);
      }
      busy = false;
    }

    function build(state) {
      const box = document.getElementById('motors');
      box.innerHTML = '';
      state.motors.forEach((m, i) => {
        box.insertAdjacentHTML('beforeend', `
          <div class="card" id="card${i}">
            <h2>${names[i]} <span class="small">ch ${i + 1}, zero <b id="zero${i}">${m.zero}</b> us</span></h2>
            <label>Speed <b id="sv${i}">0</b></label>
            <input type="range" id="speed${i}" min="-100" max="100" value="0"
              oninput="document.getElementById('sv${i}').textContent=this.value" onchange="post('/test/speed?m=${i}&speed='+this.value)">
            <label>Raw pulse <b id="pv${i}">${m.zero}</b> us</label>
            <input type="range" id="pulse${i}" min="1300" max="1700" value="${m.zero}"
              oninput="document.getElementById('pv${i}').textContent=this.value; send('p${i}', '/test/pulse?m=${i}&us='+this.value)">
            <div class="row">
              <button onclick="nudge(${i},-5)">-5</button>
              <button onclick="nudge(${i},5)">+5</button>
              <button onclick="saveZero(${i})">Save as zero</button>
            </div>
            <div class="row"><button class="stop" onclick="stopMotor(${i})">Stop</button></div>
          </div>`);
      });
    }

    // Grandma's arms: same controls as the angel, servo s = i + 1
    function buildArms(arms) {
      const box = document.getElementById('arms');
      box.innerHTML = '';
      arms.forEach((a, i) => {
        const s = i + 1;
        box.insertAdjacentHTML('beforeend', `
          <div class="card">
            <h2>${armNames[i]} <span class="small">180° servo, PCA ch ${i + 2}</span></h2>
            <p class="small">Move the arm with the pulse slider. Arm hanging down: "Set down", arm up: "Set up".</p>
            <p class="small">Down <b id="bot${s}">${a.bottom}</b> us, up <b id="top${s}">${a.top}</b> us</p>
            <label>Raw pulse <b id="apv${s}">${a.us}</b> us</label>
            <input type="range" id="apulse${s}" min="500" max="2500" step="5" value="${a.us}"
              oninput="document.getElementById('apv${s}').textContent=this.value; send('ap${s}', '/test/angel/pulse?s=${s}&us='+this.value)">
            <div class="row">
              <button onclick="armNudge(${s},-10)">-10</button>
              <button onclick="armNudge(${s},10)">+10</button>
            </div>
            <div class="row">
              <button onclick="armLimit(${s},0)">Set down</button>
              <button onclick="armLimit(${s},1)">Set up</button>
            </div>
            <div class="row">
              <button onclick="post('/test/angel/move?s=${s}&pos=0')">Down</button>
              <button onclick="post('/test/angel/move?s=${s}&pos=50')">Middle</button>
              <button onclick="post('/test/angel/move?s=${s}&pos=100')">Up</button>
            </div>
            <div class="row">
              <button onclick="post('/test/angel/bob?s=${s}&lo=40&hi=100&period=800')">Wave</button>
              <button class="stop" onclick="post('/test/angel/hold?s=${s}')">Hold here</button>
            </div>
          </div>`);
      });
    }

    function armNudge(s, d) {
      const p = document.getElementById('apulse' + s);
      p.value = +p.value + d;
      document.getElementById('apv' + s).textContent = p.value;
      send('ap' + s, '/test/angel/pulse?s=' + s + '&us=' + p.value);
    }

    async function armLimit(s, end) {
      const us = document.getElementById('apulse' + s).value;
      await post('/test/angel/limit?s=' + s + '&end=' + end + '&us=' + us);
      buildArms((await (await req('/test/state', 'GET')).json()).arms);
      render();
    }

    function nudge(i, d) {
      const p = document.getElementById('pulse' + i);
      p.value = +p.value + d;
      document.getElementById('pv' + i).textContent = p.value;
      send('p' + i, '/test/pulse?m=' + i + '&us=' + p.value);
    }

    async function saveZero(i) {
      const us = document.getElementById('pulse' + i).value;
      await post('/test/zero?m=' + i + '&us=' + us);
      document.getElementById('zero' + i).textContent = us;
      resetSpeed(i);
    }

    function resetSpeed(i) {
      document.getElementById('speed' + i).value = 0;
      document.getElementById('sv' + i).textContent = 0;
    }

    function stopMotor(i) {
      resetSpeed(i);
      post('/test/speed?m=' + i + '&speed=0');
    }

    function angelShow(a) {
      document.getElementById('abot').textContent = a.bottom;
      document.getElementById('atop').textContent = a.top;
      document.getElementById('apulse').value = a.us;
      document.getElementById('apv').textContent = a.us;
      document.getElementById('apos').value = a.pos;
      document.getElementById('aposv').textContent = a.pos;
    }

    function angelNudge(d) {
      const p = document.getElementById('apulse');
      p.value = +p.value + d;
      document.getElementById('apv').textContent = p.value;
      send('ap', '/test/angel/pulse?us=' + p.value);
    }

    async function angelLimit(end) {
      const us = document.getElementById('apulse').value;
      await post('/test/angel/limit?end=' + end + '&us=' + us);
      angelShow((await (await req('/test/state', 'GET')).json()).angel);
    }

    function angelMove(pos) {
      document.getElementById('apos').value = pos;
      document.getElementById('aposv').textContent = pos;
      post('/test/angel/move?pos=' + pos);
    }

    function ttShow(v) {
      document.getElementById('ttspeed').value = v;
      document.getElementById('ttv').textContent = v;
    }

    function tt(v) { ttShow(v); post('/test/tt?speed=' + v); }

    function ttBrake() { ttShow(0); post('/test/tt?brake=1'); }

    function render() {
      document.getElementById('mode').textContent = testMode ? 'Test mode ON (tap to turn off)' : 'Turn test mode on';
      document.getElementById('mode').className = testMode ? 'stop' : '';
      document.querySelectorAll('.card').forEach(c => c.classList.toggle('off', !testMode));
    }

    async function toggleMode() {
      const want = !testMode;
      document.getElementById('mode').textContent = want ? 'Stopping the scene...' : 'Turning off...';
      await post('/test/mode?on=' + (want ? 1 : 0));
      for (let i = 0; i < 30; i++) { // switching on waits for a playing scene to fade out
        await new Promise(r => setTimeout(r, 500));
        try { if ((await load()).testMode === want) return; } catch (e) {}
      }
      render();
    }

    async function load() {
      const state = await (await req('/test/state', 'GET')).json();
      testMode = state.testMode;
      build(state);
      buildArms(state.arms);
      ttShow(state.tt);
      angelShow(state.angel);
      render();
      document.getElementById('reset').textContent =
        'Up ' + state.uptime + ' s, last reset reason ' + state.reset;
      return state;
    }
    load().catch(() => setTimeout(() => location.reload(), 3000));
  </script>
</body>
</html>
)rawliteral";
    static constexpr const char* leds_html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>Kerststal LED test</title>
  <style>
    body { font-family:sans-serif; background:#fffbe6; margin:0 auto; max-width:420px; padding:0 0.7em; }
    h1 { font-size:1.3em; text-align:center; }
    .card { background:#fff; border-radius:0.8em; padding:0.7em 1em; margin:0.8em 0; }
    .card.off { opacity:0.4; pointer-events:none; }
    label { display:block; margin-top:0.5em; font-size:0.9em; }
    input[type=range] { width:100%; }
    input[type=color] { width:100%; height:2.5em; border:none; }
    .row { display:flex; gap:0.4em; margin-top:0.4em; }
    button { flex:1; font-size:1em; padding:0.7em 0; border-radius:0.6em; border:none; background:#ffe082; font-weight:bold; }
    button.stop { background:#ffb3b3; color:#900; }
    #mode { width:100%; font-size:1.2em; padding:0.9em 0; }
    .small { font-size:0.85em; color:#555; }
  </style>
</head>
<body>
  <h1>LED strip test</h1>
  <button id="mode" onclick="toggleMode()">...</button>
  <p class="small">Test mode blocks scenes and the ambient glow. <b id="count">-</b> LEDs on D27.</p>
  <div class="card">
    <label>Colour</label>
    <input type="color" id="color" value="#ffffff" oninput="apply()">
    <label>Brightness <b id="brv">64</b></label>
    <input type="range" id="br" min="0" max="255" value="64"
      oninput="document.getElementById('brv').textContent=this.value; apply()">
    <label>From LED <b id="fromv">0</b></label>
    <input type="range" id="from" min="0" max="0" value="0" oninput="slid('from')">
    <label>To LED <b id="tov">0</b></label>
    <input type="range" id="to" min="0" max="0" value="0" oninput="slid('to')">
    <div class="row">
      <button onclick="range(0, last)">All</button>
      <button onclick="range(0, 88)">First 89</button>
      <button onclick="range(89, last)">Rest</button>
    </div>
    <div class="row">
      <button onclick="step(-1)">&lt; One LED</button>
      <button onclick="step(1)">One LED &gt;</button>
    </div>
    <div class="row"><button class="stop" onclick="off()">Off</button></div>
  </div>
  <p class="small" id="status" style="color:#900"></p>
  <p class="small"><a href="/test">Motor test</a> · <a href="/">Back</a></p>
  <script>
    let testMode = false, last = 0;
    const $ = id => document.getElementById(id);
    // fetch with a timeout, so a lost request never hangs the page
    async function req(url, method = 'POST') {
      const ctl = new AbortController();
      const t = setTimeout(() => ctl.abort(), 3000);
      try {
        const r = await fetch(url, {method, signal: ctl.signal, cache: 'no-store'});
        setStatus(r.ok ? '' : await r.text());
        return r;
      } catch (e) {
        setStatus('No answer from the stal, retrying...');
        throw e;
      } finally { clearTimeout(t); }
    }
    function post(url) { return req(url).catch(() => {}); }
    function setStatus(msg) { $('status').textContent = msg; }

    // Only one LED request in flight; while it runs, newer changes replace each other and
    // the latest is sent when it finishes. Sliders can then send live without flooding the ESP.
    let busy = false, pending = null;
    function send(url) {
      pending = url;
      if (!busy) pump();
    }
    async function pump() {
      busy = true;
      while (pending) {
        const url = pending; pending = null;
        try { await req(url); } catch (e) { await new Promise(r => setTimeout(r, 300)); }
      }
      busy = false;
    }

    function slid(id) {
      let f = +$('from').value, t = +$('to').value;
      if (f > t) { if (id === 'from') t = f; else f = t; }
      range(f, t);
    }
    function range(f, t, sendIt = true) {
      $('from').value = f; $('to').value = t;
      $('fromv').textContent = f; $('tov').textContent = t;
      if (sendIt) apply();
    }
    // light a single LED and move it along, to find where an LED sits
    function step(d) {
      const i = Math.max(0, Math.min(last, +$('from').value + (+$('from').value === +$('to').value ? d : 0)));
      range(i, i);
    }
    function apply() {
      const c = $('color').value;
      const r = parseInt(c.substr(1, 2), 16), g = parseInt(c.substr(3, 2), 16), b = parseInt(c.substr(5, 2), 16);
      send(`/test/leds/set?from=${$('from').value}&to=${$('to').value}&r=${r}&g=${g}&b=${b}&br=${$('br').value}`);
    }
    function off() { send('/test/leds/off'); }
    function render() {
      $('mode').textContent = testMode ? 'Test mode ON (tap to turn off)' : 'Turn test mode on';
      $('mode').className = testMode ? 'stop' : '';
      document.querySelectorAll('.card').forEach(c => c.classList.toggle('off', !testMode));
    }
    async function toggleMode() {
      $('mode').disabled = true;
      $('mode').textContent = '...';
      try { await req('/test/mode?on=' + (testMode ? 0 : 1)); } catch (e) {}
      $('mode').disabled = false;
      await load();
    }
    async function load() {
      try {
        const info = await (await req('/test/leds/info', 'GET')).json();
        testMode = info.testMode;
        last = info.count - 1;
        $('count').textContent = info.count;
        $('from').max = last; $('to').max = last;
      } catch (e) {}
      render();
    }
    // keep in sync after a reboot or when test mode is switched elsewhere
    setInterval(() => { if (!busy && !document.hidden) load(); }, 5000);
    load();
  </script>
</body>
</html>
)rawliteral";
};

#endif // WEB_SERVER_HPP
