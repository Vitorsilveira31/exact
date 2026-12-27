// Synchronous native results share the optional projection used by data
// sources. An action publishes its replies and state in the same commit.
typedef struct {
    char *name;
    Type type;
} Mutation;
static Mutation mutations[MAX_REQUESTS];
static int mutation_count;
static bool canvas_used;
static char *then_action[MAX_REQUESTS];
static unsigned refresh_after[MAX_REQUESTS];
static Type failure_type;
static Expr failure_projection(void) {
    char *id=name();
    need(")");
    if (!failure_type)
        failure_type=imported_shape((Shape){.name="RequestFailure",.count=2,
            .fields={"message","reason"},.types={STRING,STRING}});
    for (int i=0;i<mutation_count;++i)
        if (eq(mutations[i].name,id))
            return (Expr){failure_type|OPTIONAL,format("result_error(&model.replies[%d])",i)};
    if(fieldbook && eq(id,"library")) return (Expr){failure_type|OPTIONAL,"(const Json *)NULL"};
    fail("unknown mutation '%s'",id);
}
typedef struct {
    char *version, *multiplier;
} ProbeConfig;
static ProbeConfig config[2];

// Update Lab lets developers edit two literals in each original source.
// Only read those declarations. Neither file is compiled or executed.
static ProbeConfig probe_config(int ts) {
    if (config[ts].version) return config[ts];
    const char *last = strrchr(path, '/');
    const char *file =
        format("%.*s%s", last ? (int)(last - path + 1) : 0, path, ts ? "app.ts" : "data/src/probe.rs");
    FILE *f = fopen(file, "rb");
    if (!f) fail("cannot read Update Lab constants in %s", file);
    char *saved = p, row[4096];
    ProbeConfig value = {0};
    while (fgets(row, sizeof row, f)) {
        p = row;
        row[strcspn(row, "\r\n")] = 0;
        if (!ts && !take("pub(crate)")) continue;
        if (!take("const")) continue;
        bool label = take("VERSION");
        if (!label && !take("MULTIPLIER")) continue;
        if (!ts) {
            need(":");
            need(label ? "&str" : "f64");
        }
        need("=");
        if (label) {
            if (value.version) fail("duplicate VERSION in %s", file);
            if (ts && take("'")) {
                value.version = literal('\'');
                ++p;
            } else
                value.version = string();
        } else {
            if (value.multiplier) fail("duplicate MULTIPLIER in %s", file);
            bool negative = take("-");
            int whole = integer();
            char *number = format("%s%d", negative ? "-" : "", whole);
            if (take(".")) {
                char *fraction = p;
                while (digit(*p))
                    ++p;
                if (p == fraction) fail("expected decimal fraction in %s", file);
                number = format("%s.%.*s", number, (int)(p - fraction), fraction);
            }
            value.multiplier = number;
        }
        need(";");
        if (!end()) fail("only literal probe constants supported in %s", file);
    }
    p = saved;
    if (ferror(f) || !value.version || !value.multiplier) fail("missing probe constants in %s", file);
    fclose(f);
    config[ts] = value;
    return value;
}
static void mutation_decl(void) {
    if (mutation_count == MAX_REQUESTS) fail("too many mutations");
    char *key = name();
    need("as");
    need("shape");
    Type t = take("number")?NUMBER:take("bool")?BOOL:take("string")?STRING:record_type();
    int index = mutation_count++;
    mutations[index] = (Mutation){key, t};
    if (live_list || modern) {
        take("queue");
        if (take("refreshes")) {
            do refresh_after[index] |= 1u << resource_index(name());
            while (take(","));
        }
        if(take("then")) then_action[index]=name();
    }
    bind(key, (Expr){(Type)(t | OPTIONAL), format("result_view(&model.replies[%d])", index)}, false);
    next();
}
static char *send_stmt(void) {
    char *key = name();
    int i = 0;
    while (i < mutation_count && !eq(mutations[i].name, key))
        ++i;
    if (i == mutation_count) fail("unknown mutation '%s'", key);
    Type t = mutations[i].type;
    need("=");
    char *op = name();
    need("(");
    char *call;
    if (fieldbook) {
        char *arg="NULL", *id="0", *revision="0";
        int event=eq(op,"saveNote")?1:eq(op,"checkpointDraft")?2:eq(op,"discardDraft")?3:
                  eq(op,"libraryVersion")?4:eq(op,"removeNote")?5:0;
        if (!event) fail("unknown library mutation %s",op);
        if (event<=2) {
            Expr note=expression(0);
            if (note.type<RECORD || note.type>=ARRAY || !eq(shapes[note.type-RECORD].name,"Note"))
                fail("expected a note");
            arg=note.code;
        } else if (event==5) {
            id=as(expression(0),NUMBER);need(",");revision=as(expression(0),NUMBER);
        }
        need(")");
        return format("book_mutate(&pending.replies[%d],%d,%s,%s,%s);pending.completed=%d;",
                      i,event,arg,id,revision,then_action[i]?i+1:0);
    }
    for (int j=0; j<source_count; ++j) {
        SourceDecl *s=&sources[j];
        if (!eq(op,s->name)) continue;
        if (t!=s->result) fail("mutation type mismatch");
        if (resource_count==MAX_REQUESTS) fail("too many requests");
        int slot=resource_count++;
        ResourceDecl *r=&resources[slot];
        r->source=s;
        r->completion=i+1;
        r->refresh=refresh_after[i];
        r->name=key;
        r->prepare=format("if(model.refresh[%d]) publish_url(&resources[%d],model.urls[%d]);",slot,slot,slot);
        char *args="", *body="";
        for (int k=0;k<s->count;++k) {
            if(k) need(",");
            if (s->compound) {
                body=format("%s%s",body,field_init(s->params[k],s->types[k]));
                continue;
            }
            char *arg=as(expression(0),s->types[k]);
            if(s->types[k]==NUMBER) arg=format("decimal(%s,%s)",buffer(),arg);
            if(s->json) body=format("%s{\"%s\",%s,%d},",body,s->params[k],arg,s->types[k]==NUMBER);
            args=format("%s{\"%s\",%s},",args,s->params[k],arg);
        }
        need(")");
        remote_mutations=true;
        return format("source_url(pending.urls[%d],%s,(const SourceArg[]){%s{0}});"
                      "%spending.refresh[%d]=1;pending.replies[%d]=(Result){.pending=1};",
                      slot,s->url,args,s->compound ?
                      format("encoded(pending.bodies[%d],4*CAP,%s);",slot,object_call(body,s->count)) :
                      s->json ? format("source_body(pending.bodies[%d],(const BodyArg[]){%s{0}});",slot,body) : "",slot,i);
    }
    if(eq(op,"capture") || eq(op,"captureRust")) {
        provider_shape(t,"Captured",2);
        provider_field(t,"record",STRING);
        provider_field(t,"path",STRING);
        char *surface=as(expression(0),STRING);
        need(",");
        char *file=as(expression(0),STRING);
        canvas_used=true;
        call=format("capture_start(&pending.capture,&pending.replies[%d],%d,%s,%s);",i,i,surface,file);
    } else if(live_list) {
        call=live_send(op,t,i);
        if(then_action[i]) call=format("%s if(!pending.replies[%d].failed) pending.completed=%d;",call,i,i+1);
    } else if(service_type(op,true)!=NUMBER) {
        if(service_type(op,true)!=t) fail("wrong service response type");
        int slot=service_call(op,i);
        call=format("service_start(&pending.calls[%d],%s);pending.replies[%d]=(Result){.pending=1};",
                    slot,services[slot].args,i);
    } else if(storm_used && eq(op,"openWave")) {
        provider_shape(t,"Wave",3);
        provider_field(t,"id",NUMBER);
        provider_field(t,"count",NUMBER);
        provider_field(t,"message",STRING);
        char *count=as(expression(0),NUMBER);
        need(",");
        char *errors=as(expression(0),NUMBER);
        call=format("storm_open(&pending.storm,&pending.replies[%d],%d,%s,%s);",i,i,count,errors);
    } else if(storm_used && (eq(op,"releaseWave") || eq(op,"fixtureStats"))) {
        provider_shape(t,"Control",4);
        provider_field(t,"message",STRING);
        provider_field(t,"received",NUMBER);
        provider_field(t,"issued",NUMBER);
        provider_field(t,"held",NUMBER);
        char *wave=eq(op,"releaseWave")?as(expression(0),NUMBER):"-1";
        call=format("storm_control(&pending.storm,&pending.replies[%d],%d,%s);",i,i,wave);
    } else if(activities_used && (eq(op,"startActivity") || eq(op,"updateActivity") || eq(op,"endActivity"))) {
        provider_field(t,"id",STRING);
        call=activity_send(i,op);
    } else if (fence_import && eq(op,"addGeofence")) {
        if(t!=fence_type) fail("expected a Geofence response");
        need("name");need("=");
        char *key=as(expression(0),STRING);
        need(",");need("latitude");need("=");
        char *lat=as(expression(0),NUMBER);
        need(",");need("longitude");need("=");
        char *lon=as(expression(0),NUMBER);
        need(",");need("radius");need("=");
        char *radius=as(expression(0),NUMBER);
        call=format("fence_request(&pending.fences,%d,0,%s,%s,%s,%s);",i,key,lat,lon,radius);
    } else if (listen_used && eq(op, "answerLater")) {
        provider_shape(t, "Sent", 1);
        provider_field(t, "sent", BOOL);
        call = format("result_sent(&pending.replies[%d],echo_answer(&pending.listener));", i);
    } else if (eq(op, "typescriptProbe") || eq(op, "rustProbe")) {
        provider_shape(t, "Probe", 3);
        provider_field(t, "label", STRING);
        provider_field(t, "input", NUMBER);
        provider_field(t, "output", NUMBER);
        char *input = as(expression(0), NUMBER);
        ProbeConfig values = probe_config(eq(op, "typescriptProbe"));
        call = format("result_probe(&pending.replies[%d],%s,%s,%s);", i, values.version, input,
                      values.multiplier);
    } else if (eq(op, "rustExecutor")) {
        provider_shape(t, "Executor", 1);
        provider_field(t, "label", STRING);
        call = format("result_executor(&pending.replies[%d]);", i);
    } else
        fail("unsupported mutation provider '%s'", op);
    need(")");
    return call;
}
