/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AIOT_SAFETY_DAY_MS          (86400000ULL)
#define AIOT_SAFETY_MAX_CHANNELS    (8U)
#define AIOT_SAFETY_CHANNEL_ID_MAX  (32U)

typedef struct {
    uint32_t max_duration_sec;
    uint32_t min_cooldown_sec;
    uint32_t daily_max_count;
} aiot_safety_limits_t;

typedef struct {
    uint32_t invalid_arg;
    uint32_t max_duration;
    uint32_t cooldown;
    uint32_t daily_limit;
    uint32_t interlock;
    uint32_t total;
} aiot_safety_reject_counts_t;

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
    aiot_safety_reject_counts_t reject_counts;
} aiot_safety_state_t;

typedef enum {
    AIOT_SAFETY_OK = 0,
    AIOT_SAFETY_ERR_INVALID_ARG,
    AIOT_SAFETY_ERR_MAX_DURATION_EXCEEDED,
    AIOT_SAFETY_ERR_COOLDOWN_ACTIVE,
    AIOT_SAFETY_ERR_DAILY_LIMIT_REACHED,
    AIOT_SAFETY_ERR_INTERLOCK_TRIPPED,
} aiot_safety_err_t;

typedef struct {
    char id[AIOT_SAFETY_CHANNEL_ID_MAX];
    bool active;
    aiot_safety_state_t state;
} aiot_safety_channel_t;

typedef struct {
    aiot_safety_channel_t channels[AIOT_SAFETY_MAX_CHANNELS];
    size_t count;
} aiot_safety_manager_t;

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
 * Advance safety timer state. Returns true if the actuator auto-transitioned from ON to OFF.
 */
bool aiot_safety_tick(aiot_safety_state_t *st, uint64_t now_ms);

/**
 * Return remaining auto-off time rounded up in whole seconds (0 when OFF or expired).
 */
uint32_t aiot_safety_remaining_sec(const aiot_safety_state_t *st, uint64_t now_ms);

/**
 * Return stable machine-readable error code string.
 */
const char *aiot_safety_err_str(aiot_safety_err_t err);

/* Multi-channel safety manager */

void aiot_safety_manager_init(aiot_safety_manager_t *mgr);

aiot_safety_err_t aiot_safety_manager_register(aiot_safety_manager_t *mgr,
                                               const char *channel_id,
                                               aiot_safety_limits_t limits,
                                               uint64_t now_ms);

aiot_safety_channel_t *aiot_safety_manager_find(aiot_safety_manager_t *mgr,
                                                const char *channel_id);

const aiot_safety_channel_t *aiot_safety_manager_find_const(const aiot_safety_manager_t *mgr,
                                                            const char *channel_id);

aiot_safety_err_t aiot_safety_manager_request_on(aiot_safety_manager_t *mgr,
                                                 const char *channel_id,
                                                 uint32_t duration_sec,
                                                 uint64_t now_ms,
                                                 uint32_t *applied_duration_sec);

aiot_safety_err_t aiot_safety_manager_force_off(aiot_safety_manager_t *mgr,
                                                const char *channel_id,
                                                uint64_t now_ms);

void aiot_safety_manager_emergency_stop_all(aiot_safety_manager_t *mgr, uint64_t now_ms);

size_t aiot_safety_manager_tick(aiot_safety_manager_t *mgr, uint64_t now_ms);

uint32_t aiot_safety_manager_total_blocks(const aiot_safety_manager_t *mgr);

#ifdef __cplusplus
}
#endif
