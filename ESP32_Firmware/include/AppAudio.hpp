#pragma once

#include <cstring>
#include <functional>
#include <mutex>
#include <new>
#include <cstdint>
#include <atomic>

#include "esp_log.h"
#include "esp_heap_caps.h"
#include "sdkconfig.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "edge-impulse-sdk/classifier/ei_run_classifier.h"
#ifndef BABY_MONITOR_CRYING_MIN_CONFIDENCE
#define BABY_MONITOR_CRYING_MIN_CONFIDENCE 0.005f
#endif
#ifndef BABY_MONITOR_CRYING_MIN_MARGIN
#define BABY_MONITOR_CRYING_MIN_MARGIN 0.0f
#endif
#ifndef BABY_MONITOR_CRYING_CONFIRMATIONS
#define BABY_MONITOR_CRYING_CONFIRMATIONS 2
#endif
#ifndef BABY_MONITOR_NOT_CRYING_CONFIRMATIONS
#define BABY_MONITOR_NOT_CRYING_CONFIRMATIONS 3
#endif
#include "esp_afe_config.h"
#include "esp_afe_sr_iface.h"
#include "esp_afe_sr_models.h"
#include "inmp441.hpp"
#include "AppEdgeImpulse.hpp"
#include "BabyMonitorRules.hpp"

namespace app
{
    class AppAudio
    {
    private:
        static constexpr const char *CRYING_LABEL = "crying";
        static constexpr float CRYING_MIN_CONFIDENCE = BABY_MONITOR_CRYING_MIN_CONFIDENCE;
        static constexpr float CRYING_MIN_MARGIN = BABY_MONITOR_CRYING_MIN_MARGIN;
        static constexpr uint8_t CRYING_CONFIRMATIONS = BABY_MONITOR_CRYING_CONFIRMATIONS;
        static constexpr uint8_t NOT_CRYING_CONFIRMATIONS = BABY_MONITOR_NOT_CRYING_CONFIRMATIONS;
        static constexpr size_t ACQUISITION_SAMPLES = 160000;
        static constexpr size_t ACQUISITION_BUFFER_COUNT = 3;
        int16_t *m_acquisition_buffers[ACQUISITION_BUFFER_COUNT] = {};
        int16_t *m_acquisition_buffer = nullptr;
        size_t m_acquisition_position = 0;
        size_t m_acquisition_filled = 0;
        std::atomic<int> m_save_request{0};
        QueueHandle_t m_acquisition_free_queue = nullptr;

        static constexpr size_t MIC_BLOCK_SIZE = CONFIG_INMP441_BLOCK_SIZE;
        int32_t *m_mic_buffer = nullptr;

        static constexpr int AUDIO_BUFFER_SIZE = 16000;

        float *m_audio_buffer = nullptr;

        int m_audio_buffer_ptr = 0;
        int m_samples_filled = 0;

        std::mutex m_features_mutex;

        const esp_afe_sr_iface_t *m_afe_handle = nullptr;
        esp_afe_sr_data_t *m_afe_data = nullptr;

        std::function<void(bool)> m_crying_fn;
        bool m_crying = false;
        uint8_t m_crying_votes = 0;
        uint8_t m_not_crying_votes = 0;
        AppEdgeImpulse m_edge_impulse;
        std::atomic<uint32_t> m_upload_sequence{0};
        TickType_t m_last_auto_upload_tick[2] = {};
        bool m_auto_upload_queued[2] = {};

        static void feedTask(void *arg);
        static void detectTask(void *arg);
        static void actionTask(void *arg);

    public:
        bool request_save(bool crying)
        {
            int expected = 0;
            return m_save_request.compare_exchange_strong(expected, crying ? 1 : 2);
        }

