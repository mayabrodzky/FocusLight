#include "button.h"

void button_init(Button *b, uint32_t debounce_ms, uint32_t reset_ms,
                 bool initially_down)
{
    *b = (Button){
        .raw_down = initially_down,
        .stable_down = initially_down,
        .suppress_until_release = initially_down,
        .debounce_ms = debounce_ms,
        .reset_ms = reset_ms
    };
}

void button_edge(Button *b, bool down, uint64_t now)
{
    if (down == b->raw_down)
        return; /* Repeated notification is not a new edge. */
    b->raw_down = down;
    /* Returning to the stable level before the deadline cancels debounce. */
    b->debounce_deadline_ms = down == b->stable_down
                              ? 0 : now + b->debounce_ms;
}

ButtonAction button_update(Button *b, uint64_t now)
{
    if (b->debounce_deadline_ms && now >= b->debounce_deadline_ms) {
        const uint64_t stable_at = b->debounce_deadline_ms;
        b->debounce_deadline_ms = 0;
        b->stable_down = b->raw_down;

        if (b->stable_down) {
            b->long_sent = false;
            b->hold_deadline_ms = stable_at + b->reset_ms;
        } else {
            const bool suppressed = b->suppress_until_release || b->long_sent;
            const bool reached_long = b->hold_deadline_ms &&
                                      stable_at >= b->hold_deadline_ms;
            b->hold_deadline_ms = 0;
            b->suppress_until_release = false;
            b->long_sent = false;
            if (!suppressed)
                return reached_long ? BUTTON_LONG_PRESS : BUTTON_SHORT_PRESS;
        }
    }

    /* If a release is being debounced, wait for it to settle. This prevents
       interpreting a transient low edge as a separate short press. */
    if (b->stable_down && b->raw_down && !b->suppress_until_release &&
        !b->long_sent && b->hold_deadline_ms && now >= b->hold_deadline_ms) {
        b->long_sent = true;
        b->hold_deadline_ms = 0;
        return BUTTON_LONG_PRESS;
    }
    return BUTTON_NONE;
}

uint64_t button_next_deadline(const Button *b)
{
    const uint64_t debounce = b->debounce_deadline_ms;
    const uint64_t hold = b->stable_down && b->raw_down &&
                          !b->long_sent && !b->suppress_until_release
                          ? b->hold_deadline_ms : 0;
    return (!debounce || (hold && hold < debounce)) ? hold : debounce;
}
