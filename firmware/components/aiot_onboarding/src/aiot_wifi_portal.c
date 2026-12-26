/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "aiot_onboarding.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "aiot_dns_server.h"
#include "aiot_lifecycle_nvs.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "lwip/inet.h"
#include "nvs.h"

static const char *TAG = "aiot_onb";

#define NVS_NS_WIFI          "aiot_wifi"
#define NVS_KEY_SSID         "ssid"
#define NVS_KEY_PASS         "pass"

#define STA_GOT_IP_BIT       BIT0
#define STA_FAIL_BIT         BIT1
#define MAX_BOOT_RETRIES     5
#define AP_SHUTDOWN_DELAY_US ((int64_t)AIOT_ONB_AP_SHUTDOWN_SEC * 1000000LL)
#define REBOOT_DELAY_US      (1LL * 1000000LL)

static esp_netif_t *s_sta_netif = NULL;
static esp_netif_t *s_ap_netif = NULL;
static EventGroupHandle_t s_events = NULL;
static SemaphoreHandle_t s_lock = NULL;

static bool s_portal_active = false;
static bool s_sta_connected = false;
static bool s_scanning = false;
static bool s_explicit_connect = false;
static int s_retry_count = 0;

static char s_device_id[48] = "esp32c6-mini-unknown";
static char s_fw_version[32] = "0.2.0-phase2a";
static char s_primary_ch[32] = "status_led";
static bool s_mfg_cert_provisioned = false;
static aiot_lifecycle_t *s_lifecycle = NULL;

static char s_sta_ssid[33] = {0};
static char s_sta_ip[16] = {0};
static char s_ap_ssid[33] = "AIoT-C6-0000";
static char s_ap_ip[16] = "192.168.4.1";

static int64_t s_ap_shutdown_deadline_us = 0;
static int64_t s_reboot_deadline_us = 0;

static uint64_t onb_now_ms(void)
{
    return (uint64_t)(esp_timer_get_time() / 1000LL);
}

static void generate_new_claim_code(void)
{
    if (s_lifecycle == NULL) {
        return;
    }
    uint8_t rnd[6] = {0};
    esp_fill_random(rnd, sizeof(rnd));
    if (aiot_claim_generate(rnd, onb_now_ms(), &s_lifecycle->claim)) {
        ESP_LOGI(TAG, "Generated 6-char Claim Code: %s (TTL=%us)",
                 s_lifecycle->claim.code, (unsigned)AIOT_CLAIM_TTL_SEC);
    }
}

static const char *authmode_str(wifi_auth_mode_t mode)
{
    switch (mode) {
    case WIFI_AUTH_OPEN:            return "OPEN";
    case WIFI_AUTH_WEP:             return "WEP";
    case WIFI_AUTH_WPA_PSK:         return "WPA";
    case WIFI_AUTH_WPA2_PSK:        return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK:    return "WPA/WPA2";
    case WIFI_AUTH_WPA3_PSK:        return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK:   return "WPA2/WPA3";
    default:                        return "SECURED";
    }
}

static bool load_wifi_creds(char *ssid, size_t ssid_len, char *pass, size_t pass_len)
{
    nvs_handle_t h = 0;
    if (nvs_open(NVS_NS_WIFI, NVS_READONLY, &h) != ESP_OK) {
        return false;
    }
    size_t s_len = ssid_len;
    size_t p_len = pass_len;
    esp_err_t e1 = nvs_get_str(h, NVS_KEY_SSID, ssid, &s_len);
    esp_err_t e2 = nvs_get_str(h, NVS_KEY_PASS, pass, &p_len);
    nvs_close(h);

    if (e1 != ESP_OK || ssid[0] == '\0') {
        return false;
    }
    if (e2 != ESP_OK) {
        pass[0] = '\0';
    }
    return true;
}

