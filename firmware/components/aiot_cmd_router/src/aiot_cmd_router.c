/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "aiot_cmd_router.h"

#include <string.h>

#include "aiot_json.h"

void aiot_cmd_router_init(aiot_cmd_router_t *router)
{
    if (router == NULL) {
        return;
    }
    memset(router, 0, sizeof(*router));
}

static bool lru_seen_and_promote(aiot_cmd_router_t *router, const char *cmd_id)
{
    for (size_t i = 0; i < router->count; i++) {
        if (strcmp(router->entries[i], cmd_id) == 0) {
            /* Promote found entry to index 0 (MRU) */
            if (i > 0U) {
                char saved[AIOT_CMD_ID_MAX];
                memcpy(saved, router->entries[i], sizeof(saved));
                for (size_t j = i; j > 0U; j--) {
                    memcpy(router->entries[j], router->entries[j - 1U], AIOT_CMD_ID_MAX);
                }
                memcpy(router->entries[0], saved, sizeof(saved));
            }
            return true;
        }
    }
    return false;
}

static void lru_insert_mru(aiot_cmd_router_t *router, const char *cmd_id)
{
    size_t shift_end = (router->count < AIOT_CMD_LRU_SIZE)
                           ? router->count
                           : (AIOT_CMD_LRU_SIZE - 1U);
    for (size_t j = shift_end; j > 0U; j--) {
        memcpy(router->entries[j], router->entries[j - 1U], AIOT_CMD_ID_MAX);
    }
    size_t len = strlen(cmd_id);
    if (len >= AIOT_CMD_ID_MAX) {
        len = AIOT_CMD_ID_MAX - 1U;
    }
    memcpy(router->entries[0], cmd_id, len);
    router->entries[0][len] = '\0';
    if (router->count < AIOT_CMD_LRU_SIZE) {
        router->count++;
    }
}

static aiot_cmd_action_t parse_action(const char *s)
{
    if (strcmp(s, "ON") == 0) {
        return AIOT_CMD_ACTION_ON;
    }
    if (strcmp(s, "OFF") == 0) {
        return AIOT_CMD_ACTION_OFF;
    }
    if (strcmp(s, "EMERGENCY_STOP") == 0 || strcmp(s, "emergency_stop") == 0) {
        return AIOT_CMD_ACTION_EMERGENCY_STOP;
    }
    if (strcmp(s, "IDENTIFY") == 0 || strcmp(s, "identify") == 0) {
        return AIOT_CMD_ACTION_IDENTIFY;
    }
    if (strcmp(s, "REFRESH_TELEMETRY") == 0 || strcmp(s, "refresh_telemetry") == 0) {
        return AIOT_CMD_ACTION_REFRESH_TELEMETRY;
    }
    return AIOT_CMD_ACTION_UNKNOWN;
}

