#include "qmi8658.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static i2c_master_dev_handle_t s_dev;

static esp_err_t read_regs(uint8_t reg, uint8_t *data, size_t n)
{
    return i2c_master_transmit_receive(s_dev, &reg, 1, data, n, 20);
}

static esp_err_t write_reg(uint8_t reg, uint8_t value)
{
    uint8_t data[] = { reg, value };
    return i2c_master_transmit(s_dev, data, sizeof(data), 20);
}

esp_err_t qmi8658_init(i2c_master_bus_handle_t bus)
{
    const i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = 0x6b, .scl_speed_hz = 400000,
    };
    esp_err_t err = i2c_master_bus_add_device(bus, &cfg, &s_dev);
    if (err != ESP_OK) return err;
    uint8_t id;
    err = read_regs(0, &id, 1);
    if (err != ESP_OK) return err;
    if (id != 5) return ESP_ERR_NOT_FOUND;
    if ((err = write_reg(0x60, 0xb0)) != ESP_OK) return err;   /* reset */
    vTaskDelay(pdMS_TO_TICKS(20));
    uint8_t result;
    if ((err = read_regs(0x4d, &result, 1)) != ESP_OK) return err;
    if (result != 0x80) return ESP_ERR_INVALID_RESPONSE;
    if ((err = write_reg(0x02, 0x40)) != ESP_OK) return err;   /* CTRL1 */
    /* CTRL2: accel +/-2 g, ODR 125 Hz (Muse's driver uses 0x0d,
     * low-power 21 Hz; 0x06 is the 125 Hz normal-mode rate). */
    if ((err = write_reg(0x03, 0x06)) != ESP_OK) return err;
    /* CTRL7: sensors on, data-ready polling as in the Muse driver. */
    return write_reg(0x08, 0x21);
}

esp_err_t qmi8658_read_mg(int32_t xyz_mg[3])
{
    if (!s_dev) return ESP_ERR_INVALID_STATE;
    uint8_t status, data[6];
    esp_err_t err = read_regs(0x2e, &status, 1);
    if (err != ESP_OK) return err;
    if (!(status & 1)) return ESP_ERR_NOT_FINISHED;
    if ((err = read_regs(0x35, data, sizeof(data))) != ESP_OK) return err;
    for (int i = 0; i < 3; i++) {
        int16_t raw = (int16_t)((uint16_t)data[2*i] | (uint16_t)data[2*i+1] << 8);
        xyz_mg[i] = (int32_t)raw * 1000 / 16384;
    }
    return ESP_OK;
}
