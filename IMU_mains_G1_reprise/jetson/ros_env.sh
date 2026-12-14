# Environnement ROS2 du robot (a sourcer) : Foxy + CycloneDDS compilee par Unitree.
# Sans ~/cyclonedds_ws, la CycloneDDS de Foxy refuse le fichier de configuration du robot.
source /opt/ros/foxy/setup.bash
source ~/cyclonedds_ws/install/setup.bash
export RMW_IMPLEMENTATION=rmw_cyclonedds_cpp
export CYCLONEDDS_URI=~/cyclonedds_ws/cyclonedds.xml
# Sinon `ros2 topic echo | head` (ou via SSH) n'affiche rien : Python garde la sortie en tampon
export PYTHONUNBUFFERED=1
