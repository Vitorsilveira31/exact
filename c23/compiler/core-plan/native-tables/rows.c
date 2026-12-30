// engine/core-plan/src/native_tables/rows.rs
#include "../core-plan.h"

#if EXACT_NATIVE
static bool declared_targets_has_target(const struct declared_targets *self, const struct plan *plan,
                                        struct slice target);
static bool rows_closedby_value(struct slice value, uint32_t *out, struct slice *error);
static bool rows_part_value(struct slice value, uint32_t *out, struct slice *error);
static bool rows_ignores_capitalization(struct slice ty);

// A check of the text that one property takes; `context` is unused by the checks here.
typedef bool (*rows_text_check)(void *context, struct slice text);

static bool rows_valid_never(void *context, struct slice text) {
    (void)context;
    (void)text;
    return false;
}

static bool rows_valid_always(void *context, struct slice text) {
    (void)context;
    (void)text;
    return true;
}

static bool rows_valid_viewport_cover(void *context, struct slice text) {
    (void)context;
    uint32_t out = 0;
    struct slice error = {};
    return rows_viewport_cover(text, &out, &error);
}

static bool rows_valid_closedby(void *context, struct slice text) {
    (void)context;
    uint32_t out = 0;
    struct slice error = {};
    return rows_closedby_value(text, &out, &error);
}

static bool rows_valid_alert_part(void *context, struct slice text) {
    (void)context;
    uint32_t out = 0;
    struct slice error = {};
    return rows_part_value(text, &out, &error);
}

static bool rows_valid_canvas_input_mode(void *context, struct slice text) {
    (void)context;
    return slice_in(slice_ascii_lower(text), "text", "none");
}

// A popover command is refused unless the build has invokers (the table's POPOVERS) or AppKit.
static bool rows_valid_native_command(void *context, struct slice text) {
    (void)context;
#if !EXACT_INVOKERS && !EXACT_HOST_APPKIT
    if (native_tables_is_popover_command(text))
        return false;
#endif
    uint32_t out = 0;
    struct slice error = {};
    return scene_native_command(text, &out, &error);
}

static bool rows_valid_keyboard(void *context, struct slice text) {
    (void)context;
    uint32_t out = 0;
    struct slice error = {};
    return scene_field_keyboard(slice_ascii_lower(text), &out, &error);
}

static bool rows_valid_return_key(void *context, struct slice text) {
    (void)context;
    uint32_t out = 0;
    struct slice error = {};
    return scene_field_returnkey(slice_ascii_lower(text), &out, &error);
}

static bool rows_valid_capitalization(void *context, struct slice text) {
    (void)context;
    uint32_t out = 0;
    struct slice error = {};
    return scene_field_capitalization(slice_ascii_lower(text), &out, &error);
}

static bool rows_valid_autocomplete(void *context, struct slice text) {
    (void)context;
    struct u32_option_bool_pair out = {};
    struct slice error = {};
    return rows_autocomplete(text, &out, &error);
}

// Whether the node's `type` is one whose text ignores capitalization (email, url, password).
static bool rows_capitalization_ignored(const struct plan *plan, const struct nodes_row *node) {
    struct str_id_option type = sites_literal_prop(plan, node, GENERATED_PROP_ID_TYPE);
    return type.some && rows_ignores_capitalization(slice_ascii_lower(plan_str(plan, type.value)));
}

// The check of the text that a property of a node takes, or null when the property is not checked.
// Node types are decided here as in the Rust: the input mode of a canvas and of a view, and the
// other text inputs' props, only for a text input.
static rows_text_check rows_text_check_of(const struct plan *plan, const struct nodes_row *node,
                                          enum generated_prop_id prop) {
    switch (prop) {
    case GENERATED_PROP_ID_VIEWPORT_FIT:
        return rows_valid_viewport_cover;
    case GENERATED_PROP_ID_CLOSEDBY:
        return rows_valid_closedby;
    case GENERATED_PROP_ID_ALERT_PART:
        return rows_valid_alert_part;
    case GENERATED_PROP_ID_INPUT_MODE:
        if (node->node_type == GENERATED_NODE_TYPE_CANVAS)
            return rows_valid_canvas_input_mode;
        if (node->node_type == GENERATED_NODE_TYPE_VIEW)
            return rows_valid_never;
        break;
    default:
        break;
    }
    if (node->node_type != GENERATED_NODE_TYPE_TEXT_INPUT)
        return nullptr;
    switch (prop) {
    case GENERATED_PROP_ID_INPUT_MODE:
        return rows_valid_keyboard;
    case GENERATED_PROP_ID_ENTER_KEY_HINT:
        return rows_valid_return_key;
    case GENERATED_PROP_ID_AUTOCAPITALIZE:
        return rows_capitalization_ignored(plan, node) ? rows_valid_always : rows_valid_capitalization;
    case GENERATED_PROP_ID_AUTOCOMPLETE:
        return rows_valid_autocomplete;
    default:
        return nullptr;
    }
}

