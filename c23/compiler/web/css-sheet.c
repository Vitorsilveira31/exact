// web/src/css_sheet.rs. Class names are shared across a publication, but each
// document includes only rules that save space in that document.
#include "css-sheet.h"
#include "development.h"
#include "route-split.h"
#include "sdui.h"

struct css_entry {
    struct slice css, name;
    uint32_t uses, docs, last_doc, rank;
    uint32_t local_uses;
    bool selected;
};
LIST(css_entries, struct css_entry);
LIST(css_candidates, struct css_entry *);

struct css_attr {
    uint32_t start, end, id;
    bool prefix;
};
LIST(css_attrs, struct css_attr);

struct css_doc {
    struct slice file;
    struct css_attrs attrs;
    uint32_t rules, markup;
};
LIST(css_docs, struct css_doc);

struct web_css_sheet {
    struct css_entries entries;
    struct css_docs docs;
    struct slice_u32_map index;
};

void web_css_begin(struct web_projection *context) {
    const struct plan *plan = context->plan;
    // Detached templates can mount in a document without the original sheet.
    if (web_development(context) || context->regions || context->separate.count
        || web_split_selected(plan) || web_custom_properties(plan))
        return;
    EACH (binding, plan->bindings)
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_LIST_STYLE))
            return;
    context->sheet = NEW(struct web_css_sheet);
}

void web_css_page(struct web_css_sheet *sheet, struct slice file) {
    if (sheet)
        PUSH(&sheet->docs, {.file = file});
}

static struct css_doc *current(struct web_css_sheet *sheet) {
    return &sheet->docs.at[sheet->docs.count - 1];
}

bool web_css_share(const struct web_projection *context, const struct nodes_row *node) {
    if (!context->sheet || context->page.height_drags || context->page.covered)
        return false;
    const struct plan *plan = context->plan;
    EACH (binding, sites_node_bindings(plan, node)) {
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_NAVIGATION_KEY))
            return false;
        if (plan->theme.count && (bindings_row_is_style(*binding, GENERATED_STYLE_ID_MODE)
                                  || bindings_row_is_style(*binding, GENERATED_STYLE_ID_COLOR_SCHEME)))
            return false;
        if (!binding->written && bindings_row_is_style(*binding, GENERATED_STYLE_ID_TEXT_COLOR)
            && !unsettled_is_literal(plan, plan_code(plan, binding->expr)))
            return false;
    }
    return true;
}

// Record byte ranges in the emitted markup, never interpret user content as a placeholder.
void web_css_attribute(struct web_projection *context, struct slice css, struct slice live, bool share) {
    struct builder *out = &context->page.markup;
    uint32_t start = out->length;
    put(out, TEXT(" style=\""));
    web_escape(out, css);
    uint32_t end = out->length;
    web_escape(out, live);
    put_byte(out, '"');
    if (!share || !css.length || slice_contains(css, TEXT("revert-layer")))
        return;
    struct web_css_sheet *sheet = context->sheet;
    if (!context->depth && context->page.ground_script.length)
        return;
    const uint32_t *found = slice_u32_map_get(sheet->index, css);
    uint32_t id = found ? *found : sheet->entries.count;
    if (!found) {
        slice_u32_map_put(&sheet->index, css, id);
        PUSH(&sheet->entries, {.css = css});
    }
    struct css_entry *entry = &sheet->entries.at[id];
    entry->uses++;
    if (entry->last_doc != sheet->docs.count) {
        entry->last_doc = sheet->docs.count;
        entry->docs++;
    }
    PUSH(&current(sheet)->attrs, {start, live.length ? end : out->length, id, live.length != 0});
}

// A select can insert its winning option after the option rows have been printed.
void web_css_insert(struct web_css_sheet *sheet, uint32_t offset, uint32_t length) {
    if (!sheet)
        return;
    EACH_BACK (attr, current(sheet)->attrs) {
        if (attr->start < offset)
            break;
        attr->start += length;
        attr->end += length;
    }
}

void web_css_offsets(struct web_css_sheet *sheet, uint32_t rules, uint32_t markup) {
    if (sheet) {
        current(sheet)->rules = rules;
        current(sheet)->markup = markup;
    }
}

