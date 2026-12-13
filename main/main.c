#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <math.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "backlight.h"
#include "can_receiver.h"
#include "can_config.h"
#include "display_config.h"
#include "gauge_renderer.h"
#include "ms3_decoder.h"
#include "newhaven_display.h"
#include "newhaven_display_diagnostics.h"

static const char *TAG = "main";

#if defined(GAUGE_TYPE_RPM)
extern const uint8_t gauge_face_start[] asm("_binary_engine_rpm_rgb565_start");
extern const uint8_t gauge_face_end[] asm("_binary_engine_rpm_rgb565_end");
#define GAUGE_SIGNAL_NAME "engine RPM"
#define GAUGE_WARNING_COLOR 0xFFFF00
#else
extern const uint8_t gauge_face_start[] asm("_binary_oil_pressure_rgb565_start");
extern const uint8_t gauge_face_end[] asm("_binary_oil_pressure_rgb565_end");
#define GAUGE_SIGNAL_NAME "oil pressure"
#define GAUGE_WARNING_COLOR 0xFFC107
#endif
extern const uint8_t needle_rgba8888_start[] asm("_binary_needle_rgba8888_start");
extern const uint8_t needle_rgba8888_end[] asm("_binary_needle_rgba8888_end");

#define GAUGE_PROCESS_RATE_HZ 30
#define GAUGE_SWEEP_DURATION_MS 1500
#define GAUGE_CYCLE_DURATION_MS (GAUGE_SWEEP_DURATION_MS * 2)
#define GAUGE_ZERO_HOLD_MS 750
#define GAUGE_LOG_INTERVAL_MS 1000
#define GAUGE_DEMO_WIDGETS_ENABLED 0
#define GAUGE_OIL_PRESSURE_LOW_PSI 10.0f
#define GAUGE_OIL_PRESSURE_CRITICAL_PSI 5.0f
#define GAUGE_RPM_WARNING 5000.0f
#define GAUGE_RPM_CRITICAL 5500.0f
#define GAUGE_WARNING_BLINK_MS 500
#define GAUGE_OIL_PRESSURE_READOUT_LEFT_X 400
#define GAUGE_OIL_PRESSURE_READOUT_GAP 4

typedef enum {
    WARNING_CLEAR,
    WARNING_STALE,
    WARNING_ACTIVE,
    WARNING_CRITICAL,
} warning_state_t;

typedef struct {
    float value;
    int64_t updated_us;
    bool valid;
} gauge_sample_t;

static portMUX_TYPE gauge_sample_lock = portMUX_INITIALIZER_UNLOCKED;
static gauge_sample_t gauge_sample;
static gauge_warning_indicator_t *gauge_warning;
#if !defined(GAUGE_TYPE_RPM)
static gauge_text_t *oil_pressure_readout;
static gauge_text_t *oil_pressure_units;

static void init_oil_pressure_widgets(void)
{
    int32_t max_value_width;
    int32_t stale_value_width;
    ESP_ERROR_CHECK(gauge_text_measure_width(&lv_font_montserrat_16, "150",
                                             &max_value_width));
    ESP_ERROR_CHECK(gauge_text_measure_width(&lv_font_montserrat_16, "--",
                                             &stale_value_width));
    if (stale_value_width > max_value_width) {
        max_value_width = stale_value_width;
    }

    const gauge_text_config_t readout_config = {
        .x = GAUGE_OIL_PRESSURE_READOUT_LEFT_X,
        .y = 24,
        .width = max_value_width,
        .align = LV_ALIGN_TOP_LEFT,
        .text_align = LV_TEXT_ALIGN_LEFT,
        .color = lv_color_hex(0xFFFFFF),
        .font = &lv_font_montserrat_16,
        .units = NULL,
        .visible = true,
    };
    ESP_ERROR_CHECK(gauge_text_create(&readout_config, &oil_pressure_readout));
    ESP_ERROR_CHECK(gauge_text_set_text(oil_pressure_readout, "--"));

    const gauge_text_config_t units_config = {
        .x = GAUGE_OIL_PRESSURE_READOUT_LEFT_X + max_value_width +
             GAUGE_OIL_PRESSURE_READOUT_GAP,
        .y = 24,
        .align = LV_ALIGN_TOP_LEFT,
        .text_align = LV_TEXT_ALIGN_LEFT,
        .color = lv_color_hex(0xFFFFFF),
        .font = &lv_font_montserrat_16,
        .visible = true,
    };
    ESP_ERROR_CHECK(gauge_text_create(&units_config, &oil_pressure_units));
    ESP_ERROR_CHECK(gauge_text_set_text(oil_pressure_units, "PSI"));
}

