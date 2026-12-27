// Data ports use the same Json field access as projected HTTP responses.
// All mutable values live in the transactional model. These small records
// are reconstructed from the published model on each render.
// apps/web-fixture/data/app.ts and its native data port both count U+0061.
// In UTF-8, only a standalone ASCII byte can match this code unit.
[[maybe_unused]] static const Json *count_letters(Json *out,const char *text) {
    int total=0;
    for (;*text;++text) if (*text=='a') ++total;
    *out=(Json){.kind=J_NUMBER,.number=total};
    return out;
}
static Json provider_object(Json *fields, int count) {
    for (int j = 1; j < count; ++j)
        fields[j - 1].next = &fields[j];
    return (Json){.kind = J_OBJECT, .first = fields, .count = count};
}

// apps/module-fixture/data/src/lib.rs. The location API is never called
// until the action changes the request number from zero.
typedef struct {
    int token, available, state, accuracy;
    double asked;
    char text[CAP];
} GeoData;
[[maybe_unused]] static void geo_init(GeoData *g) {
    // The default for the headless substitute in packages/geolocation/exact.json.
    g->available = 1;
    g->state = EX_GEO_PROMPT;
    copy_text(g->text, "none");
}
[[maybe_unused]] static const Json *geo_status_record(const GeoData *g) {
    static const char *states[] = {"unknown", "prompt", "granted", "denied"};
    static const char *accuracy[] = {"unknown", "precise", "approximate"};
    static Json fields[3], record;
    fields[0] = (Json){.key = "available", .kind = J_BOOL, .number = g->available};
    fields[1] = (Json){.key = "state", .kind = J_STRING, .text = states[g->state]};
    fields[2] = (Json){.key = "accuracy", .kind = J_STRING, .text = accuracy[g->accuracy]};
    record = provider_object(fields, 3);
    return &record;
}
[[maybe_unused]] static const Json *geo_position_record(GeoData *g, double asked) {
    static Json field, record;
    static int sequence;
    if (asked != g->asked) {
        g->asked = asked;
        if (sequence == 2147483647) sequence = 0;
        g->token = asked > 0 ? ++sequence : 0;
        if (!g->token) copy_text(g->text, "none");
    }
    field = (Json){.key = "text", .kind = J_STRING, .text = g->text};
    record = provider_object(&field, 1);
    return &record;
}

// apps/listen-fixture/app.ts. The transport owns the connections. The
// mapper keeps their IDs for deferred answers and the last 20 lines.
enum { ECHO_WAITING = 128 };
typedef struct {
    int supported, on, takeover, waiting[ECHO_WAITING], queued, answer;
    int seen, count;
    char path[CAP], status[CAP], lines[EX_ECHO_ROWS][CAP];
} EchoData;
[[maybe_unused]] static const Json *echo_record(EchoData *e, const char *path, int on, int takeover) {
    static Json record, fields[4], rows[EX_ECHO_ROWS], cells[EX_ECHO_ROWS][2];
    static char keys[EX_ECHO_ROWS][16];
    if (e->on != on || !equal(e->path, path) || e->takeover != takeover) {
        e->on = on;
        e->takeover = takeover;
        e->queued = e->answer = 0;
        copy_text(e->path, path);
        copy_text(e->status, on ? "" : "off");
    }
    fields[0] =
        (Json){.key = "status", .kind = J_STRING, .text = e->supported ? e->status : "unsupported"};
    fields[1] = (Json){.key = "supported", .kind = J_BOOL, .number = e->supported};
    fields[2] = (Json){.key = "waiting", .kind = J_NUMBER, .number = e->queued};
    fields[3] =
        (Json){.key = "lines", .kind = J_ARRAY, .count = e->count, .first = e->count ? rows : NULL};
    record = provider_object(fields, 4);
    for (int j = 0; j < e->count; ++j) {
        int number = e->seen - e->count + j + 1;
        integer_text(keys[j], number);
        cells[j][0] = (Json){.kind = J_STRING, .key = "key", .text = keys[j]};
        cells[j][1] =
            (Json){.kind = J_STRING, .key = "text", .text = e->lines[(number - 1) % EX_ECHO_ROWS]};
        rows[j] = provider_object(cells[j], 2);
        if (j) rows[j - 1].next = &rows[j];
    }
    return &record;
}
static void echo_remove(EchoData *e, int at) {
    for (int j = at + 1; j < e->queued; ++j)
        e->waiting[j - 1] = e->waiting[j];
    --e->queued;
}
[[maybe_unused]] static bool echo_answer(EchoData *e) {
    if (!e->queued || e->answer) return false;
    e->answer = e->waiting[0];
    echo_remove(e, 0);
    return true;
}
