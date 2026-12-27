// Seven Reflow scenes with reference dimensions from the original data source.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "reflow line %d: %s\n", __LINE__, #c);                                      \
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
static void press(const char *id) { CHECK(ex_press(find(id))); }
int main(void) {
    ex_init();
    CHECK(ex_ready() && ex_timer_delay(0) == 16 && ex_face_count() == 3);
    CHECK(ex_viewport(390, 950, 0, EX_COARSE));
    int prose = find("balls-prose");
    CHECK(ex_reflow_line(prose, 0, 12) == 0);
    CHECK(ex_reflow_line(prose, 0, 358) > 20);
    CHECK(ex_reflow_line(prose, 12, 358) == 0);
    CHECK(ex_reflow_line(prose, 99999, 358) == 0);
    int ball = find("ball-1");
    CHECK(ball > 0 && find("ball-3") > 0 && find("ball-4") < 0);
    EQ(style(ball, "left"), "40px");
    ex_set_time(800);
    CHECK(ex_timer_fire(0));
    EQ(style(ball, "left"), "89px");
    press("pause");
    ex_set_time(1600);
    CHECK(ex_timer_fire(0));
    EQ(style(ball, "left"), "89px");
    press("appearance");
    CHECK(ex_dark(ball, 0));
    press("scene-dragon");
    int dragon = find("dragon");
    CHECK(ex_width(dragon) == 296 && ex_height(dragon) == 185);
    EQ(style(dragon, "left"), "12px");
    EQ(style(dragon, "top"), "111px");
    CHECK(!strncmp(style(dragon, "clip-path"), "path('M ", 8));
    CHECK(strlen(style(dragon, "shape-outside")) > 1024);
    CHECK(ex_pointer(dragon, EX_PAN, 5, 20));
    EQ(style(dragon, "left"), "17px");
    EQ(style(dragon, "top"), "131px");
    for (int y = 0; y < 480; y += 12)
        check_band(find("dragon-prose"), 320, y);
    press("scene-wall");
    CHECK(ex_height(find("wall")) == 245082);
    CHECK(find("wall-0") > 0 && find("wall-6") > 0 && find("wall-7") < 0);
    CHECK(ex_scroll(find("wall-scroll"), 0, 12000));
    CHECK(find("wall-0") < 0 && find("wall-60") > 0);
    CHECK(!ex_scroll(find("wall-scroll"), 0, -1));
    press("scene-spread");
    CHECK(ex_height(find("spread-body")) == 2856 && ex_height(find("spread-quote")) == 258);
    CHECK(find("spread-0") > 0 && find("spread-1") < 0);
    CHECK(ex_viewport(1160, 930, 0, EX_FINE));
    CHECK(ex_height(find("spread-body")) == 816 && ex_width(find("spread-2")) == 316);
    CHECK(ex_height(find("spread-quote")) == 175 && find("spread-quote-text") > 0);
    press("scene-magazine");
    CHECK(ex_width(find("mag-3")) == 234 && ex_height(find("mag-3")) == 528);
    CHECK(ex_pointer(find("magazine-handle"), EX_PAN, -700, 0));
    CHECK(ex_width(find("magazine-page")) == 380 && find("mag-1") < 0);
    press("scene-masonry");
    CHECK(ex_width(find("col-3")) == 258);
    for (int i = 0; i < 36; ++i) {
        char key[24];
        snprintf(key, sizeof key, "card-%d", i);
        CHECK(find(key) > 0);
    }
    press("shuffle");
    press("scene-wall");
    CHECK(find("wall-0") > 0 && ex_height(find("wall")) != 75644);
    CHECK(ex_scroll(find("wall-scroll"), 0, 12154));
    CHECK(find("wall-182") > 0 && find("wall-181") < 0);
    press("scene-ascii");
    CHECK(find("row-0") > 0 && find("row-31") > 0 && find("row-32") < 0);
    char row[804];
    snprintf(row, sizeof row, "%s", ex_text(find("row-15")));
    press("ascii-naive");
    CHECK(strcmp(row, ex_text(find("row-15"))));
    press("ascii-measured");
    EQ(row, ex_text(find("row-15")));
    press("pause");
    ex_set_time(2400);
    CHECK(ex_timer_fire(0));
    CHECK(strcmp(row, ex_text(find("row-15"))));
    printf("Reflow, %d failures\n", errors);
    return errors != 0;
}
