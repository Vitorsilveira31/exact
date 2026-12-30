// kernel/style/src/style/calc/mod.rs
#include "../style.h"

static struct calc_comparison calc_comparison_intern_entry(struct style_style_calc_entry entry);

// mod.rs:401-416
struct dimension_option calc_env_dimension(struct env_term term, float plus) {
    switch (term.kind) {
    case ENV_TERM_INSET:
        return (struct dimension_option){true, {DIMENSION_ENV, .env = {term.inset, plus}}};
    case ENV_TERM_SEGMENT:
        return (struct dimension_option){
            true,
            {DIMENSION_SEGMENT,
             .segment = {term.segment.first, term.segment.second, term.segment.third, plus}}};
    case ENV_TERM_REGION:
        return (struct dimension_option){
            true, {DIMENSION_REGION, .region = {term.region.region, term.region.edge, plus}}};
    case ENV_TERM_TITLE_BAR:
    case ENV_TERM_TITLE_BAR_OR:
    case ENV_TERM_LOCAL:
    case ENV_TERM_LOCAL_REGION:
    case ENV_TERM_WINDOW_INSET:
    case ENV_TERM_KEYBOARD_BOTTOM:
    case ENV_TERM_BAR:
    case ENV_TERM_INLINE:
    case ENV_TERM_INPUT:
        return (struct dimension_option){};
    }
    UNREACHABLE("every env() term is listed");
}

// mod.rs:419-421
struct dimension calc_lone_env(struct env_term term) {
    return calc_dimension((struct calc_node){CALC_NODE_ENV, .env = term});
}

// mod.rs:436-436
thread_local struct intern_table_u8_list_style_style_calc_entry_option CALC_TABLE;

// mod.rs:439-441
bool calc_comparison_equal(const struct calc_comparison *self, const struct calc_comparison *other) {
    return self->value == other->value;
}

// mod.rs:466-468
struct calc_comparison calc_comparison_intern(struct calc_node tree) {
    return calc_comparison_intern_entry(
        (struct style_style_calc_entry){.kind = STYLE_STYLE_CALC_ENTRY_TREE, .tree = tree});
}

// mod.rs:472-477
struct calc_comparison calc_comparison_substitution(struct slice text, enum generated_style_id row) {
    return calc_comparison_intern_entry(
        (struct style_style_calc_entry){.kind = STYLE_STYLE_CALC_ENTRY_TEXT, .text = {text, row}});
}

// mod.rs:479-487
static void calc_comparison_encode(void *context, const struct style_style_calc_entry *entry,
                                   struct codec_writer *w) {
    (void)context;
    wire_encode(entry, w);
    // The row is no part of the wire form, which the decoder reads
    // for its own row: it keys the entry here
    if (entry->kind == STYLE_STYLE_CALC_ENTRY_TEXT)
        codec_writer_u16(w, entry->text.row);
}

// mod.rs:479-488
static struct calc_comparison calc_comparison_intern_entry(struct style_style_calc_entry entry) {
    if (!CALC_TABLE.some) {
        clear_at_end(&CALC_TABLE, sizeof CALC_TABLE);
        CALC_TABLE = (struct intern_table_u8_list_style_style_calc_entry_option){
            true, intern_table_u8_list_style_style_calc_entry_new()};
    }
    return (struct calc_comparison){intern_table_u8_list_style_style_calc_entry_intern_encoded(
        &CALC_TABLE.value, entry, calc_comparison_encode, nullptr)};
}

// mod.rs:495-497
struct bool_option calc_comparison_with_bool_option(
    const struct calc_comparison *self,
    struct bool_option (*f)(void *context, const struct style_style_calc_entry *), void *context) {
    return f(context, &self->value->value);
}

// mod.rs:495-497
struct f64_option_option calc_comparison_with_f64_option_option(
    const struct calc_comparison *self,
    struct f64_option_option (*f)(void *context, const struct style_style_calc_entry *), void *context) {
    return f(context, &self->value->value);
}

// mod.rs:495-497
void calc_comparison_with_unit(const struct calc_comparison *self,
                               void (*f)(void *context, const struct style_style_calc_entry *),
                               void *context) {
    f(context, &self->value->value);
}

// mod.rs:502-504
struct f32_option calc_comparison_value(const struct calc_comparison *self, const struct env_env *env,
                                        struct f32_option basis) {
    struct f64_option basis64 = basis.some ? (struct f64_option){true, basis.value} : (struct f64_option){};
    struct f64_option wide = calc_comparison_wide(self, env, basis64);
    if (!wide.some)
        return (struct f32_option){};
    return (struct f32_option){true, calc_narrow(wide.value)};
}

