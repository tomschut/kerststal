#ifndef SCENE_HPP
#define SCENE_HPP

#include "../actuators/dfplayer.hpp"
#include "../actuators/lights.hpp"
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
    // Stop is a request: the scene notices it (cancelled()), wraps up with stop() and returns
    // by itself. Its task is never killed: that could leave the LED strip, the DFPlayer UART or
    // the I2C bus locked forever.
    void requestCancel() { cancel_ = true; }
    void resetCancel() { cancel_ = false; }
    bool cancelled() const { return cancel_; }

    void stop()
    {
        // Fade out volume
        for (int vol = player.getVolume(); vol > 0; vol -= 2) {
            player.setVolume(vol);
            wait(50); // small delay for smooth fade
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

        for (int i = 0; i < 40 && motors.getAngel().isMoving(); ++i)
            wait(100); // let the angel arrive (max 4 s)
        wait(500);
    }

protected:
    std::atomic<bool> cancel_ { false };
    Lights& strip;
    DFPlayer& player;
    Motors& motors;
};

#endif // SCENE_HPP
