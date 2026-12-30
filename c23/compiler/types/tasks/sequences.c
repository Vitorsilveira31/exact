// contract/types/src/tasks/sequences.rs
#include "../types.h"

#define TRACK                                                                                                \
    TEXT("a track is a shape whose fields are, in order, `beats: number` (its length, which it loops at), "  \
         "`loops: number`, `offset: number`, `output: string` and `steps: Step[]`")

// sequences.rs:15-38
void sequences_check(const struct ast_component *c, bool root, const struct types_scope *scope,
                     const struct types_shapes *shapes, struct sink_sink *sink) {
    if (!root) {
        const struct sequence *q = FIRST(c->sequences);
        if (q)
            sink_sink_push(
                sink,
                type_error_new(TEXT("type-child-resource"),
                               format("only the root, the root file's first component, may declare a "
                                      "`sequence`; `{}` is a child. Move `sequence {}` into the root and "
                                      "pass what `{}` needs as props",
                                      c->name, q->name, c->name),
                               q->span));
        return;
    }
    EACH (q, c->sequences) {
        tasks_check_gate(q->gate.some ? &q->gate.value : nullptr, q->key.some ? &q->key.value : nullptr,
                         TEXT("sequence"), scope, shapes, sink);
        struct type_error e;
        if (!sequences_play(q, scope, shapes, &e))
            sink_sink_push(sink, e);
    }
}

// sequences.rs:40-42
bool sequences_err(struct slice message, struct syntax_span span, struct type_error *error) {
    return sink_err(TEXT("type-sequence-play"), message, span, error);
}

// sequences.rs:44-130
bool sequences_play(const struct sequence *q, const struct types_scope *scope,
                    const struct types_shapes *shapes, struct type_error *error) {
    const struct expr *tracks = &q->tracks;
    struct types_ty t;
    if (!inference_infer(tracks, scope, shapes, &t, error))
        return false;
    if (t.kind != TYPES_TY_LIST && t.kind != TYPES_TY_BOUNDED_LIST)
        return sink_err_for_type(
            &t, TEXT("type-sequence-play"),
            format("`play` takes a list of tracks, not `{}`: {}", types_ty_text(&t), SEQUENCES_PLAY),
            expr_span(tracks), error);
    const struct types_ty *item = t.kind == TYPES_TY_LIST ? t.list : t.bounded_list.item;
    if (item->kind == TYPES_TY_RECORD) {
        if (!sequences_track(item->record, shapes, expr_span(tracks), error))
            return false;
    } else if (item->kind != TYPES_TY_UNKNOWN) {
        return sequences_err(format("the tracks are a list of `{}`: {}", types_ty_text(item), TRACK),
                             expr_span(tracks), error);
    }
    struct slice_list seen = {};
    EACH (o, q->options) {
        if (slice_list_has(seen, o->first))
            return sequences_err(format("`{}=` is given twice", o->first), o->third, error);
        PUSH(&seen, o->first);
        struct types_ty vt;
        if (!inference_infer(&o->second, scope, shapes, &vt, error))
            return false;
        if (slice_in(o->first, "bpm", "from")) {
            struct types_ty number = {.kind = TYPES_TY_NUMBER};
            if (!types_ty_unify(&number, &vt).some)
                return sequences_err(
                    format("`{}=` is a number, not `{}`: {}", o->first, types_ty_text(&vt), SEQUENCES_PLAY),
                    expr_span(&o->second), error);
            struct f64_option n = sequences_literal(&o->second);
            if (slice_is(o->first, "bpm") && n.some && n.value <= 0.0)
                return sequences_err(format("`bpm={}` is not a tempo: beats a minute are above 0", n.value),
                                     expr_span(&o->second), error);
        } else if (slice_is(o->first, "countIn")) {
            if (vt.kind != TYPES_TY_LIST && vt.kind != TYPES_TY_BOUNDED_LIST)
                return sink_err_for_type(
                    &vt, TEXT("type-sequence-play"),
                    format("`countIn=` is a list of steps, not `{}`: {}", types_ty_text(&vt), STEP),
                    expr_span(&o->second), error);
            const struct types_ty *step_item = vt.kind == TYPES_TY_LIST ? vt.list : vt.bounded_list.item;
            if (step_item->kind == TYPES_TY_RECORD) {
                if (!sequences_step(step_item->record, shapes, expr_span(&o->second), error))
                    return false;
            } else if (step_item->kind != TYPES_TY_UNKNOWN) {
                return sequences_err(
                    format("`countIn=` is a list of `{}`: {}", types_ty_text(step_item), STEP),
                    expr_span(&o->second), error);
            }
        } else if (slice_in(o->first, "clock", "clockOut")) {
            struct types_ty string = {.kind = TYPES_TY_STRING};
            if (!types_ty_unify(&string, &vt).some)
                return sequences_err(
                    format("`{}=` is a MIDI port's id, a string, not `{}`", o->first, types_ty_text(&vt)),
                    expr_span(&o->second), error);
        } else {
            return sequences_err(format("`play` has no option `{}`: {}", o->first, SEQUENCES_PLAY), o->third,
                                 error);
        }
    }
    if (!slice_list_has(seen, TEXT("bpm")) && !slice_list_has(seen, TEXT("clock")))
        return sequences_err(format("`play` needs `bpm=` or `clock=`: {}", SEQUENCES_PLAY),
                             expr_span(&q->tracks), error);
    return true;
}

