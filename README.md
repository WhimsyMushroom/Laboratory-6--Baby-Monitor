<div align="center">

#  Smart IoT Baby Monitor (ESP32-S3 + Edge Impulse + ESP RainMaker)

[![Platform](https://img.shields.io/badge/Platform-ESP32--S3-blue?logo=espressif)](https://www.espressif.com/en/products/socs/esp32-s3)
[![Framework](https://img.shields.io/badge/Framework-ESP--IDF%20%7C%20PlatformIO-orange?logo=platformio)](https://platformio.org/)
[![ML Platform](https://img.shields.io/badge/TinyML-Edge%20Impulse-00C58E?logo=edgeimpulse)](https://edgeimpulse.com/)
[![Cloud](https://img.shields.io/badge/Cloud-ESP%20RainMaker-red)](https://rainmaker.espressif.com/)
[![Audio](https://img.shields.io/badge/Audio-INMP441%20I2S%20MEMS-lightgrey)](https://components101.com/modules/inmp441-mems-omnidirectional-microphone)

**Laboratory 6: Edge AI Audio Classification & Cloud IoT Notification System**

</div>

**Authors:**  
Miche Louie B. AcompaÃ±ado  
Shyane Novelle R. Canayan  
Emmery Mendoza  

**Program:** BS Computer Applications â€” Mindanao State University â€“ Iligan Institute of Technology (MSU-IIT)  
**Course:** BCA152 â€“ Microcontrollers  
**Instructor:** Asst. Prof. Paul Rodolf P. Castor, M.Sc.

---

##  Overview

This project implements an **Edge AI-powered Smart Baby Monitor** on the **ESP32-S3** microcontroller. It continuously captures ambient audio using an **INMP441 I2S MEMS microphone**, pre-processes the audio stream with **ESP-SkaiNet Audio Front-End (AFE)**, and runs an on-device **TensorFlow Lite Micro** model generated via **Edge Impulse** to classify whether a baby is crying (`crying`) or if the sound is background noise (`noise`).

When a crying event is detected, the ESP32-S3 updates its device state on **ESP RainMaker** and triggers a real-time push notification/alert to the user's **ESP RainMaker mobile app** (Android/iOS), with optional **Amazon Alexa** routine integration.

---

##  Key Features

- **On-Device TinyML Inference**: Real-time 16 kHz audio classification (`crying` vs. `noise`) using an Edge Impulse quantized (`int8`) modelâ€”no cloud audio streaming required.
- **Audio Front-End (AFE) Pre-processing**: Uses `ESP-SkaiNet` (`AFE_TYPE_VC`, `AFE_MODE_LOW_COST`) for noise suppression and normalization.
- **PSRAM Memory Optimization**: Moves large 64 KB audio/feature buffers (`m_audio_buffer`, `m_features`) to external **Octal SPIRAM** (`CONFIG_SPIRAM_USE_MALLOC=y`) while keeping the I2S feed task in internal RAM for stability.
- **ESP RainMaker Cloud Integration**:
  - BLE/Wi-Fi QR-code device provisioning.
  - Real-time `Cry sensor` device with a `Baby crying` toggle parameter.
  - Instant mobile push alerts via `esp_rmaker_raise_alert("crying")`.
- **Runtime Heap Monitoring**: Periodic 5-second internal RAM and SPIRAM usage logging via `AppMem`.

---

##  Hardware & Circuit Diagram

### Components
- **ESP32-S3-DevKitC-1** (with Octal PSRAM)
- **INMP441** Omnidirectional I2S MEMS Microphone
- Jumper wires & breadboard

### Pinout (INMP441 â†’ ESP32-S3)
| INMP441 Pin | ESP32-S3 GPIO | Description |
| :--- | :--- | :--- |
| `SCK` (BCLK) | `GPIO 4` | I2S Bit Clock (`CONFIG_INMP441_SCK_PIN`) |
| `WS` (LRCLK) | `GPIO 5` | I2S Word Select (`CONFIG_INMP441_WS_PIN`) |
| `SD` (DOUT) | `GPIO 6` | I2S Data Out (`CONFIG_INMP441_SD_PIN`) |
| `L/R` | `GPIO 46` | Left/Right Channel Select (`CONFIG_INMP441_LR_PIN`) |
| `VDD` | `3.3V` | Power Supply |
| `GND` | `GND` | Ground |

### Circuit Diagram
<div align="center">
<img width="487" height="810" alt="Circuit Diagram" src="https://github.com/user-attachments/assets/7665e614-f60e-4428-abf9-f31ae09f1a03" />
</div>

---


## Project Evidence

### Edge Impulse Model Testing

The Edge Impulse model testing results display 91.80% accuracy.

![Edge Impulse Results](images/edgeimpulse.jpg)

### Hardware Implementation

Physical ESP32 development board and sensor connections.

![Hardware Setup](images/hardware.jpg)

### Unit Testing

All 11 native unit test cases passed.

![Unit Test Results](images/unit-test.jpg)


## Project Evidence

### Edge Impulse Model Testing

The model testing results display 91.80% accuracy.

![Edge Impulse Results](images/edgeimpulse.jpg)

### Hardware Implementation

Physical ESP32 development board and microphone connections.

![Hardware Setup](images/hardware.jpg)

### Unit Testing

All 11 native unit test cases passed.

![Unit Test Results](images/unit-test.jpg)

##  Software Architecture

The firmware is organized into modular C++ classes inside `ESP32_Firmware/include/` and `ESP32_Firmware/src/`:

- **`AppAudio`** (`AppAudio.hpp`):
  - `feedTask` (Core 0): Reads 32-bit I2S samples from the INMP441, converts them to 16-bit PCM, and feeds them to the ESP-SkaiNet AFE.
  - `detectTask` (Core 1): Fetches processed audio chunks from the AFE into a 16,000-sample circular buffer (`m_audio_buffer`) and flattens them into `m_features`.
  - `actionTask` (Core 1): Runs `run_classifier()` every 1,000 ms via the Edge Impulse SDK and invokes the RainMaker callback when the crying state changes.
- **`AppRmaker`** (`AppRmaker.hpp`): Initializes the `Baby node` (`esp.node.sensor`), creates the `Cry sensor` device, and reports state updates/alerts to ESP RainMaker.
- **`AppDriver`** (`AppDriver.hpp`): Initializes NVS flash and starts `app_network` for Wi-Fi/BLE provisioning.
- **`AppMem`** (`AppMem.hpp`): Prints internal and SPIRAM heap statistics at boot and every 5 seconds.

---

##  Getting Started

### Prerequisites
- **PlatformIO** (VS Code extension or CLI) with `espressif32@^8.0.0` (ESP-IDF framework)
- **ESP RainMaker** mobile app ([Android](https://play.google.com/store/apps/details?id=com.espressif.rainmaker) / [iOS](https://apps.apple.com/app/esp-rainmaker/id1497491540))

### Build & Flash
1. Open the `ESP32_Firmware/` folder in VS Code with PlatformIO, or run from the terminal:
   ```bash
   cd ESP32_Firmware
   pio run
   ```
2. Connect your ESP32-S3 via USB and upload the firmware:
   ```bash
   pio run --target upload
   ```
3. Open the serial monitor (`115200` baud):
   ```bash
   pio device monitor -b 115200
   ```
4. Scan the **QR code** printed in the serial monitor using the **ESP RainMaker** app (`Add Device`) to provision Wi-Fi.
5. Play a baby-crying audio sample near the INMP441 microphone and observe the serial logs and mobile push notification.

---

##  References

- [Edge Impulse C++ Inferencing SDK](https://github.com/edgeimpulse/inferencing-sdk-cpp)
- [Edge Impulse Public Project: Baby-cry-detector](https://studio.edgeimpulse.com/public/92154/latest)
- [Espressif ESP-RainMaker](https://github.com/espressif/esp-rainmaker)
- [Developing IoT Projects with ESP32 (2nd Edition) - Packt](https://github.com/PacktPublishing/Developing-IoT-Projects-with-ESP32-2nd-edition)
- [INMP441 ESP-IDF Component](https://components.espressif.com/components/thewesdev/inmp441?language=en)
- [INMP441 MEMS Microphone Datasheet Overview](https://components101.com/modules/inmp441-mems-omnidirectional-microphone)
