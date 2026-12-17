#ifndef MOTOR_HPP
#define MOTOR_HPP
#include "pca9685.hpp"
#include "driver/ledc.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <math.h>
#include <stdlib.h>

// Calibrated 2026-11-15 (servo on direct wires): stationary from 1480 to 1560 us
#define MOTOR_SPEED_STOP 1520 // default pulse (us) where the servo stands still; per motor overridable (zero point)
#define MOTOR_DEADBAND_US 45 // no movement within ±40 us of stop; speed 1 starts just outside it
#define MOTOR_RANGE_US 480
#define PCA_DEFAULT_PRESCALE 121 // 50 Hz // full speed = stop ± this (1040..2000 us)

class Motor {
private:
    Pca9685* pca_;
    uint8_t channel_;
    uint32_t stopUs_ = MOTOR_SPEED_STOP; // zero point: pulse where this servo stands still
    int startUs_ = MOTOR_DEADBAND_US;    // where this servo starts turning, us from the zero point
    volatile bool running_ = false;      // dithering active (false = stopped or raw pulse)
    float loUs_ = 0, hiUs_ = 0, frac_ = 0; // dither between these pulses, share frac_ high
    float ditherAcc_ = 0.0f;
    float edgeFwdUs_ = 0, edgeRevUs_ = 0; // 0 = zero point +- startUs_

    // Direct on an ESP pin (LEDC, 16 bit at 50 Hz = 0.3 us steps, crystal-stable) instead of the PCA
    bool direct_ = false;
    ledc_channel_t ledcCh_ = LEDC_CHANNEL_2;
    static constexpr ledc_mode_t LEDC_MODE = LEDC_LOW_SPEED_MODE;

    void setDirectUs(float us)
    {
        uint32_t duty = (uint32_t)(us * 65536.0f / 20000.0f + 0.5f);
        ledc_set_duty(LEDC_MODE, ledcCh_, duty);
        ledc_update_duty(LEDC_MODE, ledcCh_);
    }

    void setMotorDuty(uint32_t duty_us)
    {
        if (direct_)
            setDirectUs((float)duty_us);
        else
            pca_->setPulseUs(channel_, duty_us);
    }

public:
    Motor(Pca9685& pca, uint8_t channel)
        : pca_(&pca)
        , channel_(channel)
    {
    }

    // Servo signal straight on an ESP pin. `channel` stays the PCA channel it replaces (for naming /
    // saved values); the PCA output of that channel is left off.
    Motor(Pca9685& pca, uint8_t channel, gpio_num_t pin, ledc_timer_t timer = LEDC_TIMER_2,
        ledc_channel_t ledcCh = LEDC_CHANNEL_2)
        : pca_(&pca)
        , channel_(channel)
        , direct_(true)
        , ledcCh_(ledcCh)
    {
        ledc_timer_config_t t = {};
        t.speed_mode = LEDC_MODE;
        t.duty_resolution = LEDC_TIMER_16_BIT;
        t.timer_num = timer;
        t.freq_hz = 50;
        t.clk_cfg = LEDC_AUTO_CLK;
        ESP_ERROR_CHECK(ledc_timer_config(&t));
        ledc_channel_config_t c = {};
        c.gpio_num = pin;
        c.speed_mode = LEDC_MODE;
        c.channel = ledcCh;
        c.timer_sel = timer;
        c.duty = 0;
        ESP_ERROR_CHECK(ledc_channel_config(&c));
        pca.off(channel);
    }

    bool isDirect() const { return direct_; }

