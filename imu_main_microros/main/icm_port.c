// Liaison entre le pilote C officiel TDK (ICM-45686) et le pilote I2C maitre d'ESP-IDF.
// Reprend la sequence de ICM456xx::begin() / startAccel() / startGyro() de la bibliotheque
// Arduino officielle (tdk-invn-oss/motion.arduino.ICM45686 v1.1.8).

#include <stdlib.h>
#include <string.h>

#include "driver/i2c_master.h"
#include "esp_rom_sys.h"
#include "imu/inv_imu_driver_advanced.h"

#include "icm_port.h"

#define I2C_TIMEOUT_MS 20

static i2c_master_bus_handle_t bus;
static i2c_master_dev_handle_t dev;
static inv_imu_device_t icm;

static int i2c_read(void * context, uint8_t reg, uint8_t * buf, uint32_t len)
{
    (void) context;
    return i2c_master_transmit_receive(dev, &reg, 1, buf, len, I2C_TIMEOUT_MS) == ESP_OK ? 0 : -1;
}

static int i2c_write(void * context, uint8_t reg, const uint8_t * buf, uint32_t len)
{
    (void) context;
    // Registre + donnees dans une seule transaction
    uint8_t stack_buf[33];
    uint8_t * frame = (len + 1 <= sizeof(stack_buf)) ? stack_buf : malloc(len + 1);
    if (frame == NULL) {
        return -1;
    }
    frame[0] = reg;
    memcpy(&frame[1], buf, len);
    const esp_err_t err = i2c_master_transmit(dev, frame, len + 1, I2C_TIMEOUT_MS);
    if (frame != stack_buf) {
        free(frame);
    }
    return err == ESP_OK ? 0 : -1;
}

static void sleep_us(uint32_t us)
{
    esp_rom_delay_us(us);
}

static accel_config0_accel_odr_t accel_odr(int odr_hz)
{
    switch (odr_hz) {
    case 400: return ACCEL_CONFIG0_ACCEL_ODR_400_HZ;
    case 200: return ACCEL_CONFIG0_ACCEL_ODR_200_HZ;
    default:  return ACCEL_CONFIG0_ACCEL_ODR_100_HZ;
    }
}

static gyro_config0_gyro_odr_t gyro_odr(int odr_hz)
{
    switch (odr_hz) {
    case 400: return GYRO_CONFIG0_GYRO_ODR_400_HZ;
    case 200: return GYRO_CONFIG0_GYRO_ODR_200_HZ;
    default:  return GYRO_CONFIG0_GYRO_ODR_100_HZ;
    }
}

esp_err_t icm_start(int odr_hz)
{
    if (bus == NULL) {
        const i2c_master_bus_config_t bus_config = {
            .i2c_port = I2C_NUM_0,
            .sda_io_num = ICM_PIN_SDA,
            .scl_io_num = ICM_PIN_SCL,
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt = 7,
            .flags.enable_internal_pullup = false,  // pull-ups 4,7 kOhm du Mumo (jumpers 1 et 2)
        };
        esp_err_t err = i2c_new_master_bus(&bus_config, &bus);
        if (err != ESP_OK) {
            return err;
        }
        const i2c_device_config_t dev_config = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = ICM_I2C_ADDR,
            .scl_speed_hz = ICM_I2C_HZ,
        };
        err = i2c_master_bus_add_device(bus, &dev_config, &dev);
        if (err != ESP_OK) {
            return err;
        }
    }
    // Libere un IMU qui maintiendrait SDA a 0 (transaction interrompue par un reset de l'ESP)
    i2c_master_bus_reset(bus);

    memset(&icm, 0, sizeof(icm));
    icm.transport.context = NULL;
    icm.transport.read_reg = i2c_read;
    icm.transport.write_reg = i2c_write;
    icm.transport.serif_type = UI_I2C;
    icm.transport.sleep_us = sleep_us;

    int rc = inv_imu_adv_init(&icm);
    rc |= inv_imu_set_accel_fsr(&icm, ACCEL_CONFIG0_ACCEL_UI_FS_SEL_16_G);
    rc |= inv_imu_set_accel_frequency(&icm, accel_odr(odr_hz));
    rc |= inv_imu_set_accel_mode(&icm, PWR_MGMT0_ACCEL_MODE_LN);
    rc |= inv_imu_set_gyro_fsr(&icm, GYRO_CONFIG0_GYRO_UI_FS_SEL_2000_DPS);
    rc |= inv_imu_set_gyro_frequency(&icm, gyro_odr(odr_hz));
    rc |= inv_imu_set_gyro_mode(&icm, PWR_MGMT0_GYRO_MODE_LN);
    return rc == 0 ? ESP_OK : ESP_FAIL;
}

esp_err_t icm_read(inv_imu_sensor_data_t * data)
{
    return inv_imu_get_register_data(&icm, data) == 0 ? ESP_OK : ESP_FAIL;
}
