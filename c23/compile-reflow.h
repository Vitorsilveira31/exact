// Geometry is computed from the call inputs. Size only the record lists
// projected by this query, including the inner list of each masonry column.
static const struct {
    const char *name;
    int count;
    Type params[4];
} reflow_queries[] = {
    {"balls", 3, {NUMBER, NUMBER, NUMBER}},
    {"dragon", 4, {NUMBER, NUMBER, NUMBER, NUMBER}},
    {"masonry", 2, {NUMBER, NUMBER}},
    {"wall", 4, {NUMBER, NUMBER, NUMBER, NUMBER}},
    {"magazine", 1, {NUMBER}},
    {"spread", 2, {NUMBER, NUMBER}},
    {"ascii", 3, {NUMBER, BOOL, NUMBER}},
};

static int reflow_source(const char *id) {
    for (size_t i = 0; i < sizeof reflow_queries / sizeof *reflow_queries; ++i)
        if (eq(id, reflow_queries[i].name)) return (int)i;
    return -1;
}

static void reflow_rows(Type type, int rows) {
    Shape *record = &shapes[type - RECORD];
    if (record->rows < rows) record->rows = rows;
}

static bool reflow_shape(const char *id, Type result) {
    if (eq(id, "balls")) {
        Type ball = provider_row(result, "balls", 2, 5);
        if (!RETURNS_FIELDS(result, {"text", STRING}, {"balls", ARRAY | ball}) ||
            !RETURNS_FIELDS(ball, {"id", STRING}, {"x", NUMBER}, {"y", NUMBER}, {"r", NUMBER},
                            {"color", STRING})) return false;
        reflow_rows(ball, 3);
    } else if (eq(id, "dragon")) {
        return RETURNS_FIELDS(result, {"text", STRING}, {"x", NUMBER}, {"y", NUMBER}, {"w", NUMBER},
                              {"h", NUMBER}, {"outline", STRING}, {"clip", STRING}, {"belly", STRING},
                              {"eyeX", NUMBER}, {"eyeY", NUMBER}, {"eyeR", NUMBER});
    } else if (eq(id, "masonry")) {
        Type column = provider_row(result, "columns", 4, 2);
        Type card = provider_row(column, "cards", 2, 7);
        if (!RETURNS_FIELDS(result, {"cols", NUMBER}, {"colWidth", NUMBER}, {"tallest", NUMBER},
                            {"columns", ARRAY | column}) ||
            !RETURNS_FIELDS(column, {"id", STRING}, {"cards", ARRAY | card}) ||
            !RETURNS_FIELDS(card, {"id", STRING}, {"index", NUMBER}, {"title", STRING},
                            {"body", STRING}, {"titleLines", NUMBER}, {"bodyLines", NUMBER},
                            {"height", NUMBER})) return false;
        reflow_rows(column, 4);
        reflow_rows(card, 36);
    } else if (eq(id, "wall")) {
        Type card = provider_row(result, "cards", 6, 8);
        if (!RETURNS_FIELDS(result, {"cols", NUMBER}, {"colWidth", NUMBER}, {"total", NUMBER},
                            {"count", NUMBER}, {"visible", NUMBER}, {"cards", ARRAY | card}) ||
            !RETURNS_FIELDS(card, {"id", STRING}, {"index", NUMBER}, {"x", NUMBER}, {"y", NUMBER},
                            {"h", NUMBER}, {"title", STRING}, {"body", STRING}, {"lines", NUMBER})) return false;
        reflow_rows(card, 80);
    } else if (eq(id, "magazine")) {
        Type chunk = provider_row(result, "columns", 5, 3);
        if (!RETURNS_FIELDS(result, {"cols", NUMBER}, {"colWidth", NUMBER}, {"colHeight", NUMBER},
                            {"columns", ARRAY | chunk}, {"leftover", NUMBER}) ||
            !RETURNS_FIELDS(chunk, {"id", STRING}, {"text", STRING}, {"lines", NUMBER})) return false;
        reflow_rows(chunk, 5);
    } else if (eq(id, "spread")) {
        Type column = provider_row(result, "columns", 24, 3);
        if (!RETURNS_FIELDS(result, {"cols", NUMBER}, {"colWidth", NUMBER}, {"height", NUMBER},
                            {"columns", ARRAY | column}, {"capW", NUMBER}, {"capH", NUMBER},
                            {"capShape", STRING}, {"capMargin", NUMBER}, {"quoteX", NUMBER},
                            {"quoteY", NUMBER}, {"quoteW", NUMBER}, {"quoteH", NUMBER},
                            {"quoteShape", STRING}, {"quoteMargin", NUMBER}, {"discX", NUMBER},
                            {"discY", NUMBER}, {"discW", NUMBER}, {"discShape", STRING},
                            {"discMargin", NUMBER}, {"leftover", NUMBER}, {"quoteText", STRING},
                            {"quoteSize", NUMBER}, {"quoteLineHeight", NUMBER}, {"quotePadding", NUMBER}) ||
            !RETURNS_FIELDS(column, {"id", STRING}, {"text", STRING}, {"x", NUMBER})) return false;
        reflow_rows(column, 3);
    } else if (eq(id, "ascii")) {
        Type row = provider_row(result, "rows", 3, 2);
        if (!RETURNS_FIELDS(result, {"width", NUMBER}, {"height", NUMBER}, {"rows", ARRAY | row}) ||
            !RETURNS_FIELDS(row, {"id", STRING}, {"text", STRING})) return false;
        reflow_rows(row, 32);
    } else return false;
    return true;
}

static Type reflow_provider(int scene, int index) {
    const char *id = reflow_queries[scene].name;
    WorkerRead read = worker_read_decl(id, NULL);
    Type result = read.call.result;
    if (!provider_arguments(&read, reflow_queries[scene].count, reflow_queries[scene].params) ||
        !reflow_shape(id, result)) {
        emit_worker_read(index, &read);
        return result;
    }
    char *args = "";
    for (int j = 0; j < read.call.count; ++j)
        args = format("%s%s%s", args, j ? "," : "", read.args[j].code);
    reflow_used = true;
    provider_reads[index] = format("reflow_%s(%s)", id, args);
    return result;
}
