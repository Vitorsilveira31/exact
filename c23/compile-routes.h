// Contract router declarations and expressions. Names are validated identifiers.
// URL literals use the same escaping as other Contract strings.
typedef struct {
    char *name, *pattern, *detents, *component;
    int parent, tab;
    bool build;
    char *pattern_text, *param;
} RouteDecl;
static void enumerate_pages(RouteDecl *route);
static void emit_build_pages(void);
static RouteDecl routes[256];
static int route_count, tab_count, roots[EX_ROWS], tab_context = -1;
static bool tabbed;
static char *router, *back_call, *navigate_call;
static char *active_stack = "(&model.tabs[model.nav.selected])";

static void route_block(int level, int parent) {
    enter();
    while (indent == level) {
        if (shop_app && take("redirect")) {
            string();need("->");name();next();continue;
        }
        if (route_count == 256) fail("too many routes");
        int index = route_count++;
        RouteDecl *r = &routes[index];
        bool tab = take("tab");
        r->name = name();
        for (int i = 0; i < index; ++i)
            if (eq(routes[i].name, r->name)) fail("duplicate route '%s'", r->name);
        if (tab) {
            if (parent >= 0 || tab_count == EX_ROWS) fail("expected up to 16 top-level tabs");
            tabbed = true;
            r->tab = tab_count;
            roots[tab_count++] = index;
        } else
            r->tab = parent < 0 ? 0 : routes[parent].tab;
        r->parent = parent;
        if (eq(r->name, "notfound")) {
            if (tab || index == 0) fail("invalid notfound route");
            r->pattern = "\"\"";
        } else {
            space();
            if (p[0] != '"' || p[1] != '/') fail("a route must start with /");
            char *start=p;
            r->pattern = string();
            r->pattern_text=format("%.*s",(int)(p-start-2),start+1);
            if (take("modal")) {
                r->detents = "\"\"";
                if(duo && take("sizing")){need("=");string();}
                if (take("detents")) {
                    need("=");
                    r->detents = string();
                }
            }
        }
        space();
        if(duo && (*p && *p!=':')) {
            if(take("fullscreen")) r->detents="\"large\"";
            else if(!r->detents)need("split");
            while(!end()){
                name();need("=");space();
                if(*p=='"')string();
                else if(digit(*p))integer();
                else name();
            }
        }
        if (isupper((unsigned char)*p)) r->component=name();
        if (take("render")) {
            need("=");
            if (!take("request")) {
                need("build");
                r->build=true;
                if (take("pages")) enumerate_pages(r);
            }
            space();
            if (!r->component && isupper((unsigned char)*p)) r->component=name();
        }
        next();
        if (indent > level) route_block(indent, index);
    }
    --depth;
}
static void parse_routes(void) {
    router = name();
    route_block(block(0), -1);
    if (!tabbed) tab_count = 1;
}

static void emit_routes(void) {
    if (!router) return;
    emit_build_pages();
    puts("#define EX_ROUTES 1\nstatic const Route routes[] = {");
    for (int i = 0; i < route_count; ++i) {
        RouteDecl r = routes[i];
        printf("{\"%s\",%s,%d,%d},\n", r.name, r.pattern, r.parent, r.tab);
    }
    puts("};\nstatic const int roots[] = {");
    for (int i = 0; i < tab_count; ++i)
        printf("%d,", roots[i]);
    printf("};\nstatic const RouteTable route_table={routes,roots,%d,%d,%d};\n", route_count, tab_count,
           tabbed);
}

static char *nav_operation(void) {
    char *op = name();
    char *verb = eq(op, "back")      ? "NAV_BACK"
                 : eq(op, "select")  ? "NAV_SELECT"
                 : eq(op, "push")    ? "NAV_PUSH"
                 : eq(op, "replace") ? "NAV_REPLACE"
                 : eq(op, "open")    ? "NAV_OPEN"
                 : eq(op, "go")      ? "NAV_GO"
                                     : NULL;
    if (!verb) fail("unsupported route action '%s'", op);
    need("(");
    need(router);
    char *arg = "\"\"";
    if (!eq(op, "back")) {
        need(",");
        arg = as(expression(0), STRING);
    }
    need(")");
    return format("nav_apply(route_table,&pending.nav,pending.tabs,%s,%s);", verb, arg);
}

