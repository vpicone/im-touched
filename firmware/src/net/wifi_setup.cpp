#include "net/wifi_setup.h"
#include "config.h"

#include <stdio.h>
#include <string.h>
#include <esp_log.h>
#include <esp_event.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/event_groups.h>

// Spec §5.7. STA mode, power save disabled. Static IP per §6.1 when
// WIFI_USE_STATIC_IP is defined; DHCP otherwise (early bring-up on existing
// networks).

static const char* TAG = "wifi";

static constexpr EventBits_t BIT_GOT_IP   = 1 << 0;

static EventGroupHandle_t s_events = nullptr;
static esp_netif_t*       s_netif  = nullptr;
static int                s_retry  = 0;

static void on_event(void*, esp_event_base_t base, int32_t id, void* data) {
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        // No auto-connect here — begin() does the scan first then calls
        // esp_wifi_connect() explicitly once the BSSID/config is set.
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        auto* d = static_cast<wifi_event_sta_disconnected_t*>(data);
        s_retry++;
        if (s_retry <= 10 || (s_retry % 30) == 0) {
            ESP_LOGW(TAG, "disconnected, retry %d (reason=%u rssi=%d)",
                     s_retry, (unsigned)d->reason, (int)d->rssi);
        }
        // Never give up.  The AP may come back, the user may walk closer, or
        // a different "touch-me" may temporarily out-shout ours.  Keep trying.
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        auto* evt = static_cast<ip_event_got_ip_t*>(data);
        ESP_LOGI(TAG, "got ip=" IPSTR " (after %d retries)",
                 IP2STR(&evt->ip_info.ip), s_retry);
        s_retry = 0;
        xEventGroupSetBits(s_events, BIT_GOT_IP);
    }
}

namespace wifi_setup {

void begin() {
    s_events = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    s_netif = esp_netif_create_default_wifi_sta();

    // Static IP — derived from config.h so the subnet, gateway, and mask all
    // come from one place.  No DHCP runs on the STA interface at all.
    esp_netif_dhcpc_stop(s_netif);
    esp_netif_ip_info_t ip_info = {};
    char ip_str[16];
    snprintf(ip_str, sizeof(ip_str), IP_SUBNET_PREFIX "%u",
             (unsigned)(IP_DEVICE_BASE + g_cfg.device_index));
    esp_netif_str_to_ip4(ip_str,        &ip_info.ip);
    esp_netif_str_to_ip4(IP_GATEWAY,    &ip_info.gw);
    esp_netif_str_to_ip4(IP_NETMASK,    &ip_info.netmask);
    ESP_ERROR_CHECK(esp_netif_set_ip_info(s_netif, &ip_info));
    ESP_LOGI(TAG, "static ip=%s gw=%s", ip_str, IP_GATEWAY);

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &on_event, nullptr, nullptr));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &on_event, nullptr, nullptr));

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());

    // Scan-and-log: print every visible AP that matches our SSID with its
    // BSSID, channel, and RSSI so we can pick the right one for the lock.
    wifi_scan_config_t scan_cfg = {};
    scan_cfg.ssid        = (uint8_t*)WIFI_SSID;
    scan_cfg.show_hidden = false;
    if (esp_wifi_scan_start(&scan_cfg, true) == ESP_OK) {
        uint16_t n = 0;
        esp_wifi_scan_get_ap_num(&n);
        if (n > 0) {
            wifi_ap_record_t recs[8] = {};
            uint16_t got = (n > 8) ? 8 : n;
            esp_wifi_scan_get_ap_records(&got, recs);
            ESP_LOGI(TAG, "scan: %u APs matching '%s':", n, WIFI_SSID);
            for (uint16_t i = 0; i < got; ++i) {
                const uint8_t* b = recs[i].bssid;
                ESP_LOGI(TAG, "  bssid=%02x:%02x:%02x:%02x:%02x:%02x ch=%u rssi=%d",
                         b[0], b[1], b[2], b[3], b[4], b[5],
                         recs[i].primary, recs[i].rssi);
            }
        } else {
            ESP_LOGW(TAG, "scan: no APs matching '%s' visible", WIFI_SSID);
        }
    }

    wifi_config_t wc = {};
    snprintf((char*)wc.sta.ssid,     sizeof(wc.sta.ssid),     "%s", WIFI_SSID);
    snprintf((char*)wc.sta.password, sizeof(wc.sta.password), "%s", WIFI_PASSWORD);
    wc.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    // Pin to the AP that owns our subnet — refuses to associate with another
    // "touch-me" broadcaster on a different LAN.
    constexpr uint8_t lock[] = WIFI_LOCK_BSSID;
    memcpy(wc.sta.bssid, lock, sizeof(lock));
    wc.sta.bssid_set = true;

    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wc));
    ESP_ERROR_CHECK(esp_wifi_connect());
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));

    ESP_LOGI(TAG, "connecting to '%s'", WIFI_SSID);

    // Wait up to 15 s for first association.  After that we return so the
    // rest of the firmware can boot — the on_event handler keeps retrying
    // forever in the background, so eventual connection is fine.
    EventBits_t bits = xEventGroupWaitBits(
        s_events, BIT_GOT_IP, pdFALSE, pdFALSE, pdMS_TO_TICKS(15000));

    if (bits & BIT_GOT_IP) {
        wifi_ap_record_t ap;
        if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
            ESP_LOGI(TAG, "associated: rssi=%d dBm, channel=%u", ap.rssi, ap.primary);
        }
    } else {
        ESP_LOGW(TAG, "not connected after 15 s; continuing boot, retries persist");
    }
}

void service() {
    // TODO(spec §5.7): monitor frame freshness; esp_wifi_disconnect/connect
    // if no valid frame received in 3 s. Needs hook from frame_buffer.
}

}  // namespace wifi_setup
