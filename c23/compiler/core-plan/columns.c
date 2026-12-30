// engine/core-plan/src/columns.rs
#include "shared.h"

static bool columns_leave_flow(struct core_turn *turn, struct slot_id id, bool leaves,
                               struct core_fault *error);
static struct f32_f32_pair_option columns_parse_view_box(struct slice text);
static struct slice columns_unset_line(uint16_t column);
static bool columns_authored_columns(const struct plan *p);
void columns_admit_tabbed(const struct plan *p, struct vm_admission *a);

// The text of a value, as `Value::as_str` gives it.
static struct slice_option columns_value_text(const struct plan_value *value) {
    return value ? plan_value_as_str(value) : (struct slice_option){};
}

// The operand of a text; `Other` where the value is no text.
static struct operand columns_text_operand(struct slice_option text) {
    return text.some ? (struct operand){OPERAND_TEXT, .text = text.value} : (struct operand){OPERAND_OTHER};
}

// columns.rs:45-50
bool column_link_authored(const struct column_link *self) {
#if !EXACT_CORE_PRODUCT
    return self->authored;
#else
    (void)self;
    return false;
#endif
}

// columns.rs:52-57
bool column_link_lenient(const struct column_link *self) {
#if !EXACT_CORE_PRODUCT
    return self->lenient;
#else
    (void)self;
    return false;
#endif
}

#if EXACT_FIELD_DECORATIONS
// columns.rs:101-132
struct slice_option columns_decoration_json(const struct plan_value *record) {
    if (record->kind != PLAN_VALUE_RECORD || record->record.count != 2)
        return (struct slice_option){};
    const struct plan_value *text = &record->record.at[0];
    const struct plan_value *spans = &record->record.at[1];
    if (spans->kind != PLAN_VALUE_LIST)
        return (struct slice_option){};
    struct slice_option title = plan_value_as_str(text);
    if (!title.some)
        return (struct slice_option){};
    struct builder json = {};
    put(&json, TEXT("["));
    value_quote_json(title.value, &json);
    put(&json, TEXT(",["));
    for (uint32_t i = 0; i < spans->list.count; i++) {
        const struct plan_value *span = &spans->list.at[i];
        if (span->kind != PLAN_VALUE_RECORD || span->record.count != 3)
            return (struct slice_option){};
        struct f64_option from = plan_value_as_number(&span->record.at[1]);
        struct f64_option to = plan_value_as_number(&span->record.at[2]);
        if (!from.some || !to.some)
            return (struct slice_option){};
        struct u32_option start = decorations_offset(from.value);
        struct u32_option end = decorations_offset(to.value);
        if (!start.some || !end.some)
            return (struct slice_option){};
        if (i != 0)
            put_byte(&json, ',');
        put_byte(&json, '[');
        struct slice_option name = plan_value_as_str(&span->record.at[0]);
        if (!name.some)
            return (struct slice_option){};
        value_quote_json(name.value, &json);
        put_format(&json, ",{},{}]", start.value, end.value);
    }
    put(&json, TEXT("]]"));
    return (struct slice_option){true, built(&json)};
}
#endif

