// Base for the music-synced scenes (Kerststal 2026).
// Everything runs on the song clock: the track starts, then frames are drawn every FRAME_MS and
// each frame computes the LEDs from the song time. Effects never drift away from the music,
// however long a frame takes. Motors (ice track, snowman) ramp smoothly, updated every frame.
#ifndef SHOW_SCENE_HPP
#define SHOW_SCENE_HPP

#include "../actuators/motors.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "scene.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <tuple>
#include <vector>

using Rgb = std::tuple<uint8_t, uint8_t, uint8_t>;

// A part of the stal: LEDs from..to (inclusive) on the strip
struct Zone {
    int from, to;
    constexpr int len() const { return to - from + 1; }
};

// LED positions on the strip (remeasured 16 Dec 2026). Every LED is in a zone.
namespace zones {
constexpr Zone ROOF { 50, 135 };
constexpr Zone ROOF_DIAGONAL { 50, 77 };
constexpr Zone ROOF_FRONT { 78, 100 };
constexpr Zone ROOF_SIDE { 101, 109 };
constexpr Zone ROOF_BACK { 110, 135 };
constexpr Zone TREE { 179, 197 };
constexpr Zone BEHIND_TREE { 145, 149 };
constexpr Zone GRANDMA { 150, 158 };     // "oma": the printed grandma, left front (overlaps FRONT)
constexpr Zone FRONT { 154, 171 };       // front, at the bottom
constexpr Zone RIGHT_FRONT { 172, 178 }; // "rechtsvoor"
constexpr Zone ICE { 198, 217 };         // the ice rink with the skaters
constexpr Zone NATIVITY { 0, 5 };        // the nativity scene, left at the back
constexpr Zone JESUS { 2, 3 };           // baby Jesus, inside the nativity
constexpr Zone KINGS { 30, 42 };         // the three kings
constexpr Zone KING[] = { { 30, 33 }, { 34, 38 }, { 39, 42 } };
constexpr Zone SNOWMAN { 218, 236 };     // the turning snowman (snowman motor)
constexpr Zone GROUND_SNOWMAN { 6, 29 }; // the snowman on the ground: does not move
constexpr Zone LEFT { 136, 144 };        // left vertical, 136 at the top
constexpr Zone RIGHT { 43, 49 };         // right vertical, 49 at the top
constexpr Zone FRAME[] = { LEFT, RIGHT, BEHIND_TREE, GRANDMA, FRONT, RIGHT_FRONT }; // the edges of the stal
}

class ShowScene : public Scene {
public:
    using Scene::Scene;

protected:
    static constexpr int FRAME_MS = 40; // 25 frames per second

    // DFPlayer track numbers as the player counts them on the current SD card (it counts in copy
    // order, not by filename). Checked by ear: 1 André, 2 Grandma, 3 Snowman. If the card is re-copied and songs come out
    // mixed up, change these numbers.
    // DFPlayer track index (order on the SD card, not the file name; checked by ear)
    static constexpr uint16_t TRACK_SNOWMAN = 3;           // file 001.mp3
    static constexpr uint16_t TRACK_GRANDMA = 2;           // file 002.mp3
    static constexpr uint16_t TRACK_WINTER_WONDERLAND = 1; // file 003.mp3

    // Lowest TT speed at which the ice track keeps going with the skaters on it: below this it
    // stalls after a second or two. Scene speeds 1..100 are mapped onto ICE_MIN_SPEED..100.
    // Find it on /test with the ice track slider and set it here.
    static constexpr int ICE_MIN_SPEED = 70;

    // Start the song at the volume set on the web page, times `gain` for songs that are mixed
    // quieter (1.2 = 20 % louder, capped at the player's max); the song clock starts with it
    void startSong(uint16_t track, float gain = 1.0f)
    {
        shown_.clear(); // the fade limiter starts from what the strip shows now
        gain_ = gain;
        volume_ = songVolume();
        player.setVolume(volume_);
        player.playTrack(track);
        t0_ = xTaskGetTickCount();
        initRamp(tt_, motors.getTtMotor().getSpeed());
        initRamp(snowman_, motors.getSnowmanMotor().getSpeed());
    }