    void stop()
    {
        this->speed = 0;
        running_ = false;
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
            running_ = false;
            setMotorDuty(stopUs_);
            return;
        }
        // Speeds 1..10: a fine range from the first steady speed (edge - 4.5 us; tested on the snowman:
        // 1 us lower it shakes, 2.5 us lower it stands still) to 8 us past the edge, in ~1.4 us steps. The PCA9685 only has steps of
        // ~4.9 us, so these exact widths are made by also picking the PWM period (prescale 112..130,
        // 54..47 Hz): one of those combinations always lands within ~0.3 us of the wanted pulse. A
        // steady pulse, no dithering, so the snowman turns evenly. 11..100: on to full speed at the
        // normal 50 Hz, dithered between the two nearest steps.
        int magnitude = speed > 0 ? speed : -speed;
        int sign = speed > 0 ? 1 : -1;
        // where this servo starts turning in this direction (absolute us); default: zero point +- start
        float edge = sign > 0 ? (edgeFwdUs_ ? edgeFwdUs_ : stopUs_ + startUs_)
                              : (edgeRevUs_ ? edgeRevUs_ : (float)stopUs_ - startUs_);
        if (direct_) {
            // 0.3 us steps: no tricks needed. 1..10 = edge -4.5 .. +8 us, 11..100 on to full speed
            float target = magnitude <= 10
                ? edge + sign * (-4.5f + (magnitude - 1) * 12.5f / 9.0f)
                : (edge + sign * 8.0f) + (magnitude - 10) * ((stopUs_ + sign * (float)MOTOR_RANGE_US) - (edge + sign * 8.0f)) / 90.0f;
            running_ = false;
            setDirectUs(target);
            if (duration_ms > 0) {
                vTaskDelay(pdMS_TO_TICKS(duration_ms));
                setMotorDuty(stopUs_);
            }
            return;
        }
        if (magnitude <= 10) {
            float target = edge + sign * (-4.5f + (magnitude - 1) * 12.5f / 9.0f); // edge -4.5 .. +8 us
            int bestP = PCA_DEFAULT_PRESCALE, bestT = 0;
            float bestErr = 1e9f;
            for (int p = 112; p <= 130; p++) {
                float tickUs = (p + 1) * 1000000.0f / PCA9685_OSC_HZ;
                int t = (int)(target / tickUs + 0.5f);
                float err = fabsf(t * tickUs - target) + 0.01f * abs(p - PCA_DEFAULT_PRESCALE); // prefer ~50 Hz
                if (err < bestErr) {
                    bestErr = err;
                    bestP = p;
                    bestT = t;
                }
            }
            running_ = false;
            pca_->setPrescale((uint8_t)bestP);
            pca_->setPulseTicks(channel_, (uint16_t)bestT);
            if (duration_ms > 0) {
                vTaskDelay(pdMS_TO_TICKS(duration_ms));
                setMotorDuty(stopUs_);
            }
            return;
        }
        pca_->setPrescale(PCA_DEFAULT_PRESCALE);
        float step = pca_->usPerTick();
        float full = stopUs_ + sign * (float)MOTOR_RANGE_US;
        float target = (edge + sign * 8.0f) + (magnitude - 10) * (full - (edge + sign * 8.0f)) / 90.0f;
        float ticks = target / step;
        loUs_ = (float)(int)ticks * step;
        hiUs_ = loUs_ + step;
        frac_ = ticks - (int)ticks;
        running_ = true;
        ditherTick();

        // Als duration is opgegeven, stop na die tijd
        if (duration_ms > 0) {
            vTaskDelay(pdMS_TO_TICKS(duration_ms));
            running_ = false;
            setMotorDuty(stopUs_);
        }
    }

    int getSpeed() const { return speed; }

    // Called every PWM period (20 ms): sends the low or the high pulse so that a share frac_ of
    // the pulses is high (sigma-delta). Does nothing while stopped or in raw pulse mode.
    void ditherTick()
    {
        if (!running_)
            return;
        float step = pca_->usPerTick();
        ditherAcc_ += frac_;
        float us = loUs_;
        if (ditherAcc_ >= 1.0f) {
            ditherAcc_ -= 1.0f;
            us = hiUs_;
        }
        pca_->setPulseTicks(channel_, (uint16_t)(us / step + 0.5f));
    }

    // Raw pulse width in µs, for calibration (bypasses speed mapping)
    void setPulseUs(uint32_t us)
    {
        running_ = false; // raw pulse: no dithering
        setMotorDuty(us);
    }

    uint8_t getChannel() const { return channel_; }

    // Zero point (stop pulse) for this servo
    uint32_t getStopUs() const { return stopUs_; }
    void setStopUs(uint32_t us) { stopUs_ = us; }

    // How far from the zero point speed 1 starts (µs): smaller = slower lowest speed
    void setStartUs(int us) { startUs_ = us; }

    // Where this servo starts turning, per direction, as absolute pulse widths (us). Needed when the
    // zero point is not in the middle of the dead zone.
    void setEdgesUs(float fwd, float rev)
    {
        edgeFwdUs_ = fwd;
        edgeRevUs_ = rev;
    }

private:
    int speed = 0; // huidige snelheid instelling
};

#endif // MOTOR_HPP
