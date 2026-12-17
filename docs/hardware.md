# Kerststal hardware notes

Status 2026-12-04.

## Board

ESP32 DOIT DevKit V1, **30 pins**. Seen from the top, USB connector at the bottom:

```
              ┌──────────┐
         EN  ─┤          ├─ D23   TT motor IN1 (DRV8833)
 VP  (36)    ─┤          ├─ D22   button 2
 VN  (39)    ─┤          ├─ TX0
 D34         ─┤          ├─ RX0
 D35         ─┤          ├─ D21   LED 2
 D32  SDA    ─┤          ├─ D19   LED 3
 D33  free   ─┤          ├─ D18   button 1 (red)
 D25  SCL    ─┤          ├─ D5    button 3 (right)
 D26  free   ─┤          ├─ D17   free
 D27  LED strip          ├─ D16   free
 D14  DFPlayer TX → ESP  ├─ D4    LED 1
 D12         ─┤          ├─ D2    TT motor IN2 (DRV8833)
 D13  ESP → DFPlayer RX  ├─ D15
 GND         ─┤          ├─ GND
 VIN  (5 V)  ─┤   USB    ├─ 3V3
              └──────────┘
```

SDA and SCL are not next to each other or to the LED strip (D27).

## Buttons

| Button | GPIO | Scene | File | DFPlayer track (current card) |
|---|---|---|---|---|
| 1 (red) | D18 | Sia – Snowman | 001.mp3 | 3 |
| 2 | D22 | Grandma Got Run Over by a Reindeer (Reel Big Fish) | 002.mp3 | 2 |
| 3 (right) | D5 | André van Duin – Walking in a Winter Wonderland | 003.mp3 | 1 |

The MP3s are in `songs/`. The DFPlayer numbers tracks by the order they are on the SD card, not by
filename; on the current card the order is the other way round, so the firmware plays track 3 for
Snowman and track 1 for Winter Wonderland (`TRACK_*` in `main/scenes/show_scene.hpp`, checked by
ear). With a new card: copy them one at a time and set `TRACK_*` to match. The 2025 MP3s are in
`songs/oud/`.

## PCA9685 (servos)

| PCA9685 header | Connect to |
|---|---|
| GND | ESP GND |
| SCL | D25 |
| SDA | D32 |
| VCC | ESP **3V3** (logic supply, not VIN) |
| OE | nothing (held low on the board = outputs on) |
| V+ | nothing (servo power comes in on the screw terminal) |

- I2C address 0x40 (A0–A5 jumpers open), 400 kHz, 50 Hz PWM.
- Servo power: separate 5 V supply on the blue screw terminal. Put 470–1000 µF across it
  (stripe to GND).
- Servo channels: 0 angel (180° positional MG90S on a spool), 1 spinning snowman (continuous),
  2 grandma's left arm, 3 grandma's right arm (180° servos, 0 % = down, 100 % = up; limits set on
  /test, kept in NVS as `armL_bot/top`, `armR_bot/top`, defaults 1000 / 2000 µs).
- TT motor (DRV8833): the ice track with the skaters.
- Servo plugs: brown → GND, red → V+, orange → PWM.

### Power budget

| MG90S | Current |
|---|---|
| standing still | ~10 mA |
| spinning freely | ~150–250 mA |
| starting / blocked | up to ~700 mA |

Allow 0.5–0.7 A per running servo plus ~1 A for the TT motor: use a **3–4 A** 5 V supply.

### Zero points (test mode)

Browse to `http://<esp-ip>/test`, turn test mode on (scenes and buttons are blocked),
find the pulse where a servo stands still with the raw-pulse slider and press
**Save as zero**. Zero points are stored in NVS (namespace `motor_ns`, keys `zero1..3`, by
channel); the default is 1520 µs.

### Angel ends (test mode)

The angel is positional: 0 % = bottom, 100 % = top, and it rests at the top between scenes.
On the test page, move it with the raw-pulse slider (500–2500 µs) to its lowest point and press
**Set bottom**, then to its highest point and press **Set top**. Either order works, whichever
way the spool winds. Stored in NVS (`angel_bot`, `angel_top`); defaults are 1000 / 2000 µs.
At power-up the angel jumps straight to its rest position (the PCA has no pulse before that).

## DFPlayer

- Runs on **5 V** (VIN or the separate 5 V supply), not on the ESP's 3V3.
- Optional 1 kΩ in the ESP TX → DFPlayer RX line.
- A faulty or wrongly wired big capacitor on its supply dragged the whole 5 V rail down and
  made the PCA9685 fail on I2C (NACKs, SDA/SCL around 1 V). Electrolytics: stripe to GND,
  at least 10 V rating, 470–1000 µF is plenty.

## TT motor (planned, not built yet)

Driven by a **DRV8833** (one channel, A). It replaces the earlier IRLZ44N plan: no MOSFET,
flyback diode or gate resistors needed, and direction is set in software.

| DRV8833 | Connect to |
|---|---|
| AIN1 / IN1 | ESP **D23** |
| AIN2 / IN2 | ESP **D2** (also drives the on-board blue LED, so it glows while the motor runs) |
| VCC / VM | **+5 V**: the PCA9685 blue screw terminal (same supply), not the ESP's VIN |
| GND | supply GND, shared with the ESP GND |
| AOUT1 / AOUT2 | motor wires |
| nSLEEP / EEP / STBY | ESP **3V3** (if the board has it; low = chip asleep) |
| BIN1/2, BOUT1/2, ULT / nFAULT | not connected |

- **100 nF** ceramic directly across the motor terminals (interference).
- The inputs have internal pull-downs, so the motor stays off while the ESP boots or resets.
- VM 2.7–10.8 V, about 1.5 A per channel: plenty for a TT motor (~1 A stalled).

| IN1 (D23) | IN2 (D2) | Motor |
|---|---|---|
| PWM | 0 | forward, speed = duty cycle |
| 0 | PWM | reverse |
| 0 | 0 | coast |
| 1 | 1 | brake |

Both pins are low during boot (D2 is a strapping pin but defaults low), so the motor stays off
until the firmware starts.

Firmware: `DcMotor` in `main/actuators/dc_motor.hpp`, reached as `motors.getTtMotor()`.
`setSpeed(-100..100)`, `stop()` (coast), `brake()`. LEDC timer 1, channels 0/1, 20 kHz, 10 bit.
Speed 1 starts at 30 % duty (`DC_MOTOR_MIN_PCT`), below that a TT motor stalls.
Slow decay: one input held high, the other PWMs inverted (braked during the off-time). Fast
decay at 20 kHz only got the motor turning from speed ~58 (~70 % duty).

Test: `http://<esp-ip>/test`, turn test mode on, then use the **TT motor** card (speed slider,
slow/full forward and reverse, stop = coast, brake). `POST /test/tt?speed=-100..100` or `?brake=1`.

PWM with LEDC at ~20 kHz (smooth at low speed, no audible whine). Not on the PCA9685: all its
channels share one frequency, 50 Hz for the servos, which makes slow motor speeds jerky.

## Build and flash

```
idf.py -p /dev/ttyUSB0 build flash monitor
```

Exit the monitor with `Ctrl+]`. The IP address is logged as
`wifi: Connected to WiFi, IP Address: ...`.