    int songMs() const { return (int)((xTaskGetTickCount() - t0_) * portTICK_PERIOD_MS); }

    // How far Oma's arms are up, 0..1: 0 below 40 %, 1 at the top (the higher arm counts), eased.
    // Follows the real servo positions, so a light driven by it moves with her arms.
    float omaArmsUp()
    {
        float p = std::max(motors.getArm(0).getPosition(), motors.getArm(1).getPosition());
        float x = std::clamp((p - 40.0f) / 60.0f, 0.0f, 1.0f);
        return x * x * (3.0f - 2.0f * x);
    }

    // Ice track (TT motor) and snowman speed: ramp from where they are to `speed` in `ms`
    void iceTrackTo(int speed, int ms = 0) { setRamp(tt_, speed, ms); }
    void snowmanTo(int speed, int ms = 0) { setRamp(snowman_, speed, ms); }

    // Draw frames until song time endMs. frame(t) sets the LEDs for song time t (ms); refresh is done here.
    template <typename F> void runUntil(int endMs, F frame)
    {
        TickType_t last = xTaskGetTickCount();
        while (true) {
            int t = songMs();
            if (t >= endMs || cancelled())
                break;
            applyRamps(t);
            if (songVolume() != volume_) { // turned up or down on the web page
                volume_ = songVolume();
                player.setVolume(volume_);
            }
            keep_.assign(n(), 0);
            fast_.assign(n(), 0);
            frame(t);
            limitChanges();
            strip.refresh();
            vTaskDelayUntil(&last, pdMS_TO_TICKS(FRAME_MS));
        }
    }

    // --- LED helpers ---

    int n() const { return strip.numLEDs; }

    // Set LED i from float channels (0..255, clamped)
    void px(int i, float r, float g, float b)
    {
        strip.setLed(i, Rgb(clamp8(r), clamp8(g), clamp8(b)), 255, false);
    }
    void px(int i, const Rgb& c, float k = 1.0f)
    {
        px(i, std::get<0>(c) * k, std::get<1>(c) * k, std::get<2>(c) * k);
    }
    void fill(const Rgb& c, float k = 1.0f)
    {
        for (int i = 0; i < n(); ++i)
            px(i, c, k);
    }
    void clear() { fill(Rgb(0, 0, 0)); }

    // This frame, LEDs in the zone may light up faster (120 ms instead of 500 ms; fading stays slow):
    // for moving figures, which then get a soft trail. Not for whole-zone flashes.
    void fastRise(const Zone& z)
    {
        for (int i = z.from; i <= z.to && i < (int)fast_.size(); ++i)
            fast_[i] = 1;
    }

    // This frame, show the zone's colours as drawn: no extra colour added (for whites)
    void keepColour(const Zone& z)
    {
        for (int i = z.from; i <= z.to && i < (int)keep_.size(); ++i)
            keep_[i] = 1;
    }

    // --- Zones ---

    void zfill(const Zone& z, const Rgb& c, float k = 1.0f)
    {
        for (int i = z.from; i <= z.to && i < n(); ++i)
            px(i, c, k);
    }
    void zadd(const Zone& z, const Rgb& c, float k)
    {
        for (int i = z.from; i <= z.to; ++i)
            add(i, c, k);
    }
    void frameFill(const Rgb& c, float k)
    {
        for (const Zone& z : zones::FRAME)
            zfill(z, c, k);
    }
    // Snow falling down both verticals: soft flakes drifting from top to bottom over a background.
    // fallMs = time for a flake to fall the whole height; k = overall level.
    void snowfall(int t, const Rgb& flake, const Rgb& bg, float k, int fallMs = 2400)
    {
        auto draw = [&](int i, float h) { // h = 0 at the top .. 1 at the bottom
            float b = 0.0f;
            for (int f = 0; f < 3; ++f) {
                float pos = fmodf((float)t / fallMs + f / 3.0f, 1.0f) * 1.3f - 0.15f; // flake height
                float d = fabsf(h - pos) / 0.2f;
                if (d < 1.0f)
                    b = std::max(b, 0.5f + 0.5f * cosf((float)M_PI * d));
            }
            px(i, mix(bg, flake, b), k * (0.35f + 0.65f * b));
        };
        for (int i = zones::RIGHT.from; i <= zones::RIGHT.to; ++i)
            draw(i, (float)(zones::RIGHT.to - i) / (zones::RIGHT.len() - 1));
        // the left one drifts a bit behind, so the two sides don't fall in step
        for (int i = zones::LEFT.from; i <= zones::LEFT.to; ++i)
            draw(i, fmodf((float)(i - zones::LEFT.from) / (zones::LEFT.len() - 1) + 0.0f, 1.0f));
    }

