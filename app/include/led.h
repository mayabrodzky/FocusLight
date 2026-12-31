#ifndef FOCUSLIGHT_LED_H
#define FOCUSLIGHT_LED_H
#include "fsm.h"
#include "config.h"

/* Output snapshot including the actual on/off part of a pause blink. */
FocusOutputs led_snapshot(const FocusFsm *fsm, const Config *cfg,
                         uint64_t now, uint64_t pause_start);
#endif
