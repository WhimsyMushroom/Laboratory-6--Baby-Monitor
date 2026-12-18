#include <cstring>
#include <cstdio>
#include <driver/uart.h>
#include <esp_log.h>
#include <esp_rmaker_system_ctrl.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace {
bool (*save_callback)(bool) = nullptr;

void command_task(void *)
{
    constexpr uart_port_t uart = UART_NUM_0;
    if (uart_driver_install(uart, 512, 0, 0, nullptr, 0) != ESP_OK) {
        ESP_LOGE("MonitorCommands", "Could not open serial command input");
        vTaskDelete(nullptr);
        return;
    }
    ESP_LOGI("MonitorCommands", "Commands: wifi-setup, save crying, save noise");
    char line[64] = {};
    size_t length = 0;
    bool overflow = false;
    while (true) {
        uint8_t ch;
        if (uart_read_bytes(uart, &ch, 1, portMAX_DELAY) != 1) continue;
        if (ch == '\r' || ch == '\n') {
            if (!overflow && length) {
                line[length] = 0;
                if (strcmp(line, "wifi-setup") == 0) {
                    ESP_LOGI("MonitorCommands", "Resetting Wi-Fi settings for provisioning");
                    esp_err_t err = esp_rmaker_wifi_reset(0, 2);
                    if (err != ESP_OK) ESP_LOGE("MonitorCommands", "Wi-Fi reset failed: %s", esp_err_to_name(err));
                } else if (strcmp(line, "save crying") == 0 || strcmp(line, "save noise") == 0) {
                    if (!save_callback || !save_callback(strcmp(line, "save crying") == 0))
                        ESP_LOGW("MonitorCommands", "A save request is already pending");
                } else {
                    ESP_LOGI("MonitorCommands", "Commands: wifi-setup, save crying, save noise");
                }
            }
            length = 0;
            overflow = false;
        } else if (ch >= 32 && ch < 127) {
            if (length < sizeof(line) - 1) line[length++] = static_cast<char>(ch);
            else overflow = true;
        }
    }
}
}

void start_monitor_commands(bool (*callback)(bool))
{
    save_callback = callback;
    if (xTaskCreate(command_task, "monitor_commands", 4096, nullptr, 3, nullptr) != pdPASS)
        ESP_LOGE("MonitorCommands", "Could not start serial command task");
}