    // The nativity scene: a warm candle glow that breathes slowly (no flicker), level 0..1.
    // `colour` defaults to warm amber.
    void nativity(int t, float level, const Rgb& colour = Rgb(255, 120, 25))
    {
        zeach(zones::NATIVITY, [&](int i, float u) {
            float breathe = 0.85f + 0.15f * sinf(2.0f * (float)M_PI * ((float)t / 3500.0f + u * 0.5f));
            px(i, colour, level * breathe);
        });
    }

    // Baby Jesus: a soft golden-white glow, kept white (no colour boost). Draw it after the nativity.
    void jesus(int t, float level)
    {
        float breathe = 0.9f + 0.1f * sinf(2.0f * (float)M_PI * (float)t / 4000.0f);
        zfill(zones::JESUS, Rgb(255, 215, 150), level * breathe);
        keepColour(zones::JESUS);
    }

    // Full-colour hue, h = 0..1 round the colour wheel (red, yellow, green, cyan, blue, magenta)
    static Rgb hue(float h)
    {
        h = (h - floorf(h)) * 6.0f;
        float x = h - floorf(h);
        switch ((int)h) {
        case 0: return Rgb(255, (uint8_t)(255 * x), 0);
        case 1: return Rgb((uint8_t)(255 * (1 - x)), 255, 0);
        case 2: return Rgb(0, 255, (uint8_t)(255 * x));
        case 3: return Rgb(0, (uint8_t)(255 * (1 - x)), 255);
        case 4: return Rgb((uint8_t)(255 * x), 0, 255);
        default: return Rgb(255, 0, (uint8_t)(255 * (1 - x)));
        }
    }

    // Colour snakes: `count` snakes looping through the zone, each a run of rainbow colours with a
    // bright head and a fading tail. lapMs = time for one lap, dir = 1 or -1. Snakes may move fast
    // (fastRise), the background stays as drawn.
    void snakes(const Zone& z, int t, int count, float len, int lapMs, float k, int dir = 1, float hueShift = 0.0f)
    {
        float L = (float)z.len();
        for (int sn = 0; sn < count; ++sn) {
            float head = fmodf((float)t / lapMs + (float)sn / count, 1.0f) * L;
            if (dir < 0)
                head = L - 1 - head;
            for (int j = 0; j < z.len(); ++j) {
                float d = (head - j) * dir;              // distance behind the head
                if (d < 0)
                    d += L;                              // wrap round
                if (d >= len)
                    continue;
                float level = 1.0f - d / len;
                Rgb c = hue(hueShift + (float)sn / count + d / (len * 3.0f) + (float)t / 8000.0f);
                add(z.from + j, c, k * level * level);
            }
        }
        fastRise(z);
    }

    // The three kings, each in his own colour (gold, royal purple, deep red), breathing slowly
    // out of step with each other
    void kings(int t, float level)
    {
        const Rgb colours[] = { Rgb(255, 160, 20), Rgb(140, 0, 255), Rgb(220, 0, 40) };
        for (int k = 0; k < 3; ++k) {
            float breathe = 0.8f + 0.2f * sinf(2.0f * (float)M_PI * ((float)t / 3000.0f + k / 3.0f));
            zfill(zones::KING[k], colours[k], level * breathe);
        }
    }

