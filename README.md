# 🌿 Smart Farm IoT Node (ESP32)

A robust firmware solution for smart agricultural environment monitoring using the ESP32 ecosystem. This device collects sensor data (Temperature, Humidity, Light) and transmits it to **Adafruit IO** via MQTT, featuring a noise-filtering algorithm and a user-friendly web provisioning interface.

![Status](https://img.shields.io/badge/Status-Active-success)
![Platform](https://img.shields.io/badge/Platform-ESP32-blue)
![Framework](https://img.shields.io/badge/Framework-ESP--IDF-red)

## 🚀 Key Features

* **Precision Monitoring:**
    * Real-time tracking of Temperature & Humidity (DHT22).
    * Ambient Light monitoring (LDR/Photoresistor).
    * **Advanced Data Processing:** Implements a **Trimmed Mean Algorithm** to filter out sensor noise and outliers before transmission.
* **IoT Connectivity:**
    * Seamless MQTT integration with **Adafruit IO**.
    * Remote configuration support (Update data interval, switch WiFi networks remotely).
* **Smart Provisioning (Wifi Manager):**
    * **Captive Portal:** Automatically redirects users to the configuration page (`http://farm-setup.com`) when connected to the device's hotspot.
    * **Web App:** A modern, English-interface web app hosted on the ESP32 for scanning WiFi, entering credentials, and configuring system parameters.
    * **No Hardcoding:** WiFi credentials and MQTT keys are stored securely in NVS (Non-Volatile Storage).
* **System Reliability:**
    * Auto-reconnect logic for both WiFi and MQTT.
    * Visual status feedback via LED indicators.
    * Dual-mode operation: Configuration Mode (SoftAP) vs. Operation Mode (Station).

## 🛠 Hardware Requirements

| Component | Description | Pin Configuration (Default) |
| :--- | :--- | :--- |
| **ESP32 / ESP32-S3** | Main Microcontroller | - |
| **DHT22 / DHT11** | Temp & Hum Sensor | GPIO 11 (SDA), GPIO 12 (SCL) |
| **LDR (Photoresistor)** | Light Sensor | ADC Pin (GPIO 1) |
| **LED Status** | Status Indicator | GPIO 48 |
| **Push Button** | Config Trigger (BOOT) | GPIO 0 |

> **Note:** Pin mappings can be modified in `main/app_config.h`.

## 🗂 Project Structure

```text
├── components/
│   ├── app_common/             # Shared configuration
│   │   ├── app_config.h
│   │   └── CMakeLists.txt
│   ├── app_mqtt/               # MQTT Connection & Adafruit IO handling
│   │   ├── app_mqtt.c
│   │   ├── app_mqtt.h
│   │   └── CMakeLists.txt
│   ├── app_nvs/                # Flash Storage Manager (WiFi, User, Pass)
│   │   ├── app_nvs.c
│   │   ├── app_nvs.h
│   │   └── CMakeLists.txt
│   ├── app_webserver/          # Web Interface & Captive Portal
│   │   ├── app_webserver.c
│   │   ├── app_webserver.h
│   │   └── CMakeLists.txt
│   ├── app_wifi/               # WiFi Driver (AP, STA, APSTA modes)
│   │   ├── app_wifi.c
│   │   ├── app_wifi.h
│   │   └── CMakeLists.txt
│   ├── bsp_button/             # Button Handler (BOOT Button)
│   │   ├── bsp_button.c
│   │   ├── bsp_button.h
│   │   └── CMakeLists.txt
│   └── bsp_sensors/            # Sensor Drivers (DHT22, LDR)
│       ├── bsp_sensors.c
│       ├── bsp_sensors.h
│       └── CMakeLists.txt
├── main/
│   ├── inc/                    # Main App Header Files
│   │   ├── data_manager.h
│   │   └── wifi_manager.h
│   ├── src/                    # Main App Source Files
│   │   ├── data_manager.c
│   │   └── wifi_manager.c
│   ├── CMakeLists.txt
│   └── main.c                  # Entry point (app_main)
├── CMakeLists.txt              # Project Build Config
└── README.md
```

## ⚙️ Installation & Build

1.  **Prerequisites:**
    * **ESP-IDF** (v5.x recommended).
    * **VS Code** with Espressif IDF Extension.

2.  **Clone the Repository:**
    ```bash
    git clone [https://github.com/QUANGPPM/embedded-system-assigment.git](https://github.com/QUANGPPM/embedded-system-assigment.git)
    cd embedded-system-assigment
    ```

3.  **Build & Flash:**
    * Check `main/app_config.h` to match your hardware wiring.
    * Run the following commands:
    ```bash
    idf.py build
    idf.py -p COMx flash monitor
    ```
    *(Replace `COMx` with your ESP32 port, e.g., `COM3` or `/dev/ttyUSB0`)*

## 📖 Usage Guide

### 1. Configuration Mode (Provisioning)
Triggered when the device is new (no saved WiFi) or by holding the **BOOT Button for 1.5 seconds**.
* **LED:** Blinking.
* **WiFi Hotspot:** Connect to `FARM_SETUP` (Password: `12345678`).
* **Web Interface:**
    1.  A portal should open automatically. If not, visit `http://farm-setup.com` or `192.168.4.1`.
    2.  **Scan Networks:** Find your home WiFi.
    3.  **Credentials:** Enter WiFi Password, Adafruit IO Username, and Active Key.
    4.  **Save & Reboot:** The device will restart and apply settings.

### 2. Operation Mode (Normal Run)
Triggered automatically after a successful configuration.
* **LED:** Solid ON.
* **Activity:** The device reads sensors, processes data using the Trimmed Mean algorithm, and publishes to the Cloud.

## ☁️ Adafruit IO Setup

To visualize data, create the following Feeds in your Adafruit IO dashboard (Group: `yolofarm` is recommended):

| Feed Key | Description | Type |
| :--- | :--- | :--- |
| `farm-temperature` | Sensor Temperature | Data Stream |
| `farm-humidity` | Sensor Humidity | Data Stream |
| `farm-light` | Light Intensity | Data Stream |
| `farm-send-interval` | Control Data Rate (ms) | Control/Slider |
| `farm-wifi-ssid` | Remote WiFi Update | Text |
| `farm-wifi-password` | Remote WiFi Update | Text |

## 🐞 Troubleshooting

* **Error: "Connection refused, not authorized"**
    * Verify your Adafruit IO Username and Active Key (Key usually starts with `aio_...`).
    * Check if you are sending data too fast (Free accounts are limited to ~30-60 data points/minute).
* **Cannot find "FARM_SETUP" WiFi**
    * Ensure the device is powered on.
    * Hold the **BOOT** button for at least 3 seconds to force Config Mode.
* **Webserver Scan Failed**
    * Ensure the firmware is compiled with `WIFI_MODE_APSTA` enabled in `app_wifi.c` (already handled in the latest release).

## 👨‍💻 Author

**Võ Huy Quang**
* 📧 Email: [vohuyquang250404@gmail.com](mailto:vohuyquang250404@gmail.com)