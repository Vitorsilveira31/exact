// Exercise all tickets without opening a network connection.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "storm line %d: %s\n", __LINE__, #c);                                       \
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
static void shown(const char *id, const char *text) {
    const char *actual = ex_text(find(id));
    if (strcmp(actual, text)) {
        fprintf(stderr, "%s: expected %s, got %s\n", id, text, actual);
        ++errors;
    }
}
static int respond(int slot, int status, const char *body) {
    int token = ex_request_token(slot);
    return token && ex_respond_status(slot, token, status, body, (int)strlen(body));
}
int main(void) {
    ex_init();
    CHECK(ex_ready() && ex_request_count() == 130 && ex_timer_delay(0) == 500);
    CHECK(!ex_request_token(-1) && !ex_request_token(0) && !ex_request_token(130));
    CHECK(ex_press(find("count-128")) && ex_press(find("errors-50")));
    CHECK(ex_press(find("start-wave")));
    CHECK(!strcmp(ex_request_method(128), "POST"));
    CHECK(!strcmp(ex_request_url(128), "http://127.0.0.1:4320/api/open?count=128&errors=50"));
    CHECK(respond(128, 200, "{\"id\":1,\"count\":128}"));
    shown("pending-count", "128 pending lanes");
    shown("result-127", "Pending — no current result yet");
    int stale = ex_request_token(6);
    CHECK(ex_press(find("navigate-away")) && !ex_request_token(6));
    CHECK(find("away-screen") > 0 && find("results") < 0);
    CHECK(ex_press(find("start-wave")) && respond(128, 200, "{\"id\":2,\"count\":128}"));
    CHECK(ex_request_token(6) != stale && !ex_respond(6, stale, "{}", 2));
    CHECK(ex_input(find("stress-input"), "while held") && ex_press(find("interact")));
    CHECK(ex_press(find("inspect-fixture")) && !strcmp(ex_request_method(129), "GET"));
    CHECK(respond(129, 200, "{\"received\":128,\"held\":128,\"issued\":0}"));
    shown("fixture-counts", "Fixture snapshot: 128 received · 0 responses issued · 128 held");
    CHECK(ex_press(find("release-wave")));
    CHECK(!strcmp(ex_request_method(129), "POST"));
    CHECK(!strcmp(ex_request_url(129), "http://127.0.0.1:4320/api/release?wave=2"));
    CHECK(respond(129, 200, "{\"message\":\"released\"}"));
    shown("fixture-message", "released");
    for (int j = 127; j >= 0; --j) {
        char path[128], body[128];
        snprintf(path, sizeof path, "http://127.0.0.1:4319/api/hold?wave=2&lane=%d", j);
        CHECK(!strcmp(ex_request_url(j), path) && !strcmp(ex_request_method(j), "GET"));
        snprintf(body, sizeof body, "{\"wave\":2,\"lane\":%d,\"value\":\"wave 2 lane %d\"}", j, j);
        CHECK(respond(j, j % 2 ? 503 : 200, body) && !ex_request_token(j));
    }
    shown("result-127", "FAILED · HTTP 503");
    shown("result-0", "VALID · wave 2 lane 0");
    shown("stress-echo", "while held");
    CHECK(!strcmp(ex_label_id(find("interact")), "interaction-count"));
    shown("interact", "Still interactive: 1 click");
    shown("pending-count", "0 pending lanes");
    shown("valid-count", "64 valid successes in this wave");
    shown("failed-count", "64 failed or invalid replies in this wave");
    CHECK(ex_timer_fire(0));
    shown("lifetime-counts", "Lifetime: 256 requests emitted · 128 current-ticket replies parsed");
    CHECK(ex_input(find("concurrency"), "invalid") && ex_input(find("error-percent"), "101"));
    CHECK(ex_press(find("start-wave")));
    CHECK(strstr(ex_request_url(128), "count=32&errors=100"));
    CHECK(respond(128, 200, "{\"id\":3,\"count\":32}"));
    CHECK(!ex_request_token(32) &&
          respond(0, 200, "{\"wave\":2,\"lane\":0,\"value\":\"wave 2 lane 0\"}"));
    shown("result-0", "FAILED · Invalid wave, lane or payload");
    CHECK(respond(1, 200, "{"));
    shown("result-1", "FAILED · Malformed fixture JSON");
    CHECK(ex_respond_status(2, ex_request_token(2), 200, NULL, 4097));
    shown("result-2", "FAILED · Oversized fixture reply");
    CHECK(ex_press(find("release-all")) && strstr(ex_request_url(129), "wave=0"));
    CHECK(ex_press(find("count-6")) && ex_press(find("start-wave")));
    CHECK(respond(128, 200, "{\"id\":4,\"count\":7}"));
    shown("wave-status", "Wave 0: Invalid wave admission");
    CHECK(ex_press(find("start-wave")));
    int old = ex_request_token(128);
    CHECK(ex_press(find("navigate-away")) && !ex_respond(128, old, NULL, 0));
    printf("Completion Storm, %d failures\n", errors);
    return errors != 0;
}
