// Minimal PCA9685 driver (16-channel 12-bit PWM over I2C), used for the servos
#ifndef PCA9685_HPP
#define PCA9685_HPP
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "esp_rom_sys.h"

// The internal oscillator is nominally 25 MHz but varies per chip (~±5%).
// If the servo stop point drifts compared to the LEDC calibration, measure the
// real PWM frequency on a channel and correct this value.
#define PCA9685_OSC_HZ 25000000

class Pca9685 {
public:
    Pca9685(gpio_num_t sda, gpio_num_t scl, uint8_t address = 0x40, uint32_t pwm_hz = 50)
    {
        i2c_master_bus_config_t bus_cfg = {};
        bus_cfg.i2c_port = I2C_NUM_0;
        bus_cfg.sda_io_num = sda;
        bus_cfg.scl_io_num = scl;
        bus_cfg.clk_source = I2C_CLK_SRC_DEFAULT;
        bus_cfg.glitch_ignore_cnt = 7;
        bus_cfg.flags.enable_internal_pullup = true; // most breakout boards also have their own pull-ups
        ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus_));

        i2c_device_config_t dev_cfg = {};
        dev_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
        dev_cfg.device_address = address;
        dev_cfg.scl_speed_hz = 400000;
        ESP_ERROR_CHECK(i2c_master_bus_add_device(bus_, &dev_cfg, &dev_));

        setFrequency(pwm_hz);
    }

    // Length of one PWM step in microseconds (4.88 us at 50 Hz)
    float usPerTick() const { return (prescale_ + 1) * 1000000.0f / PCA9685_OSC_HZ; }

    uint8_t getPrescale() const { return (uint8_t)prescale_; }

    // Set channel (0..15) to a pulse width in PWM steps (0..4095). Not rescaled on a prescale change.
    void setPulseTicks(uint8_t channel, uint16_t ticks)
    {
        Lock l(mutex_);
        lastUs_[channel] = 0;
        setTicks(channel, 0, ticks > 4095 ? 4095 : ticks);
    }

    // Set channel (0..15) to a pulse width in microseconds
    void setPulseUs(uint8_t channel, uint32_t us)
    {
        Lock l(mutex_);
        lastUs_[channel] = us;
        writeUs(channel, us);
    }

    // Change the PWM period slightly (prescale 112..130 = 54..47 Hz, all fine for servos). Combined
    // with the tick count this makes pulse widths possible in between the ~4.9 us steps of one
    // prescale. Channels set in microseconds are rewritten, so the angel keeps its exact position.
    void setPrescale(uint8_t prescale)
    {
        Lock l(mutex_);
        if (prescale == prescale_)
            return;
        prescale_ = prescale;
        writeReg(REG_MODE1, MODE1_SLEEP | MODE1_AI);
        writeReg(REG_PRESCALE, prescale);
        writeReg(REG_MODE1, MODE1_AI);
        esp_rom_delay_us(600);
        writeReg(REG_MODE1, MODE1_AI | MODE1_RESTART);
        for (uint8_t ch = 0; ch < 16; ch++)
            if (lastUs_[ch])
                writeUs(ch, lastUs_[ch]);
    }

    // Output fully off (no pulses), servo goes limp
    void off(uint8_t channel)
    {
        Lock l(mutex_);
        lastUs_[channel] = 0;
        setTicks(channel, 0, 0x1000);
    }

private:
    static constexpr uint8_t REG_MODE1 = 0x00;
    static constexpr uint8_t REG_MODE2 = 0x01;
    static constexpr uint8_t REG_LED0_ON_L = 0x06;
    static constexpr uint8_t REG_PRESCALE = 0xFE;
    static constexpr uint8_t MODE1_RESTART = 0x80;
    static constexpr uint8_t MODE1_AI = 0x20; // register auto-increment
    static constexpr uint8_t MODE1_SLEEP = 0x10;
    static constexpr uint8_t MODE2_OUTDRV = 0x04; // totem-pole outputs

    i2c_master_bus_handle_t bus_ = nullptr;
    i2c_master_dev_handle_t dev_ = nullptr;
    uint32_t prescale_ = 121;
    uint32_t lastUs_[16] = {}; // last pulse per channel in us (0 = set in ticks / off)
    SemaphoreHandle_t mutex_ = xSemaphoreCreateRecursiveMutex();

    struct Lock {
        SemaphoreHandle_t m;
        explicit Lock(SemaphoreHandle_t mm) : m(mm) { xSemaphoreTakeRecursive(m, portMAX_DELAY); }
        ~Lock() { xSemaphoreGiveRecursive(m); }
    };

    void writeUs(uint8_t channel, uint32_t us)
    {
        // ticks = us * 4096 * f / 1e6, with f = osc / (4096 * (prescale + 1)), rounded
        uint32_t ticks = (static_cast<uint64_t>(us) * PCA9685_OSC_HZ + 500000ULL * (prescale_ + 1)) / (1000000ULL * (prescale_ + 1));
        if (ticks > 4095)
            ticks = 4095;
        setTicks(channel, 0, static_cast<uint16_t>(ticks));
    }

    void writeReg(uint8_t reg, uint8_t value)
    {
        uint8_t buf[2] = { reg, value };
        esp_err_t err = i2c_master_transmit(dev_, buf, sizeof(buf), 100);
        if (err != ESP_OK)
            ESP_LOGE("PCA9685", "write reg 0x%02x failed: %s", reg, esp_err_to_name(err));
    }

    void setTicks(uint8_t channel, uint16_t on, uint16_t off)
    {
        uint8_t buf[5] = {
            static_cast<uint8_t>(REG_LED0_ON_L + 4 * channel),
            static_cast<uint8_t>(on & 0xFF),
            static_cast<uint8_t>(on >> 8),
            static_cast<uint8_t>(off & 0xFF),
            static_cast<uint8_t>(off >> 8),
        };
        esp_err_t err = i2c_master_transmit(dev_, buf, sizeof(buf), 100);
        if (err != ESP_OK)
            ESP_LOGE("PCA9685", "channel %d write failed: %s", channel, esp_err_to_name(err));
    }

    void setFrequency(uint32_t hz)
    {
        Lock l(mutex_);
        // prescale = round(osc / (4096 * hz)) - 1
        uint32_t prescale = (PCA9685_OSC_HZ + 2048 * hz) / (4096 * hz) - 1;
        prescale_ = prescale;

        writeReg(REG_MODE1, MODE1_SLEEP | MODE1_AI); // prescale can only be written while asleep
        writeReg(REG_PRESCALE, static_cast<uint8_t>(prescale));
        writeReg(REG_MODE2, MODE2_OUTDRV);
        writeReg(REG_MODE1, MODE1_AI); // wake
        esp_rom_delay_us(600); // oscillator needs 500 us
        writeReg(REG_MODE1, MODE1_AI | MODE1_RESTART);
    }
};

#endif // PCA9685_HPP
