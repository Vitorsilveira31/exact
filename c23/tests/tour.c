// Drive the original Type Tour screens, named routes and font weights.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "tour line %d: %s\n", __LINE__, #c);                                        \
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
static void route(const char *path, const char *id) {
    CHECK(!strcmp(ex_location(), path));
    CHECK(find(id) >= 0);
}
int main(void) {
    ex_init();
    CHECK(ex_ready());
    route("/", "lock-screen");
    CHECK(ex_face_count() == 7);
    int weights[] = {400, 400, 500, 600, 700, 600, 700};
    for (int j = 0; j < 7; ++j) {
        CHECK(ex_face_weight(j) == weights[j]);
        CHECK(ex_face_italic(j) == (j == 1));
        CHECK(!strcmp(ex_face_name(j), j < 5 ? "Exposure Sans" : "Exciting Lilt"));
        CHECK(ex_face_data(j) && ex_face_size(j) > 60000);
    }
    press("notification-nico");
    route("/messages/nico", "thread-screen");
    press("thread-back");
    route("/", "lock-screen");
    press("lock-clock");
    route("/home", "home-screen");
    press("dock-settings");
    route("/settings", "settings-screen");
    CHECK(!ex_checked(find("toggle-airplane")) && ex_checked(find("toggle-bluetooth")));
    press("toggle-airplane");
    press("toggle-bluetooth");
    CHECK(ex_checked(find("toggle-airplane")) && !ex_checked(find("toggle-bluetooth")));
    CHECK(ex_input(find("date"), "2026-08-18"));
    CHECK(ex_input(find("time"), "16:00"));
    CHECK(ex_input(find("alarm"), "2026-08-19T06:20"));
    press("row-display");
    route("/settings/display", "display-screen");
    CHECK(ex_input(find("appearance"), "dark"));
    shown("appearance", "dark");
    int slider = find("text-size");
    CHECK(!strcmp(property(slider, "step"), "0.01"));
    CHECK(ex_input(slider, "1.25"));
    CHECK(!strcmp(property(slider, "value"), "1.25"));
    CHECK(!ex_input(slider, "NaN"));
    CHECK(!strcmp(property(slider, "value"), "1.25"));
    press("specimen-later");
    route("/settings", "settings-screen");
    shown("time", "16:00");
    shown("date", "2026-08-18");
    shown("alarm", "2026-08-19T06:20");
    press("home-bar");
    route("/home", "home-screen");
    press("dock-messages");
    route("/messages", "messages-list");
    const char *threads[] = {"nico", "crew", "mom", "james", "builds", "ortega"};
    for (int i = 0; i < 6; ++i) {
        char path[64], key[64];
        snprintf(path, sizeof path, "/messages/%s", threads[i]);
        snprintf(key, sizeof key, "conversation-%s", threads[i]);
        press(key);
        route(path, "thread-screen");
        CHECK(ex_input(find("composer"), "Olá"));
        CHECK(find("send") >= 0);
        if (i % 2)
            press("send");
        else
            CHECK(ex_submit(find("composer")));
        shown("composer", "");
        press("thread-back");
        route("/messages", "messages-list");
    }
    CHECK(ex_go("/settings/display"));
    press("specimen-install");
    route("/settings", "settings-screen");
    printf("Type Tour, %d failures\n", errors);
    return !!errors;
}
