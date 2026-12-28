#ifdef EX_ROUTE_RESET
EX_API(ex_reset_id) int ex_reset_id(void) { return model.reset_id; }
#ifdef EX_SESSION_ROUTE
#ifdef EX_SESSION_READS
EX_API(ex_session_writing) int ex_session_writing(void) {
#ifdef EX_REMOTE_MUTATIONS
    for (int i=0;i<EX_SOURCES;++i)
        if (completion[i] && resources[i].token>0) return 1;
#endif
    return 0;
}
EX_API(ex_session_check) int ex_session_check(void) {
    if (overflow || model.checked_id==model.reset_id) return 0;
    pending=model;
    pending.checked_id=pending.reset_id;
    for (int i=0;i<EX_SOURCES;++i)
        if (EX_SESSION_READS & (1u<<i)) pending.refresh[i]=1;
    return commit();
}
EX_API(ex_session_pending) int ex_session_pending(const char *path) {
    if (overflow || !input_text_ok(path)) return 0;
    int index=nav_match(route_table,path);
    if (index<0 || !equal(route_table.routes[index].name,EX_SESSION_ROUTE)) return 0;
    for (int i=0;i<EX_SOURCES;++i)
        if ((EX_SESSION_READS & (1u<<i)) && resources[i].token) return 1;
    return 0;
}
#endif
// The peer's message is a reason to check this window's own guard.
// A still-authorized window keeps its visits, including local edits.
EX_API(ex_session_receive) int ex_session_receive(const char *path,int cleared) {
    if (overflow || !input_text_ok(path)) return 0;
    bool refused=cleared,allowed=EX_SESSION_ALLOWED;
#ifdef EX_SESSION_READS
    // A GET from the previous generation cannot authorize a visit.
    allowed=false;
#endif
    if (!allowed)
        for (int i=0;i<route_table.tabs;++i)
            for (int j=0;j<model.tabs[i].count;++j)
                if (equal(model.tabs[i].entries[j].name,EX_SESSION_ROUTE)) refused=true;
    if (!refused) {
#ifdef EX_SESSION_READS
        pending=model;
        pending.checked_id=-1;
        return commit();
#else
        return 0;
#endif
    }
    pending=model;
    if (!nav_apply(route_table,&pending.nav,pending.tabs,NAV_RESET,path)) {
        overflow=0;
        pending=model;
        if (!nav_apply(route_table,&pending.nav,pending.tabs,NAV_RESET,"/")) return 0;
    }
    pending.reset_id=pending.nav.next;
    return commit();
}
#endif
#endif
#if defined(EX_ROUTE_SPLIT)
EX_API(ex_split_path) const char *ex_split_path(void) {
    int level=nodes[EX_ROUTE_SPLIT].layer;
    return level>0 ? nav_frame(selected_stack(),level-1)->url : "";
}
#endif
#if defined(EX_ROUTE_GUARD) || defined(EX_ROUTE_RESET)
// A synthetic blur may cause another action before history accepts the
// first change. Keep the last published state across both model commits.
static struct Model guard_saved;
#ifdef EX_SOURCES
// A rejected navigation may have changed unrelated GET arguments as
// well. Restore their published addresses without copying JSON buffers.
static struct {
    char url[CAP];
    int token;
    bool failed;
    const Json *value;
#ifdef EX_VISIT_READS
    int visit;
#endif
} guard_reads[EX_SOURCES];
#endif
#ifdef EX_ROUTE_GUARD
EX_API(ex_guard_reset) int ex_guard_reset(void) { return model.guard_reset!=guard_saved.guard_reset; }
EX_API(ex_guard_depth) int ex_guard_depth(void) { return selected_stack()->count; }
#endif
EX_API(ex_guard_commit) void ex_guard_commit(int accept) {
    if (accept) {
        guard_saved=model;
#ifdef EX_SOURCES
        for (int i=0;i<EX_SOURCES;++i) {
            Resource *r=&resources[i];
            copy_text(guard_reads[i].url,r->url);
            guard_reads[i].token=r->token;
            guard_reads[i].failed=r->failed;
            guard_reads[i].value=r->value;
#ifdef EX_VISIT_READS
            guard_reads[i].visit=r->visit;
#endif
        }
#endif
    } else {
        model=guard_saved;
#ifdef EX_SOURCES
        for (int i=0;i<EX_SOURCES;++i) {
            Resource *r=&resources[i];
            copy_text(r->url,guard_reads[i].url);
            r->token=guard_reads[i].token;
            r->failed=guard_reads[i].failed;
            r->value=guard_reads[i].value;
#ifdef EX_VISIT_READS
            r->visit=guard_reads[i].visit;
#endif
        }
#endif
        render();
    }
}
#endif
#if defined(EX_SAVED_ROUTES)
// Publish the committed stack, including inactive tabs. A URL alone cannot
// distinguish two visits opened from the same saved router.
EX_API(ex_history_tabs) int ex_history_tabs(void) { return route_table.tabbed ? route_table.tabs : 0; }
EX_API(ex_history_selected) int ex_history_selected(void) { return model.nav.selected; }
EX_API(ex_history_next) int ex_history_next(void) { return model.nav.next; }
EX_API(ex_history_pattern) const char *ex_history_pattern(int i) {
    return i>=0 && i<route_table.count ? route_table.routes[i].pattern : "";
}
static const Visit *history_visit(int tab,int i) {
    if (tab<0 || tab>=route_table.tabs || i<0 || i>=model.tabs[tab].count) return NULL;
    return model.tabs[tab].entries+i;
}
EX_API(ex_history_id) int ex_history_id(int tab,int i) {
    const Visit *v=history_visit(tab,i);
    return v ? v->id : -1;
}
EX_API(ex_history_field) const char *ex_history_field(int tab,int i,int field) {
    const Visit *v=history_visit(tab,i);
    if (!v) return "";
    switch (field) {
    case 0: return v->name;
    case 1: return v->url;
    case 2: return v->tab;
    case 3: return v->fragment;
    default: return v->pattern;
    }
}
#endif
#if (defined(EX_QUERY_ROUTES) || defined(EX_ROUTE_GUARD) || defined(EX_ROUTE_RESET))
// An initial URL opens its parent chain. A history traversal restores
// only the destination visit over the matching prefix checked by the host.
// Neither is an authored link, so neither should run navigate handlers.
EX_API(ex_query_arrive) int ex_query_arrive(const char *path,int tab,int depth,int id) {
    if (overflow || !input_text_ok(path) || !*path) return 0;
    pending=model;
    if (!depth) {
        if (!nav_apply(route_table,&pending.nav,pending.tabs,NAV_OPEN,path)) {
            overflow=0;
            return 0;
        }
        return commit();
    }
    if (tab<0 || tab>=route_table.tabs || depth<1 || depth>EX_ROWS || id<0 || id>=model.nav.next)
        return 0;
    NavStack *s=&pending.tabs[tab];
    if (depth>s->count+1) return 0;
    Visit page={.id=id,.tab=s->name};
    nav_url(&page,path);
    if (overflow) { overflow=0;return 0; }
    int index=nav_match(route_table,page.url);
    if (index<0 || !equal(page.location,path)) return 0;
    page.name=route_table.routes[index].name;
    page.pattern=route_table.routes[index].pattern;
    if (depth<s->count && s->entries[depth-1].id!=id) return 0;
    for (int i=0;i<route_table.tabs;++i)
        for (int j=0;j<model.tabs[i].count;++j)
            if (model.tabs[i].entries[j].id==id && (i!=tab || j!=depth-1)) return 0;
    pending.nav.selected=tab;
    s->entries[depth-1]=page;
    s->count=depth;
    return commit();
}
#endif
#if (defined(EX_QUERY_ROUTES) || defined(EX_LIVE_PAGES))
// The Web shell distinguishes a replacement from a push on the same path.
EX_API(ex_route_level) int ex_route_level(void) {
    return model.nav.selected*EX_ROWS+selected_stack()->count;
}
#endif
