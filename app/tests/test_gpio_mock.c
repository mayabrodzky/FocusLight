#define _POSIX_C_SOURCE 200809L
#include "gpio.h"
#include <gpiod.h>
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

struct gpiod_line { const char *name; bool requested; int value; };
struct gpiod_chip { struct gpiod_line lines[28]; const char *label; };
static struct gpiod_chip chip;
static int request_count, release_count, set_count, fail_at, open_count, pipefd[2];
static bool wrong_chip, wrong_line, old_names;
static void reset(void)
{
    chip = (struct gpiod_chip){0};
    request_count = release_count = set_count = fail_at = open_count = 0;
    wrong_chip = wrong_line = old_names = false;
}
struct gpiod_chip *gpiod_chip_open(const char *path)
{
    (void)path;
    ++open_count;
    chip.label = wrong_chip ? "bcm2712" : "pinctrl-rp1";
    chip.lines[GPIO_RED].name = wrong_line ? "OTHER" : old_names ? "PIN12" : "GPIO18";
    chip.lines[GPIO_GREEN].name = old_names ? "PIN13" : "GPIO27";
    chip.lines[GPIO_BUZZER].name = old_names ? "PIN11" : "GPIO17";
    chip.lines[GPIO_BUTTON].name = old_names ? "PIN16" : "GPIO23";
    return &chip;
}
void gpiod_chip_close(struct gpiod_chip *c) { assert(c == &chip); --open_count; }
const char *gpiod_chip_name(struct gpiod_chip *c) { (void)c; return "gpiochip4"; }
const char *gpiod_chip_label(struct gpiod_chip *c) { return c->label; }
unsigned int gpiod_chip_num_lines(struct gpiod_chip *c) { (void)c; return 28; }
struct gpiod_line *gpiod_chip_get_line(struct gpiod_chip *c, unsigned int offset)
{ return offset < 28 ? &c->lines[offset] : NULL; }
const char *gpiod_line_name(struct gpiod_line *l) { return l->name; }
bool gpiod_line_is_used(struct gpiod_line *l) { return l->requested; }
static int request(struct gpiod_line *l)
{
    if (++request_count == fail_at) { errno = EBUSY; return -1; }
    assert(!l->requested);
    l->requested = true;
    return 0;
}
int gpiod_line_request_output(struct gpiod_line *l, const char *consumer, int initial)
{ assert(consumer && initial == 0); l->value = initial; return request(l); }
int gpiod_line_request_both_edges_events_flags(struct gpiod_line *l, const char *consumer, int flags)
{ assert(consumer && l == &chip.lines[GPIO_BUTTON]); assert(flags == GPIOD_LINE_REQUEST_FLAG_BIAS_PULL_DOWN); return request(l); }
void gpiod_line_release(struct gpiod_line *l)
{ assert(l->requested); if (l != &chip.lines[GPIO_BUTTON]) assert(l->value == 0); l->requested = false; ++release_count; }
int gpiod_line_set_value(struct gpiod_line *l, int val)
{ assert(l->requested); assert(l != &chip.lines[GPIO_BUTTON]); ++set_count; l->value = val; return 0; }
int gpiod_line_get_value(struct gpiod_line *l) { assert(l->requested); return l->value; }
int gpiod_line_event_get_fd(struct gpiod_line *l) { assert(l == &chip.lines[GPIO_BUTTON] && l->requested); return pipefd[0]; }
int gpiod_line_event_read_fd(int fd, struct gpiod_line_event *event)
{
    ssize_t n = read(fd, event, sizeof *event);
    if (n == (ssize_t)sizeof *event) return 0;
    if (n >= 0) errno = EIO;
    return -1;
}
int main(void)
{
    Gpio gpio;
    reset();
    assert(gpio_inspect("mock") == 0 && request_count == 0 && open_count == 0);
    old_names = true;
    assert(gpio_inspect("mock") == 0 && request_count == 0);
    puts("PASS: read-only inspection accepts current and legacy names");
    reset(); wrong_chip = true;
    assert(gpio_open(&gpio, "mock") < 0 && request_count == 0 && open_count == 0);
    reset(); wrong_line = true;
    assert(gpio_open(&gpio, "mock") < 0 && request_count == 0 && open_count == 0);
    puts("PASS: wrong chip or pin mapping rejected before requests");
    for (int i = 1; i <= 4; ++i) {
        reset(); fail_at = i;
        assert(gpio_open(&gpio, "mock") < 0 && errno == EBUSY);
        assert(release_count == i-1 && open_count == 0);
    }
    puts("PASS: all partial request failures clean up acquired lines");
    reset();
    assert(pipe(pipefd) == 0);
    assert(gpio_open(&gpio, "mock") == 0);
    assert(request_count == 4);
    assert(fcntl(pipefd[0], F_GETFL) & O_NONBLOCK);
    assert(gpio_set(&gpio, true, false, true) == 0 && set_count == 2);
    assert(gpio_set(&gpio, true, false, true) == 0 && set_count == 2);
    assert(gpio_set(&gpio, false, true, false) == 0 && set_count == 5);
    puts("PASS: outputs start LOW, update only when changed");
    bool down; uint64_t t;
    assert(gpio_button_level(&gpio, &down) == 0 && !down);
    assert(gpio_button_read(&gpio, &down, &t) == 0);
    struct gpiod_line_event ev = { .ts = {12, 345000000}, .event_type = GPIOD_LINE_EVENT_RISING_EDGE };
    assert(write(pipefd[1], &ev, sizeof ev) == sizeof ev);
    assert(gpio_button_read(&gpio, &down, &t) == 1 && down && t == 12345);
    ev.event_type = GPIOD_LINE_EVENT_FALLING_EDGE;
    assert(write(pipefd[1], &ev, sizeof ev) == sizeof ev);
    assert(gpio_button_read(&gpio, &down, &t) == 1 && !down);
    assert(gpio_button_read(&gpio, &down, &t) == 0);
    puts("PASS: edge queue is nonblocking, level and timestamps preserved");
    assert(gpio_close(&gpio) == 0 && release_count == 4 && open_count == 0);
    assert(gpio_close(&gpio) == 0);
    close(pipefd[0]); close(pipefd[1]);
    puts("PASS: shutdown drives all acquired outputs LOW before release");
    puts("6/6 mocked GPIO scenarios passed.");
    return 0;
}
