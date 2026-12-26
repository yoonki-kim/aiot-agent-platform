/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include <assert.h>
#include <stdio.h>

#include "safety_engine.h"

static void test_initial_off_and_valid_on(void)
{
    aiot_safety_state_t st;
    aiot_safety_limits_t lim = {
        .max_duration_sec = 300,
        .min_cooldown_sec = 5,
        .daily_max_count = 3,
    };
    uint32_t applied = 0;

    aiot_safety_init(&st, lim, 1000);
    assert(!st.is_on);
    assert(st.daily_count == 0);
    assert(aiot_safety_remaining_sec(&st, 1000) == 0);

    aiot_safety_err_t err = aiot_safety_request_on(&st, 30, 1000, &applied);
    assert(err == AIOT_SAFETY_OK);
    assert(st.is_on);
    assert(applied == 30);
    assert(st.daily_count == 1);
    assert(aiot_safety_remaining_sec(&st, 1000) == 30);
    assert(aiot_safety_remaining_sec(&st, 11001) == 20);
    assert(aiot_safety_remaining_sec(&st, 31000) == 0);
    printf("[PASS] test_initial_off_and_valid_on\n");
}

static void test_zero_duration_clamps_to_max(void)
{
    aiot_safety_state_t st;
    aiot_safety_limits_t lim = {
        .max_duration_sec = 120,
        .min_cooldown_sec = 0,
        .daily_max_count = 10,
    };
    uint32_t applied = 0;

    aiot_safety_init(&st, lim, 0);
    assert(aiot_safety_request_on(&st, 0, 500, &applied) == AIOT_SAFETY_OK);
    assert(applied == 120);
    assert(aiot_safety_remaining_sec(&st, 500) == 120);
    printf("[PASS] test_zero_duration_clamps_to_max\n");
}

static void test_max_duration_rejected(void)
{
    aiot_safety_state_t st;
    aiot_safety_limits_t lim = {
        .max_duration_sec = 300,
        .min_cooldown_sec = 1,
        .daily_max_count = 10,
    };
    uint32_t applied = 99;

    aiot_safety_init(&st, lim, 0);
    aiot_safety_err_t err = aiot_safety_request_on(&st, 999, 1000, &applied);
    assert(err == AIOT_SAFETY_ERR_MAX_DURATION_EXCEEDED);
    assert(!st.is_on);
    assert(st.daily_count == 0);
    assert(applied == 99);
    printf("[PASS] test_max_duration_rejected\n");
}

static void test_cooldown_and_force_off(void)
{
    aiot_safety_state_t st;
    aiot_safety_limits_t lim = {
        .max_duration_sec = 60,
        .min_cooldown_sec = 5,
        .daily_max_count = 10,
    };

    aiot_safety_init(&st, lim, 0);
    /* Calling force_off while already OFF must not create a spurious cooldown. */
    aiot_safety_force_off(&st, 100);
    assert(aiot_safety_request_on(&st, 10, 200, NULL) == AIOT_SAFETY_OK);
    assert(st.is_on);

    /* Turning OFF always succeeds immediately. */
    aiot_safety_force_off(&st, 1000);
    assert(!st.is_on);

    /* Re-ON during cooldown is blocked. */
    assert(aiot_safety_request_on(&st, 10, 5999, NULL) == AIOT_SAFETY_ERR_COOLDOWN_ACTIVE);
    assert(!st.is_on);

    /* Re-ON once cooldown expires succeeds. */
    assert(aiot_safety_request_on(&st, 10, 6000, NULL) == AIOT_SAFETY_OK);
    assert(st.is_on);
    printf("[PASS] test_cooldown_and_force_off\n");
}

static void test_daily_limit_and_rollover(void)
{
    aiot_safety_state_t st;
    aiot_safety_limits_t lim = {
        .max_duration_sec = 60,
        .min_cooldown_sec = 0,
        .daily_max_count = 2,
    };

    aiot_safety_init(&st, lim, 1000);
    assert(aiot_safety_request_on(&st, 10, 1000, NULL) == AIOT_SAFETY_OK);
    /* Refreshing duration while ON must not double-count daily_count. */
    assert(aiot_safety_request_on(&st, 20, 2000, NULL) == AIOT_SAFETY_OK);
    assert(st.daily_count == 1);

    aiot_safety_force_off(&st, 3000);
    assert(aiot_safety_request_on(&st, 10, 4000, NULL) == AIOT_SAFETY_OK);
    assert(st.daily_count == 2);
    aiot_safety_force_off(&st, 5000);

    assert(aiot_safety_request_on(&st, 10, 6000, NULL) == AIOT_SAFETY_ERR_DAILY_LIMIT_REACHED);
    assert(!st.is_on);

    /* Force OFF still succeeds while daily limit is exhausted. */
    aiot_safety_force_off(&st, 7000);
    assert(!st.is_on);

    /* After 24h window elapses, quota resets. */
    uint64_t next_day = 1000ULL + AIOT_SAFETY_DAY_MS;
    assert(aiot_safety_request_on(&st, 10, next_day, NULL) == AIOT_SAFETY_OK);
    assert(st.daily_count == 1);
    printf("[PASS] test_daily_limit_and_rollover\n");
}

static void test_interlock_cutoff(void)
{
    aiot_safety_state_t st;
    aiot_safety_limits_t lim = {
        .max_duration_sec = 60,
        .min_cooldown_sec = 0,
        .daily_max_count = 10,
    };

    aiot_safety_init(&st, lim, 0);
    assert(aiot_safety_request_on(&st, 30, 100, NULL) == AIOT_SAFETY_OK);
    assert(st.is_on);

    aiot_safety_set_interlock(&st, true, 500);
    assert(!st.is_on);
    assert(aiot_safety_request_on(&st, 10, 600, NULL) == AIOT_SAFETY_ERR_INTERLOCK_TRIPPED);

    aiot_safety_set_interlock(&st, false, 700);
    assert(aiot_safety_request_on(&st, 10, 800, NULL) == AIOT_SAFETY_OK);
    printf("[PASS] test_interlock_cutoff\n");
}

int main(void)
{
    test_initial_off_and_valid_on();
    test_zero_duration_clamps_to_max();
    test_max_duration_rejected();
    test_cooldown_and_force_off();
    test_daily_limit_and_rollover();
    test_interlock_cutoff();
    printf("ALL 6 SAFETY ENGINE TESTS PASSED\n");
    return 0;
}