// columns.rs:136-284
bool columns_publish(const struct columns_link *store, struct core_turn *turn, struct slot_id id,
                     uint16_t column, enum columns_kind kind, const struct plan_value *value, bool *out,
                     struct core_fault *error) {
    // An option is read through its `Some`; `None` is a missing value.
    const struct plan_value *v = value;
    if (v && v->kind == PLAN_VALUE_OPTION)
        v = v->option;
#if EXACT_FIELD_DECORATIONS
    if (column == GENERATED_PROP_ID_DECORATIONS) {
        struct slice_option json = v ? columns_decoration_json(v) : (struct slice_option){};
        struct operand_option paint = {};
        if (v)
            paint = (struct operand_option){true, columns_text_operand(json)};
        return core_turn_set_column(turn, store, id, column, kind, paint, out, error);
    }
#endif
#if EXACT_INLINE_ATOMS
    if (column == GENERATED_PROP_ID_ATOM_FACES) {
        struct slice_option json = v ? atoms_faces_json(v) : (struct slice_option){};
        TRY(core_turn_set_atoms(turn, id, true, json, error));
        struct operand_option faces = {};
        if (v)
            faces = (struct operand_option){true, columns_text_operand(json)};
        return core_turn_set_column(turn, store, id, column, kind, faces, out, error);
    }
#endif
    struct operand_option operand = {};
    if (v) {
        operand.some = true;
        if (v->kind == PLAN_VALUE_BOOL)
            operand.value = (struct operand){OPERAND_BOOL, .bool_ = v->bool_};
        else if (v->kind == PLAN_VALUE_NUMBER)
            operand.value = (struct operand){OPERAND_NUMBER, .number = v->number};
        else
            operand.value = columns_text_operand(columns_value_text(v));
    }
    // A computed screen request outside its grammar is unset and journaled.
    // The compiler refuses such a literal (LLP 1172.008.001).
    if (operand.some && operand.value.kind == OPERAND_TEXT) {
        if (WAKE_ROWS && column == GENERATED_PROP_ID_WAKELOCK
            && !slice_in(operand.value.text, "screen", "none"))
            operand.value = (struct operand){OPERAND_OTHER};
        else if (ORIENTATION_ROWS && column == GENERATED_PROP_ID_ORIENTATIONLOCK
                 && !slice_list_has(ORIENTATION_WORDS, operand.value.text))
            operand.value = (struct operand){OPERAND_OTHER};
    }
    bool ok = false;
    TRY(core_turn_set_column(turn, store, id, column, kind, operand, &ok, error));
    if (column == GENERATED_PROP_ID_BUTTON_STYLE) {
        struct slice_option word = columns_value_text(v);
        struct style_operand_option ordinal = {};
        for (uint32_t i = 0; word.some && i < BUTTON_STYLES.count && !ordinal.some; i++)
            if (slice_equal(BUTTON_STYLES.at[i], word.value))
                ordinal = (struct style_operand_option){
                    true,
                    {STYLE_OPERAND_VALUE,
                     .value = {VALUE_STYLE_VALUE_KEYWORD, .keyword = (uint16_t)(i + 1)}}};
        TRY(core_turn_set_style_value(turn, id, STYLE_PROP_ID_BUTTON_STYLE, ordinal, error));
    }
    if (LANGUAGE_TEXT_LANGUAGE && column == GENERATED_PROP_ID_LANG) {
        struct slice_option tag = columns_value_text(v);
        struct style_operand_option language = {};
        if (tag.some) {
            struct language lang = language_new(text_language_bytes(text_language_parse(tag.value)));
            language = (struct style_operand_option){
                true, {STYLE_OPERAND_VALUE, .value = {VALUE_STYLE_VALUE_LANGUAGE, .language = lang}}};
        }
        TRY(core_turn_set_style_value(turn, id, STYLE_PROP_ID_LANGUAGE, language, error));
    }
    // A view has the popover's own layout kind. Text keeps its kind and leaves the flow here.
    // Without the start edges, its place beside the button would limit its width.
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_POPOVER || EXACT_POPOVERS || EXACT_LINUX
    if (column == GENERATED_PROP_ID_POPOVER && core_turn_is_text(turn, id))
        TRY(columns_leave_flow(turn, id, v != nullptr, error));
#endif
    if (SIZING_TITLES && column == GENERATED_PROP_ID_TEXT_RESERVATION) {
        struct slice_option titles = columns_value_text(v);
        if (titles.some && titles.value.length == 0)
            titles = (struct slice_option){};
        TRY(core_turn_set_sizing_titles(turn, id, titles, error));
    }
    if (column == GENERATED_PROP_ID_MARKUP) {
        struct slice_option word = columns_value_text(v);
        bool markdown = ok && word.some && slice_equal_ignore_case(word.value, TEXT("markdown"));
        TRY(core_turn_set_markdown(turn, id, markdown, error));
    }
#if EXACT_INLINE_ATOMS
    if (column == GENERATED_PROP_ID_ATOMS)
        TRY(core_turn_set_atoms(turn, id, false, columns_value_text(v), error));
#endif
    if (column == GENERATED_PROP_ID_VIEW_BOX) {
        struct slice_option word = ok ? columns_value_text(v) : (struct slice_option){};
        struct f32_f32_pair_option size =
            word.some ? columns_parse_view_box(word.value) : (struct f32_f32_pair_option){};
        TRY(core_turn_set_svg_view_box(turn, id, size, error));
    }
    if (column == GENERATED_PROP_ID_ROWS) {
        struct u32_option rows = {};
        if (ok && v && v->kind == PLAN_VALUE_NUMBER && isfinite(v->number)
            && vocab_f64_fract_is_zero(v->number) && v->number >= 1.0)
            rows = (struct u32_option){true, v->number >= 1024.0 ? 1024 : (uint32_t)v->number};
        TRY(core_turn_set_textarea_rows(turn, id, rows, error));
    }
    if (column == GENERATED_PROP_ID_COL_SPAN || column == GENERATED_PROP_ID_ROW_SPAN) {
        bool is_row = column == GENERATED_PROP_ID_ROW_SPAN;
        struct u32_option span = {};
        if (ok && v && v->kind == PLAN_VALUE_NUMBER && isfinite(v->number)) {
            // `as i64` truncates; the clamps below then act on the truncated number.
            double n = trunc(v->number);
            if (n < 0)
                span = (struct u32_option){true, 1};
            else if (is_row)
                span = (struct u32_option){true, (uint32_t)fmin(n, 65534.0)};
            else
                span = (struct u32_option){true, n < 1 ? 1 : (uint32_t)fmin(n, 1000.0)};
        }
        TRY(core_turn_set_table_span(turn, id, is_row, span, error));
    }
    *out = ok;
    return true;
}

