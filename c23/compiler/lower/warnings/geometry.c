// contract/lower/src/warnings/geometry.rs
#include "../lower.h"

#define COMMANDS                                                                                             \
    TEXT("blur captureScreenshot close fastSeek focus hidePopover load navigate openDevTools openFind "      \
         "reload requestFullscreen requestPictureInPicture scrollBy scrollIntoView selectText setRangeText " \
         "setSelectionRange showModal showPicker showPopover stopLoading togglePopover traverseHistory")
static const struct slice GEOMETRY_READS_1[] = {TEXT("frame"), TEXT("rangeFrame"), TEXT("measure"),
                                                TEXT("scrollMetrics"), TEXT("langOf")};
const struct slice_list GEOMETRY_READS = {(void *)GEOMETRY_READS_1, 5, 0};

// A geometry read or command that names an element by its literal id.
struct geometry_use {
    struct slice name, id;
    struct syntax_span at;
};
LIST(geometry_use_list, struct geometry_use);

// Where a use is written and what id it names: a child used twice is inlined twice, and one
// warning for its source is enough.
struct geometry_source {
    uint32_t source_id, line, col;
    struct slice id;
};

static int by_geometry_source(const void *a, const void *b) {
    const struct geometry_source *x = a, *y = b;
    if (x->source_id != y->source_id)
        return x->source_id < y->source_id ? -1 : 1;
    if (x->line != y->line)
        return x->line < y->line ? -1 : 1;
    if (x->col != y->col)
        return x->col < y->col ? -1 : 1;
    return slice_order(&x->id, &y->id);
}
SET(geometry_source_set, struct geometry_source, by_geometry_source);

// Whether `name` is the author's own `fn` or action, not the geometry read or command.
static bool geometry_own(const struct types_checked *checked, struct slice name) {
    EACH (f, checked->file->fns)
        if (slice_equal(f->name, name))
            return true;
    EACH (a, checked->expanded.root.actions)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

static void geometry_note(struct geometry_use_list *uses, struct slice name, struct expr_list args) {
    if (args.count && args.at[0].kind == EXPR_STR) {
        struct geometry_use use = {name, args.at[0].str.text, args.at[0].str.span};
        PUSH(uses, use);
    }
}

static bool geometry_command(void *context, struct slice name, struct expr_list args) {
    if (slice_list_has(slice_split_whitespace(COMMANDS), name))
        geometry_note(context, name, args);
    return false;
}

static void geometry_read(void *context, const struct expr *e) {
    EACH (x, expr_walk(e))
        if ((*x)->kind == EXPR_CALL && slice_list_has(GEOMETRY_READS, (*x)->call.name))
            geometry_note(context, (*x)->call.name, (*x)->call.args);
}

// The text of a template part, or none for a hole.
static struct slice geometry_text(const struct template_part *part) {
    return part && part->kind == TEMPLATE_PART_TEXT ? part->text : (struct slice){};
}

// geometry.rs:35-103
void geometry_unnamed(const struct types_checked *checked, struct lower_error_list *out) {
    const struct ast_component *root = &checked->expanded.root;
    struct geometry_use_list uses = {};
    EACH (action, root->actions) {
        scan_stmts(action->body, geometry_read, &uses);
        inline_any_command(action->body, geometry_command, &uses);
    }
    if (!uses.count)
        return;
    struct geometry_ids view = geometry_ids_of(root->view);
    struct geometry_source_set seen = {};
    EACH (use, uses) {
        struct geometry_source source = {use->at.source_id, use->at.line, use->at.col, use->id};
        if (geometry_ids_has(&view, use->id) || geometry_own(checked, use->name)
            || !geometry_source_set_add(&seen, source))
            continue;
        struct slice rule, so;
        if (slice_is(use->name, "langOf")) {
            rule = TEXT("lower-geometry-id");
            so = TEXT("the read answers the page's language on every host");
        } else if (slice_list_has(GEOMETRY_READS, use->name)) {
            rule = TEXT("lower-geometry-id");
            so = TEXT("the read answers `unavailable` on every host (`none` from `scrollMetrics`), as it "
                      "does before "
                      "the first layout");
        } else {
            rule = TEXT("lower-command-id");
            so = TEXT("the command does nothing, except that Linux and Windows accept a `testId` too");
        }
        struct slice repair;
        if (slice_set_has(view.test_ids, use->id)) {
            repair = format("`testId=\"{}\"` names an element for tests and the agent: give that element "
                            "`id=\"{}\"` as well",
                            use->id, use->id);
        } else {
            struct slice_list candidates = {view.ids.at, view.ids.count, view.ids.count};
            struct slice_option near = spelling_suggestion(use->id, candidates);
            if (near.some)
                repair = format("did you mean `{}(\"{}\")`? Otherwise give the element `id=\"{}\"`",
                                use->name, near.value, use->id);
            else
                repair = format("give the element `id=\"{}\"`", use->id);
        }
        struct lower_error error = {
            rule,
            format("`{}(\"{}\")` names no element: nothing in the view has `id=\"{}\"`, so {}; {}", use->name,
                   use->id, use->id, so, repair),
            use->at,
        };
        PUSH(out, error);
    }
}

// The ids and literal test ids of a view.
// geometry.rs:115-137
struct geometry_ids geometry_ids_of(struct ast_node_list view) {
    struct geometry_ids found = {};
    EACH (node, ast_node_walk(view)) {
        // A `use` answers any id: its content may name one the view cannot show.
        if ((*node)->kind == AST_NODE_USE) {
            struct slice_slice_pair any = {};
            PUSH(&found.computed, any);
        }
        if ((*node)->kind != AST_NODE_ELEMENT)
            continue;
        struct ast_attr_list attrs = (*node)->element.attrs;
        struct slice_option test_id = warnings_literal(attrs, TEXT("testId"));
        if (test_id.some)
            slice_set_add(&found.test_ids, test_id.value);
        struct slice_option id = warnings_literal(attrs, TEXT("id"));
        if (id.some) {
            slice_set_add(&found.ids, id.value);
            continue;
        }
        EACH (attr, attrs) {
            if (!slice_is(attr->name, "id"))
                continue;
            struct slice_slice_pair text = {};
            if (attr->value.kind == EXPR_TEMPLATE) {
                text.first = geometry_text(FIRST(attr->value.template.parts));
                text.second = geometry_text(LAST(attr->value.template.parts));
            }
            PUSH(&found.computed, text);
            break;
        }
    }
    return found;
}

// Whether an element has this id, or may have it.
// geometry.rs:140-144
bool geometry_ids_has(const struct geometry_ids *self, struct slice id) {
    if (slice_set_has(self->ids, id))
        return true;
    EACH (pair, self->computed)
        if (slice_starts(id, pair->first) && slice_ends(id, pair->second))
            return true;
    return false;
}
