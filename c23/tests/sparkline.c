// Expected quotes come from apps/sparkline/data/src/lib.rs, versions 0 and 1.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "market line %d: %s\n", __LINE__, #c);                                      \
            ++errors;                                                                                   \
        }                                                                                               \
    } while (0)
static int find(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id)) return i;
    return -1;
}
static const char *style(int i, const char *key) {
    for (int j = 0; j < ex_style_count(i); ++j)
        if (!strcmp(key, ex_style_key(i, j))) return ex_style_value(i, j);
    return "";
}
static int has_text(int i, const char *text) {
    if (i < 0) return 0;
    for (int j = i + 1; j < ex_count() && ex_parent(j) >= i; ++j)
        if (!strcmp(ex_text(j), text)) return 1;
    return 0;
}
int main(void) {
    ex_init();
    CHECK(ex_ready() && ex_frame_count() == 10);
    CHECK(!strcmp(ex_frame_name(0), "draw") && ex_frame_percent(0) == 0);
    CHECK(!strcmp(ex_frame_key(1), "stroke-dashoffset") && ex_frame_percent(1) == 100);
    CHECK(!strcmp(ex_frame_value(1), "0"));
    CHECK(!strcmp(ex_frame_name(9), "breatheStill") && ex_frame_percent(9) == 100);
    int first = find("row-c0");
    CHECK(has_text(first, "Voltaris0") && has_text(first, "VOL"));
    CHECK(has_text(first, "$113.41") && has_text(first, "-7.63%"));
    int line[40];
    char points[40][1024];
    for (int j = 0; j < 40; ++j) {
        char id[24];
        snprintf(id, sizeof id, "line-c%d", j);
        line[j] = find(id);
        CHECK(line[j] >= 0 && !strcmp(ex_tag(line[j]), "polyline"));
        int parent = ex_parent(line[j]);
        snprintf(id, sizeof id, "chart-c%d", j);
        CHECK(parent == find(id));
        snprintf(id, sizeof id, "row-c%d", j);
        CHECK(ex_parent(parent) == find(id));
        CHECK(ex_parent(find(id)) == find("rows"));
        const char *s = style(line[j], "points");
        snprintf(points[j], sizeof points[j], "%s", s);
        int pairs = 0;
        while (*s)
            if (*s++ == ',') ++pairs;
        CHECK(pairs == 48);
        CHECK(!strcmp(style(line[j], "animation"), "draw 600ms ease-out both"));
    }
    int freeze = find("freeze");
    CHECK(ex_press(freeze) && has_text(freeze, "Run"));
    CHECK(!strcmp(style(line[0], "animation"), "none"));
    CHECK(strstr(style(find("ring-c39"), "animation"), "infinite paused"));
    CHECK(ex_press(find("tick")));
    CHECK(has_text(first, "$112.70") && has_text(first, "-7.28%"));
    for (int j = 0; j < 40; ++j)
        CHECK((strcmp(points[j], style(line[j], "points")) != 0) == (j % 3 == 0));
    CHECK(ex_press(freeze) && has_text(freeze, "Freeze"));
    CHECK(!strcmp(style(line[0], "animation"), "draw 600ms ease-out both"));
    ex_init();
    for (int j = 0; j < 40; ++j)
        CHECK(!strcmp(points[j], style(line[j], "points")));
    printf("Sparkline, %d failures\n", errors);
    return errors != 0;
}
