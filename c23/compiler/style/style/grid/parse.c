// kernel/style/src/style/grid/parse.rs
#include "../../style.h"

static const struct slice MATH_1[] = {TEXT("calc"), TEXT("min"), TEXT("max"), TEXT("clamp")};
static const struct slice_list MATH = {(void *)MATH_1, 4, 0};

static bool parse_try_parse_line_names(struct css_parser *parser, struct slice_list *out,
                                       struct css_error *error);
static bool parse_track_list_grid_track(struct css_parser *parser,
                                        bool (*item)(void *context, struct css_parser *,
                                                     struct grid_track *out, struct css_error *error),
                                        void *context, struct grid_track_list_slice_list_list_pair *out,
                                        struct css_error *error);
static bool parse_track_list_grid_track_component(struct css_parser *parser,
                                                  bool (*item)(void *context, struct css_parser *,
                                                               struct grid_track_component *out,
                                                               struct css_error *error),
                                                  void *context,
                                                  struct grid_track_component_list_slice_list_list_pair *out,
                                                  struct css_error *error);
static bool parse_repeat_count(struct css_parser *parser, struct grid_repeat_count *out,
                               struct css_error *error);
static bool parse_component_false(struct css_parser *parser, struct grid_track_component *out,
                                  struct css_error *error);
static bool parse_component_true(struct css_parser *parser, struct grid_track_component *out,
                                 struct css_error *error);
static bool parse_min_false(struct css_parser *parser, struct grid_track_min *out, struct css_error *error);
static bool parse_min_true(struct css_parser *parser, struct grid_track_min *out, struct css_error *error);
static bool parse_max_false(struct css_parser *parser, struct grid_track_max *out, struct css_error *error);
static bool parse_max_true(struct css_parser *parser, struct grid_track_max *out, struct css_error *error);
static bool parse_track_false(struct css_parser *parser, struct grid_track *out, struct css_error *error);
static bool parse_track_true(struct css_parser *parser, struct grid_track *out, struct css_error *error);
bool parse_calculation_false(struct css_parser *p, struct calc_comparison *out, struct css_error *error);
bool parse_calculation_true(struct css_parser *p, struct calc_comparison *out, struct css_error *error);

// The bodies below take `canonical`, the Rust const generic. The `_true` and `_false` functions pass
// it, and a call picks one of the two with `canonical ? _true : _false`.
static struct parsed_tracks_option parse_template(struct slice text, bool canonical);
static bool track_item(void *context, struct css_parser *parser, struct grid_track *out,
                       struct css_error *error);
static bool component_item(void *context, struct css_parser *parser, struct grid_track_component *out,
                           struct css_error *error);
static struct slice_list line_names_or_empty(struct css_parser *parser);
static bool parse_line_names(struct css_parser *parser, struct slice_list *out, struct css_error *error);
static bool parse_repeat_body(struct css_parser *parser, bool canonical, struct grid_track_component *out,
                              struct css_error *error);
static bool parse_component_of(struct css_parser *parser, bool canonical, struct grid_track_component *out,
                               struct css_error *error);
static bool parse_min_of(struct css_parser *parser, bool canonical, struct grid_track_min *out,
                         struct css_error *error);
static bool parse_max_of(struct css_parser *parser, bool canonical, struct grid_track_max *out,
                         struct css_error *error);
static bool parse_track_of(struct css_parser *parser, bool canonical, struct grid_track *out,
                           struct css_error *error);
static bool parse_fit_content(struct css_parser *parser, struct grid_track *out, struct css_error *error);
static bool parse_fit_content_block(struct css_parser *parser, struct grid_track *out,
                                    struct css_error *error);
static bool parse_calculation_of(struct css_parser *p, bool canonical, struct calc_comparison *out,
                                 struct css_error *error);
