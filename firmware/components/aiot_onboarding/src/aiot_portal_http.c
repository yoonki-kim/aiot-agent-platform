/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "aiot_onboarding.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "aiot_hal.h"
#include "aiot_safety.h"
#include "cJSON.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"

static const char *TAG = "aiot_portal_http";

extern const uint8_t _binary_portal_html_start[] asm("_binary_portal_html_start");
extern const uint8_t _binary_portal_html_end[] asm("_binary_portal_html_end");

#define MAX_JSON_BODY_LEN 512

static esp_err_t send_json(httpd_req_t *req, const char *status, cJSON *root)
{
    char *text = cJSON_PrintUnformatted(root);
    if (text == NULL) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON serialization failed");
        return ESP_FAIL;
    }

    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t err = httpd_resp_sendstr(req, text);
    cJSON_free(text);
    return err;
}

static esp_err_t read_json_body(httpd_req_t *req, cJSON **out_root)
{
    if (req->content_len <= 0 || req->content_len > MAX_JSON_BODY_LEN) {
        return ESP_ERR_INVALID_SIZE;
    }

    char buf[MAX_JSON_BODY_LEN + 1];
    int received = 0;
    while (received < req->content_len) {
        int ret = httpd_req_recv(req, buf + received, req->content_len - received);
        if (ret <= 0) {
            if (ret == HTTPD_SOCK_ERR_TIMEOUT) {
                continue;
            }
            return ESP_FAIL;
        }
        received += ret;
    }
    buf[received] = '\0';

    cJSON *root = cJSON_Parse(buf);
    if (root == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    *out_root = root;
    return ESP_OK;
}

static esp_err_t send_portal_redirect(httpd_req_t *req)
{
    aiot_onb_info_t info;
    aiot_onboarding_get_info(&info);
    char location[64];
    snprintf(location, sizeof(location), "http://%s/setup", info.ap_ip);

    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", location);
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, "Redirecting to setup portal...");
}

static esp_err_t handle_index(httpd_req_t *req)
{
    size_t len = (size_t)(_binary_portal_html_end - _binary_portal_html_start);
    if (len > 0 && _binary_portal_html_start[len - 1] == '\0') {
        len--;
    }
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, (const char *)_binary_portal_html_start, (ssize_t)len);
}

static esp_err_t handle_captive_probe(httpd_req_t *req)
{
    if (aiot_onboarding_is_portal_active()) {
        return send_portal_redirect(req);
    }
    httpd_resp_set_status(req, "204 No Content");
    return httpd_resp_send(req, NULL, 0);
}

static esp_err_t handle_404(httpd_req_t *req, httpd_err_code_t err)
{
    (void)err;
    if (aiot_onboarding_is_portal_active() && strncmp(req->uri, "/api/", 5) != 0) {
        return send_portal_redirect(req);
    }
    httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "Not found");
    return ESP_OK;
}

