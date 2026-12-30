// engine/core-plan/src/queries.rs
#include "core-plan.h"

static bool queries_may_be(const struct plan *plan, struct bindings_row b,
                           bool (*test)(void *context, struct slice), void *context);

// A test of one text, and whether a text of a scan passed it.
struct word_test {
    bool (*test)(void *context, struct slice);
    void *context;
    bool found;
};

static void queries_visit_word(void *context, struct slice word) {
    struct word_test *scan = context;
    scan->found |= scan->test(scan->context, word);
}

// The text is the one that `context` points to.
static bool queries_text_is(void *context, struct slice text) {
    const struct slice *wanted = context;
    return slice_equal(text, *wanted);
}

static bool queries_text_is_search(void *context, struct slice text) {
    (void)context;
    return slice_is_ignore_case(text, "search");
}

static bool queries_text_is_show_modal(void *context, struct slice text) {
    (void)context;
    return slice_is_ignore_case(text, "show-modal");
}

static bool queries_node_has_prop(const struct plan *plan, const struct nodes_row *node,
                                  enum generated_prop_id prop) {
    struct bindings_row_list bindings = sites_node_bindings(plan, node);
    EACH (b, bindings)
        if (bindings_row_is_prop(*b, prop))
            return true;
    return false;
}

// Whether a binding of `node` is `prop` and its text can pass `test`.
static bool queries_node_has_text(const struct plan *plan, const struct nodes_row *node,
                                  enum generated_prop_id prop, bool (*test)(void *context, struct slice),
                                  void *context) {
    struct bindings_row_list bindings = sites_node_bindings(plan, node);
    EACH (b, bindings)
        if (bindings_row_is_prop(*b, prop) && queries_may_be(plan, *b, test, context))
            return true;
    return false;
}

// Whether `id` names a `NavigationBack` binding whose text can be `id`.
static bool queries_back_name(void *context, struct slice id) {
    const struct plan *plan = context;
    if (!id.length)
        return false;
    EACH (b, plan->bindings)
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_NAVIGATION_BACK)
            && queries_may_be(plan, *b, queries_text_is, &id))
            return true;
    return false;
}

static bool queries_dialog_command_name(struct slice name) {
    return slice_in(name, "showModal", "showPopover", "hidePopover", "close");
}

static bool queries_dialog_command(void *context, struct slice name, uint64_t argc) {
    (void)context;
    return queries_dialog_command_name(name) && (!slice_is(name, "close") || argc != 0);
}

static bool queries_scrolls_into_view(void *context, struct slice name, uint64_t argc) {
    (void)context;
    return slice_is(name, "scrollIntoView") && argc == 7;
}

struct command_scan {
    const struct plan *plan;
    bool (*pred)(void *context, struct slice, uint64_t);
    void *context;
};

static bool queries_command_instruction(void *context, struct bytecode_instruction ins) {
    struct command_scan *scan = context;
    return ins.op == OPCODE_COMMAND
           && scan->pred(scan->context, plan_str(scan->plan, (struct str_id){(uint32_t)ins.args.at[0]}),
                         ins.args.at[1]);
}

// An app source is one that no fetch, no module and no host answers.
static bool queries_app_source_named(const struct plan *plan, struct slice name) {
    return !plan_fetch_named(plan, name) && !plan_module_named(plan, name)
           && !sources_host_owned_source(name);
}

// queries.rs:8-12
bool queries_any_command(const struct plan *plan, bool (*pred)(void *context, struct slice, uint64_t),
                         void *context) {
    struct command_scan scan = {plan, pred, context};
    return code_any_instruction(plan, queries_command_instruction, &scan);
}

// queries.rs:101-106
bool queries_paste_html_required(const struct plan *plan) {
    EACH (t, plan->types) {
        if (!slice_is(plan_str(plan, t->name), "ClipboardEvent"))
            continue;
        for (uint32_t i = 0; i < t->fields.len; i++)
            if (slice_is(plan_str(plan, plan_field(plan, t->fields.start + i)->name), "html"))
                return true;
    }
    return false;
}

// queries.rs:124-147
bool queries_needs_dialogs(const struct plan *plan) {
    EACH (b, plan->bindings) {
        if (b->kind != BINDING_KIND_PROP)
            continue;
        if (b->id == GENERATED_PROP_ID_COMMANDFOR || b->id == GENERATED_PROP_ID_POPOVER
            || b->id == GENERATED_PROP_ID_POPOVERTARGET || b->id == GENERATED_PROP_ID_CONTEXT_POPOVER)
            return true;
        struct slice word;
        if (b->id == GENERATED_PROP_ID_ACCESSIBILITY_ROLE)
            word = TEXT("alertdialog");
        else if (b->id == GENERATED_PROP_ID_SEMANTIC_TAG)
            word = TEXT("dialog");
        else
            continue;
        struct word_test scan = {queries_text_is, &word, false};
        bool closed = code_closed_words(plan, *b, queries_visit_word, &scan);
        if (scan.found || !closed)
            return true;
    }
    return false;
}