static void update_oil_pressure_widgets(const gauge_sample_t *sample, bool fresh,
                                         bool show_readout)
{
    static int64_t last_readout_sample_us;
    static bool readout_is_stale = true;

    if (show_readout && fresh && sample->updated_us != last_readout_sample_us) {
        ESP_ERROR_CHECK(gauge_text_set_integer(oil_pressure_readout,
                                               (int32_t)roundf(sample->value)));
        last_readout_sample_us = sample->updated_us;
        readout_is_stale = false;
    } else if (!fresh && !readout_is_stale) {
        ESP_ERROR_CHECK(gauge_text_set_text(oil_pressure_readout, "--"));
        readout_is_stale = true;
    }
}
#endif

static void init_gauge_warning(void)
{
    const gauge_warning_config_t warning_config = {
        .x = 0,
        .y = -90,
        .align = LV_ALIGN_CENTER,
        .size = 30,
        .blink_interval_ms = GAUGE_WARNING_BLINK_MS,
        .warning_color = lv_color_hex(GAUGE_WARNING_COLOR),
        .critical_color = lv_color_hex(0xF44336),
        .visible = false,
        .blink = false,
    };
    ESP_ERROR_CHECK(gauge_warning_indicator_create(&warning_config,
                                                   &gauge_warning));
}

static void update_gauge_warning(const gauge_sample_t *sample, bool fresh)
{
    static warning_state_t previous_warning;
    static bool warning_initialized;

    warning_state_t warning;
    if (!fresh) {
        warning = WARNING_STALE;
#if defined(GAUGE_TYPE_RPM)
    } else if (sample->value >= GAUGE_RPM_CRITICAL) {
        warning = WARNING_CRITICAL;
    } else if (sample->value >= GAUGE_RPM_WARNING) {
        warning = WARNING_ACTIVE;
#else
    } else if (sample->value < GAUGE_OIL_PRESSURE_CRITICAL_PSI) {
        warning = WARNING_CRITICAL;
    } else if (sample->value < GAUGE_OIL_PRESSURE_LOW_PSI) {
        warning = WARNING_ACTIVE;
#endif
    } else {
        warning = WARNING_CLEAR;
    }
    if (warning_initialized && warning == previous_warning) {
        return;
    }

    switch (warning) {
    case WARNING_STALE:
        ESP_ERROR_CHECK(gauge_warning_indicator_set_colors(
            gauge_warning, lv_color_hex(0xF44336), lv_color_hex(0xF44336)));
        ESP_ERROR_CHECK(gauge_warning_indicator_set_blink(
            gauge_warning, true, GAUGE_WARNING_BLINK_MS));
        ESP_ERROR_CHECK(gauge_warning_indicator_set_state(
            gauge_warning, GAUGE_WARNING_ACTIVE));
        ESP_ERROR_CHECK(gauge_warning_indicator_set_visible(gauge_warning, true));
        break;
    case WARNING_ACTIVE:
        ESP_ERROR_CHECK(gauge_warning_indicator_set_colors(
            gauge_warning, lv_color_hex(GAUGE_WARNING_COLOR), lv_color_hex(0xF44336)));
        ESP_ERROR_CHECK(gauge_warning_indicator_set_blink(gauge_warning, false, 0));
        ESP_ERROR_CHECK(gauge_warning_indicator_set_state(
            gauge_warning, GAUGE_WARNING_ACTIVE));
        ESP_ERROR_CHECK(gauge_warning_indicator_set_visible(gauge_warning, true));
        break;
    case WARNING_CRITICAL:
        ESP_ERROR_CHECK(gauge_warning_indicator_set_colors(
            gauge_warning, lv_color_hex(GAUGE_WARNING_COLOR), lv_color_hex(0xF44336)));
        ESP_ERROR_CHECK(gauge_warning_indicator_set_blink(gauge_warning, false, 0));
        ESP_ERROR_CHECK(gauge_warning_indicator_set_state(
            gauge_warning, GAUGE_WARNING_CRITICAL));
        ESP_ERROR_CHECK(gauge_warning_indicator_set_visible(gauge_warning, true));
        break;
    case WARNING_CLEAR:
        ESP_ERROR_CHECK(gauge_warning_indicator_set_blink(gauge_warning, false, 0));
        ESP_ERROR_CHECK(gauge_warning_indicator_set_state(
            gauge_warning, GAUGE_WARNING_CLEAR));
        ESP_ERROR_CHECK(gauge_warning_indicator_set_visible(gauge_warning, false));
        break;
    }

    previous_warning = warning;
    warning_initialized = true;
}

