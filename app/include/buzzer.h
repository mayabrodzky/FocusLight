#ifndef FOCUSLIGHT_BUZZER_H
#define FOCUSLIGHT_BUZZER_H
#include "fsm.h"
#include "config.h"

typedef enum { BEEP_OFF, BEEP_FIRST, BEEP_GAP, BEEP_SECOND, BEEP_LONG } BeepPhase;
typedef struct {
    BeepPhase phase;
    uint64_t next_ms;
} Buzzer;

/* A logical output only; no GPIO is used in this module. */
void buzzer_start(Buzzer *b, Alert alert, const Config *cfg, uint64_t now);
void buzzer_update(Buzzer *b, const Config *cfg, uint64_t now);
bool buzzer_on(const Buzzer *b);
#endif
