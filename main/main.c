#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "backlight.h"
#include "can_receiver.h"
#include "can_config.h"
#include "dip_switches.h"
#include "display_config.h"
#include "gauge_renderer.h"
#include "gauge_warning.h"
#include "ms3_decoder.h"
#include "newhaven_display.h"
#include "newhaven_display_diagnostics.h"

static const char *TAG = "main";

#if defined(GAUGE_TYPE_RPM)
extern const uint8_t gauge_face_start[] asm("_binary_engine_rpm_rgb565_start");
extern const uint8_t gauge_face_end[] asm("_binary_engine_rpm_rgb565_end");
#define GAUGE_SIGNAL_NAME "engine RPM"
#define GAUGE_WARNING_COLOR 0xFFFF00
#elif defined(GAUGE_TYPE_VOLTAGE)
extern const uint8_t gauge_face_start[] asm("_binary_voltage_rgb565_start");
extern const uint8_t gauge_face_end[] asm("_binary_voltage_rgb565_end");
#define GAUGE_SIGNAL_NAME "battery voltage"
#define GAUGE_WARNING_COLOR 0xFFFF00
#elif defined(GAUGE_TYPE_WATER_TEMP)
extern const uint8_t gauge_face_start[] asm("_binary_water_temp_rgb565_start");
extern const uint8_t gauge_face_end[] asm("_binary_water_temp_rgb565_end");
#define GAUGE_SIGNAL_NAME "coolant temperature"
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
#define GAUGE_MIN_HOLD_MS 750
#define GAUGE_LOG_INTERVAL_MS 1000
#define GAUGE_DEMO_WIDGETS_ENABLED 0

typedef struct {
    float value;
    int64_t updated_us;
    bool valid;
} gauge_sample_t;

static portMUX_TYPE gauge_sample_lock = portMUX_INITIALIZER_UNLOCKED;
static gauge_sample_t gauge_sample;
static gauge_warning_indicator_t *gauge_warning;
static int32_t gauge_readout_y(const lv_font_t *font)
{
    return 65 + 2 * lv_font_get_line_height(font);
}

#if defined(GAUGE_TYPE_VOLTAGE)
#define VOLTAGE_INTEGER_CELLS 5
#define VOLTAGE_EXTRA_INTEGER_CELLS 3
#define VOLTAGE_DECIMAL_CELL VOLTAGE_INTEGER_CELLS
#define VOLTAGE_FRACTION_CELL (VOLTAGE_DECIMAL_CELL + 1)
#define READOUT_CELL_COUNT (VOLTAGE_FRACTION_CELL + 1)
#define READOUT_UNIT "V"
#define READOUT_UNAVAILABLE "   --.-"
#elif defined(GAUGE_TYPE_RPM)
#define READOUT_CELL_COUNT 4
#define READOUT_UNIT "RPM"
#define READOUT_UNAVAILABLE "----"
#else
#define READOUT_CELL_COUNT 5
#define READOUT_EXTRA_INTEGER_CELLS 2
#if defined(GAUGE_TYPE_WATER_TEMP)
#define READOUT_UNIT "\xC2\xB0" "F"
#else
#define READOUT_UNIT "PSI"
#endif
#define READOUT_UNAVAILABLE "   --"
#endif
#define READOUT_GAP 4

static gauge_text_t *readout_cells[READOUT_CELL_COUNT];
static gauge_text_t *readout_units;

static void set_gauge_readout(const char *characters)
{
    char values[READOUT_CELL_COUNT][2];
    gauge_text_update_t updates[READOUT_CELL_COUNT + 1];
    for (size_t i = 0; i < READOUT_CELL_COUNT; ++i) {
        values[i][0] = characters[i];
        values[i][1] = '\0';
        updates[i] = (gauge_text_update_t) {
            .text = readout_cells[i],
            .value = values[i],
            .visible = true,
        };
    }
    updates[READOUT_CELL_COUNT] = (gauge_text_update_t) {
        .text = readout_units,
        .value = READOUT_UNIT,
        .visible = true,
    };
    ESP_ERROR_CHECK(gauge_text_update_many(updates, READOUT_CELL_COUNT + 1));
}

