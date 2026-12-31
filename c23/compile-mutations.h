// Synchronous native results share the optional projection used by data
// sources. An action publishes its replies and state in the same commit.
typedef struct {
    char *name;
    Type type;
    bool queue, parallel;
    int http_id, parallel_id;
    int success, failure;
    int anchor, parent;
    char *visible;
    int oracle_slot;
    char *answer_type, *oracle_refresh;
} Mutation;
static Mutation mutations[MAX_REQUESTS];
static int mutation_count;
static bool observed_writes, failure_handlers;
// Two editors can independently declare and send the same operation.
static int mutation_index(const char *id) {
    Binding *binding=lookup(id);
    for (int i=0;i<mutation_count;++i)
        if (binding ? mutations[i].name==binding->name :
            !mutations[i].visible && eq(mutations[i].name,id)) return i;
    return mutation_count;
}
static int http_queues, http_parallel;
static bool http_sends, source_problems;
static int http_queue_index(int mutation) {
    if (!mutations[mutation].http_id) mutations[mutation].http_id = ++http_queues;
    return mutations[mutation].http_id - 1;
}
static bool oracle_mutations;
static bool canvas_used;
static char *then_action[MAX_REQUESTS];
static unsigned refresh_after[MAX_REQUESTS];
static Type failure_type;
static Type request_failure_type(void) {
    if (!failure_type)
        failure_type=imported_shape((Shape){.name="RequestFailure",.count=3,
            .fields={"message","reason","code"},.types={STRING,STRING,STRING}});
    return failure_type;
}
static Expr failure_projection(void) {
    char *id=name();
    need(")");
    if (oracle_index(id)>=0) {
        static Type source_failure;
        if (!source_failure)
            source_failure=imported_shape((Shape){.name="SourceFailure",.count=2,
                .fields={"code","message"},.types={STRING,STRING}});
        return (Expr){source_failure|OPTIONAL,"(const Json *)NULL"};
    }
    request_failure_type();
    int receipt=origin_receipt(id);
    if (receipt>=0) return (Expr){failure_type|OPTIONAL,format("result_error(&model.origin.receipts[%d])",receipt)};
    int slot=mutation_index(id);
    if (slot<mutation_count)
        return (Expr){failure_type|OPTIONAL,format("result_error(&model.replies[%d])",slot)};
    if(fieldbook && eq(id,notes.binding)) return (Expr){failure_type|OPTIONAL,"(const Json *)NULL"};
    for (int i=0;i<resource_count;++i)
        if (!resources[i].completion && eq(resources[i].name,id)) {
            source_problems = true;
            if (resources[i].family) return (Expr){failure_type|OPTIONAL,
                format("(family%d.failed>=0?result_error(&request_failures[%d+family%d.failed]):NULL)",i,i,i)};
            return (Expr){failure_type|OPTIONAL,
                format("(source_failed(&resources[%d])?result_error(&request_failures[%d]):NULL)", i, i)};
        }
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
    Type t = type();
    int index = mutation_count++;
    Mutation *m = &mutations[index];
    *m = (Mutation){.name=key, .type=t, .oracle_slot=-1, .oracle_refresh=""};
    bool advance=true;
    if (live_list || modern) {
        m->queue = take("queue");
        m->parallel = web_target && !m->queue && take("parallel");
        int level=indent;
        if (web_target && end()) {
            next();
            advance=false;
        }
        if ((advance || indent>level) && take("refreshes")) {
            advance=true;
            do {
                char *target = name();
                int slot = test_oracle ? oracle_index(target) : -1;
                if (slot >= 0) m->oracle_refresh = format("%soracle[%d].dirty=true;", m->oracle_refresh, slot);
                else {
                    int j=resource_index(target);
                    refresh_after[index] |= 1u << j;
                    // The previous accepted read remains visible during reconciliation.
                    if (!resources[j].family) {
                        http_members=true;
                        resources[j].prepare=format("resources[%d].member=true;%s",j,resources[j].prepare);
                    }
                }
            }
            while (take(","));
        }
        if(advance && take("then")) then_action[index]=name();
    }
    char *value=format("result_view(&model.replies[%d])",index);
    bind(key,(Expr){(Type)(t | OPTIONAL),numeric_id(t) ? optional_id(value) : value},false);
    if (advance) next();
}
static void check_target_service(const char *operation);
static void record_send(int index);
static char *catalog_cart_send(int i, const char *operation);
static char *send_stmt(void) {
    char *key = name();
    int i=mutation_index(key);
    if (i == mutation_count) fail("unknown mutation '%s'", key);
    record_send(i);
    Type t = mutations[i].type;
    need("=");
    char *op = source_name();
    if (shop_api && !strncmp(op, shop_api, strlen(shop_api)) && op[strlen(shop_api)] == '.')
        return catalog_cart_send(i, op);
    if (item_normalizer && eq(op, item_normalizer)) {
        item_code_used = true;
        if (t != STRING || mutations[i].queue || mutations[i].parallel || refresh_after[i])
            fail("item-code requires a string mutation without queue, parallel or refreshes");
        need("("); need("value"); need("=");
        char *value = as(expression(0), STRING);
        need(")");
        return format("item_normalize(&pending.replies[%d],%s);pending.completed=%d;",
                      i, value, then_action[i] ? i + 1 : 0);
    }
    if (check_only) app_worker_use(op);
    need("(");
    char *call;
    if (origin.account) {
        if (mutations[i].queue || mutations[i].parallel || then_action[i])
            fail("unsupported account mutation modifier");
        return identity_send(op,t,i);
    }
    int event=fieldbook ? (eq(op,"saveNote")?1:eq(op,"checkpointDraft")?2:eq(op,"discardDraft")?3:
                          eq(op,"libraryVersion")?4:eq(op,"removeNote")?5:0) : 0;
    if (event) {
        char *arg="NULL", *id="0", *revision="0";
        if (event==1 ? !RETURNS_FIELDS(t, {"id",NUMBER}, {"revision",NUMBER}) : t!=(event<=3 ? BOOL : NUMBER))
            fail("invalid reply type for %s",op);
        if (event<=2) {
            Expr note=expression(0);
            if (note.type!=notes.note) fail("expected a note");
            arg=note.code;
            if (event==2) note_checkpoint(arg);
        } else if (event==3) {
            if (!then_action[i]) fail("discardDraft requires a completion action");
            if (notes.discard && !eq(notes.discard,then_action[i])) fail("ambiguous discardDraft completion");
            notes.discard=then_action[i];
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
        if (check_only) check_target_request(s,NULL);
        if (s->live) fail("live sources cannot be sent");
        if (t!=s->result) fail("mutation type mismatch");
        int slot = resource_count;
        // Sending the same operation from another branch supersedes its old token.
        for (int k = 0; k < resource_count; ++k)
            if (resources[k].completion == i + 1 && resources[k].source == s) { slot = k; break; }
        if (slot == resource_count) {
            if (resource_count == MAX_REQUESTS) fail("too many requests");
            ++resource_count;
        }
        ResourceDecl *r=&resources[slot];
        r->source=s;
        r->completion=i+1;
        r->refresh=refresh_after[i];
        r->name=key;
        r->prepare=format("if(model.refresh[%d]) publish_url(&resources[%d],model.urls[%d]);",slot,slot,slot);
        r->prepare = format("%s else resources[%d].changed=0;", r->prepare, slot);
        if (!mutations[i].queue) {
            http_members=true;
            r->prepare=format("resources[%d].member=true;%s",slot,r->prepare);
        }
        char *args="", *body="";
        bool buffered=mutations[i].queue || mutations[i].parallel;
        char *url=buffered ? "call->url" : format("pending.urls[%d]",slot);
        char *dest=buffered ? "call->body" : format("pending.bodies[%d]",slot);
        char *work;
        if (s->payload)
            work=format("source_payload(%s,%s,%s,%s);",url,dest,s->url,
                        request_fields(s,buffered ? "&call->headers" : format("&pending.headers[%d]",slot)));
        else {
            for (int k=0;k<s->count;++k) {
                if(k) need(",");
                if (s->compound) {
                    body=format("%s%s",body,request_field(s,k));
                    continue;
                }
                char *arg=as(source_argument(s,k),s->types[k]);
                if(s->types[k]==NUMBER) arg=format("decimal(%s,%s)",buffer(),arg);
                if(s->json) body=format("%s{\"%s\",%s,%d},",body,s->params[k],arg,s->types[k]==NUMBER);
                args=format("%s{\"%s\",%s},",args,s->params[k],arg);
            }
            work=format("source_url(%s,%s,(const SourceArg[]){%s{0}});%s",url,s->url,args,
                        s->compound ? format("encoded(%s,4*CAP,%s);",dest,object_call(body,s->count)) :
                        s->json ? format("source_body(%s,(const BodyArg[]){%s{0}});",dest,body) : "");
        }
        need(")");
        remote_mutations=true;
        if (mutations[i].parallel) {
            if (!mutations[i].parallel_id) mutations[i].parallel_id=++http_parallel;
            int q=mutations[i].parallel_id-1;
            return format("{HttpCall *call=parallel_reserve(&pending.parallel[%d],%d,%d);if(call){%s"
                          "pending.replies[%d].pending=1;pending.replies[%d].failed=0;}}",q,q,slot,work,i,i);
        }
        if (mutations[i].queue) {
            http_sends=true;
            int q=http_queue_index(i);
            return format("{HttpCall *call=http_reserve(&pending.queues[%d],%d,%d);if(call){%s"
                          "pending.replies[%d].pending=1;}}",q,q,slot,work,i);
        }
        return format("%spending.refresh[%d]=1;pending.replies[%d].pending=1;pending.replies[%d].failed=0;",
                      work,slot,i,i);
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
        if (check_only) check_target_service(op);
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
    } else if (test_oracle) {
        // Use the oracle only for unresolved sources. Hash the call here
        // so queued sends keep their original arguments across commits.
        Mutation *m = &mutations[i];
        if (m->oracle_slot < 0) {
            oracle_mutations = true;
            m->oracle_slot = oracle_slot(NULL);
            oracle_slot(NULL); // alternate answer slot for rollback
            m->answer_type = oracle_type(t);
        }
        return format("test_send(&pending.sends[%d],oracle_key(\"%s\",%s),%d);",
                      i, op, oracle_args(), m->queue);
    } else if (android_worker()) {
        if (mutations[i].queue || mutations[i].parallel || refresh_after[i] || then_action[i])
            fail("unsupported worker mutation modifier");
        worker_sends=true;
        return format("worker_stage(&pending.worker[%d],\"%s\",%s,%s);",
                      i,op,worker_shape(t),worker_send_args(op,t));
    } else
        fail("unsupported mutation provider '%s'", op);
    need(")");
    return call;
}
static void emit_test_mutations(int state_count) {
    if (!oracle_mutations) return;
    puts("static void test_answer_sends(void) {");
    for (int i = 0; i < mutation_count; ++i) {
        Mutation m = mutations[i];
        if (m.oracle_slot < 0) continue;
        printf("if (!overflow && pending.sends[%d].sending) {\n", i);
        printf("TestSend *s=&pending.sends[%d];\n", i);
        printf("const Json *reply=oracle_answer(%d+!s->version,s->key,%s);\n", m.oracle_slot, m.answer_type);
        puts("if (!reply || overflow) {overflow=1;return;}");
        printf("pending.replies[%d]=(Result){.external=reply};\n", i);
        printf("s->sending=false; s->version=!s->version; s->armed=%d;\n", then_action[i] != NULL);
        puts("++pending.requests;");
        if (*m.oracle_refresh) puts(m.oracle_refresh);
        for (int j = 0; j < resource_count; ++j)
            if (refresh_after[i] & (1u << j)) printf("pending.refresh[%d]=1;\n", j);
        puts("}");
    }
    // A refused queue head is retained. Retry only after a state or
    // reply change, never just because the clock moved.
    puts("bool stalled=false;\n"
         "for (int i=0;i<EX_ORACLE_MUTATIONS;++i) stalled|=pending.sends[i].stalled;\n"
         "if (stalled && !overflow) { bool changed=false;");
    for (int i = 0; i < state_count; ++i)
        printf("changed|=memcmp(&model.s%d,&pending.s%d,sizeof model.s%d)!=0;\n", i, i, i);
    puts("for (int i=0;i<EX_ORACLE_MUTATIONS;++i)\n"
         "changed|=!json_equal(model.replies[i].external,pending.replies[i].external);\n"
         "if (changed) for (int i=0;i<EX_ORACLE_MUTATIONS;++i) pending.sends[i].stalled=false;\n"
         "}}");
}
