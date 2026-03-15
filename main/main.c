#include <stdio.h>
#include <stdbool.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/i2c_master.h"
#include "esp_err.h"

#include "vl53l0x.h"
#include "ble_navcane.h"
#include "vibration.h"

#define I2C_SDA       GPIO_NUM_6
#define I2C_SCL       GPIO_NUM_7
#define I2C_FREQ      100000
#define VL53_ADDR     0x29

#define VIB_GPIO      GPIO_NUM_3

static i2c_master_bus_handle_t bus_handle;

static void i2c_master_init(void)
{
    i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = I2C_SDA,
        .scl_io_num = I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &bus_handle));
    printf("I2C master bus initialized (SDA=GPIO%d, SCL=GPIO%d, %d Hz)\n",
           (int)I2C_SDA, (int)I2C_SCL, (int)I2C_FREQ);

    esp_err_t p = i2c_master_probe(bus_handle, VL53_ADDR, 100);
    printf("I2C probe 0x%02X: %s (%d)\n", VL53_ADDR, esp_err_to_name(p), (int)p);
}

void app_main(void)
{
    printf("Starting NavCane: VL53L0X + BLE + VIBRATION\n");

    vibration_init(VIB_GPIO);
    ESP_ERROR_CHECK(ble_navcane_init());

    i2c_master_init();
    vTaskDelay(pdMS_TO_TICKS(100));

    printf("Initialising VL53L0X...\n");
    esp_err_t init_err = vl53l0x_init(bus_handle, VL53_ADDR);
    if (init_err != ESP_OK) {
        printf("VL53L0X init failed: %s (%d)\n", esp_err_to_name(init_err), (int)init_err);
        vibration_off();
        return;
    }
    printf("VL53L0X initialised successfully\n");

    esp_err_t start_err = vl53l0x_start_continuous();
    if (start_err != ESP_OK) {
        printf("Failed to start continuous ranging: %s (%d)\n", esp_err_to_name(start_err), (int)start_err);
        vibration_off();
        return;
    }
    printf("Continuous ranging started\n");

    int miss = 0;
    int valid_count = 0;

    while (1) {
        uint16_t mm = 0;
        esp_err_t err = vl53l0x_read_range_mm(&mm);

        if (err == ESP_OK) {
            uint16_t cm = mm / 10;

            // Obstacle definition (example): <80cm = obstacle
            uint8_t obstacle = (cm > 0 && cm < 80) ? 1 : 0;

            // Update vibration based on distance
            vibration_update_mm(mm);

            // Send BLE data
            ble_navcane_update(cm, obstacle);

            printf("Distance: %u cm (%u mm) | obstacle=%u\n",
                   (unsigned)cm, (unsigned)mm, (unsigned)obstacle);

            miss = 0;
            valid_count++;
        } else {
            miss++;
            vibration_off();

            if (miss % 10 == 0) {
                printf("No valid sample (err=%s/%d, misses=%d, valid=%d)\n",
                       esp_err_to_name(err), (int)err, miss, valid_count);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}