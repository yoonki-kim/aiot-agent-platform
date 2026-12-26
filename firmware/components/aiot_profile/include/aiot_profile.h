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

#define AIOT_PROFILE_MAX_ACTUATORS      (8U)
#define AIOT_PROFILE_MAX_SENSORS        (8U)
#define AIOT_PROFILE_MAX_CANONICAL_LEN  (4096U)
#define AIOT_PROFILE_STR_SHORT_MAX      (32U)
#define AIOT_PROFILE_STR_MED_MAX        (64U)
#define AIOT_PROFILE_MAX_DURATION_CAP   (3600U)
#define AIOT_PROFILE_MAX_GPIO           (30U)

typedef enum {
    AIOT_PROFILE_OK = 0,
    AIOT_PROFILE_ERR_INVALID_ARG,
    AIOT_PROFILE_ERR_INVALID_JSON,
    AIOT_PROFILE_ERR_MISSING_FIELD,
    AIOT_PROFILE_ERR_MISSING_SIGNATURE,
    AIOT_PROFILE_ERR_UNSUPPORTED_ALG,
    AIOT_PROFILE_ERR_BAD_SIGNATURE,
    AIOT_PROFILE_ERR_UNSAFE_DEFAULT,
    AIOT_PROFILE_ERR_INVALID_LIMIT,
    AIOT_PROFILE_ERR_BUF_TOO_SMALL,
} aiot_profile_err_t;

typedef struct {
    char id[AIOT_SAFETY_CHANNEL_ID_MAX];
    char name[AIOT_PROFILE_STR_MED_MAX];
    char type[AIOT_PROFILE_STR_SHORT_MAX];
    char risk_level[16];
    uint8_t gpio;
    bool active_low;
    bool default_on;
    aiot_safety_limits_t safety;
} aiot_actuator_profile_t;

typedef struct {
    char id[AIOT_SAFETY_CHANNEL_ID_MAX];
    char name[AIOT_PROFILE_STR_MED_MAX];
    char type[AIOT_PROFILE_STR_SHORT_MAX];
    char unit[16];
    int32_t range_min;
    int32_t range_max;
    bool has_range;
    uint32_t poll_interval_sec;
} aiot_sensor_profile_t;

typedef struct {
    char schema_version[16];
    char profile_version[AIOT_PROFILE_STR_SHORT_MAX];
    char board[AIOT_PROFILE_STR_SHORT_MAX];
    char hardware_rev[AIOT_PROFILE_STR_SHORT_MAX];
    char key_id[AIOT_PROFILE_STR_MED_MAX];
    aiot_actuator_profile_t actuators[AIOT_PROFILE_MAX_ACTUATORS];
    size_t actuator_count;
    aiot_sensor_profile_t sensors[AIOT_PROFILE_MAX_SENSORS];
    size_t sensor_count;
    bool signature_verified;
    bool fallback_active;
} aiot_device_profile_t;

/**
 * Pluggable Ed25519 verification callback.
 * When NULL is passed, aiot_ed25519_verify() is used by default.
 */
typedef bool (*aiot_profile_verify_fn_t)(const uint8_t sig[64],
                                         const uint8_t *msg,
                                         size_t msg_len,
                                         const uint8_t pubkey[32],
                                         void *user_ctx);

/**
 * Canonicalize a profile JSON object by stripping whitespace outside strings
 * and omitting the top-level "signature" member.
 * Matches Python: json.dumps(obj_without_sig, separators=(",", ":"), ensure_ascii=False).
 */
aiot_profile_err_t aiot_profile_canonicalize(const char *json,
                                             size_t json_len,
                                             char *out_buf,
                                             size_t out_cap,
                                             size_t *out_len);

/**
 * Strictly parse, verify Ed25519 signature, and validate safety constraints.
 */
aiot_profile_err_t aiot_profile_parse_and_verify(const char *json,
                                                 size_t json_len,
                                                 const uint8_t pubkey[32],
                                                 aiot_profile_verify_fn_t verify_fn,
                                                 void *user_ctx,
                                                 aiot_device_profile_t *out_profile);

/**
 * Populate conservative hardware-safe fallback profile for ESP32-C6 Super Mini.
 */
void aiot_profile_load_safe_fallback(aiot_device_profile_t *out_profile);

/**
 * Verify and load profile; on any error populate safe fallback and return the error code.
 */
aiot_profile_err_t aiot_profile_load_or_fallback(const char *json,
                                                 size_t json_len,
                                                 const uint8_t pubkey[32],
                                                 aiot_profile_verify_fn_t verify_fn,
                                                 void *user_ctx,
                                                 aiot_device_profile_t *out_profile);

/**
 * Return stable machine-readable error string.
 */
const char *aiot_profile_err_str(aiot_profile_err_t err);

#ifdef __cplusplus
}
#endif