static void init_gauge_readout(void)
{
    const lv_font_t *font = &lv_font_montserrat_16;
    int32_t digit_width;
    int32_t units_width;
    ESP_ERROR_CHECK(gauge_text_measure_width(font, "-", &digit_width));
    for (char digit = '0'; digit <= '9'; ++digit) {
        const char value[] = {digit, '\0'};
        int32_t width;
        ESP_ERROR_CHECK(gauge_text_measure_width(font, value, &width));
        if (width > digit_width) {
            digit_width = width;
        }
    }
    ESP_ERROR_CHECK(gauge_text_measure_width(font, READOUT_UNIT, &units_width));
#if defined(GAUGE_TYPE_VOLTAGE)
    int32_t decimal_width;
    ESP_ERROR_CHECK(gauge_text_measure_width(font, ".", &decimal_width));
    const int32_t group_width = (VOLTAGE_INTEGER_CELLS -
                                 VOLTAGE_EXTRA_INTEGER_CELLS + 1) * digit_width +
                                decimal_width;
#elif defined(GAUGE_TYPE_RPM)
    const int32_t group_width = READOUT_CELL_COUNT * digit_width;
#else
    const int32_t group_width = (READOUT_CELL_COUNT - READOUT_EXTRA_INTEGER_CELLS) * digit_width;
#endif
    const int32_t group_left = (NEWHAVEN_DISPLAY_H_RES -
                                group_width - READOUT_GAP - units_width) / 2;
    gauge_text_config_t config = {
        .y = gauge_readout_y(font),
        .width = digit_width,
        .align = LV_ALIGN_CENTER,
        .text_align = LV_TEXT_ALIGN_CENTER,
        .color = lv_color_hex(0xFFFFFF),
        .font = font,
        .visible = false,
    };
    for (size_t i = 0; i < READOUT_CELL_COUNT; ++i) {
#if defined(GAUGE_TYPE_VOLTAGE)
        const int32_t cell_left = i < VOLTAGE_INTEGER_CELLS ?
            group_left + ((int32_t)i - VOLTAGE_EXTRA_INTEGER_CELLS) * digit_width :
            group_left + (VOLTAGE_INTEGER_CELLS - VOLTAGE_EXTRA_INTEGER_CELLS) * digit_width +
                (i == VOLTAGE_FRACTION_CELL ? decimal_width : 0);
        config.width = i == VOLTAGE_DECIMAL_CELL ? decimal_width : digit_width;
#elif defined(GAUGE_TYPE_RPM)
        const int32_t cell_left = group_left + (int32_t)i * digit_width;
#else
        const int32_t cell_left = group_left +
                                  ((int32_t)i - READOUT_EXTRA_INTEGER_CELLS) * digit_width;
#endif
        config.x = cell_left - (NEWHAVEN_DISPLAY_H_RES - config.width) / 2;
        ESP_ERROR_CHECK(gauge_text_create(&config, &readout_cells[i]));
    }
    config.x = group_left + group_width + READOUT_GAP -
               (NEWHAVEN_DISPLAY_H_RES - units_width) / 2;
    config.width = units_width;
    config.text_align = LV_TEXT_ALIGN_LEFT;
    ESP_ERROR_CHECK(gauge_text_create(&config, &readout_units));
    set_gauge_readout(READOUT_UNAVAILABLE);
}

