# Projet : IMU sur chaque main du Unitree G1 (synchronisé avec le LiDAR)

Document de reprise pour Claude Code. Il résume les décisions prises, ce qui est vérifié, ce qui ne l'est pas, et le plan.

> **Pour reprendre le projet**, partir du dossier [`IMU_mains_G1_reprise/`](IMU_mains_G1_reprise/README.md) : README à jour, code du firmware et scripts du Jetson. Ce document-ci est l'historique détaillé des essais.

## Objectif

Ajouter un IMU par main sur un Unitree G1 et publier ses données en `sensor_msgs/Imu` sur le réseau ROS2/DDS du robot, avec des timestamps cohérents avec ceux du LiDAR Livox Mid-360, pour pouvoir fusionner les flux.

Usage final : **à confirmer** (apprentissage par imitation, téléopération, détection de contact ou SLAM). Cela influence la fréquence d'échantillonnage et l'emplacement du capteur.

## Matériel

| Élément | Détail |
|---|---|
| Robot | Unitree G1 (EDU, Jetson Orin NX embarqué) |
| Mains | Inspire Robots RH56E2, **sans IMU intégré** (6 capteurs de force, 5 ou 17 capteurs tactiles), alim 24 V, RS485/CAN/Modbus TCP |
| IMU | SlimeVR Mumo Breakout Module V1.1 (ICM-45686 6 axes + QMC6309 magnétomètre) |
| Microcontrôleur | ESP32-C3 Super Mini (RISC-V, un seul cœur, Wi-Fi + BLE) |

## Ce qui est vérifié

