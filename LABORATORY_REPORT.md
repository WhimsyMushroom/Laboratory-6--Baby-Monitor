# Laboratory Report: Smart IoT Baby Monitor Using ESP32-S3, Edge Impulse, and ESP RainMaker

## 1. Objectives
1. Develop an on-device Machine Learning (TinyML) audio classification system on the **ESP32-S3** to detect baby-crying events in real time.
2. Interface an **INMP441 I2S MEMS microphone** with the **ESP-SkaiNet Audio Front-End (AFE)** for 16 kHz audio capture and noise suppression.
3. Integrate **Edge Impulse**'s C++ SDK (`tflite-model` and `model-parameters`) into an ESP-IDF / PlatformIO firmware project.
4. Connect the device to **ESP RainMaker** to provision Wi-Fi via BLE/QR code, report device state, and send mobile push notifications when crying is detected.
5. Manage internal RAM and external **Octal SPIRAM (PSRAM)** effectively to prevent heap exhaustion during concurrent audio processing, ML inference, and Wi-Fi/MQTT communication.

---

## 2. Technical Requirements & Hardware Setup
- **Microcontroller**: ESP32-S3-DevKitC-1 (with Octal PSRAM enabled)
- **Audio Sensor**: INMP441 Omnidirectional I2S MEMS Microphone
- **Software & Platforms**:
  - **PlatformIO** (`espressif32@^8.0.0`, `framework = espidf`)
  - **Edge Impulse** (for training, quantizing, and exporting the `int8` C++ library)
  - **ESP RainMaker** (Cloud platform & mobile app for Android/iOS)
  - **Amazon Alexa** (Optional voice assistant routine integration)

### Hardware Connections (INMP441 to ESP32-S3)
- `SCK` → `GPIO 4`
- `WS` → `GPIO 5`
- `SD` → `GPIO 6`
- `L/R` → `GPIO 46`
- `VDD` → `3.3V`, `GND` → `GND`

---

## 3. System Architecture
The system consists of three main layers:
1. **Audio Acquisition & Pre-processing (`AppAudio` + `ESP-SkaiNet`)**:
   - Captures 16 kHz, 32-bit I2S audio samples from the INMP441 (`MIC_BLOCK_SIZE = 512`), shifts them to 16-bit PCM, and feeds them into the ESP-SkaiNet Voice Communication AFE (`AFE_TYPE_VC`, `AFE_MODE_LOW_COST`).
   - Stores 16,000 normalized samples (1 second of audio) in a circular buffer (`m_audio_buffer`) and flattens them into `m_features` under a `std::mutex`.
2. **TinyML Inference (`Edge Impulse SDK`)**:
   - `actionTask` runs `run_classifier()` every 1,000 ms on the 16,000-sample window.
   - Compares the output probabilities for `crying` (index `0`) and `noise` (index `1`).
   - Triggers a state-change callback whenever `crying_detected != m_crying`.
3. **Cloud & Notification (`AppRmaker` + `AppDriver`)**:
   - `AppDriver` initializes NVS flash and starts `app_network` for BLE/QR-code Wi-Fi provisioning.
   - `AppRmaker` registers a RainMaker node (`Baby node`), a `Cry sensor` device, and a read-only `Baby crying` toggle parameter.
   - When crying is detected, `esp_rmaker_param_update_and_report()` updates the cloud state and `esp_rmaker_raise_alert("crying")` sends a push notification to the user's phone.

---

## 4. Memory Management Strategy
Running ESP-SkaiNet AFE, Edge Impulse TFLite Micro, and ESP RainMaker (Wi-Fi + MQTT + TLS) simultaneously exceeds the ESP32-S3's internal SRAM. To solve this:
- **SPIRAM `malloc()`**: `CONFIG_SPIRAM_USE_MALLOC=y` and `CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=1024` are enabled in `sdkconfig.esp32-s3`, automatically placing allocations larger than 1 KB (such as `m_audio_buffer` and `m_features`, 64 KB each) into external PSRAM.
- **Task Placement**: `feedTask` (8 KB stack) is pinned to Core 0, while `detectTask` (4 KB) and `actionTask` (4 KB) are pinned to Core 1.
- **Heap Monitoring (`AppMem`)**: Logs free/total internal RAM and SPIRAM at startup and every 5 seconds via `esp_timer`.

---

## 5. Testing & Expected Results
1. **Build & Flash**: Compile and upload `ESP32_Firmware` using PlatformIO (`pio run --target upload`).
2. **Provisioning**: Open the serial monitor (`115200` baud), scan the printed QR code with the **ESP RainMaker** app, and connect the ESP32-S3 to Wi-Fi.
3. **Verification**:
   - Confirm `Cry sensor` appears in the ESP RainMaker app.
   - Play a baby-crying audio clip near the INMP441 microphone.
   - **Serial Output**: Logs show `Top prediction: crying (...)`, `Crying state changed: DETECTED`, and `Reporting alert: {"esp.alert.str":"crying"}`.
   - **Mobile App**: A push notification (`crying`) appears on the mobile device and is recorded under `Settings/Notifications`.

---

## 6. Conclusion
This laboratory demonstrates the end-to-end integration of **Edge AI** and **Cloud IoT** on a resource-constrained microcontroller. By offloading audio classification to the ESP32-S3 using Edge Impulse and leveraging external PSRAM for large buffers, the system achieves low-latency, privacy-preserving baby-cry detection with reliable cloud alerting via ESP RainMaker.
