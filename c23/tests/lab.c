// Exercise the original mixed-language example with C handlers only.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "lab line %d: %s\n", __LINE__, #c);                                         \
            ++errors;                                                                                   \
        }                                                                                               \
    } while (0)
static int find(const char *id) {
    int at = -1;
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id)) {
            CHECK(at < 0);
            at = i;
        }
    return at;
}
static void shown(const char *id, const char *text) { CHECK(!strcmp(ex_text(find(id)), text)); }
int main(void) {
    ex_init();
    CHECK(ex_ready() && ex_timer_count() == 1 && ex_timer_delay(0) == 250);
    shown("ts-version", "Not run yet");
    shown("rust-version", "Not run yet");
    shown("rust-executor", "Executor: waiting");
    shown("rust-constants", "Baked through Rust: Rust v13 × 2");
    CHECK(find("run-ts") == -1 && find("run-rust") == -1);
    CHECK(ex_timer_fire(0));
    shown("ts-version", "TS v13");
    shown("rust-version", "Rust v13");
    shown("ts-result", "1 → 4");
    shown("rust-result", "1 → 2");
    shown("rust-executor", "Executor: Native");
    CHECK(ex_timer_delay(0) == 250 && ex_timer_fire(0));
    CHECK(ex_press(find("toggle-live")));
    CHECK(ex_input(find("note"), "Um café"));
    CHECK(ex_press(find("increment")));
    CHECK(ex_timer_fire(0));
    shown("counter", "Counter: 2");
    shown("ts-result", "1 → 4");
    shown("rust-result", "1 → 2");
    CHECK(ex_press(find("run-ts")));
    shown("ts-result", "2 → 8");
    shown("rust-result", "1 → 2");
    CHECK(ex_press(find("run-rust")));
    shown("rust-result", "2 → 4");
    shown("note", "Um café");
    CHECK(ex_press(find("toggle-live")));
    CHECK(ex_press(find("increment")));
    CHECK(ex_timer_fire(0));
    shown("ts-result", "3 → 12");
    shown("rust-result", "3 → 6");
    CHECK(ex_press(find("reset")));
    shown("note", "Keep this note through a reload");
    CHECK(ex_timer_fire(0));
    shown("rust-result", "1 → 2");
    ex_init();
    shown("ts-version", "Not run yet");
    CHECK(!ex_timer_fire(1));
    printf("Update Lab, %d failures\n", errors);
    return errors != 0;
}
