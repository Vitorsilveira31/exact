// A fragment is a template for child routes. Index positions before
// expansion so forward declarations and unused cycles are checked too.
typedef struct {
    char *id;
    Position body;
    bool active, checked;
} RouteFragment;
static RouteFragment route_fragments[256];
static int route_fragment_count;
static bool mounted_fragments;
static const RouteDecl *outlet_route;

static void skip_route_line(void) {
    p+=strlen(p);
    next();
}
static void skip_route_body(int level) {
    skip_route_line();
    while (indent>level) skip_route_line();
}
static bool route_fragment_header(void) {
    char *start=p;
    if (take("fragment")) {
        space();
        if (alpha(*p)) return true;
    }
    p=start;
    return false;
}
static char *route_fragment_call(void) {
    char *start=p;
    if (alpha(*p)) {
        while (part(p)) ++p;
        int n=(int)(p-start);
        if (take("(")) {
            need(")");
            return format("%.*s",n,start);
        }
    }
    p=start;
    return NULL;
}
static RouteFragment *find_route_fragment(const char *id) {
    for (int i=0;i<route_fragment_count;++i)
        if (eq(id,route_fragments[i].id)) return &route_fragments[i];
    fail("syntax-expected: declare route fragment '%s'",id);
}
static void check_route_fragment(RouteFragment *f) {
    if (f->checked) return;
    if (f->active) fail("syntax-fragment-cycle: recursive call to '%s'",f->id);
    enter();
    Position caller=position();
    f->active=true;
    restore(f->body);
    while (indent>=f->body.indent) {
        char *use=route_fragment_call();
        if (use) {
            check_route_fragment(find_route_fragment(use));
            next();
        } else {
            if (take("redirect")) fail("syntax-route-redirect: declare redirects outside fragments");
            if (take("tab") || take("notfound")) fail("syntax-expected: expected a named child route");
            name();
            space();
            if (*p!='"' || p[1]=='/' || p[1]=='"')
                fail("syntax-expected: a fragment needs a relative child pattern");
            skip_route_line();
        }
    }
    restore(caller);
    f->active=false;
    f->checked=true;
    --depth;
}
static void index_route_fragments(int level) {
    Position first=position();
    while (indent==level) {
        if (!route_fragment_header()) {
            skip_route_body(level);
            continue;
        }
        char *id=name();
        for (int i=0;i<route_fragment_count;++i)
            if (eq(id,route_fragments[i].id)) fail("duplicate route fragment '%s'",id);
        if (route_fragment_count==256) fail("too many route fragments");
        need("(");
        need(")");
        block(level);
        route_fragments[route_fragment_count++]=(RouteFragment){.id=id,.body=position()};
        while (indent>level) skip_route_line();
    }
    for (int i=0;i<route_fragment_count;++i) check_route_fragment(&route_fragments[i]);
    restore(first);
}

// Resolve in the mounted instance, so the same screen under two parents
// navigates to the corresponding child and retains that visit's parameters.
static RouteDecl *relative_route(const char *name) {
    if (outlet_route && *name && !strchr(name,'.')) {
        for (int i=0;i<route_count;++i) {
            RouteDecl *r=&routes[i];
            if (r->parent!=outlet_route-routes) continue;
            const char *dot=strrchr(r->name,'.');
            if (eq(dot ? dot+1 : r->name,name)) return r;
        }
    }
    fail("route-unknown: no child route './%s' on this outlet",name);
}

// A known segment can select an earlier route at just one of several mounts.
static char *decimal(char *dst,double value);
static const char *path_literal(Expr value) {
    char text[CAP];
    if (decoded_bytes(value.code,text)) {
        if (!*text || eq(text,".") || eq(text,".."))
            fail("route-unknown: a path parameter cannot be empty, '.' or '..'");
        return format("%s",text);
    }
    if (value.type==BOOL) {
        if (eq(value.code,"1")) return "true";
        if (eq(value.code,"0")) return "false";
    }
    if (value.type==NUMBER) {
        bool negative=!strncmp(value.code,"(-(double)",10);
        const char *start=value.code+(negative ? 10 : 0);
        char *end;
        double number=strtod(start,&end);
        if (end!=start && eq(end,negative ? ")" : ""))
            return format("%s",decimal(text,negative ? -number : number));
    }
    return NULL;
}
