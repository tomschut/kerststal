# Kerststal MQTT handover

For a session that consumes the kerststal's MQTT messages. The ESP only **publishes**: it
subscribes to nothing, so it can't be controlled over MQTT. To control it, use HTTP (see the end).

## Connection

| | |
|---|---|
| Broker | `mqtt://192.168.2.26:1883` (Mosquitto on Home Assistant) |
| User | `tom` (the password is in `main/config.cmake`; don't copy it into anything shared) |
| Publisher | the kerststal ESP32 at `192.168.3.24` (on WiFi `iphigeneia_ExtraWiFi2G` of the OpenWrt router, gateway 192.168.3.254; **not** 192.168.2.10, that is a different ESP) |

## Topics

| Topic | `nativity/scenePlay` |
|---|---|
| Payload | the scene index as plain ASCII text: `"0"`, `"1"` or `"2"` (not JSON, no newline) |
| QoS / retain | QoS 1, **not retained** |
| When | once, at the **start** of every scene, just before the music and lights begin |

A second topic, `nativity/buttonPlay` (same payload, QoS and retain), is sent only when the scene
was started with a **physical button**. Starts through the API (web page, Home Assistant, any
`/play` call) only send `nativity/scenePlay`. Only button starts count in `/playcounts`.

### Retained state (no polling needed)

| Topic | Payload | Retained | When |
|---|---|---|---|
| `nativity/availability` | `online` / `offline` | yes | `online` on every connect; the broker sends `offline` (last will) when the ESP drops off, within ~23 s (keepalive 15 s) |
| `nativity/state` | `{"scene":-1,"volume":25,"testMode":false}` | yes | on connect, scene start, scene end, volume change and test mode on |

`scene` is -1 when idle, otherwise the index below. Home Assistant reads these instead of polling
`/status` and `/settings` over HTTP.

Apart from `nativity/state` there is no stop or finished message. A scene that is stopped early
(through `/stop`) still sent its start message. When test mode is on, MQTT is switched off
completely, so nothing is published then (and scenes can't play anyway).

## Which scene is which (2026)

| Payload | Button (on the stal) | Scene | Song | Length |
|---|---|---|---|---|
| `0` | Button 1, red (GPIO 18, LED GPIO 19) | **Snowman** | Sia – *Snowman* (SD `001.mp3`) | ~32.0 s |
| `1` | Button 2 (GPIO 22, LED GPIO 21) | **Grandma Got Run Over** | *Grandma Got Run Over by a Reindeer*, Reel Big Fish (SD `002.mp3`) | ~22.9 s |
| `2` | Button 3, right (GPIO 5, LED GPIO 4) | **Winter Wonderland** | André van Duin – *Walking in a Winter Wonderland* (SD `003.mp3`) | ~33.5 s |

The payload is the 0-based index; buttons and SD tracks are numbered from 1. A message is sent
whatever started the scene: the physical button, the web page or Home Assistant
(`POST /play?scene=N`).

Source: `main/main.cpp` (scene order), `main/scenes/scene_handler.hpp` (`publish`), and the header
comment of each `main/scenes/*_scene.hpp`.

### Old data (2025) uses the same indices for different scenes

Before December 2026 the same payloads meant something else. Anything stored from then (HA
history, logs) must not be read with the 2026 table:

| Payload | 2025 scene |
|---|---|
| `0` | Zakske |
| `1` | Beuk de ballen |
| `2` | Herdertjes |

## Example

```sh
mosquitto_sub -h 192.168.2.26 -u tom -P '<password>' -t 'nativity/#' -v
# nativity/scenePlay 2      -> Winter Wonderland started
```

Home Assistant MQTT trigger:

```yaml
trigger:
  - platform: mqtt
    topic: nativity/scenePlay
action:
  - variables:
      scene: "{{ {'0': 'Snowman', '1': 'Grandma Got Run Over', '2': 'Winter Wonderland'}[trigger.payload] }}"
```

## More than MQTT gives: HTTP on 192.168.3.24

These endpoints already exist, so use them instead of asking for firmware changes:

- `GET /status` gives `{"currentScene": -1|0|1|2, ...}`, where -1 means idle. Poll this to know when a scene ends.
- `GET /playcounts` gives a JSON array of counts per scene, in the same index order.
- `POST /play?scene=N` starts a scene and `POST /stop` stops it.

`docs/home_assistant.yaml` has the current HA setup that uses these endpoints.
