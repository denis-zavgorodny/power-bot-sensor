#include <unity.h>

#include "ReportScheduler.h"

static const uint32_t HEARTBEAT_MS = 30000;
static const uint32_t RETRY_MIN_MS = 2000;
static const uint32_t RETRY_MAX_MS = 30000;

static ReportScheduler makeScheduler(uint32_t nowMs) {
    ReportScheduler s(HEARTBEAT_MS, RETRY_MIN_MS, RETRY_MAX_MS);
    s.begin(nowMs);
    return s;
}

void setUp() {}
void tearDown() {}

void test_due_right_after_begin() {
    ReportScheduler s = makeScheduler(1000);

    TEST_ASSERT_TRUE(s.isDue(1000));
    TEST_ASSERT_FALSE(s.isFailing());
}

void test_heartbeat_after_success() {
    ReportScheduler s = makeScheduler(0);
    s.onSuccess(1000);

    TEST_ASSERT_FALSE(s.isDue(1000));
    TEST_ASSERT_FALSE(s.isDue(30999));
    TEST_ASSERT_TRUE(s.isDue(31000));
}

void test_state_change_is_sent_at_once() {
    ReportScheduler s = makeScheduler(0);
    s.onSuccess(1000);

    s.requestNow();
    TEST_ASSERT_TRUE(s.isDue(1500));

    s.onSuccess(1500);
    TEST_ASSERT_FALSE(s.isDue(1600));
}

void test_backoff_doubles_up_to_max() {
    ReportScheduler s = makeScheduler(0);
    const uint32_t expectedWaits[] = {2000, 4000, 8000, 16000, 30000, 30000};
    uint32_t now = 0;

    for (uint32_t wait : expectedWaits) {
        s.onFailure(now);
        TEST_ASSERT_TRUE(s.isFailing());
        TEST_ASSERT_FALSE(s.isDue(now + wait - 1));
        TEST_ASSERT_TRUE(s.isDue(now + wait));
        now += wait;
    }
}

void test_success_resets_backoff() {
    ReportScheduler s = makeScheduler(0);
    s.onFailure(0);
    s.onFailure(2000);
    s.onFailure(6000);
    s.onSuccess(14000);

    TEST_ASSERT_FALSE(s.isFailing());

    s.onFailure(44000);
    TEST_ASSERT_TRUE(s.isDue(46000));  // back to the 2 s minimum
}

void test_state_change_skips_backoff() {
    ReportScheduler s = makeScheduler(0);
    s.onFailure(0);
    s.onFailure(2000);  // next attempt not before 6000

    s.requestNow();
    TEST_ASSERT_TRUE(s.isDue(2500));
}

void test_time_since_last_success() {
    ReportScheduler s = makeScheduler(1000);

    TEST_ASSERT_EQUAL_UINT32(4000, s.msSinceLastSuccess(5000));

    s.onSuccess(6000);
    s.onFailure(40000);
    TEST_ASSERT_EQUAL_UINT32(44000, s.msSinceLastSuccess(50000));
}

void test_handles_millis_wraparound() {
    const uint32_t nearWrap = 0xFFFFFFFFu - 10000;
    ReportScheduler s = makeScheduler(nearWrap);
    s.onSuccess(nearWrap);

    TEST_ASSERT_FALSE(s.isDue(5000));   // 15001 ms later
    TEST_ASSERT_TRUE(s.isDue(20000));   // 30001 ms later
    TEST_ASSERT_EQUAL_UINT32(30001, s.msSinceLastSuccess(20000));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_due_right_after_begin);
    RUN_TEST(test_heartbeat_after_success);
    RUN_TEST(test_state_change_is_sent_at_once);
    RUN_TEST(test_backoff_doubles_up_to_max);
    RUN_TEST(test_success_resets_backoff);
    RUN_TEST(test_state_change_skips_backoff);
    RUN_TEST(test_time_since_last_success);
    RUN_TEST(test_handles_millis_wraparound);
    return UNITY_END();
}
