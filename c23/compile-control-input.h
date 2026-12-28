// A select conveys the printed ID. Retain its entity while parsing its
// options, even if change precedes value or the option is in an optgroup.
static char *choice_value(Node *n, Expr value) {
    if (!id_type(value.type)) return as(value,STRING);
    n->choice=(Type)(value.type&~1u);
    return value.code;
}
static void check_choices(Node *n, const char *tag, const char *container) {
    if (eq(tag,"optgroup") && !style_value(n,"label")) fail("missing option group label");
    if (eq(tag,"select") && n->choice_handler &&
        n->choice_handler!=(n->choice ? n->choice : STRING))
        fail("type-handler-payload: handler must accept the select's choice type");
    if (!eq(tag,"option")) return;
    int owner=eq(container,"optgroup") ? nodes[n->parent].parent : n->parent;
    Type want=nodes[owner].choice;
    if (want!=n->choice) check_id(n->choice ? n->choice : STRING,want ? want : STRING);
}

static bool native_dual_input;
// The primary call receives input. A lone change uses that same slot but
// waits for a commit. When both are present, preserve the event payload
// type in each call regardless of the order of attributes in the source.
static void input_listener(Node *n,const char *key) {
    bool range=n->tag && eq(n->tag,"range");
    bool checkbox=n->kind==EX_TOGGLE && !n->radio;
    bool field=(n->kind==EX_INPUT && n->event==INPUT) ||
               (web_target && checkbox && n->event==CHANGE);
    if (n->call && field && !n->custom[19] &&
        ((eq(key,"change") && !n->commit) || (eq(key,"input") && n->commit))) {
        char *listener=handler(checkbox ? CHANGE : range ? RANGE_INPUT : INPUT);
        n->custom[19]=n->commit ? n->call : listener;
        if (n->commit) n->call=listener;
        n->commit=false;
        n->mask|=EX_CHANGE<<19;
        if (native_model_target && !range && uses_generic_host())
            native_input_events=native_dual_input=true;
        return;
    }
    if (n->call) fail("only one event per node");
    n->event=eq(key,"press") ? PRESS : eq(key,"input") ? INPUT : CHANGE;
    if (n->kind==EX_TOGGLE && n->event!=PRESS) {
        n->commit=web_target && n->event==CHANGE;
        n->event=CHANGE;
    }
    if (n->event!=PRESS && n->tag && eq(n->tag,"select")) {
        n->event=INPUT;
        n->call=invoke_handler(INPUT,true,&n->choice_handler);
        return;
    }
    if (n->radio && n->event==CHANGE) {
        n->call=handler(INPUT);
        return;
    }
    if (n->event==CHANGE && n->kind==EX_INPUT) {
        char *save=p;
        char *id=name();
        Action *a=find_action(id);
        Binding *callback=lookup(id);
        if (!a && callback && callback->value.type==CALLBACK)
            a=callback_call(callback->value).action;
        p=save;
        if (range || (a && a->count && a->types[a->count-1]==STRING)) {
            n->commit=true;
            n->event=INPUT;
        }
    }
    n->call=handler(range && n->event==INPUT ? RANGE_INPUT : n->event);
    n->press_action=press_action;
}
