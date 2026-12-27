// Check boot, inputs and every committed timer or continuation in the
// test oracle. A wait lands data without advancing virtual time.
static char *property_script, *property_rows[MAX_LINES];
static int property_count;
static int refusal_action[MAX_LINES];
static bool has_refusals;
static const char *property_source;

static char *property_number(void) {
    bool negative = take("-");
    space();
    if (!digit(*p)) fail("expected a numeric literal");
    char *value = number_literal();
    return negative ? format("(-%s)", value) : value;
}

static char *property_literal(Expr value) {
    if (string_type(value.type)) return format("equal(%s,%s)", value.code, string());
    if (value.type == NUMBER) return format("(%s==%s)", value.code, property_number());
    if (value.type == BOOL) {
        if (take("true")) return value.code;
        if (take("false")) return format("!%s", value.code);
    }
    fail("expected a scalar literal of the observed type");
}

// LLP 1151 D1. Only the transitive reads of this observation can
// disqualify it. A committed state is a leaf even when an action wrote it.
static char *property_dependency(int head) {
    for (int j = head; j; j = look_reads[j].next) {
        LookRead *read = &look_reads[j];
        if (read->visited) continue;
        read->visited = 1;
        if (read->kind == CLOCK_READ) return format("`%s(…)`", read->name);
        if (read->kind == BINDING_READ && oracle_index(read->name) >= 0)
            return format("resource `%s`", read->name);
        char *dependency = property_dependency(read->through);
        if (dependency)
            return format("%s`%s` -> %s", read->kind == CALL_READ ? "fn " : "", read->name, dependency);
    }
    return NULL;
}

static void property_line(int action, char *title) {
    need("expect");
    need("state");
    char *key = name();
    Binding *binding = resolve(key);
    if (!binding) fail("unknown state or derive '%s'", key);
    if (oracle_index(key) >= 0) fail("analyze-property-read: `%s` is a resource", key);
    if (!binding->writable) {
        char *dependency = property_dependency(look_bindings[binding-bindings].through);
        if (dependency) fail("analyze-property-read: `%s` -> %s: property depends on external data or time", key, dependency);
    }
    Expr value = binding->value;
    if (!binding->writable && !(value.code[0] == 'd' && digit(value.code[1])))
        fail("expected a root state or derive");
    int i = property_count++;
    char *v = value.code, *holds, *save = "";
    if (take("stays")) {
        if (action) fail("stays requires always");
        char *match = property_literal(value);
        holds = format("!at || !prior[%d] || (%s)", i, match);
        save = format("prior[%d]=%s;", i, match);
    } else if (take("in")) {
        holds = property_literal(value);
        while (!end()) holds = format("%s || %s", holds, property_literal(value));
    } else if (take("==")) {
        if (take("old")) {
            if (!action || value.type != NUMBER) fail("old requires a numeric after property");
            const char *op = take("+") ? "+" : take("-") ? "-" : NULL;
            holds = format("%s==prior[%d]%s%s", v, i, op ? op : "", op ? property_number() : "");
            // Snapshot at every step, including inputs to other actions.
            save = format("prior[%d]=%s;", i, v);
        } else holds = property_literal(value);
    } else if (value.type == NUMBER && take("whole")) {
        holds = format("trunc(%s)==%s", v, v);
    } else if (value.type == NUMBER && take(">=")) {
        holds = format("%s>=%s", v, property_number());
    } else if (value.type == NUMBER && take("<=")) {
        holds = format("%s<=%s", v, property_number());
    } else fail("unsupported property check");
    if (!end()) fail("unexpected property syntax");
    char *eligible = action ? format("at && model.property_action==%d", action) : "1";
    property_rows[i] = format(
        "if (%s) { ++checked[%d]; if (!(%s)) {\n"
        "if(at) fprintf(stderr,\"property line %d failed at step line %%d: %%s\\n\",at,%s);\n"
        "else fprintf(stderr,\"property line %d failed at boot: %%s\\n\",%s);\n"
        "++errors; } }\n%s", eligible, i, holds, line, title, line, title, save);
    next();
}

