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

class Motors {
public:
    // PCA9685 on I2C (sda/scl): channel 0 = angel (180° positional servo),
    // channels 1..3 = continuous servos. TT motor on a DRV8833: ttIn1 = AIN1, ttIn2 = AIN2.
    Motors(gpio_num_t sda, gpio_num_t scl, gpio_num_t ttIn1, gpio_num_t ttIn2)
        : pca(sda, scl)
        , motors { Motor(pca, 1), Motor(pca, 2), Motor(pca, 3) }
        , angel(pca, 0)
        , tt(ttIn1, ttIn2)
    {
        loadZeroPoints();
    }

    // Continuous servos (index 0..2 = PCA channel 1..3)
    static constexpr int count() { return 3; }

    Motor& getMotor(int index) { return motors[index]; }

    Motor& getSnowmanMotor() { return motors[1]; } // ch 2: the spinning snowman (was the tree)
    // Kerststal 2025 names, used by the archived scenes. Ch 1 and 3 are unused now.
    Motor& getShepherdMotor() { return motors[2]; }
    Motor& getTreeMotor() { return motors[1]; }
    Motor& getNativityMotor() { return motors[0]; }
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
            nvs_set_u32(h, zeroKey(motors[index].getChannel()), us);
            nvs_commit(h);
            nvs_close(h);
        }
    }

private:
    // Keyed by PCA channel, so values saved before the angel became positional still match
    static const char* zeroKey(int channel)
    {
        static const char* keys[] = { "zero0", "zero1", "zero2", "zero3" };
        return keys[channel];
    }

    void loadZeroPoints()
    {
        nvs_handle_t h;
        if (nvs_open("motor_ns", NVS_READONLY, &h) != ESP_OK)
            return; // nothing saved yet: keep MOTOR_SPEED_STOP
        for (int i = 0; i < count(); ++i) {
            uint32_t us = 0;
            if (nvs_get_u32(h, zeroKey(motors[i].getChannel()), &us) == ESP_OK && us >= 1000 && us <= 2000)
                motors[i].setStopUs(us);
        }
        nvs_close(h);
    }

    // Motors start before WiFi/SceneHandler (which also init NVS); the angel reads its limits in its constructor
    struct NvsInit {
        NvsInit() { nvs_flash_init(); }
    } nvsInit;
    Pca9685 pca; // must be declared before motors and angel (initialisation order)
    std::array<Motor, 3> motors;
    AngelServo angel;
    DcMotor tt;
};

#endif // MOTORS_HPP