// sequences.rs:134-150
bool sequences_fits(const struct types_shapes *shapes, struct slice name,
                    struct slice_types_ty_pair_list want, size_t required, struct slice *error) {
    struct slice_types_ty_pair_list *found = slice_slice_types_ty_pair_list_map_get(shapes->map, name);
    struct slice_types_ty_pair_list fields = found ? *found : (struct slice_types_ty_pair_list){};
    bool ok = fields.count >= required && fields.count <= want.count;
    for (uint32_t i = 0; ok && i < fields.count && i < want.count; i++)
        ok = slice_equal(fields.at[i].first, want.at[i].first)
             && types_ty_equal(&fields.at[i].second, &want.at[i].second);
    if (ok)
        return true;
    struct builder has = {};
    for (uint32_t i = 0; i < fields.count; i++) {
        if (i)
            put(&has, TEXT(", "));
        put_format(&has, "{}: ", fields.at[i].first);
        types_ty_put(&has, &fields.at[i].second);
    }
    *error = format("`{}` has the fields ({})", name, built(&has));
    return false;
}

// sequences.rs:152-174
bool sequences_track(struct slice name, const struct types_shapes *shapes, struct syntax_span span,
                     struct type_error *error) {
    struct slice_option steps = {};
    struct slice_types_ty_pair_list *fields = slice_slice_types_ty_pair_list_map_get(shapes->map, name);
    if (fields && fields->count > 4) {
        const struct slice_types_ty_pair *field = &fields->at[4];
        bool is_list = field->second.kind == TYPES_TY_LIST || field->second.kind == TYPES_TY_BOUNDED_LIST;
        if (slice_is(field->first, "steps") && is_list) {
            const struct types_ty *item =
                field->second.kind == TYPES_TY_LIST ? field->second.list : field->second.bounded_list.item;
            if (item->kind == TYPES_TY_RECORD)
                steps = (struct slice_option){true, item->record};
        }
    }
    struct slice step_name = steps.some ? steps.value : (struct slice){};
    struct types_ty record = {.kind = TYPES_TY_RECORD, .record = step_name};
    struct types_ty list = {.kind = TYPES_TY_LIST, .list = BOX(record)};
    struct slice_types_ty_pair_list want = {};
    PUSH(&want, {TEXT("beats"), {TYPES_TY_NUMBER}});
    PUSH(&want, {TEXT("loops"), {TYPES_TY_NUMBER}});
    PUSH(&want, {TEXT("offset"), {TYPES_TY_NUMBER}});
    PUSH(&want, {TEXT("output"), {TYPES_TY_STRING}});
    PUSH(&want, {TEXT("steps"), list});
    struct slice has;
    if (!sequences_fits(shapes, name, want, want.count, &has))
        return sequences_err(format("{}: {}", has, TRACK), span, error);
    return sequences_step(step_name, shapes, span, error);
}

// sequences.rs:176-199
bool sequences_step(struct slice name, const struct types_shapes *shapes, struct syntax_span span,
                    struct type_error *error) {
    struct slice_types_ty_pair_list want = {};
    PUSH(&want, {TEXT("beat"), {TYPES_TY_NUMBER}});
    PUSH(&want, {TEXT("src"), {TYPES_TY_STRING}});
    PUSH(&want, {TEXT("gain"), {TYPES_TY_NUMBER}});
    PUSH(&want, {TEXT("group"), {TYPES_TY_STRING}});
    PUSH(&want, {TEXT("note"), {TYPES_TY_NUMBER}});
    PUSH(&want, {TEXT("velocity"), {TYPES_TY_NUMBER}});
    PUSH(&want, {TEXT("channel"), {TYPES_TY_NUMBER}});
    PUSH(&want, {TEXT("duration"), {TYPES_TY_NUMBER}});
    PUSH(&want, {TEXT("haptic"), {TYPES_TY_STRING}});
    PUSH(&want, {TEXT("playbackRate"), {TYPES_TY_NUMBER}});
    PUSH(&want, {TEXT("pan"), {TYPES_TY_NUMBER}});
    struct slice has;
    if (!sequences_fits(shapes, name, want, 9, &has))
        return sequences_err(format("{}: {}", has, STEP), span, error);
    // A step carries both of D10's fields or neither.
    struct slice_types_ty_pair_list *fields = slice_slice_types_ty_pair_list_map_get(shapes->map, name);
    if (!fields || fields->count != 10)
        return true;
    return sequences_err(format("`{}` has `playbackRate` without `pan`: {}", name, STEP), span, error);
}

// sequences.rs:202-208
struct f64_option sequences_literal(const struct expr *e) {
    switch (e->kind) {
    case EXPR_NUMBER:
        return (struct f64_option){true, e->number.value};
    case EXPR_UNARY: {
        if (e->unary.op != UN_OP_NEG)
            return (struct f64_option){};
        struct f64_option inner = sequences_literal(e->unary.operand);
        return inner.some ? (struct f64_option){true, -inner.value} : inner;
    }
    default:
        return (struct f64_option){};
    }
}
