# Automated Health Telemetry Device

## 📌 Overview
An IoT-enabled health tracking edge device designed to automate routine health screenings for high-altitude workers. This project digitizes compliance records and ensures real-time safety monitoring by capturing vital signs and transmitting them securely to the cloud.

## 🚀 Features
* **Dual Sensor Integration:** Extracts live data from a UART digital Blood Pressure monitor and an I2C MAX30102 pulse oximeter.
* **Non-Blocking Architecture:** Engineered with custom C++ firmware to ensure the MQTT and Wi-Fi connections remain completely stable during extended 60-second medical measurement cycles.
* **Cloud Telemetry:** Processes raw health vitals into structured JSON payloads and streams them over Wi-Fi to an MQTT broker for real-time dashboard integration.

## 🛠️ Hardware Components
* ESP32 Microcontroller
* Robosap Digital Blood Pressure Sensor (UART/Serial)
* MAX30102 Pulse Oximeter & Heart Rate Sensor (I2C)

## 🔌 Circuit Connections

| ESP32 Pin | Sensor / Component | Pin Name | Description |
| :--- | :--- | :--- | :--- |
| `VIN / 5V`| BP Sensor & MAX30102 | VCC / VIN | 5V Power Supply |
| `GND` | BP Sensor & MAX30102 | GND | Common Ground |
| `GPIO 16 (RX2)` | BP Sensor | TX | Transmit from BP to ESP32 |
| `GPIO 17 (TX2)` | BP Sensor | RX | Receive from ESP32 to BP |
| `GPIO 23` | BP Sensor | SIGNAL | Trigger pin to start BP measurement |
| `GPIO 21 (SDA)` | MAX30102 | SDA | I2C Data Line |
| `GPIO 22 (SCL)` | MAX30102 | SCL | I2C Clock Line |

## 💻 Software & Libraries Required
To compile this project, you will need the following libraries installed in your Arduino IDE:
* `PubSubClient.h` (for MQTT communication)
* `SparkFun MAX3010x Pulse and Proximity Sensor Library` (for I2C SpO2 reading)
* `spo2_algorithm.h` and `.cpp` (Custom algorithm files included in this repository)

## 📡 Example Data Payload
Upon a successful reading, the ESP32 constructs and publishes the following JSON payload to the MQTT broker:

```json
{
  "name": "Worker 35",
  "department": "Production",
  "designation": "Operator",
  "city": "Kolkata",
  "systolic": 120,
  "diastolic": 80,
  "spo2": 98
}
