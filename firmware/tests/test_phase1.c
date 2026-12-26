/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "aiot_cmd_router.h"
#include "aiot_ed25519.h"
#include "aiot_json.h"
#include "aiot_lifecycle.h"
#include "aiot_manifest.h"
#include "aiot_profile.h"
#include "aiot_safety.h"

static void hex_to_bytes(const char *hex, uint8_t *out, size_t out_len)
{
    for (size_t i = 0; i < out_len; i++) {
        unsigned int b = 0;
        int matched = sscanf(hex + (i * 2U), "%02x", &b);
        assert(matched == 1);
        out[i] = (uint8_t)b;
    }
}

static bool always_ok_verify(const uint8_t sig[64],
                             const uint8_t *msg,
                             size_t msg_len,
                             const uint8_t pubkey[32],
                             void *user_ctx)
{
    (void)sig;
    (void)msg;
    (void)msg_len;
    (void)pubkey;
    if (user_ctx != NULL) {
        (*(int *)user_ctx)++;
    }
    return true;
}

static char *read_entire_file(const char *path, size_t *out_len)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0) {
        fclose(f);
        return NULL;
    }
    char *buf = (char *)malloc((size_t)sz + 1U);
    if (buf == NULL) {
        fclose(f);
        return NULL;
    }
    size_t n = fread(buf, 1U, (size_t)sz, f);
    fclose(f);
    buf[n] = '\0';
    if (out_len != NULL) {
        *out_len = n;
    }
    return buf;
}

/* ==========================================================================
 * 1. aiot_safety tests
 * ========================================================================== */

static void test_safety_single_and_counters(void)
{
    aiot_safety_state_t st;
    aiot_safety_limits_t lim = {
        .max_duration_sec = 300,
        .min_cooldown_sec = 5,
        .daily_max_count = 2,
    };
    uint32_t applied = 0;

    aiot_safety_init(&st, lim, 1000);
    assert(!st.is_on);
    assert(st.reject_counts.total == 0);

    /* Calling force_off while OFF must not create spurious cooldown */
    aiot_safety_force_off(&st, 1100);
    assert(!st.has_turned_off);

    /* Reject max duration exceeded */
    assert(aiot_safety_request_on(&st, 999, 1200, &applied) == AIOT_SAFETY_ERR_MAX_DURATION_EXCEEDED);
    assert(st.reject_counts.max_duration == 1);
    assert(st.reject_counts.total == 1);

    /* Zero duration clamps safely to max_duration_sec */
    assert(aiot_safety_request_on(&st, 0, 1200, &applied) == AIOT_SAFETY_OK);
    assert(applied == 300);
    assert(st.daily_count == 1);

    /* Extending while ON does not double count */
    assert(aiot_safety_request_on(&st, 10, 2000, &applied) == AIOT_SAFETY_OK);
    assert(applied == 10);
    assert(st.daily_count == 1);

    /* Tick before expiry stays ON */
    assert(!aiot_safety_tick(&st, 11999));
    assert(st.is_on);

    /* Tick at expiry turns OFF */
    assert(aiot_safety_tick(&st, 12000));
    assert(!st.is_on);

    /* Cooldown blocks immediate re-ON */
    assert(aiot_safety_request_on(&st, 10, 14000, NULL) == AIOT_SAFETY_ERR_COOLDOWN_ACTIVE);
    assert(st.reject_counts.cooldown == 1);

    /* After cooldown -> ON #2 */
    assert(aiot_safety_request_on(&st, 10, 17000, NULL) == AIOT_SAFETY_OK);
    assert(st.daily_count == 2);

    /* Interlock forces OFF immediately and blocks ON */
    aiot_safety_set_interlock(&st, true, 18000);
    assert(!st.is_on);
    assert(aiot_safety_request_on(&st, 10, 25000, NULL) == AIOT_SAFETY_ERR_INTERLOCK_TRIPPED);
    assert(st.reject_counts.interlock == 1);

    /* Clear interlock -> daily limit reached */
    aiot_safety_set_interlock(&st, false, 26000);
    assert(aiot_safety_request_on(&st, 10, 26000, NULL) == AIOT_SAFETY_ERR_DAILY_LIMIT_REACHED);
    assert(st.reject_counts.daily_limit == 1);
    assert(st.reject_counts.total == 4);

    /* 24h rollover resets quota */
    uint64_t next_day = 1000ULL + AIOT_SAFETY_DAY_MS;
    assert(aiot_safety_request_on(&st, 10, next_day, NULL) == AIOT_SAFETY_OK);
    assert(st.daily_count == 1);
    printf("[PASS] test_safety_single_and_counters\n");
}

