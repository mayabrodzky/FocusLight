#ifndef FOCUSLIGHT_GPIO_H
#define FOCUSLIGHT_GPIO_H

#include <stdbool.h>
#include <stdint.h>

struct gpiod_chip;
struct gpiod_line;

/* Approved BCM pin mapping. Never confuse BCM offsets with header pin numbers. */
enum { GPIO_BUZZER = 17, GPIO_RED = 18, GPIO_BUTTON = 23, GPIO_GREEN = 27 };

typedef struct {
    struct gpiod_chip *chip;
    struct gpiod_line *red, *green, *buzzer, *button;
    bool red_requested, green_requested, buzzer_requested, button_requested;
    bool red_on, green_on, buzzer_on;
} Gpio;

/* Read-only identity/line inspection; does not request any output. */
int gpio_inspect(const char *chip_path);
/* Request all lines, initial outputs LOW and button internal pull-down. */
int gpio_open(Gpio *gpio, const char *chip_path);
int gpio_button_fd(const Gpio *gpio);
int gpio_button_level(const Gpio *gpio, bool *down);
/* Returns 1 for an edge, 0 if the nonblocking queue is empty, -1 on error. */
int gpio_button_read(const Gpio *gpio, bool *down, uint64_t *timestamp_ms);
int gpio_set(Gpio *gpio, bool red, bool green, bool buzzer);
/* Best-effort LOW before releasing each successfully requested output. */
int gpio_close(Gpio *gpio);
#endif
