// Wire format for the checkout sample. No SDK credentials or device metadata.
// The host provides fresh event IDs and transports the completed UTF-8 envelope.
#ifdef EX_SENTRY
static struct {
    int token;
    char result[35];
} reports[EX_SERVICES];

static bool event_id(const char *v) {
    if (!v) return false;
    for (int j = 0; j < 32; ++j)
        if (!(v[j] >= 'a' && v[j] <= 'f') && !(v[j] >= '0' && v[j] <= '9')) return false;
    return !v[32];
}
static void report_time(JsonWriter *w, double ms) {
    char digits[32];
    long long stamp = (long long)ms;
    json_raw(w, decimal(digits, (double)(stamp / 1000)));
    json_emit(w, '.');
    for (int n = 100; n; n /= 10) json_emit(w, '0' + stamp / n % 10);
}
int ex_report_start(int i, int token, double epoch_ms) {
    if (token <= 0 || ex_service_token(i) != token || !equal(ex_service_name(i), "startReporting")) return 0;
    if (!(epoch_ms > 0 && epoch_ms <= 9007199254740991.)) return ex_service_reply(i, token, NULL, 0);
    model.epoch = (double)(long long)epoch_ms;
    return ex_service_reply(i, token, "true", 4);
}
static void display_item(JsonWriter *w, const char *id, const Json *params) {
    double start = json_num(json_member(params, "epochAtZero"));
    double initial = json_num(json_member(params, "initialAt")) - start;
    double full = json_num(json_member(params, "fullAt")) - start;
    char digits[32];
    json_raw(w, ",\"type\":\"transaction\",\"transaction\":\"Checkout\",\"start_timestamp\":");
    report_time(w, start);
    json_raw(w, ",\"contexts\":{\"trace\":{\"op\":\"ui.load\",\"trace_id\":");
    json_quote(w, id);
    json_raw(w, ",\"span_id\":");
    json_quote(w, id + 16);
    json_raw(w, "}},\"measurements\":{\"time_to_initial_display\":{\"unit\":\"millisecond\",\"value\":");
    json_raw(w, decimal(digits, initial));
    json_raw(w, "},\"time_to_full_display\":{\"unit\":\"millisecond\",\"value\":");
    json_raw(w, decimal(digits, full));
    json_raw(w, "}}");
}
const char *ex_report_envelope(int i, int token, const char *id, double now_ms) {
    if (token <= 0 || ex_service_token(i) != token || !event_id(id) ||
        !(now_ms > 0 && now_ms <= 9007199254740991.)) return "";
    const char *name = ex_service_name(i);
    bool display = equal(name, "checkoutDisplayed"), feedback = equal(name, "sendFeedback");
    bool message = equal(name, "sendMessage");
    if (!display && !feedback && !message && !equal(name, "applyCoupon")) return "";
    static Document args;
    static char envelope[8192];
    const char *data = ex_service_args(i);
    int n = 0;
    while (data[n]) ++n;
    const Json *params = json_read(&args, data, n);
    const char *original = feedback ? json_text(json_member(params, "eventId")) : id;
    if (!params || !event_id(original)) return "";
    JsonWriter body = {.out = envelope, .cap = sizeof envelope};
    JsonWriter *w = &body;
    json_raw(w, "{\"event_id\":");
    json_quote(w, id);
    json_raw(w, ",\"dsn\":\"http://public@127.0.0.1:48761/1\"}\n{\"type\":");
    json_quote(w, display ? "transaction" : feedback ? "feedback" : "event");
    json_raw(w, "}\n{\"event_id\":");
    json_quote(w, id);
    json_raw(w, ",\"environment\":\"development\",\"release\":\"dev.exact.sentrysample@local\",");
#ifdef __wasm__
    json_raw(w, "\"platform\":\"javascript\",\"timestamp\":");
#else
    json_raw(w, "\"platform\":\"native\",\"timestamp\":");
#endif
    report_time(w, now_ms);
    if (display) {
        display_item(w, id, params);
    } else if (feedback) {
        json_raw(w, ",\"type\":\"feedback\",\"level\":\"info\",\"tags\":{\"example\":\"checkout\"},"
                    "\"contexts\":{\"feedback\":{\"source\":\"custom\",\"associated_event_id\":");
        json_quote(w, original);
        json_raw(w, ",\"message\":");
        json_quote(w, json_text(json_member(params, "message")));
        json_raw(w, "}}");
    } else if (message) {
        json_raw(w, ",\"level\":\"info\",\"message\":\"Checkout opened\",\"tags\":{\"example\":\"checkout\"}");
    } else {
        json_raw(w, ",\"exception\":{\"values\":[{\"type\":\"CheckoutError\",\"value\":\"The coupon has expired.\","
                    "\"mechanism\":{\"type\":\"generic\",\"handled\":true}}]},"
                    "\"level\":\"error\",\"user\":{\"id\":\"demo-customer\"},"
                    "\"tags\":{\"example\":\"checkout\",\"screen\":\"checkout\"},"
                    "\"fingerprint\":[\"{{ default }}\",\"coupon-expired\"],"
                    "\"contexts\":{\"error\":{\"code\":42},\"coupon\":{\"reason\":\"expired\",\"applied\":false,\"attempt\":1},"
                    "\"flags\":{\"values\":[{\"flag\":\"new-coupon-flow\",\"result\":true}]}},"
                    "\"breadcrumbs\":[{\"category\":\"ui.action\",\"level\":\"info\",\"message\":\"Apply coupon\"}]");
    }
    json_raw(w, "}\n");
    envelope[w->n] = 0;
    if (overflow) return "";
    reports[i].token = token;
    JsonWriter result = {.out = reports[i].result, .cap = sizeof reports[i].result};
    if (display) json_raw(&result, "true");
    else json_quote(&result, original);
    result.out[result.n] = 0;
    return envelope;
}
int ex_report_finish(int i, int token, int ok) {
    if (token <= 0 || ex_service_token(i) != token) return 0;
    if (!ok) return ex_service_reply(i, token, NULL, 0);
    if (token != reports[i].token) return 0;
    return ex_service_reply(i, token, reports[i].result, reports[i].result[0] == '"' ? 34 : 4);
}
#else
int ex_report_start(int i, int token, double epoch_ms) {
    (void)i; (void)token; (void)epoch_ms;
    return 0;
}
const char *ex_report_envelope(int i, int token, const char *id, double now_ms) {
    (void)i; (void)token; (void)id; (void)now_ms;
    return "";
}
int ex_report_finish(int i, int token, int ok) {
    (void)i; (void)token; (void)ok;
    return 0;
}
#endif
