#ifndef SCENE_HANDLER_HPP
#define SCENE_HANDLER_HPP
#include "actuators/lights.hpp"
#include "actuators/motors.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "scene.hpp"
#include "web/mqtt_client.hpp"
#include <string>
#include <vector>

class SceneHandler {
public:
    SceneHandler(std::vector<Scene*>* scenes, Lights& strip, Motors& motors, const gpio_num_t* leds, int nButtons,
        MqttClient* mqttClient = nullptr)
        : scenes_(scenes)
        , strip_(strip)
        , motors_(motors)
        , leds_(leds)
        , mqttClient_(mqttClient)
        , numButtons(nButtons)
    {
        nvs_flash_init();
        stripLock_ = xSemaphoreCreateMutex();
        loadSaveCountsSetting();
        loadPlayCounts();
        Scene::loadMasterVolume();
        if (mqttClient_)
            mqttClient_->onConnected([this] { publishState(); });
    }

    // Retained nativity/state: scene (-1 idle), master volume, test mode. Call on every change.
    void publishState(bool now = false)
    {
        if (!mqttClient_)
            return;
        std::string json = "{\"scene\":" + std::to_string(currentScene) + ",\"volume\":"
            + std::to_string(Scene::getMasterVolume()) + ",\"testMode\":" + (testMode_ ? "true" : "false") + "}";
        if (now)
            mqttClient_->publishNow(MQTT_STATE_TOPIC, json.c_str(), true);
        else
            mqttClient_->publish(MQTT_STATE_TOPIC, json.c_str(), true);
    }

    void start()
    {
        // GPIO setup first: the LED task drives these pins
        for (int i = 0; i < numButtons; ++i) {
            gpio_reset_pin(leds_[i]);
            gpio_set_direction(leds_[i], GPIO_MODE_OUTPUT);
        }
        // No task is ever suspended or killed: each checks the state itself, every frame.
        xTaskCreate(&SceneHandler::ambientGlowTaskEntry, "ambient_glow_task", 4096, this, 5, nullptr);
        xTaskCreate(&SceneHandler::buttonLedTaskEntry, "button_led_task", 2048, this, 5, nullptr);
        xTaskCreate(&SceneHandler::keepMotorsStoppedTaskEntry, "keep_motors_stopped_task", 2560, this, 5, nullptr);
    }

    // Starts a scene in its own task; returns at once. Ignored while a scene plays or in test mode.
    // fromButton: a physical button press. Only those count in the play counts and are announced
    // on nativity/buttonPlay; starts through the API (web page, Home Assistant) are not counted.
    void playScene(size_t index, bool fromButton)
    {
        if (index >= scenes_->size() || testMode_)
            return;
        portENTER_CRITICAL(&stateLock_); // button and web can press at the same moment
        bool free = currentScene == -1;
        if (free)
            currentScene = index;
        portEXIT_CRITICAL(&stateLock_);
        if (!free)
            return;
        fromButton_ = fromButton;
        if (xTaskCreate(&SceneHandler::sceneTaskEntry, "scene_task", 4096, this, 5, nullptr) != pdPASS) {
            ESP_LOGE("SceneHandler", "Could not start scene task");
            currentScene = -1;
        }
    }

    // Asks the playing scene to stop; returns at once. The scene fades out and ends by itself.
    void stopScene()
    {
        int i = currentScene;
        if (i >= 0 && i < (int)scenes_->size())
            (*scenes_)[i]->requestCancel();
    }

    // The LED test page draws on the strip while holding this (the scene and the glow do too)
    bool lockStrip(uint32_t ms) { return xSemaphoreTake(stripLock_, pdMS_TO_TICKS(ms)) == pdTRUE; }
    void unlockStrip() { xSemaphoreGive(stripLock_); }

    int nScenes() const { return scenes_->size(); }
    bool isScenePlaying() const { return currentScene != -1; }

    // --- New: per-scene play count access ---
    int getPlayCount(size_t index) const
    {
        if (index < playCounts_.size())
            return playCounts_[index];
        return 0;
    }

    void resetPlayCounts()
    {
        for (auto& c : playCounts_)
            c = 0;
        savePlayCounts();
    }

    // Setting: keep play counts in NVS across reboots (off while testing, so test plays don't count)
    bool isSavingCounts() const { return saveCounts_; }
    void setSavingCounts(bool on)
    {
        saveCounts_ = on;
        nvs_handle_t nvs_handle;
        if (nvs_open("scene_ns", NVS_READWRITE, &nvs_handle) == ESP_OK) {
            nvs_set_u8(nvs_handle, "save_counts", on ? 1 : 0);
            nvs_commit(nvs_handle);
            nvs_close(nvs_handle);
        }
        if (on)
            savePlayCounts();
    }

    int getCurrentScene() const { return currentScene; }

