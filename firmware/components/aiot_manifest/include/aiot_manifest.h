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

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    AIOT_MANIFEST_OK = 0,
    AIOT_MANIFEST_ERR_INVALID_ARG,
    AIOT_MANIFEST_ERR_BUF_TOO_SMALL,
} aiot_manifest_err_t;

typedef struct {
    const char *cmd_id;
    bool ok;
    const char *error_code;
    const char *channel;
    bool is_on;
    uint32_t auto_off_in_sec;
    uint32_t daily_count;
    uint32_t requested_duration_sec;
    uint32_t limit_max_duration_sec;
} aiot_manifest_ack_t;

typedef struct {
    int64_t ts_epoch_sec;
    int32_t soc_temp_decideg_c; /* Tenths of degree Celsius (e.g. 384 => 38.4 C) */
    int32_t rssi_dbm;
    uint32_t uptime_sec;
    uint32_t free_heap_bytes;
    uint32_t largest_block_bytes;
    uint32_t safety_blocks_total;
    const char *reset_reason;
    const char *fw_version;
    const char *ota_slot;
} aiot_telemetry_snapshot_t;

/**
 * Serialize self-describing Capability Manifest JSON (devices/{id}/manifest).
 */
aiot_manifest_err_t aiot_manifest_serialize_capability(const aiot_device_profile_t *profile,
                                                       const char *device_id,
                                                       const char *fw_version,
                                                       char *out,
                                                       size_t out_cap,
                                                       size_t *out_len);

/**
 * Serialize actuator state JSON (devices/{id}/state).
 */
aiot_manifest_err_t aiot_manifest_serialize_state(const aiot_safety_channel_t *ch,
                                                  uint64_t now_ms,
                                                  char *out,
                                                  size_t out_cap,
                                                  size_t *out_len);

/**
 * Serialize command ACK JSON (devices/{id}/ack).
 */
aiot_manifest_err_t aiot_manifest_serialize_ack(const aiot_manifest_ack_t *ack,
                                                char *out,
                                                size_t out_cap,
                                                size_t *out_len);

/**
 * Serialize telemetry snapshot JSON (devices/{id}/telemetry).
 */
aiot_manifest_err_t aiot_manifest_serialize_telemetry(const aiot_telemetry_snapshot_t *snap,
                                                      char *out,
                                                      size_t out_cap,
                                                      size_t *out_len);

#ifdef __cplusplus
}
#endif
