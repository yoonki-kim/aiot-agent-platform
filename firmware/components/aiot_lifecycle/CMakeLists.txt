idf_component_register(
    SRCS
        "src/aiot_lifecycle.c"
        "src/aiot_lifecycle_nvs.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES nvs_flash log
)
