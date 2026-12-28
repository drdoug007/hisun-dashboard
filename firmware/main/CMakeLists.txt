idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES kline_protocol obdii_bridge ble_server esp_driver_uart nvs_flash
)