// rows.rs:13-89
void rows_check(const struct plan *plan, enum admission_host sheet_host, struct vm_admission *admission) {
    struct declared_targets targets = {};
    bool resolved = false;
    EACH (node, plan->nodes) {
        EACH (b, sites_node_bindings(plan, node)) {
            struct bindings_row binding = *b;
            if (binding.kind != BINDING_KIND_PROP)
                continue;
            struct generated_prop_id_option prop = generated_prop_id_from_wire(binding.id);
            if (!prop.some)
                continue;
            if (prop.value == GENERATED_PROP_ID_COMMAND || prop.value == GENERATED_PROP_ID_COMMANDFOR) {
                bool valid;
                if (prop.value == GENERATED_PROP_ID_COMMAND) {
                    valid = code_word_domain(true, plan, binding, rows_valid_native_command, nullptr);
                } else {
                    if (!resolved) {
                        targets = declared_targets_new(plan);
                        resolved = true;
                    }
                    valid = declared_targets_accepts(&targets, plan, binding);
                }
                if (!valid)
                    *slice_size_map_entry(&admission->missing, style_selection_binding_name(binding),
                                          nullptr) += 1;
                continue;
            }
            if (prop.value == GENERATED_PROP_ID_NAVIGATION_DETENT
                || prop.value == GENERATED_PROP_ID_NAVIGATION_GRABBER) {
                native_tables_check_sheet(plan, node, binding, sheet_host, admission);
                continue;
            }
            rows_text_check check = rows_text_check_of(plan, node, prop.value);
            if (check && !code_word_domain(true, plan, binding, check, nullptr))
                vm_admission_count(admission, format("value.{}", style_selection_binding_name(binding)), 1,
                                   false);
        }
    }
}

// rows.rs:98-114
struct declared_targets declared_targets_new(const struct plan *plan) {
    struct declared_targets targets = {};
    for (uint32_t index = 0; index < plan->nodes.count; index++) {
        const struct nodes_row *node = &plan->nodes.at[index];
        bool found = false;
        struct bindings_row binding = {};
        EACH (b, sites_node_bindings(plan, node))
            if (bindings_row_is_prop(*b, GENERATED_PROP_ID_ID)) {
                binding = *b;
                found = true;
            }
        if (!found)
            continue;
        struct u32_option id = bytecode_direct(plan_code_at(plan, binding.expr), OPCODE_STR);
        if (id.some)
            command_targets_record(&targets.literal, plan_str(plan, (struct str_id){id.value}), index);
        else
            PUSH(&targets.dynamic, binding);
    }
    return targets;
}
#endif

#if EXACT_NATIVE
// The words of a binding that are checked against the declared targets.
struct rows_accepted_words {
    const struct declared_targets *targets;
    const struct plan *plan;
    bool valid;
};

static void declared_targets_accept_word(void *context, struct slice target) {
    struct rows_accepted_words *words = context;
    bool found = target.length != 0 && declared_targets_has_target(words->targets, words->plan, target);
    words->valid = words->valid && found;
}
#endif

#if EXACT_NATIVE
// rows.rs:116-125
bool declared_targets_accepts(const struct declared_targets *self, const struct plan *plan,
                              struct bindings_row binding) {
    struct rows_accepted_words words = {self, plan, true};
    if (code_closed_words(plan, binding, declared_targets_accept_word, &words))
        return words.valid;
    return self->dynamic.count != 0 || !command_targets_is_empty(&self->literal);
}
#endif

#if EXACT_NATIVE
// Whether one word of a binding is the searched word.
struct rows_word_search {
    struct slice word;
    bool found;
};

static void declared_targets_find_word(void *context, struct slice word) {
    struct rows_word_search *search = context;
    search->found = search->found || slice_equal(word, search->word);
}
#endif

#if EXACT_NATIVE
// rows.rs:127-136
static bool declared_targets_has_target(const struct declared_targets *self, const struct plan *plan,
                                        struct slice target) {
    if (command_targets_resolve(&self->literal, target).some)
        return true;
    EACH (binding, self->dynamic) {
        struct rows_word_search search = {target, false};
        bool closed = code_closed_words(plan, *binding, declared_targets_find_word, &search);
        if (search.found || !closed)
            return true;
    }
    return false;
}

