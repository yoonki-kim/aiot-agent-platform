/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AIOT_SAFETY_DAY_MS (86400000ULL)

typedef struct {
    uint32_t max_duration_sec;
    uint32_t min_cooldown_sec;
    uint32_t daily_max_count;
} aiot_safety_limits_t;

typedef struct {
    bool is_on;
    uint64_t turned_on_at_ms;
    uint64_t auto_off_at_ms;
    uint64_t last_off_at_ms;
    bool has_turned_off;
    uint32_t daily_count;
    uint64_t day_window_start_ms;
    bool interlock_tripped;
    aiot_safety_limits_t limits;
} aiot_safety_state_t;

typedef enum {
    AIOT_SAFETY_OK = 0,
    AIOT_SAFETY_ERR_INVALID_ARG,
    AIOT_SAFETY_ERR_MAX_DURATION_EXCEEDED,
    AIOT_SAFETY_ERR_COOLDOWN_ACTIVE,
    AIOT_SAFETY_ERR_DAILY_LIMIT_REACHED,
    AIOT_SAFETY_ERR_INTERLOCK_TRIPPED,
} aiot_safety_err_t;

/**
 * Initialize safety state machine in guaranteed OFF state.
 */
void aiot_safety_init(aiot_safety_state_t *st, aiot_safety_limits_t limits, uint64_t now_ms);

/**
 * Request actuator activation for duration_sec seconds.
 * Passing duration_sec == 0 clamps safely to limits.max_duration_sec (never indefinite).
 */
aiot_safety_err_t aiot_safety_request_on(aiot_safety_state_t *st,
                                         uint32_t duration_sec,
                                         uint64_t now_ms,
                                         uint32_t *applied_duration_sec);

/**
 * Force actuator OFF immediately. Always succeeds regardless of cooldown or quotas.
 */
void aiot_safety_force_off(aiot_safety_state_t *st, uint64_t now_ms);

/**
 * Update sensor interlock state. Tripping forces actuator OFF immediately.
 */
void aiot_safety_set_interlock(aiot_safety_state_t *st, bool tripped, uint64_t now_ms);

/**
 * Refresh rolling 24h daily window counters if elapsed.
 */
void aiot_safety_refresh_window(aiot_safety_state_t *st, uint64_t now_ms);

/**
 * Return remaining auto-off time rounded up in whole seconds (0 when OFF or expired).
 */
uint32_t aiot_safety_remaining_sec(const aiot_safety_state_t *st, uint64_t now_ms);

/**
 * Return stable machine-readable error code string.
 */
const char *aiot_safety_err_str(aiot_safety_err_t err);

#ifdef __cplusplus
}
#endif
