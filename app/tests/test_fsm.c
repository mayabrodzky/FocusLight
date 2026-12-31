#include "fsm.h"
#include <assert.h>
#include <stdio.h>

#define CHECK(condition) assert(condition)

static const FocusSettings demo = {10000, 5000, 15};

static FocusFsm fresh(void)
{
    FocusFsm fsm;
    CHECK(fsm_init(&fsm, demo));
    return fsm;
}

static void test_cycle(void)
{
    FocusFsm fsm = fresh();
    FocusOutputs out = fsm_outputs(&fsm, 0);
    CHECK(fsm.state == IDLE && out.red_duty_pct == 0 && !out.green_on);
    CHECK(fsm_dispatch(&fsm, EVENT_SHORT_PRESS, 100) == ALERT_CANCEL);
    CHECK(fsm.state == FOCUS && fsm_remaining(&fsm, 100) == 10000);
    CHECK(fsm_outputs(&fsm, 100).red_duty_pct == 100);
    CHECK(fsm_outputs(&fsm, 5100).red_duty_pct == 57);
    CHECK(fsm_dispatch(&fsm, EVENT_TICK, 10099) == ALERT_NONE);
    CHECK(fsm_dispatch(&fsm, EVENT_TICK, 10100) == ALERT_TWO_SHORT);
    out = fsm_outputs(&fsm, 10100);
    CHECK(fsm.state == BREAK && out.green_on && out.red_duty_pct == 0);
    CHECK(fsm_dispatch(&fsm, EVENT_TICK, 10100) == ALERT_NONE);
    CHECK(fsm_remaining(&fsm, 10100) == 5000);
    CHECK(fsm_dispatch(&fsm, EVENT_TICK, 15099) == ALERT_NONE);
    CHECK(fsm_dispatch(&fsm, EVENT_TICK, 15100) == ALERT_ONE_LONG);
    out = fsm_outputs(&fsm, 15100);
    CHECK(fsm.state == IDLE && out.red_duty_pct == 0 && !out.green_on);
    CHECK(fsm_dispatch(&fsm, EVENT_TICK, 15110) == ALERT_NONE);
}

static void test_pause_focus(void)
{
    FocusFsm fsm = fresh();
    fsm_dispatch(&fsm, EVENT_SHORT_PRESS, 0);
    fsm_dispatch(&fsm, EVENT_SHORT_PRESS, 3000);
    CHECK(fsm.state == PAUSED && fsm.paused_from == FOCUS);
    CHECK(fsm_remaining(&fsm, 100000) == 7000);
    CHECK(fsm_outputs(&fsm, 100000).red_duty_pct == 74);
    CHECK(fsm_outputs(&fsm, 100000).blink);
    CHECK(fsm_dispatch(&fsm, EVENT_TICK, 100000) == ALERT_NONE);
    fsm_dispatch(&fsm, EVENT_SHORT_PRESS, 100001);
    CHECK(fsm.state == FOCUS && fsm_remaining(&fsm, 100001) == 7000);
    CHECK(!fsm_outputs(&fsm, 100001).blink);
    CHECK(fsm_dispatch(&fsm, EVENT_TICK, 107000) == ALERT_NONE);
    CHECK(fsm_dispatch(&fsm, EVENT_TICK, 107001) == ALERT_TWO_SHORT);
}

static void test_pause_break(void)
{
    FocusFsm fsm = fresh();
    fsm_dispatch(&fsm, EVENT_SHORT_PRESS, 0);
    fsm_dispatch(&fsm, EVENT_TICK, 10000);
    fsm_dispatch(&fsm, EVENT_SHORT_PRESS, 12000);
    CHECK(fsm.state == PAUSED && fsm.paused_from == BREAK);
    CHECK(fsm_outputs(&fsm, 50000).green_on && fsm_outputs(&fsm, 50000).blink);
    fsm_dispatch(&fsm, EVENT_SHORT_PRESS, 50000);
    CHECK(fsm.state == BREAK && fsm_remaining(&fsm, 50000) == 3000);
    CHECK(fsm_dispatch(&fsm, EVENT_TICK, 53000) == ALERT_ONE_LONG);
}

static void test_cancel(void)
{
    FocusFsm fsm = fresh();
    CHECK(fsm_dispatch(&fsm, EVENT_LONG_PRESS, 0) == ALERT_NONE);
    for (unsigned i = 0; i < 3; ++i) {
        uint64_t now = 20000 * i;
        fsm_dispatch(&fsm, EVENT_SHORT_PRESS, now);
        if (i == 1) {
            fsm_dispatch(&fsm, EVENT_TICK, now + 10000);
            now += 10000;
        }
        if (i == 2) fsm_dispatch(&fsm, EVENT_SHORT_PRESS, now + 1);
        CHECK(fsm_dispatch(&fsm, EVENT_LONG_PRESS, now + 2) == ALERT_CANCEL);
        CHECK(fsm.state == IDLE && fsm_remaining(&fsm, now + 5000) == 0);
        CHECK(fsm_dispatch(&fsm, EVENT_TICK, now + 5000) == ALERT_NONE);
    }
}

static void test_shutdown(void)
{
    FocusFsm fsm = fresh();
    fsm_dispatch(&fsm, EVENT_SHORT_PRESS, 0);
    CHECK(fsm_dispatch(&fsm, EVENT_SHUTDOWN, 1000) == ALERT_CANCEL);
    FocusOutputs out = fsm_outputs(&fsm, 1000);
    CHECK(fsm.state == IDLE && out.red_duty_pct == 0 && !out.green_on && !out.blink);
}

static void test_invalid_settings(void)
{
    FocusFsm fsm;
    CHECK(!fsm_init(&fsm, (FocusSettings){0, 1000, 15}));
    CHECK(!fsm_init(&fsm, (FocusSettings){1000, 0, 15}));
    CHECK(!fsm_init(&fsm, (FocusSettings){1000, 1000, 101}));
    CHECK(!fsm_init(NULL, demo));
}

int main(void)
{
    test_cycle(); puts("PASS: complete cycle and progress");
    test_pause_focus(); puts("PASS: pause/resume focus");
    test_pause_break(); puts("PASS: pause/resume break");
    test_cancel(); puts("PASS: long-press cancellation");
    test_shutdown(); puts("PASS: shutdown state");
    test_invalid_settings(); puts("PASS: invalid settings");
    puts("6/6 test scenarios passed.");
    return 0;
}
