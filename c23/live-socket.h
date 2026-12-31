#ifdef EX_LIVE_LIST
static struct {
    int thread, attempt, token, open, serial, failed, start, gap, changed, resumed;
    char status[32], sending[81], frame[16384], next[16384];
    ObjectStorage feed, reply;
} channel;
static int connection_sequence;
[[maybe_unused]] static const Json *live_connection(const char *id, int attempt, int enabled) {
    int thread = thread_index(id);
    if (!enabled || !*LIVE_URL || thread < 0) {
        channel.token = channel.open = channel.failed = 0;
        channel.frame[0] = channel.next[0] = 0;
        return NULL;
    }
    if (!channel.token || channel.attempt != attempt || channel.thread != thread) {
        channel = (typeof(channel)){.thread = thread,
                                    .attempt = attempt,
                                    .token = connection_sequence = advance(connection_sequence)};
    }
    return build_object(&channel.feed,
                        (Json[]){{.key = "status", .kind = J_STRING, .text = channel.status},
                                 {.key = "serial", .kind = J_NUMBER, .number = channel.serial}},
                        2);
}
static bool incoming_frame(const char *json) {
    static Document document;
    int length = 0;
    if (!json) return false;
    while (length < 16384 && json[length])
        ++length;
    if (length == 16384 || units(json) > 4096) return false;
    const Json *frame = json_read(&document, json, length);
    const char *type = json_text(json_member(frame, "type"));
    bool ack = equal(type, "ack");
    if (!ack && !equal(type, "message") && !equal(type, "sent")) return false;
    const char *id = json_text(json_member(frame, "id")),
               *sender = json_text(json_member(frame, "sender"));
    const Json *body = json_member(frame, "body");
    double sequence = json_num(json_member(frame, "sequence"));
    if (!valid_id(id, 80) || !valid_id(sender, 80) || !body || body->kind != J_STRING ||
        units(body->text) > 512 || sequence < 1 || sequence > 2147483647 || sequence != (int)sequence)
        return false;
    int thread = channel.thread;
    Conversation *c = &db.threads[thread];
    if (channel.gap) return true;
    if (sequence > c->sequence + 1) {
        channel.gap = 1;
        return true;
    }
    Message *m = lookup_message(thread, id);
    if (sequence == c->sequence + 1) {
        if (!m) {
            if (!insert_message(thread, id, body->text, (int)sequence, !equal(db.client, sender)))
                return false;
        } else if (!m->order) {
            m->order = (int)sequence;
            ++c->total;
            store_copy(m->body, sizeof m->body, body->text);
        }
        ++c->sequence;
        channel.changed = 1;
        store_changed();
    }
    if (ack && m && m->queued && m->order) {
        m->queued = 0;
        --c->queued;
        if (equal(channel.sending, id)) channel.sending[0] = 0;
        channel.changed = 1;
        store_changed();
    }
    return true;
}
[[maybe_unused]] static void live_sync(Result *r, const char *id, int attempt, int failed) {
    int thread = thread_index(id);
    bool active = thread >= 0 && thread == channel.thread && channel.token && channel.attempt == attempt;
    bool advanced = false;
    if (active) {
        Conversation *c = &db.threads[thread];
        if (!failed && channel.open && !channel.resumed && *db.client) {
            channel.resumed = 1;
            channel.start = c->sequence;
            ObjectStorage args;
            const Json *obj =
                build_object(&args,
                             (Json[]){{.key = "type", .kind = J_STRING, .text = "resume"},
                                      {.key = "conversation", .kind = J_STRING, .text = id},
                                      {.key = "after", .kind = J_NUMBER, .number = c->sequence},
                                      {.key = "sender", .kind = J_STRING, .text = db.client}},
                             4);
            encoded(channel.frame, sizeof channel.frame, obj);
        }
        advanced = channel.resumed && c->sequence != channel.start;
    }
    const Json *reply = build_object(
        &channel.reply,
        (Json[]){{.key = "attempt", .kind = J_NUMBER, .number = attempt},
                 {.key = "changed", .kind = J_BOOL, .number = active && channel.changed},
                 {.key = "more", .kind = J_BOOL, .number = 0},
                 {.key = "recover", .kind = J_BOOL, .number = active && (channel.gap || failed)},
                 {.key = "advanced", .kind = J_BOOL, .number = advanced}},
        5);
    *r = (Result){.external = reply};
    channel.changed = 0;
}
[[maybe_unused]] static void live_deliver(Result *r, const char *id, int attempt) {
    *r = (Result){0};
    if (!channel.open || !channel.resumed || channel.gap || *channel.sending ||
        attempt != channel.attempt || thread_index(id) != channel.thread)
        return;
    Message *m = queue_head(channel.thread);
    if (!m) return;
    store_copy(channel.sending, sizeof channel.sending, m->id);
    ObjectStorage args;
    const Json *obj = build_object(&args,
                                   (Json[]){{.key = "type", .kind = J_STRING, .text = "send"},
                                            {.key = "conversation", .kind = J_STRING, .text = id},
                                            {.key = "id", .kind = J_STRING, .text = m->id},
                                            {.key = "body", .kind = J_STRING, .text = m->body}},
                                   4);
    encoded(channel.next, sizeof channel.next, obj);
}
static void store_reset(void) {
    cached_version = -1;
    db.used = db.nonce = db.opened = 0;
    db.online = 1;
    db.client[0] = db.selected[0] = 0;
    for (int i = 0; i < 3; ++i)
        db.threads[i] = (Conversation){0};
    channel = (typeof(channel)){0};
    live_page.version = 0;
    store_version = 0;
}
#endif
