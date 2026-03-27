/*
 * ESP32 Combined Code for Robosap Digital Blood Pressure Sensor
 * and MAX30102 SpO2/Heart Rate Sensor with MQTT Publishing.
 *
 * This code waits for a manual start from the BP machine, reads all
 * sensors, and then publishes the collected data to an MQTT topic.
 *
 * ===================================================================
 * Hardware Connections
 * ===================================================================
 * --- Blood Pressure Sensor (Serial) ---
 * ESP32 Pin   | BP Sensor Pin | Wire Color   | Description
 * -------------------------------------------------------------------
 * VIN (5V)    | 5V MAX        | Red (2-pin)  | Sensor Power
 * GND         | GND           | Black(2-pin) | Sensor Power Ground
 * GND         | GND           | Black(5-pin) | Data Ground
 * GPIO 16(RX2)| TX            | Red (5-pin)  | Transmit from Sensor to ESP32
 * GPIO 17(TX2)| RX            | Orange(5-pin)| Receive by Sensor from ESP32
 * GPIO 23     | SIGNAL        | Brown (5-pin)| Trigger pin to start measurement
 *
 * --- MAX30102 Sensor (I2C) ---
 * ESP32 Pin   | MAX30102 Pin
 * -------------------------------------------------------------------
 * VIN (5V)    | VIN
 * GND         | GND
 * GPIO 22(SCL)| SCL
 * GPIO 21(SDA)| SDA
 * ===================================================================
 */

// --- Libraries for Sensors ---
#include <Wire.h>
#include "MAX30105.h"
#include "spo2_algorithm.h"

// --- Libraries for MQTT ---
#include <WiFi.h>
#include <PubSubClient.h>

// --- WiFi & MQTT Configuration ---
const char* ssid = "Dibs";
const char* password = "9830498602";
const char* mqtt_server = "broker.mqtt-dashboard.com"; 
const int mqtt_port = 1883;
const char* mqtt_topic = "health/vitals"; 

// --- WiFi and MQTT Client Objects ---
WiFiClient espClient;
PubSubClient client(espClient);

// --- Global variables for MAX30102 ---
MAX30105 particleSensor;
uint32_t irBuffer[100];
uint32_t redBuffer[100];
int32_t bufferLength = 100;
int32_t spo2;
int8_t validSPO2;
int32_t heartRate;
int8_t validHeartRate;

// --- Pin and Serial Definitions for Blood Pressure Sensor ---
const int TRIGGER_PIN = 23;
HardwareSerial& BPSerial = Serial2;

// --- Function Declarations ---
void setup_wifi();
void reconnect();
void measureSpo2AndHeartRate();
void waitForBPResult();
void parseAndDisplayBPData(String data);

void setup() {
  Serial.begin(115200);
  while (!Serial) { ; }

  // --- Initialize BP Sensor ---
  BPSerial.begin(9600, SERIAL_8N1, 16, 17);
  pinMode(TRIGGER_PIN, OUTPUT);
  digitalWrite(TRIGGER_PIN, HIGH);

  // --- Connect to WiFi and MQTT ---
  setup_wifi();
  client.setServer(mqtt_server, mqtt_port);
  
  // Increase the MQTT buffer size to ensure payload fits
  client.setBufferSize(512);

  Serial.println("\n=======================================================");
  Serial.println("      ESP32 Combined Health Monitor");
  Serial.println("=======================================================");
  Serial.println(">>> Press the start button on the BP machine        <<<");
  Serial.println(">>> to begin a measurement.                         <<<");
  Serial.println("=======================================================");
}

void loop() {
  // Maintain MQTT connection
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  // Listen for BP machine start signal
  if (BPSerial.available() > 0) {
    String dataString = BPSerial.readStringUntil('\n');
    dataString.trim();
    
    if (dataString.startsWith("start")) {
      Serial.println("\n--- Manual BP Measurement Detected ---");
      measureSpo2AndHeartRate();
      waitForBPResult();
    }
  }
}

// --- WiFi and MQTT Helper Functions ---
void setup_wifi() {
  delay(10);
  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(ssid);

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi connected");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    String clientId = "ESP32HealthClient-";
    clientId += String(random(0xffff), HEX);
    
    if (client.connect(clientId.c_str())) {
      Serial.println("connected");
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" try again in 5 seconds");
      delay(5000);
    }
  }
}

