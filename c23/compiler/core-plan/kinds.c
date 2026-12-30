// engine/core-plan/src/kinds.rs
#include "core-plan.h"

struct kinds_words {
    struct slice_list *kinds;
};

// kinds.rs:20-23
bool kinds_open(struct slice key) {
    EACH (entry, slice_split(KINDS_OPEN, TEXT(" "))) {
        if (slice_equal(*entry, key))
            return true;
        if (slice_ends(*entry, TEXT(".")) && slice_starts(key, *entry))
            return true;
    }
    return false;
}

// kinds.rs:31-33
static void kinds_word(void *context, struct slice word) {
    struct kinds_words *words = context;
    PUSH(words->kinds, format("prop.type.{}", slice_ascii_lower(word)));
}

// kinds.rs:51-53
static bool kinds_any_node(void *context, const struct nodes_row *node) {
    (void)context;
    (void)node;
    return true;
}

// kinds.rs:27-64
struct slice_list kinds(const struct plan *plan, struct slice_size_map used) {
    struct slice_list result = {};
    EACH (e, used) {
        if (!kinds_open(e->key))
            PUSH(&result, e->key);
    }
    EACH (binding, plan->bindings) {
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_TYPE)) {
            struct kinds_words words = {&result};
            bool closed = code_closed_words(plan, *binding, kinds_word, &words);
            // A value that only a run can tell needs the code of every type.
            if (!closed)
                PUSH(&result, TEXT("prop.type.*"));
        }
    }
    EACH (node, plan->nodes) {
        struct layout_kind_option kind = sites_form_control(plan, node);
        if (kind.some && kind.value == LAYOUT_KIND_SWITCH)
            PUSH(&result, TEXT("control.switch"));
        else if (kind.some && kind.value == LAYOUT_KIND_STEPPER)
            PUSH(&result, TEXT("control.stepper"));
        struct slice_option tag = sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG);
        if (tag.some && slice_in(tag.value, "dialog", "label", "textarea"))
            PUSH(&result, format("prop.semanticTag.{}", tag.value));
    }
    if (runs_any_run(plan, kinds_any_node, nullptr))
        PUSH(&result, TEXT("layout.run"));
    // The selection of native sources asks these two questions as well.
    if (runs_pads_runs(plan))
        PUSH(&result, TEXT("layout.run-padding"));
    if (runs_inline_pills(plan))
        PUSH(&result, TEXT("layout.run-pill"));
    SORT(&result, slice_order);
    DEDUP(&result, slice_order);
    return result;
}

// kinds.rs:68-74
void kinds_refuse_others(const struct plan *plan, struct slice own, struct vm_admission *admission) {
    struct slice_list names = kinds(plan, admission->used);
    EACH (kind, names) {
        bool listed = false;
        EACH (name, slice_split(own, TEXT(" ")))
            listed |= slice_equal(*name, *kind);
        if (!listed) {
            bool fresh;
            size_t *count = slice_size_map_entry(&admission->missing, *kind, &fresh);
            if (fresh)
                *count = 1;
        }
    }
}
