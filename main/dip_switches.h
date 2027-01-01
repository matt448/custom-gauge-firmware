#pragma once

#include <stdbool.h>

#include "esp_err.h"

#define DIP_SWITCH_COUNT 6

esp_err_t dip_switches_read_startup(bool states[DIP_SWITCH_COUNT]);
