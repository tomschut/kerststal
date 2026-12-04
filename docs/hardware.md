# Kerststal hardware notes

Status 2026-12-04.

## Board

ESP32 DOIT DevKit V1, **30 pins**. Seen from the top, USB connector at the bottom:

```
              ┌──────────┐
         EN  ─┤          ├─ D23   free (planned: DC motor PWM)
 VP  (36)    ─┤          ├─ D22   button 3
 VN  (39)    ─┤          ├─ TX0
 D34         ─┤          ├─ RX0
 D35         ─┤          ├─ D21   LED 3
 D32  SDA    ─┤          ├─ D19   LED 1
 D33  free   ─┤          ├─ D18   button 1
 D25  SCL    ─┤          ├─ D5    button 2
 D26  free   ─┤          ├─ TX2
 D27  LED strip          ├─ RX2
 D14  DFPlayer TX → ESP  ├─ D4    LED 2
 D12         ─┤          ├─ D2
 D13  ESP → DFPlayer RX  ├─ D15
 GND         ─┤          ├─ GND
 VIN  (5 V)  ─┤   USB    ├─ 3V3
              └──────────┘
```

SDA and SCL are not next to each other or to the LED strip (D27).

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
- Servo channels: 0 angel, 1 nativity, 2 tree, 3 shepherd.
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
**Save as zero**. Zero points are stored in NVS (namespace `motor_ns`, keys `zero0..3`);
the default is 1520 µs.

## DFPlayer

- Runs on **5 V** (VIN or the separate 5 V supply), not on the ESP's 3V3.
- Optional 1 kΩ in the ESP TX → DFPlayer RX line.
- A faulty or wrongly wired big capacitor on its supply dragged the whole 5 V rail down and
  made the PCA9685 fail on I2C (NACKs, SDA/SCL around 1 V). Electrolytics: stripe to GND,
  at least 10 V rating, 470–1000 µF is plenty.

## TT motor (planned, not built yet)

IRLZ44N as a low-side switch. Signal from **ESP D23**, power from **PCA9685 channel 4**
(V+ and GND of that column; its PWM pin stays unconnected).

IRLZ44N, printed side facing you, legs down: **G – D – S**.

```
 PCA ch4 V+ (5 V) ────┬────────────────┐
                      │                │
                   [motor] ║ 100 nF   UF5408  (stripe to V+)
                      │                │
 IRLZ44N D (middle) ──┴────────────────┘
 IRLZ44N S (right)  ──── PCA ch4 GND
 IRLZ44N G (left)   ──── 100 Ω ──── ESP D23
                    └─── 10 kΩ ──── GND
```

- **UF5408** flyback diode across the motor, stripe to V+. Without it the switch-off spike can
  kill the MOSFET.
- **100 nF** ceramic directly across the motor terminals (interference).
- **100 Ω** limits the current spike into the gate capacitance (protects the ESP pin).
- **10 kΩ** gate pull-down keeps the MOSFET off while the ESP boots, resets or is unplugged
  (a floating gate can turn it half on).
- Direction: swap the motor wires. Speed: PWM on D23 at ~1–20 kHz (LEDC).
- Why not PCA PWM: all PCA channels share one frequency, 50 Hz for the servos, which makes
  slow motor speeds jerky. PCA PWM is fine for on/off or fast only.

## Build and flash

```
idf.py -p /dev/ttyUSB0 build flash monitor
```

Exit the monitor with `Ctrl+]`. The IP address is logged as
`wifi: Connected to WiFi, IP Address: ...`.