static void property_sidecar(void) {
    if (indent >= 0) fail("property mode needs tests in a separate sidecar");
    if (resource_count || service_count || clock_used)
        fail("properties require the test oracle");
    for (int i = 0; i < mutation_count; ++i)
        if (mutations[i].oracle_slot < 0) fail("properties require test mutation providers");
    for (int i = 0; i < provider_count; ++i)
        if (oracle_index(provider_names[i]) < 0) fail("properties require test resource providers");
    property_source = path;
    path = property_path;
    line = 0;
    property_script = calloc(sizeof source, 1);
    if (!property_script) fail("cannot allocate property source");
    size_t bytes = read_contract(property_script);
    p = NULL;
    cursor = property_script;
    limit = cursor + bytes;
    split_lines(cursor, limit);
    next();
    while (indent == 0) {
        int action = 0;
        bool never=take("never");
        if (never || take("after")) {
            if (never) need("refuses");
            else if (task_count || mutation_count) fail("after requires synchronous input");
            char *key = string();
            for (int i = first_action; i < action_count; ++i)
                if (eq(key, data_string(actions[i].name, (int)strlen(actions[i].name)))) action = i + 1;
            if (!action) fail(never ? "unknown action in never property" : "unknown action in after property");
            if (never) {
                if (!end()) fail("unexpected never property syntax");
                refusal_action[property_count++]=action;
                has_refusals=true;
                next();
                continue;
            }
        } else if (!take("always")) break;
        char *title = string();
        int level = block(0);
        while (indent == level) property_line(action, title);
    }
    if (!property_count || indent != 0) fail("expected properties followed by a test");
    tests[steps++] = format("double prior[%d]={0}; int checked[%d]={0};", property_count, property_count);
}

static bool property_callbacks(void) {
    return property_count && (task_count || mutation_count);
}

static char *property_boot(int level) {
    char *size = "";
    if (indent == level && take("size")) {
        int width = integer();
        if (*p++ != 'x') fail("expected width x height");
        int height = integer();
        if (!width || !height || width > 32768 || height > 32768) fail("invalid viewport size");
        size = format("if (ex_wants_viewport() && !ex_viewport(%d,%d,0,0)) ++errors;", width, height);
        next();
    }
    return format("ex_init(); %s test_clock_start(); "
                  "if (!ex_ready()) ++errors; else errors+=observe_properties(prior,checked,0);", size);
}

// Keep the counters in the test runner. A callback can only borrow them
// while the clock is delivering a synchronous batch.
static char *property_clock(char *step) {
    if (!property_callbacks()) return step;
    return format("model.probe=(TestProbe){prior,checked,%d}; %s "
                  "model.probe=pending.probe=previous.probe=(TestProbe){0};", line, step);
}

static char *property_input(char *event) {
    char *land = mutation_count ? property_clock("test_data_clock();") : "";
    return format("{int before=test_clock_failures; if (%s) { errors+=observe_properties(prior,checked,%d); %s }\n"
                  "else if (before==test_clock_failures) { fprintf(stderr,\"refused property input at line %d\\n\"); ++errors; }}",
                  event, line, land, line);
}

static void emit_properties(void) {
    if (has_refusals) {
        // A refused transaction rolls back its model. Count the action
        // attempted in the pending state independently of the rollback.
        puts("#define EX_TEST_REFUSALS 1");
        printf("static int refusal_checks[%d];\n",property_count);
        puts("static void property_ran(int action, int ok, const char *kind) {");
        for (int i=0; i<property_count; ++i) {
            int a=refusal_action[i];
            if (!a) continue;
            const char *key=actions[a-1].name;
            printf("if(action==%d) { ++refusal_checks[%d]; if(!ok) { ++test_clock_failures; "
                   "fprintf(stderr,\"ran %%s %%s refused\\n\",kind,%s); }}\n",a,i,data_string(key,(int)strlen(key)));
        }
        puts("}");
    }
    puts("#include <math.h>\nstatic int observe_properties(double *prior, int *checked, int at) {"
         "\n(void)prior; (void)checked; (void)at; int errors=0;");
    for (int i = 0; i < property_count; ++i) if (property_rows[i]) puts(property_rows[i]);
    puts("return errors;\n}");
    if (property_callbacks()) {
        puts("static void observe_clock_commit(void) {\n"
             "TestProbe probe=model.probe;\n"
             "if (probe.checked) test_clock_failures+=observe_properties(probe.prior,probe.checked,probe.at);\n"
             "}");
    }
}

static void property_totals(void) {
    for (int i=0;i<property_count;++i)
        if (refusal_action[i]) printf("checked[%d]=refusal_checks[%d];\n",i,i);
    printf("int total=0;\nfor(int i=0;i<%d;++i) {\n", property_count);
    puts("if(!checked[i]) { fprintf(stderr,\"property check %d never ran\\n\",i+1); ++errors; }\n"
         "total+=checked[i]; }\nprintf(\"%d property checks\\n\",total);");
}