// columns.rs:287-303
// The box takes no room among its siblings and keeps its own size.
static bool columns_leave_flow(struct core_turn *turn, struct slot_id id, bool leaves,
                               struct core_fault *error) {
    const struct style_prop_id properties[3] = {STYLE_PROP_ID_POSITION, STYLE_PROP_ID_TOP,
                                                STYLE_PROP_ID_LEFT};
    const struct value_style_value edges[3] = {
        {VALUE_STYLE_VALUE_KEYWORD, .keyword = 2},
        {VALUE_STYLE_VALUE_LENGTH, .length = 0},
        {VALUE_STYLE_VALUE_LENGTH, .length = 0},
    };
    for (uint32_t i = 0; i < 3; i++) {
        struct style_operand_option edge = {};
        if (leaves)
            edge = (struct style_operand_option){true, {STYLE_OPERAND_IMPLIED, .implied = edges[i]}};
        TRY(core_turn_set_style_value(turn, id, properties[i], edge, error));
    }
    return true;
}

// columns.rs:305-323
static struct f32_f32_pair_option columns_parse_view_box(struct slice text) {
    float parts[4] = {};
    uint32_t count = 0;
    uint32_t start = 0;
    // Chunks are split at ASCII whitespace and commas; those bytes never occur inside a UTF-8
    // multi-byte sequence, so a byte scan finds the same chunks.
    for (uint32_t i = 0; i <= text.length; i++) {
        bool split = i == text.length || is_ascii_space(text.at[i]) || text.at[i] == ',';
        if (!split)
            continue;
        struct slice chunk = slice_range(text, start, i);
        start = i + 1;
        if (chunk.length == 0)
            continue;
        if (count >= 4)
            return (struct f32_f32_pair_option){};
        float n = 0;
        if (!slice_f32(chunk, &n) || !isfinite(n))
            return (struct f32_f32_pair_option){};
        parts[count++] = n;
    }
    if (count == 4 && parts[2] > 0.0f && parts[3] > 0.0f)
        return (struct f32_f32_pair_option){true, {parts[2], parts[3]}};
    return (struct f32_f32_pair_option){};
}

