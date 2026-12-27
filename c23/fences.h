// @exact/geofencing projection. The OS owns registration and returns
// an acknowledgement before a requested change appears in the list.
enum { FENCE_LIMIT = 20, REGION_NAME = 128 };
typedef struct {
    char name[REGION_NAME];
    double lat, lon, radius;
    int inside;
} Region;
typedef struct {
    Region items[FENCE_LIMIT], request;
    int available, state, count, token, remove, reply;
    char title[CAP], body[CAP];
} FenceStore;
static int region_index(const FenceStore *s, const char *name) {
    if (name)
        for (int i = 0; i < s->count; ++i)
            if (equal(s->items[i].name, name)) return i;
    return -1;
}
static bool region_valid(const char *name, double lat, double lon, double radius) {
    if (!name || !*name ||
        !(lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180 && radius >= 100 && radius <= 2147483647))
        return false;
    int i = 0;
    while (i < REGION_NAME && name[i])
        ++i;
    return i < REGION_NAME && utf8_valid(name, i);
}
static Region make_region(const char *name, double lat, double lon, double radius) {
    Region r = {.lat = lat, .lon = lon, .radius = radius, .inside = -1};
    for (int i = 0; i < REGION_NAME - 1 && name[i]; ++i)
        r.name[i] = name[i];
    return r;
}
[[maybe_unused]] static void fence_request(FenceStore *s, int reply, bool remove, const char *name,
                                           double lat, double lon, double radius) {
    static int token;
    int i = region_index(s, name);
    if (s->token || !s->available) return;
    if (remove) {
        if (i < 0) return;
        s->request = s->items[i];
    } else {
        if (!region_valid(name, lat, lon, radius) || (i < 0 && s->count == FENCE_LIMIT)) return;
        s->request = make_region(name, lat, lon, radius);
    }
    s->remove = remove;
    s->reply = reply;
    if (token == 2147483647) token = 0;
    s->token = ++token;
}
static Json region_view(const Region *r, Json *v) {
    v[0] = (Json){.kind = J_STRING, .key = "name", .text = r->name};
    v[1] = (Json){.kind = J_NUMBER, .key = "latitude", .number = r->lat};
    v[2] = (Json){.kind = J_NUMBER, .key = "longitude", .number = r->lon};
    v[3] = (Json){.kind = J_NUMBER, .key = "radius", .number = r->radius};
    v[4] = (Json){.kind = r->inside < 0 ? J_NULL : J_BOOL, .key = "inside", .number = r->inside};
    return provider_object(v, 5);
}
[[maybe_unused]] static const Json *fence_records(const FenceStore *s) {
    static Json list, rows[FENCE_LIMIT], fields[FENCE_LIMIT][5];
    for (int j = 0; j < s->count; ++j) {
        rows[j] = region_view(&s->items[j], fields[j]);
        if (j) rows[j - 1].next = &rows[j];
    }
    list = (Json){.kind = J_ARRAY, .count = s->count, .first = s->count ? rows : NULL};
    return &list;
}
[[maybe_unused]] static const Json *fence_status_record(const FenceStore *s) {
    static const char *states[] = {"unknown", "prompt", "granted", "denied"};
    static Json record, v[2];
    v[0] = (Json){.kind = J_BOOL, .key = "available", .number = s->available};
    v[1] = (Json){.kind = J_STRING, .key = "state", .text = states[s->state]};
    record = provider_object(v, 2);
    return &record;
}
