# Pilote C officiel TDK InvenSense pour l'ICM-45686 (BSD-3, voir LICENSE),
# repris tel quel de tdk-invn-oss/motion.arduino.ICM45686 v1.1.8 (dossiers src/imu et src/Invn).
file(GLOB TDK_IMU_SRCS "imu/*.c")
idf_component_register(SRCS ${TDK_IMU_SRCS}
                       INCLUDE_DIRS ".")