static bool try_function(struct css_parser *parser, struct slice name);
static bool try_calculation(struct css_parser *parser, bool canonical, struct calc_comparison *out);
static bool is_math_function(struct slice name);
static bool custom_error(struct slice why, struct css_error *error);

// parse.rs:13-19
struct parsed_tracks_option parse_tracks(struct slice text, bool canonical) {
    if (canonical)
        return parse_template_true(text);
    return parse_template_false(text);
}

// parse.rs:21-28
struct parsed_tracks_option parse_template_false(struct slice text) {
    return parse_template(text, false);
}

// parse.rs:21-28
struct parsed_tracks_option parse_template_true(struct slice text) {
    return parse_template(text, true);
}

// parse.rs:21-28
static struct parsed_tracks_option parse_template(struct slice text, bool canonical) {
    struct css_parser parser = css_parser_new(text);
    struct grid_track_component_list_slice_list_list_pair list = {};
    struct css_error error = {};
    // `parse_entirely`: the list, then the end of the text.
    if (!parse_track_list_grid_track_component(&parser, component_item, &canonical, &list, &error))
        return (struct parsed_tracks_option){};
    if (!css_expect_exhausted(&parser, &error))
        return (struct parsed_tracks_option){};
    return (struct parsed_tracks_option){true, {list.first, list.second}};
}

// parse.rs:30-41
static bool parse_try_parse_line_names(struct css_parser *parser, struct slice_list *out,
                                       struct css_error *error) {
    struct css_state start = css_state(parser);
    struct slice_list names = {};
    bool ok = css_expect_square_bracket_block(parser, error);
    if (ok) {
        struct css_parser inner = css_enter(parser);
        ok = css_leave(parser, &inner, parse_line_names(&inner, &names, error), error);
    }
    if (!ok) {
        css_reset(parser, start);
        return false;
    }
    *out = names;
    return true;
}

// The identifiers of a `[…]` block, in order.
static bool parse_line_names(struct css_parser *parser, struct slice_list *out, struct css_error *error) {
    while (!css_is_exhausted(parser)) {
        struct slice name;
        if (!css_expect_ident(parser, &name, error))
            return false;
        PUSH(out, name);
    }
    return true;
}

// `try_parse_line_names(parser).unwrap_or_default()`
static struct slice_list line_names_or_empty(struct css_parser *parser) {
    struct slice_list names = {};
    struct css_error ignored = {};
    return parse_try_parse_line_names(parser, &names, &ignored) ? names : (struct slice_list){};
}

// parse.rs:43-57
static bool parse_track_list_grid_track(struct css_parser *parser,
                                        bool (*item)(void *context, struct css_parser *,
                                                     struct grid_track *out, struct css_error *error),
                                        void *context, struct grid_track_list_slice_list_list_pair *out,
                                        struct css_error *error) {
    struct grid_track_list tracks = {};
    struct slice_list_list line_names = {};
    PUSH(&line_names, line_names_or_empty(parser));
    while (!css_is_exhausted(parser)) {
        struct grid_track track;
        if (!item(context, parser, &track, error))
            return false;
        PUSH(&tracks, track);
        PUSH(&line_names, line_names_or_empty(parser));
    }
    if (!tracks.count) {
        *error = css_end_of_input();
        return false;
    }
    *out = (struct grid_track_list_slice_list_list_pair){tracks, line_names};
    return true;
}

// parse.rs:43-57
static bool parse_track_list_grid_track_component(struct css_parser *parser,
                                                  bool (*item)(void *context, struct css_parser *,
                                                               struct grid_track_component *out,
                                                               struct css_error *error),
                                                  void *context,
                                                  struct grid_track_component_list_slice_list_list_pair *out,
                                                  struct css_error *error) {
    struct grid_track_component_list tracks = {};
    struct slice_list_list line_names = {};
    PUSH(&line_names, line_names_or_empty(parser));
    while (!css_is_exhausted(parser)) {
        struct grid_track_component component;
        if (!item(context, parser, &component, error))
            return false;
        PUSH(&tracks, component);
        PUSH(&line_names, line_names_or_empty(parser));
    }
    if (!tracks.count) {
        *error = css_end_of_input();
        return false;
    }
    *out = (struct grid_track_component_list_slice_list_list_pair){tracks, line_names};
    return true;
}