static void update_gauge_readout(const gauge_sample_t *sample, bool fresh,
                                 bool show_readout)
{
    static int64_t last_readout_sample_us;
    static bool readout_is_stale = true;

    if (show_readout && fresh && sample->updated_us != last_readout_sample_us) {
#if defined(GAUGE_TYPE_VOLTAGE)
        char formatted[sizeof("-3276.8")];
        const int written = snprintf(formatted, sizeof(formatted), "%.1f",
                                     (double)sample->value);
        if (written < 3 || (size_t)written >= sizeof(formatted) ||
            formatted[written - 2] != '.') {
            ESP_LOGE(TAG, "Unable to format voltage readout");
            return;
        }
        char characters[READOUT_CELL_COUNT + 1];
        memset(characters, ' ', READOUT_CELL_COUNT);
        characters[READOUT_CELL_COUNT] = '\0';
        characters[VOLTAGE_DECIMAL_CELL] = '.';
        const size_t integer_length = (size_t)written - 2;
        memcpy(characters + VOLTAGE_INTEGER_CELLS - integer_length, formatted, integer_length);
        characters[VOLTAGE_FRACTION_CELL] = formatted[written - 1];
        set_gauge_readout(characters);
#elif defined(GAUGE_TYPE_RPM)
        const unsigned int rpm = sample->value > 9999.0f ?
                                 9999U : (unsigned int)sample->value;
        char formatted[sizeof("9999")];
        const int written = snprintf(formatted, sizeof(formatted), "%04u", rpm);
        if (written < 0 || (size_t)written >= sizeof(formatted)) {
            ESP_LOGE(TAG, "Unable to format RPM readout");
            return;
        }
        set_gauge_readout(formatted);
#else
        char formatted[sizeof("-3277")];
        const int written = snprintf(formatted, sizeof(formatted), "%ld",
                                     (long)roundf(sample->value));
        if (written <= 0 || (size_t)written >= sizeof(formatted)) {
            ESP_LOGE(TAG, "Unable to format %s readout", GAUGE_SIGNAL_NAME);
            return;
        }
        char characters[READOUT_CELL_COUNT + 1];
        memset(characters, ' ', READOUT_CELL_COUNT);
        characters[READOUT_CELL_COUNT] = '\0';
        memcpy(characters + READOUT_CELL_COUNT - (size_t)written, formatted, (size_t)written);
        set_gauge_readout(characters);
#endif
        last_readout_sample_us = sample->updated_us;
        readout_is_stale = false;
    } else if (!fresh && !readout_is_stale) {
        set_gauge_readout(READOUT_UNAVAILABLE);
        readout_is_stale = true;
    }
}
static void init_gauge_warning(void)
{
    const gauge_warning_config_t warning_config = {
        .x = 0,
        .y = -90,
        .align = LV_ALIGN_CENTER,
        .size = 30,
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

    const warning_state_t warning = gauge_warning_for_value(sample->value, fresh);
    if (warning_initialized && warning == previous_warning) {
        return;
    }

    switch (warning) {
    case WARNING_ACTIVE:
        ESP_ERROR_CHECK(gauge_warning_indicator_set_colors(
            gauge_warning, lv_color_hex(GAUGE_WARNING_COLOR), lv_color_hex(0xF44336)));
        ESP_ERROR_CHECK(gauge_warning_indicator_set_state(
            gauge_warning, GAUGE_WARNING_ACTIVE));
        ESP_ERROR_CHECK(gauge_warning_indicator_set_visible(gauge_warning, true));
        break;
    case WARNING_CRITICAL:
        ESP_ERROR_CHECK(gauge_warning_indicator_set_colors(
            gauge_warning, lv_color_hex(GAUGE_WARNING_COLOR), lv_color_hex(0xF44336)));
        ESP_ERROR_CHECK(gauge_warning_indicator_set_state(
            gauge_warning, GAUGE_WARNING_CRITICAL));
        ESP_ERROR_CHECK(gauge_warning_indicator_set_visible(gauge_warning, true));
        break;
    case WARNING_CLEAR:
        ESP_ERROR_CHECK(gauge_warning_indicator_set_state(
            gauge_warning, GAUGE_WARNING_CLEAR));
        ESP_ERROR_CHECK(gauge_warning_indicator_set_visible(gauge_warning, false));
        break;
    }

    previous_warning = warning;
    warning_initialized = true;
}

#if GAUGE_DEMO_WIDGETS_ENABLED && !defined(GAUGE_TYPE_RPM) && !defined(GAUGE_TYPE_VOLTAGE) && \
    !defined(GAUGE_TYPE_WATER_TEMP)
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
#elif defined(GAUGE_TYPE_VOLTAGE)
    float value;
    if (!ms3_decode_battery_voltage(frame, &value)) {
        return;
    }
#elif defined(GAUGE_TYPE_WATER_TEMP)
    float value;
    if (!ms3_decode_coolant_temperature(frame, &value)) {
        return;
    }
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

    bool switches[DIP_SWITCH_COUNT];
    display_rotation_t rotation = DISPLAY_ROTATION_0;
    const esp_err_t switches_err = dip_switches_read_startup(switches);
    if (switches_err == ESP_OK) {
        ESP_LOGI(TAG, "SW1 at startup: 1=%s 2=%s 3=%s 4=%s 5=%s 6=%s",
                 switches[0] ? "ON" : "OFF", switches[1] ? "ON" : "OFF",
                 switches[2] ? "ON" : "OFF", switches[3] ? "ON" : "OFF",
                 switches[4] ? "ON" : "OFF", switches[5] ? "ON" : "OFF");
        rotation = display_rotation_from_switches(switches[4], switches[5]);
    } else {
        ESP_LOGW(TAG, "Unable to configure SW1 inputs: %s", esp_err_to_name(switches_err));
    }
    ESP_LOGI(TAG, "Display rotation: %d degrees", (int)rotation);

    newhaven_display_t display;
    ESP_ERROR_CHECK(newhaven_display_init(&display, rotation));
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
                                        needle_size,
                                        rotation));
    init_gauge_warning();
    init_gauge_readout();
#if GAUGE_DEMO_WIDGETS_ENABLED && !defined(GAUGE_TYPE_RPM) && !defined(GAUGE_TYPE_VOLTAGE) && \
    !defined(GAUGE_TYPE_WATER_TEMP)
    init_demo_widgets();
#endif
    const esp_err_t can_err = can_receiver_start(handle_can_frame, NULL);
    if (can_err != ESP_OK) {
        ESP_LOGW(TAG, "CAN unavailable (%s); startup sweep will finish at scale minimum",
                 esp_err_to_name(can_err));
    }
