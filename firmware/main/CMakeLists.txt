idf_component_register(
    SRCS "app_main.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES
        aiot_safety
        aiot_profile
        aiot_manifest
        aiot_cmd_router
        aiot_lifecycle
        aiot_hal
        aiot_onboarding
        esp_driver_gpio
        esp_hw_support
        nvs_flash
        esp_timer
)
