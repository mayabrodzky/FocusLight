#include "button.h"
#include <assert.h>
#include <stdio.h>

static Button fresh(void)
{
    Button b;
    button_init(&b, 30, 2000, false);
    return b;
}

static void test_short(void)
{
    Button b = fresh();
    assert(button_next_deadline(&b) == 0);
    button_edge(&b, true, 100);
    assert(button_next_deadline(&b) == 130);
    assert(button_update(&b, 129) == BUTTON_NONE && !b.stable_down);
    assert(button_update(&b, 130) == BUTTON_NONE && b.stable_down);
    assert(button_next_deadline(&b) == 2130);
    button_edge(&b, false, 300);
    assert(button_update(&b, 329) == BUTTON_NONE);
    assert(button_update(&b, 330) == BUTTON_SHORT_PRESS);
    assert(button_update(&b, 5000) == BUTTON_NONE);
    puts("PASS: short press emitted once on stable release");
}

static void test_bounce_both_edges(void)
{
    Button b = fresh();
    button_edge(&b, true, 100);
    button_edge(&b, false, 105);
    button_edge(&b, true, 110);
    button_edge(&b, false, 120);
    button_edge(&b, true, 125);
    assert(button_update(&b, 154) == BUTTON_NONE && !b.stable_down);
    assert(button_update(&b, 155) == BUTTON_NONE && b.stable_down);
    button_edge(&b, false, 250);
    button_edge(&b, true, 255);
    button_edge(&b, false, 265);
    assert(button_update(&b, 294) == BUTTON_NONE && b.stable_down);
    assert(button_update(&b, 295) == BUTTON_SHORT_PRESS);
    assert(button_update(&b, 1000) == BUTTON_NONE);
    puts("PASS: bounce on both edges yields only one short press");
}

static void test_glitch(void)
{
    Button b = fresh();
    button_edge(&b, true, 100);
    button_edge(&b, false, 120);
    assert(button_next_deadline(&b) == 0);
    assert(button_update(&b, 10000) == BUTTON_NONE);
    puts("PASS: transient pulse shorter than debounce is rejected");
}

static void test_long(void)
{
    Button b = fresh();
    button_edge(&b, true, 100);
    assert(button_update(&b, 130) == BUTTON_NONE);
    assert(button_update(&b, 2129) == BUTTON_NONE);
    assert(button_update(&b, 2130) == BUTTON_LONG_PRESS);
    assert(button_next_deadline(&b) == 0);
    assert(button_update(&b, 3000) == BUTTON_NONE);
    button_edge(&b, false, 3000);
    assert(button_update(&b, 3030) == BUTTON_NONE);
    assert(button_next_deadline(&b) == 0);
    puts("PASS: long press emitted at threshold; release ignored");
}

static void test_boundary(void)
{
    Button b = fresh();
    button_edge(&b, true, 100);
    button_update(&b, 130);
    button_edge(&b, false, 2099);
    assert(button_update(&b, 2129) == BUTTON_SHORT_PRESS);
    b = fresh();
    button_edge(&b, true, 100);
    button_update(&b, 130);
    button_edge(&b, false, 2100);
    assert(button_update(&b, 2130) == BUTTON_LONG_PRESS);
    assert(button_update(&b, 2200) == BUTTON_NONE);
    puts("PASS: precise short/long boundary based on debounced duration");
}

static void test_held_at_startup(void)
{
    Button b;
    button_init(&b, 30, 2000, true);
    assert(button_update(&b, 5000) == BUTTON_NONE);
    button_edge(&b, false, 6000);
    assert(button_update(&b, 6030) == BUTTON_NONE);
    button_edge(&b, true, 7000);
    button_update(&b, 7030);
    button_edge(&b, false, 7200);
    assert(button_update(&b, 7230) == BUTTON_SHORT_PRESS);
    puts("PASS: held button at boot does not produce a phantom event");
}

static void test_release_bounce_at_threshold(void)
{
    Button b = fresh();
    button_edge(&b, true, 100);
    button_update(&b, 130);
    button_edge(&b, false, 2120);
    assert(button_update(&b, 2130) == BUTTON_NONE);
    button_edge(&b, true, 2135);
    assert(button_update(&b, 2135) == BUTTON_LONG_PRESS);
    button_edge(&b, false, 2200);
    assert(button_update(&b, 2230) == BUTTON_NONE);
    puts("PASS: release bounce at threshold does not create two events");
}

static void test_duplicate_and_repeated(void)
{
    Button b = fresh();
    for (uint64_t start = 100; start <= 1100; start += 500) {
        button_edge(&b, true, start);
        button_edge(&b, true, start + 10);
        assert(button_next_deadline(&b) == start + 30);
        button_update(&b, start + 30);
        button_edge(&b, false, start + 100);
        button_edge(&b, false, start + 120);
        assert(button_update(&b, start + 130) == BUTTON_SHORT_PRESS);
    }
    puts("PASS: repeated notifications ignored; distinct presses accepted");
}

int main(void)
{
    test_short();
    test_bounce_both_edges();
    test_glitch();
    test_long();
    test_boundary();
    test_held_at_startup();
    test_release_bounce_at_threshold();
    test_duplicate_and_repeated();
    puts("8/8 button test scenarios passed.");
    return 0;
}
