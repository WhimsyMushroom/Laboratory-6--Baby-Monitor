#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

// Keep the project API key out of the normal source tree. Create
// edge_impulse_secrets.h locally when upload is needed; it is ignored by git.
#if __has_include("edge_impulse_secrets.h")
#include "edge_impulse_secrets.h"
#endif

#ifndef EDGE_IMPULSE_API_KEY
#define EDGE_IMPULSE_API_KEY ""
#endif

#ifndef EDGE_IMPULSE_UPLOAD_ENABLED
#define EDGE_IMPULSE_UPLOAD_ENABLED 1
#endif

#ifndef EDGE_IMPULSE_UPLOAD_INTERVAL_MS
#define EDGE_IMPULSE_UPLOAD_INTERVAL_MS 3000
#endif
#ifndef EDGE_IMPULSE_AUTO_UPLOAD_ENABLED
#define EDGE_IMPULSE_AUTO_UPLOAD_ENABLED 1
#endif
#ifndef EDGE_IMPULSE_COLLECTION_LABEL
#define EDGE_IMPULSE_COLLECTION_LABEL ""
#endif

namespace app
{
    class AppEdgeImpulse
    {
    private:
        static constexpr const char *TAG = "AppEdgeImpulse";
        static constexpr const char *UPLOAD_URL =
            "https://ingestion.edgeimpulse.com/api/training/files";
        static constexpr const char *BOUNDARY =
            "----BabyMonitorEdgeImpulseBoundary";

        struct UploadJob
        {
            int16_t *samples;
            size_t sample_count;
            size_t start_offset;
            QueueHandle_t recycle_queue;
            char label[16];
            uint32_t sequence;
        };

        QueueHandle_t m_queue = nullptr;
        TaskHandle_t m_task = nullptr;

        static bool write_all(
            esp_http_client_handle_t client,
            const uint8_t *data,
            size_t length
        )
        {
            size_t written = 0;
            while (written < length)
            {
                const int result = esp_http_client_write(
                    client,
                    reinterpret_cast<const char *>(data + written),
                    static_cast<int>(length - written)
                );

                if (result <= 0)
                {
                    return false;
                }

                written += static_cast<size_t>(result);
            }

            return true;
        }

        static void write_u16_le(uint8_t *dst, uint16_t value)
        {
            dst[0] = static_cast<uint8_t>(value & 0xffu);
            dst[1] = static_cast<uint8_t>((value >> 8) & 0xffu);
        }

        static void write_u32_le(uint8_t *dst, uint32_t value)
        {
            dst[0] = static_cast<uint8_t>(value & 0xffu);
            dst[1] = static_cast<uint8_t>((value >> 8) & 0xffu);
            dst[2] = static_cast<uint8_t>((value >> 16) & 0xffu);
            dst[3] = static_cast<uint8_t>((value >> 24) & 0xffu);
        }

        static void make_wav_header(
            uint8_t *header,
            uint32_t sample_count,
            uint32_t sample_rate
        )
        {
            memset(header, 0, 44);
            memcpy(header + 0, "RIFF", 4);
            memcpy(header + 8, "WAVE", 4);
            memcpy(header + 12, "fmt ", 4);
            write_u32_le(header + 16, 16);
            write_u16_le(header + 20, 1);
            write_u16_le(header + 22, 1);
            write_u32_le(header + 24, sample_rate);
            write_u32_le(header + 28, sample_rate * 2);
            write_u16_le(header + 32, 2);
            write_u16_le(header + 34, 16);
            memcpy(header + 36, "data", 4);
            write_u32_le(header + 40, sample_count * 2);
            write_u32_le(header + 4, 36 + sample_count * 2);
        }

