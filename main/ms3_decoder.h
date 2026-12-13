#pragma once

#include "can_receiver.h"

/* Oil pressure uses Simplified Dash Generic Sensor 1. */
bool ms3_decode_oil_pressure(const can_rx_frame_t *frame, float *pressure_psi);
bool ms3_decode_battery_voltage(const can_rx_frame_t *frame, float *voltage);
bool ms3_decode_coolant_temperature(const can_rx_frame_t *frame, float *temperature_f);
bool ms3_decode_engine_rpm(const can_rx_frame_t *frame, uint16_t *rpm);
