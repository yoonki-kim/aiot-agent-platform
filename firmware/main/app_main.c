/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "aiot_cmd_router.h"
#include "aiot_hal.h"
#include "aiot_lifecycle.h"
#include "aiot_lifecycle_nvs.h"
#include "aiot_manifest.h"
#include "aiot_onboarding.h"
#include "aiot_profile.h"
#include "aiot_safety.h"
#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

#define AIOT_FW_VERSION          "0.2.0-phase2a"
#define AIOT_DEFAULT_LED_GPIO    GPIO_NUM_15
#define AIOT_BOOT_BTN_GPIO       GPIO_NUM_9
#define AIOT_LOOP_PERIOD_MS      (50U)
#define AIOT_HEALTH_LOG_MS       (30000ULL)
#define AIOT_MFG_PARTITION_LABEL "mfg_nvs"
#define AIOT_MFG_NAMESPACE       "mfg"
#define AIOT_DEVICE_ID_MAX       (48U)

static const char *TAG = "aiot_base";

static aiot_device_profile_t s_profile;
static aiot_safety_manager_t s_safety_mgr;
static aiot_cmd_router_t s_cmd_router;
static aiot_lifecycle_t s_lifecycle;

static uint64_t now_ms(void)
{
    return (uint64_t)(esp_timer_get_time() / 1000LL);
}

static void read_factory_mac(uint8_t out_mac[6])
{
    memset(out_mac, 0, 6);
    /* Use ESP_MAC_EFUSE_FACTORY (always 6-byte MAC-48). On ESP32-C6 with
     * CONFIG_SOC_IEEE802154_SUPPORTED=y, esp_efuse_mac_get_default() writes an
     * 8-byte EUI-64 (inserting ff:fe) which overflows a 6-byte buffer. */
    esp_err_t err = esp_read_mac(out_mac, ESP_MAC_EFUSE_FACTORY);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to read eFuse factory MAC: %s", esp_err_to_name(err));
    }
}

/**
 * Option B (Single Generic Factory Image):
 * - Initialize mfg_nvs (preserve existing identity if already provisioned).
 * - Resolve device_id from mfg_nvs if overridden; otherwise derive from 6-byte eFuse MAC-48.
 * - Detect whether unique device mTLS cert_pem + key_pem are already stored.
 */
static bool resolve_device_identity(const uint8_t mac[6], char *out_device_id, size_t out_cap)
{
    bool cert_provisioned = false;
    bool id_loaded = false;

    snprintf(out_device_id, out_cap, "esp32c6-mini-%02x%02x%02x%02x%02x%02x",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    esp_err_t ret = nvs_flash_init_partition(AIOT_MFG_PARTITION_LABEL);
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "Initializing empty/incompatible %s partition", AIOT_MFG_PARTITION_LABEL);
        ESP_ERROR_CHECK(nvs_flash_erase_partition(AIOT_MFG_PARTITION_LABEL));
        ret = nvs_flash_init_partition(AIOT_MFG_PARTITION_LABEL);
    }

    if (ret == ESP_OK) {
        nvs_handle_t handle = 0;
        if (nvs_open_from_partition(AIOT_MFG_PARTITION_LABEL,
                                    AIOT_MFG_NAMESPACE,
                                    NVS_READONLY,
                                    &handle) == ESP_OK) {
            size_t id_len = out_cap;
            char stored_id[AIOT_DEVICE_ID_MAX];
            if (nvs_get_str(handle, "device_id", stored_id, &id_len) == ESP_OK &&
                stored_id[0] != '\0') {
                strncpy(out_device_id, stored_id, out_cap - 1U);
                out_device_id[out_cap - 1U] = '\0';
                id_loaded = true;
            }

            size_t cert_len = 0U;
            size_t key_len = 0U;
            if (nvs_get_str(handle, "cert_pem", NULL, &cert_len) == ESP_OK && cert_len > 1U &&
                nvs_get_str(handle, "key_pem", NULL, &key_len) == ESP_OK && key_len > 1U) {
                cert_provisioned = true;
            }
            nvs_close(handle);
        }
    } else {
        ESP_LOGW(TAG, "mfg_nvs init returned %s; using eFuse MAC identity", esp_err_to_name(ret));
    }

    if (cert_provisioned) {
        ESP_LOGI(TAG, "Identity: PROVISIONED (device mTLS cert in %s, device_id=%s, id_src=%s)",
                 AIOT_MFG_PARTITION_LABEL,
                 out_device_id,
                 id_loaded ? "mfg_nvs" : "efuse_mac");
    } else {
        ESP_LOGI(TAG, "Identity: UNPROVISIONED (single factory image; awaiting first-online CSR provisioning into %s, device_id=%s)",
                 AIOT_MFG_PARTITION_LABEL,
                 out_device_id);
    }

    return cert_provisioned;
}

