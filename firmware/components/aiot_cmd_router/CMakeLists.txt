idf_component_register(
    SRCS "src/aiot_cmd_router.c"
    INCLUDE_DIRS "include"
    REQUIRES aiot_safety
    PRIV_REQUIRES aiot_profile
)
