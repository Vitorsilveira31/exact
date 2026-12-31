// Row counts come from the provider, independently of local record names.
typedef struct {
    const char *id, *nested;
    int rows;
    Shape fields;
} DuoSource;
static const DuoSource duo_sources[] = {
    {"items", NULL, 24, {.count=4, .fields={"id","title","summary","body"}, .types={NUMBER,STRING,STRING,LIST}}},
    {"imageRows", NULL, 0, {.count=3, .fields={"id","asset","caption"}, .types={NUMBER,STRING,STRING}}},
    {"document", "blocks", 155, {.count=2, .fields={"id","text"}, .types={NUMBER,STRING}}},
    {"feed", NULL, 200, {.count=3, .fields={"id","who","body"}, .types={NUMBER,STRING,STRING}}},
    {"keyboardRows", NULL, 40, {.count=1, .fields={"id"}, .types={NUMBER}}},
};
enum { DUO_SOURCES = sizeof duo_sources / sizeof *duo_sources };

static const Shape *duo_projection(const DuoSource *source, Type t, int *limit) {
    if (source->nested) {
        const Shape *doc = worker_record(t);
        const Type *field = worker_field(doc, source->nested);
        if (!field || doc->count != 1) return NULL;
        t = *field;
        if (limit) *limit = doc->bounds[0];
    }
    return (t & ARRAY) ? worker_record(t & ~ARRAY) : NULL;
}

static const char *duo_unknown_field(const DuoSource *source, const Shape *record) {
    for (int i = 0; i < record->count; ++i) {
        const Type *field = worker_field(&source->fields, record->fields[i]);
        if (!field || *field != record->types[i]) return record->fields[i];
    }
    return NULL;
}

static bool bind_duo_queries(bool typed) {
    ModuleQuery queries[DUO_SOURCES];
    ModuleRead reads[DUO_SOURCES] = {0};
    for (int i = 0; i < DUO_SOURCES; ++i)
        queries[i] = (ModuleQuery){duo_sources[i].id, 0, !duo_sources[i].nested};
    unsigned matched = bound_queries(queries, DUO_SOURCES, typed ? reads : NULL);
    if (!typed) return matched && (matched & (matched - 1));
    // Partial projections of only an id also occur in unrelated worker APIs.
    // Require an independent operation and a complete or nested projection.
    int compatible = 0;
    bool specific = false;
    for (int i = 0; i < DUO_SOURCES; ++i) {
        if (!reads[i].binding) continue;
        const DuoSource *source = &duo_sources[i];
        const Shape *row = duo_projection(source, reads[i].result, NULL);
        if (!row || !row->count || duo_unknown_field(source, row)) continue;
        if (source->nested || row->count == source->fields.count) specific = true;
        ++compatible;
    }
    return specific && compatible >= 2;
}

static int duo_rows[MAX_SHAPES];
static char *duo_results[DUO_SOURCES];
static int duo_row_count(Type element, const char *list) {
    for (int i = 0; i < DUO_SOURCES; ++i)
        if (duo_results[i] == list) return duo_sources[i].rows;
    int limit = duo_rows[element - RECORD];
    return limit ? limit : -1;
}

static char *duo_data(const DuoSource *source, Type t) {
    int limit = declared_limit;
    const Shape *record = duo_projection(source, t, &limit);
    if (!record || (limit > 0 && limit < source->rows))
        fail("expected a record list shape for '%s' with room for %d rows", source->id, source->rows);
    const char *invalid = duo_unknown_field(source, record);
    if (invalid) fail("invalid shape field '%s' for '%s'", invalid, source->id);
    int *extent = &duo_rows[record - shapes];
    if (*extent < source->rows) *extent = source->rows;
    char **result = &duo_results[source - duo_sources];
    if (!*result) *result = format("&duo_%s", source->id);
    return *result;
}

static bool duo_frame_shape(Type t) {
    const Shape *frame = worker_record(t);
    if (!frame) return false;
    for (int i = 0; i < frame->count; ++i) {
        const char *name = frame->fields[i];
        if (frame->types[i] != NUMBER ||
            !(eq(name,"x") || eq(name,"y") || eq(name,"width") || eq(name,"height"))) return false;
    }
    return true;
}

