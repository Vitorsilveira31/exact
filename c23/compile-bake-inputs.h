// Static Web publication evaluates app-owned Rust queries at build time.
// Track reads by binding identity, including derives. Collect writes across
// the whole program, independently of action-local read-after-write checks.
// See web/src/app_data_rust_plan.rs::Entry::check_carrier.
typedef struct {
    const char *operation;
    int inputs, at;
} BakedQuery;
static BakedQuery baked_queries[MAX_PROVIDERS];
static int query_sites;
static const char *assigned_names[MAX_LINES];
static int assigned_count;

static bool fixed_worker(void) {
    return check_only && web_target &&
        json_member(json_member(json_member(manifest,"rust"),"module"),"package");
}

static BakedQuery *query_site(const char *id) {
    if (query_sites==MAX_PROVIDERS) fail("too many Web data sources");
    BakedQuery *site=&baked_queries[query_sites++];
    *site=(BakedQuery){id,0,line};
    return site;
}

static void checked_provider(char *binding,char *id) {
    if (!fixed_worker()) {
        provider_decl(binding,id);
        return;
    }
    int *previous=record_look, scope_before=look_scope;
    BakedQuery *site=query_site(id);
    record_look=&site->inputs;
    look_scope=bound;
    provider_decl(binding,id);
    record_look=previous;
    look_scope=scope_before;
    for (int i=0;i<app_worker_count;++i)
        if (eq(id,app_worker_names[i])) return;
    --query_sites;
}

// The schedule projection normally computes all queries together. Check
// each query's actual Contract arguments before discarding their syntax.
static void schedule_arguments(void) {
    if (fixed_worker()) {
        char *id=name();
        if (!eq(id,"exactDelivery")) {
            BakedQuery *site=query_site(id);
            need("(");
            if (!take(")")) {
                do (void)look_expression(&site->inputs,true); while (take(","));
                need(")");
            }
        }
    }
    skip_line();
}

static void schedule_resources(void) {
    if (fixed_worker()) {
        need("=");
        schedule_arguments();
        bind("location",(Expr){shop_type("Location"),"NULL"},false);
    } else skip_line();
    need("derive"); need("selectedId"); need("=");
    if (fixed_worker()) {
        int reads=0;
        Expr selected=look_expression(&reads,true);
        bind_derive("selectedId",selected,reads);
    } else bind("selectedId",expression(0),false);
    next();
    const char *keys[]={"station","northBoard","southBoard","nearby","allStations","matches","delivery"};
    const char *values[]={"","&train_north","&train_south","&train_nearby","&train_stations","&train_matches","NULL"};
    for (int k=0;k<7;++k) {
        need("resource");need(keys[k]);need("=");schedule_arguments();
        if (k) bind((char*)keys[k],(Expr){k==6?shop_type("DeliveryState"):
            (Type)(ARRAY|shop_type(k<3?"Departure":"Station")),(char*)values[k]},false);
    }
}

static void record_worker_write(const Binding *state) {
    if (!fixed_worker()) return;
    for (int i=0;i<assigned_count;++i)
        if (assigned_names[i]==state->name) return;
    if (assigned_count==MAX_LINES) fail("too many assigned states");
    assigned_names[assigned_count++]=state->name;
}

static void check_fixed_inputs(void) {
    for (int i=0;i<query_sites;++i) {
        BakedQuery *site=&baked_queries[i];
        for (int k=0;k<assigned_count;++k) if (reads_name(site->inputs,assigned_names[k])) {
            line=site->at;
            fail("web.rust-bake-carrier: %s needs a runtime provider because %s changes",
                 site->operation,assigned_names[k]);
        }
    }
}
