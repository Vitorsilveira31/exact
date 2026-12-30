// contract/types/src/checks/sounds.rs
#include "../types.h"

#define SOUNDS_SET                                                                                           \
    TEXT("`setSounds(group=\"drag\", gain=0.5, playbackRate=1.2, pan=-0.3, ramp=20)` moves what sounds and " \
         "waits (in the group, when given) to the values given, by name: `gain=` (0–1), `playbackRate=` "    \
         "(0.25–4), `pan=` (−1–1), at least one of the three, each reached linearly over `ramp=` ms (20 if " \
         "left out)")
#define HAPTIC                                                                                               \
    TEXT("`haptic(kind)` plays \"selection\", \"impact-light\", \"impact-medium\", \"impact-heavy\", "       \
         "\"impact-soft\" or \"impact-rigid\", or an outcome, \"success\", \"warning\" or \"error\"; a "     \
         "press plays one of the first six at touch-down, with no round trip, by `-exact-press-haptic`")

static struct slice sounds_hits_form(const struct types_shapes *shapes);
static struct slice_option sounds_near_haptic(struct slice text);

// sounds.rs:19-22
// What `playSounds` takes, with a declaration under a name the app leaves free.
static struct slice sounds_hits_form(const struct types_shapes *shapes) {
    struct slice name = types_shapes_free_name(shapes, TEXT("Hit"));
    return format(
        "`playSounds(hits)` takes a list of a shape whose fields are, in order, `src: string`, "
        "`at: number`, `gain: number` and `group: string`, then optionally `playbackRate: number` and "
        "then `pan: number`, such as `type {} = {{ src: string, at: number, gain: number, group: string }}` "
        "and a list `{}[]`",
        name, name);
}

// sounds.rs:25-39
bool sounds_args(struct slice name, struct expr_list args, const struct types_scope *scope,
                 const struct types_shapes *shapes, struct syntax_span span, struct type_error *error) {
    if (slice_is(name, "playSound"))
        return sounds_play(args, scope, shapes, span, error);
    if (slice_is(name, "playSounds"))
        return sounds_hits(args, scope, shapes, span, error);
    if (slice_is(name, "haptic"))
        return sounds_haptic(args, scope, shapes, span, error);
    if (slice_is(name, "setSounds"))
        return sounds_set(args, scope, shapes, span, error);
    return sounds_stop(args, scope, shapes, error);
}

// sounds.rs:43-66
bool sounds_haptic(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes,
                   struct syntax_span span, struct type_error *error) {
    if (args.count != 1)
        return sink_err(TEXT("type-haptic"), HAPTIC, span, error);
    const struct expr *kind = &args.at[0];
    struct types_ty t;
    if (!inference_infer(kind, scope, shapes, &t, error))
        return false;
    if (!types_ty_is_string(&t))
        return sink_err(TEXT("type-haptic"), HAPTIC, expr_span(kind), error);
    struct slice_syntax_span_pair_list written = {};
    sounds_literals(kind, &written);
    EACH (w, written) {
        if (slice_list_has(HAPTIC_KINDS, w->first))
            continue;
        struct slice_option near = sounds_near_haptic(w->first);
        struct slice suffix = near.some ? format("; did you mean \"{}\"?", near.value) : (struct slice){};
        return sink_err(TEXT("type-haptic"),
                        format("\"{}\" is not a haptic kind{} {}", w->first, suffix, HAPTIC), w->second,
                        error);
    }
    return true;
}

// sounds.rs:69-83
void sounds_literals(const struct expr *e, struct slice_syntax_span_pair_list *out) {
    switch (e->kind) {
    case EXPR_STR:
        PUSH(out, {e->str.text, e->str.span});
        break;
    case EXPR_TERNARY:
        sounds_literals(e->ternary.yes, out);
        sounds_literals(e->ternary.no, out);
        break;
    case EXPR_MATCH:
        sounds_literals(e->match.some, out);
        sounds_literals(e->match.none, out);
        break;
    case EXPR_LET:
        sounds_literals(e->let.body, out);
        break;
    default:
        break;
    }
}

