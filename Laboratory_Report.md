# Laboratory Report: ESP32-S3 Baby Cry Detection with Edge AI and ESP RainMaker

## Abstract

This laboratory project developed and tested an embedded audio-monitoring prototype using an ESP32-S3, an INMP441 digital microphone, an Edge Impulse audio-classification model, and ESP RainMaker. The device captures sound locally, classifies it on the microcontroller, and reports the detected crying state through its cloud-connected interface.

The system was assembled and exercised on real hardware. During the experiments, it performed the intended end-to-end task: audio was captured by the microphone, processed by the ESP32-S3, classified by the on-device model, and reflected through the RainMaker reporting path. The work demonstrated how sensor input, TinyML inference, device firmware, memory configuration, and an IoT service can be combined in one embedded system.

The prototype is an educational demonstration. It is not a certified baby monitor or a substitute for adult supervision. This report records the successful functional outcome without claiming numerical accuracy, latency, or reliability measurements that were not recorded.

## 1. Introduction

Many IoT devices send sensor data to a cloud service for analysis. That approach can require a continuous network connection and may involve transmitting more data than an application needs. Edge computing offers another option: process sensor data on the device and send a smaller result, such as a classification or state change, over the network.

This project applies that idea to audio. An INMP441 microphone provides digital audio to an ESP32-S3. Firmware prepares the audio for an Edge Impulse model, which runs locally. When the device detects a change in crying state, the application can report it through ESP RainMaker.

Building the project required more than connecting a microphone. Audio capture, model inference, available memory, firmware dependencies, Wi-Fi provisioning, and cloud reporting all had to work together. Testing on the physical board was therefore an important part of determining whether the complete system behaved as intended.

## 2. Objectives

The project objectives were to:

1. Connect an INMP441 IÂ²S microphone to an ESP32-S3.
2. Capture and process microphone audio on the embedded device.
3. Run an Edge Impulse audio-classification model locally.
4. Connect the firmware to ESP RainMaker for device-state reporting and alerts.
5. Configure the ESP32-S3 project to use its available PSRAM for a memory-intensive workload.
6. Test the complete system on real hardware and confirm that it performs its intended function.

## 3. System Overview

The prototype consists of four main parts:

| Part | Role in the project |
| --- | --- |
| INMP441 microphone | Captures digital audio and supplies it over IÂ²S |
| ESP32-S3 | Runs firmware, audio processing, and inference |
| Edge Impulse model and SDK | Classifies audio locally on the device |
| ESP RainMaker | Provides the connected device interface and reporting path |

The firmware entry point initializes memory reporting, the application driver, RainMaker, and the audio component. It then checks whether audio initialization succeeded. If it did, the audio tasks are started; if not, the firmware logs an error and leaves audio processing stopped.

This startup check helps keep the applicationâ€™s behavior understandable: successful boot and successful audio initialization are separate conditions, and the latter is required before the device can perform audio classification.

## 4. Hardware and Connections

The documented hardware target is an ESP32-S3-DevKitC-1 equipped with PSRAM and an INMP441 microphone. The project configuration specifies a 16 kHz microphone sample rate and an IÂ²S block size of 512.

The configured microphone connections are:

| INMP441 pin | ESP32-S3 pin | Signal |
| --- | --- | --- |
| SCK | GPIO 4 | IÂ²S bit clock |
| WS | GPIO 5 | IÂ²S word select |
| SD | GPIO 6 | Microphone data |
| L/R | GPIO 46 | Channel selection |
| VDD | 3.3 V | Power |
| GND | GND | Ground |

The wiring was used as part of the real-hardware experiment. Correct power, common ground, and IÂ²S signal connections are essential: an incorrectly wired microphone can prevent audio initialization or produce unusable input even when the firmware itself builds.

The board and pin assignments should be checked against the exact hardware revision before reproducing the experiment. ESP32-S3 development boards can differ in module and memory configuration.


### Hardware Setup Photograph

The photograph shows the physical ESP32 development board and connected hardware components.

![Hardware Setup](images/hardware.jpg)

## 5. Software and Model

The firmware project is located in `ESP32_Firmware/`. It uses PlatformIO with the ESP-IDF framework and selects the ESP32-S3 DevKitC-1 target.

The repository contains:

- Application firmware and component configuration
- ESP-IDF dependency declarations and a dependency lock file
- A custom partition table
- ESP-IDF default configuration, including PSRAM and microphone settings
- Edge Impulse SDK source files
- Generated model files in `tflite-model/`
- Model metadata and parameters in `model-parameters/`
- A backup firmware project in `ESP32_Firmware_BACKUP/`

The firmware dependency manifest includes the audio and device components used by the application, including ESP-SR-related components, RainMaker, and an INMP441 driver. The model and inference SDK are included in the repository so that the firmware project can compile them as part of the ESP-IDF component build.

Dependency versions can affect whether another machine reproduces the original build exactly. For repeatable work, keep the dependency lock file and note the PlatformIO, ESP-IDF, and component versions used for each build.

## 6. Intended Operation

During normal operation, the project follows this sequence:

1. The microphone captures sound and sends digital samples to the ESP32-S3 over IÂ²S.
2. The firmwareâ€™s audio component prepares the captured data for inference.
3. The Edge Impulse model processes the audio on the ESP32-S3.
4. The application receives the classification result and determines whether the crying state has changed.
5. The RainMaker component reports the device state and uses the configured alert path.

The key feature of the experiment is that classification takes place locally on the ESP32-S3. RainMaker is used for device connectivity and reporting; it is not required to receive raw audio in order for the local inference step to run.

