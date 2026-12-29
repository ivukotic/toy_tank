#include "lights.h"

#include <stdatomic.h>

#include "driver/gpio.h"
#include "esp_check.h"

static atomic_bool s_on;

void lights_init(void)
{
    ESP_ERROR_CHECK(gpio_reset_pin(CONFIG_TANK_PIN_LIGHTS));
    ESP_ERROR_CHECK(gpio_set_direction(CONFIG_TANK_PIN_LIGHTS, GPIO_MODE_OUTPUT));
    lights_set(false);
}

void lights_set(bool on)
{
    atomic_store(&s_on, on);
    gpio_set_level(CONFIG_TANK_PIN_LIGHTS, on);
}

bool lights_get(void)
{
    return atomic_load(&s_on);
}
