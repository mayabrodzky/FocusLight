# FocusLight

Embedded Linux final project — Maya Brodzky

FocusLight is a physical focus-and-break timer running on a Raspberry Pi 5.
It uses a red LED to show the remaining focus time, a green LED to indicate a
break, a push button to control the timer, and a buzzer for audible alerts.

## Operation

- Short press: start a focus cycle, pause it, or resume it.
- Long press (2 seconds by default): reset an active or paused cycle to idle.
- Focus: the red LED gradually dims using software PWM (nominal 100 Hz).
- Break: the green LED turns on and the buzzer emits two short beeps.
- End of break: the system returns to idle and emits one long beep.
- Pause: the LED for the current phase blinks and remaining time is preserved.
- Demo configuration: **10 seconds of focus and 5 seconds of break**.
  An optional standard 25-minute / 5-minute profile is also included.

## Architecture

The application is written in C and uses a single-threaded event loop.
The state machine (IDLE, FOCUS, BREAK, PAUSED) is independent of physical GPIO.
Linux `poll` waits for the button events, timerfd and signalfd; the next
deadline is selected from the phase, button, LED, buzzer and PWM deadlines.
CLOCK_MONOTONIC is used for elapsed time. The program uses libgpiod 1.x
for GPIO and libxml2 for validated XML configuration.

| Directory / file | Purpose |
| --- | --- |
| [app](app/) | Application source, headers, configuration and tests |
| [package/focuslight](package/focuslight/) | Buildroot package recipe |
| Config.in, external.desc, external.mk | BR2_EXTERNAL integration |

Source modules are explained in [app/README.md](app/README.md).

## Hardware target

Raspberry Pi 5, RP1 GPIO controller (BCM numbering):

| Component | GPIO |
| --- | --- |
| Red LED | 18 |
| Green LED | 27 |
| Buzzer driver control | 17 |
| Push button | 23 |

The LEDs use current-limiting resistors. The buzzer is controlled through a
driver circuit with transistor and protection diode, not directly powered by
the GPIO pin. Verify wiring and component ratings before power is applied.

## Buildroot and installation

The target uses the course-provided Buildroot 2026.08 tree and
`trn_raspberrypi5_defconfig`. The project-specific patch, its base and
reproduction commands are in the separate
[FocusLight-Buildroot repository](https://github.com/mayabrodzky/FocusLight-Buildroot).

The package installs:
- `/usr/bin/focuslight`
- `/usr/bin/focuslight-gpio-check`
- `/etc/focuslight-demo.xml`
- `/etc/focuslight.xml`

## Running on the Raspberry Pi

After verifying the hardware with power disconnected, boot the target and
identify the RP1 GPIO chip with `gpiodetect` and `gpioinfo`. Use the chip
that matches the hardware; its number is not assumed to be constant.
In the tested setup, the chip was `/dev/gpiochip0`.

```sh
focuslight-gpio-check /dev/gpiochip0
focuslight /dev/gpiochip0 /etc/focuslight-demo.xml
```

Use the physical button for operation and Ctrl+C for orderly shutdown.
The program is intentionally started manually, not automatically during boot.
Logs and state transitions are printed to the terminal for the demonstration.

## Testing

Host simulation, unit tests and mock-hardware integration tests are documented
in [app/README.md](app/README.md). All 59 automated scenarios passed during
the project review. Physical testing on the Raspberry Pi 5 also confirmed
focus/break transitions, button controls, LED behavior, audible alerts and
orderly shutdown with the demo configuration.

The application is designed for responsive, non-blocking operation, but
ordinary Linux scheduling and terminal output can introduce timing jitter.
The nominal PWM frequency and response times are not hard real-time guarantees.
Cleanup on SIGINT/SIGTERM attempts to drive the acquired outputs LOW before
releasing them; forced termination or hardware faults are not covered by
this guarantee.
