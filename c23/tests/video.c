// Media state, time labels, deferred seeks and responsive layout. This
// supplies controlled decoder events and never contacts a remote server.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "video line %d: %s\n", __LINE__, #c);                                       \
            ++errors;                                                                                   \
        }                                                                                               \
    } while (0)
#define EQ(a, b) CHECK(!strcmp((a), (b)))
static int find(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id)) return i;
    return -1;
}
static int label(const char *text) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_text(i), text)) return 1;
    return 0;
}
static const char *style(int i, const char *key) {
    for (int j = 0; j < ex_style_count(i); ++j)
        if (!strcmp(ex_style_key(i, j), key)) return ex_style_value(i, j);
    return "";
}
static void tap(const char *id) { CHECK(ex_press(find(id))); }
int main(void) {
    ex_init();
    CHECK(ex_ready() && ex_wants_viewport());
    CHECK(ex_timer_count() == 1 && ex_timer_delay(0) == 100);
    int video = find("video"), select = find("source"), note = find("note"),
        fill = find("progress-fill");
    EQ(ex_tag(video), "video");
    EQ(ex_tag(select), "select");
    EQ(ex_text(video), "assets/motion.mp4");
    CHECK(ex_asset_size(video) > 400000 && !memcmp(ex_asset_data(video) + 4, "ftyp", 4));
    EQ(style(video, "muted"), "true");
    EQ(style(video, "paused"), "false");
    CHECK(label("Pause") && label("-0:00"));
    tap("toggle");
    CHECK(label("Play") && !label("Pause"));
    CHECK(ex_video_event(video, EX_PLAY, 0, NULL));
    CHECK(label("Pause"));
    CHECK(ex_video_event(video, EX_PAUSE, 0, NULL));
    CHECK(label("Play"));
    CHECK(ex_video_event(video, EX_DURATIONCHANGE, 80, NULL));
    CHECK(ex_video_event(video, EX_TIMEUPDATE, 20, NULL));
    EQ(style(fill, "width"), "25%");
    CHECK(label("0:20") && label("-1:00"));
    ex_set_time(200);
    tap("forward");
    ex_set_time(300);
    tap("forward");
    CHECK(label("0:40"));
    ex_set_time(800);
    CHECK(ex_timer_fire(0));
    EQ(style(video, "currentTime"), "0");
    ex_set_time(801);
    CHECK(ex_timer_fire(0));
    EQ(style(video, "currentTime"), "40");
    tap("back");
    CHECK(label("0:30"));
    tap("rewind");
    EQ(style(video, "currentTime"), "0");
    tap("rewind");
    EQ(style(video, "currentTime"), "0.001");
    CHECK(ex_input(note, "coffee"));
    CHECK(ex_submit(note) && ex_take_focus_target() == find("done"));
    CHECK(ex_take_focus_target() == -1);
    tap("fullscreen");
    CHECK(ex_take_fullscreen() == video && ex_take_fullscreen() == -1);
    EQ(style(video, "object-fit"), "cover");
    CHECK(ex_video_event(video, EX_FULLSCREENCHANGE, 0, NULL));
    EQ(style(video, "object-fit"), "contain");
    CHECK(ex_video_event(video, EX_MEDIA_ERROR, 0, "decode failed"));
    EQ(ex_text(find("video-error")), "decode failed");
    CHECK(!ex_video_event(video, EX_TIMEUPDATE, -1, NULL));
    CHECK(!ex_video_event(note, EX_PLAY, 0, NULL));
    const char *other = ex_option(select + 2);
    CHECK(*other && ex_input(select, other));
    EQ(ex_text(video), other);
    CHECK(!ex_asset_size(video) && !ex_asset_data(video));
    CHECK(find("video-error") == -1);
    EQ(ex_text(note), "coffee");
    CHECK(ex_input(select, ex_option(select + 1)) && ex_asset_size(video) > 400000);
    EQ(style(1, "flex-direction"), "column");
    CHECK(ex_viewport(1024, 768, 0, EX_NO_POINTER));
    EQ(style(1, "flex-direction"), "row");
    CHECK(ex_padding(0) == 40 && ex_font_size(find("toggle") + 1) == 24);
    EQ(ex_text(note), "coffee");
    printf("Video Player, %d failures\n", errors);
    return errors != 0;
}
