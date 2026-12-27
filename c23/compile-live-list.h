// Signatures for the local conversation store and its optional loopback feed.
static bool live_list;
static int live_window = -1, live_feed = -1;
static char *live_fields[3], *scroll_action;
#include "compile-persist.h"
static void live_config(void) {
    if (!live_list) return;
    const char *url = getenv("MESSAGE_SOCKET");
    if (!url || !*url || eq(url, "wss://example.invalid")) url = "";
    if (*url) {
        const char *prefix = "ws://127.0.0.1:";
        size_t n = strlen(prefix);
        if (strncmp(url, prefix, n) || !url[n] || strlen(url + n) > 5 ||
            strspn(url + n, "0123456789") != strlen(url + n) || atoi(url + n) < 1 ||
            atoi(url + n) > 65535)
            fail("expected a loopback MESSAGE_SOCKET URL");
        puts("#define EX_LIVE_SOCKET 1");
    }
    printf("#define EX_LIVE_LIST 1\n#define LIVE_URL \"%s\"\n", url);
}
static Type window_provider(int i) {
    if (live_list) fail("duplicate conversation store");
    live_list = true;
    live_window = i;
    char *conversation = as(expression(0), STRING);
    need(",");
    char *cursor = as(expression(0), STRING);
    need(")");
    need("with");
    as(expression(0), NUMBER);
    need("when");
    char *when = as(expression(0), BOOL);
    need("as");
    need("shape");
    Type t = record_type();
    need("else");
    need("empty");
    need("(");
    need(")");
    provider_shape(t, "Window", 8);
    Shape *s = &shapes[t - RECORD];
    Type row = NUMBER;
    for (int j = 0; j < s->count; ++j)
        if (eq(s->fields[j], "rows")) row = (Type)(s->types[j] & ~ARRAY);
    if (row < RECORD || row >= ARRAY) fail("expected conversation rows");
    provider_shape(row, "Message", 2);
    provider_field(row, "id", STRING);
    provider_field(row, "body", STRING);
    provider_field(t, "rows", row | ARRAY);
    shapes[row - RECORD].period = -2;
    provider_reads[i] = format("live_read(%s,%s,%s)", conversation, cursor, when);
    pending_reads[i] = "0";
    return t;
}
static Type feed_provider(int i) {
    live_feed = i;
    char *conversation = as(expression(0), STRING);
    need(",");
    char *attempt = as(expression(0), NUMBER);
    need(")");
    need("when");
    char *when = as(expression(0), BOOL);
    need("as");
    need("shape");
    Type t = record_type();
    need("else");
    need("empty");
    need("(");
    need(")");
    need("transient");
    provider_shape(t, "Feed", 2);
    provider_reads[i] = format("live_connection(%s,%s,%s)", conversation, attempt, when);
    return t;
}
static char *live_send(char *op, Type t, int index) {
    if (eq(op, "change")) {
        provider_shape(t, "Change", 2);
        char *kind = as(expression(0), STRING);
        need(",");
        char *id = as(expression(0), STRING);
        need(",");
        char *body = as(expression(0), STRING);
        return format("live_change(&pending.replies[%d],%s,%s,%s);", index, kind, id, body);
    }
    char *id = as(expression(0), STRING);
    need(",");
    char *attempt = as(expression(0), NUMBER);
    if (eq(op, "sendSocket") && t == BOOL)
        return format("live_deliver(&pending.replies[%d],%s,%s);", index, id, attempt);
    if (!eq(op, "syncSocket")) fail("unknown store operation");
    provider_shape(t, "SocketBatch", 5);
    need(",");
    char *failed = as(expression(0), BOOL);
    return format("live_sync(&pending.replies[%d],%s,%s,%s);", index, id, attempt, failed);
}
static void emit_store_bindings(void) {
    if (scroll_action)
        printf("static void scroll_action(int i,double x,double y) {%s}\n", scroll_action);
    if (!live_list) return;
    for (int i = 0; i < 3; ++i)
        if (!live_fields[i]) fail("incomplete conversation state");
    printf(
        "static void restore_store_state(void) {copy_text(%s,db.selected);%s=db.opened;%s=db.online;}\n",
        live_fields[0], live_fields[1], live_fields[2]);
}