static esp_err_t save_wifi_creds(const char *ssid, const char *pass)
{
    nvs_handle_t h = 0;
    esp_err_t err = nvs_open(NVS_NS_WIFI, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_set_str(h, NVS_KEY_SSID, ssid);
    if (err == ESP_OK) {
        err = nvs_set_str(h, NVS_KEY_PASS, pass ? pass : "");
    }
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    return err;
}

static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t event_id, void *event_data)
{
    (void)arg;
    if (base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        s_sta_connected = false;
        s_sta_ip[0] = '\0';

        if (s_scanning) {
            return;
        }
        if (s_explicit_connect) {
            if (s_retry_count < 2) {
                s_retry_count++;
                esp_wifi_connect();
            } else {
                xEventGroupSetBits(s_events, STA_FAIL_BIT);
            }
            return;
        }
        if (!s_portal_active) {
            if (s_retry_count < MAX_BOOT_RETRIES) {
                s_retry_count++;
                ESP_LOGW(TAG, "STA disconnected, retry %d/%d", s_retry_count, MAX_BOOT_RETRIES);
                esp_wifi_connect();
            } else {
                xEventGroupSetBits(s_events, STA_FAIL_BIT);
                s_retry_count = 0;
            }
        }
    } else if (base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *ev = (ip_event_got_ip_t *)event_data;
        snprintf(s_sta_ip, sizeof(s_sta_ip), IPSTR, IP2STR(&ev->ip_info.ip));
        s_sta_connected = true;
        s_retry_count = 0;
        ESP_LOGI(TAG, "STA connected! Dashboard URL: http://%s/", s_sta_ip);
        xEventGroupSetBits(s_events, STA_GOT_IP_BIT);
    }
}

static esp_err_t start_softap_portal(void)
{
    wifi_config_t ap_cfg = {0};
    strncpy((char *)ap_cfg.ap.ssid, s_ap_ssid, sizeof(ap_cfg.ap.ssid) - 1U);
    ap_cfg.ap.ssid_len = (uint8_t)strlen((const char *)ap_cfg.ap.ssid);
    ap_cfg.ap.channel = 1;
    ap_cfg.ap.max_connection = 4;
    ap_cfg.ap.authmode = WIFI_AUTH_OPEN;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_cfg));
    ESP_ERROR_CHECK(esp_wifi_start());

    esp_netif_ip_info_t ip_info = {0};
    if (esp_netif_get_ip_info(s_ap_netif, &ip_info) == ESP_OK) {
        snprintf(s_ap_ip, sizeof(s_ap_ip), IPSTR, IP2STR(&ip_info.ip));
        aiot_dns_server_start(ip_info.ip.addr);
    } else {
        aiot_dns_server_start(inet_addr("192.168.4.1"));
    }

    s_portal_active = true;
    if (s_lifecycle != NULL) {
        (void)aiot_lifecycle_handle_event(s_lifecycle, AIOT_EVT_BOOT_NO_WIFI);
        if (!aiot_claim_is_valid(&s_lifecycle->claim, onb_now_ms())) {
            generate_new_claim_code();
        }
    }

    ESP_LOGI(TAG, "Captive Portal active: join Wi-Fi \"%s\" and open http://%s/setup",
             s_ap_ssid, s_ap_ip);
    return ESP_OK;
}

