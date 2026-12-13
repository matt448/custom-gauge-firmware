#include "gauge_warning.h"

warning_state_t gauge_warning_for_value(float value, bool fresh)
{
    if (!fresh) {
        return WARNING_CLEAR;
    }
#if defined(GAUGE_TYPE_RPM)
    if (value >= GAUGE_RPM_CRITICAL) {
        return WARNING_CRITICAL;
    }
    if (value >= GAUGE_RPM_WARNING) {
        return WARNING_ACTIVE;
    }
#elif defined(GAUGE_TYPE_VOLTAGE)
    if (value <= GAUGE_VOLTAGE_LOW_CRITICAL || value >= GAUGE_VOLTAGE_HIGH_CRITICAL) {
        return WARNING_CRITICAL;
    }
    if (value <= GAUGE_VOLTAGE_LOW_WARNING || value >= GAUGE_VOLTAGE_HIGH_WARNING) {
        return WARNING_ACTIVE;
    }
#elif defined(GAUGE_TYPE_WATER_TEMP)
    if (value >= GAUGE_WATER_TEMP_CRITICAL_F) {
        return WARNING_CRITICAL;
    }
    if (value >= GAUGE_WATER_TEMP_WARNING_F) {
        return WARNING_ACTIVE;
    }
#else
    if (value < GAUGE_OIL_PRESSURE_CRITICAL_PSI) {
        return WARNING_CRITICAL;
    }
    if (value < GAUGE_OIL_PRESSURE_LOW_PSI) {
        return WARNING_ACTIVE;
    }
#endif
    return WARNING_CLEAR;
}