static void test_safety_multi_channel(void)
{
    aiot_safety_manager_t mgr;
    aiot_safety_manager_init(&mgr);

    aiot_safety_limits_t lim = { .max_duration_sec = 60, .min_cooldown_sec = 0, .daily_max_count = 10 };
    assert(aiot_safety_manager_register(&mgr, "ch0", lim, 0) == AIOT_SAFETY_OK);
    assert(aiot_safety_manager_register(&mgr, "ch0", lim, 0) == AIOT_SAFETY_ERR_INVALID_ARG);
    assert(aiot_safety_manager_register(&mgr, "", lim, 0) == AIOT_SAFETY_ERR_INVALID_ARG);
    aiot_safety_limits_t bad = { .max_duration_sec = 0, .min_cooldown_sec = 0, .daily_max_count = 10 };
    assert(aiot_safety_manager_register(&mgr, "bad", bad, 0) == AIOT_SAFETY_ERR_INVALID_ARG);

    for (int i = 1; i < (int)AIOT_SAFETY_MAX_CHANNELS; i++) {
        char name[16];
        snprintf(name, sizeof(name), "ch%d", i);
        assert(aiot_safety_manager_register(&mgr, name, lim, 0) == AIOT_SAFETY_OK);
    }
    assert(aiot_safety_manager_register(&mgr, "overflow", lim, 0) == AIOT_SAFETY_ERR_INVALID_ARG);

    assert(aiot_safety_manager_request_on(&mgr, "ch0", 10, 100, NULL) == AIOT_SAFETY_OK);
    assert(aiot_safety_manager_request_on(&mgr, "ch3", 20, 100, NULL) == AIOT_SAFETY_OK);
    assert(aiot_safety_manager_request_on(&mgr, "ch3", 999, 100, NULL) == AIOT_SAFETY_ERR_MAX_DURATION_EXCEEDED);
    assert(aiot_safety_manager_total_blocks(&mgr) == 1);

    /* Tick turns off only ch0 at t=10100 */
    assert(aiot_safety_manager_tick(&mgr, 10100) == 1);
    assert(!aiot_safety_manager_find_const(&mgr, "ch0")->state.is_on);
    assert(aiot_safety_manager_find_const(&mgr, "ch3")->state.is_on);

    aiot_safety_manager_emergency_stop_all(&mgr, 10200);
    assert(!aiot_safety_manager_find_const(&mgr, "ch3")->state.is_on);
    printf("[PASS] test_safety_multi_channel\n");
}

/* ==========================================================================
 * 2. aiot_ed25519 RFC 8032 Section 7.1 tests
 * ========================================================================== */

