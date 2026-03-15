#pragma once
#include <stdint.h>
#include "esp_err.h"
#include "driver/i2c_master.h"

esp_err_t vl53l0x_init(i2c_master_bus_handle_t bus_handle, uint8_t addr);
esp_err_t vl53l0x_start_continuous(void);
esp_err_t vl53l0x_read_range_mm(uint16_t *mm);