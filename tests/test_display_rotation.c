#include <assert.h>
#include <stdbool.h>

#include "display_rotation.h"

int main(void)
{
    const display_rotation_t expected[] = {
        DISPLAY_ROTATION_0, DISPLAY_ROTATION_90,
        DISPLAY_ROTATION_180, DISPLAY_ROTATION_270,
    };
    for (unsigned int states = 0; states < 64; ++states) {
        const bool switch5 = (states & (1U << 4)) != 0;
        const bool switch6 = (states & (1U << 5)) != 0;
        assert(display_rotation_from_switches(switch5, switch6) ==
               expected[(switch5 ? 2 : 0) + (switch6 ? 1 : 0)]);
    }
    assert(!display_rotation_is_valid((display_rotation_t)45));
    assert(!display_rotation_is_valid((display_rotation_t)-90));
    return 0;
}
