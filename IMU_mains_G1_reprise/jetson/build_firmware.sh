#!/bin/bash
# Compile le firmware dans Docker. La premiere compilation construit aussi la
# bibliotheque micro-ROS (10 a 20 min) ; les suivantes prennent environ 1 min.
# Apres une modification du code sur un autre poste : recopier firmware/imu_main_microros
# dans $FW_DIR (ou relancer install.sh) avant de compiler.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
source "$HERE/config.sh"

docker run --rm -v "$WORKDIR":/work -w /work/imu_main_microros "$IDF_IMAGE" bash -c '
    set -e
    . $IDF_PATH/export.sh > /dev/null 2>&1
    git config --global --add safe.directory "*"
    [ -f sdkconfig ] || idf.py set-target esp32c3
    idf.py build
    chown -R '"$(id -u):$(id -g)"' /work
'
ls -l "$FW_DIR/build/imu_main.bin"
