#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_net_stack.h"
#include "lwip/ip4_addr.h"
#include "lwip/etharp.h"
#include "lwip/netif.h"
#include "lwip/tcpip.h"
#include "esp_wifi.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

static EventGroupHandle_t wifi_event_group;
const int WIFI_CONNECTED_BIT = BIT0;

extern "C" void wifi_connect();
extern "C" bool wifi_wait_connected(int timeoutMs);

// True once the ESP has an IP address (waits at most timeoutMs)
extern "C" bool wifi_wait_connected(int timeoutMs)
{
    return xEventGroupWaitBits(wifi_event_group, WIFI_CONNECTED_BIT, pdFALSE, pdTRUE, pdMS_TO_TICKS(timeoutMs))
        & WIFI_CONNECTED_BIT;
}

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

    // Address via DHCP: the OpenWrt router (192.168.3.254) has a static lease for MAC
    // d4:e9:f4:ed:9b:04 -> 192.168.3.24. The task below also announces the ESP every 10 s with a
    // gratuitous ARP, so the router never loses track of it.
    // There used to be a link watchdog here that pinged the gateway and dropped WiFi after 3
    // misses. The router does not answer the ESP's pings at all (Dec 2026: 31 tries, 0 replies),
    // so it cut a working connection every ~40 s, and the fast reconnects sometimes got refused
    // for minutes (reason 2/7). Removed: reconnects happen on a real disconnect only.
    esp_netif_set_hostname(sta, "kerststal");
    static esp_netif_t* staNetif = sta;
    xTaskCreate(
        [](void*) {
            while (true) {
                vTaskDelay(pdMS_TO_TICKS(10000));
                if (!(xEventGroupGetBits(wifi_event_group) & WIFI_CONNECTED_BIT))
                    continue;
                tcpip_callback([](void*) {
                    auto* nif = static_cast<struct netif*>(esp_netif_get_netif_impl(staNetif));
                    if (nif && netif_is_up(nif))
                        etharp_gratuitous(nif);
                }, nullptr);
            }
        },
        "wifi_arp", 3072, nullptr, 3, nullptr);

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
