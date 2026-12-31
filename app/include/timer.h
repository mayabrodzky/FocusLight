#ifndef FOCUSLIGHT_TIMER_H
#define FOCUSLIGHT_TIMER_H
#include <stdint.h>

/* CLOCK_MONOTONIC, milliseconds since an unspecified starting point. */
int timer_now_ms(uint64_t *now);
int timer_now_us(uint64_t *now);
int timer_open(void);
/* Absolute deadline; zero disarms the timer. */
int timer_arm_at(int fd, uint64_t when_ms);
int timer_arm_at_us(int fd, uint64_t when_us);
int timer_consume(int fd);
#endif
