// Transport micro-ROS sur le port USB-Serial/JTAG integre de l'ESP32-C3.
// Meme interface que esp32_serial_transport.h de l'exemple officiel
// int32_publisher_custom_transport (micro_ros_espidf_component, branche humble).

#ifndef USJ_TRANSPORT_H_
#define USJ_TRANSPORT_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

struct uxrCustomTransport;

bool usj_transport_open(struct uxrCustomTransport * transport);
bool usj_transport_close(struct uxrCustomTransport * transport);
size_t usj_transport_write(struct uxrCustomTransport * transport, const uint8_t * buf, size_t len, uint8_t * err);
size_t usj_transport_read(struct uxrCustomTransport * transport, uint8_t * buf, size_t len, int timeout, uint8_t * err);

#ifdef __cplusplus
}
#endif

#endif  // USJ_TRANSPORT_H_
