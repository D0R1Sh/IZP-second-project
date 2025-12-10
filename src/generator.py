# gen_flows.py
# Usage:
#   python3 gen_flows.py [OUTPUT_FILE [COUNT]]
# Examples:
#   python3 gen_flows.py output.txt 100
#   python3 gen_flows.py

import sys
import random
from datetime import datetime

def seed_rng():
    # Детерминированность по желанию: можно заменить на фиксированный seed
    random.seed(datetime.utcnow().timestamp())

def gen_private_ip():
    # 3 приватных диапазона
    choice = random.randint(0, 2)
    if choice == 0:
        # 10.0.0.0/8
        return f"10.{random.randint(0,255)}.{random.randint(0,255)}.{random.randint(1,254)}"
    elif choice == 1:
        # 172.16.0.0 – 172.31.255.255
        return f"172.{random.randint(16,31)}.{random.randint(0,255)}.{random.randint(1,254)}"
    else:
        # 192.168.0.0/16
        return f"192.168.{random.randint(0,255)}.{random.randint(1,254)}"

def gen_flow_id(prev_id=None):
    # Генерация уникальных ID — растущая последовательность с небольшим шагом
    if prev_id is None:
        return random.randint(1, 10000)
    return prev_id + random.randint(1, 20)

def gen_record():
    # Параметры распределений можно подправить под свои данные:
    total_bytes = random.randint(500, 100000)         # байты
    flow_duration = round(random.uniform(0.5, 120.0), 3)  # секунды
    packet_count = random.randint(1, 200)             # пакеты
    avg_interarrival = round(random.uniform(0.001, 0.5), 5)  # секунды

    src_ip = gen_private_ip()
    dst_ip = gen_private_ip()
    return src_ip, dst_ip, total_bytes, flow_duration, packet_count, avg_interarrival

def format_row(flow_id, src_ip, dst_ip, total_bytes, flow_duration, packet_count, avg_interarrival):
    # Форматирование с колонками и небольшим выравниванием
    # FLOWID SRC_IP DST_IP TOTAL_BYTES FLOW_DURATION PACKET_COUNT AVG_INTERARRIVAL
    return f"{flow_id:<6} {src_ip:<15} {dst_ip:<15} {total_bytes:<8} {flow_duration:<6} {packet_count:<5} {avg_interarrival}"

def generate_file(path: str, count: int):
    seed_rng()
    lines = []
    lines.append(f"count={count}")
    last_id = None

    used_ids = set()
    for _ in range(count):
        # гарантируем уникальность flow_id
        attempt = 0
        while True:
            fid_candidate = gen_flow_id(last_id)
            attempt += 1
            if fid_candidate not in used_ids:
                used_ids.add(fid_candidate)
                last_id = fid_candidate
                break
            if attempt > 1000:
                # fallback: просто линейный инкремент
                last_id = (last_id or 0) + 1
                used_ids.add(last_id)
                break

        src_ip, dst_ip, total_bytes, flow_duration, packet_count, avg_interarrival = gen_record()
        lines.append(format_row(last_id, src_ip, dst_ip, total_bytes, flow_duration, packet_count, avg_interarrival))

    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")

def main():
    # Аргументы: OUTPUT_FILE [COUNT]
    if len(sys.argv) == 1:
        out = "flows_data.txt"
        n = 10
    elif len(sys.argv) == 2:
        out = sys.argv[1]
        n = 10
    else:
        out = sys.argv[1]
        try:
            n = int(sys.argv[2])
            if n <= 0:
                raise ValueError
        except Exception:
            print("COUNT must be a positive integer", file=sys.stderr)
            sys.exit(1)

    generate_file(out, n)
    print(f"Generated {n} flows into {out}")

if __name__ == "__main__":
    main()
