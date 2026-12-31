#ifdef EX_ACTIVITIES
int ex_activity_token(void) { return overflow ? 0 : model.activities.token; }
int ex_activity_op(void) { return ex_activity_token() ? model.activities.op : 0; }
const char *ex_activity_kind(void) { return ex_activity_token() ? model.activities.kind : ""; }
const char *ex_activity_id(void) { return ex_activity_token() ? model.activities.id : ""; }
const char *ex_activity_title(void) { return ex_activity_token() ? model.activities.title : ""; }
const char *ex_activity_detail(void) { return ex_activity_token() ? model.activities.detail : ""; }
const char *ex_activity_chip(void) { return ex_activity_token() ? model.activities.chip : ""; }
const char *ex_activity_alert(void) { return ex_activity_token() ? model.activities.alert : ""; }
double ex_activity_time(void) { return ex_activity_token() ? model.activities.when : -1; }
double ex_activity_progress(void) { return ex_activity_token() ? model.activities.progress : -1; }
int ex_activity_enable(double epoch) {
    if (overflow || !(epoch >= 0 && epoch <= 9007199254740991.)) return 0;
    pending = model;
    pending.activities.linked = 1;
#ifdef EX_CLOCK
    pending.epoch = epoch;
#endif
    return commit();
}
int ex_activity_reset(void) {
    if (overflow || !model.activities.linked || ex_activity_token()) return 0;
    pending = model;
    pending.activities.count = 0;
    return commit();
}
int ex_activity_restore(const char *id, int ended, int promoted) {
    if (overflow || !model.activities.linked || ex_activity_token()) return 0;
    pending = model;
    ActivityFact a = {.ended = !!ended, .promoted = !!promoted};
    if (!activity_key(a.id, id)) return 0;
    ActivityStore *s = &pending.activities;
    int at = activity_index(s, id);
    // The restore API carries no kind. Preserve known facts and use the
    // first declared kind for a notification restored after a restart.
    if (!activity_key(a.kind, at < 0 ? activity_kinds[0] : s->facts[at].kind)) return 0;
    if (at < 0) {
        if (s->count == EX_ROWS) return 0;
        at = s->count++;
    }
    s->facts[at] = a;
    return commit();
}
#else
int ex_activity_token(void) { return -1; }
int ex_activity_op(void) { return 0; }
const char *ex_activity_kind(void) { return ""; }
const char *ex_activity_id(void) { return ""; }
const char *ex_activity_title(void) { return ""; }
const char *ex_activity_detail(void) { return ""; }
const char *ex_activity_chip(void) { return ""; }
const char *ex_activity_alert(void) { return ""; }
double ex_activity_time(void) { return -1; }
double ex_activity_progress(void) { return -1; }
int ex_activity_enable(double epoch) {
    (void)epoch;
    return 0;
}
int ex_activity_reset(void) { return 0; }
int ex_activity_restore(const char *id, int ended, int promoted) {
    (void)id;
    (void)ended;
    (void)promoted;
    return 0;
}
#endif
#ifdef EX_ACTIVITY_SEND
int ex_activity_ack(int token, const char *id, int promoted) {
    if (token <= 0 || token != ex_activity_token()) return 0;
    pending = model;
    ActivityStore *s = &pending.activities;
    Result *result = &pending.replies[s->reply];
    s->token = 0;
    *result = (Result){.failed = 1};
    int i = 0;
    while (activity_kinds[i] && !equal(s->kind, activity_kinds[i])) ++i;
    if (!activity_kinds[i] || !activity_key(result->id, id)) return commit();
    int k = activity_index(s, id);
    if (s->op == 1) {
        if (k >= 0 || s->count == EX_ROWS) return commit();
        k = s->count++;
        s->facts[k] = (ActivityFact){0};
        activity_key(s->facts[k].id, id);
        activity_key(s->facts[k].kind,s->kind);
    } else if (k < 0 || !equal(s->id, id))
        return commit();
    result->failed = 0;
    result->count = 1;
    s->facts[k].promoted = !!promoted;
    if (s->op == 3) {
        --s->count;
        for (int j = k; j < s->count; ++j)
            s->facts[j] = s->facts[j + 1];
    } else if (s->op == 4)
        s->facts[k].ended = 1;
    return commit();
}
#else
int ex_activity_ack(int token, const char *id, int promoted) {
    (void)token;
    (void)id;
    (void)promoted;
    return 0;
}
#endif
int ex_run_tool(const char *name) {
#ifdef EX_TOOLS
    if (overflow || !name) return 0;
    pending = model;
    return tool_action(name) && commit();
#else
    (void)name;
    return 0;
#endif
}