static void test_ed25519_rfc8032(void)
{
    uint8_t pk[32], sig[64];

    /* TEST 1: empty message */
    hex_to_bytes("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a", pk, 32);
    hex_to_bytes("e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e06522490155"
                 "5fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b", sig, 64);
    assert(aiot_ed25519_verify(sig, NULL, 0, pk));

    /* Tampered signature bit must fail */
    sig[0] ^= 0x01;
    assert(!aiot_ed25519_verify(sig, NULL, 0, pk));
    sig[0] ^= 0x01;

    /* Tampered pubkey bit must fail */
    pk[1] ^= 0x80;
    assert(!aiot_ed25519_verify(sig, NULL, 0, pk));
    pk[1] ^= 0x80;

    /* Non-canonical S == L must fail */
    static const uint8_t L_BYTES[32] = {
        0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58,
        0xd6, 0x9c, 0xf7, 0xa2, 0xde, 0xf9, 0xde, 0x14,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10
    };
    uint8_t bad_sig[64];
    memcpy(bad_sig, sig, 32);
    memcpy(bad_sig + 32, L_BYTES, 32);
    assert(!aiot_ed25519_verify(bad_sig, NULL, 0, pk));

    /* TEST 2: 1-byte message 0x72 */
    const uint8_t msg2[] = { 0x72 };
    hex_to_bytes("3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c", pk, 32);
    hex_to_bytes("92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da"
                 "085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00", sig, 64);
    assert(aiot_ed25519_verify(sig, msg2, sizeof(msg2), pk));
    const uint8_t msg2_bad[] = { 0x73 };
    assert(!aiot_ed25519_verify(sig, msg2_bad, sizeof(msg2_bad), pk));

    /* TEST 3: 2-byte message 0xaf, 0x82 */
    const uint8_t msg3[] = { 0xaf, 0x82 };
    hex_to_bytes("fc51cd8e6218a1a38da47ed00230f0580816ed13ba3303ac5deb911548908025", pk, 32);
    hex_to_bytes("6291d657deec24024827e69c3abe01a30ce548a284743a445e3680d7db5ac3ac"
                 "18ff9b538d16f290ae67f760984dc6594a7c15e9716ed28dc027beceea1ec40a", sig, 64);
    assert(aiot_ed25519_verify(sig, msg3, sizeof(msg3), pk));

    /* Strict Base64 decode check */
    uint8_t dec[64];
    size_t dlen = 0;
    const char *b64_ok = "YWJjZA==";
    assert(aiot_base64_decode(b64_ok, strlen(b64_ok), dec, sizeof(dec), &dlen));
    assert(dlen == 4 && memcmp(dec, "abcd", 4) == 0);
    assert(!aiot_base64_decode("bad!", 4, dec, sizeof(dec), &dlen));
    assert(!aiot_base64_decode("abc", 3, dec, sizeof(dec), &dlen));
    printf("[PASS] test_ed25519_rfc8032\n");
}

/* ==========================================================================
 * 3. aiot_profile tests
 * ========================================================================== */

