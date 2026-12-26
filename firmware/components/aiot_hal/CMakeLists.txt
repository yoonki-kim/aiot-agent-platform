idf_component_register(
    SRCS "src/aiot_hal.c"
    INCLUDE_DIRS "include"
    REQUIRES aiot_safety aiot_profile
    PRIV_REQUIRES
        esp_driver_gpio
        esp_driver_tsens
        esp_timer
        esp_hw_support
        log
        freertos
)
