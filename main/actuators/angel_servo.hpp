// The angel: a 180° positional servo (MG90S) with a spool that winds fishing line.
// Position is 0..100 %, 0 = angel at the bottom, 100 = at the top. The pulses for both
// ends are calibrated on the test page and kept in NVS; the two can be in either order,
// so winding direction doesn't matter.
// All motion is eased and runs in its own task, so scenes can fire a command and carry on.
// The same class drives grandma's arms (0 = arm down, 100 = up), with their own NVS keys,
// rest position and speed limit.
#ifndef ANGEL_SERVO_HPP
#define ANGEL_SERVO_HPP
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "pca9685.hpp"
#include <cmath>

#define ANGEL_PULSE_MIN_US 500 // widest pulse range accepted for the ends (MG90S: ~500..2500 for 180°)
#define ANGEL_PULSE_MAX_US 2500
#define ANGEL_DEFAULT_BOTTOM_US 1000 // safe defaults (~90° sweep) until calibrated
#define ANGEL_DEFAULT_TOP_US 2000
#define ANGEL_MS_PER_PERCENT 40 // default speed: whole travel in 4 s
#define ANGEL_MIN_MS_PER_PERCENT 12 // fastest allowed: whole travel in 1.2 s, else it bounces on its line
#define ANGEL_REST_POS 100 // where the angel waits between scenes (top: hovering above the stable)

class AngelServo {
public:
    AngelServo(Pca9685& pca, uint8_t channel, const char* botKey = "angel_bot", const char* topKey = "angel_top",
        float restPos = ANGEL_REST_POS, uint32_t minMsPerPercent = ANGEL_MIN_MS_PER_PERCENT,
        const char* name = "Angel")
        : pca_(pca)
        , channel_(channel)
        , botKey_(botKey)
        , topKey_(topKey)
        , restPos_(restPos)
        , minMsPerPercent_(minMsPerPercent)
        , name_(name)
    {
        loadLimits();
        pos_ = restPos_;
        cmd_.mode = Mode::Hold;
        cmd_.to = pos_;
        writePulse(pulseFor(pos_)); // PCA outputs are off at power-up; first pulse goes to rest
        xTaskCreate(&AngelServo::taskEntry, name_, 2560, this, 6, nullptr);
    }

    // Eased move to pos (0..100). ms = 0: duration from distance (ANGEL_MS_PER_PERCENT).
    void moveTo(float pos, uint32_t ms = 0)
    {
        pos = clampPos(pos);
        portENTER_CRITICAL(&lock_);
        float from = pos_;
        cmd_.mode = Mode::Move;
        cmd_.seq++;
        cmd_.from = from;
        cmd_.to = pos;
        uint32_t minMs = (uint32_t)(fabsf(pos - from) * minMsPerPercent_) + 1;
        cmd_.durMs = ms ? (ms > minMs ? ms : minMs) : (uint32_t)(fabsf(pos - from) * ANGEL_MS_PER_PERCENT) + 1;
        if (fabsf(pos - from) < 0.5f)
            cmd_.durMs = 1; // already there: done at once (else isMoving() stays true for `ms`)
        cmd_.start = xTaskGetTickCount();
        portEXIT_CRITICAL(&lock_);
    }

    // Float up and down between lo and hi (0..100), one full up+down cycle every periodMs.
    // Eases in from wherever the angel is; keeps going until another command.
    void bob(float lo, float hi, uint32_t periodMs)
    {
        lo = clampPos(lo);
        hi = clampPos(hi);
        // never faster than the speed limit: up and down each take at least the minimum move time
        uint32_t minPeriod = (uint32_t)(2.0f * fabsf(hi - lo) * minMsPerPercent_);
        if (periodMs < minPeriod)
            periodMs = minPeriod;
        if (periodMs < 400)
            periodMs = 400;
        portENTER_CRITICAL(&lock_);
        cmd_.mode = Mode::BobApproach;
        cmd_.seq++;
        cmd_.lo = lo;
        cmd_.hi = hi;
        cmd_.period = periodMs;
        cmd_.from = pos_;
        cmd_.to = hi;
        cmd_.durMs = (uint32_t)(fabsf(hi - pos_) * ANGEL_MS_PER_PERCENT / 2) + 1; // approach a bit faster
        cmd_.start = xTaskGetTickCount();
        portEXIT_CRITICAL(&lock_);
    }

    // Stay where it is right now
    void hold()
    {
        portENTER_CRITICAL(&lock_);
        cmd_.mode = Mode::Hold;
        cmd_.to = pos_;
        cmd_.seq++;
        portEXIT_CRITICAL(&lock_);
    }

    // Back to the rest position (slow, eased)
    void park(uint32_t ms = 0) { moveTo(restPos_, ms); }

    // Make sure the angel is at, or on its way to, the rest position. Cheap to call often:
    // does nothing if it already is. Used while no scene plays, so nothing can leave it floating.
    void settle()
    {
        portENTER_CRITICAL(&lock_);
        Mode m = cmd_.mode;
        float to = cmd_.to;
        portEXIT_CRITICAL(&lock_);
        bool resting = (m == Mode::Hold || m == Mode::Move) && to == restPos_;
        if (!resting)
            park();
    }

    // Raw pulse for calibration; the next move starts from the matching position
    void setPulseUs(uint32_t us)
    {
        us = clampUs(us);
        portENTER_CRITICAL(&lock_);
        cmd_.mode = Mode::Raw;
        cmd_.seq++;
        cmd_.rawUs = us;
        pos_ = posFor(us);
        portEXIT_CRITICAL(&lock_);
    }

