// A projected label group keeps one row's scratch space. Ordinary
// native lists use a single root instead. Only opt in for a group of
// labels under a column, never for a card with its own controls.
static bool fragment_rows[MAX_NODES], has_fragments;
static bool label_body(int level) {
    Position start=position();
    bool labels=true;
    for (;indent>=level;skip_line()) {
        if (take("text") || take("for") || take("match") || take("some") ||
            take("none") || take("if") || take("else")) continue;
        labels=false;
        break;
    }
    restore(start);
    return labels;
}

// Sorted Web resources must retain every key. Nested text groups need
// a row template so the inner list bounds don't multiply the static tree.
static bool project_column(int parent,int child,Type element,Shape *s,bool *fragments) {
    if (!(web_target || native_model_target) || in_repeat || parent<0 || parent+1!=count ||
        nodes[parent].kind!=EX_COLUMN || s->rows || s->period) return false;
    bool nested=false;
    for (int j=0;j<s->count;++j)
        if ((s->types[j]&ARRAY) || s->types[j]==MATRIX || s->types[j]==TEXT_ROWS)
            nested=true;
    Position first=position();
    bool labels=modern && nested && !nodes[parent].list_rows && take("text");
    restore(first);
    if (native_model_target && labels) labels=label_body(child);
    bool sorted=web_target && ordered_type[element];
    if (!sorted && !labels) return false;
    for (int j=0;j<resource_count;++j) {
        ResourceDecl *r=&resources[j];
        if (r->completion || r->family || r->source->result!=(Type)(element|ARRAY)) continue;
        if (sorted) ordered_projection=true;
        *fragments=labels;
        return true;
    }
    return false;
}

static void mark_fragments(int parent,int start) {
    int stop=start, skip=0;
    for (int i=start;i<count;++i) {
        Node *n=&nodes[i];
        if (n->kind!=EX_TEXT || n->parent!=parent || n->call || n->mask || n->mount || n->submit)
            fail("expected noninteractive text inside a projected column");
        // The compiler retains instructions for the first iteration.
        // The remaining indices reserve storage for its runtime copies.
        if (repeats[i].rows) {
            stop=i+repeats[i].size;
            skip=(repeats[i].rows-1)*repeats[i].size;
        }
        if (i+1==stop) i+=skip;
    }
    has_fragments=fragment_rows[parent]=true;
}

static void emit_fragments(void) {
    if (!has_fragments) return;
    printf("static const unsigned char text_fragments[%d]={",count);
    for (int i=0;i<count;++i) if (fragment_rows[i]) printf("[%d]=1,",i);
    puts("};");
}