// sounds.rs:87-95
// The kind a misspelt one meant: an impact's strength alone (`"heavy"`, `Heavy`), a
// notification's outcome (`"notification-success"`), or one spelling edit away.
static struct slice_option sounds_near_haptic(struct slice text) {
    struct slice lower = slice_ascii_lower(slice_trim(text));
    struct slice impact = format("impact-{}", lower);
    struct slice rest;
    struct slice outcome = slice_strip_prefix(lower, TEXT("notification-"), &rest) ? rest : lower;
    EACH (kind, HAPTIC_KINDS)
        if (slice_equal(*kind, impact) || slice_equal(*kind, outcome))
            return (struct slice_option){true, *kind};
    return spelling_suggestion(text, HAPTIC_KINDS);
}

// sounds.rs:97-159
bool sounds_play(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes,
                 struct syntax_span span, struct type_error *error) {
    if (!args.count || args.at[0].kind == EXPR_NAMED_ARG)
        return sink_err(TEXT("type-play-sound"), SOUNDS_PLAY, span, error);
    const struct expr *src = &args.at[0];
    struct types_ty t;
    if (!inference_infer(src, scope, shapes, &t, error))
        return false;
    if (!types_ty_is_string(&t))
        return sink_err(TEXT("type-play-sound"), format("the sound is a string, its path: {}", SOUNDS_PLAY),
                        expr_span(src), error);
    // A literal names a declared sound here; a computed one is the runner's
    // to drop (D5), since drums chooses a track's sound from data.
    if (src->kind == EXPR_STR && !slice_set_has(shapes->sounds, src->str.text))
        return sink_err(TEXT("type-sound-undeclared"),
                        checks_sounds_undeclared(src->str.text, shapes->sounds), src->str.span, error);
    struct slice_set seen = {};
    for (uint32_t i = 1; i < args.count; i++) {
        const struct expr *arg = &args.at[i];
        if (arg->kind != EXPR_NAMED_ARG)
            return sink_err(TEXT("type-play-sound"),
                            format("after the sound, each argument is named: {}", SOUNDS_PLAY),
                            expr_span(arg), error);
        struct slice option = arg->named_arg.name;
        const struct expr *value = arg->named_arg.value;
        struct types_ty want;
        if (slice_in(option, "at", "gain", "playbackRate", "pan"))
            want = (struct types_ty){TYPES_TY_NUMBER};
        else if (slice_is(option, "group"))
            want = (struct types_ty){TYPES_TY_STRING};
        else if (slice_is(option, "loop"))
            want = (struct types_ty){TYPES_TY_BOOL};
        else
            return sink_err(TEXT("type-play-sound"),
                            format("`playSound` has no option `{}`: {}", option, SOUNDS_PLAY),
                            arg->named_arg.span, error);
        if (!slice_set_add(&seen, option))
            return sink_err(TEXT("type-play-sound"), format("`{}=` is given twice", option),
                            arg->named_arg.span, error);
        if (!inference_infer(value, scope, shapes, &t, error))
            return false;
        if (!types_ty_unify(&want, &t).some)
            return sink_err(TEXT("type-play-sound"),
                            format("`{}=` is a {}, not `{}`: {}", option, types_ty_text(&want),
                                   types_ty_text(&t), SOUNDS_PLAY),
                            expr_span(value), error);
        if (!sounds_in_range(option, value, error))
            return false;
    }
    return true;
}

// sounds.rs:164-194
// A literal gain, playback rate, pan or ramp is refused outside its range,
// as a literal `volume` is; a computed one is clamped by the runner (D2;
// LLP 1125 D10; D14).
bool sounds_in_range(struct slice option, const struct expr *value, struct type_error *error) {
    double low, high;
    struct slice why;
    if (slice_is(option, "gain")) {
        low = 0.0;
        high = 1.0;
        why = TEXT("0–1: a gain is a linear multiplier, 1 the file's own level");
    } else if (slice_is(option, "playbackRate")) {
        low = 0.25;
        high = 4.0;
        why = TEXT("0.25–4: 1 is the file's own speed, 2 an octave up and half as long");
    } else if (slice_is(option, "pan")) {
        low = -1.0;
        high = 1.0;
        why = TEXT("−1–1: −1 is the left speaker, 0 the centre, 1 the right");
    } else if (slice_is(option, "ramp")) {
        low = 0.0;
        high = INFINITY;
        why = TEXT("0 and up: milliseconds, 0 a step");
    } else {
        return true;
    }
    struct f64_option n = sounds_literal(value);
    if (n.some && !(low <= n.value && n.value <= high))
        return sink_err(TEXT("type-play-sound"), format("`{}={}` is outside {}", option, n.value, why),
                        expr_span(value), error);
    return true;
}

