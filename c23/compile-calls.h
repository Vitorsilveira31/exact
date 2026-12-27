// Resolve forward action references after the root scope has been read.
// A macro keeps arguments evaluated against the same action snapshot.
static struct {
    char *name;
    int count;
    Type types[MAX_ARGS];
} forwards[MAX_LINES];
static int forward_count;
static char *forward(char *id, bool arguments) {
    int n = forward_count++;
    if (n >= MAX_LINES) fail("too many action references");
    forwards[n].name = id;
    char *args = "";
    if (arguments && !take(")")) {
        do {
            int k = forwards[n].count++;
            if (k == MAX_ARGS) fail("too many arguments");
            Action *target=find_action(id);
            Expr arg = (target && k<target->count && (target->types[k]&ARRAY) && take("[]")) ?
                (Expr){target->types[k],"NULL"} : expression(0);
            forwards[n].types[k] = arg.type;
            args = format("%s%s%s", args, k ? "," : "", arg.code);
        } while (take(","));
        need(")");
    }
    return format("invoke%d(%s);", n, args);
}
static void emit_calls(void) {
    if (!forward_count && !live_list && !remote_mutations && !fieldbook && !service_count) return;
    for (int j = 0; j < action_count; ++j) {
        Action *a = &actions[j];
        printf("static void act%d(", j);
        if (!a->count) printf("void");
        for (int k = 0; k < a->count; ++k)
            printf("%s%s", k ? "," : "", ctype_name(a->types[k]));
        puts(");");
    }
    for (int j = 0; j < forward_count; ++j) {
        Action *a = find_action(forwards[j].name);
        if (!a || a->count != forwards[j].count) fail("unresolved action %s", forwards[j].name);
        for (int k = 0; k < a->count; ++k)
            if (a->types[k] != forwards[j].types[k]) fail("action argument type mismatch");
        printf("#define invoke%d act%td\n", j, a - actions);
    }
    if (!live_list && !remote_mutations && !fieldbook && !service_count) return;
    puts("static void complete_action(int n){switch(n){");
    for (int j = 0; j < mutation_count; ++j)
        if (then_action[j]) {
            Action *a = find_action(then_action[j]);
            if (!a || a->count) fail("expected mutation completion handler");
            printf("case %d:act%td();break;\n", j + 1, a - actions);
        }
    puts("}}");
}
static void body(int parent);
static void match_statement(int level) {
    Expr e = expression(0);
    if (!(e.type & OPTIONAL)) fail("expected optional match");
    int arm = block(level), saved = bound;
    if (modern) take("case"); else need("case");
    need("some");
    need("(");
    char *id = name();
    need(")");
    bind(id, project((Type)(e.type & ~OPTIONAL), e.code), false);
    emit(format("if(%s){", e.code));
    body(arm);
    bound = saved;
    if (indent != arm) fail("expected none case");
    if (modern) take("case"); else need("case");
    need("none");
    emit("}else{");
    char *q = cursor;
    while (q < limit && !*q)
        ++q;
    if (q < limit && (int)strspn(q, " ") > arm)
        body(arm);
    else
        next();
    emit("}");
}
