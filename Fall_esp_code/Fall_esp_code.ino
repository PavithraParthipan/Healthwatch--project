#include <WiFi.h>
#include <PubSubClient.h>
#include <Wire.h>
#include "MAX30105.h"
#include "spo2_algorithm.h"
#include "heartRate.h"

/* ================= WIFI ================= */
const char* ssid     = "Airtel_Viswanathan";
const char* password = "visu@23112006";

/* ================= MQTT ================= */
const char* mqtt_server = "broker.hivemq.com";
const int   mqtt_port   = 1883;
const char* topic       = "healthwatch/elder/data";

/* ================= I2C ================= */
#define I2C_SDA 21
#define I2C_SCL 22

/* ================= MPU6050 ================= */
#define MPU_ADDR 0x68

/* ================= MAX30102 ================= */
MAX30105 particleSensor;
uint32_t irBuffer[100];
uint32_t redBuffer[100];
int32_t bufferLength = 100;

/* ================= OBJECTS ================= */
WiFiClient espClient;
PubSubClient client(espClient);

/* ================= WIFI ================= */
void connectWiFi() {
  Serial.print("🔌 Connecting to WiFi");
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\n✅ WiFi connected");
  Serial.print("📡 IP: ");
  Serial.println(WiFi.localIP());
}

/* ================= MQTT ================= */
void reconnectMQTT() {
  while (!client.connected()) {
    Serial.print("📡 Connecting to MQTT...");
    if (client.connect("ESP32_HEALTHWATCH")) {
      Serial.println(" ✅ Connected");
    } else {
      Serial.print(" ❌ Failed rc=");
      Serial.print(client.state());
      Serial.println(" retrying...");
      delay(2000);
    }
  }
}

/* ================= MPU INIT ================= */
void initMPU() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B); // PWR_MGMT_1
  Wire.write(0);    // Wake up MPU
  Wire.endTransmission(true);
  Serial.println("✅ MPU6050 initialized");
}

/* ================= READ MPU ================= */
void readMPU(float &ax, float &ay, float &az) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  Wire.endTransmission(false);
  Wire.requestFrom(MPU_ADDR, 6, true);

  int16_t x = Wire.read() << 8 | Wire.read();
  int16_t y = Wire.read() << 8 | Wire.read();
  int16_t z = Wire.read() << 8 | Wire.read();

  ax = x / 16384.0;
  ay = y / 16384.0;
  az = z / 16384.0;
}

/* ================= MAX30102 INIT ================= */
void initMAX30102() {
  Serial.println("Initializing MAX30102...");
  if (!particleSensor.begin(Wire, I2C_SPEED_FAST)) {
    Serial.println("❌ MAX30102 not detected!");
    while (1) delay(1000);
  }

  byte ledBrightness = 50;
  byte sampleAverage = 1;
  byte ledMode = 2;       // RED + IR
  byte sampleRate = 100;  // Hz
  int pulseWidth = 69;
  int adcRange = 4096;

  particleSensor.setup(ledBrightness, sampleAverage, ledMode,
                       sampleRate, pulseWidth, adcRange);

  particleSensor.setPulseAmplitudeRed(ledBrightness);
  particleSensor.setPulseAmplitudeIR(ledBrightness);
  particleSensor.setPulseAmplitudeGreen(0);

  Serial.println("✅ MAX30102 initialized");
}

/* ================= READ HR + SpO2 ================= */
void readHRandSpO2(int &hr, int &spo2) {
  for (int i = 0; i < bufferLength; i++) {
    while (!particleSensor.available()) {
      particleSensor.check();
    }
    redBuffer[i] = particleSensor.getRed();
    irBuffer[i]  = particleSensor.getIR();
    particleSensor.nextSample();
  }

  int8_t validHR, validSpO2;
  int32_t hrCalc, spo2Calc;

  maxim_heart_rate_and_oxygen_saturation(
    irBuffer, bufferLength,
    redBuffer,
    &spo2Calc, &validSpO2,
    &hrCalc, &validHR
  );

  hr   = validHR   ? hrCalc   : 0;
  spo2 = validSpO2 ? spo2Calc : 0;

  Serial.print("❤️ HR: ");
  if (validHR) Serial.print(hrCalc); else Serial.print("--");
  Serial.print(" | 🫁 SpO2: ");
  if (validSpO2) Serial.print(spo2Calc); else Serial.print("--");
  Serial.print(" | IR0: ");
  Serial.println(irBuffer[0]);
}

/* ================= FALL LOGIC ================= */
/* DEMO RULE:
   IF ax < 0 AND ay < 0 AND az < 0 → FALL */
bool detectFall(float ax, float ay, float az) {
  bool fall = (ax < 0 && ay < 0 && az < 0);

  Serial.print("🧠 Fall check (all negative): ");
  Serial.println(fall ? "TRUE" : "FALSE");

  if (fall) {
    Serial.println("🚨 FALL DETECTED !!!");
  }
  return fall;
}

/* ================= SETUP ================= */
void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n🚀 ESP32 HealthWatch (REAL Sensors + Demo Fall)");

  connectWiFi();
  client.setServer(mqtt_server, mqtt_port);

  Wire.begin(I2C_SDA, I2C_SCL);
  Serial.println("✅ I2C started");

  initMPU();
  initMAX30102();

  Serial.println("✅ System ready");
}

/* ================= LOOP ================= */
void loop() {
  if (!client.connected()) reconnectMQTT();
  client.loop();

  float ax, ay, az;
  int hr, spo2;

  readMPU(ax, ay, az);
  readHRandSpO2(hr, spo2);

  Serial.println("------------------------------------------------");
  Serial.print("📊 MPU → ax=");
  Serial.print(ax,2);
  Serial.print(" ay=");
  Serial.print(ay,2);
  Serial.print(" az=");
  Serial.println(az,2);

  bool fall = detectFall(ax, ay, az);

  String payload = "{";
  payload += "\"ax\":" + String(ax,2) + ",";
  payload += "\"ay\":" + String(ay,2) + ",";
  payload += "\"az\":" + String(az,2) + ",";
  payload += "\"hr\":" + String(hr) + ",";
  payload += "\"spo2\":" + String(spo2) + ",";
  payload += "\"fall_flag\":" + String(fall ? 1 : 0);
  payload += "}";

  Serial.print("📤 MQTT Payload: ");
  Serial.println(payload);

  client.publish(topic, payload.c_str());
  delay(50);
}