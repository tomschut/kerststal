#ifndef MOTOR_HPP
#define MOTOR_HPP
#include "pca9685.hpp"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>

// Calibrated 2026-11-15 (servo on direct wires): stationary from 1480 to 1560 us
#define MOTOR_SPEED_STOP 1520 // default pulse (us) where the servo stands still; per motor overridable (zero point)
#define MOTOR_DEADBAND_US 45 // no movement within ±40 us of stop; speed 1 starts just outside it
#define MOTOR_RANGE_US 480 // full speed = stop ± this (1040..2000 us)

class Motor {
private:
    Pca9685* pca_;
    uint8_t channel_;
    uint32_t stopUs_ = MOTOR_SPEED_STOP; // zero point: pulse where this servo stands still

    void setMotorDuty(uint32_t duty_us) { pca_->setPulseUs(channel_, duty_us); }

public:
    Motor(Pca9685& pca, uint8_t channel)
        : pca_(&pca)
        , channel_(channel)
    {
    }

    void stop()
    {
        this->speed = 0;
        setMotorDuty(stopUs_);
    }

    void setSpeed(int speed, uint32_t duration_ms = 0)
    {
        this->speed = speed;
        // Clamp speed tussen -100 en 100
        if (speed > 100)
            speed = 100;
        if (speed < -100)
            speed = -100;

        if (speed == 0) {
            setMotorDuty(stopUs_);
            return;
        }
        // Map speed 1..100 to just outside the dead zone .. full range, same for reverse
        int magnitude = speed > 0 ? speed : -speed;
        int offset = MOTOR_DEADBAND_US + (magnitude * (MOTOR_RANGE_US - MOTOR_DEADBAND_US)) / 100;
        int duty_us = speed > 0 ? (int)stopUs_ + offset : (int)stopUs_ - offset;

        setMotorDuty(static_cast<uint32_t>(duty_us));

        // Als duration is opgegeven, stop na die tijd
        if (duration_ms > 0) {
            vTaskDelay(pdMS_TO_TICKS(duration_ms));
            setMotorDuty(stopUs_);
        }
    }

    int getSpeed() const { return speed; }

    // Raw pulse width in µs, for calibration (bypasses speed mapping)
    void setPulseUs(uint32_t us) { setMotorDuty(us); }

    uint8_t getChannel() const { return channel_; }

    // Zero point (stop pulse) for this servo
    uint32_t getStopUs() const { return stopUs_; }
    void setStopUs(uint32_t us) { stopUs_ = us; }

private:
    int speed = 0; // huidige snelheid instelling
};

#endif // MOTOR_HPP