static void test_profile_canonical_and_validation(void)
{
    /* RFC 8032 signature over canonical form verified directly */
    const char *canon_src =
        "{\n"
        "  \"schema_version\": \"1.0\",\n"
        "  \"profile_version\": \"1.0.0\",\n"
        "  \"signature\": { \"alg\": \"Ed25519\", \"key_id\": \"k1\", \"value\": \"AAAA\" },\n"
        "  \"board\": \"esp32c6 super mini\"\n"
        "}\n";
    char canon[512];
    size_t clen = 0;
    assert(aiot_profile_canonicalize(canon_src, strlen(canon_src), canon, sizeof(canon), &clen) == AIOT_PROFILE_OK);
    assert(strcmp(canon, "{\"schema_version\":\"1.0\",\"profile_version\":\"1.0.0\",\"board\":\"esp32c6 super mini\"}") == 0);

    /* Signature placed first must also strip cleanly */
    const char *sig_first = "{\"signature\":{\"alg\":\"Ed25519\"},\"a\":1,\"b\":\"x y\"}";
    assert(aiot_profile_canonicalize(sig_first, strlen(sig_first), canon, sizeof(canon), &clen) == AIOT_PROFILE_OK);
    assert(strcmp(canon, "{\"a\":1,\"b\":\"x y\"}") == 0);

    /* Real hardware/profiles/esp32c6_supermini_v1.json parses cleanly with pluggable verifier */
    size_t file_len = 0;
    char *raw = read_entire_file("hardware/profiles/esp32c6_supermini_v1.json", &file_len);
    if (raw == NULL) {
        raw = read_entire_file("../../hardware/profiles/esp32c6_supermini_v1.json", &file_len);
    }
    assert(raw != NULL);

    /* Placeholder signature must FAIL real Ed25519 verification and fall back safely */
    uint8_t dummy_pk[32] = { 1 };
    aiot_device_profile_t prof;
    aiot_profile_err_t err = aiot_profile_load_or_fallback(raw, file_len, dummy_pk, NULL, NULL, &prof);
    assert(err == AIOT_PROFILE_ERR_BAD_SIGNATURE);
    assert(prof.fallback_active);
    assert(!prof.signature_verified);
    assert(prof.actuator_count == 1);
    assert(prof.actuators[0].gpio == 15);
    assert(prof.actuators[0].active_low == false);
    assert(prof.actuators[0].safety.max_duration_sec == 60);

    /* Unsafe default_state:"ON" must be rejected even with valid signature hook */
    char unsafe_json[1024];
    char b64_64[89];
    memset(b64_64, 'A', 86);
    b64_64[86] = '=';
    b64_64[87] = '=';
    b64_64[88] = '\0';
    snprintf(unsafe_json, sizeof(unsafe_json),
             "{\"schema_version\":\"1.0\",\"profile_version\":\"1.0.0\","
             "\"board\":\"esp32c6_supermini\",\"hardware_rev\":\"r1\","
             "\"actuators\":[{\"id\":\"led\",\"name\":\"LED\",\"type\":\"digital_out\","
             "\"gpio\":15,\"active_low\":false,\"default_state\":\"ON\","
             "\"safety\":{\"max_duration_sec\":60,\"min_cooldown_sec\":1,\"daily_max_count\":10}}],"
             "\"signature\":{\"alg\":\"Ed25519\",\"key_id\":\"k\",\"value\":\"%s\"}}",
             b64_64);
    int calls = 0;
    assert(aiot_profile_parse_and_verify(unsafe_json, strlen(unsafe_json), dummy_pk,
                                         always_ok_verify, &calls, &prof) == AIOT_PROFILE_ERR_UNSAFE_DEFAULT);
    assert(calls == 1);

    /* Safe version with default_state:"OFF" succeeds with pluggable verifier */
    char *on_pos = strstr(unsafe_json, "\"ON\"");
    assert(on_pos != NULL);
    /* Rebuild cleanly with OFF */
    snprintf(unsafe_json, sizeof(unsafe_json),
             "{\"schema_version\":\"1.0\",\"profile_version\":\"1.0.0\","
             "\"board\":\"esp32c6_supermini\",\"hardware_rev\":\"r1\","
             "\"actuators\":[{\"id\":\"status_led\",\"name\":\"Blue LED\",\"type\":\"digital_out\","
             "\"gpio\":15,\"active_low\":false,\"default_state\":\"OFF\","
             "\"safety\":{\"max_duration_sec\":300,\"min_cooldown_sec\":1,\"daily_max_count\":500}}],"
             "\"signature\":{\"alg\":\"Ed25519\",\"key_id\":\"k1\",\"value\":\"%s\"}}",
             b64_64);
    assert(aiot_profile_parse_and_verify(unsafe_json, strlen(unsafe_json), dummy_pk,
                                         always_ok_verify, &calls, &prof) == AIOT_PROFILE_OK);
    assert(prof.signature_verified && !prof.fallback_active);
    assert(prof.actuators[0].gpio == 15 && prof.actuators[0].safety.max_duration_sec == 300);

    free(raw);
    printf("[PASS] test_profile_canonical_and_validation\n");
}

/* ==========================================================================
 * 4. aiot_manifest tests
 * ========================================================================== */

