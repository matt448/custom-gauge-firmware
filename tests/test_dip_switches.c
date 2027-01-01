#include <assert.h>
#include <stddef.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "dip_switches.h"

static esp_err_t config_result;
static unsigned int config_calls;
static unsigned int delay_calls;
static unsigned int read_calls;
static unsigned int active_switches;

esp_err_t gpio_config(const gpio_config_t *config)
{
    ++config_calls;
    assert(config->pin_bit_mask == (UINT64_C(0x3f) << 26));
    assert(config->mode == GPIO_MODE_INPUT);
    assert(config->pull_up_en == GPIO_PULLUP_ENABLE);
    assert(config->pull_down_en == GPIO_PULLDOWN_DISABLE);
    assert(config->intr_type == GPIO_INTR_DISABLE);
    return config_result;
}

void vTaskDelay(unsigned int ticks)
{
    assert(ticks > 0);
    ++delay_calls;
}

int gpio_get_level(gpio_num_t pin)
{
    assert(delay_calls == 1);
    assert(pin == 31 - (int)read_calls);
    return (active_switches & (1U << read_calls++)) == 0;
}

int main(void)
{
    bool states[DIP_SWITCH_COUNT];
    assert(dip_switches_read_startup(NULL) == ESP_ERR_INVALID_ARG);
    assert(config_calls == 0);

    config_result = ESP_FAIL;
    assert(dip_switches_read_startup(states) == ESP_FAIL);
    assert(config_calls == 1 && delay_calls == 0 && read_calls == 0);

    config_result = ESP_OK;
    for (active_switches = 0; active_switches < 64; ++active_switches) {
        config_calls = 0;
        delay_calls = 0;
        read_calls = 0;
        assert(dip_switches_read_startup(states) == ESP_OK);
        assert(config_calls == 1 && delay_calls == 1 && read_calls == DIP_SWITCH_COUNT);
        for (size_t i = 0; i < DIP_SWITCH_COUNT; ++i) {
            assert(states[i] == ((active_switches & (1U << i)) != 0));
        }
    }
    return 0;
}