        bool upload_samples(const UploadJob &job, bool &retryable)
        {
            retryable = false;
            if (job.samples == nullptr || job.sample_count == 0 ||
                EDGE_IMPULSE_API_KEY[0] == '\0')
            {
                ESP_LOGW(TAG, "Upload skipped because the API key is empty.");
                return false;
            }

            char prefix[256] = {};
            const int prefix_length = snprintf(
                prefix,
                sizeof(prefix),
                "--%s\r\n"
                "Content-Disposition: form-data; name=\"data\"; "
                "filename=\"baby-monitor-%lu.wav\"\r\n"
                "Content-Type: audio/wav\r\n\r\n",
                BOUNDARY,
                static_cast<unsigned long>(job.sequence)
            );

            char suffix[64] = {};
            const int suffix_length = snprintf(
                suffix,
                sizeof(suffix),
                "\r\n--%s--\r\n",
                BOUNDARY
            );

            if (prefix_length <= 0 || suffix_length <= 0 ||
                static_cast<size_t>(prefix_length) >= sizeof(prefix) ||
                static_cast<size_t>(suffix_length) >= sizeof(suffix))
            {
                return false;
            }

            const uint32_t wav_length =
                44u + static_cast<uint32_t>(job.sample_count * 2u);
            const int content_length =
                prefix_length + static_cast<int>(wav_length) + suffix_length;

            esp_http_client_config_t config = {};
            config.url = UPLOAD_URL;
            config.method = HTTP_METHOD_POST;
            config.timeout_ms = 15000;
            config.crt_bundle_attach = esp_crt_bundle_attach;

            esp_http_client_handle_t client = esp_http_client_init(&config);
            if (client == nullptr)
            {
                ESP_LOGE(TAG, "Could not initialize HTTPS client.");
                return false;
            }

            char content_type[128] = {};
            snprintf(
                content_type,
                sizeof(content_type),
                "multipart/form-data; boundary=%s",
                BOUNDARY
            );

            esp_http_client_set_header(client, "Content-Type", content_type);
            esp_http_client_set_header(client, "x-api-key", EDGE_IMPULSE_API_KEY);
            if (job.label[0] != 0) esp_http_client_set_header(client, "x-label", job.label);
            esp_http_client_set_header(client, "x-add-date-id", "1");
            esp_http_client_set_header(client, "x-disallow-duplicates", "1");

            bool success = esp_http_client_open(client, content_length) == ESP_OK;
            if (!success)
            {
                retryable = true;
                ESP_LOGW(TAG, "Could not open Edge Impulse upload connection for %s.", job.label);
            }
            if (success)
            {
                uint8_t wav_header[44] = {};
                make_wav_header(wav_header, static_cast<uint32_t>(job.sample_count), 16000);
                success = write_all(client, reinterpret_cast<const uint8_t *>(prefix), static_cast<size_t>(prefix_length));
                success = success && write_all(client, wav_header, sizeof(wav_header));
                for (size_t offset = 0; success && offset < job.sample_count;)
                {
                    const size_t index = (job.start_offset + offset) % job.sample_count;
                    size_t count = (job.sample_count - offset) < 2048 ? job.sample_count - offset : 2048;
                    if (count > job.sample_count - index) count = job.sample_count - index;
                    success = write_all(client, reinterpret_cast<const uint8_t *>(job.samples + index), count * sizeof(int16_t));
                    offset += count;
                }
                success = success && write_all(client, reinterpret_cast<const uint8_t *>(suffix), static_cast<size_t>(suffix_length));
                if (success)
                {
                    const int status = esp_http_client_fetch_headers(client);
                    const int http_status = esp_http_client_get_status_code(client);
                    success = status >= 0 && http_status >= 200 && http_status < 300;
                    retryable = !success && (status < 0 || http_status == 408 || http_status == 429 || http_status >= 500);
                    ESP_LOGI(TAG, "Edge Impulse upload: label=%s, %u samples (%.2f s), HTTP %d, %s.", job.label, static_cast<unsigned>(job.sample_count), static_cast<double>(job.sample_count) / 16000.0, http_status, success ? "accepted" : "failed");
                }
                else
                {
                    retryable = true;
                    ESP_LOGW(TAG, "Edge Impulse upload write failed for %s.", job.label);
                }
            }
            esp_http_client_cleanup(client);
            return success;
        }

