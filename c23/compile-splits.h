// Outlet roots bind to their own visit when a split displays ancestors
// alongside the current page. Resizing must never mutate the route stack.
static char *outlet_visibility(int index,char *current) {
    RouteDecl *r=&routes[index];
    if (!r->width) return current;
    char *below="0";
    for (int j=index+1;j<route_count;++j) {
        int k=routes[j].parent;
        while (k>index) k=routes[k].parent;
        if (k!=index) continue;
        below=format("(%s||equal(nav_top(%s)->name,\"%s\"))",below,active_stack,routes[j].name);
    }
    return format("(%s||(%s&&%s&&equal(nav_recent(%s,\"%s\")->name,\"%s\")))",
                  current,split_condition(r),below,active_stack,r->name,r->name);
}

static void collect_guard_sources(Binding *b) {
    // The predicate may itself be a Boolean read, or derive its
    // decision from static reads. Other page requests are independent.
    int slot=(int)(b-bindings);
    int through=look_bindings[slot].name==b->name ? look_bindings[slot].through : 0;
    for (int i=0;i<resource_count;++i) {
        const ResourceDecl *r=&resources[i];
        if (r->name!=b->name && !reads_name(through,r->name)) continue;
        if (r->source->count || r->source->post || r->conditional || r->family || !r->source->url_literal)
            fail("expected a static guard source");
        guard_sources|=1u<<i;
    }
}

// A root tablist may precede the outlet. Internal tablists and panels
// keep their own visibility when a route hides the application tabs.
static void wire_route_tabs(void) {
    char *visible=NULL;
    Position declaration={0};
    for (int i=0;i<route_count;++i) if (routes[i].hide_tab_bar.p) {
        if (!visible) declaration=routes[i].hide_tab_bar;
        char *test=format("!equal(nav_top(%s)->name,\"%s\")",active_stack,routes[i].name);
        visible=visible ? format("%s&&%s",visible,test) : test;
    }
    if (!visible) return;
    bool wired=false;
    for (int i=0;i<count;++i) {
        Node *n=&nodes[i];
        if (n->instance || !n->role || !eq(n->role,"\"tablist\"")) continue;
        int parent=n->parent;
        while (parent>=0 && (!nodes[parent].role || !eq(nodes[parent].role,"\"tabpanel\"")))
            parent=nodes[parent].parent;
        if (parent>=0) continue;
        const char *display=style_value(n,"display");
        if (display && *display!='"') {
            restore(declaration);
            fail("lower-chrome-tab-bar-conflict: dynamic tablist display");
        }
        n->visible=format("(%s&&%s)",n->visible,visible);
        wired=true;
    }
    if (!wired) {
        restore(declaration);
        fail("lower-chrome-tab-bar-unwired: expected a root tablist");
    }
}

static void render_outlet(int parent,int level,char *visible) {
    Position start=position();
    if (guard_pending) {
        if (guard_test || parent<0) fail("expected a single guarded outlet");
        Binding *b=resolve(guard_id);
        if (!b || b->value.type!=BOOL) fail("expected a boolean guard");
        collect_guard_sources(b);
        if (!guard_sources) fail("guard must depend on a source");
        guard_test=b->value.code;
        if (count==MAX_NODES) fail("too many nodes");
        int overlay=count++;
        nodes[parent].relative=true;
        nodes[overlay]=(Node){.tag="column",.kind=EX_COLUMN,.parent=parent,
            .visible=format("(%s&&model.guard_wait)",visible),.instance=instance,.absolute=true,.inset=true};
        p=")";
        ++outlet_depth;
        component(overlay,level,"1",guard_pending,NULL);
        --outlet_depth;
    }
    if (declared_splits) split_outlet=true;
    for (int j=0;j<route_count;++j) {
        RouteDecl *r=&routes[j];
        if (!r->component) continue;
        restore(start);
        // outlet_argument supplies url only if the component requests it.
        p=r->param ? format("%s=top(%s).params.%s)",r->param,router,r->param) : ")";
        char *current=format("equal(nav_top(%s)->name,\"%s\")",active_stack,r->name);
        if (guard_pending)
            current=format("(!model.guard_wait&&equal(nav_recent(%s,\"%s\")->name,\"%s\")%s)",
                           active_stack,r->name,r->name,r==guard_route ? format("&&%s",guard_test) : "");
        char *shown=format("(%s&&%s)",visible,outlet_visibility(j,current));
        int first=count;
        ++outlet_depth;
        const RouteDecl *outer_route=outlet_route;
        outlet_route=r;
        component(parent,level,shown,r->component,r);
        outlet_route=outer_route;
        --outlet_depth;
        if (guard_pending) {
            if (count==first) fail("expected a guarded outlet root");
            for (int i=first+1;i<count;++i)
                if (nodes[i].parent==parent) fail("expected one guarded outlet root");
            r->pane_node=first;
            nodes[first].relative=true;
        }
        if (!declared_splits) continue;
        if (count==first || r->pane_node) fail("expected one split outlet root");
        for (int i=first+1;i<count;++i)
            if (nodes[i].parent==parent) fail("expected one root per split pane");
        r->pane_node=first;
        nodes[first].nav_key=format("decimal(%s,nav_recent(%s,\"%s\")->id)",buffer(),active_stack,r->name);
        if (!r->empty) continue;
        if (count==MAX_NODES) fail("too many nodes");
        char *empty=format("(%s&&%s&&%s)",visible,current,split_condition(r));
        r->empty_node=count++;
        nodes[r->empty_node]=(Node){.tag="box",.kind=EX_COLUMN,.parent=parent,.visible=empty,.instance=instance};
        restore(start);
        p=")";
        ++outlet_depth;
        component(r->empty_node,level,empty,r->empty,NULL);
        --outlet_depth;
    }
    restore(start);
    next();
}