// rows.rs:150-163
bool rows_dialog(const struct properties_properties *props, struct u32_slice_u32_triple *out,
                 struct slice *error) {
    struct slice_option closedby = {};
    if (!rows_word(props, GENERATED_PROP_ID_CLOSEDBY, &closedby, error))
        return false;
    uint32_t closes = 0;
    if (!rows_closedby_value(closedby.some ? closedby.value : TEXT("closerequest"), &closes, error))
        return false;
    struct slice_option detents = {};
    if (!rows_word(props, GENERATED_PROP_ID_NAVIGATION_DETENT, &detents, error))
        return false;
    // Blank detents count as none.
    struct slice detent_text = {};
    if (detents.some && slice_trim_of(detents.value, TEXT(" ")).length != 0)
        detent_text = detents.value;
    struct slice_option grabber_word = {};
    if (!rows_word(props, GENERATED_PROP_ID_NAVIGATION_GRABBER, &grabber_word, error))
        return false;
    struct u32_option grabber = native_tables_grabber(grabber_word.some ? grabber_word.value : TEXT("auto"));
    if (!grabber.some) {
        *error = TEXT("navigationGrabber needs visible, hidden or auto");
        return false;
    }
    *out = (struct u32_slice_u32_triple){closes, detent_text, grabber.value};
    return true;
}

// rows.rs:165-174
static bool rows_closedby_value(struct slice value, uint32_t *out, struct slice *error) {
    if (slice_is(value, "none")) {
        *out = 0;
        return true;
    }
    if (slice_is(value, "closerequest")) {
        *out = 1;
        return true;
    }
    if (slice_is(value, "any")) {
        *out = 2;
        return true;
    }
    *error = format("closedby `{}` has no UIKit meaning; use none, closerequest or any", value);
    return false;
}
#endif

#if EXACT_NATIVE
// Whether a flag property of the props is set to true.
static bool rows_flag_is_true(const struct properties_properties *props, enum generated_prop_id prop) {
    struct bool_option flag = properties_properties_flag(props, prop);
    return flag.some && flag.value;
}
#endif

#if EXACT_NATIVE
// rows.rs:176-182
bool rows_part(const struct properties_properties *props, struct u32_option_bool_pair *out,
               struct slice *error) {
    struct slice_option text = {};
    if (!rows_word(props, GENERATED_PROP_ID_ALERT_PART, &text, error))
        return false;
    out->first = (struct u32_option){};
    if (text.some) {
        uint32_t part = 0;
        if (!rows_part_value(text.value, &part, error))
            return false;
        out->first = (struct u32_option){true, part};
    }
    out->second = rows_flag_is_true(props, GENERATED_PROP_ID_DESTRUCTIVE);
    return true;
}

// rows.rs:184-193
static bool rows_part_value(struct slice value, uint32_t *out, struct slice *error) {
    if (slice_is(value, "title")) {
        *out = 1;
        return true;
    }
    if (slice_is(value, "message")) {
        *out = 2;
        return true;
    }
    if (slice_is(value, "actions")) {
        *out = 3;
        return true;
    }
    *error = format("alertPart `{}` is unknown; use the compiler's alert parts", value);
    return false;
}

// rows.rs:195-200
bool rows_word(const struct properties_properties *props, enum generated_prop_id key,
               struct slice_option *out, struct slice *error) {
    struct set *set = properties_properties_carried(props);
    const struct columns_value *value = set ? set->get(set->self, key) : nullptr;
    *out = (struct slice_option){};
    if (!value || value->kind != COLUMNS_VALUE_STR)
        return true;
    struct slice text = {};
    struct core_fault fault = {};
    if (!scene_delta_text_try_string(&value->str, &text, &fault)) {
        // Reading a text fails only by refusing memory, whose Debug text is this.
        *error = TEXT("AllocationRefused");
        return false;
    }
    *out = (struct slice_option){true, text};
    return true;
}
#endif

#if EXACT_NATIVE
// Reads a text property and tests it against a word: `*out` is whether the text is that word.
static bool rows_word_is(const struct properties_properties *props, enum generated_prop_id key,
                         struct slice word, bool *out, struct slice *error) {
    struct slice_option text = {};
    if (!rows_word(props, key, &text, error))
        return false;
    *out = text.some && slice_equal(text.value, word);
    return true;
}

// Reads a text property and parses it when present; `value` keeps its old value otherwise.
static bool rows_hint(const struct properties_properties *props, enum generated_prop_id key,
                      bool (*parse)(struct slice value, uint32_t *out, struct slice *error), uint32_t *value,
                      struct slice *error) {
    struct slice_option text = {};
    if (!rows_word(props, key, &text, error))
        return false;
    if (text.some) {
        uint32_t parsed = 0;
        if (!parse(slice_ascii_lower(text.value), &parsed, error))
            return false;
        *value = parsed;
    }
    return true;
}