// sounds.rs:196-241
bool sounds_set(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes,
                struct syntax_span span, struct type_error *error) {
    struct slice_set seen = {};
    for (uint32_t i = 0; i < args.count; i++) {
        const struct expr *arg = &args.at[i];
        if (arg->kind != EXPR_NAMED_ARG)
            return sink_err(TEXT("type-play-sound"), format("each argument is named: {}", SOUNDS_SET),
                            expr_span(arg), error);
        struct slice option = arg->named_arg.name;
        const struct expr *value = arg->named_arg.value;
        struct types_ty want;
        if (slice_in(option, "gain", "playbackRate", "pan", "ramp"))
            want = (struct types_ty){TYPES_TY_NUMBER};
        else if (slice_is(option, "group"))
            want = (struct types_ty){TYPES_TY_STRING};
        else
            return sink_err(TEXT("type-play-sound"),
                            format("`setSounds` has no option `{}`: {}", option, SOUNDS_SET),
                            arg->named_arg.span, error);
        if (!slice_set_add(&seen, option))
            return sink_err(TEXT("type-play-sound"), format("`{}=` is given twice", option),
                            arg->named_arg.span, error);
        struct types_ty t;
        if (!inference_infer(value, scope, shapes, &t, error))
            return false;
        if (!types_ty_unify(&want, &t).some)
            return sink_err(TEXT("type-play-sound"),
                            format("`{}=` is a {}, not `{}`: {}", option, types_ty_text(&want),
                                   types_ty_text(&t), SOUNDS_SET),
                            expr_span(value), error);
        if (!sounds_in_range(option, value, error))
            return false;
    }
    if (!slice_set_has(seen, TEXT("gain")) && !slice_set_has(seen, TEXT("playbackRate"))
        && !slice_set_has(seen, TEXT("pan")))
        return sink_err(TEXT("type-play-sound"), format("nothing to set: {}", SOUNDS_SET), span, error);
    return true;
}

// sounds.rs:243-312
bool sounds_hits(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes,
                 struct syntax_span span, struct type_error *error) {
    if (args.count != 1)
        return sink_err(TEXT("type-play-sound"), sounds_hits_form(shapes), span, error);
    const struct expr *list = &args.at[0];
    if (list->kind == EXPR_NAMED_ARG)
        return sink_err(TEXT("type-play-sound"), sounds_hits_form(shapes), expr_span(list), error);
    struct types_ty t;
    if (!inference_infer(list, scope, shapes, &t, error))
        return false;
    struct slice shape;
    if (t.kind == TYPES_TY_LIST || t.kind == TYPES_TY_BOUNDED_LIST) {
        const struct types_ty *item = t.kind == TYPES_TY_LIST ? t.list : t.bounded_list.item;
        if (item->kind == TYPES_TY_UNKNOWN)
            return true;
        if (item->kind != TYPES_TY_RECORD)
            return sink_err(TEXT("type-play-sound"),
                            format("the list holds `{}`: {}", types_ty_text(item), sounds_hits_form(shapes)),
                            expr_span(list), error);
        shape = item->record;
    } else {
        return sink_err_for_type(
            &t, TEXT("type-play-sound"),
            format("`playSounds` takes a list, not `{}`: {}", types_ty_text(&t), sounds_hits_form(shapes)),
            expr_span(list), error);
    }
    // The runner reads a hit's fields by position, so the shape is checked
    // whole, in order: the record carries no names at runtime. The first
    // four are required; the rate and then the pan may follow (LLP 1125 D10).
    static const struct slice_types_ty_pair WANT[] = {
        {TEXT("src"), {TYPES_TY_STRING}},          {TEXT("at"), {TYPES_TY_NUMBER}},
        {TEXT("gain"), {TYPES_TY_NUMBER}},         {TEXT("group"), {TYPES_TY_STRING}},
        {TEXT("playbackRate"), {TYPES_TY_NUMBER}}, {TEXT("pan"), {TYPES_TY_NUMBER}},
    };
    struct slice_types_ty_pair_list *found = slice_slice_types_ty_pair_list_map_get(shapes->map, shape);
    struct slice_types_ty_pair_list fields = found ? *found : (struct slice_types_ty_pair_list){};
    bool fits = fields.count >= 4 && fields.count <= 6;
    for (uint32_t i = 0; fits && i < fields.count; i++)
        fits = slice_equal(fields.at[i].first, WANT[i].first)
               && types_ty_equal(&fields.at[i].second, &WANT[i].second);
    if (!fits) {
        struct builder has = {};
        EACH (field, fields) {
            if (field != fields.at)
                put(&has, TEXT(", "));
            put_format(&has, "{}: {}", field->first, types_ty_text(&field->second));
        }
        return sink_err(TEXT("type-play-sound"),
                        format("`{}` has the fields ({}): {}",
                               types_shapes_local_name(shapes, shape, expr_span(list)), built(&has),
                               sounds_hits_form(shapes)),
                        expr_span(list), error);
    }
    return true;
}