    // Test mode: no scenes, motors are controlled by hand from the web portal
    void setTestMode(bool on)
    {
        if (on) {
            stopScene();
            for (int i = 0; i < 100 && isScenePlaying(); ++i) // let it fade out (max 10 s)
                vTaskDelay(pdMS_TO_TICKS(100));
        }
        testMode_ = on;
        if (mqttClient_) {
            if (on) {
                publishState(true); // tell HA before MQTT goes quiet
                mqttClient_->setRunning(false);
            } else {
                mqttClient_->setRunning(true); // publishes the state again on connect
            }
        }
        motors_.stopAll();
        for (int i = 0; i < Motors::positionalCount(); ++i) {
            if (on)
                motors_.getPositional(i).hold();
            else
                motors_.getPositional(i).park();
        }
    }
    bool isTestMode() const { return testMode_; }
    Motors& getMotors() { return motors_; }
    Lights& getStrip() { return strip_; }

private:
    std::vector<Scene*>* scenes_;
    Lights& strip_;
    Motors& motors_;
    const gpio_num_t* leds_;
    MqttClient* mqttClient_;
    int numButtons;
    volatile int currentScene { -1 };
    volatile bool fromButton_ = false; // how the current scene was started
    volatile bool testMode_ = false;
    bool saveCounts_ = false;
    portMUX_TYPE stateLock_ = portMUX_INITIALIZER_UNLOCKED;
    SemaphoreHandle_t stripLock_ = nullptr; // whoever draws on the LED strip holds this
    std::vector<int> playCounts_;

    static void sceneTaskEntry(void* param) { static_cast<SceneHandler*>(param)->sceneTask(); }

    void sceneTask()
    {
        int i = currentScene;
        if (i >= 0 && i < (int)scenes_->size()) {
            Scene* scene = (*scenes_)[i];
            scene->resetCancel();
            bool counted = fromButton_;
            if (mqttClient_) {
                // every start (the baby lamp in HA listens to this one)
                mqttClient_->publish("nativity/scenePlay", std::to_string(i).c_str());
                if (counted) // button presses only (HA's play totals count these)
                    mqttClient_->publish("nativity/buttonPlay", std::to_string(i).c_str());
                publishState();
            }
            xSemaphoreTake(stripLock_, portMAX_DELAY); // the glow holds it for one frame at most
            scene->play();
            xSemaphoreGive(stripLock_);
            if (!scene->cancelled() && counted) {
                playCounts_[i]++;
                if (saveCounts_)
                    savePlayCounts();
            }
        }
        currentScene = -1;
        publishState();
        vTaskDelete(nullptr); // ends itself: the only task that is ever deleted
    }

    // --- NVS persistence helpers ---
    void savePlayCounts()
    {
        nvs_handle_t nvs_handle;
        if (nvs_open("scene_ns", NVS_READWRITE, &nvs_handle) == ESP_OK) {
            for (size_t i = 0; i < playCounts_.size(); ++i) {
                std::string key = "scene" + std::to_string(i);
                nvs_set_i32(nvs_handle, key.c_str(), playCounts_[i]);
            }
            nvs_commit(nvs_handle);
            nvs_close(nvs_handle);
        }
    }

    void loadSaveCountsSetting()
    {
        nvs_handle_t nvs_handle;
        if (nvs_open("scene_ns", NVS_READONLY, &nvs_handle) == ESP_OK) {
            uint8_t v = 0;
            nvs_get_u8(nvs_handle, "save_counts", &v);
            saveCounts_ = v != 0;
            nvs_close(nvs_handle);
        }
    }

    void loadPlayCounts()
    {
        playCounts_.resize(scenes_ ? scenes_->size() : 0, 0);
        nvs_handle_t nvs_handle;
        if (nvs_open("scene_ns", NVS_READONLY, &nvs_handle) == ESP_OK) {
            for (size_t i = 0; i < playCounts_.size(); ++i) {
                std::string key = "scene" + std::to_string(i);
                int32_t value = 0;
                nvs_get_i32(nvs_handle, key.c_str(), &value);
                playCounts_[i] = value;
            }
            nvs_close(nvs_handle);
        }
    }

    static void ambientGlowTaskEntry(void* param) { static_cast<SceneHandler*>(param)->ambientGlowTask(); }
    static void buttonLedTaskEntry(void* param) { static_cast<SceneHandler*>(param)->buttonLedTask(); }
    static void keepMotorsStoppedTaskEntry(void* param) { static_cast<SceneHandler*>(param)->keepMotorsStoppedTask(); }

    // Ambient glow between scenes, one frame per 20 ms. Only draws when it gets the strip:
    // a playing scene (or the LED test page) holds it.
    void ambientGlowTask()
    {
        TickType_t glowStart = xTaskGetTickCount();
        bool glowing = false;
        while (true) {
            bool idle = !isScenePlaying() && !testMode_;
            if (idle && xSemaphoreTake(stripLock_, 0) == pdTRUE) {
                if (!glowing) { // start the glow from dark after every scene
                    glowStart = xTaskGetTickCount();
                    glowing = true;
                    strip_.resetGlow();
                }
                strip_.ambientGlowAt((xTaskGetTickCount() - glowStart) * portTICK_PERIOD_MS);
                xSemaphoreGive(stripLock_);
            } else if (!idle) {
                glowing = false;
            }
            vTaskDelay(pdMS_TO_TICKS(20));
        }
    }

    // Button LEDs: all blink (1 s on, 1 s off) between scenes; during a scene only its LED is on
    void buttonLedTask()
    {
        while (true) {
            int playing = currentScene;
            bool blinkOn = (xTaskGetTickCount() * portTICK_PERIOD_MS / 1000) % 2 == 0;
            for (int i = 0; i < numButtons; ++i)
                gpio_set_level(leds_[i], playing >= 0 ? (i == playing) : blinkOn);
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }

    void keepMotorsStoppedTask()
    {
        while (true) {
            if (!isScenePlaying() && !testMode_) {
                motors_.stopAll();
                for (int i = 0; i < Motors::positionalCount(); ++i)
                    motors_.getPositional(i).settle(); // back to rest if anything left it moving
            }
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
};

#endif // SCENE_HANDLER_HPP
