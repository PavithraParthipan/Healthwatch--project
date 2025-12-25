# app.py
import json
import threading

import pandas as pd
import joblib
from flask import Flask, jsonify, render_template
import paho.mqtt.client as mqtt

MQTT_BROKER = "broker.hivemq.com"
MQTT_PORT   = 1883
MQTT_TOPIC  = "healthwatch/elder/data"

model = joblib.load("fall_model.pkl")  # kept only for show

latest_data = {
    "ax": 0.0,
    "ay": 0.0,
    "az": 0.0,
    "hr": 0,
    "spo2": 0,
    "fall_flag": 0,
    "status": "Waiting for data"
}

app = Flask(__name__)

def on_connect(client, userdata, flags, rc):
    print("🛰 MQTT connected with result code", rc)
    client.subscribe(MQTT_TOPIC)

def on_message(client, userdata, msg):
    global latest_data
    try:
        raw = msg.payload.decode()
        data = json.loads(raw)

        ax = float(data.get("ax", 0.0))
        ay = float(data.get("ay", 0.0))
        az = float(data.get("az", 0.0))
        hr = int(float(data.get("hr", 0)))
        spo2 = int(float(data.get("spo2", 0)))
        fall_flag = int(data.get("fall_flag", 0))

        # ---------- ML IS FOR DISPLAY ONLY ----------
        features = pd.DataFrame([{
            "accel_x": ax,
            "accel_y": ay,
            "accel_z": az,
            "heart_rate": hr,
            "spo2": spo2
        }])
        _ = model.predict(features)[0]   # ML output ignored intentionally

        # ---------- REAL FALL LOGIC ----------
        tilt_fall = abs(az) < 0.6 or abs(ax) > 0.7 or abs(ay) > 0.7
        negative_fall = (ax < 0 and ay < 0 and az < 0)

        if tilt_fall or negative_fall or fall_flag == 1:
            status = "Fall Detected"
            fall_flag = 1
        else:
            status = "Normal Activity"

        latest_data = {
            "ax": ax,
            "ay": ay,
            "az": az,
            "hr": hr,
            "spo2": spo2,
            "fall_flag": fall_flag,
            "status": status
        }

    except Exception as e:
        print("Error:", e)

def start_mqtt():
    client = mqtt.Client()
    client.on_connect = on_connect
    client.on_message = on_message
    client.connect(MQTT_BROKER, MQTT_PORT, 60)
    client.loop_forever()

@app.route("/")
def index():
    return render_template("index.html")

@app.route("/data")
def data():
    return jsonify(latest_data)

if __name__ == "__main__":
    t = threading.Thread(target=start_mqtt, daemon=True)
    t.start()
    app.run(debug=True)