    // Calls f(i, u) for every LED in the zone, u = 0..1 along it
    template <typename F> void zeach(const Zone& z, F f)
    {
        for (int i = z.from; i <= z.to && i < n(); ++i)
            f(i, z.len() > 1 ? (float)(i - z.from) / (z.len() - 1) : 0.0f);
    }

    // --- Timing envelopes (all in song ms) ---

    // 0 before a, 1 after b, smooth in between
    static float ramp(int t, int a, int b)
    {
        if (t <= a)
            return 0.0f;
        if (t >= b)
            return 1.0f;
        float x = (float)(t - a) / (b - a);
        return x * x * (3.0f - 2.0f * x);
    }
    // A hit on a sung word: up in 60 ms to 1 at `at`, then dies away (decayMs = time to ~1/3)
    static float hit(int t, int at, int decayMs)
    {
        if (t < at - 60)
            return 0.0f;
        if (t < at)
            return (float)(t - at + 60) / 60.0f;
        return expf(-(float)(t - at) / decayMs);
    }
    // 1 between a and b, with fades of fadeMs on both sides
    static float window(int t, int a, int b, int fadeMs)
    {
        return ramp(t, a - fadeMs, a) * (1.0f - ramp(t, b, b + fadeMs));
    }

    // Add light on top of what an LED already shows this frame
    void add(int i, const Rgb& c, float k)
    {
        if (i < 0 || i >= n())
            return;
        Rgb cur = strip.getColor(i);
        px(i, std::get<0>(cur) + std::get<0>(c) * k, std::get<1>(cur) + std::get<1>(c) * k,
            std::get<2>(cur) + std::get<2>(c) * k);
    }

    static Rgb mix(const Rgb& a, const Rgb& b, float k)
    {
        return Rgb(clamp8(std::get<0>(a) + (std::get<0>(b) - std::get<0>(a)) * k),
            clamp8(std::get<1>(a) + (std::get<1>(b) - std::get<1>(a)) * k),
            clamp8(std::get<2>(a) + (std::get<2>(b) - std::get<2>(a)) * k));
    }

    // Beat phase 0..1 (0 = on the beat) and beat number, for a song with this beat grid
    static float beatPhase(int t, int firstBeatMs, int beatMs)
    {
        int d = t - firstBeatMs;
        if (d < 0)
            d += beatMs * (1 + (-d) / beatMs);
        return (float)(d % beatMs) / (float)beatMs;
    }
    static int beatIndex(int t, int firstBeatMs, int beatMs)
    {
        return t < firstBeatMs ? -1 : (t - firstBeatMs) / beatMs;
    }

    // Repeatable pseudo-random number for (a, b): same input, same LED pattern every frame
    static uint32_t hash(uint32_t a, uint32_t b = 0)
    {
        uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u;
        h ^= h >> 15;
        h *= 0x2C1B3C6Du;
        h ^= h >> 12;
        h *= 0x297A2D39u;
        h ^= h >> 15;
        return h;
    }

    // Sparkle at LED i: 0..1, flares up and fades within periodMs. `chance` = share of LEDs that
    // sparkle per period. Each LED has its own offset so they don't all flash together.
    static float twinkle(int i, int t, int periodMs, float chance, uint32_t seed = 0)
    {
        int tt = t + (int)(hash(i, seed) % (uint32_t)periodMs);
        int slot = tt / periodMs;
        if ((hash(i, slot * 31u + seed) % 1000u) >= (uint32_t)(chance * 1000.0f))
            return 0.0f;
        float age = (float)(tt % periodMs) / (float)periodMs;
        return age < 0.15f ? age / 0.15f : 1.0f - (age - 0.15f) / 0.85f; // quick rise, slow fade
    }

private:
    // No blinking, whatever a scene draws: every LED channel may change at most MAX_STEP per frame,
    // so off -> full takes at least FADE_MIN_MS. Hard flashes become soft fades (photosensitivity:
    // keep well below 3 flashes per second).
    static constexpr int FADE_MIN_MS = 500;
    static constexpr float MAX_STEP = 255.0f * FRAME_MS / FADE_MIN_MS;
    std::vector<float> shown_;
    std::vector<uint8_t> keep_; // per LED: 1 = skip saturate() this frame
    std::vector<uint8_t> fast_; // per LED: 1 = may rise faster this frame (moving figures)
    static constexpr float FAST_RISE_STEP = 255.0f * FRAME_MS / 120;