// sounds.rs:314-340
bool sounds_stop(struct expr_list args, const struct types_scope *scope, const struct types_shapes *shapes,
                 struct type_error *error) {
    bool seen = false;
    for (uint32_t i = 0; i < args.count; i++) {
        const struct expr *arg = &args.at[i];
        if (arg->kind != EXPR_NAMED_ARG)
            return sink_err(TEXT("type-play-sound"), SOUNDS_STOP, expr_span(arg), error);
        if (!slice_is(arg->named_arg.name, "group"))
            return sink_err(TEXT("type-play-sound"),
                            format("`stopSounds` has no option `{}`: {}", arg->named_arg.name, SOUNDS_STOP),
                            arg->named_arg.span, error);
        if (seen)
            return sink_err(TEXT("type-play-sound"), TEXT("`group=` is given twice"), arg->named_arg.span,
                            error);
        seen = true;
        struct types_ty t;
        if (!inference_infer(arg->named_arg.value, scope, shapes, &t, error))
            return false;
        struct types_ty string = {TYPES_TY_STRING};
        if (!types_ty_unify(&string, &t).some)
            return sink_err(TEXT("type-play-sound"),
                            format("`group=` is a string, not `{}`: {}", types_ty_text(&t), SOUNDS_STOP),
                            expr_span(arg->named_arg.value), error);
    }
    return true;
}

// sounds.rs:342-349
// A number written in the source, negated or not.
struct f64_option sounds_literal(const struct expr *e) {
    if (e->kind == EXPR_NUMBER)
        return (struct f64_option){true, e->number.value};
    if (e->kind == EXPR_UNARY && e->unary.op == UN_OP_NEG) {
        struct f64_option inner = sounds_literal(e->unary.operand);
        if (inner.some)
            inner.value = -inner.value;
        return inner;
    }
    return (struct f64_option){};
}

// sounds.rs:353-368
// The refusal for an undeclared literal, naming the declared sounds
// nearest it, by edit distance.
static int sounds_by_distance(void *path, const void *a, const void *b) {
    size_t da = spelling_edit_distance(*(const struct slice *)path, *(const struct slice *)a);
    size_t db = spelling_edit_distance(*(const struct slice *)path, *(const struct slice *)b);
    return (da > db) - (da < db);
}

struct slice checks_sounds_undeclared(struct slice path, struct slice_set declared) {
    if (!declared.count)
        return format("`{}` is not a declared sound; declare it at the top level: `sound \"{}\"`", path,
                      path);
    struct slice_list near = {};
    EACH (d, declared)
        PUSH(&near, *d);
    SORT_WITH(&near, sounds_by_distance, &path);
    struct builder b = {};
    for (uint32_t i = 0; i < near.count && i < 3; i++) {
        if (i)
            put(&b, TEXT(", "));
        put_format(&b, "`{}`", near.at[i]);
    }
    return format("`{}` is not a declared sound (declared, nearest first: {}); declare it at the top level: "
                  "`sound \"{}\"`",
                  path, built(&b), path);
}
