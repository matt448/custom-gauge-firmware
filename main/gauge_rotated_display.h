#pragma once

#include "esp_lcd_panel_ops.h"
#include "lvgl.h"

/* Both operations require the LVGL port lock. */
lv_display_t *gauge_rotated_display_add(esp_lcd_panel_handle_t panel,
                                       lv_display_rotation_t rotation,
                                       lv_color_format_t color_format);
void gauge_rotated_display_remove(lv_display_t *display);
