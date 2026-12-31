/* Minimal test double declarations for the libgpiod 1.x functions used.
 * Not installed on target; real builds use Buildroot's gpiod.h. */
#ifndef MOCK_GPIOD_H
#define MOCK_GPIOD_H
#include <stdbool.h>
#include <time.h>
struct gpiod_chip;
struct gpiod_line;
enum { GPIOD_LINE_EVENT_RISING_EDGE = 1, GPIOD_LINE_EVENT_FALLING_EDGE = 2 };
enum { GPIOD_LINE_REQUEST_FLAG_BIAS_PULL_DOWN = 1 << 4 };
struct gpiod_line_event { struct timespec ts; int event_type; };
struct gpiod_chip *gpiod_chip_open(const char *);
void gpiod_chip_close(struct gpiod_chip *);
const char *gpiod_chip_name(struct gpiod_chip *);
const char *gpiod_chip_label(struct gpiod_chip *);
unsigned int gpiod_chip_num_lines(struct gpiod_chip *);
struct gpiod_line *gpiod_chip_get_line(struct gpiod_chip *, unsigned int);
const char *gpiod_line_name(struct gpiod_line *);
bool gpiod_line_is_used(struct gpiod_line *);
int gpiod_line_request_output(struct gpiod_line *, const char *, int);
int gpiod_line_request_both_edges_events_flags(struct gpiod_line *, const char *, int);
void gpiod_line_release(struct gpiod_line *);
int gpiod_line_set_value(struct gpiod_line *, int);
int gpiod_line_get_value(struct gpiod_line *);
int gpiod_line_event_get_fd(struct gpiod_line *);
int gpiod_line_event_read_fd(int, struct gpiod_line_event *);
#endif
