// Port of apps/large-live-list/app.ts. Seeded rows are an arithmetic
// sequence. Store only changes and reconstruct at most 200 rows per read.
// All operations run on the document's event thread.
#ifdef EX_LIVE_LIST
enum { MAX_ADDED = 1536, MAX_BODY = 2049, STORE_LIMIT = 4 * 1024 * 1024 };
typedef struct {
    int thread, order, queued;
    char id[81], body[MAX_BODY];
} Message;
typedef struct {
    int seeded, unread, queued, total, sequence;
} Conversation;
typedef struct {
    Conversation threads[3];
    Message entries[MAX_ADDED];
    int used, nonce, opened, online;
    char selected[8], client[33];
} Store;
static Store db;
static const char *const names[] = {"1000", "10000", "100000"};
static const int lengths[] = {1000, 10000, 100000};
static int store_version, cached_version = -1;
static int advance(int n) { return n == 2147483647 ? 1 : n + 1; }
static void store_changed(void) { store_version = advance(store_version); }
static int thread_index(const char *name) {
    for (int j = 0; j < 3; ++j)
        if (equal(names[j], name)) return j;
    return -1;
}
[[maybe_unused]] static void task_key(Timer *timer, const char *key) {
    if (!equal(key, timer->key)) {
        copy_text(timer->key, key);
        timer->done = 0;
    }
}
static bool store_copy(char *out, int cap, const char *s) {
    int k = 0;
    while (s[k] && k < cap - 1) {
        out[k] = s[k];
        ++k;
    }
    out[k] = 0;
    return !s[k];
}
static bool valid_id(const char *s, int max) {
    if (!s || !*s) return false;
    for (int n = 0; *s; ++s) {
        if (++n > max) return false;
        if (!(*s >= '0' && *s <= '9') && !(*s >= 'a' && *s <= 'z') && !(*s >= 'A' && *s <= 'Z') &&
            *s != '-' && *s != '_')
            return false;
    }
    return true;
}
#ifdef EX_LIVE_PERSIST
static void store_state(const char *id, int opened, int online) {
    if (db.opened == opened && db.online == online && equal(id, db.selected)) return;
    if (!store_copy(db.selected, sizeof db.selected, id)) {
        overflow = 1;
        return;
    }
    db.opened = opened;
    db.online = online;
    store_changed();
}
#endif
static Message *queue_head(int thread) {
    for (int j = 0; j < db.used; ++j)
        if (db.entries[j].thread == thread && db.entries[j].queued) return &db.entries[j];
    return NULL;
}
static Message *lookup_message(int thread, const char *id) {
    for (int j = 0; j < db.used; ++j)
        if (db.entries[j].thread == thread && equal(db.entries[j].id, id)) return &db.entries[j];
    return NULL;
}
static bool insert_message(int thread, const char *id, const char *body, int order, bool unread) {
    if (db.used >= MAX_ADDED || !valid_id(id, 80) || units(body) > 512) return false;
    Message *m = &db.entries[db.used];
    if (!store_copy(m->id, sizeof m->id, id) || !store_copy(m->body, sizeof m->body, body)) return false;
    m->thread = thread;
    m->order = order;
    m->queued = !order;
    ++db.used;
    Conversation *c = &db.threads[thread];
    if (order) {
        ++c->total;
        if (unread) ++c->unread;
    } else
        ++c->queued;
    store_changed();
    return true;
}
[[maybe_unused]] static void live_change(Result *result, const char *op, const char *id, const char *body) {
    static ObjectStorage reply[2];
    int i = thread_index(id);
    *result = (Result){.failed = 1};
    if (i < 0) return;
    Conversation *c = &db.threads[i];
    if (equal(op, "seed")) {
        if (!c->seeded) {
            c->seeded = 1;
            c->total = c->sequence = lengths[i];
            store_changed();
        }
    } else if (!c->seeded)
        return;
    else if (equal(op, "queue")) {
        if (!*body || c->queued >= 100 || !*db.client) return;
        char key[81] = "send-";
        // Stable 32-digit fixture IDs. The per-installation client prefix
        // and persisted sequence keep retries and separate clients distinct.
        for (int j = 0; j < 24; ++j)
            key[5 + j] = db.client[j];
        unsigned value = advance(db.nonce);
        for (int j = 36; j >= 29; --j) {
            key[j] = "0123456789abcdef"[value & 15];
            value >>= 4;
        }
        if (!insert_message(i, key, body, 0, false)) return;
        db.nonce = advance(db.nonce);
    } else if (equal(op, "arrive")) {
        char key[32] = "arrival-", text[32] = "Arrival ";
        integer_text(key + 8, c->total + 1);
        integer_text(text + 8, c->total + 1);
        if (!insert_message(i, key, text, c->total + 1, true)) return;
    } else if (equal(op, "read")) {
        c->unread = 0;
        store_changed();
    } else if (equal(op, "replay") && !*LIVE_URL) {
        Message *m;
        while ((m = queue_head(i))) {
            m->order = ++c->total;
            m->queued = 0;
            --c->queued;
            store_changed();
        }
    } else
        return;
    const Json values[] = {{.kind = J_STRING, .key = "op", .text = op},
                           {.kind = J_STRING, .key = "conversation", .text = names[i]}};
    result->external = build_object(&reply[equal(op, "replay")], values, 2);
    result->failed = 0;
}
static struct {
    int version, loaded, failed;
    char anchor[128], name[8], earlier[128], later[128], ids[200][81], seed[200][32];
    Json root, fields[8], rows[200], cells[200][2];
} live_page;
static void anchor_text(char *out, int pos, const char *id) {
    integer_text(out, pos);
    int n = 0;
    while (out[n])
        ++n;
    out[n++] = '/';
    store_copy(out + n, 128 - n, id);
}
static const Json *live_read(const char *id, const char *anchor, bool enabled) {
    int thread = thread_index(id);
    Conversation *c = enabled && thread >= 0 && db.threads[thread].seeded ? &db.threads[thread] : NULL;
    int total = c ? c->total : 0;
    if (live_page.version && live_page.loaded == store_version && equal(id, live_page.name) &&
        equal(anchor, live_page.anchor) && live_page.fields[5].number == total)
        return &live_page.root;
    live_page.version = advance(live_page.version);
    live_page.loaded = store_version;
    store_copy(live_page.name, sizeof live_page.name, id);
    store_copy(live_page.anchor, sizeof live_page.anchor, anchor);
    live_page.failed = 0;
    int first = total - 199, last = total;
    if (*anchor && c) {
        int pos = 0;
        for (const char *s = anchor; *s && *s != '/'; ++s) {
            if (*s < '0' || *s > '9' || pos > total) {
                live_page.failed = 1;
                return NULL;
            }
            pos = pos * 10 + *s - '0';
        }
        if (pos < 1 || pos > total) {
            live_page.failed = 1;
            return NULL;
        }
        first = pos - 99;
        last = pos + 100;
        if (last > total) last = total;
    }
    if (first < 1) first = 1;
    int count = last - first + 1;
    Message *added[200] = {0};
    if (thread >= 0 && last > lengths[thread])
        for (int j = 0; j < db.used; ++j) {
            Message *m = &db.entries[j];
            if (m->thread == thread && m->order >= first && m->order <= last)
                added[m->order - first] = m;
        }
    for (int j = 0; j < count; ++j) {
        char *key = live_page.ids[j], *body = live_page.seed[j];
        if (added[j]) {
            store_copy(key, 81, added[j]->id);
            body = added[j]->body;
        } else {
            store_copy(key, 81, "seed-");
            integer_text(key + 5, first + j);
            store_copy(body, 32, "Message ");
            integer_text(body + 8, first + j);
        }
        Json *values = live_page.cells[j];
        values[0] = (Json){.kind = J_STRING, .key = "id", .text = key};
        values[1] = (Json){.kind = J_STRING, .key = "body", .text = body};
        live_page.rows[j] = provider_object(values, 2);
        if (j) live_page.rows[j - 1].next = &live_page.rows[j];
    }
    live_page.earlier[0] = live_page.later[0] = 0;
    if (first > 1) anchor_text(live_page.earlier, first, live_page.ids[0]);
    if (last < total) anchor_text(live_page.later, last, live_page.ids[count - 1]);
    Json *v = live_page.fields;
    v[0] =
        (Json){.kind = J_ARRAY, .key = "rows", .count = count, .first = count ? live_page.rows : NULL};
    v[1] = (Json){.kind = J_STRING, .key = "conversation", .text = live_page.name};
    v[2] = (Json){.kind = J_STRING, .key = "earlier", .text = live_page.earlier};
    v[3] = (Json){.kind = J_STRING, .key = "later", .text = live_page.later};
    v[4] = (Json){.kind = J_STRING, .key = "anchor", .text = live_page.anchor};
    v[5] = (Json){.kind = J_NUMBER, .key = "total", .number = total};
    v[6] = (Json){.kind = J_NUMBER, .key = "unread", .number = c ? c->unread : 0};
    v[7] = (Json){.kind = J_NUMBER, .key = "queued", .number = c ? c->queued : 0};
    live_page.root = provider_object(v, 8);
    return &live_page.root;
}
#endif