static esp_err_t handle_api_status(httpd_req_t *req)
{
    const char *ch_id = aiot_onboarding_get_primary_channel();
    aiot_hal_actuator_status_t ast;
    bool has_act = (aiot_hal_get_actuator_status(ch_id, &ast) == ESP_OK);

    aiot_onb_info_t winfo;
    aiot_onboarding_get_info(&winfo);

    int32_t temp_dd = 0;
    bool has_temp = (aiot_hal_read_temp_decideg_c(&temp_dd) == ESP_OK);

    uint32_t uptime_sec = (uint32_t)(esp_timer_get_time() / 1000000LL);
    uint32_t free_heap = esp_get_free_heap_size();
    uint32_t largest_blk = heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT);

    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "device_id", aiot_onboarding_get_device_id());
    cJSON_AddStringToObject(root, "fw_version", aiot_onboarding_get_fw_version());
    cJSON_AddStringToObject(root, "lifecycle_state", aiot_onboarding_get_lifecycle_state_str());
    cJSON_AddNumberToObject(root, "uptime_sec", uptime_sec);
    cJSON_AddNumberToObject(root, "free_heap_bytes", free_heap);
    cJSON_AddNumberToObject(root, "largest_block_bytes", largest_blk);
    if (has_temp) {
        cJSON_AddNumberToObject(root, "soc_temp_c", (double)temp_dd / 10.0);
    } else {
        cJSON_AddNullToObject(root, "soc_temp_c");
    }

    cJSON *claim = cJSON_AddObjectToObject(root, "claim");
    cJSON_AddStringToObject(claim, "code", winfo.claim_code);
    cJSON_AddNumberToObject(claim, "ttl_sec", winfo.claim_ttl_sec);

    if (has_act) {
        cJSON *led = cJSON_AddObjectToObject(root, "actuator");
        cJSON_AddStringToObject(led, "id", ast.id);
        cJSON_AddStringToObject(led, "state", ast.is_on ? "on" : "off");
        cJSON_AddBoolToObject(led, "on", ast.is_on);
        cJSON_AddNumberToObject(led, "gpio", ast.gpio);
        cJSON_AddBoolToObject(led, "active_low", ast.active_low);
        cJSON_AddNumberToObject(led, "remaining_sec", ast.remaining_sec);
        cJSON_AddNumberToObject(led, "max_duration_sec", ast.max_duration_sec);
        cJSON_AddNumberToObject(led, "min_cooldown_sec", ast.min_cooldown_sec);
        cJSON_AddNumberToObject(led, "daily_count", ast.daily_count);
        cJSON_AddNumberToObject(led, "daily_max_count", ast.daily_max_count);
        cJSON_AddNumberToObject(led, "reject_total", ast.reject_total);
    }

    cJSON *wifi = cJSON_AddObjectToObject(root, "wifi");
    cJSON_AddStringToObject(wifi, "mode", winfo.mode);
    cJSON_AddBoolToObject(wifi, "portal_active", winfo.portal_active);
    cJSON_AddBoolToObject(wifi, "sta_connected", winfo.sta_connected);
    cJSON_AddStringToObject(wifi, "sta_ssid", winfo.sta_ssid);
    cJSON_AddStringToObject(wifi, "sta_ip", winfo.sta_ip);
    cJSON_AddNumberToObject(wifi, "rssi_dbm", winfo.rssi_dbm);
    cJSON_AddStringToObject(wifi, "ap_ssid", winfo.ap_ssid);
    cJSON_AddStringToObject(wifi, "ap_ip", winfo.ap_ip);
    cJSON_AddNumberToObject(wifi, "ap_shutdown_in_sec", winfo.ap_shutdown_in_sec);

    esp_err_t res = send_json(req, "200 OK", root);
    cJSON_Delete(root);
    return res;
}

