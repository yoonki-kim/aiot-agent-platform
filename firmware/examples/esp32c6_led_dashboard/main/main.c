/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_controller.h"
#include "nvs_flash.h"
#include "web_server.h"
#include "wifi_portal.h"

static const char *TAG = "aiot_main";

#define RESET_HOLD_POLL_MS   200
#define RESET_HOLD_TARGET_MS 3000

static void init_nvs(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
}

static void init_reset_button(gpio_num_t gpio)
{
    gpio_config_t btn_conf = {
        .pin_bit_mask = (1ULL << (uint32_t)gpio),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&btn_conf));
}

void app_main(void)
{
    /* 1. Drive status LED GPIO15 into guaranteed safe OFF state before any other work. */
    aiot_safety_limits_t limits = {
        .max_duration_sec = CONFIG_AIOT_SAFETY_MAX_DURATION_SEC,
        .min_cooldown_sec = CONFIG_AIOT_SAFETY_MIN_COOLDOWN_SEC,
        .daily_max_count = CONFIG_AIOT_SAFETY_DAILY_MAX_COUNT,
    };
    ESP_ERROR_CHECK(led_controller_init(
        (gpio_num_t)CONFIG_AIOT_LED_GPIO,
#ifdef CONFIG_AIOT_LED_ACTIVE_LOW
        true,
#else
        false,
#endif
        limits));

    /* 2. Initialize NVS and factory Wi-Fi reset button (BOOT / GPIO9). */
    init_nvs();
    init_reset_button((gpio_num_t)CONFIG_AIOT_RESET_BUTTON_GPIO);

    /* 3. Start Wi-Fi (STA if saved, otherwise Captive Portal APSTA + DNS hijack). */
    ESP_ERROR_CHECK(wifi_portal_init());

    /* 4. Start embedded web dashboard HTTP server. */
    ESP_ERROR_CHECK(web_server_start());

    /* 5. Subscribe main task to hardware Task Watchdog (already initialized by sdkconfig). */
    if (esp_task_wdt_status(NULL) == ESP_ERR_NOT_FOUND) {
        ESP_ERROR_CHECK(esp_task_wdt_add(NULL));
    }

    ESP_LOGI(TAG, "AIoT ESP32-C6 LED Dashboard ready (hold GPIO%d LOW for 3s to reset Wi-Fi)",
             CONFIG_AIOT_RESET_BUTTON_GPIO);

    uint32_t held_ms = 0;
    bool reset_triggered = false;

    while (true) {
        esp_task_wdt_reset();
        wifi_portal_poll();

        if (!reset_triggered && gpio_get_level((gpio_num_t)CONFIG_AIOT_RESET_BUTTON_GPIO) == 0) {
            held_ms += RESET_HOLD_POLL_MS;
            if (held_ms >= RESET_HOLD_TARGET_MS) {
                reset_triggered = true;
                ESP_LOGW(TAG, "BOOT button held for 3s: resetting Wi-Fi credentials");
                led_controller_blink_reset(3);
                wifi_portal_reset_credentials_and_reboot();
            }
        } else {
            held_ms = 0;
        }

        vTaskDelay(pdMS_TO_TICKS(RESET_HOLD_POLL_MS));
    }
}
