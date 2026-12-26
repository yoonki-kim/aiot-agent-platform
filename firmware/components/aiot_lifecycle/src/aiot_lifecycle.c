/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "aiot_lifecycle.h"

#include <string.h>

static const char CLAIM_ALPHABET[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"; /* 32 chars (exact power of 2) */

void aiot_lifecycle_init(aiot_lifecycle_t *lc, bool claimed, const char *owner_hint)
{
    if (lc == NULL) {
        return;
    }
    memset(lc, 0, sizeof(*lc));
    lc->state = AIOT_STATE_FACTORY_UNPROVISIONED;
    lc->claimed = claimed;
    if (owner_hint != NULL && owner_hint[0] != '\0') {
        size_t len = strlen(owner_hint);
        if (len >= AIOT_OWNER_HINT_MAX) {
            len = AIOT_OWNER_HINT_MAX - 1U;
        }
        memcpy(lc->owner_hint, owner_hint, len);
        lc->owner_hint[len] = '\0';
    }
}

bool aiot_lifecycle_handle_event(aiot_lifecycle_t *lc, aiot_lifecycle_event_t evt)
{
    if (lc == NULL) {
        return false;
    }

    aiot_lifecycle_state_t prev = lc->state;
    aiot_lifecycle_state_t next = prev;

    /* Global physical reset overrides */
    if (evt == AIOT_EVT_BOOT_BTN_10S_FACTORY_RESET) {
        lc->claimed = false;
        lc->owner_hint[0] = '\0';
        lc->connect_fail_count = 0U;
        aiot_claim_clear(&lc->claim);
        next = AIOT_STATE_FACTORY_RESET;
    } else if (evt == AIOT_EVT_BOOT_BTN_3S_WIFI_RESET) {
        lc->connect_fail_count = 0U;
        next = AIOT_STATE_WIFI_PROVISIONING;
    } else {
        switch (prev) {
        case AIOT_STATE_FACTORY_UNPROVISIONED:
            if (evt == AIOT_EVT_BOOT_NO_WIFI) {
                next = AIOT_STATE_WIFI_PROVISIONING;
            } else if (evt == AIOT_EVT_BOOT_HAS_WIFI) {
                next = AIOT_STATE_CLOUD_CONNECTING;
            }
            break;

        case AIOT_STATE_WIFI_PROVISIONING:
            if (evt == AIOT_EVT_STA_CONNECTED_NEED_IDENTITY) {
                next = AIOT_STATE_IDENTITY_PROVISIONING;
            } else if (evt == AIOT_EVT_STA_CONNECTED_HAS_IDENTITY) {
                next = AIOT_STATE_CLOUD_CONNECTING;
            }
            break;

        case AIOT_STATE_IDENTITY_PROVISIONING:
            if (evt == AIOT_EVT_IDENTITY_PROVISIONED) {
                lc->connect_fail_count = 0U;
                next = AIOT_STATE_CLOUD_CONNECTING;
            } else if (evt == AIOT_EVT_CONNECT_FAIL_THRESHOLD) {
                next = AIOT_STATE_SAFE_RECOVERY;
            }
            break;

        case AIOT_STATE_CLOUD_CONNECTING:
            if (evt == AIOT_EVT_CLOUD_CONNECTED_UNCLAIMED) {
                lc->connect_fail_count = 0U;
                next = AIOT_STATE_UNCLAIMED_WAITING;
            } else if (evt == AIOT_EVT_CLOUD_CONNECTED_CLAIMED) {
                lc->connect_fail_count = 0U;
                next = AIOT_STATE_OPERATIONAL;
            } else if (evt == AIOT_EVT_CONNECT_FAIL_THRESHOLD) {
                next = AIOT_STATE_SAFE_RECOVERY;
            } else if (evt == AIOT_EVT_STA_CONNECTED_NEED_IDENTITY) {
                next = AIOT_STATE_IDENTITY_PROVISIONING;
            }
            break;

        case AIOT_STATE_UNCLAIMED_WAITING:
            if (evt == AIOT_EVT_CLAIM_CONFIRMED) {
                lc->claimed = true;
                aiot_claim_clear(&lc->claim);
                next = AIOT_STATE_OPERATIONAL;
            } else if (evt == AIOT_EVT_CONNECT_FAIL_THRESHOLD) {
                next = AIOT_STATE_SAFE_RECOVERY;
            }
            break;

        case AIOT_STATE_OPERATIONAL:
            if (evt == AIOT_EVT_OTA_START) {
                next = AIOT_STATE_OTA_UPDATING;
            } else if (evt == AIOT_EVT_CONNECT_FAIL_THRESHOLD) {
                next = AIOT_STATE_SAFE_RECOVERY;
            }
            break;

        case AIOT_STATE_OTA_UPDATING:
            if (evt == AIOT_EVT_OTA_CONFIRMED) {
                next = AIOT_STATE_OPERATIONAL;
            } else if (evt == AIOT_EVT_OTA_FAILED) {
                next = AIOT_STATE_SAFE_RECOVERY;
            }
            break;

        case AIOT_STATE_SAFE_RECOVERY:
            if (evt == AIOT_EVT_RECOVERY_REONBOARD) {
                next = AIOT_STATE_WIFI_PROVISIONING;
            } else if (evt == AIOT_EVT_BOOT_HAS_WIFI) {
                next = AIOT_STATE_CLOUD_CONNECTING;
            }
            break;

        case AIOT_STATE_FACTORY_RESET:
            next = AIOT_STATE_FACTORY_UNPROVISIONED;
            break;

        default:
            break;
        }
    }

    lc->state = next;
    return (next != prev);
}

const char *aiot_lifecycle_state_str(aiot_lifecycle_state_t state)
{
    switch (state) {
    case AIOT_STATE_FACTORY_UNPROVISIONED:  return "FACTORY_UNPROVISIONED";
    case AIOT_STATE_WIFI_PROVISIONING:      return "WIFI_PROVISIONING";
    case AIOT_STATE_IDENTITY_PROVISIONING:  return "IDENTITY_PROVISIONING";
    case AIOT_STATE_CLOUD_CONNECTING:       return "CLOUD_CONNECTING";
    case AIOT_STATE_UNCLAIMED_WAITING:      return "UNCLAIMED_WAITING";
    case AIOT_STATE_OPERATIONAL:            return "OPERATIONAL";
    case AIOT_STATE_OTA_UPDATING:           return "OTA_UPDATING";
    case AIOT_STATE_SAFE_RECOVERY:          return "SAFE_RECOVERY";
    case AIOT_STATE_FACTORY_RESET:          return "FACTORY_RESET";
    default:                                return "UNKNOWN";
    }
}

const char *aiot_lifecycle_event_str(aiot_lifecycle_event_t evt)
{
    switch (evt) {
    case AIOT_EVT_BOOT_NO_WIFI:                 return "BOOT_NO_WIFI";
    case AIOT_EVT_BOOT_HAS_WIFI:                return "BOOT_HAS_WIFI";
    case AIOT_EVT_STA_CONNECTED_NEED_IDENTITY:  return "STA_CONNECTED_NEED_IDENTITY";
    case AIOT_EVT_STA_CONNECTED_HAS_IDENTITY:   return "STA_CONNECTED_HAS_IDENTITY";
    case AIOT_EVT_IDENTITY_PROVISIONED:         return "IDENTITY_PROVISIONED";
    case AIOT_EVT_CLOUD_CONNECTED_UNCLAIMED:    return "CLOUD_CONNECTED_UNCLAIMED";
    case AIOT_EVT_CLOUD_CONNECTED_CLAIMED:      return "CLOUD_CONNECTED_CLAIMED";
    case AIOT_EVT_CLAIM_CONFIRMED:              return "CLAIM_CONFIRMED";
    case AIOT_EVT_OTA_START:                    return "OTA_START";
    case AIOT_EVT_OTA_CONFIRMED:                return "OTA_CONFIRMED";
    case AIOT_EVT_OTA_FAILED:                   return "OTA_FAILED";
    case AIOT_EVT_CONNECT_FAIL_THRESHOLD:       return "CONNECT_FAIL_THRESHOLD";
    case AIOT_EVT_RECOVERY_REONBOARD:           return "RECOVERY_REONBOARD";
    case AIOT_EVT_BOOT_BTN_3S_WIFI_RESET:       return "BOOT_BTN_3S_WIFI_RESET";
    case AIOT_EVT_BOOT_BTN_10S_FACTORY_RESET:   return "BOOT_BTN_10S_FACTORY_RESET";
    default:                                    return "UNKNOWN";
    }
}

bool aiot_claim_generate(const uint8_t rand_bytes[6], uint64_t now_ms, aiot_claim_code_t *out)
{
    if (rand_bytes == NULL || out == NULL) {
        return false;
    }

    /* 32-char alphabet => mask 0x1F yields perfectly uniform distribution with zero modulo bias. */
    out->code[0] = CLAIM_ALPHABET[rand_bytes[0] & 0x1FU];
    out->code[1] = CLAIM_ALPHABET[rand_bytes[1] & 0x1FU];
    out->code[2] = CLAIM_ALPHABET[rand_bytes[2] & 0x1FU];
    out->code[3] = '-';
    out->code[4] = CLAIM_ALPHABET[rand_bytes[3] & 0x1FU];
    out->code[5] = CLAIM_ALPHABET[rand_bytes[4] & 0x1FU];
    out->code[6] = CLAIM_ALPHABET[rand_bytes[5] & 0x1FU];
    out->code[7] = '\0';

    out->issued_at_ms = now_ms;
    out->expires_at_ms = now_ms + AIOT_CLAIM_TTL_MS;
    out->valid = true;
    return true;
}

bool aiot_claim_is_valid(const aiot_claim_code_t *claim, uint64_t now_ms)
{
    if (claim == NULL || !claim->valid) {
        return false;
    }
    return (now_ms < claim->expires_at_ms);
}

uint32_t aiot_claim_remaining_sec(const aiot_claim_code_t *claim, uint64_t now_ms)
{
    if (!aiot_claim_is_valid(claim, now_ms)) {
        return 0U;
    }
    uint64_t rem_ms = claim->expires_at_ms - now_ms;
    return (uint32_t)((rem_ms + 999ULL) / 1000ULL);
}

void aiot_claim_clear(aiot_claim_code_t *claim)
{
    if (claim == NULL) {
        return;
    }
    memset(claim, 0, sizeof(*claim));
}