    bool isMoving() const
    {
        Mode m = cmd_.mode;
        return m == Mode::Move || m == Mode::BobApproach || m == Mode::Bob;
    }

    float getPosition() const { return pos_; }
    uint32_t getPulseUs() const { return lastUs_; }
    uint32_t getBottomUs() const { return bottomUs_; }
    uint32_t getTopUs() const { return topUs_; }

    // Save the pulse for an end (top = false: bottom) in NVS
    void saveLimit(bool top, uint32_t us)
    {
        us = clampUs(us);
        (top ? topUs_ : bottomUs_) = us;
        nvs_handle_t h;
        if (nvs_open("motor_ns", NVS_READWRITE, &h) == ESP_OK) {
            nvs_set_u32(h, top ? topKey_ : botKey_, us);
            nvs_commit(h);
            nvs_close(h);
        }
        ESP_LOGI(name_, "%s set to %lu us", top ? "Top" : "Bottom", (unsigned long)us);
    }

private:
    enum class Mode { Hold, Move, BobApproach, Bob, Raw };
    struct Command {
        volatile Mode mode;
        uint32_t seq; // bumped by every command
        float from, to, lo, hi;
        uint32_t durMs, period, rawUs;
        TickType_t start;
    };

    Pca9685& pca_;
    uint8_t channel_;
    const char* botKey_;
    const char* topKey_;
    float restPos_;
    uint32_t minMsPerPercent_;
    const char* name_;
    uint32_t bottomUs_ = ANGEL_DEFAULT_BOTTOM_US;
    uint32_t topUs_ = ANGEL_DEFAULT_TOP_US;
    volatile float pos_ = 0;
    uint32_t lastUs_ = 0;
    Command cmd_ {};
    portMUX_TYPE lock_ = portMUX_INITIALIZER_UNLOCKED;

    static float clampPos(float p) { return p < 0 ? 0 : (p > 100 ? 100 : p); }
    static uint32_t clampUs(uint32_t us)
    {
        return us < ANGEL_PULSE_MIN_US ? ANGEL_PULSE_MIN_US : (us > ANGEL_PULSE_MAX_US ? ANGEL_PULSE_MAX_US : us);
    }
    static float ease(float t) { return (1.0f - cosf((float)M_PI * t)) / 2.0f; } // 0..1, slow at both ends

    uint32_t pulseFor(float pos) const
    {
        return (uint32_t)lroundf((float)bottomUs_ + ((float)topUs_ - (float)bottomUs_) * pos / 100.0f);
    }
    float posFor(uint32_t us) const
    {
        if (topUs_ == bottomUs_)
            return 0;
        return clampPos(100.0f * ((float)us - (float)bottomUs_) / ((float)topUs_ - (float)bottomUs_));
    }

    void writePulse(uint32_t us)
    {
        if (us == lastUs_)
            return;
        lastUs_ = us;
        pca_.setPulseUs(channel_, us);
    }

    static void taskEntry(void* p) { static_cast<AngelServo*>(p)->task(); }

    void task()
    {
        while (true) {
            portENTER_CRITICAL(&lock_);
            Command c = cmd_;
            portEXIT_CRITICAL(&lock_);

            uint32_t elapsed = (xTaskGetTickCount() - c.start) * portTICK_PERIOD_MS;
            uint32_t us;
            float pos = pos_;
            switch (c.mode) {
            case Mode::Raw:
                us = c.rawUs;
                break;
            case Mode::Hold:
                pos = c.to;
                us = pulseFor(pos);
                break;
            case Mode::Move:
            case Mode::BobApproach: {
                float t = elapsed >= c.durMs ? 1.0f : (float)elapsed / (float)c.durMs;
                pos = c.from + (c.to - c.from) * ease(t);
                if (t >= 1.0f)
                    finishSegment(c);
                us = pulseFor(pos);
                break;
            }
            case Mode::Bob: {
                // starts at hi (t = 0), down to lo at half a period, back up
                float phase = 2.0f * (float)M_PI * (float)(elapsed % c.period) / (float)c.period;
                pos = c.lo + (c.hi - c.lo) * (1.0f + cosf(phase)) / 2.0f;
                us = pulseFor(pos);
                break;
            }
            default:
                us = lastUs_;
            }
            if (c.mode != Mode::Raw)
                pos_ = pos;
            writePulse(us);
            vTaskDelay(pdMS_TO_TICKS(20)); // one servo frame
        }
    }

    // A move or bob approach reached its end: switch to hold / bob, unless a new command came in meanwhile
    void finishSegment(const Command& c)
    {
        portENTER_CRITICAL(&lock_);
        if (cmd_.seq == c.seq) {
            if (c.mode == Mode::Move) {
                cmd_.mode = Mode::Hold;
            } else {
                cmd_.mode = Mode::Bob;
                cmd_.start = xTaskGetTickCount();
            }
        }
        portEXIT_CRITICAL(&lock_);
    }

    void loadLimits()
    {
        nvs_handle_t h;
        if (nvs_open("motor_ns", NVS_READONLY, &h) != ESP_OK)
            return;
        uint32_t us;
        if (nvs_get_u32(h, botKey_, &us) == ESP_OK && us >= ANGEL_PULSE_MIN_US && us <= ANGEL_PULSE_MAX_US)
            bottomUs_ = us;
        if (nvs_get_u32(h, topKey_, &us) == ESP_OK && us >= ANGEL_PULSE_MIN_US && us <= ANGEL_PULSE_MAX_US)
            topUs_ = us;
        nvs_close(h);
    }
};

#endif // ANGEL_SERVO_HPP
