/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "aiot_profile.h"
#include "aiot_safety.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char id[AIOT_SAFETY_CHANNEL_ID_MAX];
    bool is_on;
    uint8_t gpio;
    bool active_low;
    uint32_t remaining_sec;
    uint32_t max_duration_sec;
    uint32_t min_cooldown_sec;
    uint32_t daily_count;
    uint32_t daily_max_count;
    bool interlock_tripped;
    uint32_t reject_total;
} aiot_hal_actuator_status_t;

typedef enum {
    AIOT_BTN_NONE = 0,
    AIOT_BTN_SHORT_PRESS,   /* 50..1500 ms on release (e.g., Improv BLE auth 60s) */
    AIOT_BTN_HOLD_3S,       /* >= 3000 ms, < 10000 ms (Wi-Fi reset, Claim kept) */
    AIOT_BTN_HOLD_10S,      /* >= 10000 ms (Factory reset, mfg_nvs preserved) */
} aiot_btn_event_t;

/**
 * Glitch-minimized safe OFF drive for a single GPIO.
 * Safe to call as the very first statement in app_main().
 */
void aiot_hal_force_gpio_safe_off(uint8_t gpio_num, bool active_low);

/**
 * Initialize multi-channel actuator HAL backed by safety_mgr and per-channel esp_timer auto-off.
 */
esp_err_t aiot_hal_init(const aiot_device_profile_t *profile, aiot_safety_manager_t *safety_mgr);

aiot_safety_err_t aiot_hal_actuator_on(const char *channel_id,
                                       uint32_t duration_sec,
                                       uint32_t *applied_sec);

esp_err_t aiot_hal_actuator_off(const char *channel_id);

aiot_safety_err_t aiot_hal_actuator_toggle(const char *channel_id,
                                           uint32_t duration_sec,
                                           uint32_t *applied_sec);

void aiot_hal_emergency_stop_all(void);

esp_err_t aiot_hal_set_active_low(const char *channel_id, bool active_low);

/**
 * Visually blink an actuator for physical identification/feedback.
 * Always leaves the actuator in safe OFF state afterward.
 */
void aiot_hal_identify_blink(const char *channel_id, int count, uint32_t half_period_ms);

esp_err_t aiot_hal_get_actuator_status(const char *channel_id, aiot_hal_actuator_status_t *out);

/**
 * Periodic housekeeping (syncs safety manager ticks and returns number of channels turned off).
 */
size_t aiot_hal_tick(void);

/* ESP32-C6 internal temperature sensor (-10 .. 80 C) */
esp_err_t aiot_hal_temp_init(void);
esp_err_t aiot_hal_read_temp_decideg_c(int32_t *out_decideg_c);

/* BOOT button (GPIO9, Active LOW with external 10k pull-up on schematic) */
esp_err_t aiot_hal_button_init(uint8_t gpio_num);
aiot_btn_event_t aiot_hal_button_poll(uint64_t now_ms);

#ifdef __cplusplus
}
#endif
