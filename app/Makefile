CC ?= gcc
PKG_CONFIG ?= pkg-config
XML_CFLAGS ?= $(shell $(PKG_CONFIG) --cflags libxml-2.0)
XML_LIBS ?= $(shell $(PKG_CONFIG) --libs libxml-2.0)
CPPFLAGS += -Iinclude
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -Werror -O2

CORE = src/fsm.c src/config.c
RUNTIME = src/timer.c src/buzzer.c src/led.c src/button.c
HEADERS = $(wildcard include/*.h)

.PHONY: all test test-runtime clean
all: build/focuslight-demo build/focuslight-virtual

build:
	mkdir -p $@

build/focuslight-demo: src/main.c $(CORE) $(RUNTIME) $(HEADERS) | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(XML_CFLAGS) src/main.c $(CORE) $(RUNTIME) -o $@ $(XML_LIBS)

build/focuslight-virtual: src/demo.c $(CORE) $(HEADERS) | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(XML_CFLAGS) src/demo.c $(CORE) -o $@ $(XML_LIBS)

build/test_fsm: tests/test_fsm.c src/fsm.c include/fsm.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_fsm.c src/fsm.c -o $@

build/test_config: tests/test_config.c src/config.c include/config.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(XML_CFLAGS) tests/test_config.c src/config.c -o $@ $(XML_LIBS)

build/test_timing: tests/test_timing.c src/fsm.c $(RUNTIME) $(HEADERS) | build
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_timing.c src/fsm.c $(RUNTIME) -o $@

build/test_button: tests/test_button.c src/button.c include/button.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_button.c src/button.c -o $@

test: build/test_fsm build/test_config build/test_timing build/test_button
	./build/test_fsm
	./build/test_config
	./build/test_timing
	./build/test_button

test-runtime: build/focuslight-demo
	python3 tests/test_runtime.py

clean:
	rm -rf build

# Cross-compile the read-only diagnostic using Buildroot's target compiler.
# The XML dependency is not needed for this target.
CROSS_CC ?= $(HOME)/rpi-buildroot-2026.08/output/host/bin/aarch64-linux-gcc
.PHONY: gpio-check
gpio-check: build/focuslight-gpio-check

build/focuslight-gpio-check: src/gpio_check.c src/gpio.c include/gpio.h | build
	$(CROSS_CC) $(CPPFLAGS) $(CFLAGS) src/gpio_check.c src/gpio.c -o $@ -lgpiod

.PHONY: test-gpio-mock
test-gpio-mock: build/test_gpio_mock
	./build/test_gpio_mock

build/test_gpio_mock: tests/test_gpio_mock.c tests/mock/gpiod.h src/gpio.c include/gpio.h | build
	$(CC) $(CPPFLAGS) -Itests/mock $(CFLAGS) tests/test_gpio_mock.c src/gpio.c -o $@

.PHONY: test-pwm
test-pwm: build/test_pwm
	./build/test_pwm

build/test_pwm: tests/test_pwm.c src/pwm.c include/pwm.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_pwm.c src/pwm.c -o $@

# This target is used by the Buildroot package and is not part of host 'all'.
.PHONY: target
target: build/focuslight

GPIOD_CFLAGS ?=
GPIOD_LIBS ?= -lgpiod
build/focuslight: src/main.c $(CORE) $(RUNTIME) src/gpio.c src/pwm.c $(HEADERS) | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(XML_CFLAGS) $(GPIOD_CFLAGS) -DFOCUSLIGHT_HARDWARE src/main.c $(CORE) $(RUNTIME) src/gpio.c src/pwm.c -o $@ $(LDFLAGS) $(XML_LIBS) $(GPIOD_LIBS)

.PHONY: test-hardware-runtime
test-hardware-runtime: build/focuslight-hardware-mock
	python3 tests/test_hardware_runtime.py

build/focuslight-hardware-mock: src/main.c $(CORE) $(RUNTIME) tests/mock_gpio_runtime.c src/pwm.c $(HEADERS) | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(XML_CFLAGS) -DFOCUSLIGHT_HARDWARE src/main.c $(CORE) $(RUNTIME) tests/mock_gpio_runtime.c src/pwm.c -o $@ $(XML_LIBS)
