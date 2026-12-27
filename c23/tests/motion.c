// The gallery owns the images and start conditions. Test their bytes and
// task transitions independently from platform animation clocks.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "motion line %d: %s\n", __LINE__, #c);                                      \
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
static void check_image(const char *id, const char *path) {
    int i = find(id);
    CHECK(i >= 0 && !strcmp(ex_tag(i), "image") && !strcmp(ex_text(i), path));
    CHECK(ex_width(i) == 64 && ex_height(i) == 64);
    char file[128];
    snprintf(file, sizeof file, "../apps/motion-gallery/%s", path);
    FILE *input = fopen(file, "rb");
    CHECK(input && ex_asset_size(i) > 0 && ex_asset_data(i));
    if (!input) return;
    for (int j = 0; j < ex_asset_size(i); ++j)
        CHECK(fgetc(input) == ex_asset_data(i)[j]);
    CHECK(fgetc(input) == EOF);
    fclose(input);
}
int main(void) {
    ex_init();
    CHECK(ex_ready() && ex_timer_count() == 1);
    check_image("fx-gif", "assets/spin.gif");
    check_image("fx-once", "assets/once.gif");
    check_image("fx-zero", "assets/zero.gif");
    check_image("fx-large", "assets/large.gif");
    check_image("fx-webp", "assets/twice.webp");
    check_image("fx-alpha", "assets/pulse.webp");
    check_image("fx-round", "assets/spin.gif");
    CHECK(ex_asset_data(find("fx-gif")) == ex_asset_data(find("fx-round")));
    CHECK(!strcmp(style(find("fx-round"), "object-fit"), "cover"));
    CHECK(ex_height(find("fx-spin") + 1) == 12 && ex_width(find("fx-spin") + 1) == 32);
    CHECK(!strcmp(style(find("fx-padded") + 1, "background-color"), "#16a34a"));
    CHECK(!strcmp(style(find("fx-blur") + 1, "filter"), "blur(4px)"));
    CHECK(ex_frame_count() == 20 && ex_frame_percent(13) == 40);
    CHECK(ex_timer_delay(0) == 1 && ex_timer_delay(1) == -1);
    CHECK(!ex_timer_fire(-1) && ex_timer_fire(0));
    CHECK(ex_timer_delay(0) == -1 && !ex_timer_fire(0));
    CHECK(!strcmp(style(find("fx-blur") + 1, "filter"), "blur(0px)"));
    CHECK(!strcmp(style(find("fx-padded") + 1, "filter"), "blur(0px) grayscale(1)"));
    CHECK(ex_press(find("page-2")));
    CHECK(find("fx-gif") == -1 && find("skeleton") >= 0);
    int bars = 0;
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(style(i, "animation"), "sweep 1200ms linear infinite")) ++bars;
    CHECK(bars == 36);
    CHECK(ex_press(find("page-1")));
    CHECK(find("fx-gif") >= 0 && find("skeleton") == -1 && ex_timer_delay(0) == -1);
    ex_init();
    CHECK(ex_timer_delay(0) == 1);
    printf("Motion gallery, %d failures\n", errors);
    return errors != 0;
}