- Le G1 utilise CycloneDDS, compatible ROS2 (`unitree_sdk2`, `unitree_ros2`). Les mains et le LiDAR Livox sont traités comme des périphériques tiers.
- Le module Mumo : horloge intégrée de 32,768 kHz, adresse I2C 0x69 par défaut (0x68 avec le pont de soudure SD0), pull-ups I2C déconnectables par ponts de soudure pour le SPI, broche 7 de l'IMU volontairement non connectée.
- **Sur la V1.1, pour l'utiliser en I2C avec un ESP, les jumpers 1 à 4 doivent être fermés, chacun individuellement** (d'après le [schéma V1.1](https://docs.slimevr.dev/files/mumo-schematic-1.1.pdf) : 1 = pull-up SCL, 2 = pull-up SDA, 3 = pull-up CS, qui force le mode I2C, 4 = pull-up SD0, qui donne l'adresse 0x69). Les jumpers 5 à 8 (bus auxiliaire du magnétomètre) et 9 (SD0 relié à GND) restent ouverts.
- Brochage du Mumo V1.1 : rangée du haut (J1) = OSDO, +3V3, GND, SCL, SDA, CS, SD0 ; rangée du bas (J2) = OCS, CLK, INT1, SCX, SDX, CLK_CTL.
- **Test matériel validé (2026-09-28)** : ICM-45686 détecté en I2C à 0x69, WHO_AM_I (0x72) = 0xE9, sur ESP32-C3 Super Mini avec **SDA = GPIO6, SCL = GPIO7**, à 100 kHz. Firmware de test : `test_i2c/` (PlatformIO, port COM7).
- **Pièges rencontrés** :
  - l'ICM-45686 se verrouille sur un protocole (I2C, SPI ou I3C) après des trames invalides, et seule une coupure d'alimentation le débloque (reset ou flash de l'ESP insuffisants). Ne pas scanner les adresses réservées 0x00-0x07 et 0x78-0x7F (0x7E = diffusion I3C), ni inverser SDA/SCL ;
  - si SDA reste à 0 au repos, c'est l'IMU qui bloque le bus : débrancher l'USB 5 à 10 s ;
  - éviter GPIO8 (LED bleue intégrée) et GPIO9 (bouton BOOT) sur le Super Mini, qui sont des broches de démarrage. Le projet [NadeshikoSlimeVR](https://github.com/Aeurias/NadeshikoSlimeVR/tree/ESP32-C3-Supermini) utilise le même couple Mumo + C3 Super Mini sur GPIO6/7 (INT sur GPIO5).
- Le firmware officiel [SlimeVR-Tracker-ESP](https://github.com/SlimeVR/SlimeVR-Tracker-ESP) a un pilote ICM-45686 (`src/sensors/softfusion/drivers/icm45686.h`, `icm45base.h`), utilisable comme référence pour l'initialisation et la lecture du FIFO.
- Pas de fusion de capteurs embarquée dans l'ICM-45686 (contrairement au BNO085). Il faut publier le brut et fusionner côté Jetson, ou fusionner sur l'ESP.
- micro-ROS : le composant ESP-IDF officiel (`micro_ros_espidf_component`) supporte l'ESP32-C3, en Wi-Fi, UART ou USB-CDC.

## Ce qui n'est PAS vérifié (risques)

1. **micro-ROS sur C3 via Arduino/PlatformIO.** La lib précompilée `micro_ros_arduino` échoue à l'édition de liens sur C3 (lib incompatible RISC-V). `micro_ros_platformio` gère le transport Wi-Fi et compile depuis les sources, mais aucune confirmation C3 trouvée.
2. ~~**Pilote ICM-45686 en I2C.**~~ Communication I2C validée (voir plus haut). Reste à valider la lecture continue des données (bibliothèque TDK `tdk-invn-oss/motion.arduino.ICM45686` ou pilote SlimeVR). Le plan B en SPI n'est plus nécessaire.
3. **Magnétomètre.** Les servos de la RH56E2 et les moteurs du G1 vont probablement le perturber. Prévoir une fusion 6 axes sans magnétomètre pour les mains, à valider en test.
4. **Pas de pilote ICM-45686 identifié pour ESP-IDF** : à chercher (driver C de TDK ou accès direct aux registres).
5. ~~**Câblage des pins I2C du C3 Super Mini.**~~ Retenu : SDA = GPIO6, SCL = GPIO7 (GPIO8/9 abandonnés, voir les pièges plus haut).

## Plan

1. ~~**Test matériel d'abord**~~ : fait le 2026-09-28, ICM-45686 OK à 0x69. Prochaine étape : lire l'accéléromètre et le gyroscope en continu.
2. **Firmware micro-ROS** :
   - Tentative rapide en PlatformIO (`board = esp32-c3-devkitm-1`, `framework = arduino`, `board_microros_transport = wifi`, lib `micro_ros_platformio`). Si la compilation échoue sur C3, passer à l'étape suivante.
   - Voie officielle : ESP-IDF + `micro_ros_espidf_component`.
3. **Publication** : `sensor_msgs/Imu` (vitesse angulaire + accélération, `orientation_covariance[0] = -1` pour signaler l'absence d'orientation), en best-effort, sur un topic par main (ex. `/g1/hand_left/imu`, `/g1/hand_right/imu`).
4. **Timestamps** : utiliser la synchronisation d'horloge micro-ROS avec l'agent (Jetson), puis vérifier l'alignement réel avec le topic du LiDAR (`ros2 topic hz`, `ros2 topic echo`). Un décalage de plusieurs secondes entre timestamps ROS a été signalé sur un robot Unitree dans une config : à contrôler.
5. **Agent micro-ROS** sur le Jetson : `ros2 run micro_ros_agent micro_ros_agent udp4 --port 8888`, dans le même domaine ROS2 que le reste.
6. **Repère spatial** : transformation statique (`tf2_ros static_transform_publisher`) entre le repère de la main et celui du LiDAR, selon l'URDF du G1 (`g1_description`) et la position réelle du capteur.
7. **Fusion** : côté Jetson (ex. `imu_filter_madgwick`), avec `message_filters` en synchronisation approximative si besoin.

## Jetson du G1 (relevé le 2026-09-28)

- Accès SSH depuis le PC : `ssh -p 2222 unitree@192.168.1.171` (le port 22 est fermé à cette adresse). Mot de passe : demander à l'utilisateur, ne pas l'écrire ici.
- Ubuntu 20.04.6, JetPack 5.1.1 (L4T R35.3.1), aarch64. **ROS2 Foxy** (et ROS1 Noetic), Docker disponible.
- Interfaces : `eth0` 192.168.123.164 (réseau interne du robot), `wlan0` 192.168.0.128 (Wi-Fi `box Wi-Fi`, même sous-réseau que le PC).
- Environnement ROS2 qui fonctionne : `source /opt/ros/foxy/setup.bash && source ~/cyclonedds_ws/install/setup.bash`, `RMW_IMPLEMENTATION=rmw_cyclonedds_cpp`, `CYCLONEDDS_URI=~/cyclonedds_ws/cyclonedds.xml` (eth0 + wlan0). Sans le `cyclonedds_ws`, la CycloneDDS de Foxy refuse ce fichier de config. `ROS_DOMAIN_ID` non défini (donc 0).
- Horloge synchronisée par NTP.
- Pas de micro-ROS ni d'`imu_tools` installés.
- **Aucun topic LiDAR brut** (`/livox/...`) : seuls `/unitree/slam_mapping/points` et `/unitree/slam_relocation/points` existent, et ils ne publient que quand le SLAM Unitree tourne. Aucun message n'a été reçu lors du relevé. Topics IMU du robot : `/lowstate`, `/secondary_imu`, `/lowstate_doubleimu`.

## État au 2026-09-28 (fin de session) — micro-ROS

**Fait et validé**
- Lecture de l'ICM-45686 en continu avec la bibliothèque officielle TDK (`tdk-invn-oss/ICM45686` 1.1.8) : projet `imu_lecture/` (PlatformIO), 100 Hz, ±16 g, ±2000 °/s. Au repos : |a| = 1,005 g, biais gyro X ≈ +0,22 °/s, bruit ≈ ±0,002 g / ±0,1 °/s.
- `micro_ros_platformio` ne supporte ni l'ESP32-C3 ni Foxy, donc on utilise la voie officielle **ESP-IDF v5.4.4 + `micro_ros_espidf_component` (branche humble)**, installée dans **WSL Ubuntu 22.04** (`~/esp/esp-idf`, `~/microros/micro_ros_espidf_component`). L'exemple `int32_publisher` compile pour l'esp32c3. On flashe depuis Windows avec esptool (COM7), à partir des binaires de `\\wsl.localhost\Ubuntu-22.04\home\utilisateur\microros\micro_ros_espidf_component\examples\int32_publisher\build`.
- La config locale de l'exemple est dans `sdkconfig.local` (identifiants Wi-Fi, donc hors dépôt) : Wi-Fi `box Wi-Fi`, agent `192.168.1.171:9999`, console `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y`, **`CONFIG_ESP_PHY_MAX_WIFI_TX_POWER=10`**.
- **ESP32-C3 Super Mini : réduire la puissance d'émission Wi-Fi** (10 dBm). À 20 dBm, la connexion échoue ou perd des paquets (défaut d'antenne connu).
- Agent sur le Jetson : conteneur Docker `microros_agent` (image officielle `microros/micro-ros-agent:humble`), `--net=host --restart unless-stopped`, `udp4 --port 9999 -v4`. Il **redémarre automatiquement** avec le Jetson. Pour l'arrêter : `docker stop microros_agent`.
- Une fois, l'ESP a publié plus de 100 messages et le topic `/freertos_int32_publisher` était visible depuis Foxy/CycloneDDS.

**Réseau (routeur Tenda)**
- Les clients 2,4 GHz (`box Wi-Fi`, BSSID xx:xx:xx:xx:xx:xx) **ne se voient pas entre eux**, même avec « AP isolation » désactivé : l'ESP ne peut pas joindre directement le Jetson (192.168.0.128). Un client 5 GHz (le PC) joint les deux.
- 192.168.1.171 est l'**adresse WAN du routeur**. Redirections actives : TCP 2222 → 192.168.0.128:22 (SSH) et UDP 9999 → 192.168.0.128:9999 (agent). L'ESP passe par ce relais du routeur.
- Autres réseaux visibles : `Tenda_VIP` (2,4 GHz) et `Tenda_VIP_5G`. Mot de passe différent, non testé.

**Problèmes ouverts**
1. **La session micro-ROS en Wi-Fi est instable** : elle se bloque souvent pendant la création des entités (participant ou topic créés, puis plus rien). En cause : les pertes de paquets sur le chemin ESP → routeur → Jetson.
2. **La réception des données par la CycloneDDS du robot n'est pas encore prouvée** (agent Fast DDS Humble vers Foxy/Cyclone). La découverte fonctionne. Les tests `ros2 topic echo` via SSH étaient faussés par la mémoire tampon Python : **toujours utiliser `PYTHONUNBUFFERED=1`**.
3. **L'agent Foxy (`microros/micro-ros-agent:foxy`) est exclu** : il plante (`bad_alloc`) au contact de la CycloneDDS du robot. Le `rmw_fastrtps_cpp` de Foxy fait de même (`ros2 topic echo` en `bad_alloc`).

**Décision à prendre à la reprise** : **passer l'ESP en USB sur le Jetson** (transport série micro-ROS, exemple officiel `int32_publisher_custom_transport_usbcdc` ou transport UART), ce qui supprime les problèmes de routeur et d'antenne et donne une meilleure latence pour la synchro avec le LiDAR. L'autre option est de rendre le client Wi-Fi tolérant aux pertes (nouvelles tentatives, délais plus longs). Dans les deux cas, il faut ensuite vérifier le point 2 avec `PYTHONUNBUFFERED=1 ros2 topic echo`.

## 2026-11-03 : deux capteurs branchés en USB sur le Jetson

| ESP32-C3 | MAC | Port sur le Jetson | Firmware | Mumo |
|---|---|---|---|---|
| n° 1 | 14:63:93:C1:86:6C | `/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_14:63:93:C1:86:6C-if00` (ttyACM0) | test micro-ROS `int32_publisher` (Wi-Fi) | OK (0x69) |
| n° 2 | 14:63:93:C2:B3:5C | `/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_14:63:93:C2:B3:5C-if00` (ttyACM1) | `test_i2c` | OK (0x69, WHO_AM_I 0xE9) |

- Main gauche ou droite : n° 1 (C1:86:6C) = **gauche**, n° 2 (C2:B3:5C) = **droite**.
- Un ESP32-C3 **neuf** (flash vide) redémarre en boucle toutes les ~2,5 s (`invalid header: 0xffffffff`, `rst:0x7 TG0WDT_SYS_RST`). Ce n'est pas une panne : il suffit de le flasher.
- **Flasher depuis le Jetson** (sans débrancher du robot) : esptool 4.12 est installé dans `/tmp/esptool_pkgs` (`pip --target` ; `python3-venv` est absent). Toujours cibler l'ESP par son chemin `/dev/serial/by-id/...` (et pas `ttyACMx`, qui peut changer). Exemple pour un firmware Arduino/PlatformIO :
  `PYTHONPATH=/tmp/esptool_pkgs python3 -m esptool --chip esp32c3 -p <by-id> -b 460800 write_flash --flash_mode dio --flash_freq 80m --flash_size 4MB 0x0 bootloader.bin 0x8000 partitions.bin 0xe000 boot_app0.bin 0x10000 firmware.bin`
  `/tmp` est vidé au redémarrage du Jetson : réinstaller esptool si besoin.
- L'utilisateur `unitree` est dans le groupe `dialout` : il peut lire les ports série sans sudo.

## 2026-11-03 : ✅ les deux IMU publient sur le robot (micro-ROS par USB)

**Résultat validé** (mesuré sur le Jetson avec ROS2 Foxy / CycloneDDS, configuration du robot) :

| Topic | ESP | Fréquence | \|a\| au repos | Réception − timestamp |
|---|---|---|---|---|
| `/g1/hand_left/imu` | 14:63:93:C1:86:6C | 100,0 Hz (dt 9,9-10,1 ms) | 1,004 g | 1,1 ms en moyenne, 2,6 ms max |
| `/g1/hand_right/imu` | 14:63:93:C2:B3:5C | 100,0 Hz (dt 9,9-10,1 ms) | 1,007 g | 1,1 ms en moyenne, 1,8 ms max |

Gauche et droite identifiées le 2026-11-03 en bougeant la main gauche (C1:86:6C jusqu'à 267 °/s, C2:B3:5C ≤ 48 °/s). La correspondance MAC → main est dans la table `HANDS` de `main/main.c`. Un ESP inconnu publie sur `/g1/hand_<3 derniers octets de la MAC>/imu`.

- Messages `sensor_msgs/Imu`, QoS **best effort** (à demander côté abonné, sinon rien n'est reçu : `ros2 topic echo --qos-reliability best_effort ...`). `frame_id` = `hand_left_imu` / `hand_right_imu`, `orientation_covariance[0] = -1` (pas d'orientation), covariances diagonales d'après le bruit mesuré.
- Timestamps = horloge du Jetson (synchronisation micro-ROS `rmw_uros_sync_session`, refaite toutes les 10 s).

**Firmware** : `imu_main_microros/` (ESP-IDF 5.4 + `micro_ros_espidf_component` humble). Un seul firmware pour les deux mains :
- pilote **officiel TDK** de l'ICM-45686 (`components/icm45686_tdk`, repris de la bibliothèque Arduino v1.1.8, BSD-3), relié au pilote I2C maître d'ESP-IDF (`main/icm_port.c`) : I2C 400 kHz, GPIO6/7, adresse 0x69, ±16 g, ±2000 °/s, capteur à 200 Hz, publication à 100 Hz ;
- transport micro-ROS **custom sur le port USB-Serial/JTAG** du C3 (`main/usj_transport.c`, adapté de l'exemple officiel `int32_publisher_custom_transport`). La console ESP-IDF est sur l'UART0 (GPIO21) pour ne pas polluer l'USB ;
- reconnexion automatique à l'agent (schéma officiel micro-ROS : ping, recréation des entités).

**Compilation et flash : tout se fait sur le Jetson** (la distribution WSL du PC a disparu) :
- Sources dans `~/imu_mains/imu_main_microros` et composant dans `~/imu_mains/micro_ros_espidf_component` (branche humble, commit 4ddd8c2).
- Image Docker `imu-idf:5.4` = `espressif/idf:release-v5.4` + dépendances Python micro-ROS (`~/imu_mains/Dockerfile.idf`).
- Compiler : `docker run --rm -v ~/imu_mains:/work -w /work/imu_main_microros imu-idf:5.4 bash -c '. $IDF_PATH/export.sh && idf.py build'`, puis `sudo chown -R unitree: ~/imu_mains` si besoin (le conteneur écrit en root).
- Flasher (esptool dans `/tmp/esptool_pkgs`, à réinstaller après un redémarrage) : `cd ~/imu_mains/imu_main_microros/build && PYTHONPATH=/tmp/esptool_pkgs python3 -m esptool --chip esp32c3 -p /dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_<MAC>-if00 -b 460800 --before default_reset --after hard_reset write_flash @flash_args`.
- Après modification du code sur le PC : renvoyer le dossier vers le Jetson (SFTP) avant de compiler.

**Agents micro-ROS** : un conteneur par ESP, `uros_hand_c1866c` et `uros_hand_c2b35c` (image `microros/micro-ros-agent:humble`, `serial --dev /dev/serial/by-id/...-<MAC>-if00`, `--net=host --restart unless-stopped`, `-v /dev:/dev --device-cgroup-rule='c 166:* rmw'`, car `--device` refuse les `:` du chemin by-id). L'ancien agent Wi-Fi `microros_agent` (UDP 9999) a été supprimé.
- L'agent Fast DDS Humble → CycloneDDS Foxy du robot **fonctionne** : le problème ouvert n° 2 de septembre venait des tests `echo` faussés (mémoire tampon et QoS).

**Routeur** : la redirection UDP 9999 a été supprimée le 2026-11-03. Il reste TCP 2222 → 192.168.0.128:22 (SSH du Jetson) et TCP 8055 → 192.168.0.130:80 (hors projet).

**Note** : l'ICM-45686 a bien une fusion embarquée (eDMP « GAF », game rotation vector, utilisée par la bibliothèque TDK). Ça contredit la ligne « pas de fusion embarquée » plus haut. Option possible plus tard pour publier une orientation calculée par le capteur.

## Contraintes physiques

- Espace très limité sur la main : montage au dos de la main ou sur l'avant-bras près du poignet (moins de vibrations, plus de place).
- La main est en 24 V : prévoir un régulateur vers 3,3 V si l'alim du montage est prise sur ce circuit.

## Préférences de travail

- Avant de proposer une procédure d'installation ou de configuration d'un outil ML/AI, chercher sur le web s'il existe un notebook Colab officiel ou une procédure officielle, et l'utiliser telle quelle. Ne proposer une procédure custom qu'en l'absence de solution officielle.
- Répondre en français.

## Questions ouvertes

- Usage final (imitation learning, téléopération, contact, SLAM) ?
- Un C3 par main ou un seul C3 pour les deux (les deux Mumo peuvent partager le bus I2C avec les adresses 0x68 et 0x69) ?
- Fréquence d'échantillonnage souhaitée (100 Hz, 200 Hz, plus) ?
- ~~Version ROS2 du Jetson~~ : **Foxy** (voir la section Jetson).
- Source du LiDAR pour la synchro : le SLAM Unitree (`/unitree/slam_*/points`) ou le driver officiel `livox_ros_driver2`, à lancer sur le Jetson pour avoir le flux brut ?
