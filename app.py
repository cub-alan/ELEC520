
import json
import math
import time
import threading
from collections import deque
from copy import deepcopy
from datetime import datetime, timezone

import serial
from flask import Flask, jsonify, render_template


# ==========================================
# CONFIGURATION
# ==========================================

# Change this to the COM port used by your LoRa receiver
SERIAL_PORT = "COM3"

# Must match Serial.begin(115200) on the ESP32
BAUD_RATE = 115200

# Flask webserver settings
SERVER_HOST = "0.0.0.0"
SERVER_PORT = 8000

# Known sensor boards
KNOWN_BOARDS = ["pressure", "humidity", "light"]

# Seconds without a packet before a board is reported as stale / offline
# (the webpage uses these values too, so they only need changing here)
STALE_AFTER_SECONDS = 15
OFFLINE_AFTER_SECONDS = 60

# Longest serial line accepted before the buffer is discarded
MAX_LINE_BYTES = 4096

# Graph history kept for the home page
HISTORY_SECONDS = 2 * 60 * 60      # keep the last 2 hours
HISTORY_MAX_POINTS = 10000         # per board, caps memory use

# Which readings from each board are kept for the home page graphs
GRAPH_FIELDS = {
    "pressure": ["pressure", "temperature"],
    "humidity": ["humidity", "temperature"],
    "light": ["light", "temperature"]
}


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

# Graph history: (time in ms since 1970, {field: value}) for each board
history = {
    board: deque(maxlen=HISTORY_MAX_POINTS)
    for board in KNOWN_BOARDS
}

data_lock = threading.Lock()


def is_number(value):

    return (
        isinstance(value, (int, float))
        and not isinstance(value, bool)
        and math.isfinite(value)
    )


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
    # (milliseconds only: some browsers, e.g. older Safari,
    #  cannot parse the 6-digit microseconds Python adds by default)
    now = datetime.now(timezone.utc)
    received_at = now.isoformat(timespec="milliseconds")

    packet["received_at"] = received_at

    now_ms = int(now.timestamp() * 1000)

    # Only keep readings that are real numbers
    graph_values = {
        field: sensor_data.get(field)
        for field in GRAPH_FIELDS[board]
        if is_number(sensor_data.get(field))
    }

    # Update the correct sensor
    with data_lock:

        server_state["sensors"][board] = packet

        server_state["last_packet_at"] = received_at

        server_state["serial_error"] = None

        # Add the reading to the graph history
        board_history = history[board]

        if graph_values:
            board_history.append((now_ms, graph_values))

        # Drop points older than the history window
        cutoff = now_ms - HISTORY_SECONDS * 1000

        while board_history and board_history[0][0] < cutoff:
            board_history.popleft()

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

                buffer = b""

                while True:

                    chunk = ser.readline()

                    if not chunk:
                        continue

                    # readline() returns a partial line if the 1 s timeout
                    # expires mid-line, so keep adding to a buffer until
                    # the newline arrives
                    buffer += chunk

                    if not buffer.endswith(b"\n"):
                        if len(buffer) > MAX_LINE_BYTES:
                            buffer = b""
                        continue

                    raw_line, buffer = buffer, b""

                    # Convert serial bytes into text
                    line = raw_line.decode(
                        "utf-8",
                        errors="replace"
                    ).strip()

                    # Ignore empty lines
                    if not line:
                        continue

                    # Ignore normal ESP32 diagnostic messages.
                    # Take the text between the first "{" and last "}",
                    # so a line like "Received: {...}" still works
                    start = line.find("{")
                    end = line.rfind("}")

                    if start == -1 or end <= start:
                        continue

                    json_text = line[start:end + 1]

                    print("\nJSON packet received:")
                    print(json_text)

                    process_json_packet(json_text)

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

    # Server clock and thresholds, so the webpage can work out how old
    # each packet is even if the viewing device's clock is wrong
    snapshot["server_time"] = datetime.now(timezone.utc).isoformat(
        timespec="milliseconds"
    )
    snapshot["stale_after_seconds"] = STALE_AFTER_SECONDS
    snapshot["offline_after_seconds"] = OFFLINE_AFTER_SECONDS

    response = jsonify(snapshot)
    response.headers["Cache-Control"] = "no-store"

    return response


# ==========================================
# API: GRAPH HISTORY
# ==========================================

# The webpage loads this once, then adds new readings from /api/latest

@app.route("/api/history", methods=["GET"])
def get_history():

    with data_lock:
        boards = {
            board: [{"t": t, **values} for t, values in history[board]]
            for board in KNOWN_BOARDS
        }

    response = jsonify({
        "history_seconds": HISTORY_SECONDS,
        "boards": boards
    })
    response.headers["Cache-Control"] = "no-store"

    return response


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
