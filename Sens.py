
import json
import time
import threading
from copy import deepcopy
from datetime import datetime, timezone

import serial
from flask import Flask, jsonify, render_template


# ==========================================
# CONFIGURATION
# ==========================================

# Change this to the COM port used by your LoRa receiver
SERIAL_PORT = "COM5"

# Must match Serial.begin(115200) on the ESP32
BAUD_RATE = 115200

# Flask webserver settings
SERVER_HOST = "0.0.0.0"
SERVER_PORT = 8000

# Known sensor boards
KNOWN_BOARDS = ["pressure", "humidity", "light"]


# ==========================================
# FLASK INITIALISATION
# ==========================================

app = Flask(__name__)


# ==========================================
# SHARED SENSOR DATA
# ==========================================

server_state = {
    "serial_connected": False,
    "serial_port": SERIAL_PORT,
    "serial_error": None,
    "last_packet_at": None,

    "sensors": {
        "pressure": None,
        "humidity": None,
        "light": None
    }
}

data_lock = threading.Lock()


# ==========================================
# PROCESS RECEIVED JSON
# ==========================================

def process_json_packet(line):

    try:
        packet = json.loads(line)

    except json.JSONDecodeError as error:
        print("JSON decoding error:", error)
        return

    # Check packet structure
    if not isinstance(packet, dict):
        return

    board = packet.get("board")
    sensor_data = packet.get("data")

    # Check sensor board
    if board not in KNOWN_BOARDS:
        print("Unknown sensor board:", board)
        return

    # Check sensor data
    if not isinstance(sensor_data, dict):
        print("Invalid sensor data")
        return

    # Add reception timestamp
    received_at = datetime.now(timezone.utc).isoformat()

    packet["received_at"] = received_at

    # Update the correct sensor
    with data_lock:

        server_state["sensors"][board] = packet

        server_state["last_packet_at"] = received_at

        server_state["serial_error"] = None

    print(f"Received {board} sensor packet")


# ==========================================
# SERIAL READER
# ==========================================

def serial_reader():

    while True:

        try:

            print(f"Connecting to ESP32 on {SERIAL_PORT}...")

            with serial.Serial(
                SERIAL_PORT,
                BAUD_RATE,
                timeout=1
            ) as ser:

                with data_lock:
                    server_state["serial_connected"] = True
                    server_state["serial_error"] = None

                print("ESP32 serial connection established")
                print("Waiting for LoRa packets...\n")

                while True:

                    raw_line = ser.readline()

                    if not raw_line:
                        continue

                    # Convert serial bytes into text
                    line = raw_line.decode(
                        "utf-8",
                        errors="replace"
                    ).strip()

                    # Ignore empty lines
                    if not line:
                        continue

                    # Ignore normal ESP32 diagnostic messages
                    # Only process lines containing JSON objects
                    if not line.startswith("{") or not line.endswith("}"):
                        continue

                    print("\nJSON packet received:")
                    print(line)

                    process_json_packet(line)

        except (serial.SerialException, OSError) as error:

            with data_lock:
                server_state["serial_connected"] = False
                server_state["serial_error"] = str(error)

            print("\nSerial connection error:", error)
            print("Attempting reconnection in 3 seconds...")

            time.sleep(3)

        except Exception as error:

            with data_lock:
                server_state["serial_connected"] = False
                server_state["serial_error"] = str(error)

            print("Unexpected serial reader error:", error)

            time.sleep(3)


# ==========================================
# WEBSITE
# ==========================================

@app.route("/")
def home():

    return render_template("index.html")


# ==========================================
# API: LATEST SENSOR DATA
# ==========================================

@app.route("/api/latest", methods=["GET"])
def get_latest_data():

    with data_lock:
        snapshot = deepcopy(server_state)

    return jsonify(snapshot)


# ==========================================
# START SERVER
# ==========================================

if __name__ == "__main__":

    # Start serial reading in background
    serial_thread = threading.Thread(
        target=serial_reader,
        daemon=True
    )

    serial_thread.start()

    # Start Flask server
    app.run(
        host=SERVER_HOST,
        port=SERVER_PORT,
        debug=False,
        threaded=True,
        use_reloader=False
    )