static char *nav_statement(void){
    need("=");
    space();
    char *at=p;
    char *op=name();
    p=at;
    Binding *local_nav=lookup(op);
    if (local_nav && local_nav->value.type==STACK && !strncmp(local_nav->value.code,"(&preview",9)) {
        int slot=atoi(local_nav->value.code+9);
        need(op);
        return format("pending.nav=preview%d_nav;for(int j=0;j<%d;++j) pending.tabs[j]=preview%d[j];",
                      slot,tab_count,slot);
    }
    if(eq(op,"go") || eq(op,"push") || eq(op,"back") || eq(op,"open") || eq(op,"select") || eq(op,"replace"))
        return nav_operation();
    char *cond=as(expression(-1),BOOL);
    need("?");
    char *yes=nav_operation();
    need(":");
    char *no=nav_operation();
    return format("if(%s){%s}else{%s}",cond,yes,no);
}
// Fold slice(0, visits.map(...id).indexOf(id)).at(-1) to a direct
// search on the existing stack, retaining its original visit IDs.
static Expr stack_predecessor(Expr x) {
    need("(");need("0");need(",");
    Binding *b=lookup(name());
    if(!b || b->value.type!=STACK || !eq(b->value.code,x.code))fail("expected this navigation stack");
    need(".");need("map");need("(");char *v=name();need("=>");need(v);need(".");need("id");need(")");
    need(".");need("indexOf");need("(");char *key=as(expression(0),NUMBER);need(")");need(")");
    need(".");need("at");need("(");need("-");need("1");need(")");
    return (Expr){ENTRY|OPTIONAL,format("nav_previous(%s,%s)",x.code,key)};
}
static Expr route_call(char *id) {
    if (eq(id, "fragment")) {
        char *v = as(expression(0), ENTRY);
        need(")");
        return (Expr){STRING, format("(%s)->fragment", v)};
    }
    if (eq(id,"top") && !take(router)) {
        Binding *target=lookup(name());
        if (!target || target->value.type!=STACK) fail("expected navigation value");
        need(")");
        return (Expr){ENTRY,format("nav_top(%s)",target->value.code)};
    }
    if (!eq(id,"top")) need(router);
    need(")");
    if (eq(id, "top")) return (Expr){ENTRY, format("nav_top(%s)", active_stack)};
    if (eq(id, "stack")) return (Expr){STACK, active_stack};
    return (Expr){NUMBER, format("%s->count", active_stack)};
}

static Expr route_member(Expr x) {
    char *field = name();
    if (x.type == TAB) {
        if (eq(field, "stack")) return (Expr){STACK, x.code};
        if (eq(field, "name")) return (Expr){STRING, format("(%s)->name", x.code)};
    }
    if (x.type == ENTRY) {
        if (eq(field, "params")) {
            need(".");
            return (Expr){STRING, format("nav_param(%s,%s,\"%s\",1)", buffer(), x.code, name())};
        }
        if (eq(field, "id")) return (Expr){NUMBER, format("(%s)->id", x.code)};
        if (eq(field, "name") || eq(field, "tab") || eq(field, "url"))
            return (Expr){STRING, format("(%s)->%s", x.code, field)};
    }
    fail("unknown route property '%s'", field);
}

static Expr stack_map(Expr x) {
    need("(");
    bool paren = take("(");
    char *id = name();
    if (paren) need(")");
    need("=>");
    need(id);
    need(".");
    if (take("id")) {
        need(")");
        return (Expr){VISIT_IDS,x.code};
    }
    need("url");
    need(")");
    return (Expr){LIST, format("nav_urls(%s,%s)", list_buffer(), x.code)};
}