#if defined(GAUGE_TYPE_RPM)
    ESP_LOGI(TAG, "Engine RPM: STD ID=0x%03X bytes 2-3, unsigned big-endian; timeout=%u ms",
             CAN_MS_DASH_ENGINE_ID, CAN_OIL_PRESSURE_TIMEOUT_MS);
    ESP_LOGI(TAG, "RPM warnings: yellow at %.0f RPM, red at %.0f RPM",
             (double)GAUGE_RPM_WARNING,
             (double)GAUGE_RPM_CRITICAL);
#elif defined(GAUGE_TYPE_VOLTAGE)
    ESP_LOGI(TAG, "Battery voltage: STD ID=0x%03X bytes 0-1, signed big-endian volts x10; timeout=%u ms",
             CAN_MS_DASH_SENSOR_ID, CAN_OIL_PRESSURE_TIMEOUT_MS);
    ESP_LOGI(TAG, "Voltage warnings: yellow at <= %.1f or >= %.1f V; red at <= %.1f or >= %.1f V",
             (double)GAUGE_VOLTAGE_LOW_WARNING, (double)GAUGE_VOLTAGE_HIGH_WARNING,
             (double)GAUGE_VOLTAGE_LOW_CRITICAL, (double)GAUGE_VOLTAGE_HIGH_CRITICAL);
#elif defined(GAUGE_TYPE_WATER_TEMP)
    ESP_LOGI(TAG, "Coolant temperature: STD ID=0x%03X bytes 4-5, signed big-endian F x10; timeout=%u ms",
             CAN_MS_DASH_ENGINE_ID, CAN_OIL_PRESSURE_TIMEOUT_MS);
    ESP_LOGI(TAG, "Coolant warnings: yellow at >= %.0f F; red at >= %.0f F",
             (double)GAUGE_WATER_TEMP_WARNING_F, (double)GAUGE_WATER_TEMP_CRITICAL_F);
#else
    ESP_LOGI(TAG, "Oil pressure: STD ID=0x%03X generic sensor 1, signed big-endian PSI x10; timeout=%u ms",
             CAN_MS_DASH_SENSOR_ID, CAN_OIL_PRESSURE_TIMEOUT_MS);
    ESP_LOGI(TAG, "Oil warnings: low below %.1f PSI, critical below %.1f PSI",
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
    uint32_t min_hold_start_ms = 0;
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
            gauge_renderer_set_value_immediately(
                GAUGE_RENDERER_MIN_VALUE + cycle_fraction *
                (GAUGE_RENDERER_MAX_VALUE - GAUGE_RENDERER_MIN_VALUE));
        } else if (!startup_sweep_completed) {
            gauge_renderer_set_value_immediately(GAUGE_RENDERER_MIN_VALUE);
            startup_sweep_completed = true;
            min_hold_start_ms = elapsed_time_ms;
            ESP_LOGI(TAG, "Startup sweep complete; holding scale minimum for %u ms", GAUGE_MIN_HOLD_MS);
        } else if (!startup_hold_completed) {
            gauge_renderer_set_value_immediately(GAUGE_RENDERER_MIN_VALUE);
            if (elapsed_time_ms - min_hold_start_ms >= GAUGE_MIN_HOLD_MS) {
                startup_hold_completed = true;
                ESP_LOGI(TAG, "Startup minimum hold complete; following CAN %s", GAUGE_SIGNAL_NAME);
            }
        } else if (fresh) {
            if (!gauge_live) {
                ESP_LOGI(TAG, "CAN %s live: %.1f", GAUGE_SIGNAL_NAME, sample.value);
            }
            gauge_live = true;
            gauge_stale = false;
            gauge_renderer_set_value(sample.value);
#if GAUGE_DEMO_WIDGETS_ENABLED && !defined(GAUGE_TYPE_RPM) && !defined(GAUGE_TYPE_VOLTAGE) && \
    !defined(GAUGE_TYPE_WATER_TEMP)
            ESP_ERROR_CHECK(gauge_text_set_float(demo_pressure_readout,
                                                 sample.value,
                                                 1));
#endif
        } else if (sample.valid) {
            if (!gauge_stale) {
                ESP_LOGW(TAG, "CAN %s stale (no valid message for %u ms); targeting scale minimum",
                         GAUGE_SIGNAL_NAME, CAN_OIL_PRESSURE_TIMEOUT_MS);
            }
            gauge_live = false;
            gauge_stale = true;
            gauge_renderer_set_value(GAUGE_RENDERER_MIN_VALUE);
        }
        update_gauge_readout(&sample, fresh, startup_hold_completed);
        update_gauge_warning(&sample, fresh);
        if (!sample.valid && startup_hold_completed && !waiting_logged) {
            ESP_LOGW(TAG, "Waiting for CAN %s; needle at scale minimum", GAUGE_SIGNAL_NAME);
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