        bool init(std::function<void(bool)> f)
        {
            ESP_LOGI("AppAudio", "Initializing audio system...");

            if (EI_CLASSIFIER_PROJECT_ID != 1192433)
            {
                ESP_LOGW(
                    "AppAudio",
                    "Embedded model project is %d, but the connected Edge Impulse project is 1192433. Export the current project model before deployment.",
                    EI_CLASSIFIER_PROJECT_ID
                );
            }

            m_edge_impulse.init();

            m_crying_fn = f;
            m_crying = false;
            m_crying_votes = 0;
            m_not_crying_votes = 0;

            m_audio_buffer = new (std::nothrow) float[AUDIO_BUFFER_SIZE]();
            m_mic_buffer = new (std::nothrow) int32_t[MIC_BLOCK_SIZE];
            m_acquisition_free_queue = xQueueCreate(
                ACQUISITION_BUFFER_COUNT - 1, sizeof(int16_t *));
            if (m_acquisition_free_queue != nullptr)
            {
                for (size_t i = 0; i < ACQUISITION_BUFFER_COUNT; ++i)
                {
                    m_acquisition_buffers[i] = static_cast<int16_t *>(heap_caps_malloc(
                        ACQUISITION_SAMPLES * sizeof(int16_t),
                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
                    if (m_acquisition_buffers[i] == nullptr)
                    {
                        break;
                    }
                    if (i == 0)
                    {
                        m_acquisition_buffer = m_acquisition_buffers[i];
                    }
                    else
                    {
                        xQueueSend(m_acquisition_free_queue, &m_acquisition_buffers[i], 0);
                    }
                }
            }

            if (m_audio_buffer == nullptr ||
                m_mic_buffer == nullptr || m_acquisition_buffer == nullptr ||
                m_acquisition_free_queue == nullptr ||
                m_acquisition_buffers[1] == nullptr || m_acquisition_buffers[2] == nullptr)
            {
                ESP_LOGE("AppAudio", "Audio buffer allocation failed.");
                return false;
            }

            ESP_LOGI(
                "AppAudio",
                "Audio buffers allocated. Microphone block size: %u",
                static_cast<unsigned>(MIC_BLOCK_SIZE)
            );

            afe_config_t *afe_config = afe_config_init(
                "M", nullptr, AFE_TYPE_VC, AFE_MODE_LOW_COST
            );

            if (afe_config == nullptr)
            {
                ESP_LOGE("AppAudio", "AFE configuration creation failed.");
                return false;
            }

            m_afe_handle = esp_afe_handle_from_config(afe_config);

            if (m_afe_handle == nullptr)
            {
                ESP_LOGE("AppAudio", "AFE interface selection failed.");
                afe_config_free(afe_config);
                return false;
            }

            m_afe_data = m_afe_handle->create_from_config(afe_config);

            afe_config_free(afe_config);

            if (m_afe_data == nullptr)
            {
                ESP_LOGE("AppAudio", "AFE instance creation failed.");
                return false;
            }

            ESP_LOGI("AppAudio", "Audio Front End initialized.");

            if (inmp441::init() != ESP_OK)
            {
                ESP_LOGE("AppAudio", "INMP441 initialization failed.");
                return false;
            }

            ESP_LOGI("AppAudio", "Microphone initialization successful.");

            return true;
        }

        void start()
        {
            if (m_afe_handle == nullptr || m_afe_data == nullptr)
            {
                ESP_LOGE("AppAudio", "Cannot start: AFE is not initialized.");
                return;
            }

            ESP_LOGI("AppAudio", "Starting audio processing tasks...");

            if (xTaskCreatePinnedToCore(
                    feedTask, "feed", 8192, this, 5, nullptr, 0) != pdPASS)
            {
                ESP_LOGE("AppAudio", "Failed to create feed task.");
                return;
            }

            ESP_LOGI("AppAudio", "Microphone feed task started.");

            if (xTaskCreatePinnedToCore(
                    detectTask, "detect", 4096, this, 5, nullptr, 1) != pdPASS)
            {
                ESP_LOGE("AppAudio", "Failed to create detect task.");
                return;
            }

            ESP_LOGI("AppAudio", "AFE detection task started.");

            if (xTaskCreatePinnedToCore(
                    actionTask, "action", 4096, this, 5, nullptr, 1) != pdPASS)
            {
                ESP_LOGE("AppAudio", "Failed to create action task.");
                return;
            }

            ESP_LOGI("AppAudio", "AI classifier task started.");
        }
    };

    void AppAudio::feedTask(void *arg)
    {
        AppAudio *obj = static_cast<AppAudio *>(arg);

        const int audio_chunksize =
            obj->m_afe_handle->get_feed_chunksize(obj->m_afe_data);

        const int feed_channel =
            obj->m_afe_handle->get_feed_channel_num(obj->m_afe_data);

        if (audio_chunksize <= 0 || feed_channel != 1)
        {
            ESP_LOGE("AppAudio", "Invalid AFE feed configuration.");
            vTaskDelete(nullptr);
            return;
        }

        ESP_LOGI(
            "AppAudio",
            "Feed task running. AFE chunk size: %d, channels: %d",
            audio_chunksize,
            feed_channel
        );

        int16_t *afe_buffer =
            new (std::nothrow) int16_t[audio_chunksize]();

        if (afe_buffer == nullptr)
        {
            ESP_LOGE("AppAudio", "AFE buffer allocation failed.");
            vTaskDelete(nullptr);
            return;
        }

        int buffer_index = 0;
        unsigned int blocks_received = 0;
        int32_t peak_value = 0;
        int64_t absolute_sum = 0;

        while (true)
        {
            if (inmp441::read_samples(obj->m_mic_buffer) != ESP_OK)
            {
                ESP_LOGE("AppAudio", "Microphone sample read failed.");
                continue;
            }

            blocks_received++;

            // Save the most recent ten seconds only when the operator supplies
            // a label. Transfer ownership so capture never copies a full buffer.
            const int request = obj->m_save_request.exchange(0);
            if (request != 0)
            {
                const char *label = request == 1 ? "crying" : "noise";
                int16_t *spare = nullptr;
                bool queued = false;
                if (obj->m_acquisition_filled == ACQUISITION_SAMPLES &&
                    xQueueReceive(obj->m_acquisition_free_queue, &spare, 0) == pdTRUE)
                {
                    queued = obj->m_edge_impulse.upload_recording(
                        obj->m_acquisition_buffer, ACQUISITION_SAMPLES, label,
                        obj->m_upload_sequence++, obj->m_acquisition_free_queue,
                        obj->m_acquisition_position);
                    if (queued)
                    {
                        obj->m_acquisition_buffer = spare;
                        obj->m_acquisition_position = 0;
                        obj->m_acquisition_filled = 0;
                    }
                    else
                    {
                        xQueueSend(obj->m_acquisition_free_queue, &spare, 0);
                    }
                }
                ESP_LOGI("AppAudio", "Save %s: %s", label,
                    queued ? "queued" : "unavailable; check uploader and 10 s history");
            }

            // Edge Impulse's embedded spectrogram model consumes raw PCM. Keep
            // its 1-second ring independent from the AFE output and 10-second
            // acquisition buffers.
            {
                std::lock_guard<std::mutex> guard(obj->m_features_mutex);
                for (size_t i = 0; i < MIC_BLOCK_SIZE; ++i)
                {
                    int32_t sample = obj->m_mic_buffer[i] >> 16;
                    if (sample > 32767) sample = 32767;
                    if (sample < -32768) sample = -32768;
                    obj->m_audio_buffer[obj->m_audio_buffer_ptr] =
                        static_cast<float>(static_cast<int16_t>(sample));
                    obj->m_audio_buffer_ptr =
                        (obj->m_audio_buffer_ptr + 1) % AUDIO_BUFFER_SIZE;
                    if (obj->m_samples_filled < AUDIO_BUFFER_SIZE)
                    {
                        ++obj->m_samples_filled;
                    }
                }
            }

            for (size_t i = 0; i < MIC_BLOCK_SIZE; ++i)
            {
                int32_t sample = obj->m_mic_buffer[i] >> 16;

                int32_t magnitude = (sample < 0) ? -sample : sample;

                if (magnitude > peak_value)
                {
                    peak_value = magnitude;
                }

                absolute_sum += magnitude;

                int32_t pcm_value = sample;
                if (pcm_value > 32767) pcm_value = 32767;
                if (pcm_value < -32768) pcm_value = -32768;
                const int16_t pcm_sample = static_cast<int16_t>(pcm_value);
                afe_buffer[buffer_index++] = pcm_sample;

                obj->m_acquisition_buffer[obj->m_acquisition_position] = pcm_sample;
                obj->m_acquisition_position = (obj->m_acquisition_position + 1) % ACQUISITION_SAMPLES;
                if (obj->m_acquisition_filled < ACQUISITION_SAMPLES)
                    ++obj->m_acquisition_filled;

                if (buffer_index == audio_chunksize)
                {
                    obj->m_afe_handle->feed(obj->m_afe_data, afe_buffer);
                    buffer_index = 0;
                }
            }

            if (blocks_received >= 100)
            {
                int64_t total_samples =
                    static_cast<int64_t>(MIC_BLOCK_SIZE) * blocks_received;

                int32_t average_level =
                    total_samples > 0
                        ? static_cast<int32_t>(absolute_sum / total_samples)
                        : 0;

                ESP_LOGI(
                    "AppAudio",
                    "Microphone audio received. Peak=%ld, Average=%ld",
                    static_cast<long>(peak_value),
                    static_cast<long>(average_level)
                );

                blocks_received = 0;
                peak_value = 0;
                absolute_sum = 0;
            }
        }
    }

    void AppAudio::detectTask(void *arg)
    {
        AppAudio *obj = static_cast<AppAudio *>(arg);

        const int afe_chunksize =
            obj->m_afe_handle->get_fetch_chunksize(obj->m_afe_data);

        if (afe_chunksize <= 0)
        {
            ESP_LOGE("AppAudio", "Invalid AFE fetch chunk size.");
            vTaskDelete(nullptr);
            return;
        }

        ESP_LOGI(
            "AppAudio",
            "Detection task running. Fetch chunk size: %d",
            afe_chunksize
        );

        while (true)
        {
            afe_fetch_result_t *res =
                obj->m_afe_handle->fetch(obj->m_afe_data);

            if (res == nullptr)
            {
                ESP_LOGE("AppAudio", "AFE fetch returned nullptr.");
                continue;
            }

            if (res->ret_value != ESP_OK ||
                res->data == nullptr ||
                res->data_size < afe_chunksize * sizeof(int16_t))
            {
                ESP_LOGW(
                    "AppAudio",
                    "Invalid AFE result: ret=%d, data_size=%d, expected=%d",
                    res->ret_value,
                    res->data_size,
                    afe_chunksize * static_cast<int>(sizeof(int16_t))
                );
                continue;
            }

            // The AFE stream remains serviced for the existing audio pipeline,
            // while classification intentionally consumes the raw mic ring.
        }
    }

    void AppAudio::actionTask(void *arg)
    {
        AppAudio *obj = static_cast<AppAudio *>(arg);

        constexpr size_t MODEL_SAMPLE_COUNT = EI_CLASSIFIER_RAW_SAMPLE_COUNT;

        ei_impulse_result_t result = {};

        float *features_snapshot =
            new (std::nothrow) float[MODEL_SAMPLE_COUNT];

        if (features_snapshot == nullptr)
        {
            ESP_LOGE("AppAudio", "Feature snapshot allocation failed.");
            vTaskDelete(nullptr);
            return;
        }

        if (MODEL_SAMPLE_COUNT != AUDIO_BUFFER_SIZE)
        {
            ESP_LOGE(
                "AppAudio",
                "Sample count mismatch: model=%u, buffer=%d",
                static_cast<unsigned>(MODEL_SAMPLE_COUNT),
                AUDIO_BUFFER_SIZE
            );

            delete[] features_snapshot;
            vTaskDelete(nullptr);
            return;
        }

        if (EI_CLASSIFIER_LABEL_COUNT < 2)
        {
            ESP_LOGE("AppAudio", "Model must have at least two labels.");

            delete[] features_snapshot;
            vTaskDelete(nullptr);
            return;
        }

        ESP_LOGI(
            "AppAudio",
            "AI classifier task running. Model samples: %u",
            static_cast<unsigned>(MODEL_SAMPLE_COUNT)
        );

        auto get_data_fn =
            [&features_snapshot](size_t offset, size_t length, float *out_ptr) -> int
        {
            memcpy(
                out_ptr,
                features_snapshot + offset,
                length * sizeof(float)
            );

            return 0;
        };

        while (true)
        {
            bool buffer_ready = false;

            {
                std::lock_guard<std::mutex> guard(obj->m_features_mutex);

                if (obj->m_samples_filled >= MODEL_SAMPLE_COUNT)
                {
                    for (size_t i = 0; i < MODEL_SAMPLE_COUNT; ++i)
                    {
                        features_snapshot[i] = obj->m_audio_buffer[
                            (obj->m_audio_buffer_ptr + i) % AUDIO_BUFFER_SIZE];
                    }

                    buffer_ready = true;
                }
            }

            if (buffer_ready)
            {
                signal_t features_signal = {
                    get_data_fn,
                    MODEL_SAMPLE_COUNT
                };

                EI_IMPULSE_ERROR status =
                    run_classifier(&features_signal, &result);

                if (status == EI_IMPULSE_OK)
                {
                    int result_idx = 0;
                    int crying_idx = -1;
                    int noise_idx = -1;

                    for (uint16_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT; ++i)
                    {
                        ESP_LOGI(
                            "AppAudio",
                            "Prediction: %s = %.4f",
                            result.classification[i].label,
                            result.classification[i].value
                        );

                        if (strcmp(result.classification[i].label, CRYING_LABEL) == 0)
                        {
                            crying_idx = static_cast<int>(i);
                        }
                        else if (strcmp(result.classification[i].label, "noise") == 0)
                        {
                            noise_idx = static_cast<int>(i);
                        }

                        if (result.classification[i].value >
                            result.classification[result_idx].value)
                        {
                            result_idx = i;
                        }
                    }

                    ESP_LOGI(
                        "AppAudio",
                        "Top prediction: %s (%.4f)",
                        result.classification[result_idx].label,
                        result.classification[result_idx].value
                    );

                    if (crying_idx < 0)
                    {
                        ESP_LOGE(
                            "AppAudio",
                            "Model does not contain the required '%s' label; ignoring prediction.",
                            CRYING_LABEL
                        );
                        vTaskDelay(pdMS_TO_TICKS(1000));
                        continue;
                    }

                    const float crying_score =
                        result.classification[crying_idx].value;
                    const float noise_score =
                        noise_idx >= 0
                            ? result.classification[noise_idx].value
                            : 0.0f;

                    // Match the previous live decision rule. Accept the top
                    // class when it reaches the score floor.
                    const bool crying_candidate =
                        baby_monitor_rules::is_crying_candidate(
                            result_idx, crying_idx, crying_score, CRYING_MIN_CONFIDENCE);

                    ESP_LOGI("AppAudio", "Raw model scores: crying=%.4f, noise=%.4f",
                        crying_score, noise_score);
                    const float accepted_crying = crying_candidate ? crying_score : 0.0f;
                    const float accepted_noise = result_idx == noise_idx &&
                        noise_score >= CRYING_MIN_CONFIDENCE ? noise_score : 0.0f;
                    ESP_LOGI("AppAudio", "Accepted prediction: crying = %.4f", accepted_crying);
                    ESP_LOGI("AppAudio", "Accepted prediction: noise = %.4f", accepted_noise);

                    ESP_LOGI(
                        "AppAudio",
                        "Decision: %s (crying=%.4f, noise=%.4f, threshold=%.3f)",
                        crying_candidate ? "crying" : "noise",
                        accepted_crying,
                        accepted_noise,
                        CRYING_MIN_CONFIDENCE
                    );

                    if (crying_candidate)
                    {
                        obj->m_not_crying_votes = 0;
                        if (obj->m_crying_votes < CRYING_CONFIRMATIONS)
                        {
                            ++obj->m_crying_votes;
                        }
                    }
                    else
                    {
                        obj->m_crying_votes = 0;
                        if (obj->m_not_crying_votes < NOT_CRYING_CONFIRMATIONS)
                        {
                            ++obj->m_not_crying_votes;
                        }
                    }

                    bool crying_detected = obj->m_crying;
                    if (!obj->m_crying &&
                        obj->m_crying_votes >= CRYING_CONFIRMATIONS)
                    {
                        crying_detected = true;
                    }
                    else if (obj->m_crying &&
                             obj->m_not_crying_votes >= NOT_CRYING_CONFIRMATIONS)
                    {
                        crying_detected = false;
                    }

                    // Use the same per-window decision printed above. Keep separate
                    // upload timers so noise cannot suppress a crying sample.
                    const bool is_crying_upload = crying_candidate;
                    const char *upload_label = is_crying_upload ? CRYING_LABEL : "noise";
                    const size_t upload_index = is_crying_upload ? 0 : 1;
                    const bool supported_label = is_crying_upload || result_idx == noise_idx;
                    if (EDGE_IMPULSE_AUTO_UPLOAD_ENABLED && supported_label &&
                        obj->m_edge_impulse.ready())
                    {
                        const TickType_t now = xTaskGetTickCount();
                        const TickType_t interval = pdMS_TO_TICKS(EDGE_IMPULSE_UPLOAD_INTERVAL_MS);
                        // Noise uploads can take longer than the cooldown. Leave
                        // one spare buffer available for a crying window.
                        if (baby_monitor_rules::can_queue_upload(
                                !obj->m_auto_upload_queued[upload_index] ||
                                    now - obj->m_last_auto_upload_tick[upload_index] >= interval,
                                is_crying_upload,
                                is_crying_upload ? 0 : uxQueueMessagesWaiting(obj->m_acquisition_free_queue)))
                        {
                            int16_t *spare = nullptr;
                            if (xQueueReceive(obj->m_acquisition_free_queue, &spare, 0) == pdTRUE)
                            {
                                for (size_t i = 0; i < MODEL_SAMPLE_COUNT; ++i)
                                    spare[i] = static_cast<int16_t>(features_snapshot[i]);

                                if (obj->m_edge_impulse.upload_recording(
                                        spare, MODEL_SAMPLE_COUNT, upload_label,
                                        obj->m_upload_sequence.fetch_add(1),
                                        obj->m_acquisition_free_queue, 0))
                                {
                                    obj->m_last_auto_upload_tick[upload_index] = now;
                                    obj->m_auto_upload_queued[upload_index] = true;
                                    ESP_LOGI("AppAudio", "Automatic 1-second %s sample queued (score=%.4f).",
                                        upload_label, result.classification[result_idx].value);
                                }
                                else
                                {
                                    xQueueSend(obj->m_acquisition_free_queue, &spare, 0);
                                    ESP_LOGW("AppAudio", "Sample could not be queued; will retry on the next prediction.");
                                }
                            }
                            else
                            {
                                ESP_LOGW("AppAudio", "Sample waiting for a free upload buffer.");
                            }
                        }
                    }

                    if (crying_detected != obj->m_crying)
                    {
                        ESP_LOGI(
                            "AppAudio",
                            "Crying state changed: %s",
                            crying_detected ? "DETECTED" : "NOT DETECTED"
                        );

                        if (obj->m_crying_fn)
                        {
                            obj->m_crying_fn(crying_detected);
                        }

                        obj->m_crying = crying_detected;
                    }
                }
                else
                {
                    ESP_LOGE(
                        "AppAudio",
                        "Classifier failed: %d",
                        status
                    );
                }
            }

            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }
}
