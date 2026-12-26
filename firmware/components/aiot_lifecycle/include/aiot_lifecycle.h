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

#define AIOT_CLAIM_TTL_SEC          (600U)
#define AIOT_CLAIM_TTL_MS           (600000ULL)
#define AIOT_CLAIM_CODE_BUF_LEN     (8U)   /* "XXX-XXX\0" */
#define AIOT_OWNER_HINT_MAX         (32U)

typedef enum {
    AIOT_STATE_FACTORY_UNPROVISIONED = 0,
    AIOT_STATE_WIFI_PROVISIONING,
    AIOT_STATE_IDENTITY_PROVISIONING,
    AIOT_STATE_CLOUD_CONNECTING,
    AIOT_STATE_UNCLAIMED_WAITING,
    AIOT_STATE_OPERATIONAL,
    AIOT_STATE_OTA_UPDATING,
    AIOT_STATE_SAFE_RECOVERY,
    AIOT_STATE_FACTORY_RESET,
} aiot_lifecycle_state_t;

typedef enum {
    AIOT_EVT_BOOT_NO_WIFI = 0,
    AIOT_EVT_BOOT_HAS_WIFI,
    AIOT_EVT_STA_CONNECTED_NEED_IDENTITY,
    AIOT_EVT_STA_CONNECTED_HAS_IDENTITY,
    AIOT_EVT_IDENTITY_PROVISIONED,
    AIOT_EVT_CLOUD_CONNECTED_UNCLAIMED,
    AIOT_EVT_CLOUD_CONNECTED_CLAIMED,
    AIOT_EVT_CLAIM_CONFIRMED,
    AIOT_EVT_OTA_START,
    AIOT_EVT_OTA_CONFIRMED,
    AIOT_EVT_OTA_FAILED,
    AIOT_EVT_CONNECT_FAIL_THRESHOLD,
    AIOT_EVT_RECOVERY_REONBOARD,
    AIOT_EVT_BOOT_BTN_3S_WIFI_RESET,
    AIOT_EVT_BOOT_BTN_10S_FACTORY_RESET,
} aiot_lifecycle_event_t;

typedef struct {
    char code[AIOT_CLAIM_CODE_BUF_LEN];
    uint64_t issued_at_ms;
    uint64_t expires_at_ms;
    bool valid;
} aiot_claim_code_t;

typedef struct {
    aiot_lifecycle_state_t state;
    bool claimed;
    char owner_hint[AIOT_OWNER_HINT_MAX];
    uint32_t connect_fail_count;
    aiot_claim_code_t claim;
} aiot_lifecycle_t;

void aiot_lifecycle_init(aiot_lifecycle_t *lc, bool claimed, const char *owner_hint);

/**
 * Apply an FSM event. Returns true if state transitioned.
 */
bool aiot_lifecycle_handle_event(aiot_lifecycle_t *lc, aiot_lifecycle_event_t evt);

const char *aiot_lifecycle_state_str(aiot_lifecycle_state_t state);
const char *aiot_lifecycle_event_str(aiot_lifecycle_event_t evt);

/**
 * Generate an unambiguous 6-character Claim Code formatted as "XXX-XXX"
 * using alphabet ABCDEFGHJKLMNPQRSTUVWXYZ23456789 (omits 0, O, 1, I).
 * TTL defaults to AIOT_CLAIM_TTL_SEC (600 s).
 */
bool aiot_claim_generate(const uint8_t rand_bytes[6], uint64_t now_ms, aiot_claim_code_t *out);

bool aiot_claim_is_valid(const aiot_claim_code_t *claim, uint64_t now_ms);

uint32_t aiot_claim_remaining_sec(const aiot_claim_code_t *claim, uint64_t now_ms);

void aiot_claim_clear(aiot_claim_code_t *claim);

#ifdef __cplusplus
}
#endif
