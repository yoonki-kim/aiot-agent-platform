/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "aiot_cmd_router.h"
#include "aiot_manifest.h"
#include "aiot_profile.h"
#include "aiot_safety.h"
#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

#define AIOT_FW_VERSION          "0.1.0-phase1"
#define AIOT_DEFAULT_LED_GPIO    GPIO_NUM_15
#define AIOT_HEARTBEAT_PERIOD_MS (5000U)
#define AIOT_MFG_PARTITION_LABEL "mfg_nvs"
#define AIOT_MFG_NAMESPACE       "mfg"
#define AIOT_DEVICE_ID_MAX       (48U)

static const char *TAG = "aiot_base";

static aiot_device_profile_t s_profile;
static aiot_safety_manager_t s_safety_mgr;
static aiot_cmd_router_t s_cmd_router;

static uint64_t now_ms(void)
{
    return (uint64_t)(esp_timer_get_time() / 1000LL);
}

static void drive_actuator_safe_off(uint8_t gpio_num, bool active_low)
{
    gpio_config_t io_cfg = {
        .pin_bit_mask = (1ULL << gpio_num),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = active_low ? GPIO_PULLDOWN_DISABLE : GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_set_level((gpio_num_t)gpio_num, active_low ? 1 : 0);
    gpio_config(&io_cfg);
    gpio_set_level((gpio_num_t)gpio_num, active_low ? 1 : 0);
}

static void derive_mac_device_id(char *out, size_t out_cap)
{
    uint8_t mac[6] = { 0 };
    /* Use ESP_MAC_EFUSE_FACTORY (always 6-byte MAC-48). On ESP32-C6 with
     * CONFIG_SOC_IEEE802154_SUPPORTED=y, esp_efuse_mac_get_default() writes an
     * 8-byte EUI-64 (inserting ff:fe) which overflows a 6-byte buffer. */
    esp_err_t err = esp_read_mac(mac, ESP_MAC_EFUSE_FACTORY);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to read eFuse factory MAC: %s", esp_err_to_name(err));
        snprintf(out, out_cap, "esp32c6-mini-000000000000");
        return;
    }
    snprintf(out, out_cap, "esp32c6-mini-%02x%02x%02x%02x%02x%02x",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

/**
 * Option B (Single Generic Factory Image):
 * - Initialize mfg_nvs (preserve existing identity if already provisioned).
 * - Resolve device_id from mfg_nvs if overridden; otherwise derive from eFuse MAC.
 * - Detect whether unique device mTLS cert_pem + key_pem are already stored.
 */
static bool resolve_device_identity(char *out_device_id, size_t out_cap)
{
    bool cert_provisioned = false;
    bool id_loaded = false;

    derive_mac_device_id(out_device_id, out_cap);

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
    drive_actuator_safe_off((uint8_t)AIOT_DEFAULT_LED_GPIO, false);

    ESP_LOGI(TAG, "AIoT Base Firmware %s starting...", AIOT_FW_VERSION);

    /* 2. Initialize runtime NVS partition only (mfg_nvs credentials are preserved). */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    /* 3. Resolve Option B device identity (eFuse MAC default + mfg_nvs status probe). */
    char device_id[AIOT_DEVICE_ID_MAX];
    (void)resolve_device_identity(device_id, sizeof(device_id));

    /* 4. Load signed profile (Phase 1 boots with safe fallback until SPIFFS loader in Phase 2). */
    aiot_profile_err_t perr = aiot_profile_load_or_fallback(NULL, 0U, NULL, NULL, NULL, &s_profile);
    ESP_LOGI(TAG, "Profile load result: %s (fallback=%s, verified=%s)",
             aiot_profile_err_str(perr),
             s_profile.fallback_active ? "true" : "false",
             s_profile.signature_verified ? "true" : "false");

    /* 5. Initialize multi-channel safety engine and register profile actuators in OFF state. */
    uint64_t t0 = now_ms();
    aiot_safety_manager_init(&s_safety_mgr);
    for (size_t i = 0; i < s_profile.actuator_count; i++) {
        const aiot_actuator_profile_t *act = &s_profile.actuators[i];
        drive_actuator_safe_off(act->gpio, act->active_low);
        aiot_safety_err_t serr = aiot_safety_manager_register(&s_safety_mgr,
                                                              act->id,
                                                              act->safety,
                                                              t0);
        if (serr != AIOT_SAFETY_OK) {
            ESP_LOGE(TAG, "Failed to register actuator '%s': %s",
                     act->id, aiot_safety_err_str(serr));
        } else {
            ESP_LOGI(TAG, "Registered actuator '%s' gpio=%u active_low=%s max=%us",
                     act->id,
                     (unsigned)act->gpio,
                     act->active_low ? "true" : "false",
                     (unsigned)act->safety.max_duration_sec);
        }
    }

    /* 6. Initialize command router and emit initial Capability Manifest to serial log. */
    aiot_cmd_router_init(&s_cmd_router);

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

    ESP_LOGI(TAG, "Free heap: %" PRIu32 " B", esp_get_free_heap_size());

    /* 7. Subscribe main loop to Task Watchdog Timer (10s timeout in sdkconfig.defaults). */
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));

    while (true) {
        (void)aiot_safety_manager_tick(&s_safety_mgr, now_ms());
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(AIOT_HEARTBEAT_PERIOD_MS));
    }
}
