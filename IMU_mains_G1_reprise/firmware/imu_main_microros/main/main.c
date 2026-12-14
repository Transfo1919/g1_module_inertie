// IMU de main du Unitree G1 : ICM-45686 (SlimeVR Mumo V1.1) sur ESP32-C3 Super Mini,
// publie sensor_msgs/Imu via micro-ROS sur le port USB-Serial/JTAG (agent serie sur le Jetson).
//
// Le meme firmware sert pour les deux mains : le nom (namespace ROS, frame_id) est deduit
// de l'adresse MAC de l'ESP (table HANDS). Topic publie : /g1/<nom>/imu
//
// Gestion de la connexion reprise du schema officiel de reconnexion micro-ROS
// (WAITING_AGENT -> AGENT_AVAILABLE -> AGENT_CONNECTED -> AGENT_DISCONNECTED).

#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_mac.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <rcl/error_handling.h>
#include <rcl/rcl.h>
#include <rclc/rclc.h>
#include <rmw_microros/rmw_microros.h>
#include <rmw_microxrcedds_c/config.h>
#include <sensor_msgs/msg/imu.h>

#include "icm_port.h"
#include "usj_transport.h"

#define PUBLISH_HZ        100   // frequence de publication
#define IMU_ODR_HZ        200   // frequence interne du capteur (> PUBLISH_HZ : donnee toujours fraiche)
#define PING_PERIOD_MS    1000  // verification que l'agent est toujours la
#define TIME_SYNC_PERIOD_MS 10000

#define GRAVITY      9.80665
#define DEG_TO_RAD   (3.14159265358979323846 / 180.0)

// Variances mesurees au repos le 2026-09-28 (bruit ~ +/-0,002 g et +/-0,1 deg/s)
#define ACCEL_VARIANCE  (0.02 * 0.02)            // (m/s^2)^2
#define GYRO_VARIANCE   (0.0017 * 0.0017)        // (rad/s)^2

static const char * TAG = "imu_main";

#define RCCHECK(fn) { rcl_ret_t rc_ = (fn); if (rc_ != RCL_RET_OK) { \
    ESP_LOGW(TAG, "echec ligne %d : %d", __LINE__, (int) rc_); return false; } }

typedef enum { WAITING_AGENT, AGENT_AVAILABLE, AGENT_CONNECTED, AGENT_DISCONNECTED } agent_state_t;

// Main de chaque ESP (identifiee le 2026-11-03 en bougeant la main gauche)
static const struct {
    uint8_t mac_tail[3];
    const char * name;
} HANDS[] = {
    { { 0xc1, 0x86, 0x6c }, "hand_left" },   // 14:63:93:C1:86:6C
    { { 0xc2, 0xb3, 0x5c }, "hand_right" },  // 14:63:93:C2:B3:5C
};

static char hand_name[16];   // ex. "hand_left" (ou "hand_<mac>" pour un ESP inconnu)
static char frame_id[24];    // ex. "hand_left_imu"

static rclc_support_t support;
static rcl_node_t node;
static rcl_publisher_t publisher;
static sensor_msgs__msg__Imu msg;

static bool create_entities(void)
{
    rcl_allocator_t allocator = rcl_get_default_allocator();
    RCCHECK(rclc_support_init(&support, 0, NULL, &allocator));

    char ns[24];
    snprintf(ns, sizeof(ns), "g1/%s", hand_name);
    RCCHECK(rclc_node_init_default(&node, "imu_node", ns, &support));
    RCCHECK(rclc_publisher_init_best_effort(&publisher, &node,
        ROSIDL_GET_MSG_TYPE_SUPPORT(sensor_msgs, msg, Imu), "imu"));

    // Horloge de l'agent (Jetson) pour les timestamps
    rmw_uros_sync_session(1000);
    return true;
}

static void destroy_entities(void)
{
    rmw_context_t * rmw_context = rcl_context_get_rmw_context(&support.context);
    (void) rmw_uros_set_context_entity_destroy_session_timeout(rmw_context, 0);

    (void) rcl_publisher_fini(&publisher, &node);
    (void) rcl_node_fini(&node);
    (void) rclc_support_fini(&support);
}

static void init_message(void)
{
    memset(&msg, 0, sizeof(msg));
    msg.header.frame_id.data = frame_id;
    msg.header.frame_id.size = strlen(frame_id);
    msg.header.frame_id.capacity = sizeof(frame_id);

    // Pas d'orientation calculee : convention sensor_msgs/Imu
    msg.orientation_covariance[0] = -1.0;
    for (int i = 0; i < 3; i++) {
        msg.angular_velocity_covariance[4 * i] = GYRO_VARIANCE;
        msg.linear_acceleration_covariance[4 * i] = ACCEL_VARIANCE;
    }
}

