/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Load persisted claim status from default "nvs" partition (namespace "aiot_lc").
 * Never accesses or modifies "mfg_nvs".
 */
esp_err_t aiot_lifecycle_nvs_load(bool *out_claimed, char *out_owner_hint, size_t hint_cap);

/**
 * Persist claim status to default "nvs" partition (namespace "aiot_lc").
 */
esp_err_t aiot_lifecycle_nvs_save(bool claimed, const char *owner_hint);

/**
 * Erase claim status in default "nvs" partition (namespace "aiot_lc").
 * Used during 10-second factory reset while keeping "mfg_nvs" intact.
 */
esp_err_t aiot_lifecycle_nvs_clear(void);

#ifdef __cplusplus
}
#endif
