// Deliver both local stream formats over adversarial read boundaries.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "stream line %d: %s\n", __LINE__, #c);                                      \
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
int main(void) {
    ex_init();
    CHECK(ex_ready() && ex_stream_count() == 3 && ex_stream_token(-1) == 0);
    CHECK(ex_frame_count() == 1 && !strcmp(ex_frame_key(0), "rotate"));
    CHECK(!ex_stream_token(0) && !ex_stream_token(1) && !ex_stream_token(2));
    CHECK(ex_press(find("ios-split")));
    int a = ex_stream_token(0);
    CHECK(a && strstr(ex_stream_url(0), "?split=1024"));
    // Delta before key, key before config, seed, config, key and delta.
    static const unsigned char avcc[] = {0, 0, 0, 2, 3, 0, 0, 0, 0, 2, 2, 0,  0,   0,
                                         0, 3, 4, 0, 0, 0, 0, 0, 5, 1, 1, 66, 224, 30,
                                         0, 0, 0, 2, 2, 1, 0, 0, 0, 3, 3, 2,  3};
    for (unsigned j = 0; j < sizeof avcc; ++j)
        CHECK(ex_stream_data(0, a, avcc + j, 1, 1) == (j ? 1 : 2));
    shown("a", "a live");
    CHECK(ex_stream_frames(0) == 2 && ex_stream_timestamp(0) == 16667);
    CHECK(ex_press(find("duo")));
    CHECK(!ex_stream_data(0, a, avcc, sizeof avcc, 1) && !ex_stream_error(0, a, "stale"));
    CHECK(!ex_stream_frames(0));
    a = ex_stream_token(0);
    int b = ex_stream_token(1), c = ex_stream_token(2);
    CHECK(a && b && c && a != b && b != c && !strcmp(ex_stream_url(2), "ws://127.0.0.1:4340/android"));
    CHECK(ex_stream_data(1, b, avcc, sizeof avcc, 0) == 2 && ex_stream_frames(1) == 2);
    shown("a", "");
    shown("b", "b live");
    unsigned char message[] = {'S', 'E', 'M', 'U', 1, 1, 0, 0, 0,    0,  0,   1,
                               0,   0,   0,   8,   0, 0, 0, 1, 0x67, 66, 224, 30};
    CHECK(ex_stream_data(2, c, message, 13, 1) == 2 && !ex_stream_frames(2));
    for (unsigned j = 0; j < sizeof message; ++j)
        CHECK(ex_stream_data(2, c, message + j, 1, j == sizeof message - 1) == 1);
    CHECK(ex_stream_frames(2) == 1 && ex_stream_timestamp(2) == 4294967304.);
    message[5] = 0;
    message[15] = 9;
    CHECK(ex_stream_data(2, c, message, sizeof message, 1) == 1 && ex_stream_frames(2) == 2);
    CHECK(ex_stream_timestamp(2) == 4294967305.);
    CHECK(ex_stream_data(0, a, avcc, sizeof avcc, 1) == 2);
    shown("a", "a live");
    shown("c", "c live");
    CHECK(ex_stream_error(1, b, "offline") == 2 && ex_stream_error(2, c, NULL) == 2);
    shown("b", "offline");
    shown("c", "closed");
    CHECK(ex_stream_token(0) == a && !ex_stream_token(2));
    CHECK(ex_press(find("stop")) && !ex_stream_token(0) && !ex_stream_data(0, a, avcc, 1, 1));
    shown("b", "");
    CHECK(ex_press(find("three-android")));
    for (int i = 0; i < 3; ++i)
        CHECK(strstr(ex_stream_url(i), "ws://"));
    CHECK(ex_press(find("three-ios")));
    for (int i = 0; i < 3; ++i)
        CHECK(strstr(ex_stream_url(i), "http://"));
    CHECK(ex_press(find("android")) && !ex_stream_token(1) && !ex_stream_token(2));
    CHECK(ex_press(find("ios")) && !ex_stream_token(1) && !ex_stream_token(2));
    CHECK(ex_press(find("stop")));
    printf("Stream Fixture, %d failures\n", errors);
    return errors != 0;
}
