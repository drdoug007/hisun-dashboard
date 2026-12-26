idf_component_register(
    SRCS "obdii_bridge.c"
    INCLUDE_DIRS "."
    REQUIRES esp_system freertos
)