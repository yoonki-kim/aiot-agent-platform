/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WIFI_PORTAL_MAX_SCAN_ITEMS 15

typedef struct {
    char ssid[33];
    int8_t rssi;
    char auth[16];
} wifi_scan_item_t;

typedef struct {
    char mode[16];       /* "STA" or "APSTA_PORTAL" */
    bool portal_active;
    bool sta_connected;
    char sta_ssid[33];
    char sta_ip[16];
    char ap_ssid[33];
    char ap_ip[16];
} wifi_portal_info_t;

/**
 * Initialize Wi-Fi netifs, attempt STA connection from NVS if present,
 * otherwise start open SoftAP Captive Portal (WIFI_MODE_APSTA + DNS hijack).
 */
esp_err_t wifi_portal_init(void);

/**
 * Periodic housekeeping called from main task (handles deferred SoftAP shutdown and reboot).
 */
void wifi_portal_poll(void);

/**
 * Returns true if Captive Portal redirect mode is currently active.
 */
bool wifi_portal_is_active(void);

/**
 * Scan nearby 2.4GHz Wi-Fi networks, deduplicated by SSID keeping strongest RSSI.
 */
esp_err_t wifi_portal_scan(wifi_scan_item_t *out_list, size_t max_items, size_t *out_count);

/**
 * Connect to router SSID/password, persist to NVS on success, and schedule SoftAP shutdown.
 */
esp_err_t wifi_portal_connect(const char *ssid,
                              const char *password,
                              char *out_ip,
                              size_t out_ip_len,
                              char *out_err,
                              size_t out_err_len);

/**
 * Erase stored Wi-Fi credentials from NVS and schedule a clean reboot in 1 second.
 */
esp_err_t wifi_portal_reset_credentials_and_reboot(void);

/**
 * Thread-safe snapshot of current Wi-Fi and portal state.
 */
void wifi_portal_get_info(wifi_portal_info_t *out);

#ifdef __cplusplus
}
#endif