// The value of a dataset key that is `true`, as 1 and otherwise as 0.
static uint32_t rows_dataset_flag(struct slice data, struct slice key) {
    struct slice_option value = native_props_string_property(data, key);
    return value.some && slice_equal(value.value, TEXT("true"));
}

// 1 when a flag is off: its value, or `on` when it is not carried.
static uint32_t rows_off(const struct properties_properties *props, enum generated_prop_id prop, bool on) {
    struct bool_option flag = properties_properties_flag(props, prop);
    return !(flag.some ? flag.value : on);
}

// rows.rs:202-204
static bool rows_ignores_capitalization(struct slice ty) {
    return slice_in(ty, "email", "url", "password");
}

// rows.rs:206-254
bool rows_field(const struct properties_properties *props, struct slice ty, struct field_hints *row,
                struct slice *error) {
#if !EXACT_CORE_PRODUCT || EXACT_FIELD_LENGTH
    struct set *set = properties_properties_carried(props);
    const struct columns_value *maxlength = set ? set->get(set->self, GENERATED_PROP_ID_MAXLENGTH) : nullptr;
    if (maxlength && maxlength->kind == COLUMNS_VALUE_INT) {
        struct size_option limit = control_text_maxlength(ty, maxlength->int_);
        if (limit.some) {
            size_t capped = limit.value < (size_t)INT32_MAX ? limit.value : (size_t)INT32_MAX;
            row->max_length_plus_one = (uint32_t)capped + 1;
        }
    }
#endif
    struct slice_option markup = {};
    if (!rows_word(props, GENERATED_PROP_ID_MARKUP, &markup, error))
        return false;
    row->markdown = 0;
    if (markup.some && slice_is(markup.value, "markdown")) {
        struct slice_option dataset = {};
        if (!rows_word(props, GENERATED_PROP_ID_DATASET, &dataset, error))
            return false;
        struct slice data = dataset.some ? dataset.value : (struct slice){};
        row->markdown = 1 + rows_dataset_flag(data, TEXT("markdown-paragraphs"))
                        + 4 * rows_dataset_flag(data, TEXT("exact-block-handles"));
    }
    row->multiple = slice_is(ty, "email") && rows_flag_is_true(props, GENERATED_PROP_ID_MULTIPLE);
    if (!rows_ignores_capitalization(ty)
        && !rows_hint(props, GENERATED_PROP_ID_AUTOCAPITALIZE, scene_field_capitalization,
                      &row->capitalization, error))
        return false;
    if (!rows_hint(props, GENERATED_PROP_ID_INPUT_MODE, scene_field_keyboard, &row->keyboard, error))
        return false;
    if (!rows_hint(props, GENERATED_PROP_ID_ENTER_KEY_HINT, scene_field_returnkey, &row->returnkey, error))
        return false;
    struct slice_option autocomplete_text = {};
    if (!rows_word(props, GENERATED_PROP_ID_AUTOCOMPLETE, &autocomplete_text, error))
        return false;
    if (autocomplete_text.some) {
        struct u32_option_bool_pair parsed = {};
        if (!rows_autocomplete(autocomplete_text.value, &parsed, error))
            return false;
        if (parsed.first.some)
            row->content = parsed.first.value;
        row->spelling_off = parsed.second;
        row->correction_off |= parsed.second;
    }
    bool correction_off = false, spelling_off = false;
    if (!rows_word_is(props, GENERATED_PROP_ID_AUTOCORRECT, TEXT("off"), &correction_off, error))
        return false;
    row->correction_off |= correction_off;
    if (!rows_word_is(props, GENERATED_PROP_ID_SPELLCHECK, TEXT("false"), &spelling_off, error))
        return false;
    row->spelling_off |= spelling_off;
    // Markdown is source: three hyphens are a divider, and a long dash is not.
    bool typed = row->markdown == 0;
    row->substitutions_off = rows_off(props, GENERATED_PROP_ID_SMART_QUOTES, typed)
                             | (rows_off(props, GENERATED_PROP_ID_SMART_DASHES, typed) << 1)
                             | (rows_off(props, GENERATED_PROP_ID_TEXT_REPLACEMENT, true) << 2);
    if (WRITING_SUGGESTIONS) {
        bool suggestions_off = false;
        if (!rows_word_is(props, GENERATED_PROP_ID_WRITING_SUGGESTIONS, TEXT("false"), &suggestions_off,
                          error))
            return false;
        if (suggestions_off)
            row->substitutions_off |= 8;
    }
    return true;
}
#endif
