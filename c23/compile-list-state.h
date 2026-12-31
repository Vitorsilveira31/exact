// Bounds belong to expression sites. Lists of the same item type may have
// different lengths, even within the same view.
typedef struct {
    int rows;
    const int *nested;
    bool per_row;
    const char *projection;
} ListBounds;
static struct { const char *code; ListBounds bounds; } list_bounds[MAX_LINES];
static int list_bounds_count;
static void record_bounds(const char *code, ListBounds bounds) {
    if (!bounds.rows) return;
    if (list_bounds_count == MAX_LINES) fail("too many bounded lists");
    list_bounds[list_bounds_count].code = code;
    list_bounds[list_bounds_count++].bounds = bounds;
}
static ListBounds bounds_for(const char *code) {
    for (int i = list_bounds_count; i-- > 0;)
        if (list_bounds[i].code == code) return list_bounds[i].bounds;
    return (ListBounds){0};
}
static void record_bound(const char *code, int rows) { record_bounds(code, (ListBounds){.rows=rows}); }
static int record_rows(const char *code) { return bounds_for(code).rows; }

// A string array may outgrow the field count of a record constructor.
static char *string_array_field(const char *key, const char *list) {
    int site = numeric_count;
    add_numeric_helper(format("static Json strings%d[LIST_ROWS];", site));
    return format("string_cells(\"%s\",strings%d,LIST_ROWS,%s),", key, site, list);
}
static char *number_array_field(const char *key, const char *list, bool flags, int limit) {
    int site = numeric_count;
    const char *capacity = limit > 0 ? format("%d", limit) : "EX_NUMBER_CAP";
    add_numeric_helper(format("static Json numbers%d[%s];", site, capacity));
    return format("number_cells(\"%s\",numbers%d,%s,%s,%d),", key, site, capacity, list, flags);
}

// An unannotated [] has no element type until a write supplies one.
// Track each slot by the expression bound to it, even when a nested
// component declares a different state with the same name.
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
    if (record_rows(value.code)>capacity) fail("%s: ID list exceeds declared capacity",rule);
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
