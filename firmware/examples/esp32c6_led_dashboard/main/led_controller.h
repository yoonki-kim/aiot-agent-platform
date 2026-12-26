/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_err.h"
#include "safety_engine.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool is_on;
    int gpio;
    bool active_low;
    uint32_t remaining_sec;
    uint32_t max_duration_sec;
    uint32_t min_cooldown_sec;
    uint32_t daily_count;
    uint32_t daily_max_count;
    bool interlock_tripped;
} led_status_t;

/**
 * Initialize LED GPIO immediately into safe OFF state, then start safety state and timer.
 */
esp_err_t led_controller_init(gpio_num_t gpio, bool active_low, aiot_safety_limits_t limits);

/**
 * Turn LED ON through the safety guardrail state machine.
 */
aiot_safety_err_t led_controller_set_on(uint32_t duration_sec, uint32_t *applied_sec);

/**
 * Force LED OFF immediately and cancel auto-off timer.
 */
void led_controller_set_off(void);

/**
 * Toggle LED state (ON obeys safety guardrails; OFF always succeeds).
 */
aiot_safety_err_t led_controller_toggle(uint32_t duration_sec, uint32_t *applied_sec);

/**
 * Update polarity (Active HIGH / Active LOW) and immediately reapply the current logical state.
 */
void led_controller_set_active_low(bool active_low);

/**
 * Thread-safe status snapshot.
 */
void led_controller_get_status(led_status_t *out);

/**
 * Physical-button reset confirmation blink (forces OFF first, then blinks N times).
 */
void led_controller_blink_reset(int count);

#ifdef __cplusplus
}
#endif