static void publish_sample(void)
{
    inv_imu_sensor_data_t d;
    if (icm_read(&d) != ESP_OK) {
        return;
    }
    const int64_t ns = rmw_uros_epoch_synchronized() ? rmw_uros_epoch_nanos() : 0;
    msg.header.stamp.sec = (int32_t) (ns / 1000000000LL);
    msg.header.stamp.nanosec = (uint32_t) (ns % 1000000000LL);

    const double ka = ICM_ACCEL_FSR_G / 32768.0 * GRAVITY;
    const double kg = ICM_GYRO_FSR_DPS / 32768.0 * DEG_TO_RAD;
    msg.linear_acceleration.x = d.accel_data[0] * ka;
    msg.linear_acceleration.y = d.accel_data[1] * ka;
    msg.linear_acceleration.z = d.accel_data[2] * ka;
    msg.angular_velocity.x = d.gyro_data[0] * kg;
    msg.angular_velocity.y = d.gyro_data[1] * kg;
    msg.angular_velocity.z = d.gyro_data[2] * kg;

    (void) rcl_publish(&publisher, &msg, NULL);
}

static void micro_ros_task(void * arg)
{
    (void) arg;
    agent_state_t state = WAITING_AGENT;
    const TickType_t period = pdMS_TO_TICKS(1000 / PUBLISH_HZ);
    TickType_t last_wake = xTaskGetTickCount();
    int64_t last_ping_ms = 0;
    int64_t last_sync_ms = 0;

    while (1) {
        const int64_t now_ms = (int64_t) xTaskGetTickCount() * portTICK_PERIOD_MS;
        switch (state) {
        case WAITING_AGENT:
            state = (rmw_uros_ping_agent(100, 1) == RMW_RET_OK) ? AGENT_AVAILABLE : WAITING_AGENT;
            if (state == WAITING_AGENT) {
                vTaskDelay(pdMS_TO_TICKS(500));
            }
            break;
        case AGENT_AVAILABLE:
            if (create_entities()) {
                state = AGENT_CONNECTED;
                last_ping_ms = last_sync_ms = now_ms;
                last_wake = xTaskGetTickCount();
                ESP_LOGW(TAG, "connecte a l'agent, publication sur /g1/%s/imu", hand_name);
            } else {
                destroy_entities();
                state = WAITING_AGENT;
            }
            break;
        case AGENT_CONNECTED:
            publish_sample();
            if (now_ms - last_sync_ms >= TIME_SYNC_PERIOD_MS) {
                rmw_uros_sync_session(50);
                last_sync_ms = now_ms;
            }
            if (now_ms - last_ping_ms >= PING_PERIOD_MS) {
                last_ping_ms = now_ms;
                if (rmw_uros_ping_agent(50, 3) != RMW_RET_OK) {
                    state = AGENT_DISCONNECTED;
                    break;
                }
            }
            vTaskDelayUntil(&last_wake, period);
            break;
        case AGENT_DISCONNECTED:
            ESP_LOGW(TAG, "agent perdu, reconnexion");
            destroy_entities();
            state = WAITING_AGENT;
            break;
        }
    }
}

void app_main(void)
{
    uint8_t mac[6];
    esp_efuse_mac_get_default(mac);
    snprintf(hand_name, sizeof(hand_name), "hand_%02x%02x%02x", mac[3], mac[4], mac[5]);
    for (size_t i = 0; i < sizeof(HANDS) / sizeof(HANDS[0]); i++) {
        if (memcmp(&mac[3], HANDS[i].mac_tail, 3) == 0) {
            snprintf(hand_name, sizeof(hand_name), "%s", HANDS[i].name);
        }
    }
    snprintf(frame_id, sizeof(frame_id), "%s_imu", hand_name);
    init_message();

    // L'IMU doit repondre avant de se connecter (relance toutes les 0,5 s sinon)
    while (icm_start(IMU_ODR_HZ) != ESP_OK) {
        ESP_LOGW(TAG, "ICM-45686 introuvable, nouvel essai");
        vTaskDelay(pdMS_TO_TICKS(500));
    }

#if defined(RMW_UXRCE_TRANSPORT_CUSTOM)
    rmw_uros_set_custom_transport(
        true,  // transport "framed" (flux serie)
        NULL,
        usj_transport_open,
        usj_transport_close,
        usj_transport_write,
        usj_transport_read);
#else
#error micro-ROS transports misconfigured
#endif

    xTaskCreate(micro_ros_task, "uros_task", CONFIG_MICRO_ROS_APP_STACK, NULL,
                CONFIG_MICRO_ROS_APP_TASK_PRIO, NULL);
}
