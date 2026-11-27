#include <stdio.h>
#include <inttypes.h>

#include "connection.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "lvgl.h"
#include "lv_control_grid.h"
#include "display_driver.h"

#define ALIGN_UP(num, align)    (((num) + ((align) - 1)) & ~((align) - 1))
#define ALIGN_DOWN(num, align)  ((num) & ~((align) - 1))
#define LVGL_TAG                "lvgl"

static LVControlGrid *control_grid = nullptr;

static esp_err_t lvgl_init() {
    ESP_LOGI(LVGL_TAG, "Initialize LVGL port");
    constexpr lvgl_port_cfg_t lvgl_cfg = {
        .task_priority = LVGL_TASK_PRIORITY,
        .task_stack = LVGL_TASK_STACK_SIZE,
        .task_affinity = -1,
        .task_max_sleep_ms = LVGL_TASK_MAX_DELAY_MS,
        .task_stack_caps = MALLOC_CAP_SPIRAM,
        .timer_period_ms = LVGL_TICK_PERIOD_MS
    };
    ESP_ERROR_CHECK(lvgl_port_init(&lvgl_cfg));

    ESP_LOGI(LVGL_TAG, "Add MIPI DSI display");
    const lvgl_port_display_cfg_t display_cfg = {
        .io_handle = display_get_mipi_dpi_io(),
        .panel_handle = display_get_panel_handle(),
        .control_handle = nullptr,
        .buffer_size = LCD_H_RES * LCD_V_RES,
        .double_buffer = true,
        .trans_size = 0,
        .hres = LCD_H_RES,
        .vres = LCD_V_RES,
        .monochrome = false,
        .rotation = {
            .swap_xy = false,
            .mirror_x = false,
            .mirror_y = false,
        },
        .rounder_cb = nullptr,
        .color_format = LV_COLOR_FORMAT_RGB565,
        .flags = {
            .buff_dma = true,
            .buff_spiram = true,
            .sw_rotate = true,
            .swap_bytes = false,
            .full_refresh = false,
            .direct_mode = false,
        },
    };
    constexpr lvgl_port_display_dsi_cfg_t display_dsi_cfg = {
        //.flags.avoid_tearing = true   doesn't work for some reason. Me not know
    };
    lv_disp_t *display = lvgl_port_add_disp_dsi(&display_cfg, &display_dsi_cfg);
    lv_display_set_rotation(display, LV_DISPLAY_ROTATION_270);

    ESP_LOGI(LVGL_TAG, "Add touch");
    const lvgl_port_touch_cfg_t touch_cfg = {
        .disp = display,
        .handle = touch_get_tp_handle(),
        .scale = {.x = 1, .y = 1},
    };
    lvgl_port_add_touch(&touch_cfg);

    ESP_LOGI(LVGL_TAG, "Acquire lvgl port lock");
    if (lvgl_port_lock(0)) {
        ESP_LOGI(LVGL_TAG, "Add LVGL widgets");
        control_grid = new LVControlGrid(lv_screen_active(), 3, 5, 5, 5, 5, true);
        lvgl_port_unlock();
    }
    return ESP_OK;
}

extern "C" void app_main() {
    // Initialize display and LVGL
    ESP_ERROR_CHECK(display_brightness_init());
    ESP_ERROR_CHECK(display_backlight_on());
    ESP_ERROR_CHECK(display_init());
    ESP_ERROR_CHECK(touch_init());
    ESP_ERROR_CHECK(lvgl_init());
    // Initialize TinyUSB (route console output to high speed usb)
    ESP_ERROR_CHECK((new PanelConnection(*control_grid))->tinyusbInit());
}
