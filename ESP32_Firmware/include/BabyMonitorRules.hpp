#pragma once

// Shared with the host unit tests. Keep these rules independent of ESP-IDF.
namespace baby_monitor_rules
{
    inline bool is_crying_candidate(int top_index, int crying_index,
                                    float crying_score, float threshold)
    {
        return top_index == crying_index && crying_score >= threshold;
    }

    inline bool can_queue_upload(bool cooldown_ready, bool is_crying,
                                 unsigned int free_buffers)
    {
        return cooldown_ready && (is_crying || free_buffers >= 2);
    }
}
