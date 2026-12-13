#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "lwip/ip4_addr.h"
#include "esp_wifi.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

static EventGroupHandle_t wifi_event_group;
const int WIFI_CONNECTED_BIT = BIT0;

extern "C" void wifi_connect();

static void wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        auto* ev = static_cast<wifi_event_sta_disconnected_t*>(event_data);
        // 201 = network not found, 15/204/202 = wrong password / auth failed
        ESP_LOGW("wifi", "Connect failed, reason %d, retrying...", ev->reason);
        esp_wifi_connect();
        xEventGroupClearBits(wifi_event_group, WIFI_CONNECTED_BIT);
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        auto* ev = static_cast<ip_event_got_ip_t*>(event_data);
        ESP_LOGI("wifi", "Connected to WiFi, IP Address: " IPSTR, IP2STR(&ev->ip_info.ip));
        xEventGroupSetBits(wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

extern "C" void wifi_connect()
{
    nvs_flash_init();
    wifi_event_group = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_t* sta = esp_netif_create_default_wifi_sta();

    // Static IP on the extender network (MAC d4:e9:f4:ed:9b:04): Home Assistant polls this address.
    // Best also reserve it in the router's DHCP, so it is never handed to another device.
    ESP_ERROR_CHECK(esp_netif_dhcpc_stop(sta));
    esp_netif_ip_info_t ip = {};
    IP4_ADDR(&ip.ip, 192, 168, 3, 205);
    IP4_ADDR(&ip.gw, 192, 168, 3, 254);
    IP4_ADDR(&ip.netmask, 255, 255, 255, 0);
    ESP_ERROR_CHECK(esp_netif_set_ip_info(sta, &ip));
    esp_netif_dns_info_t dns = {};
    dns.ip.type = ESP_IPADDR_TYPE_V4;
    IP4_ADDR(&dns.ip.u_addr.ip4, 192, 168, 3, 254);
    esp_netif_set_dns_info(sta, ESP_NETIF_DNS_MAIN, &dns);

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    cfg.nvs_enable = 0; // Disable NVS usage for WiFi
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    wifi_config_t wifi_config = {};
    cfg.nvs_enable = 0; // Disable NVS usage for WiFi
    strcpy((char*)wifi_config.sta.ssid, WIFI_SSID);
    strcpy((char*)wifi_config.sta.password, WIFI_PASS);

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(
        esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_wifi_start());
    // No WiFi power saving: with modem sleep the radio dozes between beacons, which made the web
    // pages answer slowly and time out ("freezing"). The stal runs on mains power anyway.
    esp_wifi_set_ps(WIFI_PS_NONE);

    ESP_LOGI("wifi", "Connecting to WiFi SSID:%s", WIFI_SSID);

    // Non-blocking: connection (and reconnects) happen in the background via the event handler
}
