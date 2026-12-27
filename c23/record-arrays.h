// Each concat expression owns its links. The records may borrow fields
// until the end of the current action or render.
typedef struct {
    Json root, rows[JSON_VALUES];
} ArrayJoin;
[[maybe_unused]] static const Json *join_rows(ArrayJoin *out, const Json *a, const Json *b) {
    int n = 0;
    for (int i = 0; i < 2; ++i) {
        const Json *list = i ? b : a;
        for (const Json *v = list ? list->first : NULL; v; v = v->next) {
            if (n == JSON_VALUES) {
                overflow = 1;
                return NULL;
            }
            out->rows[n] = *v;
            out->rows[n].next = NULL;
            if (n) out->rows[n - 1].next = &out->rows[n];
            ++n;
        }
    }
    out->root = (Json){.kind=J_ARRAY, .count=n, .first=n ? out->rows : NULL};
    return &out->root;
}
// A later page can reuse its source document. Own both the nested values
// and their strings, preserving the previous snapshot until commit succeeds.
[[maybe_unused]] static const Json *save_rows(Document storage[2], const Json *current, const Json *list) {
    if (!list) return NULL;
    Document *dest = &storage[current == storage[0].values];
    JsonWriter w = {.out=dest->bytes, .cap=JSON_BYTES};
    json_encode(&w,list,0);
    if (overflow) return NULL;
    const Json *value = json_read(dest,dest->bytes,w.n);
    if (!value) overflow=1;
    return value;
}