static esp_err_t handle_api_led(httpd_req_t *req)
{
    cJSON *body = NULL;
    if (read_json_body(req, &body) != ESP_OK) {
        cJSON *resp = cJSON_CreateObject();
        cJSON_AddBoolToObject(resp, "ok", false);
        cJSON_AddStringToObject(resp, "error", "ERR_INVALID_JSON");
        esp_err_t res = send_json(req, "400 Bad Request", resp);
        cJSON_Delete(resp);
        return res;
    }

    const cJSON *state_item = cJSON_GetObjectItemCaseSensitive(body, "state");
    const cJSON *dur_item = cJSON_GetObjectItemCaseSensitive(body, "duration_sec");
    if (!cJSON_IsString(state_item) || state_item->valuestring == NULL) {
        cJSON_Delete(body);
        cJSON *resp = cJSON_CreateObject();
        cJSON_AddBoolToObject(resp, "ok", false);
        cJSON_AddStringToObject(resp, "error", "ERR_MISSING_STATE");
        esp_err_t res = send_json(req, "400 Bad Request", resp);
        cJSON_Delete(resp);
        return res;
    }

    uint32_t duration_sec = 0U;
    if (cJSON_IsNumber(dur_item)) {
        if (dur_item->valuedouble < 0 || dur_item->valuedouble > 86400.0) {
            cJSON_Delete(body);
            cJSON *resp = cJSON_CreateObject();
            cJSON_AddBoolToObject(resp, "ok", false);
            cJSON_AddStringToObject(resp, "error", "ERR_MAX_DURATION_EXCEEDED");
            esp_err_t res = send_json(req, "400 Bad Request", resp);
            cJSON_Delete(resp);
            return res;
        }
        duration_sec = (uint32_t)dur_item->valuedouble;
    }

    const char *ch_id = aiot_onboarding_get_primary_channel();
    const char *state_str = state_item->valuestring;
    aiot_safety_err_t serr = AIOT_SAFETY_OK;
    uint32_t applied_sec = 0U;

    if (strcmp(state_str, "on") == 0) {
        serr = aiot_hal_actuator_on(ch_id, duration_sec, &applied_sec);
    } else if (strcmp(state_str, "off") == 0) {
        (void)aiot_hal_actuator_off(ch_id);
        serr = AIOT_SAFETY_OK;
    } else if (strcmp(state_str, "toggle") == 0) {
        serr = aiot_hal_actuator_toggle(ch_id, duration_sec, &applied_sec);
    } else {
        cJSON_Delete(body);
        cJSON *resp = cJSON_CreateObject();
        cJSON_AddBoolToObject(resp, "ok", false);
        cJSON_AddStringToObject(resp, "error", "ERR_INVALID_STATE");
        esp_err_t res = send_json(req, "400 Bad Request", resp);
        cJSON_Delete(resp);
        return res;
    }
    cJSON_Delete(body);

    aiot_hal_actuator_status_t ast = {0};
    (void)aiot_hal_get_actuator_status(ch_id, &ast);

    cJSON *resp = cJSON_CreateObject();
    if (serr == AIOT_SAFETY_OK) {
        cJSON_AddBoolToObject(resp, "ok", true);
        cJSON_AddStringToObject(resp, "state", ast.is_on ? "on" : "off");
        cJSON_AddNumberToObject(resp, "applied_duration_sec", applied_sec);
        cJSON_AddNumberToObject(resp, "remaining_sec", ast.remaining_sec);
        cJSON_AddNumberToObject(resp, "daily_count", ast.daily_count);
        esp_err_t res = send_json(req, "200 OK", resp);
        cJSON_Delete(resp);
        return res;
    }

    cJSON_AddBoolToObject(resp, "ok", false);
    cJSON_AddStringToObject(resp, "error", aiot_safety_err_str(serr));
    cJSON_AddStringToObject(resp, "state", ast.is_on ? "on" : "off");
    cJSON_AddNumberToObject(resp, "max_duration_sec", ast.max_duration_sec);
    esp_err_t res = send_json(req, "400 Bad Request", resp);
    cJSON_Delete(resp);
    return res;
}

