idf_component_register(SRCS main.c usj_transport.c icm_port.c
                       INCLUDE_DIRS ""
                       REQUIRES esp_driver_usb_serial_jtag esp_driver_i2c esp_timer efuse icm45686_tdk)
