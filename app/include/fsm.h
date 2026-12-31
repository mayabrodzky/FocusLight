#ifndef FOCUSLIGHT_FSM_H
#define FOCUSLIGHT_FSM_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { IDLE, FOCUS, BREAK, PAUSED } FocusState;
typedef enum { EVENT_SHORT_PRESS, EVENT_LONG_PRESS, EVENT_TICK, EVENT_SHUTDOWN } FocusEvent;
typedef enum { ALERT_NONE, ALERT_TWO_SHORT, ALERT_ONE_LONG, ALERT_CANCEL } Alert;

typedef struct {
    uint64_t focus_ms;
    uint64_t break_ms;
    unsigned min_duty_pct;
} FocusSettings;

typedef struct {
    FocusSettings settings;
    FocusState state;
    FocusState paused_from;
    uint64_t deadline_ms;
    uint64_t saved_ms;
} FocusFsm;

typedef struct {
    unsigned red_duty_pct;
    bool green_on;
    bool blink; /* Paused: LED module will blink the current phase LED. */
} FocusOutputs;

bool fsm_init(FocusFsm *fsm, FocusSettings settings);
Alert fsm_dispatch(FocusFsm *fsm, FocusEvent event, uint64_t now_ms);
uint64_t fsm_remaining(const FocusFsm *fsm, uint64_t now_ms);
FocusOutputs fsm_outputs(const FocusFsm *fsm, uint64_t now_ms);
const char *fsm_state_name(FocusState state);

#endif
