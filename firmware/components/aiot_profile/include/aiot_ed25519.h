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

/**
 * Pure C11 RFC 8032 Ed25519 signature verification.
 * Enforces canonical scalar S < L and canonical encoded public key point.
 */
bool aiot_ed25519_verify(const uint8_t sig[64],
                         const uint8_t *msg,
                         size_t msg_len,
                         const uint8_t pubkey[32]);

/**
 * Strict RFC 4648 Base64 decoder.
 * Rejects invalid characters, bad padding, and buffer overflow.
 */
bool aiot_base64_decode(const char *b64,
                        size_t b64_len,
                        uint8_t *out,
                        size_t out_cap,
                        size_t *out_len);

#ifdef __cplusplus
}
#endif