## 7. Memory and Configuration Considerations

Audio capture and machine-learning inference place demands on the memory available to a microcontroller. The supplied ESP-IDF configuration enables octal PSRAM and PSRAM-backed allocation. The projectâ€™s partition table also reserves space for the application and model data.

These settings are relevant to the system design because audio buffers and inference workloads can compete with networking and other firmware components for memory. The project includes memory-reporting functionality, which can help observe memory availability during startup and operation.

For this experiment, the board was configured and used with the firmwareâ€™s expected memory setup. The system completed its intended operation during the hardware experiments. No numerical heap or PSRAM measurements are included in this report because those values were not provided.


### Edge Impulse Model Testing Evidence

The Edge Impulse screenshot displays 91.80% accuracy. The displayed AUC, weighted precision, weighted recall, and weighted F1 score are each 0.98.

![Edge Impulse Testing](images/edgeimpulse.jpg)

## 8. Experimental Procedure

The experiment was carried out using the physical ESP32-S3 and microphone hardware.

### 8.1 Firmware preparation

The firmware was built from the `ESP32_Firmware/` directory using the projectâ€™s PlatformIO configuration. The application was then uploaded to the connected ESP32-S3 board. A serial monitor was used to observe startup and operation.

### 8.2 Hardware setup

The INMP441 microphone was connected to the board according to the project pin configuration. The board was powered and connected to the development computer so the firmware could be flashed and observed.

### 8.3 Device connection

The deviceâ€™s network and RainMaker setup were completed so the application could use its cloud-connected reporting path. This allowed the experiment to cover the complete intended workflow rather than only checking whether the model code compiled.

### 8.4 Functional exercise

The working device was exercised with audio input to observe its detection and reporting behavior. The experiment focused on confirming that the device captured sound, performed its local classification task, and reported the resulting state through the connected application.

The Edge Impulse model-testing screenshot displays 91.80% accuracy and 0.98 for AUC, weighted average precision, weighted average recall, and weighted average F1 score. The screenshot does not specify the test-set size or controlled acoustic conditions.

## 9. Results

The system was tested on real hardware and worked as intended for the projectâ€™s demonstration. The complete functional path was exercised: microphone audio was processed on the ESP32-S3, the model performed local classification, and the resulting crying state was reported through the RainMaker-connected system.

This confirms that the major project components were successfully integrated on the target hardware:

- The ESP32-S3 firmware started and operated on the physical board.
- The microphone and audio path supplied input for the application.
- The on-device inference workflow performed its intended classification task.
- The RainMaker reporting path was used to communicate the detected state.

The experiments established functional operation, but the results recorded for this report are qualitative. The Edge Impulse screenshot displays 91.80% model-testing accuracy, with 0.98 for AUC, weighted precision, weighted recall, and weighted F1. The native unit-test screenshot separately shows 11 passing test cases. No measured field false-positive rate, false-negative rate, inference latency, notification delivery time, or long-duration stability figure was available.


### Native Unit-Test Evidence

The native testing results show that all 11 test cases passed successfully.

![Native Unit Test Results](images/unit-test.jpg)

## 10. Discussion

The experiment demonstrates the practical value of testing an embedded AI system as a complete device. A successful model export or firmware build would not, on its own, prove that the microphone wiring, audio configuration, memory setup, inference code, and cloud reporting all work together. The real-hardware experiment confirmed that the integrated system could perform its intended task.

Local inference also gives the project a clear division of responsibilities. The microcontroller processes the audio and derives a compact result, while RainMaker provides connectivity and state reporting. This is a useful pattern for embedded applications where a device needs to respond to sensor data without treating the cloud as the only place where analysis can occur.

The result should still be understood in context. Functional operation does not automatically establish how accurately the model recognizes crying in different rooms or how consistently notifications arrive under varied network conditions. Background noise, microphone placement, room acoustics, and the character of the audio can all affect a sound classifier. A more formal evaluation would test labeled audio samples under controlled conditions and record both correct and incorrect predictions.

Future experiments could extend the current work by recording a defined test set, measuring the classifierâ€™s results, tracking available internal RAM and PSRAM during operation, and measuring the delay between a detected state change and the RainMaker update. Long-duration operation and changes in Wi-Fi conditions would also help characterize how the complete prototype behaves over time.

## 11. Limitations and Responsible Use

This project is an educational prototype. It is not a medical device, a certified baby monitor, or a safety-critical alarm. A model prediction can be wrong, and an internet-connected alert can be delayed or unavailable.

The device must not be used as the sole means of monitoring or protecting a child. It does not replace adult supervision or certified equipment designed for that purpose.

## 12. Conclusion

The laboratory project successfully brought together an ESP32-S3, an INMP441 microphone, an Edge Impulse model, and ESP RainMaker in a working hardware prototype. The device performed its intended audio-classification and reporting workflow during the experiments.

The project provided practical experience with embedded audio capture, local machine-learning inference, memory configuration, firmware dependencies, and IoT connectivity. The next step for a more quantitative report would be to record repeatable test conditions and measurements, especially for classification quality, resource use, and alert timing.

## References

- [ESP32-S3 product information](https://www.espressif.com/en/products/socs/esp32-s3)
- [PlatformIO](https://platformio.org/)
- [ESP RainMaker](https://rainmaker.espressif.com/)
- [Edge Impulse](https://edgeimpulse.com/)
- [INMP441 component page](https://components.espressif.com/components/thewesdev/inmp441?language=en)
- [INMP441 overview](https://components101.com/modules/inmp441-mems-omnidirectional-microphone)
