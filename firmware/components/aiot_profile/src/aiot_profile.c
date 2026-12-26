/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "aiot_profile.h"

#include <string.h>

#include "aiot_ed25519.h"
#include "aiot_json.h"

static bool copy_minified_value(aiot_json_span_t val,
                                char *out,
                                size_t out_cap,
                                size_t *pos)
{
    const char *p = val.ptr;
    const char *end = val.ptr + val.len;
    bool in_str = false;
    bool escape = false;

    while (p < end) {
        char c = *p++;
        if (in_str) {
            if (*pos + 1U >= out_cap) {
                return false;
            }
            out[(*pos)++] = c;
            if (escape) {
                escape = false;
            } else if (c == '\\') {
                escape = true;
            } else if (c == '"') {
                in_str = false;
            }
        } else {
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                continue;
            }
            if (*pos + 1U >= out_cap) {
                return false;
            }
            out[(*pos)++] = c;
            if (c == '"') {
                in_str = true;
            }
        }
    }
    return true;
}

aiot_profile_err_t aiot_profile_canonicalize(const char *json,
                                             size_t json_len,
                                             char *out_buf,
                                             size_t out_cap,
                                             size_t *out_len)
{
    if (json == NULL || out_buf == NULL || out_cap < 3U) {
        return AIOT_PROFILE_ERR_INVALID_ARG;
    }

    aiot_json_span_t root;
    const char *end = json + json_len;
    if (!aiot_json_validate_value(json, end, &root)) {
        return AIOT_PROFILE_ERR_INVALID_JSON;
    }
    if (aiot_json_skip_ws(root.ptr + root.len, end) != end) {
        return AIOT_PROFILE_ERR_INVALID_JSON;
    }
    if (root.len < 2U || root.ptr[0] != '{' || root.ptr[root.len - 1U] != '}') {
        return AIOT_PROFILE_ERR_INVALID_JSON;
    }

    size_t pos = 0;
    out_buf[pos++] = '{';

    const char *p = aiot_json_skip_ws(root.ptr + 1U, root.ptr + root.len - 1U);
    const char *obj_end = root.ptr + root.len - 1U;
    bool first_emitted = false;

    while (p < obj_end) {
        p = aiot_json_skip_ws(p, obj_end);
        if (p >= obj_end) {
            break;
        }

        aiot_json_span_t key_span;
        if (!aiot_json_validate_value(p, obj_end, &key_span) ||
            key_span.len < 2U || key_span.ptr[0] != '"') {
            return AIOT_PROFILE_ERR_INVALID_JSON;
        }
        p = aiot_json_skip_ws(key_span.ptr + key_span.len, obj_end);
        if (p >= obj_end || *p != ':') {
            return AIOT_PROFILE_ERR_INVALID_JSON;
        }
        p = aiot_json_skip_ws(p + 1U, obj_end);

        aiot_json_span_t val_span;
        if (!aiot_json_validate_value(p, obj_end, &val_span)) {
            return AIOT_PROFILE_ERR_INVALID_JSON;
        }

        bool is_sig = (key_span.len == 11U &&
                       memcmp(key_span.ptr, "\"signature\"", 11U) == 0);
        if (!is_sig) {
            if (first_emitted) {
                if (pos + 1U >= out_cap) {
                    return AIOT_PROFILE_ERR_BUF_TOO_SMALL;
                }
                out_buf[pos++] = ',';
            }
            if (!copy_minified_value(key_span, out_buf, out_cap, &pos)) {
                return AIOT_PROFILE_ERR_BUF_TOO_SMALL;
            }
            if (pos + 1U >= out_cap) {
                return AIOT_PROFILE_ERR_BUF_TOO_SMALL;
            }
            out_buf[pos++] = ':';
            if (!copy_minified_value(val_span, out_buf, out_cap, &pos)) {
                return AIOT_PROFILE_ERR_BUF_TOO_SMALL;
            }
            first_emitted = true;
        }

        p = aiot_json_skip_ws(val_span.ptr + val_span.len, obj_end);
        if (p >= obj_end) {
            break;
        }
        if (*p == ',') {
            p++;
            continue;
        }
        return AIOT_PROFILE_ERR_INVALID_JSON;
    }

    if (pos + 2U > out_cap) {
        return AIOT_PROFILE_ERR_BUF_TOO_SMALL;
    }
    out_buf[pos++] = '}';
    out_buf[pos] = '\0';

    if (out_len != NULL) {
        *out_len = pos;
    }
    return AIOT_PROFILE_OK;
}