static void test_manifest_serializers(void)
{
    aiot_device_profile_t prof;
    aiot_profile_load_safe_fallback(&prof);

    char buf[1024];
    size_t len = 0;
    aiot_json_span_t span;

    assert(aiot_manifest_serialize_capability(&prof, "esp32c6-mini-a1b2", "0.1.0",
                                              buf, sizeof(buf), &len) == AIOT_MANIFEST_OK);
    assert(aiot_json_validate_value(buf, buf + len, &span));
    assert(strstr(buf, "\"status_led\"") != NULL);
    assert(strstr(buf, "\"active_low\":false") != NULL);

    /* Truncation check */
    assert(aiot_manifest_serialize_capability(&prof, "dev", "0.1.0", buf, 16, &len) == AIOT_MANIFEST_ERR_BUF_TOO_SMALL);

    aiot_safety_manager_t mgr;
    aiot_safety_manager_init(&mgr);
    aiot_safety_limits_t lim = { .max_duration_sec = 300, .min_cooldown_sec = 1, .daily_max_count = 500 };
    assert(aiot_safety_manager_register(&mgr, "status_led", lim, 0) == AIOT_SAFETY_OK);
    assert(aiot_safety_manager_request_on(&mgr, "status_led", 30, 1000, NULL) == AIOT_SAFETY_OK);

    assert(aiot_manifest_serialize_state(aiot_safety_manager_find_const(&mgr, "status_led"),
                                         1000, buf, sizeof(buf), &len) == AIOT_MANIFEST_OK);
    assert(aiot_json_validate_value(buf, buf + len, &span));
    assert(strstr(buf, "\"auto_off_in_sec\":30") != NULL);

    aiot_manifest_ack_t ack_rej = {
        .cmd_id = "req-\"esc\"\\1",
        .ok = false,
        .error_code = "ERR_MAX_DURATION_EXCEEDED",
        .channel = "status_led",
        .requested_duration_sec = 36000,
        .limit_max_duration_sec = 300,
    };
    assert(aiot_manifest_serialize_ack(&ack_rej, buf, sizeof(buf), &len) == AIOT_MANIFEST_OK);
    assert(aiot_json_validate_value(buf, buf + len, &span));
    assert(strstr(buf, "\"ERR_MAX_DURATION_EXCEEDED\"") != NULL);
    assert(strstr(buf, "\"requested_duration_sec\":36000") != NULL);

    aiot_telemetry_snapshot_t snap = {
        .ts_epoch_sec = 1798255630,
        .soc_temp_decideg_c = 384,
        .rssi_dbm = -54,
        .uptime_sec = 3602,
        .free_heap_bytes = 148224,
        .largest_block_bytes = 86016,
        .safety_blocks_total = 1,
        .reset_reason = "POWERON",
        .fw_version = "0.1.0",
        .ota_slot = "ota_0",
    };
    assert(aiot_manifest_serialize_telemetry(&snap, buf, sizeof(buf), &len) == AIOT_MANIFEST_OK);
    assert(aiot_json_validate_value(buf, buf + len, &span));
    assert(strstr(buf, "\"soc_temp_c\":38.4") != NULL);
    assert(strstr(buf, "\"ota_slot\":\"ota_0\"") != NULL);
    printf("[PASS] test_manifest_serializers\n");
}

/* ==========================================================================
 * 5. aiot_cmd_router tests
 * ========================================================================== */

