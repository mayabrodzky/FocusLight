#include "fsm.h"
#include "config.h"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static void show(const FocusFsm *fsm, uint64_t now)
{
    FocusOutputs out = fsm_outputs(fsm, now);
    printf("t=%" PRIu64 " ms | %s | remaining=%" PRIu64 " ms | RED=%u%% | GREEN=%s%s\n",
           now, fsm_state_name(fsm->state), fsm_remaining(fsm, now),
           out.red_duty_pct, out.green_on ? "ON" : "OFF",
           out.blink ? " | BLINK" : "");
}

static void alert(Alert action)
{
    switch (action) {
    case ALERT_TWO_SHORT: puts("[BUZZER] two short beeps"); break;
    case ALERT_ONE_LONG: puts("[BUZZER] one long beep"); break;
    case ALERT_CANCEL: puts("[BUZZER] cancel any previous alert"); break;
    case ALERT_NONE: break;
    }
}

int main(int argc, char **argv)
{
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [config.xml]\n", argv[0]);
        return 1;
    }
    const char *path = argc == 2 ? argv[1] : "config/demo.xml";
    Config config;
    if (!config_load(path, &config))
        return 1;
    FocusSettings settings = {
        (uint64_t)config.focus_s * 1000u,
        (uint64_t)config.break_s * 1000u,
        config.min_duty_pct
    };
    FocusFsm fsm;
    if (!fsm_init(&fsm, settings))
        return 1;
    printf("Config loaded: %s | focus=%" PRIu32 " s | break=%" PRIu32
           " s | min red=%" PRIu32 "%%\n",
           path, config.focus_s, config.break_s, config.min_duty_pct);
    uint64_t now = 0;
    char line[80];
    puts("FocusLight software simulation (virtual time, not real GPIO).");
    puts("Commands: s = short press, l = long press, t = advance 1 second, q = exit.");
    show(&fsm, now);
    while (fgets(line, sizeof line, stdin)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (strcmp(line, "q") == 0) break;
        if (strcmp(line, "t") == 0) {
            now += 1000;
            alert(fsm_dispatch(&fsm, EVENT_TICK, now));
        } else if (strcmp(line, "s") == 0) {
            alert(fsm_dispatch(&fsm, EVENT_SHORT_PRESS, now));
        } else if (strcmp(line, "l") == 0) {
            alert(fsm_dispatch(&fsm, EVENT_LONG_PRESS, now));
        } else {
            puts("Use: s, l, t, q");
            continue;
        }
        show(&fsm, now);
    }
    alert(fsm_dispatch(&fsm, EVENT_SHUTDOWN, now));
    show(&fsm, now);
    return 0;
}
