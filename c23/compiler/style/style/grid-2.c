// kernel/style/src/style/grid.rs
#include "grid-css.h"

static struct grid_line_grid_line_option_pair_option grid_placement_tokens(struct slice text);
static bool placement_part_finish_ref(const struct placement_part *self);
#if !EXACT_WASM
static bool grid_check_set_dynamic(struct style_props *style, enum generated_style_id id,
                                   const struct style_value *value, struct style_value_error *error);
static struct grid_auto_flow_option grid_check_auto_flow(struct slice text);
static struct justify_items_option grid_check_justify_items(struct slice text);
#endif

// The keywords a custom identifier may not be (CSS Grid §7.2).
static const char *const RESERVED_GRID_IDENTS[] = {"auto",    "span",  "default", "inherit",
                                                   "initial", "unset", "revert",  "revert-layer"};

// The magnitude of `n`, as `unsigned_abs` gives it.
static uint32_t grid_line_magnitude(int32_t n) {
    return n < 0 ? 0u - (uint32_t)n : (uint32_t)n;
}

// grid.rs:607-613
bool grid_min_finite(struct grid_track_min value) {
    switch (value.kind) {
    case GRID_TRACK_MIN_POINTS:
        return isfinite(value.points);
    case GRID_TRACK_MIN_PERCENT:
        return isfinite(value.percent);
    case GRID_TRACK_MIN_CALC:
        return calc_comparison_is_length_percentage(&value.calc);
    case GRID_TRACK_MIN_AUTO:
    case GRID_TRACK_MIN_MIN_CONTENT:
    case GRID_TRACK_MIN_MAX_CONTENT:
        return true;
    }
    UNREACHABLE("grid track min kind");
}

// grid.rs:615-621
bool grid_max_finite(struct grid_track_max value) {
    switch (value.kind) {
    case GRID_TRACK_MAX_FR:
        return isfinite(value.fr);
    case GRID_TRACK_MAX_POINTS:
        return isfinite(value.points);
    case GRID_TRACK_MAX_PERCENT:
        return isfinite(value.percent);
    case GRID_TRACK_MAX_CALC:
        return calc_comparison_is_length_percentage(&value.calc);
    case GRID_TRACK_MAX_AUTO:
    case GRID_TRACK_MAX_MIN_CONTENT:
    case GRID_TRACK_MAX_MAX_CONTENT:
        return true;
    }
    UNREACHABLE("grid track max kind");
}

// grid.rs:623-629
bool grid_min_nonnegative(struct grid_track_min value) {
    switch (value.kind) {
    case GRID_TRACK_MIN_POINTS:
        return value.points >= 0.0f;
    case GRID_TRACK_MIN_PERCENT:
        return value.percent >= 0.0f;
    case GRID_TRACK_MIN_CALC:
        return calc_comparison_is_length_percentage(&value.calc);
    case GRID_TRACK_MIN_AUTO:
    case GRID_TRACK_MIN_MIN_CONTENT:
    case GRID_TRACK_MIN_MAX_CONTENT:
        return true;
    }
    UNREACHABLE("grid track min kind");
}

// grid.rs:631-637
bool grid_max_nonnegative(struct grid_track_max value) {
    switch (value.kind) {
    case GRID_TRACK_MAX_FR:
        return value.fr >= 0.0f;
    case GRID_TRACK_MAX_POINTS:
        return value.points >= 0.0f;
    case GRID_TRACK_MAX_PERCENT:
        return value.percent >= 0.0f;
    case GRID_TRACK_MAX_CALC:
        return calc_comparison_is_length_percentage(&value.calc);
    case GRID_TRACK_MAX_AUTO:
    case GRID_TRACK_MAX_MIN_CONTENT:
    case GRID_TRACK_MAX_MAX_CONTENT:
        return true;
    }
    UNREACHABLE("grid track max kind");
}

// grid.rs:657-669
bool grid_line_is_valid(const struct grid_line *self) {
    switch (self->kind) {
    case GRID_LINE_LINE:
        return self->line != 0 && grid_line_magnitude(self->line) <= MAX_GRID_TRACKS;
    case GRID_LINE_SPAN:
        return self->span != 0 && self->span <= MAX_GRID_TRACKS;
    case GRID_LINE_NAMED_LINE:
        return grid_valid_grid_ident(self->named_line.name)
               && grid_line_magnitude(self->named_line.line) <= MAX_GRID_TRACKS;
    case GRID_LINE_NAMED_SPAN:
        return grid_valid_grid_ident(self->named_span.name) && self->named_span.count <= MAX_GRID_TRACKS;
    case GRID_LINE_AUTO:
        return true;
    }
    UNREACHABLE("grid line kind");
}