// The item of a track list of `GridTrack`s, with `canonical` in the context.
static bool track_item(void *context, struct css_parser *parser, struct grid_track *out,
                       struct css_error *error) {
    bool canonical = *(const bool *)context;
    return (canonical ? parse_track_true : parse_track_false)(parser, out, error);
}

// The item of a track list of `GridTrackComponent`s, with `canonical` in the context.
static bool component_item(void *context, struct css_parser *parser, struct grid_track_component *out,
                           struct css_error *error) {
    bool canonical = *(const bool *)context;
    return (canonical ? parse_component_true : parse_component_false)(parser, out, error);
}

// parse.rs:59-75
static bool parse_repeat_count(struct css_parser *parser, struct grid_repeat_count *out,
                               struct css_error *error) {
    struct css_token token;
    if (!css_next(parser, &token, error))
        return false;
    if (token.kind == CSS_NUMBER && token.is_integer && token.int_value > 0) {
        *out = (struct grid_repeat_count){
            GRID_REPEAT_COUNT_COUNT,
            .count = (uint16_t)(token.int_value > UINT16_MAX ? UINT16_MAX : token.int_value),
        };
    } else if (token.kind == CSS_IDENT && slice_equal_ignore_case(token.text, TEXT("auto-fit"))) {
        *out = (struct grid_repeat_count){GRID_REPEAT_COUNT_AUTO_FIT};
    } else if (token.kind == CSS_IDENT && slice_equal_ignore_case(token.text, TEXT("auto-fill"))) {
        *out = (struct grid_repeat_count){GRID_REPEAT_COUNT_AUTO_FILL};
    } else {
        *error = css_unexpected(token);
        return false;
    }
    return true;
}

// The contents of `repeat(…)`: the count, a comma and the track list.
static bool parse_repeat_body(struct css_parser *parser, bool canonical, struct grid_track_component *out,
                              struct css_error *error) {
    struct grid_repeat_count count;
    if (!parse_repeat_count(parser, &count, error) || !css_expect_comma(parser, error))
        return false;
    struct grid_track_list_slice_list_list_pair tracks = {};
    if (!parse_track_list_grid_track(parser, track_item, &canonical, &tracks, error))
        return false;
    struct grid_repeat repeat = {.count = count, .tracks = tracks.first, .line_names = tracks.second};
    *out = (struct grid_track_component){GRID_TRACK_COMPONENT_REPEAT, .repeat = repeat};
    return true;
}

// parse.rs:77-96
static bool parse_component_of(struct css_parser *parser, bool canonical, struct grid_track_component *out,
                               struct css_error *error) {
    if (try_function(parser, TEXT("repeat"))) {
        struct css_parser inner = css_enter(parser);
        struct grid_track_component repeat = {};
        if (!css_leave(parser, &inner, parse_repeat_body(&inner, canonical, &repeat, error), error))
            return false;
        *out = repeat;
        return true;
    }
    struct grid_track track;
    if (!(canonical ? parse_track_true : parse_track_false)(parser, &track, error))
        return false;
    *out = (struct grid_track_component){GRID_TRACK_COMPONENT_SINGLE, .single = track};
    return true;
}

// parse.rs:77-96
static bool parse_component_false(struct css_parser *parser, struct grid_track_component *out,
                                  struct css_error *error) {
    return parse_component_of(parser, false, out, error);
}

// parse.rs:77-96
static bool parse_component_true(struct css_parser *parser, struct grid_track_component *out,
                                 struct css_error *error) {
    return parse_component_of(parser, true, out, error);
}