// mod.rs:509-514
struct f64_option calc_comparison_wide(const struct calc_comparison *self, const struct env_env *env,
                                       struct f64_option basis) {
    const struct style_style_calc_entry *entry = &self->value->value;
    if (entry->kind == STYLE_STYLE_CALC_ENTRY_TREE)
        return calc_node_value(&entry->tree, env, basis);
    struct dimension_option substituted = calc_comparison_substituted(self, env);
    if (!substituted.some)
        return (struct f64_option){};
    return substitute_value(substituted.value, env, basis);
}

// mod.rs:517-522
struct bool_option calc_comparison_tree_bool(const struct calc_comparison *self,
                                             bool (*f)(void *context, const struct calc_node *),
                                             void *context) {
    const struct style_style_calc_entry *entry = &self->value->value;
    if (entry->kind != STYLE_STYLE_CALC_ENTRY_TREE)
        return (struct bool_option){};
    return (struct bool_option){true, f(context, &entry->tree)};
}

// mod.rs:517-522
struct f64_option_option calc_comparison_tree_f64_option(const struct calc_comparison *self,
                                                         struct f64_option (*f)(void *context,
                                                                                const struct calc_node *),
                                                         void *context) {
    const struct style_style_calc_entry *entry = &self->value->value;
    if (entry->kind != STYLE_STYLE_CALC_ENTRY_TREE)
        return (struct f64_option_option){};
    return (struct f64_option_option){true, f(context, &entry->tree)};
}

// mod.rs:525-530
const struct calc_node *calc_comparison_node(const struct calc_comparison *self) {
    const struct style_style_calc_entry *entry = &self->value->value;
    return entry->kind == STYLE_STYLE_CALC_ENTRY_TREE ? &entry->tree : nullptr;
}

// mod.rs:534-539
// Bind live operands for Core without changing the authored substitution kept in the kernel's
// persistent dimension trees.
struct calc_node_option calc_comparison_owner_expression(const struct calc_comparison *self) {
    const struct style_style_calc_entry *entry = &self->value->value;
    if (entry->kind != STYLE_STYLE_CALC_ENTRY_TEXT)
        return (struct calc_node_option){};
    return parse_owner_tree(entry->text.text, true);
}

// mod.rs:542-559
// Resolve document fallbacks for Core before binding the reading box.
struct dimension_option calc_comparison_resolve_substituted(const struct calc_comparison *self,
                                                                   const struct env_env *env) {
    const struct style_style_calc_entry *entry = &self->value->value;
    if (entry->kind == STYLE_STYLE_CALC_ENTRY_TEXT) {
        struct slice text = entry->text.text;
        if (slice_contains(text, KEYBOARD_BOTTOM) || env_reads_local_region(text)
            || env_reads_window_insets(text)) {
            struct slice_option resolved = calc_substitute_substitute(text, env);
            if (!resolved.some)
                return (struct dimension_option){};
            if (slice_contains(resolved.value, KEYBOARD_BOTTOM) || env_reads_local_region(resolved.value)
                || env_reads_window_insets(resolved.value)) {
                struct calc_comparison live = calc_comparison_substitution(resolved.value, entry->text.row);
                return (struct dimension_option){true, {DIMENSION_COMPARE, .compare = live}};
            }
        }
    }
    return calc_comparison_substitute(self, env);
}

// mod.rs:567-571
struct dimension_option calc_comparison_substituted(const struct calc_comparison *self,
                                                    const struct env_env *env) {
    struct dimension_option found = calc_comparison_substitute(self, env);
    if (found.some && found.value.kind == DIMENSION_COMPARE && !calc_comparison_node(&found.value.compare))
        return (struct dimension_option){};
    return found;
}

// mod.rs:573-599
struct dimension_option calc_comparison_substitute(const struct calc_comparison *self,
                                                   const struct env_env *env) {
    const struct style_style_calc_entry *entry = &self->value->value;
    if (entry->kind == STYLE_STYLE_CALC_ENTRY_TREE)
        return (struct dimension_option){true, {DIMENSION_COMPARE, .compare = *self}};
    enum generated_style_id row = entry->text.row;
    struct slice_option substituted = calc_substitute_substitute(entry->text.text, env);
    if (!substituted.some)
        return (struct dimension_option){};
    struct slice text = substituted.value;
    struct calc_node_option tree = owner_expression(text, false);
    if (tree.some)
        return (struct dimension_option){true, calc_dimension(tree.value)};
    // Read as an author's value of the row is, by the one conversion `set_dynamic` makes (`ch`, `in`,
    // `auto` and the rest); a fallback refuses `rem` and `em`.
    struct style_value value = {.kind = STYLE_VALUE_TEXT, .text = text};
    if (parse_is_keyword(text, TEXT("auto")))
        value = (struct style_value){.kind = STYLE_VALUE_AUTO};
    struct style_props props = {};
    struct style_value_error error = {};
    if (!style_props_set_dynamic(&props, row, &value, &error))
        return (struct dimension_option){};
    struct row_value got = style_props_get(&props, row);
    if (got.kind != ROW_VALUE_DIMENSION || !relative_is_empty(&props.relative))
        return (struct dimension_option){};
    return (struct dimension_option){true, got.dimension};
}