// columns.rs:327-330
// The journal line for a column given a value of another kind: the column is unset and the rest
// of its turn stands.
static struct slice columns_unset_line(uint16_t column) {
    struct slice_option name = catalog_name(CATALOG_PROPS, column);
    return format("invalid {} value; unset", name.some ? name.value : TEXT("property"));
}

// Whether a row's word is the text of a property: the Rust `*text == word`.
static bool columns_word_is(void *context, struct slice text) {
    return slice_equal(text, *(struct slice *)context);
}

// Whether a property holds a state row's word: a flag `true` for a row with no word, `false` for
// the word "false", or text equal to the word.
static bool columns_state_held(struct set *set, const struct u16_u32_slice_triple *row) {
    const struct columns_value *v = set->get(set->self, row->first);
    if (!v)
        return false;
    struct slice word = row->third;
    if (v->kind == COLUMNS_VALUE_BOOL)
        return (v->bool_ && word.length == 0) || (!v->bool_ && slice_is(word, "false"));
    if (v->kind == COLUMNS_VALUE_STR)
        return word.length > 0 && scene_delta_text_with_str_bool(&v->str, columns_word_is, &word);
    return false;
}

// A text property read as a number. `some` when the property holds text; its value is the number
// when that text, trimmed, is a finite number.
static struct f32_option_option columns_text_number(struct set *set, uint16_t prop) {
    const struct columns_value *v = set->get(set->self, prop);
    if (!v || v->kind != COLUMNS_VALUE_STR)
        return (struct f32_option_option){};
    struct slice text = {};
    struct core_fault error = {};
    struct f32_option number = {};
    if (scene_delta_text_try_string(&v->str, &text, &error)) {
        float n = 0;
        if (slice_f32(slice_trim(text), &n) && isfinite(n))
            number = (struct f32_option){true, n};
    }
    return (struct f32_option_option){true, number};
}

// A range bound: the number of its property, or the default where it has none.
static float columns_range_bound(struct set *set, uint16_t prop, float fallback) {
    struct f32_option_option number = columns_text_number(set, prop);
    return number.some && number.value.some ? number.value.value : fallback;
}

// `as u32` of a float: negative and NaN give 0, and large values saturate.
static uint32_t columns_saturating_u32(double n) {
    if (!(n > 0))
        return 0;
    if (n >= 4294967295.0)
        return UINT32_MAX;
    return (uint32_t)n;
}

// columns.rs:332-359
uint32_t columns_flags(const struct properties_properties *properties, uint32_t flags, struct u32_x2 arg2) {
    struct set *set = properties_properties_carried(properties);
    if (!set)
        return flags;
    const struct columns_value *focus = set->get(set->self, FLAGS.at[0]);
    const struct columns_value *off = set->get(set->self, FLAGS.at[1]);
    uint32_t focusable = arg2.at[0];
    uint32_t disabled = arg2.at[1];
    // A negative tabindex still allows explicit focus. An authored focusable setting wins over the
    // implication from tabindex.
    const struct columns_value *tab_index = set->get(set->self, GENERATED_PROP_ID_TAB_INDEX);
    if (focus && focus->kind == COLUMNS_VALUE_BOOL)
        flags = focus->bool_ ? flags | focusable : flags & ~focusable;
    else if (!focus && tab_index && tab_index->kind == COLUMNS_VALUE_INT)
        flags |= focusable;
    if (off && off->kind == COLUMNS_VALUE_BOOL && off->bool_)
        flags |= disabled;
    return flags;
}

