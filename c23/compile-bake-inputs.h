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

#define EX_SCHEDULE_TABLE
#include "caltrain.h"
#undef EX_SCHEDULE_TABLE

static Type station_type, departure_type;
static int board_queries, stop_queries, location_queries;
static const char *schedule_locations[MAX_PROVIDERS];

static const ProviderField *schedule_fields(const char *id) {
    static const ProviderField location[]={{"lat",NUMBER},{"lon",NUMBER},{0}};
    static const ProviderField departure[]={
        {"id",STRING},{"train",NUMBER},{"service",STRING},{"headsign",STRING},{"at",NUMBER},{0}
    };
    static const ProviderField station[]={{"id",STRING},{"name",STRING},{"zone",NUMBER},{"distance",NUMBER},{0}};
    if (eq(id,"defaultLocation")) return location;
    return eq(id,"board") ? departure : station;
}

static bool schedule_reply(size_t op,Type result) {
    if (op>=sizeof schedule_queries/sizeof *schedule_queries) return false;
    const ModuleQuery *query=&schedule_queries[op];
    return query->list==!!(result&ARRAY) && provider_fields(result&~ARRAY,schedule_fields(query->id));
}

static const ModuleQuery *schedule_query(const char *id) {
    static const ModuleQuery delivery={"exactDelivery",0,false};
    if (eq(id,delivery.id)) return &delivery;
    for (size_t j=0;j<sizeof schedule_queries/sizeof *schedule_queries;++j)
        if (eq(id,schedule_queries[j].id)) return &schedule_queries[j];
    return NULL;
}

static void read_provider(char *binding,char *id) {
    const ModuleQuery *query=caltrain ? schedule_query(id) : NULL;
    if (!query) {
        provider_decl(binding,id);
        return;
    }
    if (check_only) app_worker_use(id);
    if (provider_count==MAX_PROVIDERS) fail("too many local sources");
    int i=provider_count++;
    provider_names[i]=binding;
    need("(");
    WorkerRead read=worker_read_decl(id,NULL);
    Expr *args=read.args;
    Type result=read.call.result;
    if (read.call.count!=query->arity || read.gate || query->list!=!!(result&ARRAY))
        fail("invalid schedule query '%s'",id);
    Type row=result&~ARRAY;
    if (!eq(id,"exactDelivery") && !schedule_reply(query-schedule_queries,result)) {
        for (const ProviderField *field=schedule_fields(id);field->name;++field)
            provider_field(row,field->name,field->type);
        fail("unexpected fields in schedule reply '%s'",id);
    }
    char *value=format("provider%d",i);
    if (eq(id,"defaultLocation")) {
        schedule_locations[location_queries++]=value;
        provider_reads[i]="train_location()";
    } else if (eq(id,"exactDelivery")) {
        provider_field(row,"staged",BOOL);
        provider_reads[i]="NULL";
    } else if (eq(id,"board")) {
        if (departure_type && departure_type!=row) fail("inconsistent departure shape");
        departure_type=row;
        provider_reads[i]=format("train_board(%d,%s,%s,%s)",board_queries++,
            as(args[0],STRING),as(args[1],STRING),as(args[2],NUMBER));
    } else {
        if (station_type && station_type!=row) fail("inconsistent station shape");
        station_type=row;
        bool single=eq(id,"station"), nearest=eq(id,"nearest"), search=eq(id,"search");
        Expr origin=args[single || search ? 1 : 0];
        int j=0;
        while (j<location_queries && !eq(origin.code,schedule_locations[j])) ++j;
        if (j==location_queries)
            fail("schedule requires the location returned by defaultLocation()");
        if (single) provider_reads[i]=format("train_stop(%s)",as(args[0],STRING));
        else {
            const char *query=search ? as(args[0],STRING) : "NULL";
            const char *limit=nearest ? as(args[1],NUMBER) : "TRAIN_STOPS";
            provider_reads[i]=format("train_stops(%d,%s,%s,%d)",stop_queries++,query,limit,nearest);
        }
    }
    bind(binding,(Expr){result,value},false);
    next();
}

static void checked_provider(char *binding,char *id) {
    if (!fixed_worker()) {
        read_provider(binding,id);
        return;
    }
    int *previous=record_look, scope_before=look_scope;
    BakedQuery *site=query_site(id);
    record_look=&site->inputs;
    look_scope=bound;
    read_provider(binding,id);
    record_look=previous;
    look_scope=scope_before;
    for (int i=0;i<app_worker_count;++i)
        if (eq(id,app_worker_names[i])) return;
    --query_sites;
}

// An activity can read a station before its declaration. Let the root
// parser bind the station and its inputs before it resolves the first
// action's payload, then skip that block on the way back.
static bool schedule_member(int level) {
    static int first;
    static Position action, after;
    if (line==first) {
        restore(after);
        return true;
    }
    if (action.p && line==after.line) {
        restore(action);
        action.p=NULL;
        return false;
    }
    if (first) return false;
    Position start=position(), inputs={0};
    if (!take("action")) return false;
    first=-1;
    while (indent>=level) {
        Position at=position();
        if (indent==level && take("resource") && module_identifier() && take("=")) {
            if (!inputs.p && (location_queries || take("defaultLocation"))) inputs=at;
            if (inputs.p && take("station")) {
                skip_line();
                first=inputs.line;
                action=start;
                after=position();
                restore(inputs);
                return false;
            }
        } else if (indent==level && take("derive")) {
            if (location_queries && !inputs.p) inputs=at;
        } else inputs.p=NULL;
        skip_line();
    }
    restore(start);
    return false;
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
