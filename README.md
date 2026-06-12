# Agrometeorological-Monitoring-System
Source code for an IoT-based Agrometeorological Monitoring and Control System using STM32, NodeMCU ESP8266, LoRa, and Firebase.

# Agrometeorological Monitoring System
**Remote Agrometeorological Monitoring and Control System**

This repository contains the source code and hardware design for a graduation thesis applying Internet of Things (IoT) technology to smart agriculture. The system collects environmental data at the farming site, transmits it wirelessly via LoRa, and synchronizes it with the cloud (Firebase). This architecture allows users to remotely monitor conditions and control agricultural actuators via a mobile application.

---

## 🌟 Key Features

*   **Environmental Data Collection:** Continuously measures parameters such as soil moisture, soil pH, wind speed, and rainfall at the cultivation area.
*   **Long-Range Communication (LoRa):** Enables wireless, low-power data transmission between the field sensor node and the central station over long distances (tested under 2km).
*   **Real-Time Monitoring:** Displays local data on an OLED screen and provides remote monitoring capabilities via a Smartphone application.
*   **Automated Actuator Control:** Allows remote toggling (ON/OFF) of 4 agricultural subsystems:
    *   Water irrigation pump.
    *   Automated retractable roof motor.
    *   Heating lamp system for temperature control.
    *   Pesticide/fertilizer spraying pump.
*   **Renewable Energy:** The satellite node operates independently outdoors using an integrated solar panel and lithium battery storage system.

---

## 🛠 Hardware Architecture

The system is designed with a distributed architecture comprising two main blocks:

### 1. Satellite Node (Monitoring Area)
*   **Main Microcontroller:** STM32F103C8T6.
*   **Wireless Communication:** LoRa Module SX1278 (RA-02).
*   **Input Sensors:** Wind, rain, soil moisture, and soil pH sensors (includes custom-built and manually calibrated mechanical sensors).
*   **Power Supply:** Solar panel system combined with a lithium battery.

### 2. Central Station (Gateway & Local Monitoring)
*   **Main Microcontroller:** NodeMCU ESP8266.
*   **Wireless Communication:** LoRa Module SX1278 (for receiving sensor data) & WiFi (for Internet connectivity).
*   **Display:** 0.96-inch I2C OLED Display (SSD1306).
*   **Control Block:** Relay modules to trigger 220V/12V electrical agricultural devices.

---

## 💻 Protocols & Software Platforms

*   **Local Communication (Node to Gateway):** LoRa/LoRaWAN Protocol (SPI communication interface).
*   **Cloud Communication:** MQTT Protocol.
*   **Database:** Firebase (Realtime Database / Cloud Firestore).
*   **Development Tools:**
    *   *Hardware:* Altium Designer (PCB Layout & Design).
    *   *Firmware:* Arduino IDE (ESP8266), STM32CubeMX & KeilC/STM32CubeIDE (STM32).
    *   *Mobile Application:* Android Studio.

---

## 👤 Author Information

*   **Developed by:** Vo Van Tuan (Cohort 62 - Electronics & Industrial Informatics Engineering)
*   **Institution:** University of Transport and Communications (UTC)
*   **Supervisor:** MSc. Nguyen Trung Thi Hoa Trang
