#ifndef FOCUSLIGHT_PWM_H
#define FOCUSLIGHT_PWM_H
#include <stdbool.h>
#include <stdint.h>

/* 100 Hz nominal software PWM. Use absolute monotonic microseconds. */
#define PWM_PERIOD_US UINT64_C(10000)
typedef struct { bool high; uint64_t next_us; } PwmSample;
/* next_us = 0 for constant LOW/HIGH. Missed edges are not replayed. */
PwmSample pwm_sample(unsigned duty_pct, uint64_t now_us);
#endif
