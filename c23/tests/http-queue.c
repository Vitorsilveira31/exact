// Compile against apps/web-fixture/saves/app.contract. The host only
// observes the public request API and returns local replies.
#include "exact.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int node(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id)) return i;
    fprintf(stderr, "missing testId %s\n", id);
    return -1;
}
static void expect(const char *id, const char *want) {
    const char *value = ex_text(node(id));
    if (strcmp(value, want)) fprintf(stderr, "%s: want %s, got %s\n", id, want, value);
    assert(!strcmp(value, want));
}
static void tap(const char *id) { assert(ex_press(node(id))); }
static int active(const char *method) {
    int only = -1;
    for (int i = 0; i < ex_request_count(); ++i)
        if (ex_request_token(i) && !strcmp(ex_request_method(i), method)) {
            assert(only < 0);
            only = i;
        }
    return only;
}
static void answer(const char *method, int status, const char *body) {
    int slot = active(method);
    assert(slot >= 0);
    int token = ex_request_token(slot);
    assert(ex_respond_status(slot, token, status, body, (int)strlen(body)));
    assert(!ex_respond_status(slot, token, status, body, (int)strlen(body)));
}
static void start(void) {
    ex_init();
    assert(ex_ready());
    answer("GET", 200, "[]");
    assert(active("PATCH") < 0);
}
int main(void) {
    start();
    tap("save");
    int slot = active("PATCH");
    assert(slot >= 0);
    int first = ex_request_token(slot);
    tap("changeId");
    assert(ex_input(node("title"), "second"));
    tap("save");
    assert(ex_input(node("title"), "latest"));
    assert(active("PATCH") == slot && ex_request_token(slot) == first);
    assert(!strcmp(ex_request_url(slot), "https://feed.example/notes/a"));
    assert(!strcmp(ex_request_body(slot), "{\"id\":\"a\",\"title\":\"First draft\"}"));
    expect("saved0-pending", "true");
    expect("landed", "0");
    answer("PATCH", 201, "{\"id\":\"a\",\"title\":\"one\"}");
    expect("landed", "1");
    expect("captured", "one:latest");
    expect("saved0-value", "one");
    expect("saved0-pending", "true");
    slot = active("PATCH");
    assert(slot >= 0 && ex_request_token(slot) != first);
    assert(!strcmp(ex_request_url(slot), "https://feed.example/notes/a%2Fb%20%3F"));
    assert(!strcmp(ex_request_body(slot), "{\"id\":\"a/b ?\",\"title\":\"second\"}"));
    answer("PATCH", 200, "{\"id\":\"b\",\"title\":\"two\"}");
    expect("landed", "2");
    expect("captured", "two:latest");
    expect("saved0-pending", "false");
    assert(active("PATCH") < 0);
    answer("GET", 200, "[{\"id\":\"b\",\"title\":\"new\"}]");
    expect("row-b", "new");

    // Two sends in one action, then an unsuccessful first response.
    tap("pair");
    expect("writes", "1");
    answer("PATCH", 503, "{}");
    expect("landed", "2");
    expect("saved0-pending", "true");
    expect("saved0-value", "two");
    tap("assign");
    expect("saved0-value", "Assigned");
    assert(!ex_press(node("refuseAssign")));
    expect("saved0-value", "Assigned");
    answer("PATCH", 200, "{\"id\":\"c\",\"title\":\"three\"}");
    expect("landed", "3");
    assert(active("PATCH") < 0);
    tap("save");
    answer("PATCH", 503, "{}");
    expect("saved0-value", "three");
    expect("saved0-failed", "true");
    expect("saved0-error", "error");
    expect("saved0-message", "rename: HTTP 503 from https://feed.example");
    expect("saved0-reason", "");
    expect("landed", "3");
    answer("GET", 502, "{}");
    expect("failed", "true");
    expect("error", "error");
    expect("message", "notes: HTTP 502 from https://feed.example");
    tap("save");
    expect("saved0-failed", "false");
    answer("PATCH", 200, "{");
    expect("saved0-error", "error");
    expect("saved0-message", "rename: invalid JSON");
    tap("save");
    answer("PATCH", 200, "{\"id\":\"x\"}");
    expect("saved0-error", "shape");
    expect("saved0-value", "three");
    tap("save");
    answer("PATCH", 0, "");
    expect("saved0-error", "offline");
    expect("landed", "3");

    // One in flight, 64 waiting. A refused pair publishes neither send.
    start();
    for (int i = 0; i < 64; ++i) tap("save");
    assert(!ex_press(node("pair")));
    expect("writes", "0");
    tap("save");
    assert(!ex_press(node("save")));
    for (int i = 0; i < 65; ++i) answer("PATCH", 200, "{\"id\":\"x\",\"title\":\"ok\"}");
    expect("landed", "65");
    assert(active("PATCH") < 0);
    tap("save");
    assert(active("PATCH") >= 0);
    puts("HTTP mutation queue: passed");
}