static uint64_t saving(const struct css_entry *entry) {
    return (uint64_t)(entry->uses - entry->docs) * entry->css.length;
}

static int by_saving(const void *left, const void *right) {
    const struct css_entry *a = *(struct css_entry *const *)left;
    const struct css_entry *b = *(struct css_entry *const *)right;
    uint64_t x = saving(a), y = saving(b);
    return x == y ? slice_compare(a->css, b->css) : (x < y ? 1 : -1);
}

static int by_rank(const void *left, const void *right) {
    uint32_t a = (*(struct css_entry *const *)left)->rank;
    uint32_t b = (*(struct css_entry *const *)right)->rank;
    return (a > b) - (a < b);
}

static struct slice class_name(uint32_t rank) {
    char name[8];
    uint32_t i = sizeof name;
    do {
        name[--i] = "0123456789abcdefghijklmnopqrstuvwxyz"[rank % 36];
        rank /= 36;
    } while (rank);
    name[--i] = 'e';
    return slice_copy((struct slice){name + i, sizeof name - i});
}

static uint64_t net(const struct css_entry *entry, struct slice name, uint32_t uses, uint32_t docs) {
    // Each use replaces style="" with class="". Each document needs one .name{...} rule.
    uint64_t saved = (uint64_t)(uses - docs) * entry->css.length;
    uint64_t cost = (uint64_t)docs * (4 + name.length) + (uint64_t)uses * name.length;
    return saved > cost ? saved - cost : 0;
}

static void assign_names(struct web_css_sheet *sheet) {
    struct css_candidates candidates = {};
    EACH (entry, sheet->entries)
        if (entry->uses > entry->docs)
            PUSH(&candidates, entry);
    SORT(&candidates, by_saving);
    uint32_t rank = 0;
    EACH (item, candidates) {
        struct css_entry *entry = *item;
        struct slice name = class_name(rank);
        if (net(entry, name, entry->uses, entry->docs)) {
            entry->name = name;
            entry->rank = rank++;
        }
    }
}

static struct slice install(struct web_css_sheet *sheet, const struct css_doc *doc, struct slice html) {
    struct css_candidates candidates = {};
    EACH (attr, doc->attrs) {
        struct css_entry *entry = &sheet->entries.at[attr->id];
        if (entry->name.length && !entry->local_uses++)
            PUSH(&candidates, entry);
    }
    uint64_t saved = 0;
    uint32_t accepted = 0;
    EACH (item, candidates) {
        struct css_entry *entry = *item;
        uint64_t bytes = net(entry, entry->name, entry->local_uses, 1);
        entry->local_uses = 0;
        entry->selected = bytes > 32;
        if (entry->selected) {
            saved += bytes;
            candidates.at[accepted++] = entry;
        }
    }
    // Brotli can copy a short repeated attribute more cheaply than a single new selector.
    if (!accepted || (accepted == 1 && saved < 128 && !slice_contains(html, TEXT("<script"))))
        return html;
    candidates.count = accepted;
    SORT(&candidates, by_rank);
    struct builder out = {};
    put(&out, slice_to(html, doc->rules));
    EACH (item, candidates) {
        struct css_entry *entry = *item;
        struct slice body = slice_replace(entry->css, TEXT("<"), TEXT("\\3c "));
        put_format(&out, ".{}{{{}}}", entry->name, body);
    }
    uint32_t pos = doc->rules;
    EACH (attr, doc->attrs) {
        const struct css_entry *entry = &sheet->entries.at[attr->id];
        if (!entry->selected)
            continue;
        put(&out, slice_range(html, pos, doc->markup + attr->start));
        web_attribute(&out, TEXT("class"), entry->name);
        if (attr->prefix)
            put(&out, TEXT(" style=\""));
        pos = doc->markup + attr->end;
    }
    put(&out, slice_from(html, pos));
    return built(&out);
}

void web_css_finish(struct web_projection *context) {
    struct web_css_sheet *sheet = context->sheet;
    if (!sheet)
        return;
    assign_names(sheet);
    EACH (doc, sheet->docs) {
        const struct slice *html = slice_slice_map_get(context->assets.files, doc->file);
        if (html && doc->attrs.count)
            slice_slice_map_put(&context->assets.files, doc->file, install(sheet, doc, *html));
    }
}