static esp_err_t handle_api_config(httpd_req_t *req)
{
    cJSON *body = NULL;
    if (read_json_body(req, &body) != ESP_OK) {
        cJSON *resp = cJSON_CreateObject();
        cJSON_AddBoolToObject(resp, "ok", false);
        cJSON_AddStringToObject(resp, "error", "ERR_INVALID_JSON");
        esp_err_t res = send_json(req, "400 Bad Request", resp);
        cJSON_Delete(resp);
        return res;
    }

    const cJSON *al = cJSON_GetObjectItemCaseSensitive(body, "active_low");
    if (!cJSON_IsBool(al)) {
        cJSON_Delete(body);
        cJSON *resp = cJSON_CreateObject();
        cJSON_AddBoolToObject(resp, "ok", false);
        cJSON_AddStringToObject(resp, "error", "ERR_MISSING_ACTIVE_LOW");
        esp_err_t res = send_json(req, "400 Bad Request", resp);
        cJSON_Delete(resp);
        return res;
    }

    const char *ch_id = aiot_onboarding_get_primary_channel();
    (void)aiot_hal_set_active_low(ch_id, cJSON_IsTrue(al));
    cJSON_Delete(body);

    aiot_hal_actuator_status_t ast = {0};
    (void)aiot_hal_get_actuator_status(ch_id, &ast);

    cJSON *resp = cJSON_CreateObject();
    cJSON_AddBoolToObject(resp, "ok", true);
    cJSON_AddBoolToObject(resp, "active_low", ast.active_low);
    cJSON_AddStringToObject(resp, "state", ast.is_on ? "on" : "off");
    esp_err_t res = send_json(req, "200 OK", resp);
    cJSON_Delete(resp);
    return res;
}

static esp_err_t handle_api_wifi_scan(httpd_req_t *req)
{
    aiot_onb_scan_item_t items[AIOT_ONB_MAX_SCAN_ITEMS];
    size_t count = 0U;
    esp_err_t err = aiot_onboarding_scan(items, AIOT_ONB_MAX_SCAN_ITEMS, &count);

    cJSON *resp = cJSON_CreateObject();
    if (err != ESP_OK) {
        cJSON_AddBoolToObject(resp, "ok", false);
        cJSON_AddStringToObject(resp, "error", "ERR_WIFI_SCAN_FAILED");
        esp_err_t res = send_json(req, "500 Internal Server Error", resp);
        cJSON_Delete(resp);
        return res;
    }

    cJSON_AddBoolToObject(resp, "ok", true);
    cJSON *arr = cJSON_AddArrayToObject(resp, "networks");
    for (size_t i = 0; i < count; ++i) {
        cJSON *obj = cJSON_CreateObject();
        cJSON_AddStringToObject(obj, "ssid", items[i].ssid);
        cJSON_AddNumberToObject(obj, "rssi", items[i].rssi);
        cJSON_AddStringToObject(obj, "auth", items[i].auth);
        cJSON_AddItemToArray(arr, obj);
    }

    esp_err_t res = send_json(req, "200 OK", resp);
    cJSON_Delete(resp);
    return res;
}

static esp_err_t handle_api_wifi_connect(httpd_req_t *req)
{
    cJSON *body = NULL;
    if (read_json_body(req, &body) != ESP_OK) {
        cJSON *resp = cJSON_CreateObject();
        cJSON_AddBoolToObject(resp, "ok", false);
        cJSON_AddStringToObject(resp, "error", "ERR_INVALID_JSON");
        esp_err_t res = send_json(req, "400 Bad Request", resp);
        cJSON_Delete(resp);
        return res;
    }

    const cJSON *ssid_item = cJSON_GetObjectItemCaseSensitive(body, "ssid");
    const cJSON *pass_item = cJSON_GetObjectItemCaseSensitive(body, "password");
    if (!cJSON_IsString(ssid_item) || ssid_item->valuestring == NULL) {
        cJSON_Delete(body);
        cJSON *resp = cJSON_CreateObject();
        cJSON_AddBoolToObject(resp, "ok", false);
        cJSON_AddStringToObject(resp, "error", "ERR_MISSING_SSID");
        esp_err_t res = send_json(req, "400 Bad Request", resp);
        cJSON_Delete(resp);
        return res;
    }

    const char *pass = (cJSON_IsString(pass_item) && pass_item->valuestring != NULL)
                           ? pass_item->valuestring
                           : "";

    char ip[16] = {0};
    char err_code[40] = {0};
    esp_err_t err = aiot_onboarding_connect(
        ssid_item->valuestring, pass, ip, sizeof(ip), err_code, sizeof(err_code));
    cJSON_Delete(body);

    aiot_onb_info_t info;
    aiot_onboarding_get_info(&info);

    cJSON *resp = cJSON_CreateObject();
    if (err == ESP_OK) {
        char url[48];
        snprintf(url, sizeof(url), "http://%s/", ip);
        cJSON_AddBoolToObject(resp, "ok", true);
        cJSON_AddStringToObject(resp, "ip", ip);
        cJSON_AddStringToObject(resp, "url", url);
        cJSON_AddStringToObject(resp, "claim_code", info.claim_code);
        cJSON_AddNumberToObject(resp, "claim_ttl_sec", info.claim_ttl_sec);
        cJSON_AddNumberToObject(resp, "ap_shutdown_sec", info.ap_shutdown_in_sec);
        esp_err_t res = send_json(req, "200 OK", resp);
        cJSON_Delete(resp);
        return res;
    }

    cJSON_AddBoolToObject(resp, "ok", false);
    cJSON_AddStringToObject(resp, "error", err_code[0] ? err_code : "ERR_ROUTER_CONNECT_FAILED");
    esp_err_t res = send_json(req, "400 Bad Request", resp);
    cJSON_Delete(resp);
    return res;
}

