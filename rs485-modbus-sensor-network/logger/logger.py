import paho.mqtt.client as mqtt
import json
import os
import time
from datetime import datetime

# --- CONFIGURATION ---
LOG_DIR = r"C:\SensorLogs"
SENSOR_FILE = os.path.join(LOG_DIR, "sensors_data.csv")
HEALTH_FILE = os.path.join(LOG_DIR, "system_health.csv")
SAVE_INTERVAL = 180  # 3 minutes in seconds
MQTT_BROKER = "YOUR_BROKER_IP"  # IP of the PC running the MQTT broker (e.g. Mosquitto)
MQTT_PORT = 1883

# Dictionary to track the last time we saved data for each node
last_save_time = {1: 0, 2: 0, 3: 0, 4: 0}

if not os.path.exists(LOG_DIR):
    os.makedirs(LOG_DIR)

def write_csv(filename, data):
    file_exists = os.path.isfile(filename)
    with open(filename, 'a', newline='') as f:
        headers = list(data.keys())
        if not file_exists:
            f.write(",".join(headers) + "\n")
        values = [str(data[h]) for h in headers]
        f.write(",".join(values) + "\n")

def on_message(client, userdata, msg):
    global last_save_time
    try:
        payload = json.loads(msg.payload.decode())
        now_ts = time.time()
        now_str = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
        payload['log_time'] = now_str

        # --- TOPIC 1: SENSOR DATA (The Filter) ---
        if msg.topic == "esp/slave/data":
            node_id = payload.get('deviceID')
            
            # Check if 3 minutes have passed for THIS specific node
            if now_ts - last_save_time.get(node_id, 0) >= SAVE_INTERVAL:
                write_csv(SENSOR_FILE, payload)
                last_save_time[node_id] = now_ts # Update the last save timer
                print(f"[{now_str}] SAVED: Node {node_id} data (Next save in 3 mins)")
            else:
                # This reading is "dropped" from the CSV, but still sent to your HTML dashboard
                pass

        # --- TOPIC 2: HEALTH & MISSES (Always Logged) ---
        elif msg.topic == "esp/master/status":
            for node in payload.get('nodes', []):
                health_entry = {
                    "log_time": now_str,
                    "master_uptime": payload['masterUptime'],
                    "node_id": node['id'],
                    "online": node['online'],
                    "total_miss": node['totalMiss'],
                    "row_miss": node['rowMiss']
                }
                write_csv(HEALTH_FILE, health_entry)
            print(f"[{now_str}] HEALTH UPDATED: Total/Row Misses recorded.")

    except Exception as e:
        print(f"Error: {e}")

# --- START ---
client = mqtt.Client()
client.on_message = on_message
client.connect(MQTT_BROKER, MQTT_PORT)
client.subscribe([("esp/slave/data", 0), ("esp/master/status", 0)])

print(f"LOGGER STARTED - Filtering sensor data to {SAVE_INTERVAL}s intervals.")
print(f"Health and Miss counters are being logged in REAL-TIME.")
client.loop_forever()