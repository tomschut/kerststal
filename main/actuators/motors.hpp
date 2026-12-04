// class that combines all motors, gets the pins in, and creates them
#ifndef MOTORS_HPP
#define MOTORS_HPP
#include "driver/gpio.h"
#include "motor.hpp"
#include "nvs.h"
#include "nvs_flash.h"
#include "pca9685.hpp"
#include <array>

class Motors {
public:
    // Servos on PCA9685 channels 0..3, PCA on I2C (sda/scl)
    Motors(gpio_num_t sda, gpio_num_t scl)
        : pca(sda, scl)
        , motors { Motor(pca, 0), Motor(pca, 1), Motor(pca, 2), Motor(pca, 3) }
    {
        loadZeroPoints();
    }

    static constexpr int count() { return 4; }

    Motor& getMotor(int index) { return motors[index]; }

    Motor& getShepherdMotor() { return motors[3]; }
    Motor& getTreeMotor() { return motors[2]; }
    Motor& getNativityMotor() { return motors[1]; }
    Motor& getAngelMotor() { return motors[0]; }

    void stopAll()
    {
        for (auto& motor : motors) {
            motor.stop();
        }
    }

    // Store a motor's zero point (stop pulse) in NVS so it survives a reboot
    void saveZeroPoint(int index, uint32_t us)
    {
        motors[index].setStopUs(us);
        nvs_handle_t h;
        if (nvs_open("motor_ns", NVS_READWRITE, &h) == ESP_OK) {
            nvs_set_u32(h, zeroKey(index), us);
            nvs_commit(h);
            nvs_close(h);
        }
    }

private:
    static const char* zeroKey(int index)
    {
        static const char* keys[] = { "zero0", "zero1", "zero2", "zero3" };
        return keys[index];
    }

    void loadZeroPoints()
    {
        nvs_flash_init(); // motors start before WiFi/SceneHandler, which also init NVS
        nvs_handle_t h;
        if (nvs_open("motor_ns", NVS_READONLY, &h) != ESP_OK)
            return; // nothing saved yet: keep MOTOR_SPEED_STOP
        for (int i = 0; i < count(); ++i) {
            uint32_t us = 0;
            if (nvs_get_u32(h, zeroKey(i), &us) == ESP_OK && us >= 1000 && us <= 2000)
                motors[i].setStopUs(us);
        }
        nvs_close(h);
    }

    Pca9685 pca; // must be declared before motors (initialisation order)
    std::array<Motor, 4> motors;
};

#endif // MOTORS_HPP
