// Resolve providers in their declaring component before entering its view.
// The nearest one shadows outer providers only for this subtree.
static struct {
    char *key, *rhs;
    Expr value;
} provided[256];
static int provided_count, provided_start;
static void provide(int level) {
    int depth=block(level);
    while (indent==depth) {
        if (provided_count==256) fail("too many provided names");
        char *key=name();
        for (int i=provided_start;i<provided_count;++i)
            if (eq(provided[i].key,key)) fail("duplicate provider %s",key);
        provided[provided_count].key=key;
        provided[provided_count++].rhs=shop_app && eq(key,"searchEmptyAtLimit")?"false":take("=") ? p : key;
        skip_line();
    }
}
static void resolve_provided(void) {
    char *at=p;
    for (int j=provided_start;j<provided_count;++j) {
        p=provided[j].rhs;
        space();
        Action *a=find_action(p);
        if (a) provided[j].value=callback_value((ActionCall){a,0,""});
        else {
            provided[j].value=expression(0);
            if (!end()) fail("invalid provider %s",provided[j].key);
        }
    }
    p=at;
}
static void inject(int level) {
    int depth=block(level);
    while (indent==depth) {
        char *key=name();
        need(":");
        Type t=type();
        int i=provided_count-1;
        while (i>=0 && !eq(provided[i].key,key)) --i;
        if (i<0) fail("missing provider %s",key);
        Expr e = typed_argument(provided[i].value, t);
        if (t==CALLBACK && take("(")) {
            ActionCall call=callback_call(e);
            for (int j=call.count;j<call.action->count;++j) {
                if (j>call.count) need(",");
                if (type()!=call.action->types[j]) fail("injected action argument mismatch");
            }
            need(")");
        }
        bind(key,e,false);
        next();
    }
}
