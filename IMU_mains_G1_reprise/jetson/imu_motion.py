#!/usr/bin/env python3
"""Affiche, seconde par seconde, le pic de vitesse angulaire de chaque IMU.

Sert a identifier quel capteur est sur quelle main : lancer, bouger une seule main,
regarder quelle colonne monte (des dizaines a centaines de deg/s ; repos < 2 deg/s).
Usage : source ros_env.sh && python3 imu_motion.py [duree_s] [topic ...]
"""
import math
import sys
import time

import rclpy
from rclpy.qos import HistoryPolicy, QoSProfile, ReliabilityPolicy
from sensor_msgs.msg import Imu

DURATION = float(sys.argv[1]) if len(sys.argv) > 1 else 30.0
TOPICS = sys.argv[2:] or ["/g1/hand_left/imu", "/g1/hand_right/imu"]

rclpy.init()
node = rclpy.create_node("imu_motion")
qos = QoSProfile(depth=50, reliability=ReliabilityPolicy.BEST_EFFORT, history=HistoryPolicy.KEEP_LAST)
start = time.time()
peak = {t: {} for t in TOPICS}


def make_cb(topic):
    def cb(msg):
        g = msg.angular_velocity
        w = math.degrees(math.sqrt(g.x ** 2 + g.y ** 2 + g.z ** 2))
        s = int(time.time() - start)
        peak[topic][s] = max(peak[topic].get(s, 0.0), w)
    return cb


subs = [node.create_subscription(Imu, t, make_cb(t), qos) for t in TOPICS]
print("Bougez une seule main maintenant.")
while time.time() - start < DURATION:
    rclpy.spin_once(node, timeout_sec=0.05)

print("seconde | " + " | ".join(f"{t:>20}" for t in TOPICS) + "   (pic deg/s)")
for s in range(int(DURATION)):
    print(f"{s:7d} | " + " | ".join(f"{peak[t].get(s, 0.0):20.1f}" for t in TOPICS))
node.destroy_node()
rclpy.shutdown()
