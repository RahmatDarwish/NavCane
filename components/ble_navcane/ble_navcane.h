#pragma once
#include <stdint.h>
#include "esp_err.h"

esp_err_t ble_navcane_init(void);
void ble_navcane_update(uint16_t distance_mm, uint8_t obstacle);