static aiot_profile_err_t get_req_str(aiot_json_span_t obj,
                                      const char *key,
                                      char *out,
                                      size_t cap)
{
    aiot_json_span_t val;
    if (!aiot_json_obj_get(obj, key, &val)) {
        return AIOT_PROFILE_ERR_MISSING_FIELD;
    }
    if (!aiot_json_as_string(val, out, cap) || out[0] == '\0') {
        return AIOT_PROFILE_ERR_INVALID_JSON;
    }
    return AIOT_PROFILE_OK;
}

static bool default_verify_adapter(const uint8_t sig[64],
                                   const uint8_t *msg,
                                   size_t msg_len,
                                   const uint8_t pubkey[32],
                                   void *user_ctx)
{
    (void)user_ctx;
    return aiot_ed25519_verify(sig, msg, msg_len, pubkey);
}

aiot_profile_err_t aiot_profile_parse_and_verify(const char *json,
                                                 size_t json_len,
                                                 const uint8_t pubkey[32],
                                                 aiot_profile_verify_fn_t verify_fn,
                                                 void *user_ctx,
                                                 aiot_device_profile_t *out_profile)
{
    if (json == NULL || out_profile == NULL || json_len == 0U) {
        return AIOT_PROFILE_ERR_INVALID_ARG;
    }

    aiot_json_span_t root;
    const char *end = json + json_len;
    if (!aiot_json_validate_value(json, end, &root) ||
        aiot_json_skip_ws(root.ptr + root.len, end) != end ||
        root.ptr[0] != '{') {
        return AIOT_PROFILE_ERR_INVALID_JSON;
    }

    /* 1. Extract and validate signature metadata */
    aiot_json_span_t sig_obj;
    if (!aiot_json_obj_get(root, "signature", &sig_obj) || sig_obj.ptr[0] != '{') {
        return AIOT_PROFILE_ERR_MISSING_SIGNATURE;
    }

    char alg[32];
    if (get_req_str(sig_obj, "alg", alg, sizeof(alg)) != AIOT_PROFILE_OK) {
        return AIOT_PROFILE_ERR_MISSING_SIGNATURE;
    }
    if (strcmp(alg, "Ed25519") != 0) {
        return AIOT_PROFILE_ERR_UNSUPPORTED_ALG;
    }

    char key_id[AIOT_PROFILE_STR_MED_MAX];
    if (get_req_str(sig_obj, "key_id", key_id, sizeof(key_id)) != AIOT_PROFILE_OK) {
        return AIOT_PROFILE_ERR_MISSING_SIGNATURE;
    }

    char sig_b64[128];
    if (get_req_str(sig_obj, "value", sig_b64, sizeof(sig_b64)) != AIOT_PROFILE_OK) {
        return AIOT_PROFILE_ERR_MISSING_SIGNATURE;
    }

    uint8_t sig_bytes[64];
    size_t sig_len = 0;
    if (!aiot_base64_decode(sig_b64, strlen(sig_b64), sig_bytes, sizeof(sig_bytes), &sig_len) ||
        sig_len != 64U) {
        return AIOT_PROFILE_ERR_BAD_SIGNATURE;
    }

    if (pubkey == NULL) {
        return AIOT_PROFILE_ERR_BAD_SIGNATURE;
    }

    /* 2. Canonicalize and verify Ed25519 signature */
    static char canonical[AIOT_PROFILE_MAX_CANONICAL_LEN];
    size_t canonical_len = 0;
    aiot_profile_err_t cerr = aiot_profile_canonicalize(json, json_len,
                                                        canonical, sizeof(canonical),
                                                        &canonical_len);
    if (cerr != AIOT_PROFILE_OK) {
        return cerr;
    }

    aiot_profile_verify_fn_t vfn = (verify_fn != NULL) ? verify_fn : default_verify_adapter;
    if (!vfn(sig_bytes, (const uint8_t *)canonical, canonical_len, pubkey, user_ctx)) {
        return AIOT_PROFILE_ERR_BAD_SIGNATURE;
    }

    /* 3. Parse profile fields into temporary struct */
    aiot_device_profile_t tmp;
    memset(&tmp, 0, sizeof(tmp));

    aiot_profile_err_t err;
    if ((err = get_req_str(root, "schema_version", tmp.schema_version, sizeof(tmp.schema_version))) != AIOT_PROFILE_OK ||
        (err = get_req_str(root, "profile_version", tmp.profile_version, sizeof(tmp.profile_version))) != AIOT_PROFILE_OK ||
        (err = get_req_str(root, "board", tmp.board, sizeof(tmp.board))) != AIOT_PROFILE_OK ||
        (err = get_req_str(root, "hardware_rev", tmp.hardware_rev, sizeof(tmp.hardware_rev))) != AIOT_PROFILE_OK) {
        return err;
    }
    memcpy(tmp.key_id, key_id, strlen(key_id) + 1U);

    /* 4. Parse actuators (mandatory >= 1) */
    aiot_json_span_t act_arr;
    if (!aiot_json_obj_get(root, "actuators", &act_arr) || act_arr.ptr[0] != '[') {
        return AIOT_PROFILE_ERR_MISSING_FIELD;
    }

    const char *cursor = NULL;
    aiot_json_span_t elem;
    while (aiot_json_arr_next(act_arr, &cursor, &elem)) {
        if (elem.ptr[0] != '{') {
            return AIOT_PROFILE_ERR_INVALID_JSON;
        }
        if (tmp.actuator_count >= AIOT_PROFILE_MAX_ACTUATORS) {
            return AIOT_PROFILE_ERR_INVALID_LIMIT;
        }
        aiot_actuator_profile_t *act = &tmp.actuators[tmp.actuator_count];
        char default_state[16];
        aiot_json_span_t v;
        uint32_t gpio = 0;

        if ((err = get_req_str(elem, "id", act->id, sizeof(act->id))) != AIOT_PROFILE_OK ||
            (err = get_req_str(elem, "name", act->name, sizeof(act->name))) != AIOT_PROFILE_OK ||
            (err = get_req_str(elem, "type", act->type, sizeof(act->type))) != AIOT_PROFILE_OK ||
            (err = get_req_str(elem, "default_state", default_state, sizeof(default_state))) != AIOT_PROFILE_OK) {
            return err;
        }

        if (strcmp(default_state, "OFF") != 0) {
            return AIOT_PROFILE_ERR_UNSAFE_DEFAULT;
        }
        act->default_on = false;

        if (get_req_str(elem, "risk_level", act->risk_level, sizeof(act->risk_level)) != AIOT_PROFILE_OK) {
            memcpy(act->risk_level, "low", 4U);
        }

        if (!aiot_json_obj_get(elem, "gpio", &v) || !aiot_json_as_uint32(v, &gpio) ||
            gpio > AIOT_PROFILE_MAX_GPIO) {
            return AIOT_PROFILE_ERR_INVALID_LIMIT;
        }
        act->gpio = (uint8_t)gpio;

        if (!aiot_json_obj_get(elem, "active_low", &v) ||
            !aiot_json_as_bool(v, &act->active_low)) {
            return AIOT_PROFILE_ERR_MISSING_FIELD;
        }

        aiot_json_span_t safety_obj;
        if (!aiot_json_obj_get(elem, "safety", &safety_obj) || safety_obj.ptr[0] != '{') {
            return AIOT_PROFILE_ERR_MISSING_FIELD;
        }

        uint32_t max_dur = 0;
        uint32_t min_cd = 0;
        uint32_t daily_max = 0;
        if (!aiot_json_obj_get(safety_obj, "max_duration_sec", &v) ||
            !aiot_json_as_uint32(v, &max_dur)) {
            return AIOT_PROFILE_ERR_MISSING_FIELD;
        }
        if (!aiot_json_obj_get(safety_obj, "min_cooldown_sec", &v) ||
            !aiot_json_as_uint32(v, &min_cd)) {
            return AIOT_PROFILE_ERR_MISSING_FIELD;
        }
        if (!aiot_json_obj_get(safety_obj, "daily_max_count", &v) ||
            !aiot_json_as_uint32(v, &daily_max)) {
            return AIOT_PROFILE_ERR_MISSING_FIELD;
        }
        if (max_dur < 1U || max_dur > AIOT_PROFILE_MAX_DURATION_CAP || daily_max < 1U) {
            return AIOT_PROFILE_ERR_INVALID_LIMIT;
        }

        act->safety.max_duration_sec = max_dur;
        act->safety.min_cooldown_sec = min_cd;
        act->safety.daily_max_count = daily_max;
        tmp.actuator_count++;
    }

    if (tmp.actuator_count == 0U) {
        return AIOT_PROFILE_ERR_MISSING_FIELD;
    }

    /* 5. Parse sensors (optional array) */
    aiot_json_span_t sen_arr;
    if (aiot_json_obj_get(root, "sensors", &sen_arr)) {
        if (sen_arr.ptr[0] != '[') {
            return AIOT_PROFILE_ERR_INVALID_JSON;
        }
        cursor = NULL;
        while (aiot_json_arr_next(sen_arr, &cursor, &elem)) {
            if (elem.ptr[0] != '{') {
                return AIOT_PROFILE_ERR_INVALID_JSON;
            }
            if (tmp.sensor_count >= AIOT_PROFILE_MAX_SENSORS) {
                return AIOT_PROFILE_ERR_INVALID_LIMIT;
            }
            aiot_sensor_profile_t *sen = &tmp.sensors[tmp.sensor_count];
            if ((err = get_req_str(elem, "id", sen->id, sizeof(sen->id))) != AIOT_PROFILE_OK ||
                (err = get_req_str(elem, "name", sen->name, sizeof(sen->name))) != AIOT_PROFILE_OK ||
                (err = get_req_str(elem, "type", sen->type, sizeof(sen->type))) != AIOT_PROFILE_OK) {
                return err;
            }

            (void)get_req_str(elem, "unit", sen->unit, sizeof(sen->unit));

            aiot_json_span_t rmin, rmax, poll;
            int64_t vmin = 0, vmax = 0;
            if (aiot_json_obj_get(elem, "range_min", &rmin) &&
                aiot_json_obj_get(elem, "range_max", &rmax) &&
                aiot_json_as_int64(rmin, &vmin) &&
                aiot_json_as_int64(rmax, &vmax)) {
                sen->range_min = (int32_t)vmin;
                sen->range_max = (int32_t)vmax;
                sen->has_range = true;
            }
            if (aiot_json_obj_get(elem, "poll_interval_sec", &poll)) {
                (void)aiot_json_as_uint32(poll, &sen->poll_interval_sec);
            }
            tmp.sensor_count++;
        }
    }

    tmp.signature_verified = true;
    tmp.fallback_active = false;
    *out_profile = tmp;
    return AIOT_PROFILE_OK;
}

