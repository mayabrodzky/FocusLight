#include "fsm.h"
#include "timer.h"
#include "config.h"
#include "led.h"
#include "buzzer.h"
#include <assert.h>
#include <stdio.h>
#include <poll.h>
#include <unistd.h>

static const Config cfg = {
    .short_ms=200, .long_ms=1000, .gap_ms=200, .pause_blink_ms=500
};

static void test_timer(void)
{
    uint64_t now, after;
    int fd = timer_open();
    assert(fd >= 0 && timer_now_ms(&now) == 0);
    struct pollfd p = { .fd = fd, .events = POLLIN };
    assert(timer_arm_at(fd, now + 40) == 0);
    assert(poll(&p, 1, 2000) == 1 && (p.revents & POLLIN));
    assert(timer_now_ms(&after) == 0 && after >= now + 40);
    assert(timer_consume(fd) == 0);
    assert(timer_arm_at(fd, after + 200) == 0);
    assert(timer_arm_at(fd, 0) == 0);
    assert(poll(&p, 1, 30) == 0);
    close(fd);
    puts("PASS: timerfd deadline and disarm");
}

static void test_two_beeps(void)
{
    Buzzer b = {0};
    buzzer_start(&b, ALERT_TWO_SHORT, &cfg, 1000);
    assert(buzzer_on(&b) && b.next_ms == 1200);
    buzzer_update(&b, &cfg, 1199);
    assert(buzzer_on(&b));
    buzzer_update(&b, &cfg, 1200);
    assert(!buzzer_on(&b) && b.next_ms == 1400);
    buzzer_update(&b, &cfg, 1400);
    assert(buzzer_on(&b) && b.next_ms == 1600);
    buzzer_update(&b, &cfg, 1600);
    assert(!buzzer_on(&b) && b.next_ms == 0);
    puts("PASS: two short beeps, gap and automatic off");
}

static void test_long_beep(void)
{
    Buzzer b = {0};
    buzzer_start(&b, ALERT_ONE_LONG, &cfg, 1000);
    assert(buzzer_on(&b) && b.next_ms == 2000);
    buzzer_update(&b, &cfg, 1999);
    assert(buzzer_on(&b));
    buzzer_update(&b, &cfg, 2000);
    assert(!buzzer_on(&b) && b.next_ms == 0);
    puts("PASS: one long beep and automatic off");
}

static void test_cancel_and_late(void)
{
    Buzzer b = {0};
    buzzer_start(&b, ALERT_TWO_SHORT, &cfg, 1000);
    buzzer_start(&b, ALERT_CANCEL, &cfg, 1050);
    assert(!buzzer_on(&b) && b.next_ms == 0);
    buzzer_start(&b, ALERT_TWO_SHORT, &cfg, 2000);
    buzzer_update(&b, &cfg, 3000);
    assert(!buzzer_on(&b) && b.next_ms == 0);
    puts("PASS: cancelled and expired alerts stay off");
}

static void test_blink(void)
{
    FocusFsm fsm;
    assert(fsm_init(&fsm, (FocusSettings){10000, 5000, 15}));
    fsm_dispatch(&fsm, EVENT_SHORT_PRESS, 1000);
    fsm_dispatch(&fsm, EVENT_SHORT_PRESS, 3000);
    assert(led_snapshot(&fsm, &cfg, 3000, 3000).red_duty_pct == 83);
    assert(led_snapshot(&fsm, &cfg, 3500, 3000).red_duty_pct == 0);
    assert(led_snapshot(&fsm, &cfg, 4000, 3000).red_duty_pct == 83);
    assert(fsm_remaining(&fsm, 4000) == 8000);
    fsm_dispatch(&fsm, EVENT_LONG_PRESS, 4500);
    fsm_dispatch(&fsm, EVENT_SHORT_PRESS, 5000);
    fsm_dispatch(&fsm, EVENT_TICK, 15000);
    fsm_dispatch(&fsm, EVENT_SHORT_PRESS, 16000);
    assert(led_snapshot(&fsm, &cfg, 16000, 16000).green_on);
    assert(!led_snapshot(&fsm, &cfg, 16500, 16000).green_on);
    puts("PASS: paused red/green blinking and frozen remaining time");
}

int main(void)
{
    test_timer();
    test_two_beeps();
    test_long_beep();
    test_cancel_and_late();
    test_blink();
    puts("5/5 timing and output test scenarios passed.");
    return 0;
}
