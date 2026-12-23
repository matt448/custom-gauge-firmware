#pragma once

#include <stdbool.h>

typedef enum {
    DISPLAY_ROTATION_0 = 0,
    DISPLAY_ROTATION_90 = 90,
    DISPLAY_ROTATION_180 = 180,
    DISPLAY_ROTATION_270 = 270,
} display_rotation_t;

static inline display_rotation_t display_rotation_from_switches(bool switch5, bool switch6)
{
    return (display_rotation_t)((switch5 ? 180 : 0) + (switch6 ? 90 : 0));
}

static inline bool display_rotation_is_valid(display_rotation_t rotation)
{
    return rotation == DISPLAY_ROTATION_0 || rotation == DISPLAY_ROTATION_90 ||
           rotation == DISPLAY_ROTATION_180 || rotation == DISPLAY_ROTATION_270;
}
