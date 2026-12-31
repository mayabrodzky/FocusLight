#define _POSIX_C_SOURCE 200809L
#include "timer.h"
#include <sys/timerfd.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>

int timer_now_us(uint64_t *now)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) == -1)
        return -1;
    *now = (uint64_t)ts.tv_sec * 1000000 + (uint64_t)ts.tv_nsec / 1000;
    return 0;
}

int timer_now_ms(uint64_t *now)
{
    uint64_t us;
    if (timer_now_us(&us) < 0) return -1;
    *now = us / 1000;
    return 0;
}

int timer_open(void)
{
    return timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);
}

int timer_arm_at_us(int fd, uint64_t when_us)
{
    struct itimerspec spec = {0};
    spec.it_value.tv_sec = (time_t)(when_us / 1000000);
    spec.it_value.tv_nsec = (long)(when_us % 1000000) * 1000L;
    return timerfd_settime(fd, TFD_TIMER_ABSTIME, &spec, NULL);
}

int timer_arm_at(int fd, uint64_t when_ms)
{
    return timer_arm_at_us(fd, when_ms * UINT64_C(1000));
}

int timer_consume(int fd)
{
    uint64_t expirations;
    ssize_t n;
    do {
        n = read(fd, &expirations, sizeof expirations);
    } while (n == -1 && errno == EINTR);
    if (n == (ssize_t)sizeof expirations || (n == -1 && errno == EAGAIN))
        return 0;
    if (n >= 0) errno = EIO;
    return -1;
}
