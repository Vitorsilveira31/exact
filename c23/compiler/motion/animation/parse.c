// motion/src/animation/parse.rs
#include "../motion.h"

static const struct slice LONGHANDS_1[] = {
    TEXT("animation-name"),      TEXT("animation-duration"),        TEXT("animation-timing-function"),
    TEXT("animation-delay"),     TEXT("animation-iteration-count"), TEXT("animation-direction"),
    TEXT("animation-fill-mode"), TEXT("animation-play-state"),
};
const struct slice_list LONGHANDS = {(void *)LONGHANDS_1, 8, 0};

static struct slice animations_css_named(const struct animations *self,
                                         struct slice (*name)(void *context, const struct animation *),
                                         void *context);

// parse.rs:31-34
const struct grammars GRAMMARS = {animations_grammar_false, keyframes_grammar};

static bool refuse_shape(struct slice message, struct parse_error *error) {
    *error = (struct parse_error){.kind = PARSE_ERROR_BAD_SHAPE, .bad_shape = message};
    return false;
}

static bool refuse_value(struct slice message, struct parse_error *error) {
    *error = (struct parse_error){.kind = PARSE_ERROR_BAD_VALUE, .bad_value = message};
    return false;
}

static bool refuse_time(struct slice text, struct parse_error *error) {
    *error = (struct parse_error){.kind = PARSE_ERROR_BAD_TIME, .bad_time = text};
    return false;
}

static bool refuse_invalid(struct animation_error invalid, struct parse_error *error) {
    *error = (struct parse_error){.kind = PARSE_ERROR_INVALID_ANIMATION, .invalid_animation = invalid};
    return false;
}

// parse.rs:70-72
bool animations_parse(struct slice text, struct animations *out, struct parse_error *error) {
    return GRAMMARS.animations(text, out, error);
}

// parse.rs:76-78
bool animations_parse_for_longhands(struct slice text, struct animations *out, struct parse_error *error) {
    return animations_grammar_true(text, out, error);
}

// parse.rs:80-139
static bool animations_grammar(struct slice text, bool keep_unnamed, struct animations *out,
                               struct parse_error *error) {
    text = slice_trim(text);
    if (!text.length || slice_equal_ignore_case(text, TEXT("none"))) {
        *out = ANIMATIONS_NONE;
        return true;
    }
    struct animation_list items = {};
    struct slice_list decls = word_split_top_level(text, ',');
    EACH (decl_text, decls) {
        struct slice decl = slice_trim(*decl_text);
        struct slice parts[8];
        uint32_t nparts = 0;
        struct slice_list words = word_split_top_level(decl, ' ');
        for (uint32_t w = 0; w < words.count; w++) {
            if (!words.at[w].length)
                continue;
            if (nparts == 8)
                return refuse_shape(
                    format("`{}` has more than eight parts: an animation is a name, a duration, an "
                           "easing, a delay, an iteration count, a direction, a fill mode and a play "
                           "state",
                           decl),
                    error);
            parts[nparts++] = words.at[w];
        }
        if (nparts == 0)
            return refuse_shape(format("`{}` has an empty entry: each comma separates two animations", text),
                                error);
        struct animation a = animation_default();
        struct parse_slots slots = {};
        for (uint32_t i = 0; i < nparts; i++) {
            struct slice part = parts[i];
            bool delay = slots.times > 0;
            struct parse_role_option role = parse_slots_take(&slots, part);
            if (!role.some) {
                struct parse_error ignored = {};
                double seconds;
                if (parse_time(part, &seconds, &ignored))
                    return refuse_shape(
                        format("`{}` has a third time: an animation takes a duration, then a delay", decl),
                        error);
                if (word_time_like(part))
                    return refuse_time(part, error);
                return refuse_shape(parse_left_over(part, decl, a.name), error);
            }
            switch (role.value) {
            case PARSE_ROLE_TIME: {
                double seconds;
                TRY(parse_time(part, &seconds, error));
                if (delay)
                    a.delay = seconds;
                else
                    a.duration = seconds;
                break;
            }
            case PARSE_ROLE_EASING: {
                struct easing timing = {};
                TRY(parse_easing_only(part, &timing, error));
                a.easing = timing;
                break;
            }
            case PARSE_ROLE_COUNT:
                a.iterations = parse_count(part).value;
                break;
            case PARSE_ROLE_DIRECTION:
                a.direction = parse_direction(part).value;
                break;
            case PARSE_ROLE_FILL:
                a.fill = parse_fill(part).value;
                break;
            case PARSE_ROLE_PLAY:
                a.paused = parse_play_state(part).value;
                break;
            case PARSE_ROLE_NAME:
                a.name = parse_held_name(part);
                break;
            }
        }
        struct animation_error invalid = {};
        if (!animation_validate(&a, &invalid))
            return refuse_invalid(invalid, error);
        if (!slots.named || slice_is(a.name, "none")) {
            if (!keep_unnamed)
                continue;
            a.name = TEXT("none");
        }
        PUSH(&items, a);
    }
    if (items.count > MAX_ANIMATIONS)
        return refuse_invalid((struct animation_error){.kind = ANIMATION_ERROR_TOO_MANY}, error);
    *out = (struct animations){items};
    return true;
}

