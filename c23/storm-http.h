// Only the still-current ticket may settle a lane. JSON documents are
// shared scratch space and no data points into them after return.
int ex_request_count(void) { return STORM_LANES + 2; }
int ex_request_token(int i) {
    if (overflow || i < 0 || i > CONTROL) return 0;
    return i == ADMIT     ? model.storm.open.token
           : i == CONTROL ? model.storm.control.token
                          : lanes[i].token;
}
const char *ex_request_method(int i) {
    return i == ADMIT || (i == CONTROL && model.storm.control.post) ? "POST" : "GET";
}
const char *ex_request_url(int i) {
    if (!ex_request_token(i)) return "";
    return i == ADMIT ? model.storm.open.url : i == CONTROL ? model.storm.control.url : lanes[i].url;
}
static double unsigned_field(const Json *body, const char *name, double fallback) {
    const Json *v = json_member(body, name);
    double n = json_num(v);
    return v && v->kind == J_NUMBER && n >= 0 && n <= 9007199254740991. && n == (long long)n ? n
                                                                                             : fallback;
}
static void accept_lane(int i, const Json *body, const char *error) {
    Lane *l = &lanes[i];
    l->token = 0;
    if (accepted_total < 2147483647) ++accepted_total;
    char want[128];
    storm_url(want, "wave ", l->wave, " lane ", i);
    if (!error &&
        !(unsigned_field(body, "wave", -1) == l->wave && unsigned_field(body, "lane", -1) == i &&
          equal(json_text(json_member(body, "value")), want)))
        error = "Invalid wave, lane or payload";
    // Body strings are compared only. Copy our bounded diagnostic or label.
    const char *text = error ? error : want;
    int k = 0;
    while (text[k] && k < 95) {
        l->message[k] = text[k];
        ++k;
    }
    l->message[k] = 0;
    lane_result(i, l->wave, !error, l->message);
}
#ifdef EX_MUTATIONS
static void accept_control(int i, const Json *body, const char *error) {
    StormCommand *c = i == ADMIT ? &model.storm.open : &model.storm.control;
    c->token = 0;
    Result *r = &model.replies[c->reply];
    *r = (Result){0};
    if (i == ADMIT) {
        double id = unsigned_field(body, "id", 0);
        if (!error && (!id || unsigned_field(body, "count", -1) != c->count))
            error = "Invalid wave admission";
        r->cells[0] = (Json){.kind = J_NUMBER, .key = "id", .number = error ? 0 : id};
        r->cells[1] = (Json){.kind = J_NUMBER, .key = "count", .number = error ? 0 : c->count};
        r->count = 3;
        copy_text(r->message, error ? error : "Wave admitted by local fixture");
    } else {
        static const char *names[] = {"received", "issued", "held"};
        for (int j = 0; j < 3; ++j)
            r->cells[j] =
                (Json){.kind = J_NUMBER, .key = names[j], .number = unsigned_field(body, names[j], 0)};
        r->count = 4;
        const Json *v = json_member(body, "message");
        const char *m = error ? error : v && v->kind == J_STRING ? json_text(v) : "Fixture snapshot";
        int n = 0;
        while (n < CAP && m[n])
            ++n;
        copy_text(r->message, n < CAP ? m : "Oversized fixture reply");
    }
    r->cells[r->count - 1] = (Json){.kind = J_STRING, .key = "message", .text = r->message};
}
#endif
int ex_respond_status(int i, int token, int status, const char *bytes, int length) {
    if (token <= 0 || token != ex_request_token(i)) return 0;
    static Document doc;
    const Json *json = NULL;
    const char *error = NULL;
    char message[CAP], code[16];
    if (status <= 0)
        error = "Transport Network";
    else if (status != 200)
        error = join(message, "HTTP ", integer_text(code, status));
    else if (length > 4096)
        error = "Oversized fixture reply";
    else if (!(json = json_read(&doc, bytes, length)))
        error = "Malformed fixture JSON";
    if (i < STORM_LANES)
        accept_lane(i, json, error);
#ifdef EX_MUTATIONS
    else
        accept_control(i, json, error);
#endif
    render();
    return 1;
}
int ex_respond(int i, int token, const char *bytes, int length) {
    return ex_respond_status(i, token, bytes ? 200 : 0, bytes, length);
}
#ifdef __wasm__
char *ex_response_buffer(void) {
    static char bytes[JSON_BYTES];
    return bytes;
}
#endif
