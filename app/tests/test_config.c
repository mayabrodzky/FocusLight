#define _POSIX_C_SOURCE 200809L
#include "config.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define TIMER "<timer focus_s=\"10\" break_s=\"5\"/>"
#define BUTTON "<button debounce_ms=\"30\" reset_ms=\"2000\"/>"
#define BUZZER "<buzzer short_ms=\"200\" long_ms=\"1000\" gap_ms=\"200\"/>"
#define LED "<led min_duty_pct=\"15\" update_ms=\"1000\" pause_blink_ms=\"500\"/>"
#define ROOT(a,b,c,d) "<focuslight>" a b c d "</focuslight>"

static unsigned count;

static void expect_invalid(const char *name, const char *xml)
{
    char path[] = "build/test-config-XXXXXX";
    int fd = mkstemp(path);
    assert(fd >= 0);
    FILE *file = fdopen(fd, "w");
    assert(file);
    assert(fputs(xml, file) >= 0);
    assert(fclose(file) == 0);
    Config cfg = {.focus_s = 123, .break_s = 456};
    const Config before = cfg;
    assert(!config_load(path, &cfg));
    assert(memcmp(&cfg, &before, sizeof cfg) == 0);
    assert(unlink(path) == 0);
    printf("PASS: %s rejected\n", name);
    ++count;
}

int main(void)
{
    Config cfg;
    assert(config_load("config/demo.xml", &cfg));
    assert(cfg.focus_s == 10 && cfg.break_s == 5);
    assert(cfg.debounce_ms == 30 && cfg.reset_ms == 2000);
    assert(cfg.short_ms == 200 && cfg.long_ms == 1000 && cfg.gap_ms == 200);
    assert(cfg.min_duty_pct == 15 && cfg.update_ms == 1000 && cfg.pause_blink_ms == 500);
    puts("PASS: demo XML and all 10 fields"); ++count;

    assert(config_load("config/standard.xml", &cfg));
    assert(cfg.focus_s == 1500 && cfg.break_s == 300);
    puts("PASS: standard XML"); ++count;

    assert(!config_load("build/nonexistent-config.xml", &cfg));
    assert(cfg.focus_s == 1500);
    puts("PASS: missing file rejected"); ++count;

    expect_invalid("malformed XML", "<focuslight><timer>");
    expect_invalid("wrong root", "<other/>");
    expect_invalid("missing group", ROOT(TIMER,BUTTON,BUZZER,""));
    expect_invalid("duplicate group", ROOT(TIMER TIMER,BUTTON,BUZZER,LED));
    expect_invalid("missing attribute", ROOT("<timer focus_s=\"10\"/>",BUTTON,BUZZER,LED));
    expect_invalid("unknown attribute", ROOT("<timer focus_s=\"10\" break_s=\"5\" extra=\"1\"/>",BUTTON,BUZZER,LED));
    expect_invalid("zero duration", ROOT("<timer focus_s=\"0\" break_s=\"5\"/>",BUTTON,BUZZER,LED));
    expect_invalid("negative duration", ROOT("<timer focus_s=\"-10\" break_s=\"5\"/>",BUTTON,BUZZER,LED));
    expect_invalid("non-integer duration", ROOT("<timer focus_s=\"1.5\" break_s=\"5\"/>",BUTTON,BUZZER,LED));
    expect_invalid("overflow", ROOT("<timer focus_s=\"42949672960\" break_s=\"5\"/>",BUTTON,BUZZER,LED));
    expect_invalid("duration range", ROOT("<timer focus_s=\"86401\" break_s=\"5\"/>",BUTTON,BUZZER,LED));
    expect_invalid("invalid duty", ROOT(TIMER,BUTTON,BUZZER,"<led min_duty_pct=\"101\" update_ms=\"1000\" pause_blink_ms=\"500\"/>"));
    expect_invalid("reset shorter than debounce", ROOT(TIMER,"<button debounce_ms=\"30\" reset_ms=\"20\"/>",BUZZER,LED));
    expect_invalid("long beep shorter than short beep", ROOT(TIMER,BUTTON,"<buzzer short_ms=\"200\" long_ms=\"100\" gap_ms=\"200\"/>",LED));
    expect_invalid("nested element", ROOT("<timer focus_s=\"10\" break_s=\"5\"><other/></timer>",BUTTON,BUZZER,LED));
    expect_invalid("unknown element", ROOT(TIMER,BUTTON,BUZZER,LED "<other/>"));
    expect_invalid("unexpected text", ROOT(TIMER,BUTTON,BUZZER,LED "oops"));
    expect_invalid("DTD forbidden", "<!DOCTYPE focuslight [<!ENTITY duration \"10\">]>" ROOT(TIMER,BUTTON,BUZZER,LED));
    printf("%u/%u configuration test scenarios passed.\n", count, count);
    return 0;
}
