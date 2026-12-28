idf_component_register(
    SRCS "kline_handler.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES esp_driver_uart esp_driver_gpio log freertos
)