// parse.rs:98-119
static bool parse_min_of(struct css_parser *parser, bool canonical, struct grid_track_min *out,
                         struct css_error *error) {
    struct calc_comparison calc;
    if (try_calculation(parser, canonical, &calc)) {
        *out = (struct grid_track_min){GRID_TRACK_MIN_CALC, .calc = calc};
        return true;
    }
    struct css_token token;
    if (!css_next(parser, &token, error))
        return false;
    if (token.kind == CSS_NUMBER && token.value == 0.0f)
        *out = (struct grid_track_min){GRID_TRACK_MIN_POINTS, .points = 0.0f};
    else if (token.kind == CSS_PERCENTAGE)
        *out = (struct grid_track_min){GRID_TRACK_MIN_PERCENT, .percent = token.value * 100.0f};
    else if (token.kind == CSS_DIMENSION && slice_equal_ignore_case(token.text, TEXT("px")))
        *out = (struct grid_track_min){GRID_TRACK_MIN_POINTS, .points = token.value};
    else if (token.kind == CSS_IDENT && slice_equal_ignore_case(token.text, TEXT("auto")))
        *out = (struct grid_track_min){GRID_TRACK_MIN_AUTO};
    else if (token.kind == CSS_IDENT && slice_equal_ignore_case(token.text, TEXT("min-content")))
        *out = (struct grid_track_min){GRID_TRACK_MIN_MIN_CONTENT};
    else if (token.kind == CSS_IDENT && slice_equal_ignore_case(token.text, TEXT("max-content")))
        *out = (struct grid_track_min){GRID_TRACK_MIN_MAX_CONTENT};
    else {
        *error = css_unexpected(token);
        return false;
    }
    return true;
}

// parse.rs:98-119
static bool parse_min_false(struct css_parser *parser, struct grid_track_min *out, struct css_error *error) {
    return parse_min_of(parser, false, out, error);
}

// parse.rs:98-119
static bool parse_min_true(struct css_parser *parser, struct grid_track_min *out, struct css_error *error) {
    return parse_min_of(parser, true, out, error);
}

// parse.rs:121-147
static bool parse_max_of(struct css_parser *parser, bool canonical, struct grid_track_max *out,
                         struct css_error *error) {
    struct calc_comparison calc;
    if (try_calculation(parser, canonical, &calc)) {
        *out = (struct grid_track_max){GRID_TRACK_MAX_CALC, .calc = calc};
        return true;
    }
    struct css_token token;
    if (!css_next(parser, &token, error))
        return false;
    if (token.kind == CSS_NUMBER && token.value == 0.0f)
        *out = (struct grid_track_max){GRID_TRACK_MAX_POINTS, .points = 0.0f};
    else if (token.kind == CSS_PERCENTAGE)
        *out = (struct grid_track_max){GRID_TRACK_MAX_PERCENT, .percent = token.value * 100.0f};
    else if (token.kind == CSS_DIMENSION && slice_equal_ignore_case(token.text, TEXT("px")))
        *out = (struct grid_track_max){GRID_TRACK_MAX_POINTS, .points = token.value};
    else if (token.kind == CSS_DIMENSION && slice_equal_ignore_case(token.text, TEXT("fr"))
             && !signbit(token.value))
        *out = (struct grid_track_max){GRID_TRACK_MAX_FR, .fr = token.value};
    else if (token.kind == CSS_IDENT && slice_equal_ignore_case(token.text, TEXT("auto")))
        *out = (struct grid_track_max){GRID_TRACK_MAX_AUTO};
    else if (token.kind == CSS_IDENT && slice_equal_ignore_case(token.text, TEXT("min-content")))
        *out = (struct grid_track_max){GRID_TRACK_MAX_MIN_CONTENT};
    else if (token.kind == CSS_IDENT && slice_equal_ignore_case(token.text, TEXT("max-content")))
        *out = (struct grid_track_max){GRID_TRACK_MAX_MAX_CONTENT};
    else {
        *error = css_unexpected(token);
        return false;
    }
    return true;
}

