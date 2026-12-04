#include "actuators/dfplayer.hpp"
#include "actuators/lights.hpp"
#include "actuators/motors.hpp"
#include "button_handler.hpp"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "scenes/beuk_de_ballen_scene.hpp"
#include "scenes/herdertjes_scene.hpp"
#include "scenes/zakske_scene.hpp"
#include "util.hpp" // for wait function
#include "web/mqtt_client.hpp"
#include "web/web_server.hpp"
#include "wifi_connect.cpp" // or use a header if you have one
#include <chrono>           // for timing
#include <utility>          // for std::pair
#include <vector>

// Button GPIO pins
constexpr gpio_num_t buttonPins[] = {GPIO_NUM_18, GPIO_NUM_5, GPIO_NUM_22};
constexpr gpio_num_t ledPins[] = {GPIO_NUM_19, GPIO_NUM_4, GPIO_NUM_21};
// Servos via PCA9685 on I2C, left side: SDA D32, SCL D25 (D33 in between, away from the LED strip on D27)
constexpr gpio_num_t pcaSdaPin = GPIO_NUM_32;
constexpr gpio_num_t pcaSclPin = GPIO_NUM_25;

constexpr int numButtons = sizeof(buttonPins) / sizeof(buttonPins[0]);

// Calibration sweep for M1 (PCA channel 0). Runs before WiFi and loops forever. Set to false for normal use.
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
    Motors motors(pcaSdaPin, pcaSclPin);
    motors.stopAll();

    if (MOTOR_TEST_M1)
    {
        motorTestM1(motors.getAngelMotor());
    }

    // Lights and DFPlayer don't need the network: start them before WiFi (which can block)
    Lights strip = Lights(89, GPIO_NUM_27);
    DFPlayer player;
    player.begin();

    wifi_connect();

    ZakskeScene scene1(strip, player, motors);
    BeukDeBallenScene scene2(strip, player, motors);
    HerdertjesScene scene3(strip, player, motors);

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
