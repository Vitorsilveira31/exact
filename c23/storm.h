// apps/completion-storm/data/src/lib.rs. The two control slots remain
// available while any number of independent reads are held by the server.
enum { STORM_LANES = 128, ADMIT = 128, CONTROL = 129 };
typedef struct {
    int token, reply, count, post;
    char url[128];
} StormCommand;
typedef struct {
    StormCommand open, control;
    int emitted, accepted;
} Storm;
typedef struct {
    double wave;
    int token;
    Json record, cells[4];
    char message[96], url[128];
} Lane;
static Lane lanes[STORM_LANES];
static int emitted_total, accepted_total;
static int storm_ticket(void) {
    static int token;
    if (token == 2147483647) token = 0;
    return ++token;
}
static int storm_setting(const char *s, int min, int max, int fallback) {
    if (*s == '+') ++s;
    if (!*s) return fallback;
    unsigned long long v = 0;
    while (*s) {
        if (*s < '0' || *s > '9') return fallback;
        unsigned d = *s++ - '0';
        if (v > (~0ULL - d) / 10) return fallback;
        v = v * 10 + d;
    }
    return v > (unsigned)max ? max : v < (unsigned)min ? min : (int)v;
}
[[maybe_unused]] static const Json *storm_settings(const char *count, const char *errors) {
    static Json record, cells[2];
    cells[0] = (Json){.kind = J_NUMBER, .key = "count", .number = storm_setting(count, 1, 128, 32)};
    cells[1] = (Json){.kind = J_NUMBER, .key = "errors", .number = storm_setting(errors, 0, 100, 0)};
    record = provider_object(cells, 2);
    return &record;
}
[[maybe_unused]] static void storm_sample(Storm *s) {
    s->emitted = emitted_total;
    s->accepted = accepted_total;
}
[[maybe_unused]] static const Json *storm_counters(const Storm *s) {
    static Json record, cells[2];
    cells[0] = (Json){.kind = J_NUMBER, .key = "emitted", .number = s->emitted};
    cells[1] = (Json){.kind = J_NUMBER, .key = "accepted", .number = s->accepted};
    record = provider_object(cells, 2);
    return &record;
}
static void lane_result(int i, double wave, int ok, const char *message) {
    Lane *l = &lanes[i];
    Json *v = l->cells;
    v[0] = (Json){.kind = J_NUMBER, .key = "wave", .number = wave};
    v[1] = (Json){.kind = J_NUMBER, .key = "lane", .number = i};
    v[2] = (Json){.kind = J_BOOL, .key = "ok", .number = ok};
    v[3] = (Json){.kind = J_STRING, .key = "message", .text = message};
    l->record = provider_object(v, 4);
}
[[maybe_unused]] static void storm_init(void) {
    emitted_total = accepted_total = 0;
    for (int i = 0; i < STORM_LANES; ++i) {
        lanes[i] = (Lane){0};
        lane_result(i, 0, 0, "Idle");
    }
}
// URLs consist of a fixed prefix and at most two nonnegative decimal
// integers up to 16 digits each. No address comes from user input.
static void storm_url(char dest[128], const char *prefix, double value, const char *key, int extra) {
    char digits[CAP];
    const char *parts[] = {prefix, decimal(digits, value), key};
    int at = 0;
    for (int k = 0; k < 3; ++k)
        for (const char *p = parts[k]; *p && at < 127; ++p)
            dest[at++] = *p;
    dest[at] = 0;
    if (*key && at < 116) integer_text(dest + at, extra);
}
[[maybe_unused]] static const Json *storm_lane(int i, double wave, double count, int active) {
    Lane *l = &lanes[i];
    double requested = active && i < count ? wave : 0;
    if (requested != l->wave) {
        l->wave = requested;
        l->token = 0;
        lane_result(i, 0, 0, "Idle");
        if (requested > 0) {
            l->token = storm_ticket();
            storm_url(l->url, "http://127.0.0.1:4319/api/hold?wave=", wave, "&lane=", i);
            if (emitted_total < 2147483647) ++emitted_total;
        }
    }
    return &l->record;
}
[[maybe_unused]] static void storm_open(Storm *s, Result *r, int reply, double count, double errors) {
    if (!(count >= 1 && count <= 128 && errors >= 0 && errors <= 100)) {
        overflow = 1;
        return;
    }
    s->open = (StormCommand){.token = storm_ticket(), .reply = reply, .post = 1, .count = (int)count};
    storm_url(s->open.url, "http://127.0.0.1:4320/api/open?count=", count, "&errors=", (int)errors);
    *r = (Result){.pending = 1};
}
[[maybe_unused]] static void storm_control(Storm *s, Result *r, int reply, double wave) {
    s->control = (StormCommand){.token = storm_ticket(), .reply = reply, .post = wave >= 0};
    if (wave >= 0)
        storm_url(s->control.url, "http://127.0.0.1:4320/api/release?wave=", wave, "", 0);
    else {
        const char stats[] = "http://127.0.0.1:4320/api/stats";
        for (unsigned j = 0; j < sizeof stats; ++j)
            s->control.url[j] = stats[j];
    }
    *r = (Result){.pending = 1};
}
[[maybe_unused]] static void storm_cancel(Storm *s, int reply) {
    if (s->open.reply == reply) s->open.token = 0;
    if (s->control.reply == reply) s->control.token = 0;
}