void aiot_profile_load_safe_fallback(aiot_device_profile_t *out_profile)
{
    if (out_profile == NULL) {
        return;
    }

    memset(out_profile, 0, sizeof(*out_profile));
    memcpy(out_profile->schema_version, "1.0", 4U);
    memcpy(out_profile->profile_version, "0.0.0-fallback", 15U);
    memcpy(out_profile->board, "esp32c6_supermini", 18U);
    memcpy(out_profile->hardware_rev, "esp32c6fh4-4mb", 15U);
    memcpy(out_profile->key_id, "none", 5U);

    aiot_actuator_profile_t *led = &out_profile->actuators[0];
    memcpy(led->id, "status_led", 11U);
    memcpy(led->name, "Onboard Blue LED", 17U);
    memcpy(led->type, "digital_out", 12U);
    memcpy(led->risk_level, "low", 4U);
    led->gpio = 15U;
    led->active_low = false; /* Verified Active HIGH from schematic (PD2 / PR9 1k) */
    led->default_on = false;
    led->safety.max_duration_sec = 60U;
    led->safety.min_cooldown_sec = 5U;
    led->safety.daily_max_count = 50U;
    out_profile->actuator_count = 1U;

    aiot_sensor_profile_t *temp = &out_profile->sensors[0];
    memcpy(temp->id, "soc_temp", 9U);
    memcpy(temp->name, "ESP32-C6 Internal Temperature", 30U);
    memcpy(temp->type, "internal_temp", 14U);
    memcpy(temp->unit, "celsius", 8U);
    temp->range_min = -10;
    temp->range_max = 80;
    temp->has_range = true;
    temp->poll_interval_sec = 30U;

    aiot_sensor_profile_t *rssi = &out_profile->sensors[1];
    memcpy(rssi->id, "wifi_rssi", 10U);
    memcpy(rssi->name, "Wi-Fi Signal Strength", 22U);
    memcpy(rssi->type, "wifi_rssi", 10U);
    memcpy(rssi->unit, "dBm", 4U);
    rssi->poll_interval_sec = 30U;

    aiot_sensor_profile_t *health = &out_profile->sensors[2];
    memcpy(health->id, "sys_health", 11U);
    memcpy(health->name, "System Health Metrics", 22U);
    memcpy(health->type, "system_stats", 13U);

    out_profile->sensor_count = 3U;
    out_profile->signature_verified = false;
    out_profile->fallback_active = true;
}