static esp_err_t handle_api_wifi_reset(httpd_req_t *req)
{
    cJSON *resp = cJSON_CreateObject();
    cJSON_AddBoolToObject(resp, "ok", true);
    cJSON_AddBoolToObject(resp, "rebooting", true);
    esp_err_t res = send_json(req, "200 OK", resp);
    cJSON_Delete(resp);

    (void)aiot_onboarding_reset_wifi_and_reboot();
    return res;
}

esp_err_t aiot_onboarding_start_http(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 18;
    config.stack_size = 8192;
    config.lru_purge_enable = true;

    httpd_handle_t server = NULL;
    esp_err_t err = httpd_start(&server, &config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start portal HTTP server: %s", esp_err_to_name(err));
        return err;
    }

    const httpd_uri_t routes[] = {
        { .uri = "/",                          .method = HTTP_GET,  .handler = handle_index },
        { .uri = "/setup",                     .method = HTTP_GET,  .handler = handle_index },
        { .uri = "/generate_204",              .method = HTTP_GET,  .handler = handle_captive_probe },
        { .uri = "/gen_204",                   .method = HTTP_GET,  .handler = handle_captive_probe },
        { .uri = "/hotspot-detect.html",       .method = HTTP_GET,  .handler = handle_captive_probe },
        { .uri = "/library/test/success.html", .method = HTTP_GET,  .handler = handle_captive_probe },
        { .uri = "/ncsi.txt",                  .method = HTTP_GET,  .handler = handle_captive_probe },
        { .uri = "/connecttest.txt",           .method = HTTP_GET,  .handler = handle_captive_probe },
        { .uri = "/fwlink",                    .method = HTTP_GET,  .handler = handle_captive_probe },
        { .uri = "/redirect",                  .method = HTTP_GET,  .handler = handle_captive_probe },
        { .uri = "/api/status",                .method = HTTP_GET,  .handler = handle_api_status },
        { .uri = "/api/led",                   .method = HTTP_POST, .handler = handle_api_led },
        { .uri = "/api/config",                .method = HTTP_POST, .handler = handle_api_config },
        { .uri = "/api/wifi/scan",             .method = HTTP_GET,  .handler = handle_api_wifi_scan },
        { .uri = "/api/wifi/connect",          .method = HTTP_POST, .handler = handle_api_wifi_connect },
        { .uri = "/api/wifi/reset",            .method = HTTP_POST, .handler = handle_api_wifi_reset },
    };

    for (size_t i = 0; i < sizeof(routes) / sizeof(routes[0]); ++i) {
        ESP_ERROR_CHECK(httpd_register_uri_handler(server, &routes[i]));
    }
    httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, handle_404);

    ESP_LOGI(TAG, "Portal HTTP server started on port %d", config.server_port);
    return ESP_OK;
}
