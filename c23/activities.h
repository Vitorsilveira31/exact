// Project the original fixture's Android departure mapping. The private
// state and OS notification handles are distinct from the visible list.
typedef struct {
    char id[128], kind[128];
    int ended, promoted;
} ActivityFact;
typedef struct {
    ActivityFact facts[EX_ROWS];
    int count, linked, token, reply, op;
    char id[128], kind[128], title[CAP], detail[CAP], chip[CAP], alert[CAP];
    double when, progress;
} ActivityStore;
[[maybe_unused]] static double timestamp_value(double value) {
    if (value >= -9007199254740991. && value <= 9007199254740991.) return value;
    overflow = 1;
    return 0;
}
[[maybe_unused]] static const Json *clock_record(double epoch) {
    static Json field, clock;
    field = (Json){.kind = J_NUMBER, .key = "epochAtZero", .number = epoch};
    clock = provider_object(&field, 1);
    return &clock;
}
[[maybe_unused]] static const Json *activity_records(const ActivityStore *s) {
    static Json record, fields[2], rows[EX_ROWS], cells[EX_ROWS][4];
    for (int j = 0; j < s->count; ++j) {
        const ActivityFact *a = &s->facts[j];
        Json *v = cells[j];
        v[0] = (Json){.kind = J_STRING, .key = "id", .text = a->id};
        v[1] = (Json){.kind = J_STRING, .key = "kind", .text = *a->kind?a->kind:"departure"};
        v[2] = (Json){.kind = J_STRING, .key = "activityState", .text = a->ended ? "ended" : "active"};
        v[3] = (Json){.kind = J_BOOL, .key = "promoted", .number = a->promoted};
        rows[j] = provider_object(v, 4);
        if (j) rows[j - 1].next = &rows[j];
    }
    fields[0] = (Json){.kind = J_BOOL, .key = "linked", .number = s->linked};
    fields[1] =
        (Json){.kind = J_ARRAY, .key = "activities", .first = s->count ? rows : NULL, .count = s->count};
    record = provider_object(fields, 2);
    return &record;
}
static int activity_index(const ActivityStore *s, const char *id) {
    for (int j = 0; j < s->count; ++j)
        if (equal(s->facts[j].id, id)) return j;
    return -1;
}
static bool activity_key(char dest[128], const char *id) {
    if (!id || !*id) return false;
    int n = 0;
    while (n < 128 && id[n])
        ++n;
    if (n == 128 || !utf8_valid(id, n)) return false;
    for (int j = 0; j <= n; ++j)
        dest[j] = id[j];
    return true;
}
[[maybe_unused]] static void activity_request(ActivityStore *s, Result *result, int reply, int op,
                                              const char *key, const char *title, const char *detail,
                                              const char *chip, double when, double progress,
                                              const char *alert) {
    if (s->token) return;
    *result = (Result){.failed = 1};
    if (!s->linked) return;
    if (op == 1) {
        if (s->count >= EX_ROWS || !activity_key(s->kind, key)) return;
        s->id[0] = 0;
    } else {
        int index = activity_index(s, key);
        if (index < 0 || s->facts[index].ended || !activity_key(s->id, key)) return;
        activity_key(s->kind, *s->facts[index].kind?s->facts[index].kind:"departure");
    }
    static int next;
    if (next == 2147483647) next = 0;
    s->token = ++next;
    s->reply = reply;
    s->op = op;
    s->when = when;
    s->progress = progress;
    copy_text(s->title, title);
    copy_text(s->detail, detail);
    copy_text(s->chip, chip);
    copy_text(s->alert, alert);
    result->failed = 0;
    result->pending = 1;
}
