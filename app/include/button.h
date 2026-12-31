#ifndef FOCUSLIGHT_BUTTON_H
#define FOCUSLIGHT_BUTTON_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    BUTTON_NONE, BUTTON_SHORT_PRESS, BUTTON_LONG_PRESS
} ButtonAction;

typedef struct {
    bool raw_down;
    bool stable_down;
    bool long_sent;
    bool suppress_until_release;
    uint32_t debounce_ms;
    uint32_t reset_ms;
    uint64_t debounce_deadline_ms;
    uint64_t hold_deadline_ms;
} Button;

/* Initial high is ignored until a stable release: no startup phantom press. */
void button_init(Button *button, uint32_t debounce_ms, uint32_t reset_ms,
                 bool initially_down);
/* Caller supplies monotonic timestamps, servicing due deadlines before edges. */
void button_edge(Button *button, bool down, uint64_t now_ms);
ButtonAction button_update(Button *button, uint64_t now_ms);
/* 0 means no scheduled work. */
uint64_t button_next_deadline(const Button *button);

#endif
