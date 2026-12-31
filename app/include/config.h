#ifndef FOCUSLIGHT_CONFIG_H
#define FOCUSLIGHT_CONFIG_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t focus_s;
    uint32_t break_s;
    uint32_t debounce_ms;
    uint32_t reset_ms;
    uint32_t short_ms;
    uint32_t long_ms;
    uint32_t gap_ms;
    uint32_t min_duty_pct;
    uint32_t update_ms;
    uint32_t pause_blink_ms;
} Config;

/* Returns false on missing/invalid input; leaves *cfg unchanged on failure. */
bool config_load(const char *path, Config *cfg);

#endif
