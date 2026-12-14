# IMU sur les mains du Unitree G1

Une centrale inertielle (IMU) sur chaque main du robot, publiée dans ROS2 à 100 Hz, avec des timestamps sur l'horloge du Jetson.

**État au 2026-11-03 : fonctionnel sur les deux mains.**

| Topic ROS2 | Type | Fréquence | ESP32-C3 (MAC) |
|---|---|---|---|
| `/g1/hand_left/imu` | `sensor_msgs/Imu` | 100 Hz | `14:63:93:C1:86:6C` |
| `/g1/hand_right/imu` | `sensor_msgs/Imu` | 100 Hz | `14:63:93:C2:B3:5C` |

Mesuré sur le robot : 100,0 Hz (écart entre messages de 9,9 à 10,1 ms), |a| au repos = 1,00 g, écart entre réception et timestamp d'environ 1 ms.

---

## 1. Architecture

<p align="center"><img src="schema_imu_mains.png" alt="IMU des mains reliées à l'Orin NX par USB" width="760"/></p>

- **ESP** : il lit l'IMU en I2C (pilote officiel TDK), construit le message `sensor_msgs/Imu` et l'envoie avec micro-ROS par le port USB intégré du C3 (USB-Serial/JTAG).
- **Jetson** : un agent micro-ROS par ESP, dans Docker. Il relaie les messages vers le réseau DDS du robot.
- **Horloge** : l'ESP synchronise son horloge sur celle du Jetson (synchronisation micro-ROS, refaite toutes les 10 s). Les timestamps sont donc comparables à ceux des autres capteurs du robot.
- **Aucun Wi-Fi** : tout passe par l'USB (voir les décisions, § 8).

## 2. Matériel et câblage

| Élément | Référence |
|---|---|
| IMU | SlimeVR Mumo Breakout Module V1.1 : ICM-45686 (6 axes) et QMC6309 (magnétomètre, non utilisé) |
| Microcontrôleur | ESP32-C3 Super Mini (USB natif, 4 Mo de flash) |
| Liaison | câble USB **de données** vers un port USB du Jetson (un câble « charge seulement » ne marche pas) |

**Câblage Mumo → ESP32-C3** (4 fils, sur la rangée du haut du Mumo, côté sérigraphie `OSDO / +3V3 / GND / SCL / SDA / CS / SD0`) :

| Mumo | ESP32-C3 Super Mini |
|---|---|
| +3V3 | 3V3 |
| GND | GND |
| SCL | **GPIO7** |
| SDA | **GPIO6** |

