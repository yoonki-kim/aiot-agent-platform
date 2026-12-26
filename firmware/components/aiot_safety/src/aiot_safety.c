/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "aiot_safety.h"

#include <string.h>

static void record_reject(aiot_safety_state_t *st, aiot_safety_err_t err)
{
    if (st == NULL || err == AIOT_SAFETY_OK) {
        return;
    }

    switch (err) {
    case AIOT_SAFETY_ERR_INVALID_ARG:
        st->reject_counts.invalid_arg++;
        break;
    case AIOT_SAFETY_ERR_MAX_DURATION_EXCEEDED:
        st->reject_counts.max_duration++;
        break;
    case AIOT_SAFETY_ERR_COOLDOWN_ACTIVE:
        st->reject_counts.cooldown++;
        break;
    case AIOT_SAFETY_ERR_DAILY_LIMIT_REACHED:
        st->reject_counts.daily_limit++;
        break;
    case AIOT_SAFETY_ERR_INTERLOCK_TRIPPED:
        st->reject_counts.interlock++;
        break;
    default:
        break;
    }
    st->reject_counts.total++;
}

void aiot_safety_init(aiot_safety_state_t *st, aiot_safety_limits_t limits, uint64_t now_ms)
{
    if (st == NULL) {
        return;
    }

    memset(st, 0, sizeof(*st));
    st->is_on = false;
    st->day_window_start_ms = now_ms;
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
    if (st == NULL) {
        return AIOT_SAFETY_ERR_INVALID_ARG;
    }

    if (st->limits.max_duration_sec == 0) {
        record_reject(st, AIOT_SAFETY_ERR_INVALID_ARG);
        return AIOT_SAFETY_ERR_INVALID_ARG;
    }

    aiot_safety_refresh_window(st, now_ms);

    if (st->interlock_tripped) {
        record_reject(st, AIOT_SAFETY_ERR_INTERLOCK_TRIPPED);
        return AIOT_SAFETY_ERR_INTERLOCK_TRIPPED;
    }

    uint32_t effective_sec = (duration_sec == 0) ? st->limits.max_duration_sec : duration_sec;
    if (effective_sec > st->limits.max_duration_sec) {
        record_reject(st, AIOT_SAFETY_ERR_MAX_DURATION_EXCEEDED);
        return AIOT_SAFETY_ERR_MAX_DURATION_EXCEEDED;
    }

    if (!st->is_on) {
        if (st->has_turned_off && st->limits.min_cooldown_sec > 0) {
            uint64_t cooldown_ms = (uint64_t)st->limits.min_cooldown_sec * 1000ULL;
            if (now_ms >= st->last_off_at_ms && (now_ms - st->last_off_at_ms) < cooldown_ms) {
                record_reject(st, AIOT_SAFETY_ERR_COOLDOWN_ACTIVE);
                return AIOT_SAFETY_ERR_COOLDOWN_ACTIVE;
            }
        }

        if (st->daily_count >= st->limits.daily_max_count) {
            record_reject(st, AIOT_SAFETY_ERR_DAILY_LIMIT_REACHED);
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

bool aiot_safety_tick(aiot_safety_state_t *st, uint64_t now_ms)
{
    if (st == NULL) {
        return false;
    }

    aiot_safety_refresh_window(st, now_ms);

    if (st->is_on && now_ms >= st->auto_off_at_ms) {
        st->last_off_at_ms = st->auto_off_at_ms;
        st->has_turned_off = true;
        st->is_on = false;
        st->auto_off_at_ms = 0;
        return true;
    }

    return false;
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

void aiot_safety_manager_init(aiot_safety_manager_t *mgr)
{
    if (mgr == NULL) {
        return;
    }
    memset(mgr, 0, sizeof(*mgr));
}

aiot_safety_channel_t *aiot_safety_manager_find(aiot_safety_manager_t *mgr,
                                                const char *channel_id)
{
    if (mgr == NULL || channel_id == NULL || channel_id[0] == '\0') {
        return NULL;
    }

    for (size_t i = 0; i < AIOT_SAFETY_MAX_CHANNELS; i++) {
        if (mgr->channels[i].active && strcmp(mgr->channels[i].id, channel_id) == 0) {
            return &mgr->channels[i];
        }
    }
    return NULL;
}

const aiot_safety_channel_t *aiot_safety_manager_find_const(const aiot_safety_manager_t *mgr,
                                                            const char *channel_id)
{
    if (mgr == NULL || channel_id == NULL || channel_id[0] == '\0') {
        return NULL;
    }

    for (size_t i = 0; i < AIOT_SAFETY_MAX_CHANNELS; i++) {
        if (mgr->channels[i].active && strcmp(mgr->channels[i].id, channel_id) == 0) {
            return &mgr->channels[i];
        }
    }
    return NULL;
}

aiot_safety_err_t aiot_safety_manager_register(aiot_safety_manager_t *mgr,
                                               const char *channel_id,
                                               aiot_safety_limits_t limits,
                                               uint64_t now_ms)
{
    if (mgr == NULL || channel_id == NULL || channel_id[0] == '\0') {
        return AIOT_SAFETY_ERR_INVALID_ARG;
    }

    size_t len = strlen(channel_id);
    if (len >= AIOT_SAFETY_CHANNEL_ID_MAX || limits.max_duration_sec == 0) {
        return AIOT_SAFETY_ERR_INVALID_ARG;
    }

    if (aiot_safety_manager_find(mgr, channel_id) != NULL) {
        return AIOT_SAFETY_ERR_INVALID_ARG;
    }

    for (size_t i = 0; i < AIOT_SAFETY_MAX_CHANNELS; i++) {
        if (!mgr->channels[i].active) {
            memcpy(mgr->channels[i].id, channel_id, len + 1);
            mgr->channels[i].active = true;
            aiot_safety_init(&mgr->channels[i].state, limits, now_ms);
            mgr->count++;
            return AIOT_SAFETY_OK;
        }
    }

    return AIOT_SAFETY_ERR_INVALID_ARG;
}

aiot_safety_err_t aiot_safety_manager_request_on(aiot_safety_manager_t *mgr,
                                                 const char *channel_id,
                                                 uint32_t duration_sec,
                                                 uint64_t now_ms,
                                                 uint32_t *applied_duration_sec)
{
    aiot_safety_channel_t *ch = aiot_safety_manager_find(mgr, channel_id);
    if (ch == NULL) {
        return AIOT_SAFETY_ERR_INVALID_ARG;
    }
    return aiot_safety_request_on(&ch->state, duration_sec, now_ms, applied_duration_sec);
}

aiot_safety_err_t aiot_safety_manager_force_off(aiot_safety_manager_t *mgr,
                                                const char *channel_id,
                                                uint64_t now_ms)
{
    aiot_safety_channel_t *ch = aiot_safety_manager_find(mgr, channel_id);
    if (ch == NULL) {
        return AIOT_SAFETY_ERR_INVALID_ARG;
    }
    aiot_safety_force_off(&ch->state, now_ms);
    return AIOT_SAFETY_OK;
}

void aiot_safety_manager_emergency_stop_all(aiot_safety_manager_t *mgr, uint64_t now_ms)
{
    if (mgr == NULL) {
        return;
    }

    for (size_t i = 0; i < AIOT_SAFETY_MAX_CHANNELS; i++) {
        if (mgr->channels[i].active) {
            aiot_safety_force_off(&mgr->channels[i].state, now_ms);
        }
    }
}

size_t aiot_safety_manager_tick(aiot_safety_manager_t *mgr, uint64_t now_ms)
{
    if (mgr == NULL) {
        return 0;
    }

    size_t turned_off = 0;
    for (size_t i = 0; i < AIOT_SAFETY_MAX_CHANNELS; i++) {
        if (mgr->channels[i].active && aiot_safety_tick(&mgr->channels[i].state, now_ms)) {
            turned_off++;
        }
    }
    return turned_off;
}

uint32_t aiot_safety_manager_total_blocks(const aiot_safety_manager_t *mgr)
{
    if (mgr == NULL) {
        return 0;
    }

    uint32_t total = 0;
    for (size_t i = 0; i < AIOT_SAFETY_MAX_CHANNELS; i++) {
        if (mgr->channels[i].active) {
            total += mgr->channels[i].state.reject_counts.total;
        }
    }
    return total;
}