static void emit_split_panes(void) {
    puts("#define EX_DECLARED_SPLITS 1");
    // Same route signature as web/src/route_split.rs for apps without an ID.
    unsigned long long hash=0xcbf29ce484222325ULL;
    for (int i=0;i<route_count;++i) {
        char pattern[CAP];
        if (!decoded_bytes(routes[i].pattern,pattern)) fail("invalid split route pattern");
        const char *part=format("%s:%s;",routes[i].name,pattern);
        for (;*part;++part) hash=(hash^(unsigned char)*part)*0x100000001b3ULL;
    }
    printf("#define EX_PANE_SIGNATURE \"%016llx\"\n",hash);
    printf("#define EX_SPLIT_PANES [");
    bool first=true;
    for (int i=0;i<route_count;++i) {
        RouteDecl *r=&routes[i];
        if (!r->pane_node) continue;
        printf("%s{\"name\":\"%s\",\"node\":%d,\"width\":%d,\"minWidth\":%d,\"min\":%d,\"max\":%d,\"empty\":%d}",
               first ? "" : ",",r->name,r->pane_node,r->width,r->min_width,r->min_pane,r->max_pane,r->empty_node);
        first=false;
    }
    puts("]");
}

// A stack with one conditional template per route only needs one view
// subtree for each route kind. Resolve it against its latest visit. Modal
// presentation keeps the previous page visible behind the active sheets.
static bool screen_templates(int parent, int level, char *item, char *list, char *visible) {
    if (parent < 0 || !nodes[parent].nav_key) return false;
    Position first = position();
    if (!take("if") || !take(item) || !take(".") || !take("name") || !take("==") || !take("\"")) {
        restore(first);
        return false;
    }
    restore(first);
    int saved = bound;
    char *others="1", *keyed[256];
    int screens=0;
    while (indent == level) {
        if(take("else") && end()) {
            char *last=format("nav_top(%s)",list);
            bind(item,(Expr){ENTRY,last},false);
            int index=count;
            view(parent,block(level),format("(%s&&%s)",visible,others));
            if(count==index || !nodes[index].nav_key)fail("missing fallback screen");
            nodes[index].layer=format("(%s)->count",list);
            bound=saved;
            break;
        }
        need("if");
        need(item);
        need(".");
        need("name");
        need("==");
        char *route=string(), *names=route;
        char *entry=format("nav_recent(%s,%s)",list,route);
        char *matches=format("equal(%s->name,%s)",entry,route);
        others=format("(%s&&!equal(nav_top(%s)->name,%s))",others,list,route);
        if (web_target && take("||")) {
            do {
                need(item); need("."); need("name"); need("==");
                char *next=string();
                names=format("%s,%s",names,next);
                others=format("(%s&&!equal(nav_top(%s)->name,%s))",others,list,next);
            } while (take("||"));
            if (declared_splits) fail("a declared split screen needs one route");
            entry=format("nav_recent_any(%s,(const char *const[]){%s,NULL})",list,names);
            matches=format("nav_one_of(%s,(const char *const[]){%s,NULL})",entry,names);
        }
        bind(item, (Expr){ENTRY,entry},false);
        if (web_target && take("&&"))
            matches=format("(%s&&(%s))",matches,as(expression(0),BOOL));
        int index = count;
        RouteDecl *outer=screen_route;
        if (declared_splits) screen_route=named_route(route);
        view(parent,block(level),format("(%s&&%s)",visible,matches));
        screen_route=outer;
        if (count==index) fail("empty route screen");
        if (nodes[index].nav_key) {
            if (screens==256) fail("too many screen templates");
            keyed[screens++]=names;
        } else {
            // Another branch of the same visit can contribute a sibling
            // subtree. It shares the first branch's layer and lifecycle.
            int j=0;
            while (j<screens && !eq(names,keyed[j])) ++j;
            if (!web_target || j==screens) fail("expected a keyed route screen");
        }
        for (int k = index+1; k<count; ++k)
            if (nodes[k].parent == parent) fail("expected a single route screen");
        nodes[index].layer = format("(int)(%s-(%s)->entries)+1",entry,list);
        for (int j=0; j<route_count; ++j) {
            RouteDecl *decl=&routes[j];
            if (!decl->detents) continue;
            // Route literals and view comparisons use the same escaping.
            char *saved=p;
            p=format("\"%s\"",decl->name);
            char *encoded=string();
            p=saved;
            if (!eq(encoded,route)) continue;
            Node *page=&nodes[index];
            if (page->style_count>62) fail("too many route styles");
            int k=page->style_count;
            page->style_count+=2;
            page->styles[k].key="navigationPresentation";
            page->styles[k].value="\"modal\"";
            page->styles[k+1].key="detents";
            page->styles[k+1].value=decl->detents;
        }
        bound = saved;
    }
    presentation = true;
    return true;
}
