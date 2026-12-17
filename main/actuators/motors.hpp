// class that combines all motors, gets the pins in, and creates them
#ifndef MOTORS_HPP
#define MOTORS_HPP
#include "angel_servo.hpp"
#include "dc_motor.hpp"
#include "driver/gpio.h"
#include "motor.hpp"
#include "nvs.h"
#include "nvs_flash.h"
#include "pca9685.hpp"
#include <array>

#define ARM_MIN_MS_PER_PERCENT 3 // arms: whole sweep in 0.3 s at the fastest (MG90S does ~0.3 s / 180°)

class Motors {
public:
    // PCA9685 on I2C (sda/scl): channel 0 = angel (180° positional servo),
    // channel 1 = snowman (continuous servo), 2 / 3 = grandma's left / right arm (180° servos). TT motor on a DRV8833: ttIn1 = AIN1, ttIn2 = AIN2.
    Motors(gpio_num_t sda, gpio_num_t scl, gpio_num_t ttIn1, gpio_num_t ttIn2)
        : pca(sda, scl)
        , motors { Motor(pca, 1) }
        , angel(pca, 0)
        , arms { AngelServo(pca, 2, "armL_bot", "armL_top", 0, ARM_MIN_MS_PER_PERCENT, "ArmL"),
              AngelServo(pca, 3, "armR_bot", "armR_top", 0, ARM_MIN_MS_PER_PERCENT, "ArmR") }
        , tt(ttIn1, ttIn2)
    {
        // The snowman's servo only starts turning ~42 us past its zero point (measured); speeds 1..10
        // are a fine, dithered range around that edge
        motors[0].setStartUs(42);
        loadZeroPoints();
        // Dither the continuous servos once per PWM period, for speeds between two PWM steps
        xTaskCreate(
            [](void* arg) {
                auto* self = static_cast<Motors*>(arg);
                TickType_t last = xTaskGetTickCount();
                while (true) {
                    for (auto& m : self->motors)
                        m.ditherTick();
                    vTaskDelayUntil(&last, pdMS_TO_TICKS(20));
                }
            },
            "servo_dither", 3072, this, 6, nullptr);
    }

    // Continuous servos (index 0 = PCA channel 1: the snowman)
    static constexpr int count() { return 1; }

    // Positional servos, as the web test page numbers them: 0 = angel, 1 = left arm, 2 = right arm
    static constexpr int positionalCount() { return 3; }
    AngelServo& getPositional(int i) { return i == 0 ? angel : arms[i - 1]; }

    // Grandma's arms (0 = down, 100 = up; rest = down)
    AngelServo& getArm(int i) { return arms[i]; }
    static constexpr int armCount() { return 2; }

    Motor& getMotor(int index) { return motors[index]; }

    Motor& getSnowmanMotor() { return motors[0]; } // ch 1: the turning snowman
    AngelServo& getAngel() { return angel; }

    DcMotor& getTtMotor() { return tt; } // drives the ice track with the skaters

    // Stops the continuous motors. The angel keeps holding its position: it hangs on the
    // line, so it's never "stopped", only moved (see AngelServo::hold / park).
    void stopAll()
    {
        for (auto& motor : motors) {
            motor.stop();
        }
        tt.stop();
    }

    // Store a motor's zero point (stop pulse) in NVS so it survives a reboot
    void saveZeroPoint(int index, uint32_t us)
    {
        motors[index].setStopUs(us);
        nvs_handle_t h;
        if (nvs_open("motor_ns", NVS_READWRITE, &h) == ESP_OK) {
            nvs_set_u32(h, zeroKey(motors[index]), us);
            nvs_commit(h);
            nvs_close(h);
        }
    }

private:
    // The snowman's zero point. It was saved as "zero2" when the snowman was on ch 2; it moved to
    // ch 1 (Dec 2026) and keeps that value. On an ESP pin it has its own key: its pulse is on a
    // different scale than the PCA's.
    static const char* zeroKey(const Motor& m)
    {
        return m.isDirect() ? "zero2d" : "zero2";
    }

    void loadZeroPoints()
    {
        nvs_handle_t h;
        if (nvs_open("motor_ns", NVS_READONLY, &h) != ESP_OK)
            return; // nothing saved yet: keep MOTOR_SPEED_STOP
        for (int i = 0; i < count(); ++i) {
            uint32_t us = 0;
            if (nvs_get_u32(h, zeroKey(motors[i]), &us) == ESP_OK && us >= 1000 && us <= 2000)
                motors[i].setStopUs(us);
        }
        nvs_close(h);
    }

    // Motors start before WiFi/SceneHandler (which also init NVS); the angel reads its limits in its constructor
    struct NvsInit {
        NvsInit() { nvs_flash_init(); }
    } nvsInit;
    Pca9685 pca; // must be declared before motors and angel (initialisation order)
    std::array<Motor, 1> motors;
    AngelServo angel;
    std::array<AngelServo, 2> arms;
    DcMotor tt;
};

#endif // MOTORS_HPP
