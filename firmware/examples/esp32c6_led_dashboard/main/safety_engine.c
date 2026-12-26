/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "safety_engine.h"

#include <stddef.h>

void aiot_safety_init(aiot_safety_state_t *st, aiot_safety_limits_t limits, uint64_t now_ms)
{
    if (st == NULL) {
        return;
    }

    st->is_on = false;
    st->turned_on_at_ms = 0;
    st->auto_off_at_ms = 0;
    st->last_off_at_ms = 0;
    st->has_turned_off = false;
    st->daily_count = 0;
    st->day_window_start_ms = now_ms;
    st->interlock_tripped = false;
    st->limits = limits;
}

void aiot_safety_refresh_window(aiot_safety_state_t *st, uint64_t now_ms)
{
    if (st == NULL) {
        return;
    }

    if (now_ms >= st->day_window_start_ms &&
        (now_ms - st->day_window_start_ms) >= AIOT_SAFETY_DAY_MS) {
        st->daily_count = 0;
        st->day_window_start_ms = now_ms;
    }
}

aiot_safety_err_t aiot_safety_request_on(aiot_safety_state_t *st,
                                         uint32_t duration_sec,
                                         uint64_t now_ms,
                                         uint32_t *applied_duration_sec)
{
    if (st == NULL || st->limits.max_duration_sec == 0) {
        return AIOT_SAFETY_ERR_INVALID_ARG;
    }

    aiot_safety_refresh_window(st, now_ms);

    if (st->interlock_tripped) {
        return AIOT_SAFETY_ERR_INTERLOCK_TRIPPED;
    }

    uint32_t effective_sec = (duration_sec == 0) ? st->limits.max_duration_sec : duration_sec;
    if (effective_sec > st->limits.max_duration_sec) {
        return AIOT_SAFETY_ERR_MAX_DURATION_EXCEEDED;
    }

    if (!st->is_on) {
        if (st->has_turned_off && st->limits.min_cooldown_sec > 0) {
            uint64_t cooldown_ms = (uint64_t)st->limits.min_cooldown_sec * 1000ULL;
            if (now_ms >= st->last_off_at_ms && (now_ms - st->last_off_at_ms) < cooldown_ms) {
                return AIOT_SAFETY_ERR_COOLDOWN_ACTIVE;
            }
        }

        if (st->daily_count >= st->limits.daily_max_count) {
            return AIOT_SAFETY_ERR_DAILY_LIMIT_REACHED;
        }

        st->daily_count++;
        st->is_on = true;
        st->turned_on_at_ms = now_ms;
    }

    st->auto_off_at_ms = now_ms + ((uint64_t)effective_sec * 1000ULL);
    if (applied_duration_sec != NULL) {
        *applied_duration_sec = effective_sec;
    }

    return AIOT_SAFETY_OK;
}

void aiot_safety_force_off(aiot_safety_state_t *st, uint64_t now_ms)
{
    if (st == NULL) {
        return;
    }

    if (st->is_on) {
        st->last_off_at_ms = now_ms;
        st->has_turned_off = true;
    }
    st->is_on = false;
    st->auto_off_at_ms = 0;
}

void aiot_safety_set_interlock(aiot_safety_state_t *st, bool tripped, uint64_t now_ms)
{
    if (st == NULL) {
        return;
    }

    st->interlock_tripped = tripped;
    if (tripped && st->is_on) {
        aiot_safety_force_off(st, now_ms);
    }
}

uint32_t aiot_safety_remaining_sec(const aiot_safety_state_t *st, uint64_t now_ms)
{
    if (st == NULL || !st->is_on || now_ms >= st->auto_off_at_ms) {
        return 0;
    }

    uint64_t rem_ms = st->auto_off_at_ms - now_ms;
    return (uint32_t)((rem_ms + 999ULL) / 1000ULL);
}

const char *aiot_safety_err_str(aiot_safety_err_t err)
{
    switch (err) {
    case AIOT_SAFETY_OK:
        return "OK";
    case AIOT_SAFETY_ERR_INVALID_ARG:
        return "ERR_INVALID_ARG";
    case AIOT_SAFETY_ERR_MAX_DURATION_EXCEEDED:
        return "ERR_MAX_DURATION_EXCEEDED";
    case AIOT_SAFETY_ERR_COOLDOWN_ACTIVE:
        return "ERR_COOLDOWN_ACTIVE";
    case AIOT_SAFETY_ERR_DAILY_LIMIT_REACHED:
        return "ERR_DAILY_LIMIT_REACHED";
    case AIOT_SAFETY_ERR_INTERLOCK_TRIPPED:
        return "ERR_INTERLOCK_TRIPPED";
    default:
        return "ERR_UNKNOWN";
    }
}
