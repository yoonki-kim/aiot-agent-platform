/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "aiot_manifest.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    char *buf;
    size_t cap;
    size_t len;
    bool overflow;
} json_writer_t;

static void jw_init(json_writer_t *w, char *buf, size_t cap)
{
    w->buf = buf;
    w->cap = cap;
    w->len = 0U;
    w->overflow = (buf == NULL || cap == 0U);
    if (!w->overflow) {
        w->buf[0] = '\0';
    }
}

static void jw_putc(json_writer_t *w, char c)
{
    if (w->overflow) {
        return;
    }
    if (w->len + 1U >= w->cap) {
        w->overflow = true;
        return;
    }
    w->buf[w->len++] = c;
    w->buf[w->len] = '\0';
}

static void jw_raw(json_writer_t *w, const char *s)
{
    if (w->overflow || s == NULL) {
        return;
    }
    while (*s != '\0') {
        jw_putc(w, *s++);
    }
}

static void jw_printf(json_writer_t *w, const char *fmt, ...)
{
    if (w->overflow) {
        return;
    }
    size_t avail = w->cap - w->len;
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(w->buf + w->len, avail, fmt, args);
    va_end(args);

    if (n < 0 || (size_t)n >= avail) {
        w->overflow = true;
        return;
    }
    w->len += (size_t)n;
}

static void jw_str(json_writer_t *w, const char *s)
{
    static const char HEX[] = "0123456789abcdef";
    jw_putc(w, '"');
    if (s != NULL) {
        const unsigned char *p = (const unsigned char *)s;
        while (*p != '\0' && !w->overflow) {
            unsigned char c = *p++;
            switch (c) {
            case '"':  jw_raw(w, "\\\""); break;
            case '\\': jw_raw(w, "\\\\"); break;
            case '\b': jw_raw(w, "\\b");  break;
            case '\f': jw_raw(w, "\\f");  break;
            case '\n': jw_raw(w, "\\n");  break;
            case '\r': jw_raw(w, "\\r");  break;
            case '\t': jw_raw(w, "\\t");  break;
            default:
                if (c < 0x20U) {
                    jw_raw(w, "\\u00");
                    jw_putc(w, HEX[(c >> 4) & 0x0fU]);
                    jw_putc(w, HEX[c & 0x0fU]);
                } else {
                    jw_putc(w, (char)c);
                }
                break;
            }
        }
    }
    jw_putc(w, '"');
}

static aiot_manifest_err_t jw_finish(const json_writer_t *w, size_t *out_len)
{
    if (w->overflow) {
        return AIOT_MANIFEST_ERR_BUF_TOO_SMALL;
    }
    if (out_len != NULL) {
        *out_len = w->len;
    }
    return AIOT_MANIFEST_OK;
}

aiot_manifest_err_t aiot_manifest_serialize_capability(const aiot_device_profile_t *profile,
                                                       const char *device_id,
                                                       const char *fw_version,
                                                       char *out,
                                                       size_t out_cap,
                                                       size_t *out_len)
{
    if (profile == NULL || device_id == NULL || fw_version == NULL ||
        out == NULL || out_cap == 0U) {
        return AIOT_MANIFEST_ERR_INVALID_ARG;
    }

    json_writer_t w;
    jw_init(&w, out, out_cap);

    jw_raw(&w, "{\"schema_version\":");
    jw_str(&w, profile->schema_version);
    jw_raw(&w, ",\"device_id\":");
    jw_str(&w, device_id);
    jw_raw(&w, ",\"board\":");
    jw_str(&w, profile->board);
    jw_raw(&w, ",\"hardware_rev\":");
    jw_str(&w, profile->hardware_rev);
    jw_raw(&w, ",\"profile_version\":");
    jw_str(&w, profile->profile_version);
    jw_raw(&w, ",\"fw_version\":");
    jw_str(&w, fw_version);
    jw_printf(&w, ",\"profile_verified\":%s,\"fallback_active\":%s",
              profile->signature_verified ? "true" : "false",
              profile->fallback_active ? "true" : "false");

    jw_raw(&w, ",\"actuators\":[");
    for (size_t i = 0; i < profile->actuator_count; i++) {
        const aiot_actuator_profile_t *a = &profile->actuators[i];
        if (i > 0U) {
            jw_putc(&w, ',');
        }
        jw_raw(&w, "{\"id\":");
        jw_str(&w, a->id);
        jw_raw(&w, ",\"name\":");
        jw_str(&w, a->name);
        jw_raw(&w, ",\"type\":");
        jw_str(&w, a->type);
        jw_printf(&w, ",\"gpio\":%u,\"active_low\":%s,\"default_state\":%s,\"risk_level\":",
                  (unsigned)a->gpio,
                  a->active_low ? "true" : "false",
                  a->default_on ? "\"ON\"" : "\"OFF\"");
        jw_str(&w, a->risk_level);
        jw_printf(&w, ",\"safety\":{\"max_duration_sec\":%u,\"min_cooldown_sec\":%u,\"daily_max_count\":%u}}",
                  (unsigned)a->safety.max_duration_sec,
                  (unsigned)a->safety.min_cooldown_sec,
                  (unsigned)a->safety.daily_max_count);
    }
    jw_raw(&w, "],\"sensors\":[");
    for (size_t i = 0; i < profile->sensor_count; i++) {
        const aiot_sensor_profile_t *s = &profile->sensors[i];
        if (i > 0U) {
            jw_putc(&w, ',');
        }
        jw_raw(&w, "{\"id\":");
        jw_str(&w, s->id);
        jw_raw(&w, ",\"name\":");
        jw_str(&w, s->name);
        jw_raw(&w, ",\"type\":");
        jw_str(&w, s->type);
        if (s->unit[0] != '\0') {
            jw_raw(&w, ",\"unit\":");
            jw_str(&w, s->unit);
        }
        if (s->has_range) {
            jw_printf(&w, ",\"range_min\":%d,\"range_max\":%d",
                      (int)s->range_min, (int)s->range_max);
        }
        if (s->poll_interval_sec > 0U) {
            jw_printf(&w, ",\"poll_interval_sec\":%u", (unsigned)s->poll_interval_sec);
        }
        jw_putc(&w, '}');
    }
    jw_raw(&w, "]}");

    return jw_finish(&w, out_len);
}

