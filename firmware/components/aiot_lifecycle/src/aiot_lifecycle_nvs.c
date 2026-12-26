/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "aiot_lifecycle_nvs.h"

#include <string.h>

#include "esp_log.h"
#include "nvs.h"

static const char *TAG = "aiot_lc_nvs";

#define NVS_NS_LC        "aiot_lc"
#define NVS_KEY_CLAIMED  "claimed"
#define NVS_KEY_OWNER    "owner_hint"

esp_err_t aiot_lifecycle_nvs_load(bool *out_claimed, char *out_owner_hint, size_t hint_cap)
{
    if (out_claimed != NULL) {
        *out_claimed = false;
    }
    if (out_owner_hint != NULL && hint_cap > 0U) {
        out_owner_hint[0] = '\0';
    }

    nvs_handle_t h = 0;
    esp_err_t err = nvs_open(NVS_NS_LC, NVS_READONLY, &h);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return ESP_OK;
    }
    if (err != ESP_OK) {
        return err;
    }

    uint8_t claimed = 0U;
    if (nvs_get_u8(h, NVS_KEY_CLAIMED, &claimed) == ESP_OK && out_claimed != NULL) {
        *out_claimed = (claimed != 0U);
    }

    if (out_owner_hint != NULL && hint_cap > 0U) {
        size_t len = hint_cap;
        if (nvs_get_str(h, NVS_KEY_OWNER, out_owner_hint, &len) != ESP_OK) {
            out_owner_hint[0] = '\0';
        }
    }

    nvs_close(h);
    return ESP_OK;
}

esp_err_t aiot_lifecycle_nvs_save(bool claimed, const char *owner_hint)
{
    nvs_handle_t h = 0;
    esp_err_t err = nvs_open(NVS_NS_LC, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        return err;
    }

    err = nvs_set_u8(h, NVS_KEY_CLAIMED, claimed ? 1U : 0U);
    if (err == ESP_OK) {
        err = nvs_set_str(h, NVS_KEY_OWNER, (owner_hint != NULL) ? owner_hint : "");
    }
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    return err;
}

esp_err_t aiot_lifecycle_nvs_clear(void)
{
    nvs_handle_t h = 0;
    esp_err_t err = nvs_open(NVS_NS_LC, NVS_READWRITE, &h);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return ESP_OK;
    }
    if (err != ESP_OK) {
        return err;
    }

    err = nvs_erase_all(h);
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    ESP_LOGW(TAG, "Cleared lifecycle/claim state in '%s' (mfg_nvs preserved)", NVS_NS_LC);
    return err;
}
