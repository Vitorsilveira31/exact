// Portable snapshot with an explicit format version, little-endian integer
// fields and NUL-terminated UTF-8 text. Never write memory addresses or
// unused rows to persistent storage. Decode into scratch before publishing.
#ifdef EX_LIVE_LIST
static unsigned char store_bytes[STORE_LIMIT];
static int store_size;
typedef struct {
    const unsigned char *data;
    int at, size, error;
} Reader;
static void put_int(unsigned value) {
    for (int i = 0; i < 4; ++i)
        store_bytes[store_size++] = (unsigned char)(value >> (8 * i));
}
static void put_text(const char *s) {
    do {
        store_bytes[store_size++] = (unsigned char)*s;
    } while (*s++);
}
static_assert((MAX_BODY + 81 + 12) * MAX_ADDED + 512 < STORE_LIMIT);
static void snapshot(void) {
    if (store_version == cached_version) return;
    cached_version = store_version;
    store_size = 0;
    put_text(*LIVE_URL ? "EXS1" : "EXF1");
    put_text(db.client);
    put_text(db.selected);
    put_int(db.opened);
    put_int(db.online);
    put_int(db.nonce);
    for (int j = 0; j < 3; ++j) {
        Conversation *c = &db.threads[j];
        put_int(c->seeded);
        put_int(c->unread);
        put_int(c->sequence);
    }
    put_int(db.used);
    for (int j = 0; j < db.used; ++j) {
        Message *m = &db.entries[j];
        put_int(m->thread);
        put_int(m->order);
        put_int(m->queued);
        put_text(m->id);
        put_text(m->body);
    }
}
int ex_store_version(void) { return store_version; }
int ex_store_size(void) {
    snapshot();
    return store_size;
}
const unsigned char *ex_store_data(void) {
    snapshot();
    return store_bytes;
}
unsigned char *ex_store_buffer(void) {
    cached_version = -1;
    return store_bytes;
}
static int get_int(Reader *r, int limit) {
    if (r->error || r->at + 4 > r->size) {
        r->error = 1;
        return 0;
    }
    unsigned v = 0;
    for (int j = 0; j < 4; ++j)
        v |= (unsigned)r->data[r->at++] << (8 * j);
    if (v > (unsigned)limit) {
        r->error = 1;
        return 0;
    }
    return (int)v;
}
static bool get_text(Reader *r, char *dst, int cap) {
    for (int i = 0; !r->error && i < cap && r->at < r->size; ++i) {
        dst[i] = (char)r->data[r->at++];
        if (!dst[i]) return utf8_valid(dst, i);
    }
    return false;
}
static bool client_id(const char *s) {
    if (!s) return false;
    for (int i = 0; i < 32; ++i)
        if (!((s[i] >= 'a' && s[i] <= 'f') || (s[i] >= '0' && s[i] <= '9'))) return false;
    return !s[32];
}
void ex_store_client(const char *id) {
    if (*db.client || !client_id(id)) return;
    store_copy(db.client, sizeof db.client, id);
    store_changed();
}
int ex_store_load(const unsigned char *bytes, int size) {
    if (!bytes || size < 1 || size > STORE_LIMIT || channel.token) return 0;
    static Store copy;
    Reader r = {.data = bytes, .size = size};
    char tag[5];
    if (!get_text(&r, tag, sizeof tag) || !equal(tag, *LIVE_URL ? "EXS1" : "EXF1") ||
        !get_text(&r, copy.client, sizeof copy.client) || !client_id(copy.client) ||
        !get_text(&r, copy.selected, sizeof copy.selected))
        return 0;
    copy.opened = get_int(&r, 1);
    copy.online = get_int(&r, 1);
    copy.nonce = get_int(&r, 2147483647);
    for (int j = 0; j < 3; ++j) {
        Conversation *c = &copy.threads[j];
        *c = (Conversation){0};
        c->seeded = get_int(&r, 1);
        c->unread = get_int(&r, MAX_ADDED);
        c->sequence = get_int(&r, lengths[j] + MAX_ADDED);
        if (c->seeded) c->total = lengths[j];
    }
    int selected = thread_index(copy.selected);
    if ((copy.opened || *copy.selected) && (selected < 0 || !copy.threads[selected].seeded)) return 0;
    copy.used = get_int(&r, MAX_ADDED);
    for (int j = 0; j < copy.used; ++j) {
        Message *m = &copy.entries[j];
        m->thread = get_int(&r, 2);
        m->order = get_int(&r, lengths[m->thread] + MAX_ADDED);
        m->queued = get_int(&r, 1);
        if (!get_text(&r, m->id, sizeof m->id) || !valid_id(m->id, 80) ||
            !get_text(&r, m->body, sizeof m->body) || units(m->body) > 512)
            return 0;
        Conversation *c = &copy.threads[m->thread];
        if (!c->seeded || (!m->order && !m->queued) || (m->order && m->order <= lengths[m->thread]))
            return 0;
        if (m->order) ++c->total;
        if (m->queued && ++c->queued > 100) return 0;
        for (int k = 0; k < j; ++k) {
            Message *prev = &copy.entries[k];
            if (prev->thread == m->thread &&
                (equal(prev->id, m->id) || (m->order && prev->order == m->order)))
                return 0;
        }
    }
    if (r.error || r.at != size) return 0;
    for (int j = 0; j < copy.used; ++j)
        if (copy.entries[j].order > copy.threads[copy.entries[j].thread].total) return 0;
    for (int j = 0; j < 3; ++j) {
        Conversation *c = &copy.threads[j];
        if (c->unread > c->total || c->sequence != (*LIVE_URL ? c->total : c->seeded * lengths[j]))
            return 0;
    }
    db = copy;
    store_changed();
    cached_version = -1;
#ifdef EX_LIVE_PERSIST
    restore_store_state();
#endif
    render();
    return !overflow;
}
const char *ex_socket_url(void) { return LIVE_URL; }
int ex_socket_token(void) { return channel.token; }
const char *ex_socket_frame(void) { return *channel.frame ? channel.frame : channel.next; }
void ex_socket_pop(void) {
    if (*channel.frame)
        channel.frame[0] = 0;
    else
        channel.next[0] = 0;
}
int ex_socket_event(int token, const char *type, const char *json) {
    if (!channel.token || channel.token != token || !type) return 0;
    if (equal(type, "open"))
        channel.open = 1;
    else if (equal(type, "close") || equal(type, "error")) {
        channel.open = 0;
        channel.failed = equal(type, "error");
        channel.frame[0] = channel.next[0] = 0;
    } else if (equal(type, "message") && channel.open) {
        if (!incoming_frame(json)) {
            type = "Socket frame refused";
            channel.failed = 1;
            channel.open = 0;
        }
    } else
        return 0;
    store_copy(channel.status, sizeof channel.status, type);
    channel.serial = advance(channel.serial);
    pending = model;
    return commit();
}
#else
int ex_store_version(void) { return 0; }
int ex_store_size(void) { return 0; }
const unsigned char *ex_store_data(void) { return NULL; }
unsigned char *ex_store_buffer(void) { return NULL; }
int ex_store_load(const unsigned char *bytes, int size) {
    (void)bytes;
    (void)size;
    return 0;
}
void ex_store_client(const char *id) { (void)id; }
const char *ex_socket_url(void) { return ""; }
int ex_socket_token(void) { return 0; }
int ex_socket_event(int token, const char *type, const char *json) {
    (void)token;
    (void)type;
    (void)json;
    return 0;
}
const char *ex_socket_frame(void) { return ""; }
void ex_socket_pop(void) {}
#endif
