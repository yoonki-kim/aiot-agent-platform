/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "aiot_safety.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AIOT_CMD_LRU_SIZE   (16U)
#define AIOT_CMD_ID_MAX     (64U)

typedef enum {
    AIOT_CMD_ACTION_UNKNOWN = 0,
    AIOT_CMD_ACTION_ON,
    AIOT_CMD_ACTION_OFF,
    AIOT_CMD_ACTION_EMERGENCY_STOP,
    AIOT_CMD_ACTION_IDENTIFY,
    AIOT_CMD_ACTION_REFRESH_TELEMETRY,
} aiot_cmd_action_t;

typedef enum {
    AIOT_CMD_OK = 0,
    AIOT_CMD_ERR_INVALID_JSON,
    AIOT_CMD_ERR_MISSING_FIELD,
    AIOT_CMD_ERR_UNKNOWN_ACTION,
    AIOT_CMD_ERR_UNKNOWN_CHANNEL,
    AIOT_CMD_ERR_DUPLICATE,
    AIOT_CMD_ERR_EXPIRED,
    AIOT_CMD_ERR_SAFETY_REJECTED,
} aiot_cmd_err_t;

typedef struct {
    char cmd_id[AIOT_CMD_ID_MAX];
    char channel[AIOT_SAFETY_CHANNEL_ID_MAX];
    aiot_cmd_action_t action;
    aiot_cmd_err_t status;
    aiot_safety_err_t safety_err;
    bool is_on;
    uint32_t requested_duration_sec;
    uint32_t applied_duration_sec;
    uint32_t limit_max_duration_sec;
    uint32_t daily_count;
} aiot_cmd_result_t;

typedef struct {
    char entries[AIOT_CMD_LRU_SIZE][AIOT_CMD_ID_MAX];
    size_t count;
} aiot_cmd_router_t;

void aiot_cmd_router_init(aiot_cmd_router_t *router);

/**
 * Parse and route a JSON command with expiry validation, 16-entry LRU idempotency,
 * and mandatory safety engine enforcement.
 *
 * Pass now_epoch_sec == 0 when wall-clock time (SNTP) is not yet synced to skip expiry check.
 */
aiot_cmd_err_t aiot_cmd_router_handle(aiot_cmd_router_t *router,
                                      aiot_safety_manager_t *safety_mgr,
                                      const char *json,
                                      size_t json_len,
                                      uint64_t now_ms,
                                      int64_t now_epoch_sec,
                                      aiot_cmd_result_t *out);

const char *aiot_cmd_err_str(aiot_cmd_err_t err, aiot_safety_err_t safety_err);

#ifdef __cplusplus
}
#endif
