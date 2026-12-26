/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "led_controller.h"

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "led_ctrl";

static gpio_num_t s_gpio = GPIO_NUM_NC;
static bool s_active_low = false;
static aiot_safety_state_t s_safety;
static SemaphoreHandle_t s_mutex = NULL;
static esp_timer_handle_t s_auto_off_timer = NULL;

static uint64_t now_ms(void)
{
    return (uint64_t)(esp_timer_get_time() / 1000LL);
}

static inline int logical_to_level(bool on, bool active_low)
{
    if (active_low) {
        return on ? 0 : 1;
    }
    return on ? 1 : 0;
}

static void apply_gpio_level_locked(bool on)
{
    if (s_gpio != GPIO_NUM_NC) {
        gpio_set_level(s_gpio, logical_to_level(on, s_active_low));
    }
}

static void auto_off_cb(void *arg)
{
    (void)arg;
    if (s_mutex == NULL) {
        return;
    }
    if (xSemaphoreTake(s_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        aiot_safety_force_off(&s_safety, now_ms());
        apply_gpio_level_locked(false);
        xSemaphoreGive(s_mutex);
        ESP_LOGI(TAG, "Auto-off timer expired: GPIO%d forced OFF", (int)s_gpio);
    }
}

esp_err_t led_controller_init(gpio_num_t gpio, bool active_low, aiot_safety_limits_t limits)
{
    s_gpio = gpio;
    s_active_low = active_low;

    /* Pre-load safe OFF output level before enabling output driver to minimize glitch. */
    gpio_set_level(gpio, logical_to_level(false, active_low));

    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << (uint32_t)gpio),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = active_low ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
        .pull_down_en = active_low ? GPIO_PULLDOWN_DISABLE : GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&io_conf);
    if (err != ESP_OK) {
        return err;
    }
    gpio_set_level(gpio, logical_to_level(false, active_low));

    if (s_mutex == NULL) {
        s_mutex = xSemaphoreCreateMutex();
        if (s_mutex == NULL) {
            return ESP_ERR_NO_MEM;
        }
    }

    aiot_safety_init(&s_safety, limits, now_ms());

    if (s_auto_off_timer == NULL) {
        const esp_timer_create_args_t timer_args = {
            .callback = auto_off_cb,
            .arg = NULL,
            .dispatch_method = ESP_TIMER_TASK,
            .name = "led_auto_off",
        };
        err = esp_timer_create(&timer_args, &s_auto_off_timer);
        if (err != ESP_OK) {
            return err;
        }
    }

    ESP_LOGI(TAG, "Initialized GPIO%d (active_%s, safe OFF, max=%lus, cooldown=%lus, daily=%lu)",
             (int)gpio,
             active_low ? "LOW" : "HIGH",
             (unsigned long)limits.max_duration_sec,
             (unsigned long)limits.min_cooldown_sec,
             (unsigned long)limits.daily_max_count);
    return ESP_OK;
}

aiot_safety_err_t led_controller_set_on(uint32_t duration_sec, uint32_t *applied_sec)
{
    uint32_t eff_sec = 0;
    xSemaphoreTake(s_mutex, portMAX_DELAY);

    aiot_safety_err_t err = aiot_safety_request_on(&s_safety, duration_sec, now_ms(), &eff_sec);
    if (err == AIOT_SAFETY_OK) {
        apply_gpio_level_locked(true);
        esp_timer_stop(s_auto_off_timer);
        esp_timer_start_once(s_auto_off_timer, (uint64_t)eff_sec * 1000000ULL);
        if (applied_sec != NULL) {
            *applied_sec = eff_sec;
        }
        ESP_LOGI(TAG, "GPIO%d ON (auto-off in %lus, daily=%lu/%lu)",
                 (int)s_gpio,
                 (unsigned long)eff_sec,
                 (unsigned long)s_safety.daily_count,
                 (unsigned long)s_safety.limits.daily_max_count);
    } else {
        ESP_LOGW(TAG, "GPIO%d ON blocked by safety guardrail: %s (req=%lus)",
                 (int)s_gpio, aiot_safety_err_str(err), (unsigned long)duration_sec);
    }

    xSemaphoreGive(s_mutex);
    return err;
}

void led_controller_set_off(void)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    esp_timer_stop(s_auto_off_timer);
    aiot_safety_force_off(&s_safety, now_ms());
    apply_gpio_level_locked(false);
    xSemaphoreGive(s_mutex);
    ESP_LOGI(TAG, "GPIO%d forced OFF", (int)s_gpio);
}

aiot_safety_err_t led_controller_toggle(uint32_t duration_sec, uint32_t *applied_sec)
{
    bool currently_on = false;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    currently_on = s_safety.is_on;
    xSemaphoreGive(s_mutex);

    if (currently_on) {
        led_controller_set_off();
        if (applied_sec != NULL) {
            *applied_sec = 0;
        }
        return AIOT_SAFETY_OK;
    }
    return led_controller_set_on(duration_sec, applied_sec);
}

void led_controller_set_active_low(bool active_low)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_active_low = active_low;
    gpio_set_pull_mode(s_gpio, active_low ? GPIO_PULLUP_ONLY : GPIO_PULLDOWN_ONLY);
    apply_gpio_level_locked(s_safety.is_on);
    bool is_on = s_safety.is_on;
    xSemaphoreGive(s_mutex);

    ESP_LOGI(TAG, "GPIO%d polarity updated to active_%s (reapplied state=%s)",
             (int)s_gpio, active_low ? "LOW" : "HIGH", is_on ? "ON" : "OFF");
}

void led_controller_get_status(led_status_t *out)
{
    if (out == NULL) {
        return;
    }
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    uint64_t t_ms = now_ms();
    aiot_safety_refresh_window(&s_safety, t_ms);
    out->is_on = s_safety.is_on;
    out->gpio = (int)s_gpio;
    out->active_low = s_active_low;
    out->remaining_sec = aiot_safety_remaining_sec(&s_safety, t_ms);
    out->max_duration_sec = s_safety.limits.max_duration_sec;
    out->min_cooldown_sec = s_safety.limits.min_cooldown_sec;
    out->daily_count = s_safety.daily_count;
    out->daily_max_count = s_safety.limits.daily_max_count;
    out->interlock_tripped = s_safety.interlock_tripped;
    xSemaphoreGive(s_mutex);
}

void led_controller_blink_reset(int count)
{
    led_controller_set_off();
    for (int i = 0; i < count; ++i) {
        xSemaphoreTake(s_mutex, portMAX_DELAY);
        apply_gpio_level_locked(true);
        xSemaphoreGive(s_mutex);
        vTaskDelay(pdMS_TO_TICKS(100));
        xSemaphoreTake(s_mutex, portMAX_DELAY);
        apply_gpio_level_locked(false);
        xSemaphoreGive(s_mutex);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
