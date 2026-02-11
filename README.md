# Automated Tea Dispenser

A smart dispensing system designed to measure, mix, and monitor loose-leaf tea blends with precision. This project was developed as a senior design capstone at the University of Illinois Urbana-Champaign and integrates hardware control, sensor feedback, and web-based interaction using an ESP32 microcontroller.

## Features

- 🫖 **Automated Dispensing**: Dispenses precise quantities of dry tea leaves using a custom-built motorized scooping mechanism.
- 🌡️ **Environmental Monitoring**: Uses temperature and humidity sensors to track the condition of stored tea and indicate freshness via LED alerts.
- 📉 **Inventory Awareness**: Employs infrared sensors to detect low tea levels and notify users when a refill is needed.
- 🌐 **Web Interface**: ESP32-hosted web server allows remote control and status monitoring of the dispenser over Wi-Fi.
- ⚙️ **Multi-Container Support**: Designed to rotate and dispense from multiple tea bins, allowing for blend customization.

## Tech Stack

- **Microcontroller**: ESP32
- **Languages**: C++, Arduino, Javascript
- **Motor Control**: Stepper motor (28BYJ-48) with ULN2003 driver
- **Sensors**: 
  - DHT11 (Temp/Humidity)
  - IR level detectors
  - Adafruit load sensor
- **Web Server**: ESP32 HTTP (with plans for asynchronous upgrade)
- **Power Management**: External 5V supply for stable multi-motor operation

## Project Goals

- Demonstrate real-time embedded control with sensor feedback.
- Combine hardware design with software integration for IoT applications.
- Deliver a working prototype suitable for kitchen or smart home environments.

## Future Work

- Integrate load cell for exact weight measurement
- Improve motor efficiency and reduce idle current draw
- Expand to mobile app control or Alexa integration

## Demo

https://youtu.be/K-xlhBkoNjg

---

Built by a team of three engineers — two software-focused, one hardware — as part of ECE 445: Senior Design Laboratory.