// mod.rs:605-616
static bool calc_undefined_node(void *context, const struct calc_node *n) {
    const struct env_env *env = context;
    if (n->kind != CALC_NODE_ENV || n->env.kind == ENV_TERM_LOCAL)
        return false;
    return !env_term_value(n->env, env).some;
}

// mod.rs:605-616
bool calc_comparison_undefined(const struct calc_comparison *self, const struct env_env *env) {
    const struct style_style_calc_entry *entry = &self->value->value;
    if (entry->kind == STYLE_STYLE_CALC_ENTRY_TREE)
        return calc_node_any(&entry->tree, calc_undefined_node, (void *)env);
    struct dimension_option substituted = calc_comparison_substituted(self, env);
    return !substituted.some || dimension_undefined_segment(&substituted.value, env);
}

// mod.rs:620-625
void calc_comparison_css(const struct calc_comparison *self, struct builder *out) {
    const struct style_style_calc_entry *entry = &self->value->value;
    if (entry->kind == STYLE_STYLE_CALC_ENTRY_TREE)
        text_math_function(&entry->tree, out);
    else
        put(out, entry->text.text);
}

// mod.rs:669-679
static bool calc_env_or_viewport_or_container(void *context, const struct calc_node *n) {
    (void)context;
    return n->kind == CALC_NODE_ENV
           || (n->kind == CALC_NODE_VALUE
               && (n->value.unit.kind == CALC_UNIT_VIEWPORT || n->value.unit.kind == CALC_UNIT_CONTAINER));
}

// mod.rs:669-679
bool calc_comparison_is_length_percentage(const struct calc_comparison *self) {
    const struct style_style_calc_entry *entry = &self->value->value;
    if (entry->kind != STYLE_STYLE_CALC_ENTRY_TREE)
        return false;
    return !calc_node_any(&entry->tree, calc_env_or_viewport_or_container, nullptr);
}

// mod.rs:717-722
static struct f64_option calc_local_inset_px(void *context, const struct calc_node *n) {
    const struct env_env *env = context;
    if (n->kind == CALC_NODE_ENV && n->env.kind == ENV_TERM_LOCAL)
        return (struct f64_option){true, env_env_local_inset(env, n->env.local)};
    return (struct f64_option){};
}

// mod.rs:717-722
struct dimension_option calc_comparison_localized(const struct calc_comparison *self,
                                                  const struct env_env *env) {
    return calc_comparison_replaced(self, calc_local_inset_px, (void *)env);
}

// mod.rs:727-732
static struct f64_option calc_lh_px(void *context, const struct calc_node *n) {
    (void)context;
    if (n->kind == CALC_NODE_VALUE && n->value.unit.kind == CALC_UNIT_LH)
        return (struct f64_option){true, (double)CELLS_ROW * n->value.value};
    return (struct f64_option){};
}

// mod.rs:727-732
struct dimension_option calc_comparison_in_rows(const struct calc_comparison *self) {
    return calc_comparison_replaced(self, calc_lh_px, nullptr);
}

// mod.rs:735-738
struct px_probe {
    struct f64_option (*px)(void *context, const struct calc_node *);
    void *context;
};

static bool calc_px_answers(void *context, const struct calc_node *n) {
    const struct px_probe *probe = context;
    return probe->px(probe->context, n).some;
}

// mod.rs:735-738
struct dimension_option calc_comparison_replaced(const struct calc_comparison *self,
                                                 struct f64_option (*px)(void *context,
                                                                         const struct calc_node *),
                                                 void *context) {
    const struct calc_node *node = calc_comparison_node(self);
    if (!node)
        return (struct dimension_option){};
    struct px_probe probe = {px, context};
    if (!calc_node_any(node, calc_px_answers, &probe))
        return (struct dimension_option){};
    return (struct dimension_option){true, calc_dimension(simplify(calc_replace(node, px, context)))};
}

// mod.rs:751-754
static bool calc_is_percent(void *context, const struct calc_node *n) {
    (void)context;
    return n->kind == CALC_NODE_VALUE && n->value.unit.kind == CALC_UNIT_PERCENT;
}

// mod.rs:751-754
bool calc_comparison_has_percent(const struct calc_comparison *self) {
    const struct style_style_calc_entry *entry = &self->value->value;
    return entry->kind == STYLE_STYLE_CALC_ENTRY_TREE
           && calc_node_any(&entry->tree, calc_is_percent, nullptr);
}