// parse.rs:80-139
bool animations_grammar_false(struct slice text, struct animations *out, struct parse_error *error) {
    return animations_grammar(text, false, out, error);
}

// parse.rs:80-139
bool animations_grammar_true(struct slice text, struct animations *out, struct parse_error *error) {
    return animations_grammar(text, true, out, error);
}

// The name an entry holds, for `Animations::css`.
static struct slice animation_own_name(void *, const struct animation *a) {
    return a->name;
}

// parse.rs:163-165
struct slice animations_css(const struct animations *self) {
    return animations_css_named(self, animation_own_name, nullptr);
}

// parse.rs:169-196
// `Animations::css`, each entry naming the rule `name` gives it (a host's variant of a rule,
// say).
static struct slice animations_css_named(const struct animations *self,
                                         struct slice (*name)(void *context, const struct animation *),
                                         void *context) {
    if (!self->value.count)
        return TEXT("none");
    struct builder b = {};
    for (uint32_t i = 0; i < self->value.count; i++) {
        const struct animation *a = &self->value.at[i];
        if (i > 0)
            put(&b, TEXT(", "));
        shortest_put(&b, (struct shortest){a->duration});
        put(&b, TEXT("s "));
        parse_write_easing_css(&b, &a->easing);
        put(&b, TEXT(" "));
        shortest_put(&b, (struct shortest){a->delay});
        put(&b, TEXT("s "));
        if (isinf(a->iterations))
            put(&b, TEXT("infinite"));
        else
            shortest_put(&b, (struct shortest){a->iterations});
        put_format(&b, " {} {} {} ", animation_direction_name(a->direction), fill_mode_name(a->fill),
                   a->paused ? "paused" : "running");
        parse_write_css_ident(&b, name(context, a));
    }
    return built(&b);
}

static struct slice longhand_message(struct slice name, struct slice value) {
    if (slice_is(name, "animation-name"))
        return format(
            "`{}` is not a keyframes name: a name is an identifier other than `initial`, `inherit`, "
            "`unset`, `revert`, `revert-layer` and `default`, or a quoted string",
            value);
    if (slice_is(name, "animation-iteration-count"))
        return format("`{}` is not an iteration count: a number 0 or more, or `infinite`", value);
    if (slice_is(name, "animation-direction"))
        return format("`{}` is not a direction: normal, reverse, alternate or alternate-reverse", value);
    if (slice_is(name, "animation-fill-mode"))
        return format("`{}` is not a fill mode: none, forwards, backwards or both", value);
    if (slice_is(name, "animation-play-state"))
        return format("`{}` is not a play state: running or paused", value);
    return format("`{}` is not an animation longhand", name);
}

