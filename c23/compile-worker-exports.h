// Only calls left after the Mac store partition need TypeScript exports
// (host/macos/src/calls.rs). Android and iOS check the full set of calls.
static void check_worker_exports(const char *source) {
    const Json *native=NULL;
    if (eq(target,"macos")) {
        const Json *mac=json_member(json_member(manifest,"host"),"macos");
        const Json *store=json_member(mac,"store");
        if (store && store->kind!=J_BOOL) fail("host.macos.store must be a boolean");
        native=json_member(mac,"storeSources");
        if (native && (!json_num(store) || native->kind!=J_ARRAY || !native->count))
            fail("host.macos.storeSources requires store=true and a nonempty list");
        if (json_num(store)) {
            if (!app_worker_count || !project_input("store.rs"))
                fail("host.macos.store requires store.rs and a declared app source");
            if (!native) {
                if (source) fail("host.macos.storeSources is required when app.ts and the store are both present");
                return;
            }
        }
    }
    const char *missing="";
    int stored=0;
    for (int i=0;i<app_worker_count;++i) {
        const char *name=app_worker_names[i];
        const Json *item=native ? native->first : NULL;
        while (item && !eq(json_text(item),name)) item=item->next;
        if (item) ++stored;
        else if (!source || !ts_worker_export(source,name))
            missing=format("%s%s%s",missing,*missing?", ":"",name);
    }
    if (stored!=json_count(native)) fail("host.macos.storeSources contains an unknown or repeated source");
    if (native && stored==app_worker_count)
        fail("host.macos.storeSources must leave at least one call for app.ts");
    if (!source && *missing) fail("Missing app.ts for %s",missing);
    if (*missing)
        fail("app.ts [contract-ts-typecheck]: missing value exports for %s",missing);
}
