#pragma once

#include <stdint.h>
#include "driver/gpio.h"

void vibration_init(gpio_num_t gpio);
void vibration_update_mm(uint16_t distance_mm);
void vibration_off(void);