// parse.rs:213-237
bool animation_set_longhand(struct animation *self, struct slice name, struct slice value,
                            struct parse_error *error) {
    value = slice_trim(value);
    if (slice_is(name, "animation-name") && parse_is_name(value)) {
        self->name = parse_held_name(value);
    } else if (slice_is(name, "animation-duration")) {
        double seconds;
        TRY(parse_time(value, &seconds, error));
        self->duration = seconds;
    } else if (slice_is(name, "animation-delay")) {
        double seconds;
        TRY(parse_time(value, &seconds, error));
        self->delay = seconds;
    } else if (slice_is(name, "animation-timing-function")) {
        struct easing timing = {};
        TRY(parse_easing_only(value, &timing, error));
        self->easing = timing;
    } else if (slice_is(name, "animation-iteration-count")) {
        struct f64_option n = parse_count(value);
        if (!n.some)
            return refuse_value(longhand_message(name, value), error);
        self->iterations = n.value;
    } else if (slice_is(name, "animation-direction")) {
        struct animation_direction_option direction = parse_direction(value);
        if (!direction.some)
            return refuse_value(longhand_message(name, value), error);
        self->direction = direction.value;
    } else if (slice_is(name, "animation-fill-mode")) {
        struct fill_mode_option fill = parse_fill(value);
        if (!fill.some)
            return refuse_value(longhand_message(name, value), error);
        self->fill = fill.value;
    } else if (slice_is(name, "animation-play-state")) {
        struct bool_option paused = parse_play_state(value);
        if (!paused.some)
            return refuse_value(longhand_message(name, value), error);
        self->paused = paused.value;
    } else {
        return refuse_value(longhand_message(name, value), error);
    }
    struct animation_error invalid = {};
    if (!animation_validate(self, &invalid))
        return refuse_invalid(invalid, error);
    return true;
}

// parse.rs:242-244
bool keyframes_is_scale_pair(struct slice value) {
    struct motion_property_value v = {};
    struct parse_error ignored = {};
    return parse_keyframe_value(PROPERTY_PROPERTY_SCALE, value, &v, &ignored) && v.x != v.y;
}

// parse.rs:250-252
bool keyframes_parse(struct slice text, struct keyframes *out, struct parse_error *error) {
    return GRAMMARS.keyframes(text, out, error);
}

// The triples of one declaration's values, in order.
static struct property_property_motion_property_value_motion_property_value_option_triple_list
keyframe_triples(struct parsed_values *declared) {
    switch (declared->kind) {
    case PARSED_VALUES_ONE:
        return (struct property_property_motion_property_value_motion_property_value_option_triple_list){
            declared->one.at, 1, 1};
    case PARSED_VALUES_TWO:
        return (struct property_property_motion_property_value_motion_property_value_option_triple_list){
            declared->two.at, 2, 2};
    case PARSED_VALUES_MANY:
        return declared->many;
    }
    UNREACHABLE("parsed values have no kind");
}

// Orders offsets as `f64::total_cmp` does; offsets are finite, and -0 sorts before +0.
static int keyframe_offset_order(const void *a, const void *b) {
    double x = ((const struct animation_keyframe *)a)->offset;
    double y = ((const struct animation_keyframe *)b)->offset;
    if (x != y)
        return x < y ? -1 : 1;
    if (signbit(x) == signbit(y))
        return 0;
    return signbit(x) ? -1 : 1;
}

static const struct slice FRAME_KEYWORDS_1[] = {TEXT("from"), TEXT("to")};
static const struct slice_list FRAME_KEYWORDS = {(void *)FRAME_KEYWORDS_1, 2, 0};

