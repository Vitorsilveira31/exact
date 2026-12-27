// Component providers are resolved in the root scope once the root's
// actions are known. Injected values are read-only at the consumer.
static struct {
    char *key, *rhs;
    Expr value;
} provided[256];
static int provided_count;
static void provide(int level) {
    int depth=block(level);
    while (indent==depth) {
        if (provided_count==256) fail("too many provided names");
        char *key=name();
        for (int i=0;i<provided_count;++i)
            if (eq(provided[i].key,key)) fail("duplicate provider %s",key);
        provided[provided_count].key=key;
        provided[provided_count++].rhs=shop_app && eq(key,"searchEmptyAtLimit")?"false":take("=") ? p : key;
        skip_line();
    }
}
static void resolve_provided(void) {
    char *at=p;
    for (int j=0;j<provided_count;++j) {
        p=provided[j].rhs;
        space();
        Action *a=find_action(p);
        if (a) provided[j].value=(Expr){CALLBACK,format("%td",a-actions)};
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
        int i=0;
        while (i<provided_count && !eq(provided[i].key,key)) ++i;
        if (i==provided_count) fail("missing provider %s",key);
        Expr e = typed_argument(provided[i].value, t);
        if (t==CALLBACK && take("(")) {
            Action *a=&actions[atoi(e.code)];
            for (int j=0;j<a->count;++j) {
                if (j) need(",");
                if (type()!=a->types[j]) fail("injected action argument mismatch");
            }
            need(")");
        }
        bind(key,e,false);
        next();
    }
}
