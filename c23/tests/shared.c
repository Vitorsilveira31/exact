// Shared photos, navigation, independently mounted media and counters.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "shared line %d: %s\n", __LINE__, #c);                                      \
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
static void picture(const char *id, const char *asset) {
    shown(id, asset);
    int img = find(id);
    CHECK(ex_asset_size(img) > 64000 && ex_asset_data(img) && ex_asset_data(img)[0] == 0xff &&
          ex_asset_data(img)[1] == 0xd8);
}
static int list(void) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && ex_list_end(i)) return i;
    CHECK(0);
    return -1;
}
int main(void) {
    ex_init();
    CHECK(ex_ready());
    picture("thumb-p1", "assets/north-shore.jpg");
    picture("thumb-p12", "assets/last-light.jpg");
    press("open-p1");
    picture("large", "assets/north-shore.jpg");
    press("ahead-n");
    picture("large", "assets/winter-ridge.jpg");
    press("prev");
    picture("large", "assets/alpine-water.jpg");
    CHECK(!strcmp(property(find("large"), "sharedElement"), "grid-p3"));
    press("close");
    press("tab-list");
    int l = list();
    CHECK(ex_list_count(l) == 200 && ex_list_offset(l, 200) == 15200);
    for (int j = 0; j < 200; ++j) {
        CHECK(ex_list_bind(l, j));
        char id[32];
        snprintf(id, sizeof id, "row-p%d", j + 1);
        CHECK(!strcmp(ex_id(l + 1), id));
        CHECK(!strcmp(ex_list_key(l, j), id + 4));
        CHECK(ex_asset_size(l + 2) > 64000);
    }
    press("row-p200");
    press("back-n");
    picture("large", "assets/north-shore.jpg");
    press("close");
    CHECK(!strcmp(ex_effect_kind(), "scrollIntoView"));
    CHECK(strstr(ex_effect_args(), "\"key\":\"p175\""));
    ex_effect_pop();
    press("tab-cards");
    press("card-c2");
    CHECK(!strcmp(property(find("card-detail"), "sharedElement"), "card-c2"));
    press("close-card");
    press("tab-tasks");
    press("task-t2");
    CHECK(!strcmp(ex_label(find("task-t2")), "Undo Charge batteries"));
    press("task-t2");
    CHECK(!strcmp(ex_label(find("task-t2")), "Finish Charge batteries"));
    press("tab-zoom");
    press("zoom-open-p6");
    picture("zoom-large", "assets/last-light.jpg");
    CHECK(!strcmp(ex_location(), "/photo/p6"));
    press("zoom-close");
    press("tab-routes");
    press("go-camera");
    CHECK(!strcmp(property(find("camera"), "view-transition-new"), "fade-in 180ms ease-out both"));
    press("camera-close");
    press("go-detail");
    press("go-scanner");
    CHECK(find("scanner") >= 0);
    press("route-back");
    CHECK(find("detail") >= 0);
    press("route-back");
    press("go-plain");
    CHECK(find("plain") >= 0);
    CHECK(ex_back());
    press("tab-player");
    int video = find("player-video");
    CHECK(ex_asset_size(video) > 400000 && ex_video_event(video, EX_LOADEDMETADATA, 0, ""));
    CHECK(ex_video_event(video, EX_TIMEUPDATE, 42.25, ""));
    press("player-count");
    press("player-open");
    shown("player-count", "Count 1");
    CHECK(!strcmp(property(find("player"), "portal"), "detail-player"));
    press("watch-back");
    CHECK(!strcmp(property(find("player"), "portal"), "card-player"));
    press("player-remove");
    CHECK(find("player-count") == -1);
    press("player-remove");
    shown("player-count", "Count 0");
    press("tab-flight");
    press("flier-count");
    press("flight-open");
    CHECK(!strcmp(property(find("flier"), "portal"), "flight-detail"));
    press("flight-back");
    shown("flier-count", "Count 1");
    shown("player-count", "Count 0");
    printf("Shared Elements, %d failures\n", errors);
    return !!errors;
}
