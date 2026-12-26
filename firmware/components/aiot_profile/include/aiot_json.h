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
 * Non-owning span referencing a raw JSON value inside the caller's buffer.
 * No dynamic allocation is performed anywhere in this module.
 */
typedef struct {
    const char *ptr;
    size_t len;
} aiot_json_span_t;

/**
 * Skip JSON whitespace (space, tab, LF, CR) in [p, end).
 */
const char *aiot_json_skip_ws(const char *p, const char *end);

/**
 * Validate a single JSON value starting at p (ignoring leading whitespace).
 * On success returns true and writes the exact trimmed value span to *out.
 */
bool aiot_json_validate_value(const char *p, const char *end, aiot_json_span_t *out);

/**
 * Look up an exact key inside a JSON object span `{...}`.
 * Returns true if found and writes the value span to *out_val.
 */
bool aiot_json_obj_get(aiot_json_span_t obj, const char *key, aiot_json_span_t *out_val);

/**
 * Iterate over elements inside a JSON array span `[...]`.
 * Initialize *cursor = arr.ptr + 1 (after opening '['), or NULL to start automatically.
 * Returns true while yielding elements; returns false at the end or on syntax error.
 */
bool aiot_json_arr_next(aiot_json_span_t arr, const char **cursor, aiot_json_span_t *out_elem);

/**
 * Decode a JSON string span `"..."` into out_buf (NUL-terminated).
 * Handles escapes: \", \\, \/, \b, \f, \n, \r, \t.
 */
bool aiot_json_as_string(aiot_json_span_t val, char *out_buf, size_t out_cap);

/**
 * Decode a JSON boolean span (`true` / `false`).
 */
bool aiot_json_as_bool(aiot_json_span_t val, bool *out_val);

/**
 * Decode a JSON integer span into int64_t (rejects floats/exponents/trailing chars).
 */
bool aiot_json_as_int64(aiot_json_span_t val, int64_t *out_val);

/**
 * Decode a non-negative JSON integer span into uint32_t.
 */
bool aiot_json_as_uint32(aiot_json_span_t val, uint32_t *out_val);

#ifdef __cplusplus
}
#endif
