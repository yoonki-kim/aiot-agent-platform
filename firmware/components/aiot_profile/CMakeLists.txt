idf_component_register(
    SRCS
        "src/aiot_json.c"
        "src/aiot_ed25519.c"
        "src/aiot_profile.c"
    INCLUDE_DIRS "include"
    REQUIRES aiot_safety
)