    void limitChanges()
    {
        if ((int)shown_.size() != n() * 3) {
            shown_.assign(n() * 3, 0.0f);
            for (int i = 0; i < n(); ++i) { // start from what the strip shows now
                Rgb c = strip.getColor(i);
                shown_[i * 3] = std::get<0>(c);
                shown_[i * 3 + 1] = std::get<1>(c);
                shown_[i * 3 + 2] = std::get<2>(c);
            }
        }
        for (int i = 0; i < n(); ++i) {
            Rgb c = strip.getColor(i);
            float want[3] = { (float)std::get<0>(c), (float)std::get<1>(c), (float)std::get<2>(c) };
            if (i >= (int)keep_.size() || !keep_[i])
                saturate(want);
            for (int k = 0; k < 3; ++k) {
                float& v = shown_[i * 3 + k];
                float d = want[k] - v;
                float up = (i < (int)fast_.size() && fast_[i]) ? FAST_RISE_STEP : MAX_STEP;
                v += d > up ? up : (d < -MAX_STEP ? -MAX_STEP : d);
            }
            px(i, shown_[i * 3], shown_[i * 3 + 1], shown_[i * 3 + 2]);
        }
    }

    // More colour: take most of the white out of every colour, keeping its brightness. Pale and
    // white tones become clear colours (white-blue -> sky blue, warm white -> orange).
    static void saturate(float c[3])
    {
        float mx = std::max(c[0], std::max(c[1], c[2]));
        float mn = std::min(c[0], std::min(c[1], c[2]));
        if (mx <= 0.0f)
            return;
        float cut = 0.7f * mn;
        float scale = mx / (mx - cut);
        for (int k = 0; k < 3; ++k)
            c[k] = (c[k] - cut) * scale;
    }

    struct Ramp {
        int from, to, start, dur, last;
    };
    TickType_t t0_ = 0;
    Ramp tt_ {}, snowman_ {};
    int volume_ = 0;
    float gain_ = 1.0f;
    int songVolume() const { return std::min(MAX_VOLUME, (int)lroundf(getMasterVolume() * gain_)); }

    static uint8_t clamp8(float v) { return v <= 0 ? 0 : (v >= 255 ? 255 : (uint8_t)v); }

    void initRamp(Ramp& r, int speed) { r = { speed, speed, 0, 0, speed }; }

    // Scene speed (-100..100) -> motor speed: anything non-zero gets at least ICE_MIN_SPEED
    static int iceSpeed(int v)
    {
        if (v == 0)
            return 0;
        int m = ICE_MIN_SPEED + (std::abs(v) - 1) * (100 - ICE_MIN_SPEED) / 99;
        return v > 0 ? m : -m;
    }

    void setRamp(Ramp& r, int speed, int ms)
    {
        int t = songMs();
        r.from = rampValue(r, t);
        r.to = speed;
        r.start = t;
        r.dur = ms;
    }

    static int rampValue(const Ramp& r, int t)
    {
        if (r.dur <= 0 || t >= r.start + r.dur)
            return r.to;
        return r.from + (r.to - r.from) * (t - r.start) / r.dur;
    }

    void applyRamps(int t)
    {
        int v = rampValue(tt_, t);
        if (v != tt_.last) {
            tt_.last = v;
            motors.getTtMotor().setSpeed(iceSpeed(v));
        }
        v = rampValue(snowman_, t);
        if (v != snowman_.last) {
            snowman_.last = v;
            motors.getSnowmanMotor().setSpeed(v);
        }
    }
};

#endif // SHOW_SCENE_HPP
