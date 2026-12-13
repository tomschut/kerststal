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
#include "wifi_connect.cpp" // or use a header if you have one
#include <chrono>           // for timing
#include <utility>          // for std::pair
#include <vector>

// Button GPIO pins
// Physical buttons, in order 1, 2, 3 (index = scene: Snowman, Grandma, Winter Wonderland):
// button 1 = D5, button 2 = D22, button 3 = D18. Each LED stays with its button: D4, D21, D19.
constexpr gpio_num_t buttonPins[] = {GPIO_NUM_5, GPIO_NUM_22, GPIO_NUM_18};
constexpr gpio_num_t ledPins[] = {GPIO_NUM_4, GPIO_NUM_21, GPIO_NUM_19};
// Servos via PCA9685 on I2C, left side: SDA D32, SCL D25 (D33 in between, away from the LED strip on D27)
constexpr gpio_num_t pcaSdaPin = GPIO_NUM_32;
constexpr gpio_num_t pcaSclPin = GPIO_NUM_25;
// TT motor via DRV8833: D23 -> AIN1, D2 -> AIN2 (D2 also lights the on-board blue LED in reverse)
constexpr gpio_num_t ttIn1Pin = GPIO_NUM_23;
constexpr gpio_num_t ttIn2Pin = GPIO_NUM_2;

constexpr int numButtons = sizeof(buttonPins) / sizeof(buttonPins[0]);

// LED strip on D27: the original 89 LEDs with 150 more chained after them (data out -> data in), 2 removed
constexpr int numLeds = 89 + 150 - 2;

// Calibration sweep for a continuous servo (nativity, PCA channel 1). Runs before WiFi and loops forever.
// Set to false for normal use. The web test page (/test) does the same interactively.
constexpr bool MOTOR_TEST_M1 = false;

static void motorTestM1(Motor &m)
{
    const char *TAG = "M1-cal";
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

    if (MOTOR_TEST_M1)
    {
        motorTestM1(motors.getNativityMotor());
    }

    // Lights and DFPlayer don't need the network: start them before WiFi (which can block)
    Lights strip = Lights(numLeds, GPIO_NUM_27);
    DFPlayer player;
    player.begin();

    wifi_connect();

    // SD card: 001.mp3 Snowman, 002.mp3 Grandma, 003.mp3 Winter Wonderland (songs/ in the repo).
    // The player goes by copy order, not name: copy them one at a time, in that order.
    // The 2025 scenes are in scenes/archive.
    SnowmanScene scene1(strip, player, motors);
    GrandmaScene scene2(strip, player, motors);
    WinterWonderlandScene scene3(strip, player, motors);

    std::vector<Scene *> scenes = {&scene1, &scene2, &scene3};

    MqttClient mqttClient;
    mqttClient.start();

    SceneHandler sceneHandler(&scenes, strip, motors, ledPins, 3, &mqttClient);
    sceneHandler.start();
    ButtonHandler buttons(buttonPins, sceneHandler);
    buttons.start();

    WebServer webServer(&sceneHandler);
    webServer.start();
    ESP_LOGI("Main", "Ready to go");

    while (true)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