void app_main(void)
{
    /* 1. Highest-priority hardware safety invariant: force GPIO15 blue LED OFF immediately.
     *    Verified Active HIGH on schematic PD2/PR9 (1k to GND). */
    aiot_hal_force_gpio_safe_off((uint8_t)AIOT_DEFAULT_LED_GPIO, false);

    ESP_LOGI(TAG, "AIoT Base Firmware %s starting...", AIOT_FW_VERSION);

    /* 2. Initialize runtime NVS partition only (mfg_nvs credentials are preserved). */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    /* 3. Resolve Option B device identity (6-byte eFuse MAC-48 + mfg_nvs status probe). */
    uint8_t factory_mac[6];
    read_factory_mac(factory_mac);
    char device_id[AIOT_DEVICE_ID_MAX];
    bool mfg_provisioned = resolve_device_identity(factory_mac, device_id, sizeof(device_id));

    /* 4. Load signed profile (boots with safe fallback until SPIFFS loader is wired). */
    aiot_profile_err_t perr = aiot_profile_load_or_fallback(NULL, 0U, NULL, NULL, NULL, &s_profile);
    ESP_LOGI(TAG, "Profile load result: %s (fallback=%s, verified=%s)",
             aiot_profile_err_str(perr),
             s_profile.fallback_active ? "true" : "false",
             s_profile.signature_verified ? "true" : "false");

    /* 5. Initialize HAL (actuators + internal temp sensor + GPIO9 BOOT button) and cmd router. */
    ESP_ERROR_CHECK(aiot_hal_init(&s_profile, &s_safety_mgr));
    (void)aiot_hal_temp_init();
    ESP_ERROR_CHECK(aiot_hal_button_init((uint8_t)AIOT_BOOT_BTN_GPIO));
    aiot_cmd_router_init(&s_cmd_router);

    /* 6. Load lifecycle state from NVS ("aiot_lc" namespace, separate from mfg_nvs). */
    bool claimed = false;
    char owner_hint[AIOT_OWNER_HINT_MAX] = {0};
    (void)aiot_lifecycle_nvs_load(&claimed, owner_hint, sizeof(owner_hint));
    aiot_lifecycle_init(&s_lifecycle, claimed, owner_hint);

    /* 7. Start Wi-Fi STA (if saved) or open SoftAP Captive Portal (AIoT-C6-<MAC4>) + HTTP server. */
    const char *primary_ch = (s_profile.actuator_count > 0U)
                                 ? s_profile.actuators[0].id
                                 : "status_led";
    aiot_onb_config_t onb_cfg = {
        .device_id = device_id,
        .fw_version = AIOT_FW_VERSION,
        .primary_channel_id = primary_ch,
        .mfg_cert_provisioned = mfg_provisioned,
        .lifecycle = &s_lifecycle,
    };
    memcpy(onb_cfg.mac, factory_mac, sizeof(onb_cfg.mac));
    ESP_ERROR_CHECK(aiot_onboarding_init(&onb_cfg));
    ESP_ERROR_CHECK(aiot_onboarding_start_http());

    /* 8. Emit initial Capability Manifest, sensor reading, and heap baseline. */
    static char manifest_buf[1536];
    size_t manifest_len = 0U;
    if (aiot_manifest_serialize_capability(&s_profile,
                                           device_id,
                                           AIOT_FW_VERSION,
                                           manifest_buf,
                                           sizeof(manifest_buf),
                                           &manifest_len) == AIOT_MANIFEST_OK) {
        ESP_LOGI(TAG, "Capability Manifest (%u B): %s", (unsigned)manifest_len, manifest_buf);
    }

    int32_t temp_dd = 0;
    bool has_temp = (aiot_hal_read_temp_decideg_c(&temp_dd) == ESP_OK);
    ESP_LOGI(TAG, "State=%s claimed=%s soc_temp=%s%.1fC free_heap=%" PRIu32 "B largest_blk=%" PRIu32 "B",
             aiot_lifecycle_state_str(s_lifecycle.state),
             s_lifecycle.claimed ? "true" : "false",
             has_temp ? "" : "N/A ",
             has_temp ? ((float)temp_dd / 10.0f) : 0.0f,
             esp_get_free_heap_size(),
             heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT));

    /* 9. Subscribe main loop to Task Watchdog Timer (10s timeout in sdkconfig.defaults). */
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));

    uint64_t last_health_ms = now_ms();

    while (true) {
        uint64_t t_ms = now_ms();

        aiot_btn_event_t btn = aiot_hal_button_poll(t_ms);
        if (btn == AIOT_BTN_SHORT_PRESS) {
            ESP_LOGI(TAG, "BOOT short press detected (Phase 2B hook: Improv BLE auth window 60s)");
            aiot_hal_identify_blink(primary_ch, 1, 80);
        } else if (btn == AIOT_BTN_HOLD_3S) {
            ESP_LOGW(TAG, "BOOT 3s release -> Wi-Fi reset (Claim & mfg_nvs preserved)");
            aiot_hal_identify_blink(primary_ch, 3, 100);
            (void)aiot_onboarding_reset_wifi_and_reboot();
        } else if (btn == AIOT_BTN_HOLD_10S) {
            ESP_LOGW(TAG, "BOOT 10s release -> Factory reset (Wi-Fi & Claim cleared, mfg_nvs preserved)");
            aiot_hal_identify_blink(primary_ch, 6, 80);
            (void)aiot_onboarding_factory_reset_and_reboot();
        }

        aiot_onboarding_poll();
        (void)aiot_hal_tick();

        if ((t_ms - last_health_ms) >= AIOT_HEALTH_LOG_MS) {
            last_health_ms = t_ms;
            int32_t tdd = 0;
            bool ht = (aiot_hal_read_temp_decideg_c(&tdd) == ESP_OK);
            int32_t rssi = 0;
            (void)aiot_onboarding_get_rssi(&rssi);
            ESP_LOGI(TAG, "Health: state=%s temp=%.1fC rssi=%" PRId32 "dBm free_heap=%" PRIu32 "B largest_blk=%" PRIu32 "B blocks=%" PRIu32,
                     aiot_lifecycle_state_str(s_lifecycle.state),
                     ht ? ((float)tdd / 10.0f) : 0.0f,
                     rssi,
                     esp_get_free_heap_size(),
                     heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT),
                     aiot_safety_manager_total_blocks(&s_safety_mgr));
        }

        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(AIOT_LOOP_PERIOD_MS));
    }
}