static void test_cmd_router(void)
{
    aiot_cmd_router_t router;
    aiot_safety_manager_t mgr;
    aiot_cmd_result_t res;

    aiot_cmd_router_init(&router);
    aiot_safety_manager_init(&mgr);
    aiot_safety_limits_t lim = { .max_duration_sec = 300, .min_cooldown_sec = 1, .daily_max_count = 500 };
    assert(aiot_safety_manager_register(&mgr, "status_led", lim, 0) == AIOT_SAFETY_OK);

    /* Valid ON */
    const char *c1 = "{\"cmd_id\":\"r1\",\"channel\":\"status_led\",\"action\":\"ON\",\"duration_sec\":30,\"expires_at\":2000}";
    assert(aiot_cmd_router_handle(&router, &mgr, c1, strlen(c1), 1000, 1500, &res) == AIOT_CMD_OK);
    assert(res.is_on && res.applied_duration_sec == 30 && res.daily_count == 1);

    /* Duplicate cmd_id rejected without side effects */
    assert(aiot_cmd_router_handle(&router, &mgr, c1, strlen(c1), 2000, 1500, &res) == AIOT_CMD_ERR_DUPLICATE);
    assert(strcmp(aiot_cmd_err_str(res.status, res.safety_err), "ERR_DUPLICATE_CMD") == 0);

    /* Expired command rejected */
    const char *c_exp = "{\"cmd_id\":\"r_exp\",\"channel\":\"status_led\",\"action\":\"ON\",\"duration_sec\":10,\"expires_at\":100}";
    assert(aiot_cmd_router_handle(&router, &mgr, c_exp, strlen(c_exp), 2000, 1500, &res) == AIOT_CMD_ERR_EXPIRED);
    assert(strcmp(aiot_cmd_err_str(res.status, res.safety_err), "ERR_CMD_EXPIRED") == 0);

    /* Max duration rejected by safety engine */
    const char *c_max = "{\"cmd_id\":\"r_max\",\"channel\":\"status_led\",\"action\":\"ON\",\"duration_sec\":36000}";
    assert(aiot_cmd_router_handle(&router, &mgr, c_max, strlen(c_max), 2000, 0, &res) == AIOT_CMD_ERR_SAFETY_REJECTED);
    assert(res.safety_err == AIOT_SAFETY_ERR_MAX_DURATION_EXCEEDED);
    assert(strcmp(aiot_cmd_err_str(res.status, res.safety_err), "ERR_MAX_DURATION_EXCEEDED") == 0);
    assert(res.limit_max_duration_sec == 300);

    /* Emergency stop turns OFF all channels */
    const char *c_estop = "{\"cmd_id\":\"r_stop\",\"action\":\"EMERGENCY_STOP\"}";
    assert(aiot_cmd_router_handle(&router, &mgr, c_estop, strlen(c_estop), 3000, 0, &res) == AIOT_CMD_OK);
    assert(!aiot_safety_manager_find_const(&mgr, "status_led")->state.is_on);

    /* LRU eviction check: push 16 unique commands, oldest (r1) should be evicted */
    for (int i = 0; i < (int)AIOT_CMD_LRU_SIZE; i++) {
        char cmd[128];
        snprintf(cmd, sizeof(cmd), "{\"cmd_id\":\"evict-%d\",\"action\":\"REFRESH_TELEMETRY\"}", i);
        assert(aiot_cmd_router_handle(&router, &mgr, cmd, strlen(cmd), 5000, 0, &res) == AIOT_CMD_OK);
    }
    /* evict-0 is oldest in LRU of size 16 -> still duplicate right now */
    const char *ev0 = "{\"cmd_id\":\"evict-0\",\"action\":\"REFRESH_TELEMETRY\"}";
    assert(aiot_cmd_router_handle(&router, &mgr, ev0, strlen(ev0), 5000, 0, &res) == AIOT_CMD_ERR_DUPLICATE);
    /* evict-0 was just promoted to MRU -> next insert evicts evict-1 */
    const char *ev16 = "{\"cmd_id\":\"evict-16\",\"action\":\"REFRESH_TELEMETRY\"}";
    assert(aiot_cmd_router_handle(&router, &mgr, ev16, strlen(ev16), 5000, 0, &res) == AIOT_CMD_OK);
    assert(aiot_cmd_router_handle(&router, &mgr, ev0, strlen(ev0), 5000, 0, &res) == AIOT_CMD_ERR_DUPLICATE);
    const char *ev1 = "{\"cmd_id\":\"evict-1\",\"action\":\"REFRESH_TELEMETRY\"}";
    assert(aiot_cmd_router_handle(&router, &mgr, ev1, strlen(ev1), 5000, 0, &res) == AIOT_CMD_OK);

    printf("[PASS] test_cmd_router\n");
}

/* ==========================================================================
 * 7. aiot_lifecycle FSM & Claim Code tests (Phase 2A)
 * ========================================================================== */

