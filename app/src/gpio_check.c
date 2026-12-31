#include "gpio.h"
#include <stdio.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s /dev/gpiochipN\n", argv[0]);
        return 2;
    }
    puts("FocusLight GPIO inspection only; no pins are requested or driven.");
    if (gpio_inspect(argv[1]) < 0) {
        perror("GPIO inspection");
        return 1;
    }
    puts("GPIO mapping recognised. A separate wiring check is still required.");
    return 0;
}
