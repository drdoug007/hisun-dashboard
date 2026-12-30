#include "display.h"

#include <stdio.h>
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_lcd_co5300.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "lvgl.h"
#include "esp_heap_caps.h"

static const char *TAG = "DISPLAY";

#define LCD_HOST          SPI2_HOST
#define LCD_H_RES         466
#define LCD_V_RES         466

#define PIN_LCD_CS        9
#define PIN_LCD_PCLK      10
#define PIN_LCD_DATA0     11
#define PIN_LCD_DATA1     12
#define PIN_LCD_DATA2     13
#define PIN_LCD_DATA3     14
#define PIN_LCD_RST       21

#define RPM_MAX           6000

static lv_obj_t *s_arc_rpm;
static lv_obj_t *s_lbl_rpm;
static lv_obj_t *s_lbl_coolant;
static lv_obj_t *s_lbl_batt;
static lv_obj_t *s_bar_tps;
static lv_obj_t *s_lbl_tps;
static lv_obj_t *s_lbl_status;
static lv_obj_t *s_dot_status;

static void build_ui(lv_display_t *disp)
{
    lvgl_port_lock(0);

    lv_obj_t *scr = lv_display_get_screen_active(disp);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x0E0E0E), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);

    /* Outer round RPM arc */
    s_arc_rpm = lv_arc_create(scr);
    lv_obj_set_size(s_arc_rpm, 420, 420);
    lv_arc_set_rotation(s_arc_rpm, 135);
    lv_arc_set_bg_angles(s_arc_rpm, 0, 270);
    lv_arc_set_range(s_arc_rpm, 0, RPM_MAX);
    lv_arc_set_value(s_arc_rpm, 0);
    lv_obj_remove_style(s_arc_rpm, NULL, LV_PART_KNOB);
    lv_obj_set_flag(s_arc_rpm, LV_OBJ_FLAG_CLICKABLE, false);
    lv_obj_center(s_arc_rpm);

    lv_obj_set_style_arc_width(s_arc_rpm, 22, LV_PART_MAIN);
    lv_obj_set_style_arc_color(s_arc_rpm, lv_color_hex(0x262626), LV_PART_MAIN);
    lv_obj_set_style_arc_width(s_arc_rpm, 22, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(s_arc_rpm, lv_color_hex(0x4CD964), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(s_arc_rpm, true, LV_PART_INDICATOR);

    /* Status dot + label (top center) */
    s_dot_status = lv_obj_create(scr);
    lv_obj_set_size(s_dot_status, 16, 16);
    lv_obj_set_style_radius(s_dot_status, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(s_dot_status, 0, 0);
    lv_obj_set_style_bg_color(s_dot_status, lv_color_hex(0xFF9500), 0);
    lv_obj_align(s_dot_status, LV_ALIGN_TOP_MID, -78, 76);

    s_lbl_status = lv_label_create(scr);
    lv_label_set_text(s_lbl_status, "Connecting...");
    lv_obj_set_style_text_color(s_lbl_status, lv_color_hex(0xAAAAAA), 0);
    lv_obj_set_style_text_font(s_lbl_status, &lv_font_montserrat_20, 0);
    lv_obj_align_to(s_lbl_status, s_dot_status, LV_ALIGN_OUT_RIGHT_MID, 10, 0);

    /* Big RPM value */
    s_lbl_rpm = lv_label_create(scr);
    lv_label_set_text(s_lbl_rpm, "0");
    lv_obj_set_style_text_color(s_lbl_rpm, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(s_lbl_rpm, &lv_font_montserrat_48, 0);
    lv_obj_align(s_lbl_rpm, LV_ALIGN_CENTER, 0, -28);

    lv_obj_t *lbl_unit = lv_label_create(scr);
    lv_label_set_text(lbl_unit, "RPM");
    lv_obj_set_style_text_color(lbl_unit, lv_color_hex(0x888888), 0);
    lv_obj_set_style_text_font(lbl_unit, &lv_font_montserrat_20, 0);
    lv_obj_align_to(lbl_unit, s_lbl_rpm, LV_ALIGN_OUT_BOTTOM_MID, 0, 2);

    /* Coolant & Battery row */
    s_lbl_coolant = lv_label_create(scr);
    lv_label_set_text(s_lbl_coolant, "-- C");
    lv_obj_set_style_text_color(s_lbl_coolant, lv_color_hex(0x4CD964), 0);
    lv_obj_set_style_text_font(s_lbl_coolant, &lv_font_montserrat_28, 0);
    lv_obj_align(s_lbl_coolant, LV_ALIGN_CENTER, -96, 68);

    s_lbl_batt = lv_label_create(scr);
    lv_label_set_text(s_lbl_batt, "--.- V");
    lv_obj_set_style_text_color(s_lbl_batt, lv_color_hex(0xFF9F0A), 0);
    lv_obj_set_style_text_font(s_lbl_batt, &lv_font_montserrat_28, 0);
    lv_obj_align(s_lbl_batt, LV_ALIGN_CENTER, 96, 68);

    /* TPS bar (bottom) */
    s_lbl_tps = lv_label_create(scr);
    lv_label_set_text(s_lbl_tps, "TPS 0%");
    lv_obj_set_style_text_color(s_lbl_tps, lv_color_hex(0xAAAAAA), 0);
    lv_obj_set_style_text_font(s_lbl_tps, &lv_font_montserrat_20, 0);
    lv_obj_align(s_lbl_tps, LV_ALIGN_BOTTOM_MID, 0, -104);

    s_bar_tps = lv_bar_create(scr);
    lv_obj_set_size(s_bar_tps, 220, 18);
    lv_bar_set_range(s_bar_tps, 0, 100);
    lv_bar_set_value(s_bar_tps, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(s_bar_tps, lv_color_hex(0x262626), LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_bar_tps, lv_color_hex(0x0A84FF), LV_PART_INDICATOR);
    lv_obj_align(s_bar_tps, LV_ALIGN_BOTTOM_MID, 0, -74);

    lvgl_port_unlock();
}

static void co5300_rounder_cb(lv_event_t *e)
{
    lv_area_t *area = lv_event_get_param(e);
    if (!area) return;
    /* CO5300 QSPI panels require even start/end coordinates */
    area->x1 = (area->x1 >> 1) << 1;
    area->y1 = (area->y1 >> 1) << 1;
    area->x2 = ((area->x2 >> 1) << 1) + 1;
    area->y2 = ((area->y2 >> 1) << 1) + 1;
    if (area->x2 >= LCD_H_RES) area->x2 = LCD_H_RES - 1;
    if (area->y2 >= LCD_V_RES) area->y2 = LCD_V_RES - 1;
}

esp_err_t display_init(void)
{
    ESP_LOGI(TAG, "Initializing QSPI bus for CO5300...");
    const spi_bus_config_t buscfg = CO5300_PANEL_BUS_QSPI_CONFIG(
        PIN_LCD_PCLK, PIN_LCD_DATA0, PIN_LCD_DATA1, PIN_LCD_DATA2, PIN_LCD_DATA3,
        LCD_H_RES * 80 * sizeof(uint16_t)
    );
    ESP_ERROR_CHECK(spi_bus_initialize(LCD_HOST, &buscfg, SPI_DMA_CH_AUTO));

    esp_lcd_panel_io_handle_t io_handle = NULL;
    const esp_lcd_panel_io_spi_config_t io_config =
        CO5300_PANEL_IO_QSPI_CONFIG(PIN_LCD_CS, NULL, NULL);
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_HOST,
                                             &io_config, &io_handle));

    esp_lcd_panel_handle_t panel_handle = NULL;
    co5300_vendor_config_t vendor_config = {
        .flags = {
            .use_qspi_interface = 1,
        },
    };
    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = PIN_LCD_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
        .vendor_config = &vendor_config,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_co5300(io_handle, &panel_config, &panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_handle, true));
    ESP_ERROR_CHECK(esp_lcd_panel_set_gap(panel_handle, 6, 0));

    /* Clear stale CO5300 GRAM in stripes before LVGL attaches */
    const int chunk_rows = 32;
    size_t chunk_pixels = (size_t)LCD_H_RES * chunk_rows;
    uint16_t *blank = heap_caps_calloc(chunk_pixels, sizeof(uint16_t),
                                       MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (blank) {
        for (int y = 0; y < LCD_V_RES; y += chunk_rows) {
            int h = ((y + chunk_rows) <= LCD_V_RES) ? chunk_rows : (LCD_V_RES - y);
            esp_lcd_panel_draw_bitmap(panel_handle, 0, y, LCD_H_RES, y + h, blank);
        }
        heap_caps_free(blank);
    }

    const lvgl_port_cfg_t lvgl_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    ESP_ERROR_CHECK(lvgl_port_init(&lvgl_cfg));

    const lvgl_port_display_cfg_t disp_cfg = {
        .io_handle = io_handle,
        .panel_handle = panel_handle,
        .buffer_size = LCD_H_RES * 40,
        .double_buffer = true,
        .hres = LCD_H_RES,
        .vres = LCD_V_RES,
        .monochrome = false,
        .color_format = LV_COLOR_FORMAT_RGB565,
        .flags = {
            .buff_spiram = true,
            .swap_bytes = true,
        },
    };



    lv_display_t *disp = lvgl_port_add_disp(&disp_cfg);
    if (!disp) {
        return ESP_FAIL;
    }
    lv_display_add_event_cb(disp, co5300_rounder_cb, LV_EVENT_INVALIDATE_AREA, NULL);

    build_ui(disp);
    ESP_LOGI(TAG, "AMOLED UI ready");
    return ESP_OK;
}

void display_update(const engine_metrics_t *m, bool stale, bool connected)
{
    if (!lvgl_port_lock(50)) {
        return;
    }

    if (!connected) {
        lv_obj_set_style_bg_color(s_dot_status, lv_color_hex(0xFF3B30), 0);
        lv_label_set_text(s_lbl_status, "Disconnected");
    } else if (stale) {
        lv_obj_set_style_bg_color(s_dot_status, lv_color_hex(0xFF9500), 0);
        lv_label_set_text(s_lbl_status, "Stale (>1s)");
    } else {
        lv_obj_set_style_bg_color(s_dot_status, lv_color_hex(0x4CD964), 0);
        lv_label_set_text(s_lbl_status, "Live");
    }

    if (m) {
        lv_arc_set_value(s_arc_rpm, m->rpm > RPM_MAX ? RPM_MAX : m->rpm);

        /* Color shift: green -> amber -> red */
        uint32_t color = (m->rpm >= 4800) ? 0xFF3B30 :
                         (m->rpm >= 3600) ? 0xFF9F0A : 0x4CD964;
        lv_obj_set_style_arc_color(s_arc_rpm, lv_color_hex(color), LV_PART_INDICATOR);

        char buf[32];
        snprintf(buf, sizeof(buf), "%u", m->rpm);
        lv_label_set_text(s_lbl_rpm, buf);

        snprintf(buf, sizeof(buf), "%d C", m->coolant_c);
        lv_label_set_text(s_lbl_coolant, buf);

        snprintf(buf, sizeof(buf), "%.1f V", m->volt_x10 / 10.0f);
        lv_label_set_text(s_lbl_batt, buf);

        snprintf(buf, sizeof(buf), "TPS %u%%", m->tps);
        lv_label_set_text(s_lbl_tps, buf);
        lv_bar_set_value(s_bar_tps, m->tps > 100 ? 100 : m->tps, LV_ANIM_OFF);
    }

    lvgl_port_unlock();
}