static void test_lifecycle_and_claim(void)
{
    aiot_lifecycle_t lc;
    aiot_lifecycle_init(&lc, false, NULL);
    assert(lc.state == AIOT_STATE_FACTORY_UNPROVISIONED);
    assert(!lc.claimed);

    /* Option B full path: no Wi-Fi -> Portal -> Identity CSR -> Cloud -> Unclaimed -> Claimed -> OTA -> Rollback */
    assert(aiot_lifecycle_handle_event(&lc, AIOT_EVT_BOOT_NO_WIFI));
    assert(lc.state == AIOT_STATE_WIFI_PROVISIONING);

    assert(aiot_lifecycle_handle_event(&lc, AIOT_EVT_STA_CONNECTED_NEED_IDENTITY));
    assert(lc.state == AIOT_STATE_IDENTITY_PROVISIONING);

    assert(aiot_lifecycle_handle_event(&lc, AIOT_EVT_IDENTITY_PROVISIONED));
    assert(lc.state == AIOT_STATE_CLOUD_CONNECTING);

    assert(aiot_lifecycle_handle_event(&lc, AIOT_EVT_CLOUD_CONNECTED_UNCLAIMED));
    assert(lc.state == AIOT_STATE_UNCLAIMED_WAITING);

    /* Generate 6-char unambiguous Claim Code ("XXX-XXX", TTL 600s) */
    uint8_t rnd[6] = { 0, 1, 2, 29, 30, 31 };
    assert(aiot_claim_generate(rnd, 1000ULL, &lc.claim));
    assert(strlen(lc.claim.code) == 7U);
    assert(lc.claim.code[3] == '-');
    assert(strpbrk(lc.claim.code, "0O1I") == NULL);
    assert(aiot_claim_is_valid(&lc.claim, 1000ULL));
    assert(aiot_claim_remaining_sec(&lc.claim, 1000ULL) == AIOT_CLAIM_TTL_SEC);
    assert(aiot_claim_remaining_sec(&lc.claim, 600500ULL) == 1U);
    assert(!aiot_claim_is_valid(&lc.claim, 601000ULL));
    assert(aiot_claim_remaining_sec(&lc.claim, 601000ULL) == 0U);

    /* Confirm claim -> OPERATIONAL and clears claim code */
    assert(aiot_lifecycle_handle_event(&lc, AIOT_EVT_CLAIM_CONFIRMED));
    assert(lc.state == AIOT_STATE_OPERATIONAL);
    assert(lc.claimed);
    assert(!lc.claim.valid);

    /* BOOT 3s Wi-Fi reset keeps claimed == true */
    assert(aiot_lifecycle_handle_event(&lc, AIOT_EVT_BOOT_BTN_3S_WIFI_RESET));
    assert(lc.state == AIOT_STATE_WIFI_PROVISIONING);
    assert(lc.claimed);

    /* Return to operational via already-provisioned path */
    assert(aiot_lifecycle_handle_event(&lc, AIOT_EVT_STA_CONNECTED_HAS_IDENTITY));
    assert(lc.state == AIOT_STATE_CLOUD_CONNECTING);
    assert(aiot_lifecycle_handle_event(&lc, AIOT_EVT_CLOUD_CONNECTED_CLAIMED));
    assert(lc.state == AIOT_STATE_OPERATIONAL);

    /* OTA start -> fail -> SAFE_RECOVERY -> reonboard */
    assert(aiot_lifecycle_handle_event(&lc, AIOT_EVT_OTA_START));
    assert(lc.state == AIOT_STATE_OTA_UPDATING);
    assert(aiot_lifecycle_handle_event(&lc, AIOT_EVT_OTA_FAILED));
    assert(lc.state == AIOT_STATE_SAFE_RECOVERY);
    assert(aiot_lifecycle_handle_event(&lc, AIOT_EVT_RECOVERY_REONBOARD));
    assert(lc.state == AIOT_STATE_WIFI_PROVISIONING);

    /* BOOT 10s factory reset clears claim state */
    assert(aiot_lifecycle_handle_event(&lc, AIOT_EVT_BOOT_BTN_10S_FACTORY_RESET));
    assert(lc.state == AIOT_STATE_FACTORY_RESET);
    assert(!lc.claimed);
    printf("[PASS] test_lifecycle_and_claim\n");
}

int main(int argc, char **argv)
{
    if (argc == 4 && strcmp(argv[1], "--verify-file") == 0) {
        size_t flen = 0;
        char *buf = read_entire_file(argv[2], &flen);
        if (buf == NULL) {
            fprintf(stderr, "Failed to read %s\n", argv[2]);
            return 2;
        }
        if (strlen(argv[3]) != 64U) {
            fprintf(stderr, "Pubkey hex must be 64 chars\n");
            free(buf);
            return 2;
        }
        uint8_t pk[32];
        hex_to_bytes(argv[3], pk, 32U);
        aiot_device_profile_t prof;
        aiot_profile_err_t err = aiot_profile_parse_and_verify(buf, flen, pk, NULL, NULL, &prof);
        free(buf);
        if (err != AIOT_PROFILE_OK) {
            fprintf(stderr, "FAIL: %s\n", aiot_profile_err_str(err));
            return 1;
        }
        printf("OK: verified profile %s (%s) actuators=%u sensors=%u\n",
               prof.board, prof.profile_version,
               (unsigned)prof.actuator_count, (unsigned)prof.sensor_count);
        return 0;
    }

    test_safety_single_and_counters();
    test_safety_multi_channel();
    test_ed25519_rfc8032();
    test_profile_canonical_and_validation();
    test_manifest_serializers();
    test_cmd_router();
    test_lifecycle_and_claim();
    printf("ALL 7 HOST TEST SUITES PASSED\n");
    return 0;
}
