void ex_set_time(double ms) {
    if (ms >= clock_ms && ms <= 2147483647.0) {
#if defined(EX_SENTRY) || defined(EX_CALTRAIN)
        // Both the checkout protocol and schedule format integral epoch milliseconds.
        clock_ms = (int)ms;
#else
        clock_ms = ms;
#endif
    }
}
const char *ex_take_focus_id(void) {
#ifdef EX_TARGETS
    const char *s=model.focus_request;
    model.focus_request=NULL;
    if (s && !overflow) return s;
#endif
    return "";
}
#ifdef EX_TARGETS
static int take_control(const char **request) {
    const char *name = *request;
    *request = NULL;
    if (!name || !*name || overflow) return -1;
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && equal(name, ex_dom_id(i))) return i;
    if (request == &model.focus_request)
        for (int i = 0; i < ex_count(); ++i)
            if (ex_visible(i) && equal(name, ex_id(i))) return i;
    return -1;
}
int ex_take_fullscreen(void) { return take_control(&model.screen_request); }
int ex_take_focus_target(void) { return take_control(&model.focus_request); }
#else
int ex_take_fullscreen(void) { return -1; }
int ex_take_focus_target(void) { return -1; }
#endif
#ifdef EX_RETURN_BUTTON
static int return_scope(int i) {
    for (int p=ex_parent(i);p>=0;p=ex_parent(p))
        if (*ex_nav_key(p) || equal(ex_tag(p),"dialog")) return p;
    return -1;
}
#endif
int ex_submit(int i) {
#ifdef EX_RETURN_BUTTON
    if (ex_visible(i) && !ex_disabled(i) && ex_kind(i)==EX_INPUT && !equal(ex_tag(i),"textarea")) {
        int scope=return_scope(i);
        for (int j=0;j<ex_count();++j)
            if (ex_visible(j) && ex_kind(j)==EX_BUTTON && return_scope(j)==scope &&
                equal(property(j,"-exact-return-presses"),"default")) return ex_press(j);
    }
#endif
#ifdef EX_SUBMIT
    if (!ex_visible(i) || ex_disabled(i)) return 0;
    pending = model;
    if (!submit_input(i)) return 0;
    return commit();
#else
    (void)i;
    return 0;
#endif
}
int ex_video_event(int i, int kind, double value, const char *text) {
#ifdef EX_VIDEO
    if (!ex_visible(i) || ex_disabled(i) || (!equal(ex_tag(i), "video") && !equal(ex_tag(i),"audio"))) return 0;
    if (!(value >= 0 && value <= 2147483647.0)) return 0;
    if (!text) text = "";
    int n = 0;
    while (text[n])
        if (++n >= CAP) return 0;
    if (!utf8_valid(text, n)) return 0;
    pending = model;
    if (!send_media(i, kind, value, text)) return 0;
    return commit();
#else
    (void)i;
    (void)kind;
    (void)value;
    (void)text;
    return 0;
#endif
}
