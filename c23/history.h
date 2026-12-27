// Port of apps/messages-stress/data/src/model.rs. Count UTF-8 bytes over
// six-row cycles, then project the requested row by stable synthetic index.
#ifdef EX_HISTORY
static const char *const bodies[] = {

    "Sounds good.",
    "The sample is ready. Try typing while the last few messages are updating.",
    "A longer synthetic message wraps naturally when the window gets narrow. Every row has a stable key "
    "and no attachment downloads. This is text layout work.",
    "First paragraph: this history is generated entirely on this machine.\n\nSecond paragraph: a long "
    "conversation should not make the composer unusable. Scroll and type together, then pause the "
    "producer to compare how the app feels.",
    "Review notes\n• Stable message identity\n• Different text lengths\n• Incoming and outgoing "
    "bubbles\n• No real conversations\n\nChanging the history size regenerates deterministic data. "
    "Manual pages are explicit; they do not track the viewport or recycle rows. Eager mode asks the "
    "current runtime to construct the whole selected history.",
    "A deliberately long message exercises wrapping and mixed row heights. Narrow the window and the "
    "same content takes more vertical space.\n\nThe producer revises a fixed set of messages near the "
    "end of the history. Each revision travels through the actual Rust DataSource, Contract resource, "
    "keyed rows and host. No timing result is invented.\n\nThis is a baseline for graceful overload "
    "work: a synchronous query can block input, and Stop cannot interrupt work already running. A "
    "bounded page limits this example's materialized data; it is not automatic runtime virtualization "
    "or a framework scheduling policy.",
};
static struct {
    int count, revision, batch, start, end, version, failed, window;
    char earlier[16], later[16], echo[CAP], suffix[128];
    Json root, fields[9];
} transcript;
static int byte_length(const char *s) {
    int n = 0;
    while (s[n])
        ++n;
    return n;
}
static const Json *history_read(int count, int revision, int batch, const char *echo, int offset,
                                bool eager, const char *cursor) {
    int start = eager ? 0 : offset, end = eager ? count : offset + 100;
    transcript.failed = 1;
    if ((count != 100 && count != 1000 && count != 10000 && count != 100000) || revision < 0 ||
        revision > 120 || (batch != 1 && batch != 8 && batch != 32) || offset < 0 || offset >= count ||
        offset % 100)
        return &transcript.root;
    if (cursor) {
        int pos = 0;
        for (const char *p = cursor; *p; ++p) {
            if (*p < '0' || *p > '9') return &transcript.root;
            pos = pos * 10 + *p - '0';
            if (pos >= count) pos = count - 1;
        }
        start = *cursor ? pos - 100 : count - 200;
        if (start < 0) start = 0;
        end = start + 200;
        if (end > count) end = count;
        if (end < count) echo = "";
    }
    transcript.failed = 0;
    if (transcript.count == count && transcript.revision == revision && transcript.batch == batch &&
        transcript.start == start && transcript.end == end && transcript.window == (cursor != NULL) &&
        equal(echo, transcript.echo))
        return &transcript.root;
    transcript.version = transcript.version == 2147483647 ? 1 : transcript.version + 1;
    transcript.count = count;
    transcript.revision = revision;
    transcript.batch = batch;
    transcript.start = start;
    transcript.end = end;
    transcript.window = cursor != NULL;
    copy_text(transcript.echo, echo);
    char *suffix = transcript.suffix;
    suffix[0] = 0;
    int changed = 0;
    if (revision > 0) {
        int threshold = count - batch;
        if (threshold < start) threshold = start;
        if (end > threshold) changed = end - threshold;
        char value[16];
        int n = append_text(suffix, 128, 0, "\n\nSynthetic stream revision ");
        n = append_text(suffix, 128, n, integer_text(value, revision));
        n = append_text(suffix, 128, n, ". ");
        for (int j = 0; j <= revision % 12; ++j)
            n = append_text(suffix, 128, n, "token ");
    }
    int total = byte_length(echo) + byte_length(suffix) * changed;
    for (int j = 0; j < 6; ++j)
        total += byte_length(bodies[(start + j) % 6]) * ((end - start + 5 - j) / 6);
    int supplied = end - start + !!*echo;
    Json *v = transcript.fields;
    v[0] = (Json){.key = "rows", .kind = J_ARRAY, .count = supplied};
    v[1] = (Json){.key = "materialized", .kind = J_NUMBER, .number = supplied};
    v[2] = (Json){.key = "revision", .kind = J_NUMBER, .number = revision};
    v[3] = (Json){.key = "changed", .kind = J_NUMBER, .number = changed};
    v[4] = (Json){.key = "bodyBytes", .kind = J_NUMBER, .number = total};
    v[5] = (Json){.key = "earlier",
                  .kind = J_STRING,
                  .text = cursor ? integer_text(transcript.earlier, start) : ""};
    v[6] = (Json){
        .key = "later", .kind = J_STRING, .text = cursor ? integer_text(transcript.later, end - 1) : ""};
    v[7] = (Json){.key = "hasEarlier", .kind = J_BOOL, .number = cursor && start > 0};
    v[8] = (Json){.key = "hasLater", .kind = J_BOOL, .number = cursor && end < count};
    transcript.root = provider_object(v, 9);
    return &transcript.root;
}
static const char *history_key(char *id, int row) {
    int i = transcript.start + row;
    if (i == transcript.end) return "local-echo";
    id[0] = 'm';
    id[1] = '-';
    id[8] = 0;
    for (int j = 7; j > 1; --j) {
        id[j] = '0' + i % 10;
        i /= 10;
    }
    return id;
}
static void history_row(RecordWindow *w, int row) {
    int i = transcript.start + row;
    bool echo = i == transcript.end, outgoing = echo || i % 3 == 0;
    const char *sender = echo         ? "You (local echo)"
                         : outgoing   ? "You (synthetic)"
                         : i % 3 == 1 ? "Sam (synthetic)"
                                      : "Jo (synthetic)";
    const char *body = echo ? transcript.echo : bodies[i % 6];
    if (!echo && transcript.revision && i >= transcript.count - transcript.batch)
        body = join(w->body, body, transcript.suffix);
    const char *meta = "Local only · one echo retained · not sent anywhere";
    if (!echo) {
        char n[16];
        int at = append_text(w->meta, sizeof w->meta, 0, "Message ");
        at = append_text(w->meta, sizeof w->meta, at, integer_text(n, i + 1));
        at = append_text(w->meta, sizeof w->meta, at, " · ");
        int hour = (i / 60) % 24, minute = i % 60;
        char time[] = {'0' + hour / 10, '0' + hour % 10, ':', '0' + minute / 10, '0' + minute % 10, 0};
        append_text(w->meta, sizeof w->meta, at, time);
        meta = w->meta;
    }
    Json *v = w->cells;
    v[0] = (Json){.kind = J_STRING, .key = "id", .text = history_key(w->id, row)};
    v[1] = (Json){.kind = J_STRING, .key = "sender", .text = sender};
    v[2] = (Json){.kind = J_STRING, .key = "body", .text = body};
    v[3] = (Json){.kind = J_BOOL, .key = "outgoing", .number = outgoing};
    v[4] = (Json){.kind = J_STRING, .key = "meta", .text = meta};
    w->record = provider_object(v, 5);
    w->item = &w->record;
}
#endif
