# NavCane – Smart Navigation Cane

Low-Power Embedded Assistive Device for Obstacle Detection

<img src="img/NavCanePrototype.png" width="500"/>

---

# Overview

NavCane is a smart navigation cane prototype designed to assist visually impaired users by detecting obstacles before physical contact occurs.

Traditional white canes only detect obstacles when they physically touch them. NavCane improves this by using a **Time-of-Flight distance sensor**, a **microcontroller**, and **haptic feedback** to warn the user about nearby obstacles in advance.

The system is implemented as a **low-power embedded device** using an **ESP32 microcontroller**. A vibration motor provides tactile feedback while **Bluetooth Low Energy (BLE)** allows real-time monitoring and debugging during development.

This project demonstrates:

- Embedded systems design
- Hardware–software integration
- BLE communication
- Sensor interfacing
- Low-power device design

<img src="img/Circuit diagram.png" width="700"/>


---

# Key Features

- Real-time obstacle detection
- Haptic feedback via vibration motor
- Bluetooth Low Energy monitoring
- Modular embedded system architecture
- Battery-powered design

---

# Hardware Components

| Component | Description |
|--------|-------------|
| ESP32 DevKitC V4 | Main microcontroller |
| VL53L0X | Time-of-Flight distance sensor |
| Coin vibration motor | Haptic feedback |
| Logic-level MOSFET | Motor driver |
| Flyback diode | Motor protection |
| LiPo battery | Power supply |
| TP4056 charger module | Battery charging |

---

# System Architecture

NavCane follows a **layered embedded system architecture**.

<img src="img/System-Architecture.png" width="700"/>


### Sensor Layer
Collects environmental data.

- VL53L0X Time-of-Flight sensor

### Processing Layer
Handles system logic.

- ESP32 microcontroller
- Distance processing
- Decision logic

### Actuation Layer
Provides feedback to the user.

- Vibration motor
- MOSFET driver

### Communication Layer

- Bluetooth Low Energy (BLE)
- Custom GATT service

### Power Layer

- LiPo battery
- Charging module
- Hardware power switch

---

# How It Works

1. The **VL53L0X sensor** measures the distance to objects in front of the cane.
2. Distance data is processed by the **ESP32**.
3. When an obstacle is detected within a defined range, the system activates **vibration feedback**.
4. The vibration intensity changes depending on the distance.

This allows users to react **before the cane physically hits an object**.

---

# BLE Monitoring

NavCane implements **Bluetooth Low Energy (BLE)** using the **NimBLE stack**.

The ESP32 acts as a **GATT server** and exposes characteristics such as:

- Distance measurements
- Obstacle detection status

BLE data can be inspected using:

- **nRF Connect (mobile or desktop)**

<img src="img/NrfConnect.PNG" width="350"/>


---

# Repository Structure

```
NavCane
│
├── components
│   ├── ble_navcane
│   │   ├── ble_navcane.c
│   │   ├── ble_navcane.h
│   │   └── CMakeLists.txt
│   │
│   ├── vibration
│   │   ├── vibration.c
│   │   ├── vibration.h
│   │   └── CMakeLists.txt
│   │
│   └── vl53l0x
│       ├── vl53l0x.c
│       ├── vl53l0x.h
│       └── CMakeLists.txt
│
├── img
│
├── main
│   ├── main.c
│   └── CMakeLists.txt
│
└── readme.md
```

---

# Development Environment

The firmware is developed using:

- **ESP-IDF**
- **VS Code**
- **ESP-IDF Extension**



---

# Example Feedback Logic

| Distance | Feedback |
|--------|-------------|
| > 100 cm | No vibration |
| 50–100 cm | Slow vibration |
| 20–50 cm | Fast vibration |
| < 20 cm | Continuous vibration |

---