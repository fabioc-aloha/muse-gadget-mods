/* AXP2101 power management for the games firmware: key shutdown
 * arming and software power off. Mirrors the Muse SDK's muse_pmu
 * (Apache License 2.0, Copyright Meta Platforms, Inc.) for this
 * board. */
#pragma once

#include "driver/i2c_master.h"
#include "esp_err.h"

/* Attach to the AXP2101 on the bus, set the PWR hold-off to 10 s,
 * clear and disable its IRQs (nothing reads them here), and arm
 * both hardware key shutdowns so a long PWR hold cuts power even
 * if this firmware is wedged. */
esp_err_t pmu_init(i2c_master_bus_handle_t bus);

/* Cut power now (AXP2101 soft power-off command). Does not
 * return on success. */
esp_err_t pmu_power_off(void);