#if GAUGE_DEMO_WIDGETS_ENABLED && !defined(GAUGE_TYPE_RPM)
static gauge_text_t *demo_pressure_readout;
static gauge_warning_indicator_t *demo_warning_indicator;

static void set_demo_warning_active(bool active)
{
    ESP_ERROR_CHECK(gauge_warning_indicator_set_state(
        demo_warning_indicator, active ? GAUGE_WARNING_ACTIVE : GAUGE_WARNING_CLEAR));
    ESP_ERROR_CHECK(gauge_warning_indicator_set_visible(demo_warning_indicator, active));
}

static void init_demo_widgets(void)
{
    const gauge_text_config_t readout_config = {
        .x = 0,
        .y = 120,
        .width = 180,
        .align = LV_ALIGN_CENTER,
        .text_align = LV_TEXT_ALIGN_CENTER,
        .color = lv_color_hex(0xFFFFFF),
        .font = LV_FONT_DEFAULT,
        .units = "PSI",
        .visible = false,
    };
    ESP_ERROR_CHECK(gauge_text_create(&readout_config, &demo_pressure_readout));
    ESP_ERROR_CHECK(gauge_text_set_float(demo_pressure_readout, 0.0f, 1));

    const gauge_warning_config_t warning_config = {
        .x = 0,
        .y = -80,
        .align = LV_ALIGN_CENTER,
        .size = 18,
        .blink_interval_ms = 500,
        .warning_color = lv_color_hex(0xFFC107),
        .critical_color = lv_color_hex(0xF44336),
        .visible = false,
        .blink = false,
    };
    ESP_ERROR_CHECK(gauge_warning_indicator_create(&warning_config,
                                                   &demo_warning_indicator));
    set_demo_warning_active(false);
}
#endif

static void handle_can_frame(const can_rx_frame_t *frame, void *context)
{
    (void)context;
#if defined(GAUGE_TYPE_RPM)
    uint16_t rpm;
    if (!ms3_decode_engine_rpm(frame, &rpm)) {
        return;
    }
    const float value = (float)rpm;
#else
    float pressure_psi;
    if (!ms3_decode_oil_pressure(frame, &pressure_psi)) {
        return;
    }
    const float value = pressure_psi;
#endif

    const gauge_sample_t sample = {
        .value = value,
        .updated_us = esp_timer_get_time(),
        .valid = true,
    };
    taskENTER_CRITICAL(&gauge_sample_lock);
    gauge_sample = sample;
    taskEXIT_CRITICAL(&gauge_sample_lock);
}

#if NEWHAVEN_DISPLAY_DIAGNOSTICS && \
    ((NEWHAVEN_DISPLAY_HARDWARE_PATTERN_MS > 1000) || (NEWHAVEN_DISPLAY_STARTUP_COLOR_TEST_MS > 0))
static void log_refresh_progress(const char *stage, uint32_t before, TickType_t start)
{
    const uint32_t after = newhaven_display_startup_refresh_count();
    const unsigned int elapsed_ms =
        (unsigned int)((xTaskGetTickCount() - start) * portTICK_PERIOD_MS);
    ESP_LOGI(TAG, "Refresh callbacks during %s: %u -> %u, delta=%u over %u ms "
             "(host/DMA progress only; not proof of LCD reception)",
             stage, (unsigned int)before, (unsigned int)after,
             (unsigned int)(after - before), elapsed_ms);
}
#endif