// queries.rs:150-160
bool queries_route_sheets(const struct plan *plan) {
    EACH (r, plan->routes) {
        if (r->presentation == ROUTE_PRESENTATION_SHEET
            || r->presentation == ROUTE_PRESENTATION_MODAL_ON_COMPACT)
            return true;
    }
    if (!plan->router.some)
        return false;
    EACH (b, plan->bindings) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_NAVIGATION_PRESENTATION))
            continue;
        struct slice modal = TEXT("modal");
        struct word_test scan = {queries_text_is, &modal, false};
        bool closed = code_closed_words(plan, *b, queries_visit_word, &scan);
        if (!closed || scan.found)
            return true;
    }
    return false;
}

// queries.rs:178-180
bool queries_dialog_commands_required(const struct plan *plan) {
    return queries_modal_back_required(plan) || queries_direct_dialog_commands_required(plan);
}

// queries.rs:183-199
bool queries_direct_dialog_commands_required(const struct plan *plan) {
#if EXACT_INVOKERS
    if (plan->regions.count) {
        struct u32_nodes_row_pair_list listeners = native_tables_listeners(plan, EVENT_KIND_PRESS);
        EACH (pair, listeners) {
            if (queries_node_has_prop(plan, &pair->second, GENERATED_PROP_ID_POPOVERTARGET)
                || queries_node_has_prop(plan, &pair->second, GENERATED_PROP_ID_COMMANDFOR))
                return true;
        }
    }
#endif
    bool listed = false;
    EACH (name, plan->strings) {
        if (queries_dialog_command_name(*name)) {
            listed = true;
            break;
        }
    }
    return listed && queries_any_command(plan, queries_dialog_command, nullptr);
}

// queries.rs:208-213
bool queries_closes_bound_dialog(const struct plan *plan, const struct handlers_row *handler) {
    return handler->event == EVENT_KIND_CLOSE
           && slice_contains(plan_str(plan, plan_action(plan, handler->action)->name),
                             TEXT("@__dialog_close_"));
}

// queries.rs:216-222
// Whether the text of a binding can pass `test`. A computed text can.
static bool queries_may_be(const struct plan *plan, struct bindings_row b,
                           bool (*test)(void *context, struct slice), void *context) {
    struct slice_option direct = bindings_row_direct_text(b, plan);
    if (direct.some)
        return test(context, direct.value);
    struct word_test scan = {test, context, false};
    bool closed = code_closed_string_words(plan, b, queries_visit_word, &scan);
    return !closed || scan.found;
}

// queries.rs:225-235
bool queries_names_search(const struct plan *plan, struct slice id) {
    EACH (node, plan->nodes) {
        if (node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT
            && queries_node_has_text(plan, node, GENERATED_PROP_ID_TYPE, queries_text_is_search, nullptr)
            && queries_node_has_text(plan, node, GENERATED_PROP_ID_ID, queries_text_is, &id))
            return true;
    }
    return false;
}

// queries.rs:238-260
bool queries_modal_back_required(const struct plan *plan) {
#if !EXACT_INVOKERS
    return false;
#endif
    if (!queries_back_guards_required(plan))
        return false;
    EACH (node, plan->nodes) {
        if (!queries_node_has_prop(plan, node, GENERATED_PROP_ID_COMMANDFOR))
            continue;
        if (sites_press_handler(plan, node))
            continue;
        if (!queries_node_has_text(plan, node, GENERATED_PROP_ID_COMMAND, queries_text_is_show_modal,
                                   nullptr))
            continue;
        if (queries_node_has_text(plan, node, GENERATED_PROP_ID_ID, queries_back_name, (void *)plan))
            return true;
    }
    return false;
}

// queries.rs:263-267
bool queries_shares_stream(const struct plan *plan, const struct modules_row *module) {
    return module->live && slice_starts(plan_str(plan, module->package), TEXT("local/"))
           && slice_contains(plan_str(plan, module->substitute),
                             TEXT("\"stream\":{\"kind\":\"latest-value\""));
}

// queries.rs:289-291
bool queries_list_seek_required(const struct plan *plan) {
    return queries_any_command(plan, queries_scrolls_into_view, nullptr);
}

// queries.rs:294-300
bool queries_back_guards_required(const struct plan *plan) {
    if (!plan->router.some)
        return false;
    EACH (b, plan->bindings) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_NAVIGATION_BACK))
            continue;
        struct slice_option literal = native_tables_literal_string(plan, b->expr);
        if (!literal.some || literal.value.length)
            return true;
    }
    return false;
}

// queries.rs:304-310
struct slice_list queries_app_source_names(const struct plan *plan) {
    struct slice_list names = {};
    EACH (s, plan->sources) {
        struct slice name = plan_str(plan, s->name);
        if (queries_app_source_named(plan, name))
            PUSH(&names, name);
    }
    return names;
}

// queries.rs:334-336
bool queries_has_app_sources(const struct plan *plan) {
    EACH (s, plan->sources) {
        if (queries_app_source_named(plan, plan_str(plan, s->name)))
            return true;
    }
    return false;
}
