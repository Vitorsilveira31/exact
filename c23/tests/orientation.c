// Lock ownership cases from apps/orientation-fixture/test/drive.mjs.
// The physical screen and power manager are responsibilities of each host.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "orientation line %d: %s\n", __LINE__, #c);                                 \
            ++errors;                                                                                   \
        }                                                                                               \
    } while (0)
static int find(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(id, ex_id(i))) return i;
    return -1;
}
static void tap(const char *id, int expected) {
    if (!ex_press(find(id)) || ex_orientation() != expected) {
        fprintf(stderr, "tap %s: orientation %d expected %d\n", id, ex_orientation(), expected);
        ++errors;
    }
}
int main(void) {
    ex_init();
    CHECK(ex_ready() && !ex_orientation() && !ex_wake() && ex_dialog() == -1 && ex_modal() == -1);
    CHECK(!ex_can_back() && !ex_dismiss());
    tap("page-portrait", 3);
    tap("page-none", 0);
    tap("page-current", 31);
    tap("page-none", 0);
    tap("page-landscape", 12);
    tap("open-dialog", 12);
    CHECK(ex_wake() && ex_dialog() == find("dialog") && ex_can_back());
    CHECK(!ex_press(find("page-portrait")));
    tap("close-dialog", 12);
    CHECK(!ex_wake() && ex_dialog() == -1 && !ex_can_back());
    tap("page-portrait", 3);
    tap("open-sheet", 12);
    int sheet = ex_modal();
    CHECK(sheet >= 0 && !strcmp(ex_location(), "/sheet"));
    CHECK(!ex_press(find("page-any")));
    tap("sheet-none", 3);
    tap("sheet-landscape", 12);
    tap("open-over", 12);
    CHECK(ex_modal() >= 0 && ex_modal() != sheet);
    CHECK(!ex_press(find("close-sheet")));
    tap("close-over", 12);
    CHECK(ex_modal() == sheet);
    tap("close-sheet", 3);
    CHECK(ex_modal() == -1 && !strcmp(ex_location(), "/"));
    tap("page-none", 0);
    tap("root-portrait", 3);
    tap("open-landscape", 12);
    CHECK(find("page") == -1 && find("landscape-screen") >= 0);
    tap("landscape-back", 3);
    tap("page-any", 15);
    tap("page-portrait", 3);
    tap("side-landscape", -1);
    tap("side-none", 3);
    tap("page-sideways", 3);
    tap("open-dialog", 3);
    CHECK(ex_back() && !ex_wake() && !ex_can_back());
    tap("open-sheet", 12);
    CHECK(ex_back() && ex_orientation() == 3);
    ex_init();
    CHECK(!ex_orientation() && !ex_wake());
    printf("Orientation fixture, %d failures\n", errors);
    return errors != 0;
}