// --- Sensor Measurement Functions ---
void measureSpo2AndHeartRate() {
  Serial.println("\n--- Starting SpO2 Measurement ---");
  Serial.println("Initializing MAX30102...");

  if (!particleSensor.begin(Wire, I2C_SPEED_STANDARD)) {
    Serial.println("MAX30102 not found. Check wiring!");
    validSPO2 = 0;
    validHeartRate = 0;
    return;
  }

  particleSensor.setup();
  particleSensor.setPulseAmplitudeRed(0x0A);
  particleSensor.setPulseAmplitudeGreen(0);

  Serial.println("Reading SpO2 data... Please place your finger on the sensor.");
  
  for (int i = 0; i < bufferLength; i++) {
    // Keep MQTT connection alive while waiting for sensor data
    while (particleSensor.check() == false) {
      client.loop();
    }
    redBuffer[i] = particleSensor.getRed();
    irBuffer[i] = particleSensor.getIR();
    particleSensor.nextSample();
  }

  maxim_heart_rate_and_oxygen_saturation(irBuffer, bufferLength, redBuffer, &spo2, &validSPO2, &heartRate, &validHeartRate);
  Serial.println("SpO2 measurement complete.");
}

void waitForBPResult() {
  Serial.println("BP Measuring in progress... Please wait.");
  long startTime = millis();
  bool measurementSuccess = false;

  while (millis() - startTime < 60000) {
    // Keep MQTT connection alive during the long wait for BP data
    client.loop(); 

    if (BPSerial.available() > 0) {
      String dataString = BPSerial.readStringUntil('\n');
      dataString.trim();
      if (dataString.length() > 0 && dataString.startsWith("success")) {
        parseAndDisplayBPData(dataString);
        measurementSuccess = true;
        break;
      }
    }
  }

  if (!measurementSuccess) {
    Serial.println("\n--- Blood Pressure Measurement Failed ---");
  }

  Serial.println("\n=======================================================");
  Serial.println(">>> Press start on the BP machine for a new measurement. <<<");
  Serial.println("=======================================================");
}

// --- Data Parsing, Displaying, and Publishing Function ---
void parseAndDisplayBPData(String data) {
  int systolic = 0, diastolic = 0, pulse = 0;
  int firstComma = data.indexOf(',');
  int secondComma = data.indexOf(',', firstComma + 1);
  int thirdComma = data.indexOf(',', secondComma + 1);

  Serial.println("\n=======================================================");
  Serial.println("             Measurement Complete");
  Serial.println("=======================================================");

  Serial.println("\n--- Blood Pressure Results ---");
  if (firstComma > 0 && secondComma > 0 && thirdComma > 0) {
    systolic = data.substring(firstComma + 1, secondComma).toInt();
    diastolic = data.substring(secondComma + 1, thirdComma).toInt();
    pulse = data.substring(thirdComma + 1).toInt();

    Serial.print("Systolic Pressure (SYS): ");
    Serial.print(systolic);
    Serial.println(" mmHg");
    Serial.print("Diastolic Pressure (DIA): ");
    Serial.print(diastolic);
    Serial.println(" mmHg");
    Serial.print("Pulse Rate (from BP): ");
    Serial.print(pulse);
    Serial.println(" BPM");
  } else {
    Serial.println("Error: Could not parse the BP data string.");
  }
  
  Serial.println("\n--- SpO2 Results ---");
  if (validSPO2 && spo2 > 70) {
    Serial.print("Oxygen Saturation (SpO2): ");
    Serial.print(spo2);
    Serial.println(" %");
  } else {
    Serial.println("Oxygen Saturation (SpO2): Invalid reading");
    spo2 = 0; // Set to 0 if invalid
  }

  // --- Publish data to MQTT with requested JSON multi-line format ---
  String jsonData = "{\n"
                    "  \"name\": \"Worker 35\",\n"
                    "  \"department\": \"Production\",\n"
                    "  \"designation\": \"Operator\",\n"
                    "  \"city\": \"Kolkata\",\n"
                    "  \"systolic\": " + String(systolic) + ",\n"
                    "  \"diastolic\": " + String(diastolic) + ",\n"
                    "  \"spo2\": " + String(spo2) + "\n"
                    "}";

  char jsonChar[512];
  jsonData.toCharArray(jsonChar, 512);

  if (client.connected()) { 
    if (client.publish(mqtt_topic, jsonChar)) {
      Serial.println("\nData successfully published to MQTT topic: " + String(mqtt_topic));
      Serial.println("Payload sent:");
      Serial.println(jsonData);
    } else {
      Serial.println("\nFailed to publish data to MQTT.");
    }
  } else {
      Serial.println("\nMQTT client disconnected. Cannot publish.");
  }
}