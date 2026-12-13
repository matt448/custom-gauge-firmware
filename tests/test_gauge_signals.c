#include <assert.h>
#include <math.h>
#include <stdint.h>

#include "can_config.h"
#include "gauge_warning.h"
#include "ms3_decoder.h"

static void test_battery_voltage_decoder(void)
{
    can_rx_frame_t frame = {
        .id = CAN_MS_DASH_SENSOR_ID,
        .dlc = 8,
        .data_length = 8,
        .data = {0, 142, 0, 123},
    };
    float value = 0;
    assert(ms3_decode_battery_voltage(&frame, &value));
    assert(fabsf(value - 14.2f) < 0.001f);
    assert(ms3_decode_oil_pressure(&frame, &value));
    assert(fabsf(value - 12.3f) < 0.001f);

    frame.data[0] = 0xFF;
    frame.data[1] = 0xF6;
    assert(ms3_decode_battery_voltage(&frame, &value));
    assert(fabsf(value - (-1.0f)) < 0.001f);

    value = 42.0f;
    frame.extended = true;
    assert(!ms3_decode_battery_voltage(&frame, &value) && value == 42.0f);
    frame.extended = false;
    frame.rtr = true;
    assert(!ms3_decode_battery_voltage(&frame, &value) && value == 42.0f);
    frame.rtr = false;
    frame.id = CAN_MS_DASH_ENGINE_ID;
    assert(!ms3_decode_battery_voltage(&frame, &value) && value == 42.0f);
    frame.id = CAN_MS_DASH_SENSOR_ID;
    frame.dlc = 7;
    assert(!ms3_decode_battery_voltage(&frame, &value) && value == 42.0f);
    frame.dlc = 8;
    frame.data_length = 7;
    assert(!ms3_decode_battery_voltage(&frame, &value) && value == 42.0f);
}

static void test_coolant_temperature_decoder(void)
{
    can_rx_frame_t frame = {
        .id = CAN_MS_DASH_ENGINE_ID,
        .dlc = 8,
        .data_length = 8,
        .data = {0, 0, 0, 0, 0x07, 0x08, 0, 0},
    };
    float value = 0;
    assert(ms3_decode_coolant_temperature(&frame, &value));
    assert(fabsf(value - 180.0f) < 0.001f);
    frame.data[4] = 0xFF;
    frame.data[5] = 0x9C;
    assert(ms3_decode_coolant_temperature(&frame, &value));
    assert(fabsf(value - (-10.0f)) < 0.001f);

    value = 42.0f;
    frame.extended = true;
    assert(!ms3_decode_coolant_temperature(&frame, &value) && value == 42.0f);
    frame.extended = false;
    frame.rtr = true;
    assert(!ms3_decode_coolant_temperature(&frame, &value) && value == 42.0f);
    frame.rtr = false;
    frame.id = CAN_MS_DASH_SENSOR_ID;
    assert(!ms3_decode_coolant_temperature(&frame, &value) && value == 42.0f);
    frame.id = CAN_MS_DASH_ENGINE_ID;
    frame.dlc = 7;
    assert(!ms3_decode_coolant_temperature(&frame, &value) && value == 42.0f);
    frame.dlc = 8;
    frame.data_length = 7;
    assert(!ms3_decode_coolant_temperature(&frame, &value) && value == 42.0f);
}

static void test_warning_thresholds(void)
{
    assert(gauge_warning_for_value(0, false) == WARNING_CLEAR);
#if defined(GAUGE_TYPE_VOLTAGE)
    const struct {
        uint8_t tenths;
        warning_state_t expected;
    } cases[] = {
        {114, WARNING_CRITICAL}, {115, WARNING_CRITICAL},
        {116, WARNING_ACTIVE}, {118, WARNING_ACTIVE},
        {119, WARNING_CLEAR}, {149, WARNING_CLEAR},
        {150, WARNING_ACTIVE}, {154, WARNING_ACTIVE},
        {155, WARNING_CRITICAL}, {156, WARNING_CRITICAL},
    };
    can_rx_frame_t frame = {
        .id = CAN_MS_DASH_SENSOR_ID,
        .dlc = 8,
        .data_length = 8,
    };
    for (unsigned int i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        float voltage;
        frame.data[1] = cases[i].tenths;
        assert(ms3_decode_battery_voltage(&frame, &voltage));
        assert(gauge_warning_for_value(voltage, true) == cases[i].expected);
        assert(gauge_warning_for_value(voltage, false) == WARNING_CLEAR);
    }
#elif defined(GAUGE_TYPE_WATER_TEMP)
    const struct {
        uint16_t tenths;
        warning_state_t expected;
    } cases[] = {
        {0, WARNING_CLEAR}, {2199, WARNING_CLEAR}, {2200, WARNING_ACTIVE},
        {2399, WARNING_ACTIVE}, {2400, WARNING_CRITICAL}, {2600, WARNING_CRITICAL},
    };
    can_rx_frame_t frame = {
        .id = CAN_MS_DASH_ENGINE_ID,
        .dlc = 8,
        .data_length = 8,
    };
    for (unsigned int i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        float temperature;
        frame.data[4] = (uint8_t)(cases[i].tenths >> 8);
        frame.data[5] = (uint8_t)cases[i].tenths;
        assert(ms3_decode_coolant_temperature(&frame, &temperature));
        assert(gauge_warning_for_value(temperature, true) == cases[i].expected);
        assert(gauge_warning_for_value(temperature, false) == WARNING_CLEAR);
    }
#elif defined(GAUGE_TYPE_RPM)
    assert(gauge_warning_for_value(4999, true) == WARNING_CLEAR);
    assert(gauge_warning_for_value(5000, true) == WARNING_ACTIVE);
    assert(gauge_warning_for_value(5499, true) == WARNING_ACTIVE);
    assert(gauge_warning_for_value(5500, true) == WARNING_CRITICAL);
    assert(gauge_warning_for_value(7000, true) == WARNING_CRITICAL);
    assert(gauge_warning_for_value(7000, false) == WARNING_CLEAR);
#else
    assert(gauge_warning_for_value(4.9f, true) == WARNING_CRITICAL);
    assert(gauge_warning_for_value(5.0f, true) == WARNING_ACTIVE);
    assert(gauge_warning_for_value(9.9f, true) == WARNING_ACTIVE);
    assert(gauge_warning_for_value(10.0f, true) == WARNING_CLEAR);
    assert(gauge_warning_for_value(0, false) == WARNING_CLEAR);
#endif
}

int main(void)
{
    test_battery_voltage_decoder();
    test_coolant_temperature_decoder();
    test_warning_thresholds();
    return 0;
}
