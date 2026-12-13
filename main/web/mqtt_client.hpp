#ifndef MQTT_CLIENT_HPP
#define MQTT_CLIENT_HPP

#include "esp_log.h"
#include "mqtt_client.h"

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
        mqtt_cfg.session.keepalive = 60;

        client_ = esp_mqtt_client_init(&mqtt_cfg);
        esp_mqtt_client_register_event(client_, MQTT_EVENT_ANY, &MqttClient::event_handler_static, this);
        esp_mqtt_client_start(client_);
        running_ = true;
    }

    // Off in test mode: frees its socket and WiFi traffic for the test pages
    void setRunning(bool on)
    {
        if (!client_ || on == running_)
            return;
        if (on)
            esp_mqtt_client_start(client_);
        else
            esp_mqtt_client_stop(client_);
        running_ = on;
        ESP_LOGI("mqtt", "MQTT %s", on ? "started" : "stopped (test mode)");
    }

    void publish(const char* topic, const char* payload)
    {
        if (client_ && running_) {
            // enqueue, not publish: publish blocks while the client is (re)connecting
            esp_mqtt_client_enqueue(client_, topic, payload, 0, 1, 0, true);
        }
    }

private:
    esp_mqtt_client_handle_t client_;
    bool running_ = false;

    static void event_handler_static(void* handler_args, esp_event_base_t base, int32_t event_id, void* event_data)
    {
        MqttClient* self = static_cast<MqttClient*>(handler_args);
        self->event_handler(base, event_id, event_data);
    }

    void event_handler(esp_event_base_t base, int32_t event_id, void* event_data)
    {
        if (event_id == MQTT_EVENT_CONNECTED) {
            ESP_LOGI("mqtt", "MQTT connected");
        }
    }
};

#endif // MQTT_CLIENT_HPP