static void duo_host_shape(const char *id, Type t) {
    const Shape *record = worker_record(t);
    if (!record) fail("expected a record shape for '%s'", id);
    for (int i = 0; i < record->count; ++i) {
        const char *field = record->fields[i];
        Type type = record->types[i];
        if (eq(id, "exactViewport")) {
            if (type == NUMBER && (eq(field,"width") || eq(field,"height") || eq(field,"keyboardHeight") ||
                eq(field,"horizontalViewportSegments") || eq(field,"verticalViewportSegments"))) continue;
            if (type == BOOL && eq(field,"arrangementAvailable")) continue;
            if (type == STRING && eq(field,"devicePosture")) continue;
            if ((type & ARRAY) && eq(field,"segments") && duo_frame_shape(type & ~ARRAY)) continue;
        } else if ((type & OPTIONAL) && worker_record(type & ~(OPTIONAL | ARRAY))) {
            if (eq(id,"exactNativeChain")) {
                if ((type & ARRAY) && eq(field,"entries")) continue;
            } else if (type & ARRAY) {
                if (eq(field,"regions")) continue;
            } else if (eq(field,"frame") || eq(field,"ownerSize")) {
                if (duo_frame_shape(type & ~OPTIONAL)) continue;
            } else if (eq(field,"keyboard") || eq(field,"observations") || eq(field,"scroll") ||
                       eq(field,"chrome")) continue;
        }
        fail("invalid shape field '%s' for '%s'", field, id);
    }
}

static bool duo_resource(void) {
    char *start = p;
    char *binding = name();
    need("=");
    char *id = source_name();
    bool geometry = eq(id,"exactGeometry"), chain = eq(id,"exactNativeChain");
    const DuoSource *source = NULL;
    for (int i = 0; i < DUO_SOURCES; ++i)
        if (eq(id, duo_sources[i].id)) source = &duo_sources[i];
    if (declared_source(id) || (!source && !geometry && !chain && !eq(id,"exactViewport"))) {
        p = start;
        return false;
    }
    need("(");
    char *target = NULL;
    if (geometry || chain) {
        if (take(")")) fail("expected one string argument for '%s'", id);
        target = as(expression(0), STRING);
        if (!take(")")) fail("expected one string argument for '%s'", id);
    } else if (!take(")")) fail("expected no arguments for '%s'", id);
    need("as");
    need("shape");
    Type t = type();
    char *value;
    if (source) value = duo_data(source, t);
    else {
        duo_host_shape(id, t);
        // A missing native hierarchy has no entries. Only frame measurements
        // are available through the local geometry provider.
        if (geometry && worker_field(worker_record(t), "frame")) {
            read_frame = true;
            value = format("duo_geometry(%s)", target);
        } else if (chain || geometry) value = "NULL";
        else {
            viewport_used = true;
            value = "duo_viewport(&model.viewport)";
        }
    }
    bind(binding, (Expr){t,value}, false);
    next();
    return true;
}

static const char *duo_stack;
static bool bounded_numeric_rows(Expr sequence, int extent, char *item, char *index,
                             int parent, int level, char *visible) {
    bool numbers = sequence.type == NUMBERS;
    char *list = sequence.code;
    if (numbers ? !extent : sequence.type != RANGE || !digit(*list)) return false;
    if (!index || !take(index)) need(item);
    int child = block(level), before = bound, start = count, initial = buffers;
    double length = numbers ? extent : strtod(list, NULL);
    if (length > MAX_NODES || length < 0 || (int)length != length || in_repeat) fail("expected bounded rows");
    int rows = (int)length;
    if (!rows) {
        while (indent >= child) skip_line();
        return true;
    }
    in_repeat = row_buffers = true;
    char *value = numbers ? format("(row<(%s).count?(%s).items[row]:0)", list, list) : "row";
    bind_iteration(item, (Expr){NUMBER,value}, index, "row");
    view(parent, child, numbers ? format("(%s&&row<(%s).count)", visible, list) : visible);
    in_repeat = row_buffers = false;
    bound = before;
    int size = count - start;
    if (size < 1 || size > (MAX_NODES - start) / rows) fail("too many row nodes");
    repeats[start] = (Repeat){start,size,rows,buffers-initial};
    count = start + size * rows;
    buffers += (rows - 1) * (buffers - initial);
    if (buffers > 16384) fail("too many string operations");
    return true;
}

// Only literal strings may authorize a bundled document's inline script.
// Literal joins consist entirely of adjacent octal-escaped strings.
static const char *guide_page_literals[MAX_LINES];
static bool literal_page(const char *value) {
    if (*value != '"') {
        for (int i = 0; i < derives; ++i)
            if (guide_page_literals[i] == value) return true;
        return false;
    }
    do {
        ++value;
        while (*value == '\\') {
            ++value;
            if (strspn(value, "01234567") != 3) return false;
            value += 3;
        }
        if (*value++ != '"') return false;
    } while (*value == '"');
    return !*value;
}

// Name intermediate projections before expanding the inspector components.
// Each computed inset is evaluated once, even when displayed on four edges.
static Expr duo_value(Expr e) {
    if(!duo || in_repeat || e.type==CALLBACK || strlen(e.code)<24)return e;
    if(derives==MAX_LINES)fail("too many local projections");
    char *key=format("d%d",derives);
    if (web_target && e.type==STRING && literal_page(e.code)) guide_page_literals[derives]=key;
    derived_values[derives]=(Expr){e.type,key};
    derive[derives++]=format("%s=%s;",key,e.code);
    return (Expr){e.type,key};
}
