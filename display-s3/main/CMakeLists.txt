idf_component_register(
        SRCS "main.c" "ble_client.c" "display.c"
        INCLUDE_DIRS "."
        REQUIRES bt nvs_flash esp_timer driver esp_lcd esp_lvgl_port
)