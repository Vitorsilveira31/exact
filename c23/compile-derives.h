// Parse each derive on its first read, then emit it before its consumers.
// The saved cursor lets the expression parser report the defining line.
typedef struct {
    char *id, *rhs;
    int line;
    bool active;
} Derive;
static Derive decls[MAX_LINES];
static int declared;

static int data_bindings;
static Binding resolved[MAX_LINES];
static Binding *resolve(char *id) {
    Binding *b = lookup(id);
    if (b) return b;
    if (scope>=0) {
        for (int i=0;i<data_bindings;++i)
            if (eq(id,bindings[i].name)) return &bindings[i];
        return NULL;
    }
    for (int i = 0; i < declared; ++i) {
        Derive *d = &decls[i];
        if (!d->id)continue;
        if (!eq(d->id, id)) continue;
        if (resolved[i].name) {
            bind_derive(resolved[i].name, resolved[i].value, root_look_reads[i]);
            bindings[bound-1].number_extent=resolved[i].number_extent;
            return &bindings[bound-1];
        }
        if (d->active) fail("cycle through derive '%s'", id);
        d->active = true;
        int saved_line = line;
        char *saved_p = p;
        p = d->rhs;
        line = d->line;
        NumericMap *saved_map = numeric_map;
        numeric_map = NULL;
        int outer_extent=number_extent;
        number_extent=0;
        Expr e = look_expression(&root_look_reads[i], true);
        int extent=number_extent;
        number_extent=outer_extent;
        numeric_map = saved_map;
        if (e.type == RANGE) e.code = format("range_count(%s)", e.code);
        if (!end()) fail("unexpected syntax near %.40s", p);
        char *key = format("d%d", derives);
        if (web_target && duo && e.type==STRING && literal_page(e.code)) guide_page_literals[derives]=key;
        derived_values[derives] = (Expr){e.type, key};
        char *span=location_span(e.code);
        location_derive[derives]=span!=NULL;
        derive[derives++] = format(e.type == NUMBER ? "%s=slot_number(%s);" : "%s=%s;", key, span?span:e.code);
        if (span) key=location_string(key);
        if ((e.type&ARRAY) || text_list(e.type)) record_bounds(key,bounds_for(e.code));
        bind_derive(d->id, (Expr){e.type, key}, root_look_reads[i]);
        if (e.type==NUMBERS || e.type==RANGE) bindings[bound-1].number_extent=extent;
        resolved[i]=bindings[bound-1];
        p = saved_p;
        line = saved_line;
        return lookup(id);
    }
    return NULL;
}
