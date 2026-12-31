/* Runtime integration double at the hardware boundary.
 * A named pipe represents GPIO edges and never accesses a real GPIO chip. */
#define _POSIX_C_SOURCE 200809L
#include "gpio.h"
#include "timer.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

static int fd = -1;
static bool level;

int gpio_inspect(const char *path) { (void)path; return 0; }

int gpio_open(Gpio *g, const char *path)
{
    *g = (Gpio){0};
    level = false;
    fd = open(path, O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return -1;
    puts("[MOCK GPIO] opened; initial outputs LOW");
    return 0;
}

int gpio_button_fd(const Gpio *g) { (void)g; return fd; }
int gpio_button_level(const Gpio *g, bool *down) { (void)g; *down = level; return 0; }

int gpio_button_read(const Gpio *g, bool *down, uint64_t *ts)
{
    (void)g;
    char c;
    ssize_t n = read(fd, &c, 1);
    if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return 0;
    if (n != 1 || (c != 'd' && c != 'u')) { errno = EIO; return -1; }
    *down = level = c == 'd';
    if (timer_now_ms(ts) < 0) return -1;
    return 1;
}

int gpio_set(Gpio *g, bool red, bool green, bool buzzer)
{
    if (g->red_on != red || g->green_on != green || g->buzzer_on != buzzer) {
        g->red_on = red; g->green_on = green; g->buzzer_on = buzzer;
        printf("[MOCK GPIO] red=%d green=%d buzzer=%d\n", red, green, buzzer);
    }
    return 0;
}

int gpio_close(Gpio *g)
{
    gpio_set(g, false, false, false);
    puts("[MOCK GPIO] closed LOW");
    if (fd >= 0) close(fd);
    fd = -1;
    return 0;
}
