#ifdef EX_FENCES
int ex_fence_token(void) { return overflow ? 0 : model.fences.token; }
const char *ex_fence_name(void) { return ex_fence_token() ? model.fences.request.name : ""; }
int ex_fence_remove(void) { return ex_fence_token() && model.fences.remove; }
double ex_fence_latitude(void) { return ex_fence_token() ? model.fences.request.lat : 0; }
double ex_fence_longitude(void) { return ex_fence_token() ? model.fences.request.lon : 0; }
double ex_fence_radius(void) { return ex_fence_token() ? model.fences.request.radius : 0; }
const char *ex_notification_title(void) { return model.fences.title; }
const char *ex_notification_body(void) { return model.fences.body; }
void ex_notification_done(void) { model.fences.title[0] = model.fences.body[0] = 0; }
int ex_fence_status(int available, int state) {
    if (overflow || state < 0 || state > EX_GEO_DENIED) return 0;
    pending = model;
    pending.fences.available = !!available;
    pending.fences.state = state;
    return commit();
}
static int region_put(FenceStore *s, Region r) {
    int i = region_index(s, r.name);
    if (i < 0) {
        if (s->count == FENCE_LIMIT) return -1;
        i = s->count++;
    }
    s->items[i] = r;
    return i;
}
int ex_fence_restore(const char *name, double lat, double lon, double radius) {
    if (overflow || !region_valid(name, lat, lon, radius) || ex_fence_token()) return 0;
    pending = model;
    return region_put(&pending.fences, make_region(name, lat, lon, radius)) >= 0 && commit();
}
int ex_fence_ack(int token, int ok) {
    if (token <= 0 || token != ex_fence_token()) return 0;
    pending = model;
    FenceStore *s = &pending.fences;
    s->token = 0;
    if (ok && s->remove) {
        int i = region_index(s, s->request.name);
        if (i >= 0) {
            --s->count;
            for (int j = i; j < s->count; ++j)
                s->items[j] = s->items[j + 1];
        }
    }
#ifdef EX_FENCE_REPLY
    if (!s->remove && s->reply >= 0) {
        Result *r = &pending.replies[s->reply];
        r->count = 0;
        if (ok && region_put(s, s->request) >= 0) {
            r->region = s->request;
            r->count = 5;
        }
    }
#endif
    return commit();
}
int ex_fence_event(const char *name, int inside, double timestamp) {
    int i = region_index(&model.fences, name);
    if (overflow || i < 0 || !(timestamp >= 0 && timestamp <= 9007199254740991.)) return 0;
    pending = model;
    Region *r = &pending.fences.items[i];
    r->inside = !!inside;
    Json fields[5], values[2];
    values[0] = region_view(r, fields);
    values[0].key = "geofence";
    values[1] = (Json){.kind = J_NUMBER, .key = "timestamp", .number = timestamp};
    Json event = provider_object(values, 2);
    crossing(inside, &event);
    return commit();
}
#else
int ex_fence_token(void) { return -1; }
int ex_fence_remove(void) { return 0; }
const char *ex_fence_name(void) { return ""; }
double ex_fence_latitude(void) { return 0; }
double ex_fence_longitude(void) { return 0; }
double ex_fence_radius(void) { return 0; }
const char *ex_notification_title(void) { return ""; }
const char *ex_notification_body(void) { return ""; }
void ex_notification_done(void) {}
int ex_fence_status(int available, int state) {
    (void)available;
    (void)state;
    return 0;
}
int ex_fence_restore(const char *name, double lat, double lon, double radius) {
    (void)name;
    (void)lat;
    (void)lon;
    (void)radius;
    return 0;
}
int ex_fence_ack(int token, int ok) {
    (void)token;
    (void)ok;
    return 0;
}
int ex_fence_event(const char *name, int inside, double timestamp) {
    (void)name;
    (void)inside;
    (void)timestamp;
    return 0;
}
#endif