esp_err_t aiot_onboarding_init(const aiot_onb_config_t *cfg)
{
    if (cfg == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (cfg->device_id != NULL && cfg->device_id[0] != '\0') {
        strlcpy(s_device_id, cfg->device_id, sizeof(s_device_id));
    }
    if (cfg->fw_version != NULL && cfg->fw_version[0] != '\0') {
        strlcpy(s_fw_version, cfg->fw_version, sizeof(s_fw_version));
    }
    if (cfg->primary_channel_id != NULL && cfg->primary_channel_id[0] != '\0') {
        strlcpy(s_primary_ch, cfg->primary_channel_id, sizeof(s_primary_ch));
    }
    s_mfg_cert_provisioned = cfg->mfg_cert_provisioned;
    s_lifecycle = cfg->lifecycle;

    /* Dynamic SoftAP SSID using last 2 bytes of 6-byte factory MAC-48 */
    snprintf(s_ap_ssid, sizeof(s_ap_ssid), "AIoT-C6-%02X%02X", cfg->mac[4], cfg->mac[5]);

    s_events = xEventGroupCreate();
    s_lock = xSemaphoreCreateMutex();
    if (s_events == NULL || s_lock == NULL) {
        return ESP_ERR_NO_MEM;
    }

    ESP_ERROR_CHECK(esp_netif_init());
    esp_err_t ev_err = esp_event_loop_create_default();
    if (ev_err != ESP_OK && ev_err != ESP_ERR_INVALID_STATE) {
        return ev_err;
    }

    s_sta_netif = esp_netif_create_default_wifi_sta();
    s_ap_netif = esp_netif_create_default_wifi_ap();

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init_cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL));

    char saved_ssid[33] = {0};
    char saved_pass[65] = {0};

    if (load_wifi_creds(saved_ssid, sizeof(saved_ssid), saved_pass, sizeof(saved_pass))) {
        ESP_LOGI(TAG, "Saved Wi-Fi \"%s\" found; connecting STA...", saved_ssid);
        if (s_lifecycle != NULL) {
            (void)aiot_lifecycle_handle_event(s_lifecycle, AIOT_EVT_BOOT_HAS_WIFI);
        }

        wifi_config_t sta_cfg = {0};
        memcpy(sta_cfg.sta.ssid, saved_ssid, strlen(saved_ssid));
        memcpy(sta_cfg.sta.password, saved_pass, strlen(saved_pass));
        sta_cfg.sta.threshold.authmode = WIFI_AUTH_OPEN;
        sta_cfg.sta.pmf_cfg.capable = true;
        sta_cfg.sta.pmf_cfg.required = false;

        strlcpy(s_sta_ssid, saved_ssid, sizeof(s_sta_ssid));
        s_portal_active = false;
        s_retry_count = 0;
        xEventGroupClearBits(s_events, STA_GOT_IP_BIT | STA_FAIL_BIT);

        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_cfg));
        ESP_ERROR_CHECK(esp_wifi_start());
        ESP_ERROR_CHECK(esp_wifi_connect());

        EventBits_t bits = xEventGroupWaitBits(
            s_events,
            STA_GOT_IP_BIT | STA_FAIL_BIT,
            pdFALSE,
            pdFALSE,
            pdMS_TO_TICKS(AIOT_ONB_STA_TIMEOUT_SEC * 1000U));

        if ((bits & STA_GOT_IP_BIT) != 0) {
            if (s_lifecycle != NULL && !s_mfg_cert_provisioned) {
                (void)aiot_lifecycle_handle_event(s_lifecycle, AIOT_EVT_STA_CONNECTED_NEED_IDENTITY);
                generate_new_claim_code();
            }
            return ESP_OK;
        }

        ESP_LOGW(TAG, "Failed to join \"%s\"; falling back to Captive Portal", saved_ssid);
        esp_wifi_disconnect();
        esp_wifi_stop();
    } else {
        ESP_LOGI(TAG, "No saved Wi-Fi credentials; starting Captive Portal");
    }

    return start_softap_portal();
}

void aiot_onboarding_poll(void)
{
    int64_t now = esp_timer_get_time();

    if (s_ap_shutdown_deadline_us > 0 && now >= s_ap_shutdown_deadline_us) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        s_ap_shutdown_deadline_us = 0;
        if (s_sta_connected && s_portal_active) {
            ESP_LOGI(TAG, "Closing Setup SoftAP (%s); STA active at http://%s/",
                     s_ap_ssid, s_sta_ip);
            aiot_dns_server_stop();
            s_portal_active = false;
            esp_wifi_set_mode(WIFI_MODE_STA);

            uint32_t free_heap = esp_get_free_heap_size();
            uint32_t largest_blk = heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT);
            ESP_LOGI(TAG, "Post-onboarding heap: free=%" PRIu32 " B, largest_block=%" PRIu32 " B (targets >=120KB / >=64KB)",
                     free_heap, largest_blk);
        }
        xSemaphoreGive(s_lock);
    }

    if (s_reboot_deadline_us > 0 && now >= s_reboot_deadline_us) {
        ESP_LOGW(TAG, "Rebooting now...");
        esp_restart();
    }
}

