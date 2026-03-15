#include "vl53l0x.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define REG_SYSRANGE_START              0x00
#define REG_RESULT_INTERRUPT_STATUS     0x13
#define REG_RESULT_RANGE_STATUS         0x14
#define REG_SYSTEM_INTERRUPT_CONFIG_GPIO  0x0A
#define REG_GPIO_HV_MUX_ACTIVE_HIGH       0x84
#define REG_SYSTEM_INTERRUPT_CLEAR      0x0B
#define REG_IDENTIFICATION_MODEL_ID     0xC0
#define REG_FINAL_RANGE_CONFIG_MIN_COUNT_RATE_RTN_LIMIT  0x44
#define REG_SYSTEM_SEQUENCE_CONFIG      0x01

static i2c_master_dev_handle_t s_dev_handle;

static esp_err_t i2c_write_reg(uint8_t reg, uint8_t val)
{
    uint8_t data[2] = { reg, val };
    return i2c_master_transmit(s_dev_handle, data, sizeof(data), -1);
}

static esp_err_t i2c_write_reg16(uint8_t reg, uint16_t val)
{
    uint8_t data[3] = { reg, (uint8_t)(val >> 8), (uint8_t)(val & 0xFF) };
    return i2c_master_transmit(s_dev_handle, data, sizeof(data), -1);
}

static esp_err_t i2c_read_reg(uint8_t reg, uint8_t *buf, size_t len)
{
    return i2c_master_transmit_receive(s_dev_handle, &reg, 1, buf, len, -1);
}

static esp_err_t i2c_read_u8(uint8_t reg, uint8_t *val)
{
    return i2c_master_transmit_receive(s_dev_handle, &reg, 1, val, 1, -1);
}

esp_err_t vl53l0x_init(i2c_master_bus_handle_t bus_handle, uint8_t addr)
{
    // Add device to I2C bus
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = 100000,
    };
    
    esp_err_t err = i2c_master_bus_add_device(bus_handle, &dev_cfg, &s_dev_handle);
    if (err != ESP_OK) {
        printf("Failed to add I2C device: %d\n", err);
        return err;
    }
    
    // Give sensor time to boot
    vTaskDelay(pdMS_TO_TICKS(50));
    
    // Check device ID
    uint8_t model_id = 0;
    err = i2c_read_u8(REG_IDENTIFICATION_MODEL_ID, &model_id);
    if (err != ESP_OK) {
        printf("Failed to read model ID: %d\n", err);
        return err;
    }
    
    if (model_id != 0xEE) {
        printf("Wrong model ID: 0x%02X (expected 0xEE)\n", model_id);
        return ESP_ERR_NOT_FOUND;
    }
    
    printf("VL53L0X Model ID confirmed: 0x%02X\n", model_id);
    
    // Basic initialization sequence
    i2c_write_reg(0x88, 0x00);
    
    i2c_write_reg(0x80, 0x01);
    i2c_write_reg(0xFF, 0x01);
    i2c_write_reg(0x00, 0x00);
    
    uint8_t stop_variable = 0;
    i2c_read_u8(0x91, &stop_variable);
    
    i2c_write_reg(0x00, 0x01);
    i2c_write_reg(0xFF, 0x00);
    i2c_write_reg(0x80, 0x00);
    
    i2c_write_reg16(REG_FINAL_RANGE_CONFIG_MIN_COUNT_RATE_RTN_LIMIT, 32);
    
    // Enable all sequence steps
    i2c_write_reg(REG_SYSTEM_SEQUENCE_CONFIG, 0xFF);
    
    printf("VL53L0X initialization complete\n");
    
    return ESP_OK;
}

esp_err_t vl53l0x_start_continuous(void)
{
    esp_err_t err;

    // Set continuous ranging mode
    err = i2c_write_reg(0x80, 0x01);
    if (err != ESP_OK) return err;
    
    err = i2c_write_reg(0xFF, 0x01);
    if (err != ESP_OK) return err;
    
    err = i2c_write_reg(0x00, 0x00);
    if (err != ESP_OK) return err;
    
    err = i2c_write_reg(0x91, 0x3C);
    if (err != ESP_OK) return err;
    
    err = i2c_write_reg(0x00, 0x01);
    if (err != ESP_OK) return err;
    
    err = i2c_write_reg(0xFF, 0x00);
    if (err != ESP_OK) return err;
    
    err = i2c_write_reg(0x80, 0x00);
    if (err != ESP_OK) return err;

    // Configure interrupt
    err = i2c_write_reg(REG_SYSTEM_INTERRUPT_CONFIG_GPIO, 0x04);
    if (err != ESP_OK) return err;

    uint8_t hv = 0;
    err = i2c_read_reg(REG_GPIO_HV_MUX_ACTIVE_HIGH, &hv, 1);
    if (err != ESP_OK) return err;

    err = i2c_write_reg(REG_GPIO_HV_MUX_ACTIVE_HIGH, hv & ~0x10);
    if (err != ESP_OK) return err;

    // Clear any pending interrupt
    err = i2c_write_reg(REG_SYSTEM_INTERRUPT_CLEAR, 0x01);
    if (err != ESP_OK) return err;

    // Start continuous ranging
    err = i2c_write_reg(REG_SYSRANGE_START, 0x02);
    
    return err;
}

static esp_err_t wait_data_ready(int timeout_ms)
{
    const int step_ms = 1;

    for (int t = 0; t < timeout_ms; t += step_ms) {
        uint8_t st = 0;
        if (i2c_read_reg(REG_RESULT_INTERRUPT_STATUS, &st, 1) != ESP_OK) {
            return ESP_FAIL;
        }

        if ((st & 0x07) != 0) {
            return ESP_OK;
        }

        vTaskDelay(pdMS_TO_TICKS(step_ms));
    }
    return ESP_ERR_TIMEOUT;
}

esp_err_t vl53l0x_read_range_mm(uint16_t *mm)
{
    if (!mm) return ESP_ERR_INVALID_ARG;

    // Wait for data
    esp_err_t err = wait_data_ready(500);
    if (err != ESP_OK) {
        return err;
    }

    // Read results
    uint8_t buf[12] = {0};
    err = i2c_read_reg(REG_RESULT_RANGE_STATUS, buf, sizeof(buf));
    if (err != ESP_OK) return err;

    // Extract range status and distance
    uint8_t range_status = buf[0];
    uint8_t device_range_status = (range_status >> 3) & 0x0F;
    uint16_t distance = ((uint16_t)buf[10] << 8) | buf[11];

    // Clear interrupt
    i2c_write_reg(REG_SYSTEM_INTERRUPT_CLEAR, 0x01);

    // Check validity
    if (device_range_status != 0 && device_range_status != 11) {
        // Status codes: 0=good, 11=too close, others=errors
        return ESP_FAIL;
    }

    if (distance > 1800 || distance < 20) {
        return ESP_FAIL;
    }

    *mm = distance;
    return ESP_OK;
}