aiot_manifest_err_t aiot_manifest_serialize_state(const aiot_safety_channel_t *ch,
                                                  uint64_t now_ms,
                                                  char *out,
                                                  size_t out_cap,
                                                  size_t *out_len)
{
    if (ch == NULL || !ch->active || out == NULL || out_cap == 0U) {
        return AIOT_MANIFEST_ERR_INVALID_ARG;
    }

    uint32_t rem = aiot_safety_remaining_sec(&ch->state, now_ms);
    json_writer_t w;
    jw_init(&w, out, out_cap);

    jw_raw(&w, "{\"channel\":");
    jw_str(&w, ch->id);
    jw_printf(&w, ",\"state\":%s,\"auto_off_in_sec\":%u,\"daily_count\":%u,\"interlock_tripped\":%s,\"reject_total\":%u}",
              ch->state.is_on ? "\"ON\"" : "\"OFF\"",
              (unsigned)rem,
              (unsigned)ch->state.daily_count,
              ch->state.interlock_tripped ? "true" : "false",
              (unsigned)ch->state.reject_counts.total);

    return jw_finish(&w, out_len);
}

aiot_manifest_err_t aiot_manifest_serialize_ack(const aiot_manifest_ack_t *ack,
                                                char *out,
                                                size_t out_cap,
                                                size_t *out_len)
{
    if (ack == NULL || ack->cmd_id == NULL || out == NULL || out_cap == 0U) {
        return AIOT_MANIFEST_ERR_INVALID_ARG;
    }

    json_writer_t w;
    jw_init(&w, out, out_cap);

    jw_raw(&w, "{\"cmd_id\":");
    jw_str(&w, ack->cmd_id);

    if (ack->ok) {
        jw_raw(&w, ",\"status\":\"OK\"");
        if (ack->channel != NULL && ack->channel[0] != '\0') {
            jw_raw(&w, ",\"channel\":");
            jw_str(&w, ack->channel);
        }
        jw_printf(&w, ",\"state\":%s,\"auto_off_in_sec\":%u,\"daily_count\":%u}",
                  ack->is_on ? "\"ON\"" : "\"OFF\"",
                  (unsigned)ack->auto_off_in_sec,
                  (unsigned)ack->daily_count);
    } else {
        jw_raw(&w, ",\"status\":\"REJECTED\",\"error_code\":");
        jw_str(&w, (ack->error_code != NULL) ? ack->error_code : "ERR_UNKNOWN");
        if (ack->channel != NULL && ack->channel[0] != '\0') {
            jw_raw(&w, ",\"channel\":");
            jw_str(&w, ack->channel);
        }
        if (ack->requested_duration_sec > 0U || ack->limit_max_duration_sec > 0U) {
            jw_printf(&w, ",\"requested_duration_sec\":%u,\"limit_max_duration_sec\":%u",
                      (unsigned)ack->requested_duration_sec,
                      (unsigned)ack->limit_max_duration_sec);
        }
        jw_putc(&w, '}');
    }

    return jw_finish(&w, out_len);
}

aiot_manifest_err_t aiot_manifest_serialize_telemetry(const aiot_telemetry_snapshot_t *snap,
                                                      char *out,
                                                      size_t out_cap,
                                                      size_t *out_len)
{
    if (snap == NULL || out == NULL || out_cap == 0U) {
        return AIOT_MANIFEST_ERR_INVALID_ARG;
    }

    int32_t temp = snap->soc_temp_decideg_c;
    const char *sign = (temp < 0) ? "-" : "";
    int32_t abs_temp = (temp < 0) ? -temp : temp;
    int32_t whole = abs_temp / 10;
    int32_t frac = abs_temp % 10;

    json_writer_t w;
    jw_init(&w, out, out_cap);

    jw_printf(&w, "{\"ts\":%lld,\"soc_temp_c\":%s%d.%d,\"rssi_dbm\":%d,"
                  "\"uptime_sec\":%u,\"free_heap_bytes\":%u,"
                  "\"largest_block_bytes\":%u,\"safety_blocks_total\":%u,\"reset_reason\":",
              (long long)snap->ts_epoch_sec,
              sign, (int)whole, (int)frac,
              (int)snap->rssi_dbm,
              (unsigned)snap->uptime_sec,
              (unsigned)snap->free_heap_bytes,
              (unsigned)snap->largest_block_bytes,
              (unsigned)snap->safety_blocks_total);
    jw_str(&w, (snap->reset_reason != NULL) ? snap->reset_reason : "UNKNOWN");
    jw_raw(&w, ",\"fw_version\":");
    jw_str(&w, (snap->fw_version != NULL) ? snap->fw_version : "0.0.0");
    jw_raw(&w, ",\"ota_slot\":");
    jw_str(&w, (snap->ota_slot != NULL) ? snap->ota_slot : "ota_0");
    jw_putc(&w, '}');

    return jw_finish(&w, out_len);
}
