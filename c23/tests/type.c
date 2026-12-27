// Use the original Variable Type poster and pad. Keep device coordinates
// in CSS pixels, including the handle's inset.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "type line %d: %s\n", __LINE__, #c);                                        \
            ++errors;                                                                                   \
        }                                                                                               \
    } while (0)
#define EQ(a, b) CHECK(!strcmp((a), (b)))
static int find(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id)) return i;
    return -1;
}
static const char *style(int i, const char *key) {
    for (int j = 0; j < ex_style_count(i); ++j)
        if (!strcmp(ex_style_key(i, j), key)) return ex_style_value(i, j);
    return "";
}
int main(void) {
    ex_init();
    CHECK(ex_ready() && ex_wants_viewport());
    CHECK(ex_face_count() == 1 && ex_face_data(0) && ex_face_size(0) > 32000);
    EQ(ex_face_name(0), "Roboto Flex");
    int pad = find("pad"), row = find("row-0"), handle = find("handle"), poster = ex_parent(row);
    CHECK(ex_event_mask(pad) == 31 && ex_event_mask(poster) == 13);
    CHECK(ex_absolute(pad) && !ex_inset(pad) && ex_inset(poster));
    EQ(ex_role(pad), "slider");
    EQ(style(pad, "aria-valuetext"), "Width 100%, weight 918");
    EQ(style(row, "font-weight"), "918");
    CHECK(!strncmp(ex_text(row), "CT EXACT", 9));
    CHECK(!strncmp(ex_text(find("row-3")), "EXACT", 5));
    CHECK(ex_width(handle) == 46 && ex_height(handle) == 46);
    CHECK(ex_pointer(pad, EX_MOVE, 23, 23));
    EQ(style(row, "font-weight"), "918");
    CHECK(ex_pointer(pad, EX_DOWN, 23, 23));
    EQ(style(row, "font-weight"), "1000");
    EQ(style(row, "font-stretch"), "50%");
    EQ(style(row, "transition"), "none");
    EQ(style(handle, "translate"), "0px 0px");
    CHECK(ex_pointer(pad, EX_MOVE, 160, 150));
    EQ(style(pad, "aria-valuetext"), "Width 150%, weight 100");
    EQ(style(handle, "translate"), "116px 92px");
    CHECK(ex_pointer(pad, EX_CANCEL, 160, 150));
    CHECK(ex_pointer(pad, EX_MOVE, 23, 23));
    EQ(style(row, "font-weight"), "100");
    CHECK(ex_key(pad, "Home", 0) && ex_key(pad, "ArrowLeft", 1));
    EQ(style(pad, "aria-valuetext"), "Width 90%, weight 944");
    CHECK(ex_pointer(poster, EX_DOWN, 13, 5));
    EQ(style(row, "font-variation-settings"), "'slnt' -10");
    EQ(style(row, "font-weight"), "1000");
    CHECK(ex_pointer(poster, EX_UP, 13, 5));
    EQ(style(row, "font-weight"), "944");
    CHECK(!ex_pointer(row, EX_UP, 13, 5) && !ex_key(poster, "Home", 0));
    CHECK(ex_viewport(1024, 768, 1, EX_FINE));
    EQ(style(find("root"), "padding"), "24px");
    EQ(style(row, "animation"), "none");
    CHECK(find("row-12") == -1);
    CHECK(!ex_viewport(0, 10, 1, EX_COARSE));
    CHECK(ex_viewport(390, 844, 0, EX_COARSE));
    CHECK(find("row-12") >= 0 && strstr(style(row, "animation"), "slide 40s linear"));
    CHECK(strstr(style(find("row-1"), "animation"), "reverse"));
    printf("Variable Type, %d failures\n", errors);
    return errors != 0;
}
