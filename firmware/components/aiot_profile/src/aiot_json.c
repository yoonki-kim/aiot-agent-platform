/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "aiot_json.h"

#include <limits.h>
#include <string.h>

#define AIOT_JSON_MAX_DEPTH (16U)

static bool is_ws(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

const char *aiot_json_skip_ws(const char *p, const char *end)
{
    while (p < end && is_ws(*p)) {
        p++;
    }
    return p;
}

static bool is_hex(char c)
{
    return (c >= '0' && c <= '9') ||
           (c >= 'a' && c <= 'f') ||
           (c >= 'A' && c <= 'F');
}

static bool parse_string_raw(const char *p, const char *end, const char **next)
{
    if (p >= end || *p != '"') {
        return false;
    }
    p++;
    while (p < end) {
        unsigned char c = (unsigned char)*p;
        if (c == '"') {
            *next = p + 1;
            return true;
        }
        if (c < 0x20U) {
            return false;
        }
        if (c == '\\') {
            p++;
            if (p >= end) {
                return false;
            }
            char esc = *p;
            if (esc == '"' || esc == '\\' || esc == '/' ||
                esc == 'b' || esc == 'f' || esc == 'n' ||
                esc == 'r' || esc == 't') {
                p++;
            } else if (esc == 'u') {
                if (end - p < 5) {
                    return false;
                }
                for (int i = 1; i <= 4; i++) {
                    if (!is_hex(p[i])) {
                        return false;
                    }
                }
                p += 5;
            } else {
                return false;
            }
        } else {
            p++;
        }
    }
    return false;
}

static bool parse_number_raw(const char *p, const char *end, const char **next)
{
    if (p < end && *p == '-') {
        p++;
    }
    if (p >= end) {
        return false;
    }
    if (*p == '0') {
        p++;
    } else if (*p >= '1' && *p <= '9') {
        while (p < end && *p >= '0' && *p <= '9') {
            p++;
        }
    } else {
        return false;
    }
    if (p < end && *p == '.') {
        p++;
        if (p >= end || *p < '0' || *p > '9') {
            return false;
        }
        while (p < end && *p >= '0' && *p <= '9') {
            p++;
        }
    }
    if (p < end && (*p == 'e' || *p == 'E')) {
        p++;
        if (p < end && (*p == '+' || *p == '-')) {
            p++;
        }
        if (p >= end || *p < '0' || *p > '9') {
            return false;
        }
        while (p < end && *p >= '0' && *p <= '9') {
            p++;
        }
    }
    *next = p;
    return true;
}

static bool parse_value_depth(const char *p, const char *end, const char **next, unsigned depth)
{
    if (depth > AIOT_JSON_MAX_DEPTH) {
        return false;
    }
    p = aiot_json_skip_ws(p, end);
    if (p >= end) {
        return false;
    }

    char c = *p;
    if (c == '"') {
        return parse_string_raw(p, end, next);
    }
    if (c == '{') {
        p = aiot_json_skip_ws(p + 1, end);
        if (p >= end) {
            return false;
        }
        if (*p == '}') {
            *next = p + 1;
            return true;
        }
        for (;;) {
            p = aiot_json_skip_ws(p, end);
            if (!parse_string_raw(p, end, &p)) {
                return false;
            }
            p = aiot_json_skip_ws(p, end);
            if (p >= end || *p != ':') {
                return false;
            }
            p++;
            if (!parse_value_depth(p, end, &p, depth + 1U)) {
                return false;
            }
            p = aiot_json_skip_ws(p, end);
            if (p >= end) {
                return false;
            }
            if (*p == ',') {
                p++;
                continue;
            }
            if (*p == '}') {
                *next = p + 1;
                return true;
            }
            return false;
        }
    }
    if (c == '[') {
        p = aiot_json_skip_ws(p + 1, end);
        if (p >= end) {
            return false;
        }
        if (*p == ']') {
            *next = p + 1;
            return true;
        }
        for (;;) {
            if (!parse_value_depth(p, end, &p, depth + 1U)) {
                return false;
            }
            p = aiot_json_skip_ws(p, end);
            if (p >= end) {
                return false;
            }
            if (*p == ',') {
                p++;
                continue;
            }
            if (*p == ']') {
                *next = p + 1;
                return true;
            }
            return false;
        }
    }
    if (c == 't' && (end - p) >= 4 && memcmp(p, "true", 4) == 0) {
        *next = p + 4;
        return true;
    }
    if (c == 'f' && (end - p) >= 5 && memcmp(p, "false", 5) == 0) {
        *next = p + 5;
        return true;
    }
    if (c == 'n' && (end - p) >= 4 && memcmp(p, "null", 4) == 0) {
        *next = p + 4;
        return true;
    }
    if (c == '-' || (c >= '0' && c <= '9')) {
        return parse_number_raw(p, end, next);
    }

    return false;
}

bool aiot_json_validate_value(const char *p, const char *end, aiot_json_span_t *out)
{
    if (p == NULL || end == NULL || p > end) {
        return false;
    }
    p = aiot_json_skip_ws(p, end);
    const char *next = NULL;
    if (!parse_value_depth(p, end, &next, 0U)) {
        return false;
    }
    if (out != NULL) {
        out->ptr = p;
        out->len = (size_t)(next - p);
    }
    return true;
}

bool aiot_json_obj_get(aiot_json_span_t obj, const char *key, aiot_json_span_t *out_val)
{
    if (obj.ptr == NULL || obj.len < 2 || key == NULL || out_val == NULL) {
        return false;
    }

    const char *end = obj.ptr + obj.len;
    const char *p = aiot_json_skip_ws(obj.ptr, end);
    if (p >= end || *p != '{') {
        return false;
    }
    p = aiot_json_skip_ws(p + 1, end);
    if (p >= end || *p == '}') {
        return false;
    }

    size_t key_len = strlen(key);

    for (;;) {
        p = aiot_json_skip_ws(p, end);
        const char *kstart = p;
        const char *kend = NULL;
        if (!parse_string_raw(p, end, &kend)) {
            return false;
        }
        bool match = false;
        if ((size_t)(kend - kstart) == key_len + 2U &&
            memcmp(kstart + 1, key, key_len) == 0) {
            match = true;
        }

        p = aiot_json_skip_ws(kend, end);
        if (p >= end || *p != ':') {
            return false;
        }
        p = aiot_json_skip_ws(p + 1, end);

        const char *vstart = p;
        const char *vend = NULL;
        if (!parse_value_depth(p, end, &vend, 0U)) {
            return false;
        }
        if (match) {
            out_val->ptr = vstart;
            out_val->len = (size_t)(vend - vstart);
            return true;
        }

        p = aiot_json_skip_ws(vend, end);
        if (p >= end) {
            return false;
        }
        if (*p == ',') {
            p++;
            continue;
        }
        return false;
    }
}

bool aiot_json_arr_next(aiot_json_span_t arr, const char **cursor, aiot_json_span_t *out_elem)
{
    if (arr.ptr == NULL || arr.len < 2 || cursor == NULL || out_elem == NULL) {
        return false;
    }

    const char *end = arr.ptr + arr.len;
    const char *p = *cursor;
    if (p == NULL) {
        p = aiot_json_skip_ws(arr.ptr, end);
        if (p >= end || *p != '[') {
            return false;
        }
        p++;
    }

    p = aiot_json_skip_ws(p, end);
    if (p >= end || *p == ']') {
        *cursor = end;
        return false;
    }

    const char *estart = p;
    const char *eend = NULL;
    if (!parse_value_depth(p, end, &eend, 0U)) {
        *cursor = end;
        return false;
    }

    out_elem->ptr = estart;
    out_elem->len = (size_t)(eend - estart);

    p = aiot_json_skip_ws(eend, end);
    if (p < end && *p == ',') {
        *cursor = p + 1;
        return true;
    }
    if (p < end && *p == ']') {
        *cursor = p;
        return true;
    }
    *cursor = end;
    return false;
}

bool aiot_json_as_string(aiot_json_span_t val, char *out_buf, size_t out_cap)
{
    if (val.ptr == NULL || val.len < 2 || out_buf == NULL || out_cap == 0) {
        return false;
    }
    if (val.ptr[0] != '"' || val.ptr[val.len - 1] != '"') {
        return false;
    }

    const char *p = val.ptr + 1;
    const char *end = val.ptr + val.len - 1;
    size_t w = 0;

    while (p < end) {
        char c = *p++;
        if (c == '\\') {
            if (p >= end) {
                return false;
            }
            char esc = *p++;
            switch (esc) {
            case '"':  c = '"';  break;
            case '\\': c = '\\'; break;
            case '/':  c = '/';  break;
            case 'b':  c = '\b'; break;
            case 'f':  c = '\f'; break;
            case 'n':  c = '\n'; break;
            case 'r':  c = '\r'; break;
            case 't':  c = '\t'; break;
            default:
                return false;
            }
        }
        if (w + 1 >= out_cap) {
            return false;
        }
        out_buf[w++] = c;
    }
    out_buf[w] = '\0';
    return true;
}

bool aiot_json_as_bool(aiot_json_span_t val, bool *out_val)
{
    if (val.ptr == NULL || out_val == NULL) {
        return false;
    }
    if (val.len == 4 && memcmp(val.ptr, "true", 4) == 0) {
        *out_val = true;
        return true;
    }
    if (val.len == 5 && memcmp(val.ptr, "false", 5) == 0) {
        *out_val = false;
        return true;
    }
    return false;
}

bool aiot_json_as_int64(aiot_json_span_t val, int64_t *out_val)
{
    if (val.ptr == NULL || val.len == 0 || out_val == NULL) {
        return false;
    }

    const char *p = val.ptr;
    const char *end = val.ptr + val.len;
    bool neg = false;

    if (*p == '-') {
        neg = true;
        p++;
        if (p >= end) {
            return false;
        }
    }

    uint64_t acc = 0;
    uint64_t limit = neg ? ((uint64_t)INT64_MAX + 1ULL) : (uint64_t)INT64_MAX;

    if (*p == '0' && (end - p) > 1) {
        return false;
    }

    while (p < end) {
        char c = *p++;
        if (c < '0' || c > '9') {
            return false;
        }
        uint64_t digit = (uint64_t)(c - '0');
        if (acc > (limit - digit) / 10ULL) {
            return false;
        }
        acc = acc * 10ULL + digit;
    }

    if (neg) {
        if (acc == (uint64_t)INT64_MAX + 1ULL) {
            *out_val = INT64_MIN;
        } else {
            *out_val = -(int64_t)acc;
        }
    } else {
        *out_val = (int64_t)acc;
    }
    return true;
}

bool aiot_json_as_uint32(aiot_json_span_t val, uint32_t *out_val)
{
    int64_t v = 0;
    if (!aiot_json_as_int64(val, &v) || v < 0 || v > (int64_t)UINT32_MAX) {
        return false;
    }
    *out_val = (uint32_t)v;
    return true;
}