#if NEWHAVEN_DISPLAY_STARTUP_COLOR_TEST_MS > 0
#if NEWHAVEN_DISPLAY_STARTUP_COLOR_TEST_MS <= 1000
#error "Startup color tests require more than 1000 ms per color for refresh sampling."
#endif

static void run_startup_color_tests(newhaven_display_t *display)
{
    static const struct {
        const char *name;
        uint32_t rgb;
    } colors[] = {
        {"black", 0x000000U},
        {"red",   0xFF0000U},
        {"green", 0x00FF00U},
        {"blue",  0x0000FFU},
        {"white", 0xFFFFFFU},
    };

    for (size_t i = 0; i < sizeof(colors) / sizeof(colors[0]); i++) {
        ESP_LOGI(TAG, "Showing %s for %d ms",
                 colors[i].name, NEWHAVEN_DISPLAY_STARTUP_COLOR_TEST_MS);
        for (int index = 0; index < NEWHAVEN_DISPLAY_FB_COUNT; index++) {
            void *framebuffer;
            ESP_ERROR_CHECK(newhaven_display_begin_frame(display, &framebuffer));
            ESP_ERROR_CHECK(newhaven_display_fill(display, colors[i].rgb));
            ESP_ERROR_CHECK(newhaven_display_flush_framebuffer(display));
        }

        const TickType_t color_start = xTaskGetTickCount();
#if NEWHAVEN_DISPLAY_DIAGNOSTICS
        const uint32_t refresh_before = newhaven_display_startup_refresh_count();
#endif
        TickType_t sample_time = color_start;
        vTaskDelayUntil(&sample_time, pdMS_TO_TICKS(200));
        vTaskDelayUntil(&sample_time, pdMS_TO_TICKS(800));
#if NEWHAVEN_DISPLAY_DIAGNOSTICS
        if (colors[i].rgb == 0xFF0000U) {
            log_refresh_progress("red framebuffer", refresh_before, color_start);
        }
#endif
#if NEWHAVEN_DISPLAY_DIAGNOSTICS
        if (colors[i].rgb == 0xFF0000U) {
            newhaven_display_log_host_snapshot("during red framebuffer test");
        }
#endif
        vTaskDelayUntil(&sample_time, pdMS_TO_TICKS(NEWHAVEN_DISPLAY_STARTUP_COLOR_TEST_MS - 1000));
    }
    ESP_LOGI(TAG, "Startup color tests complete; resuming gauge display");
}
#endif

