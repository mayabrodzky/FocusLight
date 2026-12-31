#include "led.h"

FocusOutputs led_snapshot(const FocusFsm *fsm, const Config *cfg,
                         uint64_t now, uint64_t pause_start)
{
    FocusOutputs out = fsm_outputs(fsm, now);
    if (out.blink && ((now - pause_start) / cfg->pause_blink_ms) % 2u == 1u) {
        out.red_duty_pct = 0;
        out.green_on = false;
    }
    return out;
}
