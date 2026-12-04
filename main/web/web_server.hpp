#ifndef WEB_SERVER_HPP
#define WEB_SERVER_HPP
#include "../scenes/scene_handler.hpp"
#include <esp_http_server.h>
#include <esp_log.h>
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
        config.max_uri_handlers = 16; // default 8 is too few with the test pages
        if (httpd_start(&server_, &config) == ESP_OK) {
            register_uri("/", HTTP_GET, &WebServer::index_handler);
            register_uri("/play", HTTP_POST, &WebServer::play_handler);
            register_uri("/stop", HTTP_POST, &WebServer::stop_handler);
            register_uri("/playcounts", HTTP_GET, &WebServer::playcounts_handler);
            register_uri("/status", HTTP_GET, &WebServer::status_handler);
            register_uri("/test", HTTP_GET, &WebServer::test_page_handler);
            register_uri("/test/mode", HTTP_POST, &WebServer::test_mode_handler);
            register_uri("/test/state", HTTP_GET, &WebServer::test_state_handler);
            register_uri("/test/speed", HTTP_POST, &WebServer::test_speed_handler);
            register_uri("/test/pulse", HTTP_POST, &WebServer::test_pulse_handler);
            register_uri("/test/zero", HTTP_POST, &WebServer::test_zero_handler);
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
            self->handler_->playScene(scene);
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
        self->handler_->setTestMode(on != 0);
        httpd_resp_sendstr(req, "OK");
        return ESP_OK;
    }

    static esp_err_t test_state_handler(httpd_req_t* req)
    {
        auto* self = static_cast<WebServer*>(req->user_ctx);
        Motors& motors = self->handler_->getMotors();
        std::stringstream ss;
        ss << "{\"testMode\":" << (self->handler_->isTestMode() ? "true" : "false") << ",\"motors\":[";
        for (int i = 0; i < Motors::count(); ++i) {
            if (i > 0)
                ss << ",";
            ss << "{\"zero\":" << motors.getMotor(i).getStopUs() << ",\"speed\":" << motors.getMotor(i).getSpeed()
               << "}";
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
  <title>Kerststal 2025</title>
  <style>
    body { font-family:sans-serif; background:#fffbe6; margin:0; text-align:center; }
    h1 { font-size:1.3em; margin:1em 0 0.5em 0; }
    button {
      width:90vw; max-width:340px; margin:0.7em auto; display:block;
      font-size:1.3em; padding:1.2em 0; border-radius:1em; border:none;
      background:#ffe082; color:#333; font-weight:bold;
    }
    button:last-of-type { background:#ffb3b3; color:#900; }
    pre { background:#fff; border-radius:0.5em; padding:0.5em; font-size:1em; margin:1em auto; max-width:340px; }
  </style>
</head>
<body>
  <h1>Kerststal 2025 Scene Controller</h1>
  <button onclick="fetch('/play?scene=0',{method:'POST'}).then(updateStatus)">Play Scene Zakske</button>
  <button onclick="fetch('/play?scene=1',{method:'POST'}).then(updateStatus)">Play Scene Beuk</button>
  <button onclick="fetch('/play?scene=2',{method:'POST'}).then(updateStatus)">Play Scene Herdertjes</button>
  <button onclick="fetch('/stop',{method:'POST'}).then(updateStatus)">Stop Scene</button>
  <pre id="status"></pre>
  <p><a href="/test">Servo test mode</a></p>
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
  <script>
    async function updatePlayCounts() {
      let res = await fetch('/playcounts');
      let json = await res.json();
      document.getElementById('playcounts').textContent = JSON.stringify(json, null, 2);
    }
    setInterval(updatePlayCounts, 5000);
    updatePlayCounts();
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
  <title>Kerststal servo test</title>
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
  <h1>Servo test mode</h1>
  <button id="mode" onclick="toggleMode()">...</button>
  <p class="small">In test mode scenes and buttons are blocked. Find the zero point with the pulse slider
  (the middle of the range where the servo stands still), then press "Save as zero".</p>
  <div id="motors"></div>
  <p class="small"><a href="/">Back</a></p>
  <script>
    const names = ['Angel', 'Nativity', 'Tree', 'Shepherd'];
    let testMode = false;

    function post(url) { return fetch(url, {method:'POST'}); }

    function build(state) {
      const box = document.getElementById('motors');
      box.innerHTML = '';
      state.motors.forEach((m, i) => {
        box.insertAdjacentHTML('beforeend', `
          <div class="card" id="card${i}">
            <h2>${i}: ${names[i]} <span class="small">zero <b id="zero${i}">${m.zero}</b> us</span></h2>
            <label>Speed <b id="sv${i}">0</b></label>
            <input type="range" id="speed${i}" min="-100" max="100" value="0"
              oninput="document.getElementById('sv${i}').textContent=this.value" onchange="post('/test/speed?m=${i}&speed='+this.value)">
            <label>Raw pulse <b id="pv${i}">${m.zero}</b> us</label>
            <input type="range" id="pulse${i}" min="1300" max="1700" value="${m.zero}"
              oninput="document.getElementById('pv${i}').textContent=this.value; post('/test/pulse?m=${i}&us='+this.value)">
            <div class="row">
              <button onclick="nudge(${i},-5)">-5</button>
              <button onclick="nudge(${i},5)">+5</button>
              <button onclick="saveZero(${i})">Save as zero</button>
            </div>
            <div class="row"><button class="stop" onclick="stopMotor(${i})">Stop</button></div>
          </div>`);
      });
    }

    function nudge(i, d) {
      const p = document.getElementById('pulse' + i);
      p.value = +p.value + d;
      document.getElementById('pv' + i).textContent = p.value;
      post('/test/pulse?m=' + i + '&us=' + p.value);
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

    function render() {
      document.getElementById('mode').textContent = testMode ? 'Test mode ON (tap to turn off)' : 'Turn test mode on';
      document.getElementById('mode').className = testMode ? 'stop' : '';
      document.querySelectorAll('.card').forEach(c => c.classList.toggle('off', !testMode));
    }

    async function toggleMode() {
      await post('/test/mode?on=' + (testMode ? 0 : 1));
      await load();
    }

    async function load() {
      const state = await (await fetch('/test/state')).json();
      testMode = state.testMode;
      build(state);
      render();
    }
    load();
  </script>
</body>
</html>
)rawliteral";
};

#endif // WEB_SERVER_HPP