void app_main(void)
{
    ESP_ERROR_CHECK(backlight_init());
    ESP_LOGI(TAG, "Starting Newhaven %s bring-up", NEWHAVEN_DISPLAY_MODEL);

    newhaven_display_t display;
    ESP_ERROR_CHECK(newhaven_display_init(&display));
#if NEWHAVEN_DISPLAY_HARDWARE_PATTERN_MS > 0 || NEWHAVEN_DISPLAY_STARTUP_COLOR_TEST_MS > 0
    /* Keep opt-in visual diagnostics visible before the gauge is created. */
    ESP_ERROR_CHECK(backlight_set_brightness(NEWHAVEN_BACKLIGHT_DEFAULT_PERCENT));
    bool startup_backlight_started = true;
#else
    bool startup_backlight_started = false;
#endif

#if NEWHAVEN_DISPLAY_HARDWARE_PATTERN_MS > 0
    ESP_LOGI(TAG, "Showing DSI HOST hardware color bars for %d ms (bypasses framebuffers)",
             NEWHAVEN_DISPLAY_HARDWARE_PATTERN_MS);
    ESP_ERROR_CHECK(esp_lcd_dpi_panel_set_pattern(display.dpi_panel, MIPI_DSI_PATTERN_BAR_VERTICAL));
#if NEWHAVEN_DISPLAY_DIAGNOSTICS && NEWHAVEN_DISPLAY_HARDWARE_PATTERN_MS > 1000
    const TickType_t pattern_start = xTaskGetTickCount();
    const uint32_t pattern_refresh_before = newhaven_display_startup_refresh_count();
    TickType_t pattern_sample_time = pattern_start;
    vTaskDelayUntil(&pattern_sample_time, pdMS_TO_TICKS(1000));
    log_refresh_progress("host hardware color bars", pattern_refresh_before, pattern_start);
    newhaven_display_log_host_snapshot("during host hardware color bars");
    ESP_LOGI(TAG, "Host pattern bypasses DPI bridge; pre-v3 DMA refresh callbacks can stop or slow");
    vTaskDelayUntil(&pattern_sample_time, pdMS_TO_TICKS(NEWHAVEN_DISPLAY_HARDWARE_PATTERN_MS - 1000));
#else
    vTaskDelay(pdMS_TO_TICKS(NEWHAVEN_DISPLAY_HARDWARE_PATTERN_MS));
#endif
    ESP_ERROR_CHECK(esp_lcd_dpi_panel_set_pattern(display.dpi_panel, MIPI_DSI_PATTERN_NONE));
    ESP_LOGI(TAG, "DSI HOST hardware color bars disabled; returning to framebuffer output");
#endif

#if NEWHAVEN_DISPLAY_STARTUP_COLOR_TEST_MS > 0
    run_startup_color_tests(&display);
#endif

    const size_t gauge_face_size = gauge_face_end - gauge_face_start;
    const size_t needle_size = needle_rgba8888_end - needle_rgba8888_start;
    ESP_ERROR_CHECK(gauge_renderer_init(display.dpi_panel,
                                        gauge_face_start,
                                        gauge_face_size,
                                        needle_rgba8888_start,
                                        needle_size));
    init_gauge_warning();
#if !defined(GAUGE_TYPE_RPM)
    init_oil_pressure_widgets();
#endif
#if GAUGE_DEMO_WIDGETS_ENABLED && !defined(GAUGE_TYPE_RPM)
    init_demo_widgets();
#endif
    const esp_err_t can_err = can_receiver_start(handle_can_frame, NULL);
    if (can_err != ESP_OK) {
        ESP_LOGW(TAG, "CAN unavailable (%s); startup sweep will finish at zero",
                 esp_err_to_name(can_err));
    }
#if defined(GAUGE_TYPE_RPM)
    ESP_LOGI(TAG, "Engine RPM: STD ID=0x%03X bytes 2-3, unsigned big-endian; timeout=%u ms",
             CAN_MS_DASH_ENGINE_ID, CAN_OIL_PRESSURE_TIMEOUT_MS);
    ESP_LOGI(TAG, "RPM warnings: blink while awaiting first sample or after %u ms stale; "
             "yellow at %.0f RPM, red at %.0f RPM",
             CAN_OIL_PRESSURE_TIMEOUT_MS,
             (double)GAUGE_RPM_WARNING,
             (double)GAUGE_RPM_CRITICAL);
#else
    ESP_LOGI(TAG, "Oil pressure: STD ID=0x%03X generic sensor 1, signed big-endian PSI x10; timeout=%u ms",
             CAN_MS_DASH_SENSOR_ID, CAN_OIL_PRESSURE_TIMEOUT_MS);
    ESP_LOGI(TAG, "Oil warnings: blink while awaiting first sample or after %u ms stale; "
             "low below %.1f PSI, critical below %.1f PSI",
             CAN_OIL_PRESSURE_TIMEOUT_MS,
             (double)GAUGE_OIL_PRESSURE_LOW_PSI,
             (double)GAUGE_OIL_PRESSURE_CRITICAL_PSI);
#endif
    ESP_LOGI(TAG, "Starting LVGL double-buffered CAN %s gauge", GAUGE_SIGNAL_NAME);

    const TickType_t frame_period = pdMS_TO_TICKS(1000 / GAUGE_PROCESS_RATE_HZ);
    TickType_t last_wake_time = xTaskGetTickCount();
    const TickType_t animation_start_time = last_wake_time;
    uint32_t last_log_time_ms = 0;
    bool startup_sweep_completed = false;
    bool startup_hold_completed = false;
    uint32_t zero_hold_start_ms = 0;
    bool gauge_live = false;
    bool gauge_stale = false;
    bool waiting_logged = false;

    while (true) {
        if (!startup_backlight_started && gauge_renderer_first_frame_submitted()) {
            ESP_ERROR_CHECK(backlight_fade_to(NEWHAVEN_BACKLIGHT_DEFAULT_PERCENT,
                                               NEWHAVEN_BACKLIGHT_STARTUP_FADE_MS));
            startup_backlight_started = true;
        }
        const uint32_t elapsed_time_ms =
            (uint32_t)((xTaskGetTickCount() - animation_start_time) * portTICK_PERIOD_MS);
        taskENTER_CRITICAL(&gauge_sample_lock);
        const gauge_sample_t sample = gauge_sample;
        taskEXIT_CRITICAL(&gauge_sample_lock);
        const bool fresh = sample.valid &&
            esp_timer_get_time() - sample.updated_us <
                (int64_t)CAN_OIL_PRESSURE_TIMEOUT_MS * 1000;
        if (elapsed_time_ms < GAUGE_CYCLE_DURATION_MS) {
            const float cycle_fraction = (float)(elapsed_time_ms <= GAUGE_SWEEP_DURATION_MS ?
                                                     elapsed_time_ms :
                                                     GAUGE_CYCLE_DURATION_MS - elapsed_time_ms) /
                                         (float)GAUGE_SWEEP_DURATION_MS;
            gauge_renderer_set_value_immediately(cycle_fraction * GAUGE_RENDERER_MAX_VALUE);
        } else if (!startup_sweep_completed) {
            gauge_renderer_set_value_immediately(GAUGE_RENDERER_MIN_VALUE);
            startup_sweep_completed = true;
            zero_hold_start_ms = elapsed_time_ms;
            ESP_LOGI(TAG, "Startup sweep complete; holding zero for %u ms", GAUGE_ZERO_HOLD_MS);
        } else if (!startup_hold_completed) {
            gauge_renderer_set_value_immediately(GAUGE_RENDERER_MIN_VALUE);
            if (elapsed_time_ms - zero_hold_start_ms >= GAUGE_ZERO_HOLD_MS) {
                startup_hold_completed = true;
                ESP_LOGI(TAG, "Startup zero hold complete; following CAN %s", GAUGE_SIGNAL_NAME);
            }
        } else if (fresh) {
            if (!gauge_live) {
                ESP_LOGI(TAG, "CAN %s live: %.1f", GAUGE_SIGNAL_NAME, sample.value);
            }
            gauge_live = true;
            gauge_stale = false;
            gauge_renderer_set_value(sample.value);
#if GAUGE_DEMO_WIDGETS_ENABLED && !defined(GAUGE_TYPE_RPM)
            ESP_ERROR_CHECK(gauge_text_set_float(demo_pressure_readout,
                                                 sample.value,
                                                 1));
#endif
        } else if (sample.valid) {
            if (!gauge_stale) {
                ESP_LOGW(TAG, "CAN %s stale (no valid message for %u ms); targeting zero",
                         GAUGE_SIGNAL_NAME, CAN_OIL_PRESSURE_TIMEOUT_MS);
            }
            gauge_live = false;
            gauge_stale = true;
            gauge_renderer_set_value(GAUGE_RENDERER_MIN_VALUE);
        }
#if !defined(GAUGE_TYPE_RPM)
        update_oil_pressure_widgets(&sample, fresh, startup_hold_completed);
#endif
        update_gauge_warning(&sample, fresh);
        if (!sample.valid && startup_hold_completed && !waiting_logged) {
            ESP_LOGW(TAG, "Waiting for CAN %s; needle at zero", GAUGE_SIGNAL_NAME);
            waiting_logged = true;
        }

        if (elapsed_time_ms - last_log_time_ms >= GAUGE_LOG_INTERVAL_MS) {
            gauge_state_t gauge_state;
            ESP_ERROR_CHECK(gauge_renderer_get_state(&gauge_state));
            ESP_LOGI(TAG, "Gauge target %.2f, displayed %.2f, angle %.1f degrees",
                     gauge_state.target_value,
                     gauge_state.displayed_value,
                     gauge_value_to_angle(gauge_state.displayed_value));
            last_log_time_ms = elapsed_time_ms;
        }

        vTaskDelayUntil(&last_wake_time, frame_period);
    }
}
