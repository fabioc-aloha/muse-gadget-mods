/* QMI8658 accelerometer for the games firmware: the register sequence
 * from the Muse SDK's boards/qmi8658_motion.c (Apache 2.0, Meta),
 * with the accelerometer output data rate raised from low-power
 * 21 Hz to 125 Hz (CTRL2 odr nibble 0x0d -> 0x06) so the shared
 * imu_events detector gets the feed rate it was designed for.
 * Samples are milli-g in the chip's frame; on the 1.75C the chip's
 * z is the screen's z (face up reads about +1000). */
#pragma once
#include "esp_err.h"
#include "driver/i2c_master.h"

esp_err_t qmi8658_init(i2c_master_bus_handle_t bus);
/* ESP_OK with a fresh sample, ESP_ERR_NOT_FINISHED when none is new. */
esp_err_t qmi8658_read_mg(int32_t xyz_mg[3]);
