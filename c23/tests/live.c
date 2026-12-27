// The same C actions handle both local fixture and loopback transport builds.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "live line %d: %s\n", __LINE__, #c);                                        \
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
static const char client[] = "12345678901234567890123456789012";
static void press(const char *id) {
    int i = find(id);
    if (i < 0 || !ex_press(i)) {
        fprintf(stderr, "refused %s\n", id);
        ++errors;
    }
}
static void settle(void) {
    for (int n = 0; n < 20; ++n) {
        int t = 0;
        while (t < ex_timer_count() && ex_timer_delay(t) <= 0)
            ++t;
        if (t == ex_timer_count()) return;
        CHECK(ex_timer_fire(t));
    }
    CHECK(0);
}
static void start(void) {
    ex_init();
    ex_store_client(client);
    CHECK(ex_ready() && ex_store_version() > 0);
    press("prepare-1000");
    press("open");
    settle();
    shown("range", "200 loaded / 1000 total");
    CHECK(!strcmp(ex_effect_kind(), "scrollIntoView"));
    CHECK(strstr(ex_effect_args(), "\"key\":\"seed-1000\""));
    ex_effect_pop();
}
static void reload(void) {
    static unsigned char serialized[4194304];
    int n = ex_store_size();
    CHECK(n > 0 && n < 4194304);
    memcpy(serialized, ex_store_data(), n);
    ex_init();
    CHECK(!ex_store_load(serialized, n - 1));
    serialized[2] ^= 1;
    CHECK(!ex_store_load(serialized, n));
    serialized[2] ^= 1;
    memcpy(ex_store_buffer(), serialized, n);
    CHECK(ex_store_load(ex_store_buffer(), n));
    ex_store_client(client);
    CHECK(ex_ready());
    CHECK(!memcmp(ex_store_data(), serialized, n));
}
static void fixture(void) {
    start();
    int l = find("transcript");
    CHECK(ex_list_count(l) == 200 && ex_list_bind(l, 0));
    shown("message-seed-801", "Message 801");
    CHECK(ex_scroll(l, 0, 230));
    CHECK(ex_event(l, EX_REACHSTART, ""));
    settle();
    CHECK(!strcmp(ex_list_key(l, 0), "seed-702") && !strcmp(ex_list_key(l, 199), "seed-901"));
    CHECK(strstr(ex_effect_args(), "\"key\":\"seed-801\",\"block\":\"start\""));
    ex_effect_pop();
    CHECK(ex_event(l, EX_REACHEND, ""));
    settle();
    CHECK(!strcmp(ex_list_key(l, 0), "seed-802") && !strcmp(ex_list_key(l, 198), "seed-1000"));
    CHECK(strstr(ex_effect_args(), "\"key\":\"seed-901\",\"block\":\"end\""));
    ex_effect_pop();
    press("latest");
    settle();
    CHECK(!strcmp(ex_list_key(l, 0), "seed-801"));
    ex_effect_pop();
    press("arrive");
    shown("unread", "1 unread");
    CHECK(ex_list_bind(l, 199));
    shown("message-arrival-1001", "Arrival 1001");
    press("read");
    shown("unread", "0 unread");
    press("offline");
    CHECK(ex_input(find("draft"), "  Escrito sem rede 🎉  "));
    press("send");
    shown("draft", "");
    shown("queued", "1 queued");
    reload();
    settle();
    shown("range", "200 loaded / 1001 total");
    shown("queued", "1 queued");
    press("online");
    reload();
    settle();
    shown("range", "200 loaded / 1002 total");
    shown("queued", "0 queued");
    CHECK(ex_list_bind(l, 199));
    CHECK(!strcmp(ex_text(l + 1), "Escrito sem rede 🎉"));
    press("offline");
    press("online");
    settle();
    shown("range", "200 loaded / 1002 total");
    press("close");
    press("prepare-100000");
    press("open");
    settle();
    CHECK(!strcmp(ex_list_key(l, 199), "seed-100000"));
    CHECK(ex_store_size() < 1024);
    press("offline");
    for (int i = 0; i < 100; ++i) {
        CHECK(ex_input(find("draft"), "Queued"));
        press("send");
    }
    shown("queued", "100 queued");
    CHECK(ex_input(find("draft"), "Full"));
    press("send");
    shown("draft", "Full");
    CHECK(find("change-failed") >= 0);
    reload();
    press("online");
    settle();
    shown("range", "200 loaded / 100100 total");
}
static void message(int token, int seq, const char *type, const char *id, const char *sender) {
    char frame[512];
    snprintf(frame, sizeof frame,
             "{\"type\":\"%s\",\"id\":\"%s\",\"sender\":\"%s\",\"body\":\"Test\",\"sequence\":%d}", type,
             id, sender, seq);
    CHECK(ex_socket_event(token, "message", frame));
}
static int connect_socket(void) {
    press("connect");
    int token = ex_socket_token();
    CHECK(token > 0 && ex_socket_event(token, "open", ""));
    settle();
    CHECK(strstr(ex_socket_frame(), "\"type\":\"resume\""));
    CHECK(strstr(ex_socket_frame(), client));
    ex_socket_pop();
    return token;
}
static void socket_fixture(void) {
    start();
    CHECK(find("offline") == -1);
    int token = connect_socket();
    message(token, 1001, "message", "first", "server");
    message(token, 1001, "message", "first", "server");
    for (int j = 1; j <= 200; ++j) {
        char id[32];
        snprintf(id, sizeof id, "burst-%d", j);
        message(token, 1001 + j, "message", id, "server");
    }
    settle();
    shown("range", "200 loaded / 1201 total");
    shown("unread", "201 unread");
    int list = find("transcript");
    CHECK(!strcmp(ex_list_key(list, 0), "burst-1"));
    message(token, 1203, "message", "gap", "server");
    settle();
    CHECK(ex_socket_token() != token && !ex_socket_event(token, "open", ""));
    token = ex_socket_token();
    CHECK(ex_socket_event(token, "open", ""));
    settle();
    CHECK(strstr(ex_socket_frame(), "\"after\":1201"));
    ex_socket_pop();
    message(token, 1202, "message", "fill", "server");
    message(token, 1203, "message", "gap", "server");
    settle();
    press("disconnect");
    CHECK(ex_input(find("draft"), "Test"));
    press("send");
    reload();
    shown("queued", "1 queued");
    token = connect_socket();
    const char *key = "send-12345678901234567890123400000001";
    CHECK(strstr(ex_socket_frame(), key));
    ex_socket_pop();
    CHECK(ex_socket_event(token, "close", ""));
    press("disconnect");
    token = connect_socket();
    CHECK(strstr(ex_socket_frame(), key));
    ex_socket_pop();
    message(token, 1204, "message", key, client);
    settle();
    shown("queued", "1 queued");
    message(token, 1204, "ack", key, client);
    settle();
    shown("queued", "0 queued");
    shown("range", "200 loaded / 1204 total");
    shown("unread", "203 unread");
    press("disconnect");
    reload();
    shown("range", "200 loaded / 1204 total");
}
int main(void) {
    if (*ex_socket_url())
        socket_fixture();
    else
        fixture();
    printf("Large Live List %s, %d failures\n", *ex_socket_url() ? "socket" : "fixture", errors);
    return !!errors;
}
