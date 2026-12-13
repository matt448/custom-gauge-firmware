#pragma once

#include <stdbool.h>

#define GAUGE_OIL_PRESSURE_LOW_PSI 10.0f
#define GAUGE_OIL_PRESSURE_CRITICAL_PSI 5.0f
#define GAUGE_RPM_WARNING 5000.0f
#define GAUGE_RPM_CRITICAL 5500.0f
#define GAUGE_VOLTAGE_LOW_WARNING 11.8f
#define GAUGE_VOLTAGE_LOW_CRITICAL 11.5f
#define GAUGE_VOLTAGE_HIGH_WARNING 15.0f
#define GAUGE_VOLTAGE_HIGH_CRITICAL 15.5f
#define GAUGE_WATER_TEMP_WARNING_F 220.0f
#define GAUGE_WATER_TEMP_CRITICAL_F 240.0f

typedef enum {
    WARNING_CLEAR,
    WARNING_ACTIVE,
    WARNING_CRITICAL,
} warning_state_t;

warning_state_t gauge_warning_for_value(float value, bool fresh);
