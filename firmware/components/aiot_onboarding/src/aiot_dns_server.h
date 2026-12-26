/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t aiot_dns_server_start(uint32_t ap_ip_be);
void aiot_dns_server_stop(void);

#ifdef __cplusplus
}
#endif
