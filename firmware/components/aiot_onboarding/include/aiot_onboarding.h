/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "aiot_lifecycle.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AIOT_ONB_MAX_SCAN_ITEMS     (15U)
#define AIOT_ONB_STA_TIMEOUT_SEC    (15U)
#define AIOT_ONB_AP_SHUTDOWN_SEC    (15U)

typedef struct {
    char ssid[33];
    int8_t rssi;
    char auth[16];
} aiot_onb_scan_item_t;

typedef struct {
    char mode[16];          /* "STA" or "APSTA_PORTAL" */
    bool portal_active;
    bool sta_connected;
    char sta_ssid[33];
    char sta_ip[16];
    char ap_ssid[33];
    char ap_ip[16];
    int32_t rssi_dbm;
    int32_t ap_shutdown_in_sec;
    char claim_code[AIOT_CLAIM_CODE_BUF_LEN];
    uint32_t claim_ttl_sec;
} aiot_onb_info_t;

typedef struct {
    const char *device_id;
    const char *fw_version;
    const char *primary_channel_id;
    const uint8_t mac[6];
    bool mfg_cert_provisioned;
    aiot_lifecycle_t *lifecycle;
} aiot_onb_config_t;

/**
 * Initialize Wi-Fi netifs, attempt saved STA connection if credentials exist,
 * otherwise launch open SoftAP Captive Portal ("AIoT-C6-<MAC4>") with UDP/53 DNS hijack.
 */
esp_err_t aiot_onboarding_init(const aiot_onb_config_t *cfg);

/**
 * Start embedded Captive Portal & Phase 2A regression HTTP server on port 80.
 */
esp_err_t aiot_onboarding_start_http(void);

/**
 * Periodic housekeeping (deferred 15s SoftAP shutdown + heap check, deferred reboot).
 */
void aiot_onboarding_poll(void);

bool aiot_onboarding_is_portal_active(void);

esp_err_t aiot_onboarding_scan(aiot_onb_scan_item_t *out_list, size_t max_items, size_t *out_count);

esp_err_t aiot_onboarding_connect(const char *ssid,
                                  const char *password,
                                  char *out_ip,
                                  size_t out_ip_len,
                                  char *out_err,
                                  size_t out_err_len);

/**
 * Erase ONLY Wi-Fi credentials ("aiot_wifi" namespace) and reboot in 1 second.
 * Claim status and mfg_nvs are preserved.
 */
esp_err_t aiot_onboarding_reset_wifi_and_reboot(void);

/**
 * Erase Wi-Fi credentials ("aiot_wifi") and Claim status ("aiot_lc"),
 * then reboot in 1 second. mfg_nvs is strictly preserved.
 */
esp_err_t aiot_onboarding_factory_reset_and_reboot(void);

void aiot_onboarding_get_info(aiot_onb_info_t *out);

esp_err_t aiot_onboarding_get_rssi(int32_t *out_rssi_dbm);

const char *aiot_onboarding_get_device_id(void);
const char *aiot_onboarding_get_fw_version(void);
const char *aiot_onboarding_get_primary_channel(void);
const char *aiot_onboarding_get_lifecycle_state_str(void);

#ifdef __cplusplus
}
#endif
