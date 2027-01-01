#include <stddef.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "dip_switches.h"

esp_err_t dip_switches_read_startup(bool states[DIP_SWITCH_COUNT])
{
    if (states == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    static const gpio_num_t pins[DIP_SWITCH_COUNT] = {
        GPIO_NUM_31, GPIO_NUM_30, GPIO_NUM_29,
        GPIO_NUM_28, GPIO_NUM_27, GPIO_NUM_26,
    };
    const gpio_config_t config = {
        .pin_bit_mask = (UINT64_C(1) << GPIO_NUM_31) | (UINT64_C(1) << GPIO_NUM_30) |
                        (UINT64_C(1) << GPIO_NUM_29) | (UINT64_C(1) << GPIO_NUM_28) |
                        (UINT64_C(1) << GPIO_NUM_27) | (UINT64_C(1) << GPIO_NUM_26),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    const esp_err_t err = gpio_config(&config);
    if (err != ESP_OK) {
        return err;
    }

    /* Allow the pull-ups to settle before sampling the switches. */
    vTaskDelay(pdMS_TO_TICKS(10) + 1);
    for (size_t i = 0; i < DIP_SWITCH_COUNT; ++i) {
        states[i] = gpio_get_level(pins[i]) == 0;
    }
    return ESP_OK;
}
