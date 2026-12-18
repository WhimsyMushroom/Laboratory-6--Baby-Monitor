#include <unity.h>
#include "BabyMonitorRules.hpp"

using namespace baby_monitor_rules;

void setUp() {}
void tearDown() {}

void test_crying_top_above_threshold() { TEST_ASSERT_TRUE(is_crying_candidate(0, 0, 0.8f, 0.75f)); }
void test_crying_at_threshold() { TEST_ASSERT_TRUE(is_crying_candidate(1, 1, 0.75f, 0.75f)); }
void test_crying_below_threshold() { TEST_ASSERT_FALSE(is_crying_candidate(0, 0, 0.749f, 0.75f)); }
void test_noise_above_crying() { TEST_ASSERT_FALSE(is_crying_candidate(1, 0, 0.8f, 0.75f)); }
void test_default_floor() { TEST_ASSERT_TRUE(is_crying_candidate(0, 0, 0.005f, 0.005f)); }
void test_crying_can_use_last_buffer() { TEST_ASSERT_TRUE(can_queue_upload(true, true, 1)); }
void test_noise_preserves_last_buffer() { TEST_ASSERT_FALSE(can_queue_upload(true, false, 1)); }
void test_noise_with_two_buffers() { TEST_ASSERT_TRUE(can_queue_upload(true, false, 2)); }
void test_noise_without_buffers() { TEST_ASSERT_FALSE(can_queue_upload(true, false, 0)); }
void test_crying_cooldown() { TEST_ASSERT_FALSE(can_queue_upload(false, true, 2)); }
void test_noise_cooldown() { TEST_ASSERT_FALSE(can_queue_upload(false, false, 2)); }

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_crying_top_above_threshold);
    RUN_TEST(test_crying_at_threshold);
    RUN_TEST(test_crying_below_threshold);
    RUN_TEST(test_noise_above_crying);
    RUN_TEST(test_default_floor);
    RUN_TEST(test_crying_can_use_last_buffer);
    RUN_TEST(test_noise_preserves_last_buffer);
    RUN_TEST(test_noise_with_two_buffers);
    RUN_TEST(test_noise_without_buffers);
    RUN_TEST(test_crying_cooldown);
    RUN_TEST(test_noise_cooldown);
    return UNITY_END();
}
