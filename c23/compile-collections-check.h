// Lowering checks for virtual lists, after view expansion supplies row keys.
// Computed bounds are measured at run time. An omitted height is different
// from an explicit zero-height viewport.
static bool collection_height(const char *value, bool maximum) {
    char text[CAP];
    if (!value) return false;
    if (!decoded_bytes(value,text)) return true;
    return !eq(text,"auto") && (maximum || !eq(text,"none")) &&
           !eq(text,"min-content") && !eq(text,"max-content") && !eq(text,"fit-content");
}

static bool collection_basis(const char *text) {
    char *end;
    double length=strtod(text,&end);
    if (end!=text && length==0 && eq(end,"%")) return false;
    return !eq(text,"auto") && !eq(text,"content") && !eq(text,"min-content") &&
           !eq(text,"max-content") && !eq(text,"fit-content");
}

// contract/syntax/src/flex.rs. A shorthand resets both longhands.
// A positive grow or a definite basis (including 0px, excluding 0%) bounds.
static void collection_flex(char *text, bool *grows, bool *basis) {
    *basis=false;
    *grows=!eq(text,"none") && !eq(text,"initial") && !eq(text,"unset");
    if (!*grows || eq(text,"auto")) return;
    int factors=0;
    while (*text) {
        text+=strspn(text," \t");
        if (!*text) break;
        char *tail=text+strcspn(text," \t");
        if (*tail) *tail++=0;
        char *end;
        double factor=strtod(text,&end);
        if (!*end && factors<2) {
            if (!factors) *grows=factor>0;
            ++factors;
        } else *basis=collection_basis(text);
        text=tail;
    }
}

// Integral flex shorthands live outside the style array. Preserve their
// source position relative to flex-grow and flex-basis, including zero.
typedef struct {
    int position;
    bool grow, decimal;
} NumericFlex;
static NumericFlex numeric_flex[MAX_NODES];

static void remember_numeric_flex(const Node *n) {
    numeric_flex[n-nodes]=(NumericFlex){n->style_count+1,strtod(p,NULL)>0,
                                         p[strspn(p,"0123456789")]=='.'};
}

static bool collection_bound(const Node *n) {
    const char *height=style_value(n,"height");
    if (n->height || n->full_height || (n->declared_height && !height) ||
        collection_height(height,false) || collection_height(style_value(n,"max-height"),true)) return true;
    bool grows=n->flex>0, basis=false;
    NumericFlex flex=numeric_flex[n-nodes];
    for (int j=0;j<=n->style_count;++j) {
        if (flex.position==j+1) {
            grows=flex.grow;
            basis=false;
            if (flex.decimal) continue;
        }
        if (j==n->style_count) break;
        const char *key=n->styles[j].key;
        const char *value=n->styles[j].value;
        char text[CAP];
        if (eq(key,"flex")) {
            if (!decoded_bytes(value,text)) grows=basis=true;
            else collection_flex(text,&grows,&basis);
        } else if (eq(key,"flex-grow")) {
            // style_number writes numeric literals as quoted decimal text.
            grows=(*value=='"' && digit(value[1])) ? strtod(value+1,NULL)>0 :
                  !decoded_bytes(value,text) || strtod(text,NULL)>0;
        } else if (eq(key,"flex-basis")) {
            basis=!decoded_bytes(value,text) || collection_basis(text);
        }
    }
    return grows || basis;
}

static bool reorder_tiles(const Node *list, const Node *tile) {
    if (!list->dom_id || eq(list->dom_id,"\"\"") || !tile ||
        tile->width<=0 || tile->height<=0 || tile->absolute ||
        (tile->tag && eq(tile->tag,"dialog"))) return false;
    const char *display=style_value(list,"display"), *axis=style_value(list,"flex-direction");
    return (style_literal(display,"grid") && style_value(list,"grid-template-columns")) ||
           (style_literal(display,"flex") && style_literal(style_value(list,"flex-wrap"),"wrap") &&
            (!axis || style_literal(axis,"row")));
}

// A grouped list moves the rows of one section with a 44-point grip.
// Host capability belongs to --check. The experimental emitter can still
// retain the authored layout on the other platforms.
static bool reorder_section(int index) {
    const Node *list=&nodes[index];
    const char *style=style_value(list,"listStyle");
    if (check_only && !web_target && !eq(target,"ios")) return false;
    if (!style_literal(style,"grouped") && !style_literal(style,"inset-grouped")) return false;
    if (!list->dom_id || list->height<44) return false;
    for (int i=index+1;i<count;++i) {
        const Node *row=&nodes[i];
        if (!row->row_key || row->parent<=index || nodes[row->parent].parent!=index ||
            !swipe_tag(&nodes[row->parent],"section")) continue;
        if (row->kind!=EX_ROW || row->height<44 || row->row_key_type!=STRING || i+1>=count)
            return false;
        const Node *grip=&nodes[i+1];
        const char *id=style_value(grip,"reorderFor");
        return grip->parent==i && swipe_tag(grip,"box") && grip->width==44 && grip->height==44 &&
               id && eq(id,list->dom_id) && style_literal(style_value(grip,"touch-action"),"none");
    }
    return false;
}

static void check_collections(void) {
    for (int i=0;i<count;++i) {
        const Node *list=&nodes[i];
        if (!list->tag || !eq(list->tag,"list")) continue;
        if (list->drop) {
            const Node *row=NULL;
            for (int j=i+1;j<count;++j)
                if (nodes[j].parent==i && nodes[j].row_key) { row=&nodes[j]; break; }
            if (!list->virtualized && !reorder_section(i) &&
                (!reorder_tiles(list,row) || (check_only && !web_target && !eq(target,"android")))) {
                line=list->source_line;
                fail("[lower-reorder-collection] reorderdrop needs a virtual list or wrapping tiles");
            }
            if (row && !string_type(row->row_key_type)) {
                line=row->source_line;
                fail("[lower-reorder-key] reorderdrop needs string row keys");
            }
        }
        if (list->virtualized && !style_literal(style_value(list,"display"),"flex") &&
            !collection_bound(list)) {
            line=list->source_line;
            fail("[lower-collection-unbounded] virtualized list needs a height, max-height or flex bound");
        }
    }
}
