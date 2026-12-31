# Application

C11 application with a portable state machine and Linux userspace runtime.

## Modules

| File | Responsibility |
| --- | --- |
| main.c | Event loop, initialization, deadlines and cleanup |
| fsm.c | State transitions and remaining-time logic |
| button.c | Debounce and short/long press detection |
| config.c | XML parsing, field validation and configuration |
| timer.c | Monotonic time and timerfd |
| led.c | Output snapshot and pause blinking |
| pwm.c | Software PWM deadlines |
| buzzer.c | Non-blocking beep sequence |
| gpio.c | libgpiod 1.x line handling |
| gpio_check.c | Read-only GPIO identification diagnostic |
| demo.c | Virtual-time demonstration |

Headers are in `include/`, XML profiles in `config/`, and tests in `tests/`.

## Host build and automated tests

Requirements: Linux, a C compiler, GNU Make, pkg-config, libxml2 development
files, and Python 3 (for integration tests only). libgpiod is not required
for host mock tests.

Run from this directory:

```sh
make
make test
make test-runtime
make test-gpio-mock
make test-pwm
make test-hardware-runtime
```

| Test suite | Scenarios |
| --- | ---: |
| FSM | 6 |
| XML configuration | 21 |
| Timing and outputs | 5 |
| Button | 8 |
| Real-process simulation | 5 |
| Mock GPIO | 6 |
| PWM | 4 |
| Hardware-runtime mock | 4 |
| Total | 59 |

Invalid XML cases deliberately print errors. Mock tests do not establish
electrical safety or physical timing.

## Host demonstration

```sh
./build/focuslight-demo config/demo.xml
```

Type d (button down), u (button up), s (direct short press), l (direct long
press), or q (exit), followed by Enter. Ctrl+C also stops the application.
The physical target does not use keyboard input for button events.

The application is cross-compiled and installed by the Buildroot recipe;
the host executables are not deployed to the target. See the main README
and the separate Buildroot repository for integration instructions.
