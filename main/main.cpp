#include "actuators/dfplayer.hpp"
#include "actuators/lights.hpp"
#include "actuators/motors.hpp"
#include "button_handler.hpp"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "scenes/grandma_scene.hpp"
#include "scenes/snowman_scene.hpp"
#include "scenes/winter_wonderland_scene.hpp"
#include "util.hpp" // for wait function
#include "web/mqtt_client.hpp"
#include "web/web_server.hpp"
#include "esp_ota_ops.h"
#include "wifi_connect.cpp" // or use a header if you have one
#include <chrono>           // for timing
#include <utility>          // for std::pair
#include <vector>

// Button GPIO pins
// Physical buttons, in order 1, 2, 3 (index = scene: Snowman, Grandma, Winter Wonderland):
// button 1 = D18 (red, left), button 2 = D22 (blue, middle), button 3 = D5 (right). Each LED
// stays with its button: D19, D21, D4. Only this order maps buttons to scenes; web and MQTT use
// the scene index directly.
constexpr gpio_num_t buttonPins[] = {GPIO_NUM_18, GPIO_NUM_22, GPIO_NUM_5};
constexpr gpio_num_t ledPins[] = {GPIO_NUM_19, GPIO_NUM_21, GPIO_NUM_4};
// Servos via PCA9685 on I2C, left side: SDA D32, SCL D25 (D33 in between, away from the LED strip on D27)
constexpr gpio_num_t pcaSdaPin = GPIO_NUM_32;
constexpr gpio_num_t pcaSclPin = GPIO_NUM_25;
// TT motor via DRV8833: D23 -> AIN1, D2 -> AIN2 (D2 also lights the on-board blue LED in reverse)
constexpr gpio_num_t ttIn1Pin = GPIO_NUM_23;
constexpr gpio_num_t ttIn2Pin = GPIO_NUM_2;

constexpr int numButtons = sizeof(buttonPins) / sizeof(buttonPins[0]);

// LED strip on D27: the original 89 LEDs with 150 more chained after them (data out -> data in), 2 removed
constexpr int numLeds = 89 + 150 - 2;

// Calibration sweep for a continuous servo (the snowman, PCA channel 1). Runs before WiFi and loops forever.
// Set to false for normal use. The web test page (/test) does the same interactively.
constexpr bool SNOWMAN_SWEEP_TEST = false; // true: only sweep the snowman servo's pulse, to calibrate it

static void snowmanSweepTest(Motor &m)
{
    const char *TAG = "snowman-cal";
    while (true)
    {
        ESP_LOGW(TAG, "=== Sweep 1000 -> 2000 us, step 20, 2 s each ===");
        ESP_LOGW(TAG, "Note: last pulse turning one way, pulses where it stands still, first pulse turning the other way");
        for (int us = 1000; us <= 2000; us += 20)
        {
            ESP_LOGW(TAG, "pulse %d us", us);
            m.setPulseUs(us);
            vTaskDelay(pdMS_TO_TICKS(2000));
        }
        ESP_LOGW(TAG, "=== sweep done, restarting in 5 s ===");
        m.setPulseUs(1000);
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

// SceneHandler global pointer
SceneHandler *g_sceneHandler = nullptr;

// Main function
extern "C" void app_main(void)
{
    esp_log_level_set("*", ESP_LOG_INFO);
    esp_log_level_set("ButtonHandler", ESP_LOG_WARN);

    // Set up motors before WiFi: PCA9685 outputs are off at power-up until the first stop pulse
    Motors motors(pcaSdaPin, pcaSclPin, ttIn1Pin, ttIn2Pin);
    motors.stopAll();

    if (SNOWMAN_SWEEP_TEST)
    {
        snowmanSweepTest(motors.getSnowmanMotor());
    }

    // Lights and DFPlayer don't need the network: start them before WiFi (which can block)
    Lights strip = Lights(numLeds, GPIO_NUM_27);
    DFPlayer player;
    player.begin();

    wifi_connect();

    // Scene index = button (0..2) = MQTT payload. The DFPlayer track each scene plays is TRACK_* in
    // scenes/show_scene.hpp (the player numbers tracks by their order on the SD card).
    SnowmanScene snowmanScene(strip, player, motors);
    GrandmaScene grandmaScene(strip, player, motors);
    WinterWonderlandScene winterWonderlandScene(strip, player, motors);

    std::vector<Scene *> scenes = {&snowmanScene, &grandmaScene, &winterWonderlandScene};

    MqttClient mqttClient;
    SceneHandler sceneHandler(&scenes, strip, motors, ledPins, 3, &mqttClient);
    mqttClient.start(); // after SceneHandler: it registers the on-connect state publish
    sceneHandler.start();
    ButtonHandler buttons(buttonPins, sceneHandler);
    buttons.start();

    WebServer webServer(&sceneHandler);
    webServer.start();
    // After an OTA update, keep this firmware only once it reaches the WiFi: a build with a wrong
    // WiFi setting restarts and the bootloader rolls back to the previous app (no USB needed).
    esp_ota_img_states_t otaState;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &otaState) == ESP_OK
        && otaState == ESP_OTA_IMG_PENDING_VERIFY) {
        if (!wifi_wait_connected(180000)) {
            ESP_LOGE("Main", "New firmware got no WiFi in 3 min: rolling back");
            esp_ota_mark_app_invalid_rollback_and_reboot();
        }
        esp_ota_mark_app_valid_cancel_rollback();
    }
    ESP_LOGI("Main", "Ready to go");

    while (true)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
