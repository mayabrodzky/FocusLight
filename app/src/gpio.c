#define _POSIX_C_SOURCE 200809L
#include "gpio.h"
#include <gpiod.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>

struct Pin { unsigned int offset; const char *name, *legacy; };
static const struct Pin pins[] = {
    {GPIO_RED, "GPIO18", "PIN12"},
    {GPIO_GREEN, "GPIO27", "PIN13"},
    {GPIO_BUZZER, "GPIO17", "PIN11"},
    {GPIO_BUTTON, "GPIO23", "PIN16"}
};

/* RP1 line numbering is not a global gpiochip number. Refuse a different
 * chip or unexpected line names before requesting any pins. */
static int validated(struct gpiod_chip *chip)
{
    const char *label = gpiod_chip_label(chip);
    if (!label || !strstr(label, "rp1")) {
        fprintf(stderr, "GPIO: chip label '%s' is not recognised as RP1\n",
                label ? label : "(none)");
        errno = ENODEV;
        return -1;
    }
    for (unsigned int i = 0; i < sizeof pins / sizeof pins[0]; ++i) {
        struct gpiod_line *line = gpiod_chip_get_line(chip, pins[i].offset);
        const char *name = line ? gpiod_line_name(line) : NULL;
        if (!name || (strcmp(name, pins[i].name) && strcmp(name, pins[i].legacy))) {
            fprintf(stderr, "GPIO: offset %u has name '%s'; expected %s or %s\n",
                    pins[i].offset, name ? name : "(none)", pins[i].name, pins[i].legacy);
            errno = ENODEV;
            return -1;
        }
    }
    return 0;
}

int gpio_inspect(const char *path)
{
    struct gpiod_chip *chip = gpiod_chip_open(path);
    if (!chip) return -1;
    const char *name = gpiod_chip_name(chip);
    const char *label = gpiod_chip_label(chip);
    printf("Chip %s | label %s | %u lines\n",
           name ? name : "(none)", label ? label : "(none)",
           gpiod_chip_num_lines(chip));
    int rc = validated(chip);
    if (rc == 0) {
        for (unsigned int i = 0; i < sizeof pins / sizeof pins[0]; ++i) {
            struct gpiod_line *line = gpiod_chip_get_line(chip, pins[i].offset);
            printf("Offset %u | %s | %s\n", pins[i].offset,
                   gpiod_line_name(line), gpiod_line_is_used(line) ? "BUSY" : "free");
        }
    }
    int saved = errno;
    gpiod_chip_close(chip);
    errno = saved;
    return rc;
}

int gpio_close(Gpio *g)
{
    int rc = 0, saved = 0;
    if (g->red_requested && gpiod_line_set_value(g->red, 0) < 0) { rc = -1; saved = errno; }
    if (g->green_requested && gpiod_line_set_value(g->green, 0) < 0) { rc = -1; saved = errno; }
    if (g->buzzer_requested && gpiod_line_set_value(g->buzzer, 0) < 0) { rc = -1; saved = errno; }
    if (g->button_requested) gpiod_line_release(g->button);
    if (g->red_requested) gpiod_line_release(g->red);
    if (g->green_requested) gpiod_line_release(g->green);
    if (g->buzzer_requested) gpiod_line_release(g->buzzer);
    if (g->chip) gpiod_chip_close(g->chip);
    *g = (Gpio){0};
    if (rc < 0) errno = saved;
    return rc;
}

int gpio_open(Gpio *g, const char *path)
{
    *g = (Gpio){0};
    g->chip = gpiod_chip_open(path);
    if (!g->chip) return -1;
    if (validated(g->chip) < 0) goto fail;
    g->red = gpiod_chip_get_line(g->chip, GPIO_RED);
    g->green = gpiod_chip_get_line(g->chip, GPIO_GREEN);
    g->buzzer = gpiod_chip_get_line(g->chip, GPIO_BUZZER);
    g->button = gpiod_chip_get_line(g->chip, GPIO_BUTTON);
    if (!g->red || !g->green || !g->buzzer || !g->button) goto fail;
    if (gpiod_line_request_output(g->red, "focuslight-red", 0) < 0) goto fail;
    g->red_requested = true;
    if (gpiod_line_request_output(g->green, "focuslight-green", 0) < 0) goto fail;
    g->green_requested = true;
    if (gpiod_line_request_output(g->buzzer, "focuslight-buzzer", 0) < 0) goto fail;
    g->buzzer_requested = true;
    if (gpiod_line_request_both_edges_events_flags(g->button, "focuslight-button",
            GPIOD_LINE_REQUEST_FLAG_BIAS_PULL_DOWN) < 0) goto fail;
    g->button_requested = true;
    int fd = gpiod_line_event_get_fd(g->button);
    if (fd < 0) goto fail;
    int flags = fcntl(fd, F_GETFL);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) goto fail;
    return 0;
fail: {
        int saved = errno;
        if (gpio_close(g) < 0) perror("GPIO cleanup");
        errno = saved;
        return -1;
    }
}

int gpio_button_fd(const Gpio *g) { return gpiod_line_event_get_fd(g->button); }

int gpio_button_level(const Gpio *g, bool *down)
{
    int value = gpiod_line_get_value(g->button);
    if (value < 0) return -1;
    *down = value != 0;
    return 0;
}

int gpio_button_read(const Gpio *g, bool *down, uint64_t *ts)
{
    struct gpiod_line_event event;
    int rc;
    do { rc = gpiod_line_event_read_fd(gpio_button_fd(g), &event); }
    while (rc < 0 && errno == EINTR);
    if (rc < 0) return (errno == EAGAIN || errno == EWOULDBLOCK) ? 0 : -1;
    if (event.event_type != GPIOD_LINE_EVENT_RISING_EDGE &&
        event.event_type != GPIOD_LINE_EVENT_FALLING_EDGE) { errno = EPROTO; return -1; }
    *down = event.event_type == GPIOD_LINE_EVENT_RISING_EDGE;
    *ts = (uint64_t)event.ts.tv_sec * 1000 + (uint64_t)event.ts.tv_nsec / 1000000;
    return 1;
}

static int set_changed(struct gpiod_line *line, bool *current, bool desired)
{
    if (*current == desired) return 0;
    if (gpiod_line_set_value(line, desired ? 1 : 0) < 0) return -1;
    *current = desired;
    return 0;
}

int gpio_set(Gpio *g, bool red, bool green, bool buzzer)
{
    if (set_changed(g->red, &g->red_on, red) < 0 ||
        set_changed(g->green, &g->green_on, green) < 0 ||
        set_changed(g->buzzer, &g->buzzer_on, buzzer) < 0) return -1;
    return 0;
}
