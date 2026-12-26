idf_component_register(
    SRCS
        "src/aiot_dns_server.c"
        "src/aiot_wifi_portal.c"
        "src/aiot_portal_http.c"
    INCLUDE_DIRS "include"
    REQUIRES aiot_lifecycle aiot_hal aiot_safety aiot_profile
    PRIV_REQUIRES
        esp_wifi
        esp_netif
        esp_event
        esp_http_server
        esp_timer
        esp_hw_support
        nvs_flash
        lwip
        json
        log
        freertos
    EMBED_TXTFILES "web/portal.html"
)
