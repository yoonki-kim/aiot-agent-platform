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

/**
 * Start a lightweight UDP port-53 DNS responder that answers A queries with ap_ip_be
 * (network byte order) to trigger Captive Portal sheets on phones and laptops.
 */
esp_err_t dns_server_start(uint32_t ap_ip_be);

/**
 * Stop the Captive Portal DNS server and close its UDP socket cleanly.
 */
void dns_server_stop(void);

#ifdef __cplusplus
}
#endif
