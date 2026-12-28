idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES kline_protocol obdii_bridge esp_driver_uart nvs_flash
)