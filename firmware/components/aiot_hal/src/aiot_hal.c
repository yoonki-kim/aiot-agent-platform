/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "aiot_hal.h"

#include <string.h>

#include "driver/gpio.h"
#include "driver/temperature_sensor.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "aiot_hal";

typedef struct {
    char id[AIOT_SAFETY_CHANNEL_ID_MAX];
    bool active;
    uint8_t gpio;
    bool active_low;
    esp_timer_handle_t auto_off_timer;
} hal_channel_t;

static hal_channel_t s_channels[AIOT_SAFETY_MAX_CHANNELS];
static aiot_safety_manager_t *s_safety_mgr = NULL;
static SemaphoreHandle_t s_mutex = NULL;
static temperature_sensor_handle_t s_temp_sensor = NULL;

/* Button state (GPIO9 Active LOW) */
static gpio_num_t s_btn_gpio = GPIO_NUM_NC;
static bool s_btn_down = false;
static uint64_t s_btn_down_ms = 0ULL;
static bool s_btn_3s_signaled = false;
static bool s_btn_10s_signaled = false;

static uint64_t hal_now_ms(void)
{
    return (uint64_t)(esp_timer_get_time() / 1000LL);
}

static inline int logical_to_level(bool on, bool active_low)
{
    return active_low ? (on ? 0 : 1) : (on ? 1 : 0);
}

void aiot_hal_force_gpio_safe_off(uint8_t gpio_num, bool active_low)
{
    int off_level = logical_to_level(false, active_low);
    gpio_set_level((gpio_num_t)gpio_num, off_level);
    gpio_config_t io_cfg = {
        .pin_bit_mask = (1ULL << gpio_num),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = active_low ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
        .pull_down_en = active_low ? GPIO_PULLDOWN_DISABLE : GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_cfg);
    gpio_set_level((gpio_num_t)gpio_num, off_level);
}

static hal_channel_t *find_hal_channel_locked(const char *channel_id)
{
    if (channel_id == NULL || channel_id[0] == '\0') {
        return NULL;
    }
    for (size_t i = 0; i < AIOT_SAFETY_MAX_CHANNELS; i++) {
        if (s_channels[i].active && strcmp(s_channels[i].id, channel_id) == 0) {
            return &s_channels[i];
        }
    }
    return NULL;
}

