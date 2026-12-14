// Transport micro-ROS sur le port USB-Serial/JTAG integre de l'ESP32-C3.
// Adapte de esp32_serial_transport.c (exemple officiel int32_publisher_custom_transport) :
// le pilote UART est remplace par le pilote usb_serial_jtag d'ESP-IDF.

#include <uxr/client/transport.h>

#include "driver/usb_serial_jtag.h"
#include "freertos/FreeRTOS.h"

#include "usj_transport.h"

#define USJ_BUFFER_SIZE (1024)

static bool driver_installed = false;

bool usj_transport_open(struct uxrCustomTransport * transport)
{
    (void) transport;
    if (!driver_installed) {
        usb_serial_jtag_driver_config_t config = {
            .tx_buffer_size = USJ_BUFFER_SIZE,
            .rx_buffer_size = USJ_BUFFER_SIZE,
        };
        driver_installed = usb_serial_jtag_driver_install(&config) == ESP_OK;
    }
    return driver_installed;
}

bool usj_transport_close(struct uxrCustomTransport * transport)
{
    // Le pilote reste installe : l'hote garde le port ouvert entre deux sessions
    (void) transport;
    return true;
}

size_t usj_transport_write(struct uxrCustomTransport * transport, const uint8_t * buf, size_t len, uint8_t * err)
{
    (void) transport;
    (void) err;
    const int written = usb_serial_jtag_write_bytes(buf, len, pdMS_TO_TICKS(20));
    return written < 0 ? 0 : (size_t) written;
}

size_t usj_transport_read(struct uxrCustomTransport * transport, uint8_t * buf, size_t len, int timeout, uint8_t * err)
{
    (void) transport;
    (void) err;
    const int received = usb_serial_jtag_read_bytes(buf, len, pdMS_TO_TICKS(timeout));
    return received < 0 ? 0 : (size_t) received;
}