bool aiot_onboarding_is_portal_active(void)
{
    return s_portal_active;
}

static int compare_scan_rssi_desc(const void *a, const void *b)
{
    const aiot_onb_scan_item_t *ia = (const aiot_onb_scan_item_t *)a;
    const aiot_onb_scan_item_t *ib = (const aiot_onb_scan_item_t *)b;
    return (int)ib->rssi - (int)ia->rssi;
}

esp_err_t aiot_onboarding_scan(aiot_onb_scan_item_t *out_list, size_t max_items, size_t *out_count)
{
    if (out_list == NULL || out_count == NULL || max_items == 0U) {
        return ESP_ERR_INVALID_ARG;
    }
    *out_count = 0U;

    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_scanning = true;

    wifi_mode_t mode = WIFI_MODE_NULL;
    esp_wifi_get_mode(&mode);
    if (mode == WIFI_MODE_AP) {
        esp_wifi_set_mode(WIFI_MODE_APSTA);
    }
    if (!s_sta_connected) {
        esp_wifi_disconnect();
    }

    wifi_scan_config_t scan_cfg = {
        .show_hidden = false,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
    };
    esp_err_t err = esp_wifi_scan_start(&scan_cfg, true);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Wi-Fi scan failed: %s", esp_err_to_name(err));
        s_scanning = false;
        xSemaphoreGive(s_lock);
        return err;
    }

    uint16_t ap_num = 0;
    esp_wifi_scan_get_ap_num(&ap_num);
    if (ap_num == 0) {
        s_scanning = false;
        xSemaphoreGive(s_lock);
        return ESP_OK;
    }

    wifi_ap_record_t *recs = calloc(ap_num, sizeof(wifi_ap_record_t));
    if (recs == NULL) {
        esp_wifi_clear_ap_list();
        s_scanning = false;
        xSemaphoreGive(s_lock);
        return ESP_ERR_NO_MEM;
    }

    err = esp_wifi_scan_get_ap_records(&ap_num, recs);
    if (err == ESP_OK) {
        size_t count = 0U;
        aiot_onb_scan_item_t temp[AIOT_ONB_MAX_SCAN_ITEMS * 2U];
        memset(temp, 0, sizeof(temp));
        size_t temp_cap = sizeof(temp) / sizeof(temp[0]);

        for (uint16_t i = 0; i < ap_num; ++i) {
            if (recs[i].ssid[0] == '\0') {
                continue;
            }
            char ssid[33];
            strlcpy(ssid, (const char *)recs[i].ssid, sizeof(ssid));

            bool merged = false;
            for (size_t j = 0; j < count; ++j) {
                if (strcmp(temp[j].ssid, ssid) == 0) {
                    if (recs[i].rssi > temp[j].rssi) {
                        temp[j].rssi = recs[i].rssi;
                        strlcpy(temp[j].auth, authmode_str(recs[i].authmode), sizeof(temp[j].auth));
                    }
                    merged = true;
                    break;
                }
            }
            if (!merged && count < temp_cap) {
                strlcpy(temp[count].ssid, ssid, sizeof(temp[count].ssid));
                temp[count].rssi = recs[i].rssi;
                strlcpy(temp[count].auth, authmode_str(recs[i].authmode), sizeof(temp[count].auth));
                count++;
            }
        }

        qsort(temp, count, sizeof(temp[0]), compare_scan_rssi_desc);
        size_t copy_n = (count < max_items) ? count : max_items;
        memcpy(out_list, temp, copy_n * sizeof(aiot_onb_scan_item_t));
        *out_count = copy_n;
    }

    free(recs);
    s_scanning = false;
    xSemaphoreGive(s_lock);
    return err;
}

