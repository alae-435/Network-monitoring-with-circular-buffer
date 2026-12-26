import csv
import random
from pathlib import Path

path = Path(__file__).parent / "network_traffic_1100.csv"

with open(path, "w", newline="") as file:
    writer = csv.writer(file)

    writer.writerow([
        "timestamp",
        "source_ip",
        "destination_ip",
        "protocol",
        "size"
    ])

    for i in range(1100):
        writer.writerow([
            i,
            f"192.168.1.{random.randint(10, 100)}",
            f"192.168.1.{random.randint(101, 200)}",
            random.choice(["TCP", "UDP", "ICMP"]),
            random.randint(64, 1500)
        ])

print("CSV generated: 1100 packets")