#define _POSIX_C_SOURCE 200809L
#include "config.h"
#include "fsm.h"
#include "timer.h"
#include "buzzer.h"
#include "led.h"
#include "button.h"
#ifdef FOCUSLIGHT_HARDWARE
#include "gpio.h"
#include "pwm.h"
#endif
#include <sys/signalfd.h>
#include <signal.h>
#include <poll.h>
#include <unistd.h>
#include <stdint.h>
#include <inttypes.h>
#include <errno.h>
#include <stdio.h>
#include <stdbool.h>
#include <ctype.h>

typedef struct {
    Config cfg;
    FocusFsm fsm;
    Buzzer buzzer;
    Button button;
    uint64_t started_ms;
    uint64_t next_ui_ms;
    uint64_t pause_start_ms;
    FocusOutputs outputs;
#ifdef FOCUSLIGHT_HARDWARE
    uint64_t last_service_ms;
    uint64_t initial_sample_ms;
#endif
} App;

static void show(App *app, uint64_t now)
{
    const FocusOutputs out = led_snapshot(&app->fsm, &app->cfg, now, app->pause_start_ms);
    app->outputs = out;
    printf("t=%" PRIu64 " ms | %s | remaining=%" PRIu64
           " ms | RED=%u%% | GREEN=%s | BUZZER=%s%s\n",
           now - app->started_ms, fsm_state_name(app->fsm.state),
           fsm_remaining(&app->fsm, now), out.red_duty_pct,
           out.green_on ? "ON" : "OFF", buzzer_on(&app->buzzer) ? "ON" : "OFF",
           out.blink ? " | BLINK" : "");
}

static void buzzer_alert(App *app, Alert alert, uint64_t now)
{
    switch (alert) {
        case ALERT_TWO_SHORT: puts("[BUZZER] two short beeps"); break;
        case ALERT_ONE_LONG: puts("[BUZZER] one long beep"); break;
        case ALERT_CANCEL: puts("[BUZZER] cancel any previous alert"); break;
        case ALERT_NONE: return;
    }
    buzzer_start(&app->buzzer, alert, &app->cfg, now);
}

static void schedule_ui(App *app, uint64_t now)
{
    if (app->fsm.state == PAUSED) {
        uint64_t interval = app->cfg.pause_blink_ms;
        uint64_t elapsed = now - app->pause_start_ms;
        app->next_ui_ms = app->pause_start_ms + (elapsed / interval + 1) * interval;
    } else if (app->fsm.state == FOCUS || app->fsm.state == BREAK) {
        app->next_ui_ms = now + app->cfg.update_ms;
    } else {
        app->next_ui_ms = 0;
    }
}

static void dispatch(App *app, FocusEvent event, uint64_t now)
{
    const FocusState previous = app->fsm.state;
    const Alert alert = fsm_dispatch(&app->fsm, event, now);
    if (app->fsm.state == PAUSED && previous != PAUSED)
        app->pause_start_ms = now;
    buzzer_alert(app, alert, now);
    schedule_ui(app, now);
    show(app, now);
}

/* Service due deadlines even if poll woke for input instead of timerfd. */
static void service_due(App *app, uint64_t now)
{
#ifdef FOCUSLIGHT_HARDWARE
    /* Never let slightly late queued input move application time backwards. */
    if (now < app->last_service_ms) now = app->last_service_ms;
    app->last_service_ms = now;
#endif
    if ((app->fsm.state == FOCUS || app->fsm.state == BREAK) &&
        now >= app->fsm.deadline_ms) {
        dispatch(app, EVENT_TICK, now);
    }
    bool changed = false;
    if (app->buzzer.next_ms && now >= app->buzzer.next_ms) {
        buzzer_update(&app->buzzer, &app->cfg, now);
        changed = true;
    }
    if (app->next_ui_ms && now >= app->next_ui_ms) {
        schedule_ui(app, now);
        changed = true;
    }
    if (changed)
        show(app, now);
    ButtonAction action = button_update(&app->button, now);
    if (action == BUTTON_SHORT_PRESS) {
        puts("[BUTTON] SHORT_PRESS");
        dispatch(app, EVENT_SHORT_PRESS, now);
    } else if (action == BUTTON_LONG_PRESS) {
        puts("[BUTTON] LONG_PRESS");
        dispatch(app, EVENT_LONG_PRESS, now);
    }
}

static uint64_t min_nonzero(uint64_t a, uint64_t b)
{
    return (!a || (b && b < a)) ? b : a;
}

