// An unannotated [] has no element type until a write supplies one.
// Track each slot by the expression bound to it, even when a nested
// component declares a different state with the same name.
static char *single_lists[256];
static int literal_lengths[256], singleton_count;
static struct ListState {
    const char *ref, *name;
    int capacity;
    bool open;
} list_states[MAX_LINES];
static int list_state_count;

static struct ListState *list_state(Expr x) {
    if (text_list(x.type&~OPTIONAL)) for (int i=list_state_count;i-->0;)
        if (list_states[i].ref==x.code) return &list_states[i];
    return NULL;
}

static void check_list_length(Expr value, int capacity, const char *rule) {
    for (int j=0;j<singleton_count;++j)
        if (single_lists[j]==value.code && literal_lengths[j]>capacity)
            fail("%s: ID list exceeds declared capacity",rule);
}

static void track_list(Expr value, const char *name, int capacity, bool open) {
    if (list_state_count==MAX_LINES) fail("too many inferred lists");
    list_states[list_state_count++]=(struct ListState){value.code,name,capacity,open};
}

// Record the actual expression site. Searching emitted C for [] would
// count empty subexpressions in a non-empty literal as well.
static bool empty_literal(Expr value) {
    struct ListState *s=list_state(value);
    return s && s->open && !s->name;
}
static bool open_list(Expr value) {
    struct ListState *s=list_state(value);
    return s && s->open;
}

static void constrain_list(Binding *target, Expr value) {
    struct ListState *s=list_state(target->value);
    if (!s) return;
    if (s->open && text_list(value.type) && !open_list(value)) {
        s->open=false;
        target->value.type=value.type;
        // Lists bind the address of the model field. The saved slot
        // names the field itself, without the leading ampersand.
        for (int i=0;i<persisted_count;++i)
            if (eq(s->ref+1,persisted[i].target)) persisted[i].type=value.type;
    }
    if (s->capacity) check_list_length(value,s->capacity,"type-assign");
}

static void check_list_types(void) {
    for (int i=0;i<list_state_count;++i) {
        struct ListState *s=&list_states[i];
        if (s->open && s->name) fail("type-cannot-infer: no item type for '%s'",s->name);
    }
}

static void check_list_bounds(void) {
    for (int i=0;i<list_state_count;++i) {
        struct ListState *s=&list_states[i];
        if (s->capacity) printf("if((%s)->count>%d)overflow=1;\n",s->ref,s->capacity);
    }
}
