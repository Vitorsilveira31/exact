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

static void render_outlet(int parent,int level,char *visible) {
    Position start=position();
    if (declared_splits) split_outlet=true;
    for (int j=0;j<route_count;++j) {
        RouteDecl *r=&routes[j];
        if (!r->component) continue;
        restore(start);
        p=r->param ? format("%s=top(%s).params.%s)",r->param,router,r->param) :
            eq(r->name,"notfound") && !r->build ? format("url=top(%s).url)",router) : ")";
        char *current=format("equal(nav_top(%s)->name,\"%s\")",active_stack,r->name);
        char *shown=format("(%s&&%s)",visible,outlet_visibility(j,current));
        int first=count;
        ++outlet_depth;
        component(parent,level,shown,r->component,r);
        --outlet_depth;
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