static void auto_off_timer_cb(void *arg)
{
    hal_channel_t *hc = (hal_channel_t *)arg;
    if (hc == NULL || s_mutex == NULL || s_safety_mgr == NULL) {
        return;
    }
    if (xSemaphoreTake(s_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        (void)aiot_safety_manager_force_off(s_safety_mgr, hc->id, hal_now_ms());
        gpio_set_level((gpio_num_t)hc->gpio, logical_to_level(false, hc->active_low));
        xSemaphoreGive(s_mutex);
        ESP_LOGI(TAG, "Auto-off timer expired: '%s' (GPIO%u) forced OFF",
                 hc->id, (unsigned)hc->gpio);
    }
}

esp_err_t aiot_hal_init(const aiot_device_profile_t *profile, aiot_safety_manager_t *safety_mgr)
{
    if (profile == NULL || safety_mgr == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (s_mutex == NULL) {
        s_mutex = xSemaphoreCreateMutex();
        if (s_mutex == NULL) {
            return ESP_ERR_NO_MEM;
        }
    }

    xSemaphoreTake(s_mutex, portMAX_DELAY);

    /* Tear down any previous timers if re-initialized */
    for (size_t i = 0; i < AIOT_SAFETY_MAX_CHANNELS; i++) {
        if (s_channels[i].auto_off_timer != NULL) {
            esp_timer_stop(s_channels[i].auto_off_timer);
            esp_timer_delete(s_channels[i].auto_off_timer);
        }
    }
    memset(s_channels, 0, sizeof(s_channels));
    s_safety_mgr = safety_mgr;

    uint64_t t0 = hal_now_ms();
    aiot_safety_manager_init(s_safety_mgr);

    for (size_t i = 0; i < profile->actuator_count && i < AIOT_SAFETY_MAX_CHANNELS; i++) {
        const aiot_actuator_profile_t *act = &profile->actuators[i];
        hal_channel_t *hc = &s_channels[i];

        aiot_hal_force_gpio_safe_off(act->gpio, act->active_low);
        aiot_safety_err_t serr = aiot_safety_manager_register(s_safety_mgr,
                                                              act->id,
                                                              act->safety,
                                                              t0);
        if (serr != AIOT_SAFETY_OK) {
            ESP_LOGE(TAG, "Failed to register actuator '%s': %s",
                     act->id, aiot_safety_err_str(serr));
            xSemaphoreGive(s_mutex);
            return ESP_FAIL;
        }

        strncpy(hc->id, act->id, sizeof(hc->id) - 1U);
        hc->gpio = act->gpio;
        hc->active_low = act->active_low;
        hc->active = true;

        const esp_timer_create_args_t timer_args = {
            .callback = auto_off_timer_cb,
            .arg = hc,
            .dispatch_method = ESP_TIMER_TASK,
            .name = "aiot_auto_off",
        };
        esp_err_t err = esp_timer_create(&timer_args, &hc->auto_off_timer);
        if (err != ESP_OK) {
            xSemaphoreGive(s_mutex);
            return err;
        }

        ESP_LOGI(TAG, "Registered actuator '%s' gpio=%u active_low=%s max=%us cooldown=%us daily=%u",
                 hc->id,
                 (unsigned)hc->gpio,
                 hc->active_low ? "true" : "false",
                 (unsigned)act->safety.max_duration_sec,
                 (unsigned)act->safety.min_cooldown_sec,
                 (unsigned)act->safety.daily_max_count);
    }

    xSemaphoreGive(s_mutex);
    return ESP_OK;
}

aiot_safety_err_t aiot_hal_actuator_on(const char *channel_id,
                                       uint32_t duration_sec,
                                       uint32_t *applied_sec)
{
    if (s_mutex == NULL || s_safety_mgr == NULL) {
        return AIOT_SAFETY_ERR_INVALID_ARG;
    }

    xSemaphoreTake(s_mutex, portMAX_DELAY);
    hal_channel_t *hc = find_hal_channel_locked(channel_id);
    if (hc == NULL) {
        xSemaphoreGive(s_mutex);
        return AIOT_SAFETY_ERR_INVALID_ARG;
    }

    uint32_t eff_sec = 0U;
    aiot_safety_err_t err = aiot_safety_manager_request_on(s_safety_mgr,
                                                           hc->id,
                                                           duration_sec,
                                                           hal_now_ms(),
                                                           &eff_sec);
    if (err == AIOT_SAFETY_OK) {
        gpio_set_level((gpio_num_t)hc->gpio, logical_to_level(true, hc->active_low));
        esp_timer_stop(hc->auto_off_timer);
        esp_timer_start_once(hc->auto_off_timer, (uint64_t)eff_sec * 1000000ULL);
        if (applied_sec != NULL) {
            *applied_sec = eff_sec;
        }
        ESP_LOGI(TAG, "'%s' (GPIO%u) ON for %us", hc->id, (unsigned)hc->gpio, (unsigned)eff_sec);
    } else {
        ESP_LOGW(TAG, "'%s' ON blocked: %s (req=%us)",
                 hc->id, aiot_safety_err_str(err), (unsigned)duration_sec);
    }

    xSemaphoreGive(s_mutex);
    return err;
}

esp_err_t aiot_hal_actuator_off(const char *channel_id)
{
    if (s_mutex == NULL || s_safety_mgr == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    xSemaphoreTake(s_mutex, portMAX_DELAY);
    hal_channel_t *hc = find_hal_channel_locked(channel_id);
    if (hc == NULL) {
        xSemaphoreGive(s_mutex);
        return ESP_ERR_NOT_FOUND;
    }

    esp_timer_stop(hc->auto_off_timer);
    (void)aiot_safety_manager_force_off(s_safety_mgr, hc->id, hal_now_ms());
    gpio_set_level((gpio_num_t)hc->gpio, logical_to_level(false, hc->active_low));
    xSemaphoreGive(s_mutex);

    ESP_LOGI(TAG, "'%s' (GPIO%u) forced OFF", hc->id, (unsigned)hc->gpio);
    return ESP_OK;
}

aiot_safety_err_t aiot_hal_actuator_toggle(const char *channel_id,
                                           uint32_t duration_sec,
                                           uint32_t *applied_sec)
{
    if (s_mutex == NULL || s_safety_mgr == NULL) {
        return AIOT_SAFETY_ERR_INVALID_ARG;
    }

    bool is_on = false;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    const aiot_safety_channel_t *sc = aiot_safety_manager_find_const(s_safety_mgr, channel_id);
    if (sc == NULL) {
        xSemaphoreGive(s_mutex);
        return AIOT_SAFETY_ERR_INVALID_ARG;
    }
    is_on = sc->state.is_on;
    xSemaphoreGive(s_mutex);

    if (is_on) {
        (void)aiot_hal_actuator_off(channel_id);
        if (applied_sec != NULL) {
            *applied_sec = 0U;
        }
        return AIOT_SAFETY_OK;
    }
    return aiot_hal_actuator_on(channel_id, duration_sec, applied_sec);
}

void aiot_hal_emergency_stop_all(void)
{
    if (s_mutex == NULL || s_safety_mgr == NULL) {
        return;
    }

    xSemaphoreTake(s_mutex, portMAX_DELAY);
    uint64_t now = hal_now_ms();
    aiot_safety_manager_emergency_stop_all(s_safety_mgr, now);
    for (size_t i = 0; i < AIOT_SAFETY_MAX_CHANNELS; i++) {
        if (s_channels[i].active) {
            if (s_channels[i].auto_off_timer != NULL) {
                esp_timer_stop(s_channels[i].auto_off_timer);
            }
            gpio_set_level((gpio_num_t)s_channels[i].gpio,
                           logical_to_level(false, s_channels[i].active_low));
        }
    }
    xSemaphoreGive(s_mutex);
    ESP_LOGW(TAG, "EMERGENCY STOP ALL executed");
}

esp_err_t aiot_hal_set_active_low(const char *channel_id, bool active_low)
{
    if (s_mutex == NULL || s_safety_mgr == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    xSemaphoreTake(s_mutex, portMAX_DELAY);
    hal_channel_t *hc = find_hal_channel_locked(channel_id);
    const aiot_safety_channel_t *sc = aiot_safety_manager_find_const(s_safety_mgr, channel_id);
    if (hc == NULL || sc == NULL) {
        xSemaphoreGive(s_mutex);
        return ESP_ERR_NOT_FOUND;
    }

    hc->active_low = active_low;
    gpio_set_pull_mode((gpio_num_t)hc->gpio,
                       active_low ? GPIO_PULLUP_ONLY : GPIO_PULLDOWN_ONLY);
    gpio_set_level((gpio_num_t)hc->gpio, logical_to_level(sc->state.is_on, active_low));
    xSemaphoreGive(s_mutex);

    ESP_LOGI(TAG, "'%s' polarity updated to active_low=%s",
             channel_id, active_low ? "true" : "false");
    return ESP_OK;
}

void aiot_hal_identify_blink(const char *channel_id, int count, uint32_t half_period_ms)
{
    if (s_mutex == NULL || s_safety_mgr == NULL || count <= 0) {
        return;
    }

    (void)aiot_hal_actuator_off(channel_id);

    for (int i = 0; i < count; i++) {
        xSemaphoreTake(s_mutex, portMAX_DELAY);
        hal_channel_t *hc = find_hal_channel_locked(channel_id);
        if (hc != NULL) {
            gpio_set_level((gpio_num_t)hc->gpio, logical_to_level(true, hc->active_low));
        }
        xSemaphoreGive(s_mutex);
        vTaskDelay(pdMS_TO_TICKS(half_period_ms));

        xSemaphoreTake(s_mutex, portMAX_DELAY);
        hc = find_hal_channel_locked(channel_id);
        if (hc != NULL) {
            gpio_set_level((gpio_num_t)hc->gpio, logical_to_level(false, hc->active_low));
        }
        xSemaphoreGive(s_mutex);
        vTaskDelay(pdMS_TO_TICKS(half_period_ms));
    }
}

esp_err_t aiot_hal_get_actuator_status(const char *channel_id, aiot_hal_actuator_status_t *out)
{
    if (out == NULL || s_mutex == NULL || s_safety_mgr == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    xSemaphoreTake(s_mutex, portMAX_DELAY);
    hal_channel_t *hc = find_hal_channel_locked(channel_id);
    aiot_safety_channel_t *sc = aiot_safety_manager_find(s_safety_mgr, channel_id);
    if (hc == NULL || sc == NULL) {
        xSemaphoreGive(s_mutex);
        return ESP_ERR_NOT_FOUND;
    }

    uint64_t now = hal_now_ms();
    aiot_safety_refresh_window(&sc->state, now);

    memset(out, 0, sizeof(*out));
    strncpy(out->id, hc->id, sizeof(out->id) - 1U);
    out->is_on = sc->state.is_on;
    out->gpio = hc->gpio;
    out->active_low = hc->active_low;
    out->remaining_sec = aiot_safety_remaining_sec(&sc->state, now);
    out->max_duration_sec = sc->state.limits.max_duration_sec;
    out->min_cooldown_sec = sc->state.limits.min_cooldown_sec;
    out->daily_count = sc->state.daily_count;
    out->daily_max_count = sc->state.limits.daily_max_count;
    out->interlock_tripped = sc->state.interlock_tripped;
    out->reject_total = sc->state.reject_counts.total;
    xSemaphoreGive(s_mutex);
    return ESP_OK;
}

size_t aiot_hal_tick(void)
{
    if (s_mutex == NULL || s_safety_mgr == NULL) {
        return 0U;
    }
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    uint64_t now = hal_now_ms();
    size_t off_count = aiot_safety_manager_tick(s_safety_mgr, now);
    if (off_count > 0U) {
        for (size_t i = 0; i < AIOT_SAFETY_MAX_CHANNELS; i++) {
            if (s_channels[i].active) {
                const aiot_safety_channel_t *sc =
                    aiot_safety_manager_find_const(s_safety_mgr, s_channels[i].id);
                if (sc != NULL && !sc->state.is_on) {
                    gpio_set_level((gpio_num_t)s_channels[i].gpio,
                                   logical_to_level(false, s_channels[i].active_low));
                }
            }
        }
    }
    xSemaphoreGive(s_mutex);
    return off_count;
}

esp_err_t aiot_hal_temp_init(void)
{
    if (s_temp_sensor != NULL) {
        return ESP_OK;
    }

    temperature_sensor_config_t cfg = TEMPERATURE_SENSOR_CONFIG_DEFAULT(-10, 80);
    esp_err_t err = temperature_sensor_install(&cfg, &s_temp_sensor);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Internal temp sensor install failed: %s", esp_err_to_name(err));
        return err;
    }
    err = temperature_sensor_enable(s_temp_sensor);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Internal temp sensor enable failed: %s", esp_err_to_name(err));
        return err;
    }
    ESP_LOGI(TAG, "Internal temperature sensor ready (-10..80 C)");
    return ESP_OK;
}

esp_err_t aiot_hal_read_temp_decideg_c(int32_t *out_decideg_c)
{
    if (out_decideg_c == NULL || s_temp_sensor == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    float temp_c = 0.0f;
    esp_err_t err = temperature_sensor_get_celsius(s_temp_sensor, &temp_c);
    if (err != ESP_OK) {
        return err;
    }
    *out_decideg_c = (int32_t)(temp_c * 10.0f + (temp_c >= 0.0f ? 0.5f : -0.5f));
    return ESP_OK;
}

esp_err_t aiot_hal_button_init(uint8_t gpio_num)
{
    s_btn_gpio = (gpio_num_t)gpio_num;
    s_btn_down = false;
    s_btn_down_ms = 0ULL;
    s_btn_3s_signaled = false;
    s_btn_10s_signaled = false;

    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << gpio_num),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    return gpio_config(&cfg);
}

aiot_btn_event_t aiot_hal_button_poll(uint64_t now_ms)
{
    if (s_btn_gpio == GPIO_NUM_NC) {
        return AIOT_BTN_NONE;
    }

    bool pressed = (gpio_get_level(s_btn_gpio) == 0); /* Active LOW */

    if (pressed) {
        if (!s_btn_down) {
            s_btn_down = true;
            s_btn_down_ms = now_ms;
            s_btn_3s_signaled = false;
            s_btn_10s_signaled = false;
            return AIOT_BTN_NONE;
        }

        uint64_t held_ms = (now_ms >= s_btn_down_ms) ? (now_ms - s_btn_down_ms) : 0ULL;

        if (!s_btn_3s_signaled && held_ms >= 3000ULL) {
            s_btn_3s_signaled = true;
            ESP_LOGW(TAG, "BOOT held 3s (release now for Wi-Fi reset, keep holding to 10s for factory reset)");
            if (s_channels[0].active) {
                aiot_hal_identify_blink(s_channels[0].id, 2, 80);
            }
        }
        if (!s_btn_10s_signaled && held_ms >= 10000ULL) {
            s_btn_10s_signaled = true;
            ESP_LOGW(TAG, "BOOT held 10s (factory reset armed, mfg_nvs preserved)");
            if (s_channels[0].active) {
                aiot_hal_identify_blink(s_channels[0].id, 5, 60);
            }
        }
        return AIOT_BTN_NONE;
    }

    if (s_btn_down) {
        uint64_t held_ms = (now_ms >= s_btn_down_ms) ? (now_ms - s_btn_down_ms) : 0ULL;
        s_btn_down = false;
        s_btn_3s_signaled = false;
        s_btn_10s_signaled = false;

        if (held_ms >= 10000ULL) {
            return AIOT_BTN_HOLD_10S;
        }
        if (held_ms >= 3000ULL) {
            return AIOT_BTN_HOLD_3S;
        }
        if (held_ms >= 50ULL && held_ms <= 1500ULL) {
            return AIOT_BTN_SHORT_PRESS;
        }
    }

    return AIOT_BTN_NONE;
}
