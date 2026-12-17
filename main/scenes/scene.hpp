#ifndef SCENE_HPP
#define SCENE_HPP

#include "../actuators/dfplayer.hpp"
#include "../actuators/lights.hpp"
#include "nvs.h"
#include <algorithm>
#include <atomic>

class Scene {
public:
    virtual ~Scene() = default;
    virtual void play() = 0;
    Scene(Lights& strip, DFPlayer& dfplayer, Motors& motors)
        : strip(strip)
        , player(dfplayer)
        , motors(motors)
    {
    }
    // Music volume for all scenes (DFPlayer 0..30), set from the web page and kept in NVS. A
    // playing scene picks a change up within a frame.
    static constexpr int MAX_VOLUME = 30;
    static int getMasterVolume() { return masterVolume_; }
    static void setMasterVolume(int v)
    {
        v = std::clamp(v, 0, MAX_VOLUME);
        masterVolume_ = v;
        nvs_handle_t h;
        if (nvs_open("scene_ns", NVS_READWRITE, &h) == ESP_OK) {
            nvs_set_u8(h, "volume", (uint8_t)v);
            nvs_commit(h);
            nvs_close(h);
        }
    }
    static void loadMasterVolume()
    {
        nvs_handle_t h;
        if (nvs_open("scene_ns", NVS_READONLY, &h) == ESP_OK) {
            uint8_t v;
            if (nvs_get_u8(h, "volume", &v) == ESP_OK)
                masterVolume_ = std::min<int>(v, MAX_VOLUME);
            nvs_close(h);
        }
    }

    // Stop is a request: the scene notices it (cancelled()), wraps up with stop() and returns
    // by itself. Its task is never killed: that could leave the LED strip, the DFPlayer UART or
    // the I2C bus locked forever.
    void requestCancel() { cancel_ = true; }
    void resetCancel() { cancel_ = false; }
    bool cancelled() const { return cancel_; }

    void stop()
    {
        // Fade out the volume when the scene was stopped halfway; at the end of the song the music
        // is over already, so stop right away
        if (cancelled()) {
            for (int vol = player.getVolume(); vol > 0; vol -= 2) {
                player.setVolume(vol);
                wait(50); // small delay for smooth fade
            }
        }
        player.stop();

        // Fade out lights
        for (int brightness = 100; brightness >= 0; brightness -= 10) {
            strip.setBrightness(brightness); // You need to implement setBrightness in Lights
            wait(30);
        }
        strip.turnOff();

        // Angel floats back to its rest position while the motors slow down
        motors.getAngel().park(3000);
        for (int i = 0; i < Motors::armCount(); ++i)
            motors.getArm(i).park(1500); // grandma's arms down

        // Smoothly slow all running motors (and the ice track) to a stop
        bool anyRunning;
        int steps = 0;
        do {
            anyRunning = false;
            DcMotor& tt = motors.getTtMotor();
            if (tt.getSpeed() != 0) {
                int s = tt.getSpeed();
                tt.setSpeed(s > 0 ? std::max(0, s - 5) : std::min(0, s + 5));
                anyRunning = true;
            }
            for (int i = 0; i < Motors::count(); ++i) {
                Motor& motor = motors.getMotor(i);
                int currentSpeed = motor.getSpeed();
                // step towards 0 and land on it exactly (speeds aren't always multiples of 5)
                if (currentSpeed > 0) {
                    motor.setSpeed(std::max(0, currentSpeed - 5));
                    anyRunning = true;
                } else if (currentSpeed < 0) {
                    motor.setSpeed(std::min(0, currentSpeed + 5));
                    anyRunning = true;
                }
            }
            wait(100);
        } while (anyRunning && ++steps < 50); // never more than 5 s
        for (int i = 0; i < Motors::count(); ++i)
            motors.getMotor(i).stop();
        motors.getTtMotor().stop();

        // The angel and grandma's arms finish their way back on their own (own task), and the
        // between-scenes task keeps them parked: no waiting here, the buttons are free right away
    }

protected:
    std::atomic<bool> cancel_ { false };
    Lights& strip;
    DFPlayer& player;
    static inline std::atomic<int> masterVolume_ { 25 };
    Motors& motors;
};

#endif // SCENE_HPP