        static void upload_task(void *arg)
        {
            AppEdgeImpulse *obj = static_cast<AppEdgeImpulse *>(arg);

            while (true)
            {
                UploadJob *job = nullptr;
                if (xQueueReceive(obj->m_queue, &job, portMAX_DELAY) == pdTRUE &&
                    job != nullptr)
                {
                    bool retryable = false;
                    if (!obj->upload_samples(*job, retryable) && retryable)
                    {
                        ESP_LOGW(TAG, "Retrying Edge Impulse upload for %s.", job->label);
                        vTaskDelay(pdMS_TO_TICKS(2000));
                        obj->upload_samples(*job, retryable);
                    }
                    if (job->recycle_queue == nullptr ||
                        xQueueSend(job->recycle_queue, &job->samples, 0) != pdTRUE)
                    {
                        heap_caps_free(job->samples);
                    }
                    heap_caps_free(job);
                }
            }
        }

    public:
        bool ready() const { return m_queue != nullptr; }

        void init()
        {
#if EDGE_IMPULSE_UPLOAD_ENABLED
            if (EDGE_IMPULSE_API_KEY[0] == '\0' ||
                strncmp(EDGE_IMPULSE_API_KEY, "ei_replace_", 11) == 0)
            {
                ESP_LOGW(TAG, "Set the project API key in edge_impulse_secrets.h to enable uploads.");
                return;
            }
            if (m_queue != nullptr)
            {
                return;
            }

            m_queue = xQueueCreate(1, sizeof(UploadJob *));
            if (m_queue == nullptr)
            {
                ESP_LOGE(TAG, "Could not create the Edge Impulse upload queue.");
                return;
            }

            if (xTaskCreate(
                    upload_task,
                    "ei_upload",
                    16384,
                    this,
                    2,
                    &m_task
                ) != pdPASS)
            {
                ESP_LOGE(TAG, "Could not create the Edge Impulse upload task.");
                vQueueDelete(m_queue);
                m_queue = nullptr;
                return;
            }

            ESP_LOGI(TAG, "Asynchronous Edge Impulse uploader started.");
#endif
        }

        bool upload_recording(int16_t *samples, size_t sample_count, const char *label,
                              uint32_t sequence, QueueHandle_t recycle_queue, size_t start_offset)
        {
#if !EDGE_IMPULSE_UPLOAD_ENABLED
            (void)samples; (void)sample_count; (void)label; (void)sequence;
            (void)recycle_queue;
            (void)start_offset;
            return false;
#else
            if (m_queue == nullptr || samples == nullptr || (sample_count != 16000 && sample_count != 160000) ||
                recycle_queue == nullptr || start_offset >= sample_count) return false;
            UploadJob *job = static_cast<UploadJob *>(heap_caps_calloc(1, sizeof(UploadJob), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
            if (job == nullptr) return false;
            job->samples = samples;
            job->sample_count = sample_count; job->sequence = sequence;
            job->start_offset = start_offset;
            job->recycle_queue = recycle_queue;
            const char *selected = (label != nullptr && label[0] != 0) ? label : EDGE_IMPULSE_COLLECTION_LABEL;
            if (selected[0] == 0) { ESP_LOGW(TAG, "Set an explicit collection label (crying or noise); upload skipped."); heap_caps_free(job); return false; }
            if (strcmp(selected, "crying") != 0 && strcmp(selected, "noise") != 0) { ESP_LOGE(TAG, "Collection label must be empty, crying, or noise."); heap_caps_free(job); return false; }
            strncpy(job->label, selected, sizeof(job->label) - 1);
            if (xQueueSend(m_queue, &job, 0) != pdTRUE) { ESP_LOGW(TAG, "Upload queue busy; dropped recording %lu.", static_cast<unsigned long>(sequence)); heap_caps_free(job); return false; }
            return true;
#endif
        }
    };
}