// grid.rs:688-699
struct grid_placement grid_placement_default(void) {
    return (struct grid_placement){
#if !EXACT_WASM
        .start = {.kind = GRID_LINE_AUTO}, .end = {.kind = GRID_LINE_AUTO}
#else
        .css = TEXT("auto"), .valid = true
#endif
    };
}

// grid.rs:704-709
struct grid_placement_option grid_placement_parse(struct slice text) {
#if EXACT_WASM
    if (!GRID_LINKED.some)
        return (struct grid_placement_option){};
    return GRID_LINKED.value.placement(text);
#else
    return grid_placement_check(text);
#endif
}

// grid.rs:1089-1092
static struct slice grid_css_ident(struct slice name) {
    struct builder out = {};
    css_put_identifier(&out, name);
    return built(&out);
}

// grid.rs:1095-1105
static struct slice grid_line_css(const struct grid_line *value) {
    switch (value->kind) {
    case GRID_LINE_AUTO:
        return TEXT("auto");
    case GRID_LINE_LINE:
        return format("{}", value->line);
    case GRID_LINE_NAMED_LINE:
        if (value->named_line.line == 0)
            return grid_css_ident(value->named_line.name);
        return format("{} {}", value->named_line.line, grid_css_ident(value->named_line.name));
    case GRID_LINE_SPAN:
        return format("span {}", value->span);
    case GRID_LINE_NAMED_SPAN:
        if (value->named_span.count == 0)
            return format("span {}", grid_css_ident(value->named_span.name));
        return format("span {} {}", value->named_span.count, grid_css_ident(value->named_span.name));
    }
    UNREACHABLE("grid line kind");
}

// grid.rs:794-806
struct slice grid_placement_css(const struct grid_line *start, const struct grid_line *end) {
    bool omission_keeps_meaning = false;
    bool start_named = start->kind == GRID_LINE_NAMED_LINE && start->named_line.line == 0;
    if (start_named && end->kind == GRID_LINE_NAMED_LINE && end->named_line.line == 0)
        omission_keeps_meaning = slice_equal(start->named_line.name, end->named_line.name);
    else if (end->kind == GRID_LINE_AUTO)
        omission_keeps_meaning = !start_named;
    if (omission_keeps_meaning)
        return grid_line_css(start);
    return format("{} / {}", grid_line_css(start), grid_line_css(end));
}

// grid.rs:711-736
bool grid_placement_lines(struct slice text, struct grid_line *start, struct grid_line *end) {
    struct grid_line_grid_line_option_pair_option tokens = grid_placement_tokens(text);
    if (!tokens.some)
        return false;
    *start = tokens.value.first;
    // CSS Grid §7.3.1: an omitted end copies a bare custom-ident;
    // every other start defaults the end to auto.
    if (tokens.value.second.some)
        *end = tokens.value.second.value;
    else if (start->kind == GRID_LINE_NAMED_LINE && start->named_line.line == 0)
        *end = *start;
    else
        *end = (struct grid_line){.kind = GRID_LINE_AUTO};
    return grid_line_is_valid(start) && grid_line_is_valid(end);
}

struct grid_placement_option grid_placement_check(struct slice text) {
    struct grid_line start, end;
    if (!grid_placement_lines(text, &start, &end))
        return (struct grid_placement_option){};
#if EXACT_WASM
    return (struct grid_placement_option){true, {.css = grid_placement_css(&start, &end), .valid = true}};
#else
    return (struct grid_placement_option){true, {start, end}};
#endif
}

// grid.rs:808-821
bool grid_valid_grid_ident(struct slice name) {
    for (size_t i = 0; i < sizeof RESERVED_GRID_IDENTS / sizeof *RESERVED_GRID_IDENTS; i++)
        if (slice_is_ignore_case(name, RESERVED_GRID_IDENTS[i]))
            return false;
    return true;
}

// grid.rs:831-858
bool placement_part_push(struct placement_part *self, struct css_token token) {
    if (token.kind == CSS_IDENT && slice_is_ignore_case(token.text, "auto")) {
        if (self->span || self->number.some || self->ident.some)
            return false;
        self->ident = (struct slice_option){true, TEXT("auto")};
    } else if (token.kind == CSS_IDENT && slice_is_ignore_case(token.text, "span")) {
        if (self->span || (self->ident.some && slice_is(self->ident.value, "auto")))
            return false;
        self->span = true;
    } else if (token.kind == CSS_IDENT) {
        if (self->ident.some || !grid_valid_grid_ident(token.text))
            return false;
        self->ident = (struct slice_option){true, token.text};
    } else if (token.kind == CSS_NUMBER && token.is_integer && token.int_value != 0 && !self->number.some) {
        self->number = (struct i32_option){true, token.int_value};
    } else {
        return false;
    }
    return true;
}

