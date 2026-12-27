// Compare flow bands and geometry with the original Textflow scene data.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "flow line %d: %s\n", __LINE__, #c);                                        \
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
static void check_band(int text, double width, double y) {
    int n = ex_flow_line(text, 0, y, width, 24.75);
    CHECK(n >= 0 && n <= 15);
    for (int i = 0; i < n; ++i) {
        CHECK(ex_flow_left(i) >= 0 && ex_flow_left(i) < ex_flow_right(i));
        CHECK(ex_flow_right(i) <= width && (!i || ex_flow_right(i - 1) < ex_flow_left(i)));
    }
}
int main(void) {
    ex_init();
    CHECK(ex_ready() && ex_timer_delay(0) == 16);
    CHECK(ex_viewport(960, 900, 0, EX_FINE));
    int orb = find("orb-1"), prose = find("drag-prose");
    CHECK(ex_width(prose) == 656 && ex_height(prose) == 480);
    CHECK(ex_event_mask(orb) == EX_PAN);
    CHECK(ex_flow_line(prose, 0, 90, 656, 25) == 2);
    CHECK(ex_flow_right(0) == 132 && ex_flow_left(1) == 252);
    CHECK(ex_flow_line(prose, 0, 0, 656, 20) == 1 && ex_flow_right(0) == 656);
    CHECK(ex_flow_line(orb, 0, 0, 656, 25) == -1);
    CHECK(ex_pointer(orb, EX_PAN, 30, -5));
    EQ(style(orb, "left"), "170px");
    EQ(style(orb, "top"), "47px");
    CHECK(ex_pointer(orb, EX_PAN, -1000, 1000));
    EQ(style(orb, "left"), "0px");
    EQ(style(orb, "top"), "376px");
    CHECK(ex_press(find("appearance")) && ex_dark(orb, 0));
    CHECK(ex_press(find("appearance")) && !ex_dark(orb, 1));
    CHECK(ex_press(find("scene-orbs")) && !ex_pointer(orb, EX_PAN, 1, 1));
    int drift = find("drift-1");
    EQ(style(drift, "left"), "395.84210487px");
    CHECK(find("drift-6") > 0 && find("drift-7") < 0);
    ex_set_time(15000);
    CHECK(ex_timer_fire(0) && strcmp(style(drift, "left"), "395.84210487px"));
    ex_set_time(60000);
    CHECK(ex_timer_fire(0));
    EQ(style(drift, "left"), "395.84210487px");
    CHECK(ex_press(find("scene-dancer")));
    int arm = find("dancer-upper-arm-left");
    CHECK(arm > 0 && find("dancer-skirt") > 0);
    CHECK(!strncmp(style(arm, "shape-outside"), "polygon(", 8));
    CHECK(!strncmp(style(arm, "clip-path"), "path('M ", 8));
    for (int y = 0; y < 456; y += 12)
        check_band(find("dancer-prose"), 656, y);
    CHECK(ex_press(find("scene-ball")));
    CHECK(ex_press(find("pause")));
    char old[64];
    snprintf(old, sizeof old, "%s", style(find("ball"), "left"));
    ex_set_time(61000);
    CHECK(ex_timer_fire(0));
    EQ(style(find("ball"), "left"), old);
    CHECK(ex_press(find("pause")));
    ex_set_time(62000);
    CHECK(ex_timer_fire(0));
    CHECK(strcmp(style(find("ball"), "left"), old));
    CHECK(ex_press(find("scene-polygon")));
    CHECK(ex_flow_line(find("polygon-prose"), 0, 190, 656, 20) == 2);
    CHECK(ex_flow_left(1) == 520);
    CHECK(ex_press(find("scene-editorial")));
    CHECK(ex_flow_line(find("editorial-right"), 344, 210, 312, 24) == 1);
    CHECK(ex_flow_left(0) > 70);
    CHECK(ex_viewport(390, 844, 0, EX_COARSE));
    CHECK(ex_width(find("editorial-right")) == 326);
    CHECK(ex_press(find("scene-article")));
    CHECK(ex_press(find("type-size")));
    CHECK(ex_font_size(find("article-second")) == 19);
    CHECK(ex_flow_line(find("article-second"), 0, 322, 326, 29) == 1 && ex_flow_right(0) < 200);
    printf("Textflow, %d failures\n", errors);
    return errors != 0;
}
