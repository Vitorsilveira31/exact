// The additional buffer makes parsing transactional. Rotate only after a
// successful render, keeping every other outstanding read independent.
#ifdef EX_SERVICES
static Document scratch_service;
static Document *service_buffer = &scratch_service;
int ex_service_count(void) { return EX_SERVICES; }
static bool service_valid(int i) { return !overflow && i >= 0 && i < EX_SERVICES; }
int ex_service_token(int i) { return service_valid(i) ? model.calls[i].token : 0; }
const char *ex_service_name(int i) { return service_valid(i) ? services[i].name : ""; }
const char *ex_service_args(int i) { return service_valid(i) ? model.calls[i].args : ""; }
int ex_service_refresh(int i) {
    if (!service_valid(i) || services[i].mutation >= 0) return 0;
    return model.calls[i].token = next_service();
}
int ex_service_reply(int i, int token, const char *bytes, int length) {
    if (token < 1 || ex_service_token(i) != token) return 0;
    Service *s = &services[i];
    const Json *value = json_read(service_buffer, bytes, length);
    if (value && (equal(s->name,"startReporting") || equal(s->name,"checkoutDisplayed"))) {
        if (value->kind!=J_BOOL || !value->number) value=NULL;
    } else if (value && (equal(s->name,"applyCoupon") || equal(s->name,"sendFeedback") ||
                         equal(s->name,"sendMessage"))) {
        if (value->kind!=J_STRING || !*value->text) value=NULL;
    } else if (value && equal(s->name,"geolocationPermission")) {
        const char *state=json_text(json_member(value,"state"));
        if (!equal(state,"granted") && !equal(state,"prompt") && !equal(state,"denied")) value=NULL;
    } else if (value && (equal(s->name,"enable") || equal(s->name,"captureScreens"))) {
        if(value->kind!=J_STRING || !*value->text) value=NULL;
    } else if (value && (equal(s->name,"requestCamera") || equal(s->name,"copyLabel"))) {
        if (value->kind!=J_BOOL) value=NULL;
    } else if (value && (value->kind != J_OBJECT || json_member(value, "error"))) value = NULL;
    pending = model;
    pending.calls[i].token = 0;
    pending.calls[i].failed = !value;
#ifdef EX_SERVICE_RESULTS
    if (s->mutation >= 0) {
        pending.replies[s->mutation] = (Result){.external = value, .failed = !value};
        // A failed feedback attempt keeps its draft for retry. Providers
        // with explicit cancellation handlers still receive an empty result.
        if (value || !equal(s->name,"sendFeedback")) pending.completed=s->mutation+1;
    }
#endif
    const Json *old = s->value;
    s->value = value;
    if (!commit()) {
        s->value = old;
        render();
        return 0;
    }
    Document *prev = s->active;
    s->active = service_buffer;
    service_buffer = prev;
    return 1;
}
#else
int ex_service_count(void) { return 0; }
int ex_service_token(int i) {
    (void)i;
    return 0;
}
const char *ex_service_name(int i) {
    (void)i;
    return "";
}
const char *ex_service_args(int i) {
    (void)i;
    return "";
}
int ex_service_refresh(int i) {
    (void)i;
    return 0;
}
int ex_service_reply(int i, int token, const char *bytes, int length) {
    (void)i;
    (void)token;
    (void)bytes;
    (void)length;
    return 0;
}
#endif