// grid.rs:860-884
struct grid_line_option placement_part_finish(struct placement_part self) {
    if (self.ident.some && slice_is(self.ident.value, "auto")) {
        if (self.span || self.number.some)
            return (struct grid_line_option){};
        return (struct grid_line_option){true, {.kind = GRID_LINE_AUTO}};
    }
    int32_t number = self.number.some ? self.number.value : 0;
    if (self.span) {
        if (number < 0 || number > UINT16_MAX)
            return (struct grid_line_option){};
        uint16_t count = (uint16_t)number;
        if (count > MAX_GRID_TRACKS)
            return (struct grid_line_option){};
        if (!self.ident.some) {
            if (count == 0)
                return (struct grid_line_option){};
            return (struct grid_line_option){true, {.kind = GRID_LINE_SPAN, .span = count}};
        }
        return (struct grid_line_option){
            true, {.kind = GRID_LINE_NAMED_SPAN, .named_span = {.name = self.ident.value, .count = count}}};
    }
    if (grid_line_magnitude(number) > MAX_GRID_TRACKS)
        return (struct grid_line_option){};
    if (!self.ident.some) {
        if (number == 0)
            return (struct grid_line_option){};
        return (struct grid_line_option){true, {.kind = GRID_LINE_LINE, .line = (int16_t)number}};
    }
    return (struct grid_line_option){
        true,
        {.kind = GRID_LINE_NAMED_LINE, .named_line = {.name = self.ident.value, .line = (int16_t)number}}};
}

// grid.rs:887-906
static struct grid_line_grid_line_option_pair_option grid_placement_tokens(struct slice text) {
    struct css_parser parser = css_parser_new(text);
    struct placement_part parts[2] = {};
    uint32_t side = 0;
    while (!css_is_exhausted(&parser)) {
        struct css_token token = {};
        struct css_error error = {};
        if (!css_next(&parser, &token, &error))
            return (struct grid_line_grid_line_option_pair_option){};
        if (token.kind == CSS_DELIM && token.delim == '/') {
            if (side != 0 || !placement_part_finish_ref(&parts[0]))
                return (struct grid_line_grid_line_option_pair_option){};
            side = 1;
        } else if (!placement_part_push(&parts[side], token)) {
            return (struct grid_line_grid_line_option_pair_option){};
        }
    }
    struct grid_line_option end = {};
    if (side == 1) {
        end = placement_part_finish(parts[1]);
        if (!end.some)
            return (struct grid_line_grid_line_option_pair_option){};
    }
    struct grid_line_option start = placement_part_finish(parts[0]);
    if (!start.some)
        return (struct grid_line_grid_line_option_pair_option){};
    return (struct grid_line_grid_line_option_pair_option){true, {start.value, end}};
}

// grid.rs:909-911
static bool placement_part_finish_ref(const struct placement_part *self) {
    return self->span || self->number.some || self->ident.some;
}

// grid.rs:914-926
bool grid_set_dynamic(struct style_props *style, enum generated_style_id id, const struct style_value *value,
                      struct style_value_error *error) {
#if EXACT_WASM
    if (!GRID_LINKED.some) {
        *error = (struct style_value_error){.kind = STYLE_VALUE_ERROR_UNSUPPORTED, .unsupported = {id}};
        return false;
    }
    return GRID_LINKED.value.set_dynamic(style, id, value, error);
#else
    return grid_check_set_dynamic(style, id, value, error);
#endif
}

