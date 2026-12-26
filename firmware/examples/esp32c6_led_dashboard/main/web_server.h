/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Start the embedded HTTP server serving the LED dashboard, REST API,
 * and Captive Portal redirect probes.
 */
esp_err_t web_server_start(void);

#ifdef __cplusplus
}
#endif