**Ponts de soudure (jumpers) du Mumo V1.1, à vérifier sur chaque module** ([schéma officiel](https://docs.slimevr.dev/files/mumo-schematic-1.1.pdf)) :

| Jumper | État | Rôle |
|---|---|---|
| 1 | **fermé** | pull-up 4,7 kΩ de SCL |
| 2 | **fermé** | pull-up 4,7 kΩ de SDA |
| 3 | **fermé** | pull-up de CS : force le mode I2C |
| 4 | **fermé** | pull-up de SD0 : adresse I2C **0x69** |
| 5 à 8 | ouverts | bus auxiliaire du magnétomètre |
| 9 | **ouvert** | relierait SD0 à la masse (court-circuit à travers la résistance si le 4 est fermé) |

Chaque jumper se ferme **individuellement**, avec une goutte d'étain qui relie ses deux demi-pastilles.

## 3. Contenu de ce dossier

```
IMU_mains_G1_reprise/
├── README.md                     ce document
├── firmware/
│   ├── imu_main_microros/        firmware final (ESP-IDF 5.4 + micro-ROS), celui qui tourne sur le robot
│   │   ├── main/main.c           boucle principale, nom des mains (table HANDS), message Imu, reconnexion
│   │   ├── main/icm_port.c/.h    liaison pilote TDK ↔ I2C d'ESP-IDF (broches, adresse, échelles)
│   │   ├── main/usj_transport.c  transport micro-ROS sur l'USB-Serial/JTAG du C3
│   │   ├── components/icm45686_tdk/  pilote C officiel TDK InvenSense (BSD-3, non modifié)
│   │   ├── sdkconfig.defaults    console sur UART0, tick 1 kHz, etc.
│   │   └── app-colcon.meta       transport micro-ROS « custom »
│   ├── test_i2c/                 outil PlatformIO : diagnostic du bus I2C (niveaux, scan, WHO_AM_I)
│   └── imu_lecture/              outil PlatformIO : lecture accéléromètre et gyroscope sur le port série (bibliothèque TDK Arduino)
└── jetson/
    ├── config.sh                 MAC des ESP, noms, chemins, images Docker (à modifier ici)
    ├── install.sh                installation complète sur un Jetson (une seule fois)
    ├── build_firmware.sh         compilation dans Docker
    ├── flash_firmware.sh         flash des ESP sans les débrancher du robot
    ├── start_agents.sh           (re)création des agents micro-ROS
    ├── ros_env.sh                environnement ROS2 du robot (Foxy + CycloneDDS Unitree)
    ├── check_imu.py              vérification : fréquence, gravité, biais, horloge
    ├── imu_motion.py             identifier quel capteur est sur quelle main
    └── Dockerfile.idf            image de compilation (ESP-IDF officiel + dépendances micro-ROS)
```

## 4. Vérifier que tout marche (2 minutes)

Sur le Jetson :

```bash
docker ps --filter name=uros_hand          # deux agents "Up" : uros_hand_c1866c et uros_hand_c2b35c
ls /dev/serial/by-id/                      # deux "usb-Espressif_USB_JTAG_serial_debug_unit_<MAC>-if00"
source jetson/ros_env.sh
python3 jetson/check_imu.py 5              # ~100 Hz et |a| ≈ 1,00 g sur chaque main
ros2 topic echo --qos-reliability best_effort /g1/hand_left/imu
```

⚠️ **Les topics sont en QoS best effort.** Un abonné ou un `ros2 topic echo` en mode « reliable » (le défaut de Foxy) **ne reçoit rien**. Dans un nœud, utilisez `ReliabilityPolicy.BEST_EFFORT`, ou le profil `qos_profile_sensor_data`.

Contenu du message :
- `linear_acceleration` en m/s², `angular_velocity` en rad/s, dans le repère du capteur (axes sérigraphiés sur le Mumo) ;
- `orientation_covariance[0] = -1` : pas d'orientation calculée (convention `sensor_msgs/Imu`) ;
- covariances diagonales d'après le bruit mesuré : accéléromètre 0,02 m/s², gyroscope 0,0017 rad/s ;
- `frame_id` : `hand_left_imu` ou `hand_right_imu`.

## 5. Installation sur un Jetson (depuis zéro)

Prérequis : Docker, ROS2 Foxy et le `~/cyclonedds_ws` d'Unitree (présents d'origine sur le G1), un accès internet et environ 12 Go de disque.

```bash
scp -r IMU_mains_G1_reprise unitree@<jetson>:~/      # ou une clé USB
cd ~/IMU_mains_G1_reprise
bash jetson/install.sh          # composant micro-ROS + images Docker (~15 min)
bash jetson/build_firmware.sh   # 1re compilation : 10-20 min (bibliothèque micro-ROS)
bash jetson/flash_firmware.sh   # flashe les ESP listés dans config.sh
bash jetson/start_agents.sh     # agents micro-ROS, redémarrage automatique
source jetson/ros_env.sh && python3 jetson/check_imu.py
```

(Les scripts sont lancés avec `bash` : une copie depuis Windows perd le droit d'exécution.)

Tout est installé dans `~/imu_mains` : `micro_ros_espidf_component` (branche humble, commit `4ddd8c2`) et `imu_main_microros`, côte à côte.

**Accès au Jetson du robot du labo** : `ssh -p 2222 unitree@192.168.1.171`. C'est une redirection du routeur Tenda (TCP 2222 → 192.168.0.128:22), donc le port 22 est fermé à cette adresse. Demandez le mot de passe au responsable du robot : il n'est pas écrit ici.

## 6. Modifier le firmware

1. Modifier les sources dans `firmware/imu_main_microros/`, puis les recopier dans `~/imu_mains/imu_main_microros/` sur le Jetson (ou relancer `install.sh`).
2. `bash jetson/build_firmware.sh` puis `bash jetson/flash_firmware.sh`.

| Pour changer… | Où |
|---|---|
| Fréquence de publication | `PUBLISH_HZ` dans `main/main.c` (100) |
| Fréquence interne du capteur | `IMU_ODR_HZ` dans `main/main.c` (200 ; 100, 200 ou 400 gérés par `icm_port.c`) |
| Échelles (±16 g, ±2000 °/s) | `icm_start()` dans `main/icm_port.c`, **et** `ICM_ACCEL_FSR_G` / `ICM_GYRO_FSR_DPS` dans `icm_port.h` (conversion en unités SI) |
| Broches I2C, adresse, vitesse | `ICM_PIN_SDA`, `ICM_PIN_SCL`, `ICM_I2C_ADDR`, `ICM_I2C_HZ` dans `main/icm_port.h` |
| Nom des mains / topics | table `HANDS` dans `main/main.c` (MAC → nom ; topic `/g1/<nom>/imu`) |
| Covariances | `ACCEL_VARIANCE`, `GYRO_VARIANCE` dans `main/main.c` |

Au-delà de 400 Hz, il faudrait lire le FIFO de l'IMU au lieu des registres, et envoyer des lots d'échantillons (non fait, voir § 10).

## 7. Ajouter ou remplacer un ESP

1. Brancher l'ESP sur le Jetson et relever sa MAC dans `ls /dev/serial/by-id/`. Un ESP **neuf** redémarre en boucle toutes les ~2,5 s : c'est normal, sa flash est vide (`invalid header: 0xffffffff`).
2. Vérifier l'IMU avec l'outil `firmware/test_i2c` (PlatformIO depuis un PC, ou binaire flashé avec esptool) : il doit afficher `WHO_AM_I @0x69 = 0xE9 OK`.
3. Ajouter la MAC dans la table `HANDS` de `main/main.c` (sinon l'ESP publie sur `/g1/hand_<mac>/imu`) **et** dans `HAND_MACS` / `HAND_NAMES` de `jetson/config.sh`.
4. `bash jetson/build_firmware.sh`, `bash jetson/flash_firmware.sh <MAC>`, `bash jetson/start_agents.sh`.
5. Si on ne sait pas quelle main porte quel capteur : `python3 jetson/imu_motion.py 30`, puis bouger une seule main.

## 8. Décisions techniques (et pourquoi)

| Décision | Raison |
|---|---|
| **USB plutôt que Wi-Fi** | En Wi-Fi, les sessions micro-ROS se bloquaient (pertes de paquets). Le routeur du labo isole les clients 2,4 GHz entre eux, et l'antenne du C3 Super Mini est faible (il fallait limiter la puissance à 10 dBm). En USB, la connexion est immédiate et stable, la latence est d'environ 1 ms, et l'ESP est alimenté par le câble. |
| **ESP-IDF + `micro_ros_espidf_component`** (pas Arduino/PlatformIO) | `micro_ros_platformio` ne supporte ni l'ESP32-C3 ni Foxy. Le composant ESP-IDF officiel supporte le C3. |
| **Agent micro-ROS Humble** (et pas Foxy) | L'agent Foxy (Fast DDS 2.1) plante en `bad_alloc` face à la CycloneDDS du robot. L'agent Humble est compatible : le robot reçoit bien les données. |
| **Compilation et flash sur le Jetson, dans Docker** | Aucun outil à installer sur un PC. Les ESP restent branchés sur le robot. Procédure Docker officielle du composant. |
| **Pilote officiel TDK** pour l'ICM-45686 | Gère l'initialisation et les registres indirects de la puce. Repris tel quel de la bibliothèque Arduino `tdk-invn-oss/motion.arduino.ICM45686` v1.1.8. |
| **QoS best effort** | Standard pour un capteur haute fréquence : une donnée périmée n'a pas d'intérêt à être retransmise. |
| **GPIO6/7 pour l'I2C** | GPIO8 (LED) et GPIO9 (bouton BOOT) sont des broches de démarrage du C3. Le projet [NadeshikoSlimeVR](https://github.com/Aeurias/NadeshikoSlimeVR/tree/ESP32-C3-Supermini) utilise le même couple Mumo + C3 sur GPIO6/7. |

## 9. Dépannage

| Symptôme | Cause probable | Que faire |
|---|---|---|
| Aucun message reçu, mais le topic existe | abonné en QoS « reliable » | `--qos-reliability best_effort` (voir § 4) |
| `ros2 topic echo … \| head` n'affiche rien (surtout via SSH) | Python garde la sortie en tampon | `export PYTHONUNBUFFERED=1` (inclus dans `ros_env.sh`) |
| ESP absent de `/dev/serial/by-id/` | câble de charge seulement, port mort, mauvais contact | changer de câble ou de port, regarder `journalctl -k \| grep -i usb` |
| ESP qui se reconnecte en boucle toutes les ~2,5 s | flash vide (ESP neuf) | le flasher (§ 7) |
| ESP qui redémarre en boucle juste après un câblage | court-circuit ou chute de tension | débrancher, vérifier 3V3/GND et l'absence de pont d'étain entre broches voisines |
| `WHO_AM_I` en échec, scan I2C vide | jumpers 1-4 non fermés, SDA/SCL inversés ou mal soudés | vérifier les jumpers (§ 2) avec `test_i2c` |
| SDA bloqué à 0 au repos, l'IMU ne répond plus | l'ICM-45686 s'est verrouillé (trame I2C invalide, scan d'adresses réservées 0x00-0x07 / 0x78-0x7F, dont 0x7E = diffusion I3C) | **couper l'alimentation** 5 à 10 s (débrancher l'USB) : un reset ou un flash de l'ESP ne suffit pas |
| Agent « Up » mais pas de données | agent lancé avant que l'ESP soit branché, ou ESP rebranché | `bash jetson/start_agents.sh` (l'ESP se reconnecte tout seul ensuite) |
| `esptool` introuvable après un redémarrage du Jetson | il est installé dans `/tmp`, qui est vidé | relancé automatiquement par `flash_firmware.sh` |
| Fichiers de `~/imu_mains` appartenant à root | le conteneur de compilation écrit en root | `build_firmware.sh` rend la propriété ; sinon `sudo chown -R unitree: ~/imu_mains` |

