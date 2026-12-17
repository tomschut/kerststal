#ifndef MQTT_CLIENT_HPP
#define MQTT_CLIENT_HPP

#include "esp_log.h"
#include "mqtt_client.h"
#include <functional>

// Retained topics, so Home Assistant needs no polling over HTTP:
//   nativity/availability  "online" / "offline" (the broker sends "offline" when the ESP drops off)
//   nativity/state         {"scene":-1|0|1|2,"volume":0..30,"testMode":false}, sent on every change
static constexpr const char* MQTT_AVAILABILITY_TOPIC = "nativity/availability";
static constexpr const char* MQTT_STATE_TOPIC = "nativity/state";

class MqttClient {
public:
    explicit MqttClient()
        : client_(nullptr)
    {
    }

    void start()
    {
        esp_mqtt_client_config_t mqtt_cfg = {};
        mqtt_cfg.broker.address.uri = MQTT_BROKER_IP;
        mqtt_cfg.credentials.username = MQTT_USERNAME;
        mqtt_cfg.credentials.authentication.password = MQTT_PASSWORD;
        mqtt_cfg.session.disable_clean_session = false;
        mqtt_cfg.session.keepalive = 15; // the broker marks the ESP offline within ~23 s
        mqtt_cfg.session.last_will.topic = MQTT_AVAILABILITY_TOPIC;
        mqtt_cfg.session.last_will.msg = "offline";
        mqtt_cfg.session.last_will.qos = 1;
        mqtt_cfg.session.last_will.retain = 1;

        client_ = esp_mqtt_client_init(&mqtt_cfg);
        esp_mqtt_client_register_event(client_, MQTT_EVENT_ANY, &MqttClient::event_handler_static, this);
        running_ = true;
        esp_mqtt_client_start(client_);
    }

    // Off in test mode: frees its socket and WiFi traffic for the test pages
    void setRunning(bool on)
    {
        if (!client_ || on == running_)
            return;
        if (on) {
            running_ = true; // before start: the on-connect publish checks it
            esp_mqtt_client_start(client_);
        } else {
            esp_mqtt_client_stop(client_);
            running_ = false;
        }
        ESP_LOGI("mqtt", "MQTT %s", on ? "started" : "stopped (test mode)");
    }

    void publish(const char* topic, const char* payload, bool retain = false)
    {
        if (client_ && running_) {
            // enqueue, not publish: publish blocks while the client is (re)connecting
            esp_mqtt_client_enqueue(client_, topic, payload, 0, 1, retain, true);
        }
    }

    // Sends at once (blocks while connecting): for the last state before MQTT is stopped
    void publishNow(const char* topic, const char* payload, bool retain)
    {
        if (client_ && running_)
            esp_mqtt_client_publish(client_, topic, payload, 0, 1, retain);
    }

    // Called on every (re)connect, from the MQTT task: publish the current state there
    void onConnected(std::function<void()> cb) { onConnected_ = std::move(cb); }

private:
    esp_mqtt_client_handle_t client_;
    bool running_ = false;
    std::function<void()> onConnected_;

    static void event_handler_static(void* handler_args, esp_event_base_t base, int32_t event_id, void* event_data)
    {
        MqttClient* self = static_cast<MqttClient*>(handler_args);
        self->event_handler(base, event_id, event_data);
    }

    void event_handler(esp_event_base_t base, int32_t event_id, void* event_data)
    {
        if (event_id == MQTT_EVENT_CONNECTED) {
            ESP_LOGI("mqtt", "MQTT connected");
            esp_mqtt_client_publish(client_, MQTT_AVAILABILITY_TOPIC, "online", 0, 1, 1);
            if (onConnected_)
                onConnected_();
        }
    }
};

#endif // MQTT_CLIENT_HPP
