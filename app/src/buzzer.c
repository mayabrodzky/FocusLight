#include "buzzer.h"

void buzzer_start(Buzzer *b, Alert alert, const Config *cfg, uint64_t now)
{
    switch (alert) {
        case ALERT_TWO_SHORT:
            b->phase = BEEP_FIRST;
            b->next_ms = now + cfg->short_ms;
            break;
        case ALERT_ONE_LONG:
            b->phase = BEEP_LONG;
            b->next_ms = now + cfg->long_ms;
            break;
        case ALERT_CANCEL:
            b->phase = BEEP_OFF;
            b->next_ms = 0;
            break;
        case ALERT_NONE:
            break;
    }
}

void buzzer_update(Buzzer *b, const Config *cfg, uint64_t now)
{
    /* Advance from scheduled deadlines, not from the time of a late wake-up.
       Do not replay expired pulses. */
    while (b->next_ms && now >= b->next_ms) {
        switch (b->phase) {
            case BEEP_FIRST:
                b->phase = BEEP_GAP;
                b->next_ms += cfg->gap_ms;
                break;
            case BEEP_GAP:
                b->phase = BEEP_SECOND;
                b->next_ms += cfg->short_ms;
                break;
            case BEEP_SECOND:
            case BEEP_LONG:
            case BEEP_OFF:
                b->phase = BEEP_OFF;
                b->next_ms = 0;
                break;
        }
    }
}

bool buzzer_on(const Buzzer *b)
{
    return b->phase == BEEP_FIRST || b->phase == BEEP_SECOND || b->phase == BEEP_LONG;
}
