# Active Resistance Haptic Rehabilitation Glove

**A Smart Biometric Feedback System for Neuromuscular Recovery**

## 📌 Project Overview

The **Active Resistance Haptic Rehabilitation Glove** is an intelligent assistive device designed for patients recovering from hand injuries, strokes, or motor impairments. Unlike traditional passive gloves, this system utilizes a **closed-loop feedback mechanism** to provide dynamic resistance training.

By measuring user input through high-precision sensors and responding with variable mechanical tension via high-torque servos, the glove creates a "smart gym" for each individual finger.

---

## 🚀 Key Features (Patent-Ready Concepts)

* **Dynamic Resistance Mapping:** Real-time adjustment of servo tension based on the user's current grip strength.
* **Variable Gain Control:** Software-defined "recovery curves" that can be adjusted to increase difficulty as the patient gets stronger.
* **Biometric Telemetry:** Continuous logging of force data and range-of-motion (ROM) metrics for medical progress tracking.
* **Safety "Kill-Switch" Logic:** Integrated software emergency stop that releases all servo tension if a sudden spike in force is detected (preventing injury).

---

## 🛠️ System Architecture

The model is built and simulated using the following stack:

* **Controller:** Arduino Uno / ESP32
* **Inputs:** 5x Precision Potentiometers (Simulating Force Sensitive Resistors - FSR)
* **Outputs:** 5x High-Torque Micro Servos
* **Simulation:** Wokwi Simulator / VS Code Integration
* **Firmware:** C++ (Arduino Framework)

---

## 📂 Project Structure

```text
├── sketch.ino        # Core control logic and servo-sensor mapping
├── diagram.json      # 3D Wiring and component layout
├── libraries.txt     # Dependency list (Servo library)
├── wokwi.toml        # Simulation configuration
└── README.md         # Documentation

```

---

## 🔧 Installation & Usage

1. **Local Setup:** Open the project folder in **VS Code**.
2. **Simulation:** * Ensure the **Wokwi Extension** is installed.
* Press `F1` and select `Wokwi: Start Simulator`.


3. **Operation:** * Rotate the potentiometers in the simulator to represent finger flexion.
* Observe the servos providing counter-rotational resistance based on the defined `gain` curve.
* Monitor the **Serial Monitor** for real-time telemetry logs.



---

## ⚖️ Intellectual Property

**Author:** Meet Potdar

**Status:** Research & Development Phase

**Potential Claims:** This project explores a unique method of using real-time sensor normalization to drive mechanical resistance in physical therapy devices.
