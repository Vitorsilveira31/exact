// No device permissions, location APIs or external connections in this test.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "provider line %d: %s\n", __LINE__, #c);                                    \
            ++errors;                                                                                   \
        }                                                                                               \
    } while (0)
static int find(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id)) return i;
    return -1;
}
static void shown(const char *id, const char *text) {
    CHECK(find(id) >= 0 && !strcmp(ex_text(find(id)), text));
}
static void tap(const char *id) { CHECK(ex_press(find(id))); }
static void module(void) {
    CHECK(ex_geo_token() == 0);
    shown("status", "prompt");
    shown("here", "none");
    tap("locate");
    int first = ex_geo_token();
    CHECK(first > 0 && !ex_geo_status(1, 4, 0));
    CHECK(ex_geo_status(1, EX_GEO_DENIED, EX_ACCURACY_UNKNOWN));
    shown("status", "denied");
    CHECK(ex_geo_reply(first, 0, 0, "PERMISSION_DENIED"));
    shown("here", "error PERMISSION_DENIED");
    CHECK(!ex_geo_token());
    tap("locate");
    first = ex_geo_token();
    tap("locate");
    int second = ex_geo_token();
    CHECK(first > 0 && second > 0 && first != second);
    CHECK(!ex_geo_reply(first, 7, 8, NULL));
    CHECK(!ex_geo_reply(second, 91, 9, NULL));
    CHECK(ex_geo_status(1, EX_GEO_GRANTED, EX_PRECISE));
    CHECK(ex_geo_reply(second, -23.55, 12.001, NULL));
    CHECK(!ex_geo_reply(second, 0, 0, NULL));
    shown("status", "granted");
    shown("here", "-23.55,12.001");
    tap("locate");
    first = ex_geo_token();
    ex_init();
    tap("locate");
    CHECK(!ex_geo_reply(first, 3, 4, NULL));
    CHECK(ex_geo_reply(ex_geo_token(), 0, 0, "TIMEOUT"));
    shown("here", "error TIMEOUT");
}
static void listen(void) {
    shown("status", "unsupported");
    CHECK(ex_geo_token() == -1 && !*ex_listen_path());
    CHECK(find("unsupported") >= 0);
    tap("focus");
    CHECK(ex_take_focus() && !ex_take_focus());
    tap("answer");
    CHECK(!ex_take_answer());
    ex_listen_enable();
    CHECK(find("unsupported") == -1);
    CHECK(!strcmp(ex_listen_path(), "/tmp/exact-listen-fixture/echo.sock"));
    CHECK(!ex_listen_takeover());
    ex_listen_status("listening");
    shown("status", "listening");
    const char *answer = ex_listen_line(1, "Olá");
    CHECK(answer && !strcmp(answer, "echo: Olá"));
    shown("line-1", "1: Olá");
    CHECK(!ex_listen_line(1, "bye"));
    ex_listen_end(1, "closed");
    shown("line-3", "1 ended (closed)");
    for (int n = 2; n < 5; n++) {
        answer = ex_listen_line(n, "later");
        CHECK(answer && !*answer);
    }
    shown("answer", "Answer later (3)");
    ex_listen_end(3, "closed");
    shown("answer", "Answer later (2)");
    tap("answer");
    CHECK(ex_take_answer() == 2 && !ex_take_answer());
    tap("answer");
    CHECK(ex_take_answer() == 4);
    shown("answer", "Answer later (0)");
    for (int j = 0; j < EX_ECHO_ROWS; j++)
        CHECK(ex_listen_line(7, "test"));
    CHECK(find("line-7") == -1);
    shown("line-8", "7: test");
    shown("line-27", "7: test");
    CHECK(!ex_listen_line(8, "\xc0\x80"));
    tap("take-over");
    CHECK(ex_listen_takeover());
    ex_listen_status("error busy: occupied");
    shown("status", "error busy: occupied");
    tap("toggle");
    CHECK(!*ex_listen_path());
    shown("status", "off");
    shown("toggle", "Listen");
    CHECK(!ex_listen_line(1, "closed"));
    tap("toggle");
    CHECK(*ex_listen_path());
    ex_listen_status("listening");
    shown("status", "listening");
    shown("line-27", "7: test");
}
int main(int argc, char **argv) {
    if (argc != 2) return 1;
    ex_init();
    CHECK(ex_ready() && !ex_request_count());
    if (!strcmp(argv[1], "module-fixture"))
        module();
    else if (!strcmp(argv[1], "listen-fixture"))
        listen();
    else
        return 1;
    printf("%s, %d failures\n", argv[1], errors);
    return errors != 0;
}