Les logs ESP-IDF de l'ESP sortent sur l'UART0 (GPIO21, 115200 bauds), pas sur l'USB, qui est réservé à micro-ROS. Pour les voir, il faut un adaptateur USB-série sur GPIO21.

## 10. Ce qui n'est pas fait / suites possibles

**Pour exploiter les IMU avec le reste du robot :**
1. **Position des IMU dans le repère du LiDAR.** Elle n'est **pas statique** : chaîne LiDAR → torse → bras (angles des moteurs, `/lowstate`) → main → IMU. Il faut un `robot_state_publisher` avec l'URDF du G1 (`g1_description`), alimenté par les angles des articulations, plus une transformation statique main → IMU à mesurer sur chaque main. Vérifier d'abord si le robot publie déjà `/joint_states`.
2. **Flux LiDAR.** Sur ce robot, il n'y a pas de topic Livox brut : seulement `/unitree/slam_*/points`, quand le SLAM Unitree tourne. Pour le nuage brut, il faut lancer le driver officiel `livox_ros_driver2`.
3. **Fusion** des IMU avec le reste (par exemple `imu_filter_madgwick`, ou un filtre de Kalman avec les angles des articulations).

**Pistes d'usage étudiées** (aucune n'est démarrée). Toutes s'appuient sur les points forts de l'ICM-45686 : très faible bruit et jusqu'à 6,4 kHz.
- **Toucher par vibration** (recommandé) : détection de contact, de glissement d'un objet tenu et de chocs sur le dos de la main ou le poignet. Ça complète les capteurs de force des doigts de la main Inspire RH56E2. Il faut lire le FIFO à 1,6-6,4 kHz et analyser sur l'ESP, puis publier des événements et un niveau de vibration.
- **Commandes par tapotement** sur la main (détection « Tap » intégrée à la puce, exemple officiel `APEX_Tap` de la bibliothèque TDK).
- **Détection de collision** (sécurité) ; **estimation du poids** d'un objet saisi (accélération de la main et efforts des moteurs du bras) ; **reconnaissance de matière** par frottement.
- **Orientation calculée par la puce** (fusion eDMP « game rotation vector », exemples de la bibliothèque TDK), par exemple pour des trackers portés par un opérateur humain en téléopération.
- Le bus I2C de chaque ESP peut accueillir un **capteur de distance laser** (VL53L1X), pour la distance main-objet, ou un **second IMU** à l'adresse 0x68.

**Ne pas utiliser les IMU pour mesurer des positions ou des distances** : la double intégration dérive (~1 cm après 1 s, ~1 m après 10 s). La position des mains se calcule par la cinématique du robot.

## 11. Références

- Composant micro-ROS pour ESP-IDF : <https://github.com/micro-ROS/micro_ros_espidf_component> (branche `humble`, exemple `int32_publisher_custom_transport`)
- Agent micro-ROS (Docker) : <https://hub.docker.com/r/microros/micro-ros-agent>
- Bibliothèque et pilote TDK ICM-45686 : <https://github.com/tdk-invn-oss/motion.arduino.ICM45686>
- Mumo V1.1 : <https://shop.slimevr.dev/products/slimevr-mumo-breakout-module-v1-icm-45686-qmc6309> ; schéma : <https://docs.slimevr.dev/files/mumo-schematic-1.1.pdf>
- Pilote ICM-45686 du firmware SlimeVR (autre référence) : <https://github.com/SlimeVR/SlimeVR-Tracker-ESP/tree/main/src/sensors/softfusion/drivers>
- Historique détaillé du projet (essais, problèmes rencontrés) : `../projet_imu_mains_g1.md`
