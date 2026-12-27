// Synchronous input properties from the Contract sidecar. The evaluator
// sees a committed model at boot and after every delivered tap or edit.
// Without timers or providers the input and its land see the same values.
static char *property_script, *property_rows[MAX_LINES];
static int property_count;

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

static void property_line(int action, char *title) {
    need("expect");
    need("state");
    char *key = name();
    Binding *binding = resolve(key);
    if (!binding) fail("unknown state or derive '%s'", key);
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
    if (task_count || mutation_count || provider_count || resource_count || service_count ||
        clock_used || performance_used) fail("properties require synchronous state and derives");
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
        if (take("after")) {
            char *key = string();
            for (int i = first_action; i < action_count; ++i)
                if (eq(key, data_string(actions[i].name, (int)strlen(actions[i].name)))) action = i + 1;
            if (!action) fail("unknown action in after property");
        } else if (!take("always")) break;
        char *title = string();
        int level = block(0);
        while (indent == level) property_line(action, title);
    }
    if (!property_count || indent != 0) fail("expected properties followed by a test");
    tests[steps++] = format("double prior[%d]={0}; int checked[%d]={0};", property_count, property_count);
}

static char *property_input(char *event) {
    return format("if (!(%s)) { fprintf(stderr,\"refused property input at line %d\\n\"); ++errors; }\n"
                  "else errors+=observe_properties(prior,checked,%d);", event, line, line);
}

static void emit_properties(void) {
    puts("#include <math.h>\nstatic int observe_properties(double *prior, int *checked, int at) {"
         "\n(void)prior; int errors=0;");
    for (int i = 0; i < property_count; ++i) puts(property_rows[i]);
    puts("return errors;\n}");
}

static void property_totals(void) {
    printf("int total=0;\nfor(int i=0;i<%d;++i) {\n", property_count);
    puts("if(!checked[i]) { fprintf(stderr,\"property check %d never ran\\n\",i+1); ++errors; }\n"
         "total+=checked[i]; }\nprintf(\"%d property checks\\n\",total);");
}
