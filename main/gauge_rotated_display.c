#include "driver/ppa.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_lcd_mipi_dsi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "display_config.h"
#include "gauge_rotated_display.h"

static const char *TAG = "gauge_rotation";
static esp_lcd_panel_handle_t s_panel;
static void *s_framebuffers[2];
static void *s_render_buffer;
static SemaphoreHandle_t s_refresh;
static unsigned int s_next_framebuffer;
static ppa_client_handle_t s_ppa;
static uint32_t s_buffer_size;
static ppa_srm_color_mode_t s_color_mode;
static ppa_srm_rotation_angle_t s_rotation;
static uint32_t s_refresh_count;
static uint32_t s_submission_refresh;

_Static_assert(__atomic_always_lock_free(sizeof(s_refresh_count), 0),
               "Refresh counter must use lock-free ISR-safe atomics");

static bool IRAM_ATTR refresh_done(esp_lcd_panel_handle_t panel,
                                   esp_lcd_dpi_panel_event_data_t *event_data,
                                   void *context)
{
    (void)panel;
    (void)event_data;
    (void)context;
    __atomic_fetch_add(&s_refresh_count, 1, __ATOMIC_RELAXED);
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(s_refresh, &woken);
    return woken == pdTRUE;
}

static esp_err_t wait_for_scanout(void)
{
    /*
     * The pre-v3 DMA callback can race the submitted framebuffer index.
     * Wait for two boundaries since submission, including any elapsed while
     * LVGL rendered the next frame, before reusing the old scanout buffer.
     */
    while ((uint32_t)(__atomic_load_n(&s_refresh_count, __ATOMIC_RELAXED) -
                       s_submission_refresh) < 2) {
        if (xSemaphoreTake(s_refresh, pdMS_TO_TICKS(1000)) != pdTRUE) {
            ESP_LOGE(TAG, "Timed out waiting for DSI refresh");
            return ESP_ERR_TIMEOUT;
        }
    }
    return ESP_OK;
}

static void rotated_flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    (void)area;
    (void)pixels;
    if (!lv_display_flush_is_last(display)) {
        lv_display_flush_ready(display);
        return;
    }

    ESP_ERROR_CHECK(wait_for_scanout());
    void *destination = s_framebuffers[s_next_framebuffer];
    const ppa_srm_oper_config_t operation = {
        .in = {
            .buffer = s_render_buffer,
            .pic_w = NEWHAVEN_DISPLAY_H_RES,
            .pic_h = NEWHAVEN_DISPLAY_V_RES,
            .block_w = NEWHAVEN_DISPLAY_H_RES,
            .block_h = NEWHAVEN_DISPLAY_V_RES,
            .srm_cm = s_color_mode,
        },
        .out = {
            .buffer = destination,
            .buffer_size = s_buffer_size,
            .pic_w = NEWHAVEN_DISPLAY_H_RES,
            .pic_h = NEWHAVEN_DISPLAY_V_RES,
            .srm_cm = s_color_mode,
        },
        .rotation_angle = s_rotation,
        .scale_x = 1.0f,
        .scale_y = 1.0f,
        .mode = PPA_TRANS_MODE_BLOCKING,
    };
    ESP_ERROR_CHECK(ppa_do_scale_rotate_mirror(s_ppa, &operation));
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(s_panel, 0, 0,
                                              NEWHAVEN_DISPLAY_H_RES,
                                              NEWHAVEN_DISPLAY_V_RES, destination));
    s_submission_refresh = __atomic_load_n(&s_refresh_count, __ATOMIC_RELAXED);
    s_next_framebuffer ^= 1U;
    lv_display_flush_ready(display);
}

void gauge_rotated_display_remove(lv_display_t *display)
{
    if (display != NULL) {
        lv_display_delete(display);
    }
    if (s_panel != NULL) {
        const esp_lcd_dpi_panel_event_callbacks_t callbacks = {0};
        ESP_ERROR_CHECK(esp_lcd_dpi_panel_register_event_callbacks(s_panel, &callbacks, NULL));
        s_panel = NULL;
    }
    if (s_refresh != NULL) {
        vSemaphoreDelete(s_refresh);
        s_refresh = NULL;
    }
    if (s_ppa != NULL) {
        ESP_ERROR_CHECK(ppa_unregister_client(s_ppa));
        s_ppa = NULL;
    }
    heap_caps_free(s_render_buffer);
    s_render_buffer = NULL;
}

