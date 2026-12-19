#include <unity.h>

#include "Debouncer.h"

static const uint32_t STABLE_MS = 2000;

void setUp() {}
void tearDown() {}

void test_keeps_initial_state() {
    Debouncer d(true, STABLE_MS);

    TEST_ASSERT_TRUE(d.state());
    TEST_ASSERT_FALSE(d.update(true, 0));
    TEST_ASSERT_FALSE(d.update(true, 10000));
    TEST_ASSERT_TRUE(d.state());
}

void test_change_counts_after_stable_time() {
    Debouncer d(true, STABLE_MS);

    TEST_ASSERT_FALSE(d.update(false, 1000));
    TEST_ASSERT_FALSE(d.update(false, 2999));
    TEST_ASSERT_TRUE(d.state());

    TEST_ASSERT_TRUE(d.update(false, 3000));
    TEST_ASSERT_FALSE(d.state());

    // Reported once, not on every following sample.
    TEST_ASSERT_FALSE(d.update(false, 3100));
}

void test_short_glitch_is_ignored() {
    Debouncer d(true, STABLE_MS);

    TEST_ASSERT_FALSE(d.update(false, 1000));
    TEST_ASSERT_FALSE(d.update(false, 2500));
    TEST_ASSERT_FALSE(d.update(true, 2600));  // back before 2 s
    TEST_ASSERT_FALSE(d.update(false, 3500)); // a new, separate glitch
    TEST_ASSERT_FALSE(d.update(false, 5000));
    TEST_ASSERT_TRUE(d.state());

    TEST_ASSERT_TRUE(d.update(false, 5500));  // 2 s after 3500
    TEST_ASSERT_FALSE(d.state());
}

void test_changes_back_and_forth() {
    Debouncer d(false, STABLE_MS);

    d.update(true, 0);
    TEST_ASSERT_TRUE(d.update(true, 2000));
    TEST_ASSERT_TRUE(d.state());

    d.update(false, 5000);
    TEST_ASSERT_TRUE(d.update(false, 7000));
    TEST_ASSERT_FALSE(d.state());
}

void test_handles_millis_wraparound() {
    Debouncer d(true, STABLE_MS);
    const uint32_t nearWrap = 0xFFFFFFFFu - 500;

    TEST_ASSERT_FALSE(d.update(false, nearWrap));
    TEST_ASSERT_FALSE(d.update(false, nearWrap + 1000));  // still before the wrap
    TEST_ASSERT_FALSE(d.update(false, 1000));             // 1501 ms after start
    TEST_ASSERT_TRUE(d.update(false, 1500));              // 2001 ms after start
    TEST_ASSERT_FALSE(d.state());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_keeps_initial_state);
    RUN_TEST(test_change_counts_after_stable_time);
    RUN_TEST(test_short_glitch_is_ignored);
    RUN_TEST(test_changes_back_and_forth);
    RUN_TEST(test_handles_millis_wraparound);
    return UNITY_END();
}
