#!/bin/bash
# Flashe le firmware compile sur les ESP des mains, sans les debrancher du robot.
# Usage : ./flash_firmware.sh            -> tous les ESP de config.sh
#         ./flash_firmware.sh <MAC> ...  -> seulement ceux-la (ex. 14:63:93:C1:86:6C)
# Les agents occupent les ports serie : ils sont arretes pendant le flash puis relances.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
source "$HERE/config.sh"

MACS=("$@")
[ ${#MACS[@]} -eq 0 ] && MACS=("${HAND_MACS[@]}")

if [ ! -d "$ESPTOOL_DIR/esptool" ]; then
    /usr/bin/python3 -m pip install -q --target "$ESPTOOL_DIR" esptool
fi
esptool() { PYTHONPATH="$ESPTOOL_DIR" /usr/bin/python3 -m esptool "$@"; }

for mac in "${MACS[@]}"; do
    docker stop "$(agent_name "$mac")" > /dev/null 2>&1 || true
done

cd "$FW_DIR/build"
for mac in "${MACS[@]}"; do
    port="$(esp_port "$mac")"
    echo "== flash $mac ($port)"
    for i in $(seq 1 30); do [ -e "$port" ] && break; sleep 0.2; done
    esptool --chip esp32c3 -p "$port" -b 460800 --before default_reset --after hard_reset \
        write_flash @flash_args
    sleep 2
done

for mac in "${MACS[@]}"; do
    docker start "$(agent_name "$mac")" > /dev/null 2>&1 || echo "agent $(agent_name "$mac") absent : lancer start_agents.sh"
done
