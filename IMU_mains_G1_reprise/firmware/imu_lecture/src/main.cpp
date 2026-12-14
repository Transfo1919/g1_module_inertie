// Lecture accelerometre + gyroscope de l'ICM-45686 (SlimeVR Mumo V1.1)
// ESP32-C3 Super Mini : SDA = GPIO6, SCL = GPIO7, adresse 0x69 (jumper 4 ferme -> LSB = 1)
#include <Arduino.h>
#include <Wire.h>
#include "ICM45686.h"

static const int PIN_SDA = 6;
static const int PIN_SCL = 7;

static const uint16_t ODR_HZ = 100;
static const uint16_t ACCEL_FSR_G = 16;
static const uint16_t GYRO_FSR_DPS = 2000;

ICM456xx IMU(Wire, 1);

void setup() {
  Serial.begin(115200);
  delay(2000);

  Wire.setPins(PIN_SDA, PIN_SCL);
  int ret = IMU.begin();
  if (ret != 0) {
    Serial.printf("IMU.begin() a echoue (code %d)\n", ret);
    while (true) delay(1000);
  }
  IMU.startAccel(ODR_HZ, ACCEL_FSR_G);
  IMU.startGyro(ODR_HZ, GYRO_FSR_DPS);
  delay(100);
  Serial.println("ICM-45686 pret : ax ay az [g] | gx gy gz [dps] | |a| [g] | T [C]");
}

void loop() {
  inv_imu_sensor_data_t d;
  if (IMU.getDataFromRegisters(d) != 0) {
    Serial.println("erreur de lecture");
    delay(500);
    return;
  }
  const float ka = ACCEL_FSR_G / 32768.0f;
  const float kg = GYRO_FSR_DPS / 32768.0f;
  float ax = d.accel_data[0] * ka, ay = d.accel_data[1] * ka, az = d.accel_data[2] * ka;
  float gx = d.gyro_data[0] * kg, gy = d.gyro_data[1] * kg, gz = d.gyro_data[2] * kg;
  float norm = sqrtf(ax * ax + ay * ay + az * az);
  float temp = d.temp_data / 128.0f + 25.0f;
  Serial.printf("%+6.3f %+6.3f %+6.3f | %+8.2f %+8.2f %+8.2f | %5.3f | %5.1f\n",
                ax, ay, az, gx, gy, gz, norm, temp);
  delay(100);
}