#if !EXACT_WASM
// grid.rs:928-963
static bool grid_check_set_dynamic(struct style_props *style, enum generated_style_id id,
                                   const struct style_value *value, struct style_value_error *error) {
    switch (id) {
    case GENERATED_STYLE_ID_GRID_AUTO_FLOW: {
        struct slice text;
        TRY(style_value_text(value, id, &text, error));
        struct grid_auto_flow_option flow = grid_check_auto_flow(text);
        if (!flow.some) {
            *error = (struct style_value_error){.kind = STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE,
                                                .unknown_enum_value = {id}};
            return false;
        }
        style_props_deref_mut(style)->grid_auto_flow = flow.value;
        break;
    }
    case GENERATED_STYLE_ID_GRID_TEMPLATE_COLUMNS:
    case GENERATED_STYLE_ID_GRID_TEMPLATE_ROWS: {
        struct slice css;
        TRY(style_value_css_text(value, id, &css, error));
        struct grid_tracks_option parsed = grid_tracks_check(css, false);
        if (!parsed.some) {
            *error = (struct style_value_error){.kind = STYLE_VALUE_ERROR_BAD_GRID_TRACKS,
                                                .bad_grid_tracks = {id}};
            return false;
        }
        if (id == GENERATED_STYLE_ID_GRID_TEMPLATE_COLUMNS)
            rare_deref_mut(&style_props_deref_mut(style)->rare)->grid_template_columns = parsed.value;
        else
            rare_deref_mut(&style_props_deref_mut(style)->rare)->grid_template_rows = parsed.value;
        break;
    }
    case GENERATED_STYLE_ID_GRID_COLUMN:
    case GENERATED_STYLE_ID_GRID_ROW: {
        struct slice css;
        TRY(style_value_css_text(value, id, &css, error));
        struct grid_placement_option parsed = grid_placement_check(css);
        if (!parsed.some) {
            *error = (struct style_value_error){.kind = STYLE_VALUE_ERROR_BAD_GRID_PLACEMENT,
                                                .bad_grid_placement = {id}};
            return false;
        }
        if (id == GENERATED_STYLE_ID_GRID_COLUMN)
            rare_deref_mut(&style_props_deref_mut(style)->rare)->grid_column = parsed.value;
        else
            rare_deref_mut(&style_props_deref_mut(style)->rare)->grid_row = parsed.value;
        break;
    }
    case GENERATED_STYLE_ID_JUSTIFY_ITEMS: {
        struct slice text;
        TRY(style_value_text(value, id, &text, error));
        struct justify_items_option items = grid_check_justify_items(text);
        if (!items.some) {
            *error = (struct style_value_error){.kind = STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE,
                                                .unknown_enum_value = {id}};
            return false;
        }
        style_props_deref_mut(style)->justify_items = items.value;
        break;
    }
    default:
        *error = (struct style_value_error){.kind = STYLE_VALUE_ERROR_UNSUPPORTED, .unsupported = {id}};
        return false;
    }
    return true;
}

#endif

// grid.rs:1045-1056
struct slice_list_option grid_parse_css_idents(struct slice text) {
    struct css_parser parser = css_parser_new(text);
    struct slice_list words = {};
    while (!css_is_exhausted(&parser)) {
        struct css_token token = {};
        struct css_error error = {};
        if (!css_next(&parser, &token, &error) || token.kind != CSS_IDENT)
            return (struct slice_list_option){};
        PUSH(&words, token.text);
    }
    if (!words.count)
        return (struct slice_list_option){};
    return (struct slice_list_option){true, words};
}

#if !EXACT_WASM
// grid.rs:1058-1075
static struct grid_auto_flow_option grid_check_auto_flow(struct slice text) {
    struct slice_list_option parsed = grid_parse_css_idents(text);
    if (!parsed.some)
        return (struct grid_auto_flow_option){};
    struct slice_list words = parsed.value;
    EACH (word, words)
        *word = slice_ascii_lower(*word);
    if (words.count == 1) {
        struct slice word = words.at[0];
        if (slice_is(word, "row"))
            return (struct grid_auto_flow_option){true, GRID_AUTO_FLOW_ROW};
        if (slice_is(word, "column"))
            return (struct grid_auto_flow_option){true, GRID_AUTO_FLOW_COLUMN};
        if (slice_is(word, "dense"))
            return (struct grid_auto_flow_option){true, GRID_AUTO_FLOW_DENSE};
    } else if (words.count == 2) {
        struct slice a = words.at[0], b = words.at[1];
        if ((slice_is(a, "row") && slice_is(b, "dense")) || (slice_is(a, "dense") && slice_is(b, "row")))
            return (struct grid_auto_flow_option){true, GRID_AUTO_FLOW_ROW_DENSE};
        if ((slice_is(a, "column") && slice_is(b, "dense"))
            || (slice_is(a, "dense") && slice_is(b, "column")))
            return (struct grid_auto_flow_option){true, GRID_AUTO_FLOW_COLUMN_DENSE};
    }
    return (struct grid_auto_flow_option){};
}

// grid.rs:1077-1087
static struct justify_items_option grid_check_justify_items(struct slice text) {
    struct slice_list_option parsed = grid_parse_css_idents(text);
    if (!parsed.some)
        return (struct justify_items_option){};
    EACH (word, parsed.value)
        *word = slice_ascii_lower(*word);
    struct slice value = slice_join(parsed.value, TEXT(" "));
    if (slice_is(value, "first baseline"))
        value = TEXT("baseline");
    return justify_items_from_name(value);
}
#endif
