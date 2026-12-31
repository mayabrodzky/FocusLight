################################################################################
#
# focuslight
#
################################################################################

FOCUSLIGHT_VERSION = 1.0
FOCUSLIGHT_SITE = $(BR2_EXTERNAL_FOCUSLIGHT_PATH)/app
FOCUSLIGHT_SITE_METHOD = local
FOCUSLIGHT_DEPENDENCIES = libgpiod libxml2

# Always compile in the independent Buildroot build directory with target tools.
# This recipe deliberately avoids reusing any host demo binaries.
define FOCUSLIGHT_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CPPFLAGS) $(TARGET_CFLAGS) \
		-std=c11 -Wall -Wextra -Wpedantic -Werror \
		-DFOCUSLIGHT_HARDWARE -I$(@D)/include \
		-I$(STAGING_DIR)/usr/include/libxml2 \
		$(@D)/src/main.c $(@D)/src/fsm.c $(@D)/src/config.c \
		$(@D)/src/timer.c $(@D)/src/buzzer.c $(@D)/src/led.c \
		$(@D)/src/button.c $(@D)/src/gpio.c $(@D)/src/pwm.c \
		-o $(@D)/focuslight-target $(TARGET_LDFLAGS) -lxml2 -lgpiod
	$(TARGET_CC) $(TARGET_CPPFLAGS) $(TARGET_CFLAGS) \
		-std=c11 -Wall -Wextra -Wpedantic -Werror -I$(@D)/include \
		$(@D)/src/gpio_check.c $(@D)/src/gpio.c \
		-o $(@D)/focuslight-gpio-check-target $(TARGET_LDFLAGS) -lgpiod
endef

define FOCUSLIGHT_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/focuslight-target $(TARGET_DIR)/usr/bin/focuslight
	$(INSTALL) -D -m 0755 $(@D)/focuslight-gpio-check-target $(TARGET_DIR)/usr/bin/focuslight-gpio-check
	$(INSTALL) -D -m 0644 $(@D)/config/standard.xml $(TARGET_DIR)/etc/focuslight.xml
	$(INSTALL) -D -m 0644 $(@D)/config/demo.xml $(TARGET_DIR)/etc/focuslight-demo.xml
endef

$(eval $(generic-package))