static uint64_t next_deadline(const App *app)
{
    uint64_t phase = (app->fsm.state == FOCUS || app->fsm.state == BREAK)
                     ? app->fsm.deadline_ms : 0;
    return min_nonzero(min_nonzero(min_nonzero(phase, app->next_ui_ms), app->buzzer.next_ms),
                       button_next_deadline(&app->button));
}

#ifdef FOCUSLIGHT_HARDWARE
/* Drain timestamped edges before servicing the current deadline. The bounded
 * queue loop fails safely if an abnormal continuous input flood occurs. */
static int drain_button(App *app, Gpio *gpio, uint64_t *now)
{
    for (unsigned i = 0; i < 256; ++i) {
        bool down;
        uint64_t edge_ms;
        int rc = gpio_button_read(gpio, &down, &edge_ms);
        if (rc <= 0) return rc;
        if (timer_now_ms(now) < 0) return -1;
        if (edge_ms > *now) { errno = EPROTO; return -1; }
        if (edge_ms < app->initial_sample_ms) continue;
        if (edge_ms < app->last_service_ms) edge_ms = app->last_service_ms;
        service_due(app, edge_ms);
        button_edge(&app->button, down, edge_ms);
    }
    errno = EOVERFLOW;
    return -1;
}
#endif

int main(int argc, char **argv)
{
#ifdef FOCUSLIGHT_HARDWARE
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Usage: %s /dev/gpiochipN [config.xml]\n", argv[0]);
        return 1;
    }
#else
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [config.xml]\n", argv[0]);
        return 1;
    }
#endif
    setvbuf(stdout, NULL, _IOLBF, 0);
    App app = {0};
#ifdef FOCUSLIGHT_HARDWARE
    const char *path = argc == 3 ? argv[2] : "/etc/focuslight.xml";
#else
    const char *path = argc == 2 ? argv[1] : "config/demo.xml";
#endif
    if (!config_load(path, &app.cfg))
        return 1;
    FocusSettings settings = {
        (uint64_t)app.cfg.focus_s * 1000,
        (uint64_t)app.cfg.break_s * 1000,
        app.cfg.min_duty_pct
    };
    if (!fsm_init(&app.fsm, settings))
        return 1;

    button_init(&app.button, app.cfg.debounce_ms, app.cfg.reset_ms, false);

    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGTERM);
    if (sigprocmask(SIG_BLOCK, &mask, NULL) == -1) {
        perror("sigprocmask");
        return 1;
    }

    int sigfd = signalfd(-1, &mask, SFD_CLOEXEC | SFD_NONBLOCK);
    if (sigfd == -1) {
        perror("signalfd");
        return 1;
    }
    int tfd = timer_open();
    if (tfd == -1) {
        perror("timerfd_create");
        close(sigfd);
        return 1;
    }
    uint64_t now = 0;
    int status = 0;
    if (timer_now_ms(&now) == -1) {
        perror("clock_gettime");
        close(tfd);
        close(sigfd);
        return 1;
    }
#ifdef FOCUSLIGHT_HARDWARE
    Gpio gpio = {0};
    if (gpio_open(&gpio, argv[1]) < 0) {
        perror("gpio_open");
        close(tfd);
        close(sigfd);
        return 1;
    }
    bool initially_down;
    int button_fd = gpio_button_fd(&gpio);
    if (button_fd < 0 || timer_now_ms(&app.initial_sample_ms) < 0 ||
        gpio_button_level(&gpio, &initially_down) < 0 ||
        timer_now_ms(&now) < 0) {
        perror("GPIO initial state");
        if (gpio_close(&gpio) < 0) perror("GPIO cleanup");
        close(tfd);
        close(sigfd);
        return 1;
    }
    button_init(&app.button, app.cfg.debounce_ms, app.cfg.reset_ms, initially_down);
    app.last_service_ms = now;
#endif
    app.started_ms = now;
    printf("Config loaded: %s | focus=%" PRIu32 " s | break=%" PRIu32 " s\n",
           path, app.cfg.focus_s, app.cfg.break_s);
#ifdef FOCUSLIGHT_HARDWARE
    printf("FocusLight GPIO runtime (%s); 100 Hz nominal red LED PWM.\n", argv[1]);
    puts("Press the physical button. Stop with SIGINT or SIGTERM.");
#else
    puts("FocusLight REAL-TIME software simulation (no hardware connected).");
    puts("Raw button: d = down, u = up. Enter after each.");
    puts("Diagnostic shortcuts: s = short press, l = long press, q = exit.");