aiot_cmd_err_t aiot_cmd_router_handle(aiot_cmd_router_t *router,
                                      aiot_safety_manager_t *safety_mgr,
                                      const char *json,
                                      size_t json_len,
                                      uint64_t now_ms,
                                      int64_t now_epoch_sec,
                                      aiot_cmd_result_t *out)
{
    if (router == NULL || safety_mgr == NULL || json == NULL || out == NULL) {
        return AIOT_CMD_ERR_INVALID_JSON;
    }

    memset(out, 0, sizeof(*out));
    out->status = AIOT_CMD_ERR_INVALID_JSON;
    out->safety_err = AIOT_SAFETY_OK;

    aiot_json_span_t root;
    const char *end = json + json_len;
    if (!aiot_json_validate_value(json, end, &root) ||
        aiot_json_skip_ws(root.ptr + root.len, end) != end ||
        root.ptr[0] != '{') {
        return out->status;
    }

    /* Required: cmd_id */
    aiot_json_span_t v;
    if (!aiot_json_obj_get(root, "cmd_id", &v)) {
        out->status = AIOT_CMD_ERR_MISSING_FIELD;
        return out->status;
    }
    if (!aiot_json_as_string(v, out->cmd_id, sizeof(out->cmd_id)) || out->cmd_id[0] == '\0') {
        out->status = AIOT_CMD_ERR_INVALID_JSON;
        return out->status;
    }

    /* Required: action */
    char action_str[32];
    if (!aiot_json_obj_get(root, "action", &v)) {
        out->status = AIOT_CMD_ERR_MISSING_FIELD;
        return out->status;
    }
    if (!aiot_json_as_string(v, action_str, sizeof(action_str)) || action_str[0] == '\0') {
        out->status = AIOT_CMD_ERR_INVALID_JSON;
        return out->status;
    }
    out->action = parse_action(action_str);
    if (out->action == AIOT_CMD_ACTION_UNKNOWN) {
        out->status = AIOT_CMD_ERR_UNKNOWN_ACTION;
        return out->status;
    }

    /* Optional: channel */
    if (aiot_json_obj_get(root, "channel", &v)) {
        if (!aiot_json_as_string(v, out->channel, sizeof(out->channel))) {
            out->status = AIOT_CMD_ERR_INVALID_JSON;
            return out->status;
        }
    }

    /* Optional: duration_sec */
    uint32_t duration_sec = 0U;
    if (aiot_json_obj_get(root, "duration_sec", &v)) {
        if (!aiot_json_as_uint32(v, &duration_sec)) {
            out->status = AIOT_CMD_ERR_INVALID_JSON;
            return out->status;
        }
    }
    out->requested_duration_sec = duration_sec;

    /* Optional: expires_at (replay protection) */
    int64_t expires_at = 0;
    if (aiot_json_obj_get(root, "expires_at", &v)) {
        if (!aiot_json_as_int64(v, &expires_at)) {
            out->status = AIOT_CMD_ERR_INVALID_JSON;
            return out->status;
        }
    }
    if (expires_at > 0 && now_epoch_sec > 0 && now_epoch_sec > expires_at) {
        out->status = AIOT_CMD_ERR_EXPIRED;
        return out->status;
    }

    /* Idempotency check (16-entry LRU) */
    if (lru_seen_and_promote(router, out->cmd_id)) {
        out->status = AIOT_CMD_ERR_DUPLICATE;
        return out->status;
    }

    /* Record as seen (MRU) */
    lru_insert_mru(router, out->cmd_id);

    /* Dispatch */
    switch (out->action) {
    case AIOT_CMD_ACTION_ON: {
        if (out->channel[0] == '\0') {
            out->status = AIOT_CMD_ERR_MISSING_FIELD;
            return out->status;
        }
        aiot_safety_channel_t *ch = aiot_safety_manager_find(safety_mgr, out->channel);
        if (ch == NULL) {
            out->status = AIOT_CMD_ERR_UNKNOWN_CHANNEL;
            return out->status;
        }
        out->limit_max_duration_sec = ch->state.limits.max_duration_sec;

        uint32_t applied = 0U;
        aiot_safety_err_t serr = aiot_safety_request_on(&ch->state, duration_sec, now_ms, &applied);
        out->safety_err = serr;
        out->is_on = ch->state.is_on;
        out->daily_count = ch->state.daily_count;
        if (serr != AIOT_SAFETY_OK) {
            out->status = AIOT_CMD_ERR_SAFETY_REJECTED;
            return out->status;
        }
        out->applied_duration_sec = applied;
        out->status = AIOT_CMD_OK;
        return out->status;
    }

    case AIOT_CMD_ACTION_OFF: {
        if (out->channel[0] == '\0') {
            out->status = AIOT_CMD_ERR_MISSING_FIELD;
            return out->status;
        }
        aiot_safety_channel_t *ch = aiot_safety_manager_find(safety_mgr, out->channel);
        if (ch == NULL) {
            out->status = AIOT_CMD_ERR_UNKNOWN_CHANNEL;
            return out->status;
        }
        aiot_safety_force_off(&ch->state, now_ms);
        out->is_on = false;
        out->daily_count = ch->state.daily_count;
        out->status = AIOT_CMD_OK;
        return out->status;
    }

    case AIOT_CMD_ACTION_EMERGENCY_STOP:
        if (out->channel[0] != '\0') {
            aiot_safety_channel_t *ch = aiot_safety_manager_find(safety_mgr, out->channel);
            if (ch == NULL) {
                out->status = AIOT_CMD_ERR_UNKNOWN_CHANNEL;
                return out->status;
            }
            aiot_safety_force_off(&ch->state, now_ms);
            out->daily_count = ch->state.daily_count;
        } else {
            aiot_safety_manager_emergency_stop_all(safety_mgr, now_ms);
        }
        out->is_on = false;
        out->status = AIOT_CMD_OK;
        return out->status;

    case AIOT_CMD_ACTION_IDENTIFY:
    case AIOT_CMD_ACTION_REFRESH_TELEMETRY:
        out->status = AIOT_CMD_OK;
        return out->status;

    default:
        out->status = AIOT_CMD_ERR_UNKNOWN_ACTION;
        return out->status;
    }
}

const char *aiot_cmd_err_str(aiot_cmd_err_t err, aiot_safety_err_t safety_err)
{
    switch (err) {
    case AIOT_CMD_OK:
        return "OK";
    case AIOT_CMD_ERR_INVALID_JSON:
        return "ERR_INVALID_JSON";
    case AIOT_CMD_ERR_MISSING_FIELD:
        return "ERR_MISSING_FIELD";
    case AIOT_CMD_ERR_UNKNOWN_ACTION:
        return "ERR_UNKNOWN_ACTION";
    case AIOT_CMD_ERR_UNKNOWN_CHANNEL:
        return "ERR_UNKNOWN_CHANNEL";
    case AIOT_CMD_ERR_DUPLICATE:
        return "ERR_DUPLICATE_CMD";
    case AIOT_CMD_ERR_EXPIRED:
        return "ERR_CMD_EXPIRED";
    case AIOT_CMD_ERR_SAFETY_REJECTED:
        return aiot_safety_err_str(safety_err);
    default:
        return "ERR_UNKNOWN";
    }
}