// columns.rs:361-396
struct u32_u32_pair columns_state(const struct properties_properties *properties) {
    struct set *set = properties_properties_carried(properties);
    if (!set)
        return (struct u32_u32_pair){};
    uint32_t bits = 0;
    for (uint32_t i = 0; i < STATES.count; i++)
        if (columns_state_held(set, &STATES.at[i]))
            bits |= STATES.at[i].second;
    // A range's `aria-valuenow` within `aria-valuemin` (0) and `aria-valuemax` (100), as
    // the current engine's reader of accessibility reads them: a string that is no
    // finite number is the default, and a range that is empty has no value.
    struct f32_option_option now = columns_text_number(set, RANGE.at[0]);
    if (!now.some)
        return (struct u32_u32_pair){bits, 0};
    float min = columns_range_bound(set, RANGE.at[1], 0.0f);
    float max = columns_range_bound(set, RANGE.at[2], 100.0f);
    float fraction = 0.0f;
    if (max - min > 0.0f) {
        float value = now.value.some ? now.value.value : min;
        value = value < min ? min : value > max ? max : value;
        fraction = (value - min) / (max - min);
    }
    return (struct u32_u32_pair){bits | CATALOG_VALUED,
                                 columns_saturating_u32(vocab_f64_round((double)(fraction * 1e6f)))};
}

// The kind a property is carried as: the held kinds on the hosts that keep them, else the carried.
static struct columns_kind_option columns_kind_of(uint16_t prop) {
    if (FIELD_PAINT || INLINE_ATOMS || SUPPORT_VIDEO_POLICY || WAKE_ROWS || ORIENTATION_ROWS
        || WRITING_SUGGESTIONS || (WHEEL_ROWS && EXACT_HOST_APPKIT))
        return support_held_kind(prop);
    return support_carried(prop);
}

// columns.rs:399-401
struct columns_kind_option columns_carried_kind(uint16_t prop) {
    return columns_kind_of(prop);
}

// columns.rs:404-410
bool columns_needs_columns(const struct plan *p) {
    return lists_uses_window(p) || columns_authored_columns(p)
           || (BUTTON_METRICS && buttons_needs_button_metrics(p)) || sites_range_inputs(p).count > 0
           || sites_needs_stepper(p);
}

// columns.rs:412-417
static bool columns_authored_columns(const struct plan *p) {
    EACH (b, p->bindings) {
        struct support_lower_option rule = columns_rule_of(*b, &COLUMNS_COLUMNS);
        if (rule.some && (support_lower_column(rule.value) || theme_dynamic_text_input_type(p, *b)))
            return true;
    }
    return false;
}

// columns.rs:421-430
struct support_lower_option columns_column(struct bindings_row b, const struct column_link *columns) {
    if (!columns)
        return (struct support_lower_option){};
#if !EXACT_CORE_PRODUCT
    if (b.kind == BINDING_KIND_STYLE && columns->authored && visibility_declaration(b))
        return (struct support_lower_option){true, VISIBILITY};
#endif
    if (b.kind == BINDING_KIND_PROP) {
        struct columns_kind_option kind = columns->kind(b.id);
        if (kind.some)
            return (struct support_lower_option){
                true, {.kind = SUPPORT_LOWER_COLUMN, .column = {b.id, kind.value}}};
    }
    return (struct support_lower_option){};
}

// columns.rs:434-444
struct support_lower_option columns_rule_of(struct bindings_row b, const struct column_link *columns) {
    if (buttons_implicit_control_size(b))
        return (struct support_lower_option){true, {.kind = SUPPORT_LOWER_METADATA}};
    struct support_lower_option bound = support_binding(b.kind, b.id);
    if (bound.some)
        return bound;
    if (b.kind == BINDING_KIND_STYLE) {
        struct support_lower_option column = columns_column(b, columns);
        if (column.some)
            return column;
        return terminal_style(style_selection_binding_name(b));
    }
    return columns_column(b, columns);
}

// Whether a missing key is a property that the columns carry: `prop.NAME` where NAME is a carried
// property of the catalog.
static bool columns_admit_carried(struct slice key) {
    struct slice name = {};
    if (!slice_strip_prefix(key, TEXT("prop."), &name))
        return false;
    for (uint32_t i = 0; i < CATALOG_PROPS.count; i++)
        if (slice_equal(CATALOG_PROPS.at[i].second, name))
            return support_carried(CATALOG_PROPS.at[i].first).some;
    return false;
}