aiot_profile_err_t aiot_profile_load_or_fallback(const char *json,
                                                 size_t json_len,
                                                 const uint8_t pubkey[32],
                                                 aiot_profile_verify_fn_t verify_fn,
                                                 void *user_ctx,
                                                 aiot_device_profile_t *out_profile)
{
    if (out_profile == NULL) {
        return AIOT_PROFILE_ERR_INVALID_ARG;
    }

    aiot_profile_err_t err = aiot_profile_parse_and_verify(json, json_len,
                                                           pubkey, verify_fn, user_ctx,
                                                           out_profile);
    if (err != AIOT_PROFILE_OK) {
        aiot_profile_load_safe_fallback(out_profile);
    }
    return err;
}

const char *aiot_profile_err_str(aiot_profile_err_t err)
{
    switch (err) {
    case AIOT_PROFILE_OK:
        return "OK";
    case AIOT_PROFILE_ERR_INVALID_ARG:
        return "ERR_INVALID_ARG";
    case AIOT_PROFILE_ERR_INVALID_JSON:
        return "ERR_INVALID_JSON";
    case AIOT_PROFILE_ERR_MISSING_FIELD:
        return "ERR_MISSING_FIELD";
    case AIOT_PROFILE_ERR_MISSING_SIGNATURE:
        return "ERR_MISSING_SIGNATURE";
    case AIOT_PROFILE_ERR_UNSUPPORTED_ALG:
        return "ERR_UNSUPPORTED_ALG";
    case AIOT_PROFILE_ERR_BAD_SIGNATURE:
        return "ERR_BAD_SIGNATURE";
    case AIOT_PROFILE_ERR_UNSAFE_DEFAULT:
        return "ERR_UNSAFE_DEFAULT";
    case AIOT_PROFILE_ERR_INVALID_LIMIT:
        return "ERR_INVALID_LIMIT";
    case AIOT_PROFILE_ERR_BUF_TOO_SMALL:
        return "ERR_BUF_TOO_SMALL";
    default:
        return "ERR_UNKNOWN";
    }
}
