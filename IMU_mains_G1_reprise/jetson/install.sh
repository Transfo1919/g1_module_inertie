#!/bin/bash
# Installation sur le Jetson (une seule fois) : espace de travail, composant micro-ROS,
# image de compilation et image de l'agent.
# Usage : copier tout le dossier IMU_mains_G1_reprise sur le Jetson, puis lancer ./jetson/install.sh
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
source "$HERE/config.sh"

mkdir -p "$WORKDIR"
if [ ! -d "$WORKDIR/micro_ros_espidf_component" ]; then
    git clone -b humble https://github.com/micro-ROS/micro_ros_espidf_component.git "$WORKDIR/micro_ros_espidf_component"
    # Version validee le 2026-11-03 :
    git -C "$WORKDIR/micro_ros_espidf_component" checkout 4ddd8c2
fi

# Sources du firmware
mkdir -p "$FW_DIR"
cp -r "$HERE/../firmware/imu_main_microros/." "$FW_DIR/"

docker pull espressif/idf:release-v5.4
docker build -t "$IDF_IMAGE" -f "$HERE/Dockerfile.idf" "$HERE"
docker pull "$AGENT_IMAGE"
echo "Installation terminee. Etapes suivantes : build_firmware.sh, flash_firmware.sh, start_agents.sh"
