#include "fsm.h"

static uint64_t deadline(uint64_t now, uint64_t duration)
{
    return duration > UINT64_MAX - now ? UINT64_MAX : now + duration;
}

static void enter_idle(FocusFsm *fsm)
{
    fsm->state = IDLE;
    fsm->paused_from = IDLE;
    fsm->deadline_ms = 0;
    fsm->saved_ms = 0;
}

bool fsm_init(FocusFsm *fsm, FocusSettings settings)
{
    if (!fsm || settings.focus_ms == 0 || settings.break_ms == 0 ||
        settings.min_duty_pct > 100)
        return false;
    /* Keep duty-cycle arithmetic within uint64_t. */
    if (settings.focus_ms > UINT64_MAX / 100)
        return false;
    fsm->settings = settings;
    enter_idle(fsm);
    return true;
}

uint64_t fsm_remaining(const FocusFsm *fsm, uint64_t now_ms)
{
    if (fsm->state == PAUSED)
        return fsm->saved_ms;
    if (fsm->state == IDLE || now_ms >= fsm->deadline_ms)
        return 0;
    return fsm->deadline_ms - now_ms;
}

Alert fsm_dispatch(FocusFsm *fsm, FocusEvent event, uint64_t now_ms)
{
    if (event == EVENT_SHUTDOWN) {
        enter_idle(fsm);
        return ALERT_CANCEL;
    }

    if (event == EVENT_LONG_PRESS) {
        if (fsm->state == IDLE)
            return ALERT_NONE;
        enter_idle(fsm);
        return ALERT_CANCEL;
    }

    if (event == EVENT_TICK) {
        if (fsm->state == FOCUS && now_ms >= fsm->deadline_ms) {
            fsm->state = BREAK;
            fsm->deadline_ms = deadline(now_ms, fsm->settings.break_ms);
            return ALERT_TWO_SHORT;
        }
        if (fsm->state == BREAK && now_ms >= fsm->deadline_ms) {
            enter_idle(fsm);
            return ALERT_ONE_LONG;
        }
        return ALERT_NONE;
    }

    if (event != EVENT_SHORT_PRESS)
        return ALERT_NONE;

    switch (fsm->state) {
    case IDLE:
        fsm->state = FOCUS;
        fsm->deadline_ms = deadline(now_ms, fsm->settings.focus_ms);
        /* A new cycle must silence any previous end-of-break alert. */
        return ALERT_CANCEL;
    case FOCUS:
    case BREAK:
        /* The event loop processes a due phase timer before a short press. */
        if (fsm_remaining(fsm, now_ms) == 0)
            return ALERT_NONE;
        fsm->saved_ms = fsm_remaining(fsm, now_ms);
        fsm->paused_from = fsm->state;
        fsm->state = PAUSED;
        fsm->deadline_ms = 0;
        return ALERT_NONE;
    case PAUSED:
        fsm->state = fsm->paused_from;
        fsm->deadline_ms = deadline(now_ms, fsm->saved_ms);
        fsm->saved_ms = 0;
        fsm->paused_from = IDLE;
        return ALERT_NONE;
    }
    return ALERT_NONE;
}

FocusOutputs fsm_outputs(const FocusFsm *fsm, uint64_t now_ms)
{
    FocusOutputs out = {0, false, false};
    FocusState phase = fsm->state;
    if (phase == PAUSED) {
        phase = fsm->paused_from;
        out.blink = true;
    }
    if (phase == FOCUS) {
        const uint64_t remaining = fsm_remaining(fsm, now_ms);
        const unsigned minimum = fsm->settings.min_duty_pct;
        const uint64_t scaled = (100u - minimum) * remaining;
        out.red_duty_pct = minimum + (unsigned)(scaled / fsm->settings.focus_ms);
    } else if (phase == BREAK) {
        out.green_on = true;
    }
    return out;
}

const char *fsm_state_name(FocusState state)
{
    switch (state) {
    case IDLE: return "IDLE";
    case FOCUS: return "FOCUS";
    case BREAK: return "BREAK";
    case PAUSED: return "PAUSED";
    }
    return "UNKNOWN";
}