// parse.rs:121-147
static bool parse_max_false(struct css_parser *parser, struct grid_track_max *out, struct css_error *error) {
    return parse_max_of(parser, false, out, error);
}

// parse.rs:121-147
static bool parse_max_true(struct css_parser *parser, struct grid_track_max *out, struct css_error *error) {
    return parse_max_of(parser, true, out, error);
}

// parse.rs:149-197
static bool parse_track_of(struct css_parser *parser, bool canonical, struct grid_track *out,
                           struct css_error *error) {
    if (try_function(parser, TEXT("minmax"))) {
        struct css_parser inner = css_enter(parser);
        struct grid_track_min minimum = {};
        struct grid_track_max maximum = {};
        bool ok = (canonical ? parse_min_true : parse_min_false)(&inner, &minimum, error)
                  && css_expect_comma(&inner, error)
                  && (canonical ? parse_max_true : parse_max_false)(&inner, &maximum, error);
        if (!css_leave(parser, &inner, ok, error))
            return false;
        *out = (struct grid_track){GRID_TRACK_MIN_MAX, .min_max = {minimum, maximum}};
        return true;
    }
    struct calc_comparison calc;
    if (try_calculation(parser, canonical, &calc)) {
        *out = (struct grid_track){GRID_TRACK_CALC, .calc = calc};
        return true;
    }
    struct css_token token;
    if (!css_next(parser, &token, error))
        return false;
    if (token.kind == CSS_NUMBER && token.value == 0.0f)
        *out = (struct grid_track){GRID_TRACK_POINTS, .points = 0.0f};
    else if (token.kind == CSS_PERCENTAGE)
        *out = (struct grid_track){GRID_TRACK_PERCENT, .percent = token.value * 100.0f};
    else if (token.kind == CSS_DIMENSION && slice_equal_ignore_case(token.text, TEXT("px")))
        *out = (struct grid_track){GRID_TRACK_POINTS, .points = token.value};
    else if (token.kind == CSS_DIMENSION && slice_equal_ignore_case(token.text, TEXT("fr"))
             && !signbit(token.value))
        *out = (struct grid_track){GRID_TRACK_FR, .fr = token.value};
    else if (token.kind == CSS_IDENT && slice_equal_ignore_case(token.text, TEXT("auto")))
        *out = (struct grid_track){GRID_TRACK_AUTO};
    else if (token.kind == CSS_IDENT && slice_equal_ignore_case(token.text, TEXT("min-content")))
        *out = (struct grid_track){GRID_TRACK_MIN_CONTENT};
    else if (token.kind == CSS_IDENT && slice_equal_ignore_case(token.text, TEXT("max-content")))
        *out = (struct grid_track){GRID_TRACK_MAX_CONTENT};
    else if (token.kind == CSS_FUNCTION && slice_equal_ignore_case(token.text, TEXT("fit-content")))
        return parse_fit_content_block(parser, out, error);
    else {
        *error = css_unexpected(token);
        return false;
    }
    return true;
}

// parse.rs:149-197
static bool parse_track_false(struct css_parser *parser, struct grid_track *out, struct css_error *error) {
    return parse_track_of(parser, false, out, error);
}

// parse.rs:149-197
static bool parse_track_true(struct css_parser *parser, struct grid_track *out, struct css_error *error) {
    return parse_track_of(parser, true, out, error);
}

// The block of `fit-content(…)`: one limit, then the end of the block.
static bool parse_fit_content_block(struct css_parser *parser, struct grid_track *out,
                                    struct css_error *error) {
    struct css_parser inner = css_enter(parser);
    struct grid_track fit = {};
    if (!css_leave(parser, &inner, parse_fit_content(&inner, &fit, error), error))
        return false;
    *out = fit;
    return true;
}

