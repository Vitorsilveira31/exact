// UI-thread callbacks. All host strings are copied before the next render.
#ifdef EX_GEO
int ex_geo_token(void) { return overflow ? 0 : model.geo.token; }
int ex_geo_status(int available, int state, int accuracy) {
    if (overflow || state < 0 || state > EX_GEO_DENIED || accuracy < 0 || accuracy > EX_APPROXIMATE)
        return 0;
    pending = model;
    pending.geo.available = !!available;
    pending.geo.state = state;
    pending.geo.accuracy = accuracy;
    return commit();
}
int ex_geo_reply(int token, double lat, double lon, const char *error) {
    if (token <= 0 || token != ex_geo_token()) return 0;
    pending = model;
    pending.geo.token = 0;
    if (error && *error) {
        if (!equal(error, "PERMISSION_DENIED") && !equal(error, "TIMEOUT") &&
            !equal(error, "POSITION_UNAVAILABLE"))
            return 0;
        join(pending.geo.text, "error ", error);
    } else {
        if (!(lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180)) return 0;
        char a[CAP], b[CAP], pair[CAP];
        join(pending.geo.text, join(pair, decimal(a, lat), ","), decimal(b, lon));
    }
    return commit();
}
#else
int ex_geo_token(void) { return -1; }
int ex_geo_status(int available, int state, int accuracy) {
    (void)available;
    (void)state;
    (void)accuracy;
    return 0;
}
int ex_geo_reply(int token, double lat, double lon, const char *error) {
    (void)token;
    (void)lat;
    (void)lon;
    (void)error;
    return 0;
}
#endif
int ex_take_focus(void) {
#ifdef EX_FOCUS
    int take = model.focus;
    model.focus = 0;
    return take;
#else
    return 0;
#endif
}
#ifdef EX_LISTEN
void ex_listen_enable(void) {
    if (overflow || model.listener.supported) return;
    pending = model;
    pending.listener.supported = 1;
    commit();
}
const char *ex_listen_path(void) {
    const EchoData *e = &model.listener;
    return !overflow && e->supported && e->on ? e->path : "";
}
int ex_listen_takeover(void) { return !!*ex_listen_path() && model.listener.takeover; }
void ex_listen_status(const char *status) {
    if (!status || !*ex_listen_path()) return;
    pending = model;
    copy_text(pending.listener.status, status);
    commit();
}
static bool echo_append(int id, const char *separator, const char *line, const char *suffix) {
    if (!*ex_listen_path() || id <= 0 || !line || model.listener.seen == 2147483647) return false;
    int len = 0;
    while (line[len])
        if (++len > 950) return false;
    if (!utf8_valid(line, len)) return false;
    pending = model;
    EchoData *e = &pending.listener;
    char number[16], prefix[CAP], body[CAP];
    char *dest = e->lines[e->seen++ % EX_ECHO_ROWS];
    if (e->count < EX_ECHO_ROWS) ++e->count;
    join(prefix, integer_text(number, id), separator);
    join(dest, prefix, join(body, line, suffix));
    return true;
}
const char *ex_listen_line(int id, const char *line) {
    static char reply[CAP];
    if (!echo_append(id, ": ", line, "")) return NULL;
    EchoData *e = &pending.listener;
    if (equal(line, "later")) {
        if (e->queued == ECHO_WAITING) return NULL;
        e->waiting[e->queued++] = id;
        return commit() ? "" : NULL;
    }
    if (equal(line, "bye")) {
        commit();
        return NULL;
    }
    join(reply, "echo: ", line);
    return commit() ? reply : NULL;
}
void ex_listen_end(int id, const char *reason) {
    if (!echo_append(id, " ended (", reason, ")")) return;
    EchoData *e = &pending.listener;
    for (int j = 0; j < e->queued;) {
        if (e->waiting[j] == id)
            echo_remove(e, j);
        else
            ++j;
    }
    if (e->answer == id) e->answer = 0;
    commit();
}
int ex_take_answer(void) {
    int id = model.listener.answer;
    model.listener.answer = 0;
    return id;
}
#else
void ex_listen_enable(void) {}
const char *ex_listen_path(void) { return ""; }
int ex_listen_takeover(void) { return 0; }
void ex_listen_status(const char *status) { (void)status; }
const char *ex_listen_line(int id, const char *line) {
    (void)id;
    (void)line;
    return NULL;
}
void ex_listen_end(int id, const char *reason) {
    (void)id;
    (void)reason;
}
int ex_take_answer(void) { return 0; }
#endif
