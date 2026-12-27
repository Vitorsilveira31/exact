// Every sampled field in all six runs matches the synthetic Rust model.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "history line %d: %s\n", __LINE__, #c);                                     \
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
#include <stdint.h>
static void press(const char *id) { CHECK(ex_press(find(id))); }
// FNV-1a over NUL-delimited UTF-8 fields of each row in order. Reference
// values were obtained by calling page() and window() in data/src/model.rs.
static void add(uint64_t *hash, const char *s) {
    do {
        *hash = (*hash ^ (unsigned char)*s) * 1099511628211ULL;
    } while (*s++);
}
static int transcript(void) {
    int t = find("transcript");
    if (!ex_list_end(t)) ++t;
    CHECK(ex_list_end(t) > t);
    return t;
}
static void verify(int rows, uint64_t expected, int total) {
    int t = transcript();
    uint64_t hash = 14695981039346656037ULL;
    CHECK(ex_list_count(t) == rows);
    CHECK(!ex_list_bind(t, rows));
    CHECK(!*ex_list_key(t, rows));
    int bytes = 0;
    int bubble = ex_kind(t + 1) == EX_COLUMN && !strcmp(ex_tag(t), "list") ? t + 3 : t + 1;
    for (int r = 0; r < rows; ++r) {
        if (!ex_list_bind(t, r)) {
            CHECK(0);
            return;
        }
        const char *id = ex_list_key(t, r);
        if (strncmp(ex_id(bubble), "message-", 8) || strcmp(ex_id(bubble) + 8, id)) {
            fprintf(stderr, "row %d first node %d: '%s', expected message-%s\n", r, bubble,
                    ex_id(bubble), id);
            CHECK(0);
            return;
        }
        add(&hash, id);
        add(&hash, ex_text(bubble + 1));
        add(&hash, ex_text(bubble + 3));
        add(&hash, ex_text(bubble + 4));
        bytes += (int)strlen(ex_text(bubble + 3));
    }
    CHECK(hash == expected && bytes == total);
    char prefix[64];
    snprintf(prefix, sizeof prefix, "%d UTF-8 body bytes ", total);
    CHECK(!strncmp(ex_text(find("load-stats")), prefix, strlen(prefix)));
}
int main(void) {
    ex_init();
    CHECK(ex_ready());
    verify(100, 0x1ab4ff5160860e45ULL, 22960);
    press("history-1000");
    press("earlier");
    shown("page-range", "801–900 of 1000");
    press("later");
    shown("page-range", "901–1000 of 1000");
    press("toggle-bounded");
    press("batch-32");
    press("step");
    verify(200, 0x19d5366f44c43fceULL, 48153);
    int t = transcript();
    int v = ex_list_version(t);
    CHECK(ex_list_bind(t, 199));
    CHECK(ex_event(find("reply-hit-m-000999"), EX_SWIPE, ""));
    shown("reply-target", "Replying to m-000999");
    press("cancel-reply");
    CHECK(ex_list_bind(t, 0));
    press("reply-m-000800");
    shown("reply-target", "Replying to m-000800");
    CHECK(ex_list_version(t) == v);
    CHECK(ex_event(t, EX_REACHSTART, ""));
    CHECK(ex_list_version(t) != v);
    shown("window-range", "700–899 · resident window, not whole history");
    verify(200, 0x4923a2445fedb7daULL, 47340);
    CHECK(ex_event(t, EX_REACHEND, ""));
    shown("window-range", "799–998 · resident window, not whole history");
    CHECK(ex_input(find("stress-input"), "Oi 🎉"));
    CHECK(ex_submit(find("stress-input")));
    verify(201, 0x1e08b65d95cdcd17ULL, 48160);
    press("reset");
    press("history-10000");
    press("toggle-windowed");
    press("start");
    for (int j = 0; j < 120; ++j) {
        CHECK(ex_timer_delay(0) == 250);
        CHECK(ex_timer_fire(0));
    }
    CHECK(find("pause") == -1);
    verify(10000, 0x81aba76bac221467ULL, 2343172);
    press("history-100000");
    CHECK(ex_list_count(transcript()) == 200);
    press("toggle-eager");
    verify(100000, 0x6a312c5021864567ULL, 23432860);
    press("reset");
    char draft[2049] = {0};
    for (int i = 0; i < 512; ++i)
        strcat(draft, "é");
    CHECK(ex_input(find("stress-input"), draft));
    shown("stress-echo", draft);
    strcat(draft, "a");
    CHECK(ex_input(find("stress-input"), draft));
    CHECK(find("draft-error") >= 0);
    CHECK(strlen(ex_text(find("stress-echo"))) == 1024);
    printf("Messages Stress, %d failures\n", errors);
    return !!errors;
}
