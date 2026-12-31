#include "pwm.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    PwmSample p = pwm_sample(0, 1234);
    assert(!p.high && p.next_us == 0);
    p = pwm_sample(100, 1234);
    assert(p.high && p.next_us == 0);
    puts("PASS: 0 and 100 percent are static, no PWM wakeups");
    for (unsigned d = 1; d < 100; d++) {
        const uint64_t edge = PWM_PERIOD_US * d / 100;
        p = pwm_sample(d, 100000 + edge - 1);
        assert(p.high && p.next_us == 100000 + edge);
        p = pwm_sample(d, 100000 + edge);
        assert(!p.high && p.next_us == 110000);
        p = pwm_sample(d, 110000);
        assert(p.high && p.next_us == 110000 + edge);
    }
    puts("PASS: all 99 intermediate duty cycles have exact nominal edge times");
    p = pwm_sample(15, 1234567);
    assert(!p.high && p.next_us == 1240000);
    p = pwm_sample(15, 1280123);
    assert(p.high && p.next_us == 1281500);
    puts("PASS: late wakeups recover absolute phase without replaying old edges");
    p = pwm_sample(75, 1282000);
    assert(p.high && p.next_us == 1287500);
    p = pwm_sample(15, 1282000);
    assert(!p.high && p.next_us == 1290000);
    puts("PASS: duty update re-evaluates current cycle immediately");
    puts("4/4 PWM scenarios passed.");
    return 0;
}
