#!/usr/bin/env python3
"""Verifie les topics IMU des mains : frequence, |a| au repos, biais gyro, ecart horloge.

Usage (sur le Jetson) : source ros_env.sh && python3 check_imu.py [duree_s] [topic ...]
Valeurs attendues au repos : ~100 Hz, |a| ~ 1,00 g, gyro < 0,005 rad/s, ecart ~1 ms (max < 5 ms).
"""
import math
import sys
import time

import rclpy
from rclpy.qos import HistoryPolicy, QoSProfile, ReliabilityPolicy
from sensor_msgs.msg import Imu

DURATION = float(sys.argv[1]) if len(sys.argv) > 1 else 5.0
TOPICS = sys.argv[2:] or ["/g1/hand_left/imu", "/g1/hand_right/imu"]

rclpy.init()
node = rclpy.create_node("check_imu")
# Le firmware publie en best effort : un abonne "reliable" ne recevrait rien
qos = QoSProfile(depth=50, reliability=ReliabilityPolicy.BEST_EFFORT, history=HistoryPolicy.KEEP_LAST)
data = {t: [] for t in TOPICS}


def make_cb(topic):
    def cb(msg):
        a, g = msg.linear_acceleration, msg.angular_velocity
        stamp = msg.header.stamp.sec + msg.header.stamp.nanosec * 1e-9
        data[topic].append((time.time(), stamp, (a.x, a.y, a.z), (g.x, g.y, g.z)))
    return cb


subs = [node.create_subscription(Imu, t, make_cb(t), qos) for t in TOPICS]
end = time.time() + DURATION
while time.time() < end:
    rclpy.spin_once(node, timeout_sec=0.05)

for topic, rows in data.items():
    n = len(rows)
    if n < 2:
        print(f"{topic}: {n} message(s) -- agent lance ? ESP branche ? (voir README, Depannage)")
        continue
    stamps = [r[1] for r in rows]
    dt = [b - a for a, b in zip(stamps, stamps[1:])]
    rate = (n - 1) / (stamps[-1] - stamps[0]) if stamps[-1] > stamps[0] else 0.0
    norms = [math.sqrt(sum(c * c for c in r[2])) for r in rows]
    mean = sum(norms) / n
    std = math.sqrt(sum((x - mean) ** 2 for x in norms) / n)
    gyro = [sum(r[3][i] for r in rows) / n for i in range(3)]
    lag = [r[0] - r[1] for r in rows]
    print(f"{topic}: {n} msgs, {rate:.1f} Hz, dt {min(dt)*1e3:.1f}-{max(dt)*1e3:.1f} ms")
    print(f"   |a| moyen {mean:.3f} m/s2 = {mean/9.80665:.4f} g (ecart-type {std:.3f})")
    print(f"   gyro moyen ({gyro[0]:+.4f}, {gyro[1]:+.4f}, {gyro[2]:+.4f}) rad/s")
    print(f"   reception - timestamp : moyenne {sum(lag)/n*1e3:.1f} ms, max {max(lag)*1e3:.1f} ms")

node.destroy_node()
rclpy.shutdown()
