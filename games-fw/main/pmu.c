/* AXP2101 power management. Register map and sequences mirror
 * the Muse SDK's muse_pmu.c (Apache License 2.0, Copyright Meta
 * Platforms, Inc.), trimmed to what the games firmware needs:
 * arming the hardware key shutdown and the soft power-off. */

#include "pmu.h"

#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "pmu";

#define AXP2101_ADDR 0x34

#define REG_COMMON_CFG 0x10 /* bit0 soft power-off, bit2 PWR 16 s shutdown */
#define REG_PWROFF_EN 0x22  /* bit1: off when PWR is held past the hold-off */
#define REG_IRQ_LEVEL 0x27  /* bits[3:2]: PWR hold-to-off time */
#define REG_INTEN1 0x40     /* three enable banks, then three status banks */
#define REG_INTSTS1 0x48

#define PKEY_OFF_10S (3u << 2)
#define PWROFF_KEY (1u << 1)
#define CFG_PWRON_16S (1u << 2)
#define CFG_COMMANDS 0x03u /* REG10 bits 1:0 are self-clearing commands */

static i2c_master_dev_handle_t s_dev;

static esp_err_t rd(uint8_t reg, uint8_t *val)
{
    return i2c_master_transmit_receive(s_dev, &reg, 1, val, 1, 50);
}

static esp_err_t wr(uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = { reg, val };
    return i2c_master_transmit(s_dev, buf, sizeof(buf), 50);
}

esp_err_t pmu_init(i2c_master_bus_handle_t bus)
{
    i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = AXP2101_ADDR,
        .scl_speed_hz = 400000,
    };
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bus, &cfg, &s_dev), TAG, "add device");

    uint8_t v;
    ESP_RETURN_ON_ERROR(rd(REG_IRQ_LEVEL, &v), TAG, "AXP2101 not responding");
    ESP_RETURN_ON_ERROR(wr(REG_IRQ_LEVEL, (v & ~0x0C) | PKEY_OFF_10S), TAG, "set off time");

    /* Nothing reads PMU IRQs here, and a pending one holds the IRQ
     * line low against its pull-up: disable and clear all three
     * banks, as the Muse board init does when the key is read
     * over GPIO instead. */
    for (int i = 0; i < 3; i++) {
        rd(REG_INTEN1 + i, &v);
        wr(REG_INTEN1 + i, 0);
        wr(REG_INTSTS1 + i, 0xFF);
    }

    /* Arm both hardware key shutdowns (muse_pmu_set_key_shutdown):
     * REG22 bit1 (off past the 10 s hold-off) and REG10 bit2 (the
     * 16 s PWR shutdown), never writing the command bits 1:0. */
    ESP_RETURN_ON_ERROR(rd(REG_PWROFF_EN, &v), TAG, "read pwroff en");
    ESP_RETURN_ON_ERROR(wr(REG_PWROFF_EN, v | PWROFF_KEY), TAG, "arm key off");
    ESP_RETURN_ON_ERROR(rd(REG_COMMON_CFG, &v), TAG, "read common cfg");
    v &= ~CFG_COMMANDS;
    ESP_RETURN_ON_ERROR(wr(REG_COMMON_CFG, v | CFG_PWRON_16S), TAG, "arm 16 s off");
    ESP_LOGI(TAG, "AXP2101 ready: PWR hold-off 10 s, key shutdown armed");
    return ESP_OK;
}

esp_err_t pmu_power_off(void)
{
    uint8_t v;
    if (!s_dev) return ESP_ERR_INVALID_STATE;
    ESP_RETURN_ON_ERROR(rd(REG_COMMON_CFG, &v), TAG, "read common cfg");
    ESP_LOGI(TAG, "powering off");
    return wr(REG_COMMON_CFG, v | 0x01);
}