// parse.rs:254-386
bool keyframes_grammar(struct slice text, struct keyframes *out, struct parse_error *error) {
    struct animation_keyframe_list frames = {};
    struct slice rest = slice_trim(text);
    while (rest.length) {
        uint32_t open = slice_find(rest, TEXT("{"), 0);
        if (open == NONE)
            return refuse_shape(
                format("`{}` has no `{{`: a keyframe is its selectors, then `{{property: value; …}}`", rest),
                error);
        uint32_t close_after_open = slice_find(slice_from(rest, open), TEXT("}"), 0);
        if (close_after_open == NONE)
            return refuse_shape(format("`{}` has no closing `}}`", rest), error);
        uint32_t close = open + close_after_open;
        struct slice selectors = slice_to(rest, open);
        struct slice body = slice_range(rest, open + 1, close);
        struct easing_option easing_here = {};
        struct property_property_motion_property_value_pair_list values = {};
        struct property_property_motion_property_value_pair_list dark = {};
        struct transform_list_option transform = {};
        struct slice_list declarations = word_split_top_level(body, ';');
        for (uint32_t d = 0; d < declarations.count; d++) {
            struct slice decl = slice_trim(declarations.at[d]);
            if (!decl.length)
                continue;
            struct slice name = {};
            struct slice value = {};
            if (!slice_split_once(decl, TEXT(":"), &name, &value))
                return refuse_shape(format("`{}` in a keyframe is not `property: value`", decl), error);
            name = slice_trim(name);
            value = slice_trim(value);
            if (slice_is(name, "animation-timing-function")) {
                struct easing timing = {};
                TRY(parse_easing_only(value, &timing, error));
                easing_here = (struct easing_option){true, timing};
                continue;
            }
            if (slice_is(name, "transform")) {
                struct transform_list_option list = transform_list_parse(value);
                if (!list.some)
                    return refuse_value(format("`{}` is not a value `transform` takes", value), error);
                transform = list;
                continue;
            }
            struct property_property_option found = property_property_from_name(name);
            if (!found.some || found.value == PROPERTY_PROPERTY_HEIGHT)
                return refuse_value(format("`{}` is not a property keyframes animate", name), error);
            struct parsed_values declared = {};
            TRY(parse_keyframe_values(found.value, value, &declared, error));
            struct property_property_motion_property_value_motion_property_value_option_triple_list triples =
                keyframe_triples(&declared);
            // A later declaration replaces the whole value: every axis of a `font-variation-settings`,
            // both halves of a shadow.
            EACH (triple, triples) {
                RETAIN(kept, &values, kept->first != triple->first);
                RETAIN(kept, &dark, kept->first != triple->first);
            }
            EACH (triple, triples) {
                PUSH(&values, {triple->first, triple->second});
                if (triple->third.some)
                    PUSH(&dark, {triple->first, triple->third.value});
            }
        }
        struct slice_list selector_list = slice_split(selectors, TEXT(","));
        for (uint32_t s = 0; s < selector_list.count; s++) {
            struct slice selector = slice_trim(selector_list.at[s]);
            bool is_last = s + 1 == selector_list.count;
            double offset = 0.0;
            struct slice_option keyword = word_keyword(selector, FRAME_KEYWORDS);
            if (keyword.some) {
                offset = slice_is(keyword.value, "from") ? 0.0 : 1.0;
            } else {
                struct slice number_text = {};
                struct f64_option n = {};
                if (slice_strip_suffix(selector, TEXT("%"), &number_text))
                    n = word_number(number_text);
                if (!n.some || !(n.value >= 0.0 && n.value <= 100.0))
                    return refuse_shape(
                        format("`{}` is not a keyframe selector: `from`, `to` or a percentage from 0% "
                               "to 100%",
                               selector),
                        error);
                offset = n.value / 100.0;
            }
            struct animation_keyframe *frame = nullptr;
            EACH (candidate, frames) {
                if (candidate->offset == offset && easing_option_equal(candidate->easing, easing_here)) {
                    frame = candidate;
                    break;
                }
            }
            if (frame) {
                EACH (p, values) {
                    RETAIN(q, &frame->values, q->first != p->first);
                    RETAIN(q, &frame->dark, q->first != p->first);
                }
                EXTEND(&frame->values, values);
                EXTEND(&frame->dark, dark);
                if (transform.some)
                    frame->transform = transform_list_option_clone(transform);
            } else if (is_last) {
                PUSH(&frames, ((struct animation_keyframe){
                                  .offset = offset,
                                  .easing = TAKE(&easing_here),
                                  .values = TAKE(&values),
                                  .dark = TAKE(&dark),
                                  .transform = TAKE(&transform),
                              }));
            } else {
                PUSH(&frames, ((struct animation_keyframe){
                                  .offset = offset,
                                  .easing = easing_option_clone(easing_here),
                                  .values = COPY(values),
                                  .dark = COPY(dark),
                                  .transform = transform_list_option_clone(transform),
                              }));
            }
        }
        rest = slice_trim_start(slice_from(rest, close + 1));
    }
    SORT(&frames, keyframe_offset_order);
    struct keyframes keyframes = {frames};
    struct animation_error invalid = {};
    if (!keyframes_validate(&keyframes, &invalid))
        return refuse_invalid(invalid, error);
    *out = keyframes;
    return true;
}
