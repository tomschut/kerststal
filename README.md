# Kerststal 2026

## 🎄 Fijne feestdagen! 🎄

Namens ons allemaal, fijne feestdagen!
We hopen dat jij het kijken en luisteren net zo leuk vindt als wij het bouwen vonden. Probeer vooral alle knoppen!

Welkom bij het Kerststal 2026 project!
Deze kerststal is een experimenteel, creatief en vooral gezellig project. Veel plezier met bouwen en beleven!

---

## Introduction

An interactive nativity scene driven by an ESP32. Three buttons (or the web page, or Home Assistant)
each start a scene: a song from the DFPlayer with lights and motors that follow the music and the
lyrics. Between scenes the stal glows softly.

## The scenes

| Button | Scene | Song (SD card) |
|---|---|---|
| 1 | **Snowman**: tender and wintry; snow drifts down the roof, the snowman turns, every sung word lights its own part | Sia – Snowman (`001.mp3`) |
| 2 | **Grandma Got Run Over**: a ska party; grandma is run over by the reindeer on the bottom row, colour snakes, the angel dives and soars | Reel Big Fish – Grandma Got Run Over by a Reindeer (`002.mp3`) |
| 3 | **Winter Wonderland**: a pink candyfloss winter; a sleigh with bells rides round the whole stal, the bell swings on every "bim bam" | André van Duin – Walking in a Winter Wonderland (`003.mp3`) |

- Press the outer two buttons (1 and 3) together to stop a scene.
- The cues come from a word-level transcription of each song: see `docs/lyrics_light_plan.md`.

**SD card:** the DFPlayer numbers tracks in the order they were copied onto the card, not by
filename. The track numbers per song are in `main/scenes/show_scene.hpp` (`TRACK_*`).

## Lights

One WS2812 strip of 237 LEDs on D27, split into parts of the stal (`zones` in
`main/scenes/show_scene.hpp`): roof, tree, turning snowman, ground snowman, ice rink, nativity, baby
Jesus, the three kings, and the frame (verticals, behind the tree, oma, front, right front).

- No blinking: every LED fades from off to full in at least half a second (moving figures may rise
  faster and leave a trail).
- The LED driver's interrupt runs on core 1, away from WiFi; on core 0 WiFi garbled frames into
  short flashes.

## Motors

| Motor | Driver | Notes |
|---|---|---|
| Angel | PCA9685 channel 0, MG90S on a spool | 0–100 % between calibrated ends, eased, speed-limited so it doesn't bounce on its line |
| Snowman | PCA9685 channel 2, continuous servo | turns along with the music |
| Ice track (skaters) | TT motor via DRV8833 on D23/D2 | ramps smoothly; there is a minimum speed below which it stalls |

## Wiring

| What | ESP32 pin |
|---|---|
| Buttons 1/2/3 (red left, blue middle, right) | D18 / D22 / D5 (to GND, internal pull-up) |
| Button LEDs 1/2/3 | D19 / D21 / D4 |
| LED strip data | D27 |
| PCA9685 (servos) | SDA D32, SCL D25 |
| TT motor (DRV8833) | IN1 D23, IN2 D2 |
| DFPlayer | ESP TX D13 → DFPlayer RX, DFPlayer TX → ESP RX D14 |

Servos and the TT motor run on a separate 5 V supply (3–4 A). Always use a **common GND**.
More detail in `docs/hardware.md`.

## Web pages

The ESP32 is at **http://192.168.3.24**: it gets that address via DHCP from a static lease on the OpenWrt router (MAC d4:e9:f4:ed:9b:04, see `tools/openwrt_reserve_kerststal.sh`), and announces itself to the router every 20 s so it never drops out.

- `/`: start and stop scenes, status and play counts
- `/test`: motor test mode (servo zero points, angel ends, ice track)
- `/test/leds`: LED test (light any range in any colour, to find positions)

## Home Assistant and MQTT

- Home Assistant starts scenes and reads the status over HTTP: `docs/home_assistant.yaml`.
- The ESP32 publishes the scene index (`0` Snowman, `1` Grandma, `2` Winter Wonderland) to
  `nativity/scenePlay` when a scene starts. MQTT is off in test mode. See `docs/mqtt_handover.md`.
- WiFi and MQTT settings (including passwords) live in `main/config.cmake`, which is not in git.

## Building

```sh
source ~/.espressif/tools/activate_idf_v6.1.sh
idf.py build
idf.py -p /dev/ttyUSB0 flash
```

Over WiFi (OTA): on http://kerststal.lan/ pick `build/kerststal-2025.bin` under "Firmware update", or

```sh
curl --data-binary @build/kerststal-2025.bin http://kerststal.lan/ota
```

It writes the other app slot and restarts into it. A firmware that does not reach "Ready to go"
rolls back to the previous one at the next boot. `GET /ota` shows the running slot and build time.

---

## Disclaimer

> This project is "vibecoded" – built for fun and creativity.
> Use at your own risk and enjoy the Christmas vibes!

---

Merry Christmas and happy building!
✨