#endif
    show(&app, now);

    struct pollfd fds[] = {
        { .fd = sigfd, .events = POLLIN },
        { .fd = tfd, .events = POLLIN },
#ifdef FOCUSLIGHT_HARDWARE
        { .fd = button_fd, .events = POLLIN }
#else
        { .fd = STDIN_FILENO, .events = POLLIN }
#endif
    };
    bool running = true;
    while (running) {
#ifdef FOCUSLIGHT_HARDWARE
        uint64_t now_us;
        if (timer_now_us(&now_us) < 0) {
            perror("clock_gettime");
            status = 1;
            break;
        }
        const PwmSample pwm = pwm_sample(app.outputs.red_duty_pct, now_us);
        if (gpio_set(&gpio, pwm.high, app.outputs.green_on, buzzer_on(&app.buzzer)) < 0) {
            perror("GPIO outputs");
            status = 1;
            break;
        }
        uint64_t next_us = min_nonzero(next_deadline(&app) * UINT64_C(1000), pwm.next_us);
        if (timer_arm_at_us(tfd, next_us) == -1) {
#else
        if (timer_arm_at(tfd, next_deadline(&app)) == -1) {
#endif
            perror("timerfd_settime");
            status = 1;
            break;
        }
        int rc = poll(fds, 3, -1);
        if (rc == -1) {
            if (errno == EINTR)
                continue;
            perror("poll");
            status = 1;
            break;
        }
        if (timer_now_ms(&now) == -1) {
            perror("clock_gettime");
            status = 1;
            break;
        }
        if (fds[0].revents & POLLIN) {
            struct signalfd_siginfo info;
            if (read(sigfd, &info, sizeof info) != (ssize_t)sizeof info) {
                perror("signalfd read");
                status = 1;
            } else {
                printf("[SIGNAL] %" PRIu32 "\n", info.ssi_signo);
            }
            break;
        }
        if ((fds[0].revents | fds[1].revents | fds[2].revents) &
            (POLLERR | POLLNVAL) || (fds[0].revents | fds[1].revents) & POLLHUP) {
            fputs("poll: descriptor error\n", stderr);
            status = 1;
            break;
        }
        if ((fds[1].revents & POLLIN) && timer_consume(tfd) == -1) {
            perror("timerfd read");
            status = 1;
            break;
        }
#ifdef FOCUSLIGHT_HARDWARE
        if (fds[2].revents & POLLHUP) {
            fputs("GPIO: button descriptor closed\n", stderr);
            status = 1;
            break;
        }
        /* Also inspect the nonblocking GPIO queue when timerfd wakes us. */
        if (drain_button(&app, &gpio, &now) < 0 || timer_now_ms(&now) < 0) {
            perror("GPIO events");
            status = 1;
            break;
        }
        service_due(&app, now);
#else
        service_due(&app, now);

        if (fds[2].revents & (POLLIN | POLLHUP)) {
            char input[128];
            ssize_t n = read(STDIN_FILENO, input, sizeof input);
            if (n == 0) break;
            if (n < 0) {
                if (errno == EINTR || errno == EAGAIN) continue;
                perror("stdin");
                status = 1;
                break;
            }
            for (ssize_t i = 0; i < n; ++i) {
                if (isspace((unsigned char)input[i])) continue;
                if (timer_now_ms(&now) == -1) {
                    perror("clock_gettime");
                    status = 1;
                    running = false;
                    break;
                }
                if (input[i] == 'q') {
                    running = false;
                    break;
                }
                /* Resolve deadlines before a simultaneous short press. */
                service_due(&app, now);
                if (input[i] == 's')
                    dispatch(&app, EVENT_SHORT_PRESS, now);
                else if (input[i] == 'l')
                    dispatch(&app, EVENT_LONG_PRESS, now);
                else if (input[i] == 'd' || input[i] == 'u') {
                    printf("[RAW BUTTON] %s\n", input[i] == 'd' ? "DOWN" : "UP");
                    button_edge(&app.button, input[i] == 'd', now);
                } else
                    puts("Use d, u, s, l or q; time advances automatically.");
            }
        }
#endif
    }
    dispatch(&app, EVENT_SHUTDOWN, now);
#ifdef FOCUSLIGHT_HARDWARE
    if (gpio_close(&gpio) < 0) {
        perror("GPIO shutdown");
        status = 1;
    }
#endif
    if (timer_arm_at(tfd, 0) == -1) {
        perror("timerfd disarm");
        status = 1;
    }
    close(tfd);
    close(sigfd);
#ifdef FOCUSLIGHT_HARDWARE
    if (status == 0) puts("FocusLight stopped. All GPIO outputs driven LOW before release.");
    else fputs("FocusLight stopped with an error; check GPIO state.\n", stderr);
#else
    puts("FocusLight stopped. All logical outputs OFF.");
#endif
    return status;
}