// columns.rs:446-467
void columns_admit(const struct plan *p, struct vm_admission *a) {
    struct slice_list held = {};
    EACH (entry, a->missing) {
        if (columns_admit_carried(entry->key)) {
            PUSH(&held, entry->key);
        }
    }
    EACH (key, held) {
        slice_size_map_remove(&a->missing, *key, nullptr);
    }
    // A panel is refused only beside a carried property: a plan that sets none is
    // admitted as it was before the columns, whichever links admission is run with.
    size_t panels = columns_authored_columns(p) ? panels_deferred(p) : 0;
    vm_admission_count(a, TEXT("navigation.tab-panel"), panels, false);
}

// columns.rs:509-514
// As `COLUMNS` admits, with the panels admitted whose contents are the one arm the expansion
// makes of a literal role's; any other panel is refused, whatever the plan carries, since the
// panel link is what would run it.
void columns_admit_tabbed(const struct plan *p, struct vm_admission *a) {
    columns_admit(p, a);
    slice_size_map_remove(&a->missing, TEXT("navigation.tab-panel"), nullptr);
    vm_admission_count(a, TEXT("navigation.tab-panel-role"), tabs_unwrapped_panels(p), false);
}

#if EXACT_FIELD_DECORATIONS
static struct u32_x5_option columns_no_decoration(const struct plan *, struct slice, struct slice) {
    return (struct u32_x5_option){};
}
#endif

// The store of every link: `columns_link(js_push_js)` with the plan's own words for an unset column.
const struct columns_link COLUMNS_STORE = {
    .value = columns_value,
    .write = columns_write,
    .number = js_push_js,
    .line = columns_unset_line,
    .lines = core_turn_unset_lines,
};

// columns.rs:67-96
const struct column_link COLUMNS_COLUMNS = {
    .store = &COLUMNS_STORE,
    .kind = columns_kind_of,
    .flags = columns_flags,
    .state = columns_state,
    .admit = columns_admit,
    .publish = columns_publish,
#if EXACT_FIELD_DECORATIONS
    .decoration = columns_no_decoration,
#endif
#if EXACT_INLINE_ATOMS
    .atoms = {atoms_none_room, atoms_none_paint, atoms_none_colour},
#endif
#if !EXACT_CORE_PRODUCT
    .lenient = false,
    .authored = false,
#endif
};

// columns.rs:471-474
const struct column_link TAB_COLUMNS = {
    .store = &COLUMNS_STORE,
    .kind = support_held_kind,
    .flags = columns_flags,
    .state = columns_state,
    .admit = columns_admit_tabbed,
    .publish = columns_publish,
#if EXACT_FIELD_DECORATIONS
    .decoration = columns_no_decoration,
#endif
#if EXACT_INLINE_ATOMS
    .atoms = {atoms_none_room, atoms_none_paint, atoms_none_colour},
#endif
};

// columns.rs:489-507
static bool columns_publish_status(const struct columns_link *store, struct core_turn *turn,
                                   struct slot_id id, uint16_t column, enum columns_kind kind,
                                   const struct plan_value *value, bool *out, struct core_fault *error) {
    if (column == GENERATED_PROP_ID_MENU_PLACEMENT) {
        // The host still reads the size of the button's picture. The placement is a literal,
        // so it never changes.
        struct slice_option text = columns_value_text(value);
        if (text.some && slice_is(slice_trim(text.value), "status"))
            TRY(columns_leave_flow(turn, id, true, error));
    }
    return columns_publish(store, turn, id, column, kind, value, out, error);
}

// columns.rs:479-484
// This link for a host that shows a button with `-exact-menu="status"` outside each of its
// windows.
struct column_link column_link_with_status_items(struct column_link self) {
    self.publish = columns_publish_status;
    return self;
}