lv_display_t *gauge_rotated_display_add(esp_lcd_panel_handle_t panel,
                                       lv_display_rotation_t rotation,
                                       lv_color_format_t color_format)
{
    switch (rotation) {
    case LV_DISPLAY_ROTATION_90:
        s_rotation = PPA_SRM_ROTATION_ANGLE_90;
        break;
    case LV_DISPLAY_ROTATION_180:
        s_rotation = PPA_SRM_ROTATION_ANGLE_180;
        break;
    case LV_DISPLAY_ROTATION_270:
        s_rotation = PPA_SRM_ROTATION_ANGLE_270;
        break;
    default:
        ESP_LOGE(TAG, "Invalid rotated-display angle");
        return NULL;
    }
    if (color_format != LV_COLOR_FORMAT_RGB888 && color_format != LV_COLOR_FORMAT_RGB565) {
        ESP_LOGE(TAG, "Unsupported rotated-display color format");
        return NULL;
    }
    s_color_mode = color_format == LV_COLOR_FORMAT_RGB888 ?
                   PPA_SRM_COLOR_MODE_RGB888 : PPA_SRM_COLOR_MODE_RGB565;
    const uint32_t stride = lv_draw_buf_width_to_stride(NEWHAVEN_DISPLAY_H_RES, color_format);
    s_buffer_size = stride * NEWHAVEN_DISPLAY_V_RES;
    lv_display_t *display = NULL;
    esp_err_t err = esp_lcd_dpi_panel_get_frame_buffer(panel, 2,
                                                       &s_framebuffers[0], &s_framebuffers[1]);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Unable to get DSI framebuffers: %s", esp_err_to_name(err));
        return NULL;
    }
    const size_t alignment = CONFIG_LV_DRAW_BUF_ALIGN > CONFIG_CACHE_L2_CACHE_LINE_SIZE ?
                             CONFIG_LV_DRAW_BUF_ALIGN : CONFIG_CACHE_L2_CACHE_LINE_SIZE;
    s_render_buffer = heap_caps_aligned_alloc(alignment, s_buffer_size,
                                               MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    s_refresh = xSemaphoreCreateBinary();
    if (s_render_buffer == NULL || s_refresh == NULL) {
        ESP_LOGE(TAG, "Unable to allocate rotated-display resources");
        goto failed;
    }
    const ppa_client_config_t ppa_config = {
        .oper_type = PPA_OPERATION_SRM,
    };
    err = ppa_register_client(&ppa_config, &s_ppa);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Unable to register PPA rotation client: %s", esp_err_to_name(err));
        goto failed;
    }
    __atomic_store_n(&s_refresh_count, 0, __ATOMIC_RELAXED);
    const esp_lcd_dpi_panel_event_callbacks_t callbacks = {
        .on_refresh_done = refresh_done,
    };
    err = esp_lcd_dpi_panel_register_event_callbacks(panel, &callbacks, NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Unable to register DSI refresh callback: %s", esp_err_to_name(err));
        goto failed;
    }
    s_panel = panel;
    /* Establish a known scanout buffer, including after optional diagnostics. */
    err = esp_lcd_panel_draw_bitmap(panel, 0, 0,
                                     NEWHAVEN_DISPLAY_H_RES, NEWHAVEN_DISPLAY_V_RES,
                                     s_framebuffers[0]);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Unable to select initial DSI framebuffer: %s", esp_err_to_name(err));
        goto failed;
    }
    s_submission_refresh = __atomic_load_n(&s_refresh_count, __ATOMIC_RELAXED);
    if (wait_for_scanout() != ESP_OK) {
        goto failed;
    }
    s_next_framebuffer = 1;
    display = lv_display_create(NEWHAVEN_DISPLAY_H_RES, NEWHAVEN_DISPLAY_V_RES);
    if (display == NULL) {
        ESP_LOGE(TAG, "Unable to create the rotated LVGL display");
        goto failed;
    }
    lv_display_set_color_format(display, color_format);
    lv_display_set_buffers(display, s_render_buffer, NULL, s_buffer_size, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_rotation(display, rotation);
    lv_display_set_flush_cb(display, rotated_flush);
    return display;

failed:
    gauge_rotated_display_remove(display);
    return NULL;
}