esp_err_t aiot_onboarding_connect(const char *ssid,
                                  const char *password,
                                  char *out_ip,
                                  size_t out_ip_len,
                                  char *out_err,
                                  size_t out_err_len)
{
    if (ssid == NULL) {
        if (out_err && out_err_len > 0U) {
            strlcpy(out_err, "ERR_INVALID_SSID", out_err_len);
        }
        return ESP_ERR_INVALID_ARG;
    }

    size_t ssid_len = strlen(ssid);
    size_t pass_len = (password != NULL) ? strlen(password) : 0U;
    if (ssid_len == 0U || ssid_len > 32U) {
        if (out_err && out_err_len > 0U) {
            strlcpy(out_err, "ERR_INVALID_SSID_LENGTH", out_err_len);
        }
        return ESP_ERR_INVALID_ARG;
    }
    if (pass_len != 0U && (pass_len < 8U || pass_len > 63U)) {
        if (out_err && out_err_len > 0U) {
            strlcpy(out_err, "ERR_INVALID_PASSWORD_LENGTH", out_err_len);
        }
        return ESP_ERR_INVALID_ARG;
    }

    xSemaphoreTake(s_lock, portMAX_DELAY);

    s_explicit_connect = true;
    s_retry_count = 0;
    s_sta_connected = false;
    s_sta_ip[0] = '\0';
    xEventGroupClearBits(s_events, STA_GOT_IP_BIT | STA_FAIL_BIT);

    wifi_config_t sta_cfg = {0};
    memcpy(sta_cfg.sta.ssid, ssid, ssid_len);
    if (pass_len > 0U) {
        memcpy(sta_cfg.sta.password, password, pass_len);
    }
    sta_cfg.sta.threshold.authmode = WIFI_AUTH_OPEN;
    sta_cfg.sta.pmf_cfg.capable = true;
    sta_cfg.sta.pmf_cfg.required = false;

    esp_wifi_disconnect();
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_cfg));
    esp_err_t err = esp_wifi_connect();
    if (err != ESP_OK) {
        s_explicit_connect = false;
        if (out_err && out_err_len > 0U) {
            strlcpy(out_err, "ERR_WIFI_CONNECT_START_FAILED", out_err_len);
        }
        xSemaphoreGive(s_lock);
        return err;
    }

    EventBits_t bits = xEventGroupWaitBits(
        s_events,
        STA_GOT_IP_BIT | STA_FAIL_BIT,
        pdFALSE,
        pdFALSE,
        pdMS_TO_TICKS(AIOT_ONB_STA_TIMEOUT_SEC * 1000U));

    s_explicit_connect = false;

    if ((bits & STA_GOT_IP_BIT) != 0) {
        strlcpy(s_sta_ssid, ssid, sizeof(s_sta_ssid));
        if (save_wifi_creds(ssid, password) != ESP_OK) {
            ESP_LOGW(TAG, "Connected, but failed to persist Wi-Fi credentials");
        }
        generate_new_claim_code();
        if (s_lifecycle != NULL) {
            (void)aiot_lifecycle_handle_event(
                s_lifecycle,
                s_mfg_cert_provisioned ? AIOT_EVT_STA_CONNECTED_HAS_IDENTITY
                                       : AIOT_EVT_STA_CONNECTED_NEED_IDENTITY);
        }
        if (out_ip && out_ip_len > 0U) {
            strlcpy(out_ip, s_sta_ip, out_ip_len);
        }
        if (s_portal_active) {
            s_ap_shutdown_deadline_us = esp_timer_get_time() + AP_SHUTDOWN_DELAY_US;
        }
        xSemaphoreGive(s_lock);
        return ESP_OK;
    }

    esp_wifi_disconnect();
    if (out_err && out_err_len > 0U) {
        strlcpy(out_err, "ERR_ROUTER_CONNECT_FAILED", out_err_len);
    }
    xSemaphoreGive(s_lock);
    return ESP_FAIL;
}

