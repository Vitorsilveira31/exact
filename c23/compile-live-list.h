// Signatures for the local conversation store and its optional loopback feed.
static bool live_list;
static int live_window = -1, live_feed = -1;
static char *live_selection, *live_opened, *live_online, *scroll_action;
static int feed_reads;
static bool reads_name(int head, const char *name);
#include "compile-persist.h"

// EXF1 and EXS1 store the window inputs and the feed switch together.
// Only bind a complete, unambiguous set. All other states keep their keys.
static void bind_store_state(void) {
    if (!feed_reads) return;
    int selection = -1, opened = -1, online = -1;
    for (int i = 0; i < persisted_count; ++i) {
        struct Persisted s = persisted[i];
        if (s.type == STRING && eq(s.target, live_selection)) selection = i;
        if (s.type != BOOL) continue;
        if (eq(s.target, live_opened)) opened = i;
        else if (reads_name(feed_reads, s.name)) {
            if (online >= 0) return;
            online = i;
        }
    }
    if (selection < 0 || opened < 0 || online < 0) return;
    live_online = persisted[online].target;
    int n = 0;
    for (int i = 0; i < persisted_count; ++i)
        if (i != selection && i != opened && i != online) persisted[n++] = persisted[i];
    persisted_count = n;
    puts("#define EX_LIVE_PERSIST 1");
}

static void live_config(void) {
    if (!live_list) return;
    bind_store_state();
    if (scroll_action) puts("#define EX_LIVE_SCROLL 1");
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
static Type window_provider(int i, const char *id) {
    WorkerRead read = {.call.id = id};
    worker_args(&read.call, read.args, NULL);
    bool revision = take("with");
    if (revision) as(expression(0), NUMBER);
    bool fallback = worker_read_tail(&read);
    Type t = read.call.result;
    if (!revision) {
        emit_worker_read(i, &read);
        return t;
    }
    Type row = provider_row(t, "rows", 8, 2);
    if (!row || !fallback || !read.gate || read.call.count != 2 ||
        !provider_has_field(row, "id", STRING) || !provider_has_field(row, "body", STRING) ||
        !provider_has_field(t, "conversation", STRING) || !provider_has_field(t, "earlier", STRING) ||
        !provider_has_field(t, "later", STRING) || !provider_has_field(t, "anchor", STRING) ||
        !provider_has_field(t, "total", NUMBER) || !provider_has_field(t, "unread", NUMBER) ||
        !provider_has_field(t, "queued", NUMBER))
        fail("expected a guarded conversation window for the revision");
    char *conversation = as(read.args[0], STRING);
    char *cursor = as(read.args[1], STRING);
    char *when = read.gate;
    if (live_list) fail("duplicate conversation store");
    live_list = true;
    live_window = i;
    shapes[row - RECORD].period = -2;
    live_selection = conversation;
    live_opened = when;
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
    feed_reads = 0;
    char *when = as(look_expression(&feed_reads, true), BOOL);
    if (!eq(conversation, live_selection)) feed_reads = 0;
    need("as");
    need("shape");
    Type t = record_type();
    need("else");
    need("empty");
    need("(");
    need(")");
    need("transient");
    if (!provider_has_field(t, "status", STRING) || !provider_has_field(t, "serial", NUMBER) ||
        worker_record(t)->count != 2) fail("expected connection status and serial");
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
    if (!live_online) return;
    printf(
        "static void restore_store_state(void) {copy_text(%s,db.selected);%s=db.opened;%s=db.online;}\n",
        live_selection, live_opened, live_online);
}
