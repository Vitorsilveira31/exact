// Resolve the root fields after all provider declarations. A conversation
// provider owns its original three slots. Other fields use the keys and
// record signatures defined by web_settings.rs and plan/observe/src/lib.rs.
static struct Persisted {
    char *name, *target;
    Type type;
    int bound;
    bool flags, infer;
} persisted[MAX_LINES];
static int persisted_count;

static void keep_state(char *id, char *target, Type t, bool typed, char *initial) {
    if (depth) fail("only root state can use persist; move '%s' to the root component", id);
    // Boolean lists have their own expression type, but share the numeric
    // buffer. Store the element kind alongside the persistence schema.
    bool flags=t==BOOLS || (typed && declared_flags);
    if (t==BOOLS) t=NUMBERS;
    int bound = typed ? declared_limit : t & ARRAY ? -1 : t == NUMBERS || text_list(t) ? EX_ROWS : 0;
    bool infer = !typed && t == OPEN_OPTION && eq(initial, "NULL");
    persisted[persisted_count++] = (struct Persisted){id, target, t, bound, flags, infer};
}

// A state initialized with untyped none has no element type yet. A
// concrete write or a typed parameter can fix it. The payload and the
// option share a Json pointer until a scalar projection is requested.
static void constrain_option(Expr value, Type type) {
    if (type == OPEN_OPTION) return;
    for (int j = bound; j-- > 0;) {
        Binding *binding = &bindings[j];
        if (!binding->writable || !eq(binding->value.code, value.code)) continue;
        if (binding->value.type != OPEN_OPTION && binding->value.type != type)
            fail("inconsistent option type for '%s'", binding->name);
        binding->value.type = type;
        for (int i = 0; i < persisted_count; ++i) {
            struct Persisted *slot = &persisted[i];
            if (!slot->infer || !eq(slot->target, binding->value.code)) continue;
            slot->infer = false;
            slot->type = type;
            if (type & ARRAY) slot->bound = -1;
        }
        return;
    }
}

static void persistence_config(void) {
    int n = 0;
    for (int i = 0; i < persisted_count; ++i) {
        struct Persisted s = persisted[i];
        int pos = eq(s.name, "conversation") ? 0 : eq(s.name, "opened") ? 1 : eq(s.name, "online") ? 2 : -1;
        if (live_list && pos >= 0) {
            if (s.type != (pos ? BOOL : STRING) || s.bound) fail("invalid conversation field '%s'", s.name);
            live_fields[pos] = s.target;
        } else persisted[n++] = s;
    }
    persisted_count = n;
    if (n) printf("#define EX_PERSIST %d\n", n);
    if (n && numeric_ids) puts("#define EX_PERSIST_ID (J_ARRAY+1)");
}

// Emit the same shape recursively for name checks and tuple conversion.
// Include bounds in the validator only, so a smaller list can still fit.
static char *persist_type(const char *name, Type t, int bound, bool flags, int level) {
    if (level >= JSON_DEPTH - 2) fail("persisted value '%s' is too deep", name);
    Type base = (Type)(t & ~(OPTIONAL | ARRAY));
    if (enum_for(base)) fail("cannot persist a tagged enum; keep a string enum instead");
    if (text_list(base) || base == NUMBERS || (t & ARRAY)) {
        if (!bound) bound = t & ARRAY ? -1 : EX_ROWS;
    } else bound = 0;
    // The element type determines both the tuple signature and wire kind.
    if (text_list(base)) base = list_item(base);
    bool text = stored_text(base);
    bool boolean = base == BOOL || (base == NUMBERS && flags);
    bool record = base >= RECORD;
    if (!text && !boolean && !record && base != NUMBER && base != NUMBERS)
        fail("unsupported persistent field '%s'", name);
    const char *kind = numeric_id(base) ? "EX_PERSIST_ID" :
                       text ? "J_STRING" : boolean ? "J_BOOL" : record ? "J_OBJECT" : "J_NUMBER";
    printf("{\"%s\",%s,%d,%d,", name, kind, bound, !!(t & OPTIONAL));
    if (vocabulary(base)) {
        Vocabulary *v = &vocabularies[base - VOCAB];
        printf("(const char *const[]){");
        for (int j = 0; j < v->count; ++j) printf("%s,", v->values[j]);
        printf("NULL},");
    } else printf("NULL,");
    char *shape = format("%s%s", t & OPTIONAL ? "?" : "", bound ? "*" : "");
    if (!record) {
        printf("NULL}");
        return format("%s%s", shape, text && !numeric_id(base) ? "s" : boolean ? "b" : "n");
    }
    Shape *s = &shapes[base - RECORD];
    printf("(const PersistType[]){");
    shape = format("%s{", shape);
    for (int i = 0; i < s->count; ++i) {
        char *field = persist_type(s->fields[i], s->types[i], s->bounds[i], s->flags[i], level + 1);
        printf(",");
        shape = format("%s%s:%s,", shape, s->fields[i], field);
    }
    printf("{0}}}");
    return format("%s}", shape);
}

static void emit_persistence(void) {
    if (!persisted_count) return;
    const char *id = json_text(json_member(json_member(manifest, "app"), "id"));
    if (!*id) id = json_text(json_member(manifest, "id"));
    if (strlen(id) > 128 || strspn(id, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-") != strlen(id))
        fail("invalid app id for persistent storage");
    puts("typedef struct PersistType { const char *name; int kind,bound,optional;"
         " const char *const *allowed; const struct PersistType *fields; } PersistType;");
    puts("static const struct PersistSlot { const char *key; const void *live; void *edit;"
         " Document *storage; PersistType type; const char *shape; } persist_slots[EX_PERSIST] = {");
    bool records = false;
    for (int i = 0; i < persisted_count; ++i) {
        struct Persisted s = persisted[i];
        if (s.infer) fail("give '%s' an explicit option type", s.name);
        char *field = s.target + strlen("model.");
        printf("{\"exact:persist:v1:%s:%s\",&%s,&pending.%s,", id, s.name, s.target, field);
        if (s.type >= RECORD) printf("%s_storage,", field);
        else printf("NULL,");
        char *shape = persist_type(s.name, s.type, s.bound, s.flags, 0);
        if (strchr(shape, '{')) {
            records = true;
            printf(",\"%s\"},\n", shape);
        } else puts(",NULL},");
    }
    puts("};");
    if (records) puts("#define EX_PERSIST_RECORDS 1");
}

static void check_persisted_bounds(void) {
    for (int i = 0; i < persisted_count; ++i) {
        struct Persisted s = persisted[i];
        if (s.bound <= 0) continue;
        if (s.type >= RECORD) printf("if(json_count(%s)>%d)overflow=1;\n", s.target, s.bound);
        else printf("if(%s.count>%d)overflow=1;\n", s.target, s.bound);
    }
}
