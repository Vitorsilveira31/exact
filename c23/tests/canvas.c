// Canvas gallery surfaces, redraws and post-action PNG / JPEG captures.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "canvas line %d: %s\n", __LINE__, #c);                                      \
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
static const char *property(int i, const char *key) {
    for (int j = 0; j < ex_style_count(i); ++j)
        if (!strcmp(ex_style_key(i, j), key)) return ex_style_value(i, j);
    CHECK(0);
    return "";
}
static void press(const char *id) { CHECK(ex_press(find(id))); }
static void snap(const char *id, const char *path, int width, int step) {
    press(id);
    int t = ex_capture_token(), n = ex_capture_node();
    int blank = strstr(path, "blank") != NULL;
    CHECK(t > 0 && n == find(blank ? "cap-blank" : "cap-annotate"));
    CHECK(!strcmp(ex_capture_path(), path));
    CHECK(ex_width(n) == width);
    if (!blank) {
        char value[24];
        snprintf(value, sizeof value, "%d", step);
        CHECK(!strcmp(property(n, "step"), value));
    }
    CHECK(!ex_capture_done(t - 1, width, 100, 1));
    CHECK(ex_capture_done(t, width * 2, 200, 2));
    CHECK(!ex_capture_token() && ex_capture_node() < 0 && !*ex_capture_path());
    CHECK(!ex_capture_done(t, width, 100, 1));
    char result[128];
    snprintf(result, sizeof result, "%s %dx200 @2 image/%s", path, width * 2,
             strstr(path, "jpg") ? "jpeg" : "png");
    shown("captured", result);
    shown("cap-file", path);
}
int main(void) {
    ex_init();
    for (int page = 1; page <= 6; ++page) {
        const int counts[] = {0, 8, 7, 5, 5, 7, 2};
        char button[] = "page-1";
        button[5] = '0' + page;
        press(button);
        int canvases = 0;
        for (int i = 0; i < ex_count(); ++i) {
            if (!ex_visible(i) || strcmp(ex_tag(i), "canvas")) continue;
            ++canvases;
            CHECK(!strcmp(property(i, "surface"), ex_id(i) + (page == 6 ? 4 : 3)));
            CHECK(ex_asset_size(i) > 8 && ex_asset_data(i) && !memcmp(ex_asset_data(i), "\x89PNG", 4));
        }
        CHECK(canvases == counts[page]);
        if (page == 1) {
            press("backdrop");
            CHECK(!strcmp(property(find("fx-arc"), "background-color"), "#000000"));
            press("backdrop");
        } else if (page == 2) {
            CHECK(!strcmp(property(find("fx-bitmap"), "bitmap-width"), "40"));
            CHECK(!strcmp(property(find("fx-bitmap"), "bitmap-height"), "25"));
        } else if (page == 3) {
            CHECK(ex_width(find("fx-resize")) == 90);
            press("step");
            CHECK(ex_width(find("fx-resize")) == 110);
            CHECK(!strcmp(property(find("fx-accumulate"), "step"), "1"));
        }
    }
    snap("capture-annotate", "app:/tmp/annotate-1.png", 150, 1);
    snap("capture-blank", "app:/tmp/blank.png", 150, 1);
    snap("capture-jpeg", "app:/tmp/annotate-1.jpg", 150, 1);
    // Contract reads observe the previous state. The canvas itself redraws before capture.
    snap("capture-turn", "app:/tmp/turn-1.png", 150, 2);
    snap("capture-resize", "app:/tmp/turn-2.png", 160, 3);
    snap("capture-rust", "app:/tmp/rust-3.png", 170, 4);
    snap("capture-rust-jpeg", "app:/tmp/rust-4.jpg", 170, 5);
    press("capture-refused");
    shown("captured", "NotAllowedError: write access requires app:/tmp/");
    CHECK(!ex_capture_token() && find("cap-file") < 0);
    press("capture-rust-refused");
    shown("captured", "NotAllowedError: write access requires app:/tmp/");
    press("capture-missing");
    shown("captured", "NotFoundError: no canvas of this surface is mounted");
    press("capture-blank");
    CHECK(ex_capture_done(ex_capture_token(), 0, 100, 1));
    shown("captured", "EncodingError: unable to capture the canvas");
    CHECK(!ex_capture_token() && find("cap-file") < 0);
    printf("Canvas Gallery, %d failures\n", errors);
    return errors != 0;
}
