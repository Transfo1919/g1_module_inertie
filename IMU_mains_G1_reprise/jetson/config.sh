# Configuration commune des scripts (a sourcer, pas a executer).

# Espace de travail sur le Jetson : composant micro-ROS + projet firmware cote a cote
# (main/idf_component.yml du firmware pointe vers ../../micro_ros_espidf_component).
WORKDIR="$HOME/imu_mains"
FW_DIR="$WORKDIR/imu_main_microros"

# Image Docker de compilation (ESP-IDF officiel + dependances micro-ROS)
IDF_IMAGE="imu-idf:5.4"
# Image officielle de l'agent micro-ROS (Humble : l'agent Foxy plante sur le CycloneDDS du robot)
AGENT_IMAGE="microros/micro-ros-agent:humble"

# Un ESP32-C3 par main : MAC (= numero de serie USB) et nom ROS.
# Le nom ROS est fixe dans le firmware (table HANDS de main/main.c) ; garder les deux en coherence.
HAND_MACS=("14:63:93:C1:86:6C" "14:63:93:C2:B3:5C")
HAND_NAMES=("hand_left" "hand_right")

# esptool installe hors du Python systeme (python3-venv absent sur le Jetson)
ESPTOOL_DIR="/tmp/esptool_pkgs"

esp_port() {
    echo "/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_$1-if00"
}

agent_name() {
    # uros_hand_c1866c pour 14:63:93:C1:86:6C
    echo "uros_hand_$(echo "$1" | tr -d ':' | tr 'A-F' 'a-f' | tail -c 7)"
}