// The limit inside `fit-content(…)`: zero, a percentage or a length in px.
static bool parse_fit_content(struct css_parser *parser, struct grid_track *out, struct css_error *error) {
    struct css_token token;
    if (!css_next(parser, &token, error))
        return false;
    struct grid_fit_content fit;
    if (token.kind == CSS_NUMBER && token.value == 0.0f)
        fit = (struct grid_fit_content){GRID_FIT_CONTENT_POINTS, .points = 0.0f};
    else if (token.kind == CSS_PERCENTAGE)
        fit = (struct grid_fit_content){GRID_FIT_CONTENT_PERCENT, .percent = token.value * 100.0f};
    else if (token.kind == CSS_DIMENSION && slice_equal_ignore_case(token.text, TEXT("px")))
        fit = (struct grid_fit_content){GRID_FIT_CONTENT_POINTS, .points = token.value};
    else {
        *error = css_unexpected(token);
        return false;
    }
    *out = (struct grid_track){GRID_TRACK_FIT_CONTENT, .fit_content = fit};
    return true;
}

// `parser.try_parse(|p| p.expect_function_matching(name)).is_ok()`: on a miss the parser goes back.
static bool try_function(struct css_parser *parser, struct slice name) {
    struct css_state start = css_state(parser);
    struct css_error ignored = {};
    if (css_expect_function_matching(parser, name, &ignored))
        return true;
    css_reset(parser, start);
    return false;
}

// `parser.try_parse(calculation::<CANONICAL>)`: on a miss the parser goes back.
static bool try_calculation(struct css_parser *parser, bool canonical, struct calc_comparison *out) {
    struct css_state start = css_state(parser);
    struct css_error ignored = {};
    if ((canonical ? parse_calculation_true : parse_calculation_false)(parser, out, &ignored))
        return true;
    css_reset(parser, start);
    return false;
}

// Whether a function's name is one of MATH.
static bool is_math_function(struct slice name) {
    EACH (math, MATH) {
        if (slice_equal_ignore_case(name, *math))
            return true;
    }
    return false;
}

// `new_custom_error(why)`: a refusal whose reason is the text.
static bool custom_error(struct slice why, struct css_error *error) {
    *error = css_custom(BOX(why));
    return false;
}

// parse.rs:201-219
static bool parse_calculation_of(struct css_parser *p, bool canonical, struct calc_comparison *out,
                                 struct css_error *error) {
    size_t start = css_position(p);
    struct css_token token;
    if (!css_next(p, &token, error))
        return false;
    struct slice text;
    if (token.kind == CSS_DIMENSION && slice_equal_ignore_case(token.text, TEXT("rem"))) {
        // A `rem` length resolves with the root font size, as a calculation does
        text = format("calc({})", slice_trim(css_slice_from(p, start)));
    } else if (token.kind == CSS_FUNCTION && is_math_function(token.text)) {
        struct css_parser inner = css_enter(p);
        struct css_token skipped;
        struct css_error ignored = {};
        while (css_next_including_whitespace_and_comments(&inner, &skipped, &ignored)) {
        }
        if (!css_leave(p, &inner, true, error))
            return false;
        text = css_slice_from(p, start);
    } else {
        return custom_error(TEXT("expected a length calculation"), error);
    }
    struct calc_comparison_option parsed = parse_grid(text, canonical);
    if (!parsed.some)
        return custom_error(TEXT("expected a px, rem or % calculation"), error);
    *out = parsed.value;
    return true;
}

// parse.rs:201-219
bool parse_calculation_false(struct css_parser *p, struct calc_comparison *out, struct css_error *error) {
    return parse_calculation_of(p, false, out, error);
}

// parse.rs:201-219
bool parse_calculation_true(struct css_parser *p, struct calc_comparison *out, struct css_error *error) {
    return parse_calculation_of(p, true, out, error);
}
