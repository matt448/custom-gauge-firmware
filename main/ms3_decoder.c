#include "ms3_decoder.h"

#include "can_config.h"

static bool decode_sensor_tenths(const can_rx_frame_t *frame, uint32_t id,
                                 uint8_t offset, float *value)
{
    if (frame->extended || frame->rtr || frame->id != id ||
        frame->dlc != 8 || frame->data_length != 8) {
        return false;
    }

    int32_t raw = ((uint32_t)frame->data[offset] << 8) | frame->data[offset + 1];
    if (raw >= 0x8000) {
        raw -= 0x10000;
    }
    *value = (float)raw / 10.0f;
    return true;
}

bool ms3_decode_oil_pressure(const can_rx_frame_t *frame, float *pressure_psi)
{
    return decode_sensor_tenths(frame, CAN_MS_DASH_SENSOR_ID, 2, pressure_psi);
}

bool ms3_decode_battery_voltage(const can_rx_frame_t *frame, float *voltage)
{
    return decode_sensor_tenths(frame, CAN_MS_DASH_SENSOR_ID, 0, voltage);
}

bool ms3_decode_coolant_temperature(const can_rx_frame_t *frame, float *temperature_f)
{
    return decode_sensor_tenths(frame, CAN_MS_DASH_ENGINE_ID, 4, temperature_f);
}

bool ms3_decode_engine_rpm(const can_rx_frame_t *frame, uint16_t *rpm)
{
    if (frame->extended || frame->rtr || frame->id != CAN_MS_DASH_ENGINE_ID ||
        frame->dlc != 8 || frame->data_length != 8) {
        return false;
    }

    *rpm = ((uint16_t)frame->data[2] << 8) | frame->data[3];
    return true;
}
