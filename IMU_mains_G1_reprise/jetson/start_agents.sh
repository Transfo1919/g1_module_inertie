#!/bin/bash
# (Re)cree un agent micro-ROS serie par ESP. Les conteneurs redemarrent avec le Jetson.
# /dev est monte dans le conteneur (au lieu de --device, qui refuse les ':' du chemin by-id) et
# seuls les ports ttyACM (majeur 166) sont autorises : l'agent suit toujours le bon ESP.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
source "$HERE/config.sh"

for mac in "${HAND_MACS[@]}"; do
    name="$(agent_name "$mac")"
    docker rm -f "$name" > /dev/null 2>&1 || true
    docker run -d --name "$name" --restart unless-stopped --net=host \
        -v /dev:/dev --device-cgroup-rule='c 166:* rmw' \
        "$AGENT_IMAGE" serial --dev "$(esp_port "$mac")" -b 115200 -v4 > /dev/null
    echo "agent $name lance pour $mac"
done
sleep 5
docker ps --filter name=uros_hand --format "{{.Names}}  {{.Status}}"
