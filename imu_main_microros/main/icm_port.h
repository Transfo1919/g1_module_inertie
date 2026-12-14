// Liaison entre le pilote C officiel TDK (ICM-45686) et le pilote I2C maitre d'ESP-IDF.

#ifndef ICM_PORT_H_
#define ICM_PORT_H_

#include "esp_err.h"
#include "imu/inv_imu_defs.h"

#ifdef __cplusplus
extern "C"
{
#endif

// Mumo V1.1 sur ESP32-C3 Super Mini : SDA = GPIO6, SCL = GPIO7, adresse 0x69 (jumper 4 ferme)
#define ICM_PIN_SDA   6
#define ICM_PIN_SCL   7
#define ICM_I2C_ADDR  0x69
#define ICM_I2C_HZ    400000

// Echelles choisies (voir icm_start)
#define ICM_ACCEL_FSR_G    16.0f
#define ICM_GYRO_FSR_DPS   2000.0f

// Ouvre le bus I2C, initialise l'IMU (reset logiciel inclus) et demarre accel + gyro
// en mode faible bruit a odr_hz (100, 200 ou 400).
esp_err_t icm_start(int odr_hz);

// Lit les registres de donnees (accel, gyro, temperature) en LSB bruts.
esp_err_t icm_read(inv_imu_sensor_data_t * data);

#ifdef __cplusplus
}
#endif

#endif  // ICM_PORT_H_
