#include "pwm.h"

PwmSample pwm_sample(unsigned duty, uint64_t now)
{
    if (duty == 0) return (PwmSample){ false, 0 };
    if (duty >= 100) return (PwmSample){ true, 0 };
    const uint64_t on_us = PWM_PERIOD_US * duty / 100;
    const uint64_t phase = now % PWM_PERIOD_US;
    const uint64_t start = now - phase;
    if (phase < on_us)
        return (PwmSample){ true, start + on_us };
    return (PwmSample){ false, start + PWM_PERIOD_US };
}
