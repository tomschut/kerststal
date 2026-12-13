// DC motor (TT motor) on a DRV8833, one channel: IN1/IN2 driven by LEDC PWM
#ifndef DC_MOTOR_HPP
#define DC_MOTOR_HPP
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdint.h>

#define DC_MOTOR_PWM_HZ 20000 // above hearing: no whine, smooth at low speed
#define DC_MOTOR_RES LEDC_TIMER_10_BIT // 80 MHz / 20 kHz allows up to 11 bits
#define DC_MOTOR_MAX_DUTY ((1 << 10) - 1)
#define DC_MOTOR_MIN_PCT 30 // TT motors stall below roughly this duty; speed 1 starts here

class DcMotor {
public:
    // in1 = AIN1, in2 = AIN2. Uses LEDC timer 1 and the two given channels.
    DcMotor(gpio_num_t in1, gpio_num_t in2, ledc_channel_t ch1 = LEDC_CHANNEL_0, ledc_channel_t ch2 = LEDC_CHANNEL_1)
        : ch1_(ch1)
        , ch2_(ch2)
    {
        ledc_timer_config_t timer = {};
        timer.speed_mode = MODE;
        timer.duty_resolution = DC_MOTOR_RES;
        timer.timer_num = TIMER;
        timer.freq_hz = DC_MOTOR_PWM_HZ;
        timer.clk_cfg = LEDC_AUTO_CLK;
        ledc_timer_config(&timer);

        setupChannel(in1, ch1_);
        setupChannel(in2, ch2_);
    }

    // -100..100: positive forward, negative reverse, 0 coasts to a stop.
    // With duration_ms the call blocks for that time and then coasts.
    void setSpeed(int speed, uint32_t duration_ms = 0)
    {
        if (speed > 100)
            speed = 100;
        if (speed < -100)
            speed = -100;
        speed_ = speed;

        if (speed == 0) {
            stop();
            return;
        }
        // Slow decay: one input held high, the other PWMs with inverted duty. During the off-part
        // the motor is braked instead of coasting, so it keeps far more torque at low duty than
        // fast decay (PWM on one input, other low) does at 20 kHz.
        uint32_t off = (DC_MOTOR_MAX_DUTY + 1) - toDuty(speed > 0 ? speed : -speed);
        setDuty(ch1_, speed > 0 ? DC_MOTOR_MAX_DUTY + 1 : off);
        setDuty(ch2_, speed < 0 ? DC_MOTOR_MAX_DUTY + 1 : off);

        if (duration_ms > 0) {
            vTaskDelay(pdMS_TO_TICKS(duration_ms));
            stop();
        }
    }

    // Both inputs low: outputs off, motor coasts
    void stop()
    {
        speed_ = 0;
        setDuty(ch1_, 0);
        setDuty(ch2_, 0);
    }

    // Both inputs high: motor terminals shorted, stops quickly
    void brake()
    {
        speed_ = 0;
        setDuty(ch1_, DC_MOTOR_MAX_DUTY + 1); // duty = 2^res: output constantly high
        setDuty(ch2_, DC_MOTOR_MAX_DUTY + 1);
    }

    int getSpeed() const { return speed_; }

private:
    static constexpr ledc_mode_t MODE = LEDC_LOW_SPEED_MODE;
    static constexpr ledc_timer_t TIMER = LEDC_TIMER_1;

    ledc_channel_t ch1_;
    ledc_channel_t ch2_;
    int speed_ = 0;

    static uint32_t toDuty(int pct)
    {
        if (pct == 0)
            return 0;
        // 1..100 -> DC_MOTOR_MIN_PCT..100 %
        int scaled = DC_MOTOR_MIN_PCT + (pct * (100 - DC_MOTOR_MIN_PCT)) / 100;
        return (static_cast<uint32_t>(scaled) * (DC_MOTOR_MAX_DUTY + 1)) / 100;
    }

    void setupChannel(gpio_num_t pin, ledc_channel_t ch)
    {
        ledc_channel_config_t conf = {};
        conf.gpio_num = pin;
        conf.speed_mode = MODE;
        conf.channel = ch;
        conf.timer_sel = TIMER;
        conf.duty = 0; // start stopped
        conf.hpoint = 0;
        ledc_channel_config(&conf);
    }

    void setDuty(ledc_channel_t ch, uint32_t duty)
    {
        ledc_set_duty(MODE, ch, duty);
        ledc_update_duty(MODE, ch);
    }
};

#endif // DC_MOTOR_HPP