static void erase_wifi_nvs(void)
{
    nvs_handle_t h = 0;
    if (nvs_open(NVS_NS_WIFI, NVS_READWRITE, &h) == ESP_OK) {
        nvs_erase_all(h);
        nvs_commit(h);
        nvs_close(h);
    }
}

esp_err_t aiot_onboarding_reset_wifi_and_reboot(void)
{
    erase_wifi_nvs();
    if (s_lifecycle != NULL) {
        (void)aiot_lifecycle_handle_event(s_lifecycle, AIOT_EVT_BOOT_BTN_3S_WIFI_RESET);
    }
    ESP_LOGW(TAG, "Wi-Fi credentials erased (Claim & mfg_nvs preserved); rebooting in 1s");
    s_reboot_deadline_us = esp_timer_get_time() + REBOOT_DELAY_US;
    return ESP_OK;
}

esp_err_t aiot_onboarding_factory_reset_and_reboot(void)
{
    erase_wifi_nvs();
    (void)aiot_lifecycle_nvs_clear();
    if (s_lifecycle != NULL) {
        (void)aiot_lifecycle_handle_event(s_lifecycle, AIOT_EVT_BOOT_BTN_10S_FACTORY_RESET);
    }
    ESP_LOGW(TAG, "Factory reset complete (Wi-Fi & Claim cleared, mfg_nvs preserved); rebooting in 1s");
    s_reboot_deadline_us = esp_timer_get_time() + REBOOT_DELAY_US;
    return ESP_OK;
}

esp_err_t aiot_onboarding_get_rssi(int32_t *out_rssi_dbm)
{
    if (out_rssi_dbm == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    *out_rssi_dbm = 0;
    if (!s_sta_connected) {
        return ESP_ERR_INVALID_STATE;
    }
    wifi_ap_record_t info = {0};
    esp_err_t err = esp_wifi_sta_get_ap_info(&info);
    if (err == ESP_OK) {
        *out_rssi_dbm = (int32_t)info.rssi;
    }
    return err;
}

void aiot_onboarding_get_info(aiot_onb_info_t *out)
{
    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof(*out));
    strlcpy(out->mode, s_portal_active ? "APSTA_PORTAL" : "STA", sizeof(out->mode));
    out->portal_active = s_portal_active;
    out->sta_connected = s_sta_connected;
    strlcpy(out->sta_ssid, s_sta_ssid, sizeof(out->sta_ssid));
    strlcpy(out->sta_ip, s_sta_ip, sizeof(out->sta_ip));
    strlcpy(out->ap_ssid, s_ap_ssid, sizeof(out->ap_ssid));
    strlcpy(out->ap_ip, s_ap_ip, sizeof(out->ap_ip));
    (void)aiot_onboarding_get_rssi(&out->rssi_dbm);

    if (s_ap_shutdown_deadline_us > 0) {
        int64_t rem_us = s_ap_shutdown_deadline_us - esp_timer_get_time();
        if (rem_us > 0) {
            out->ap_shutdown_in_sec = (int32_t)((rem_us + 999999LL) / 1000000LL);
        }
    }

    if (s_lifecycle != NULL && aiot_claim_is_valid(&s_lifecycle->claim, onb_now_ms())) {
        strlcpy(out->claim_code, s_lifecycle->claim.code, sizeof(out->claim_code));
        out->claim_ttl_sec = aiot_claim_remaining_sec(&s_lifecycle->claim, onb_now_ms());
    }
}

const char *aiot_onboarding_get_device_id(void)
{
    return s_device_id;
}

const char *aiot_onboarding_get_fw_version(void)
{
    return s_fw_version;
}

const char *aiot_onboarding_get_primary_channel(void)
{
    return s_primary_ch;
}

const char *aiot_onboarding_get_lifecycle_state_str(void)
{
    return (s_lifecycle != NULL) ? aiot_lifecycle_state_str(s_lifecycle->state) : "UNKNOWN";
}
