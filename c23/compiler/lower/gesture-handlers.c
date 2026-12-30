// contract/lower/src/gesture_handlers.rs
#include "lower.h"

static bool gesture_handlers_factors_differ(const struct expr *value, bool text);

// gesture_handlers.rs:6-19
// Whether a `scale` can give each axis its own factor. A computed text can.
static bool gesture_handlers_factors_differ(const struct expr *value, bool text) {
    const struct expr *v = style_syntax_style_input(value);
    switch (v->kind) {
    case EXPR_NUMBER:
    case EXPR_NONE:
        return false;
    case EXPR_STR: {
        struct f32_x2_option factors = scale_parse(v->str.text);
        return factors.some && factors.value.at[0] != factors.value.at[1];
    }
    case EXPR_TERNARY:
        return gesture_handlers_factors_differ(v->ternary.yes, text)
               || gesture_handlers_factors_differ(v->ternary.no, text);
    case EXPR_MATCH:
        return gesture_handlers_factors_differ(v->match.some, text)
               || gesture_handlers_factors_differ(v->match.none, text);
    case EXPR_LET:
        return gesture_handlers_factors_differ(v->let.body, text);
    default:
        return text;
    }
}

// gesture_handlers.rs:23-48
// A gesture's spring moves `scale` as one factor on every host.
bool lower_lowerer_check_factors(struct lower_lowerer *self, const struct ast_attr *scale,
                                 const struct types_ty *ty, struct ast_attr_list siblings,
                                 const struct types_scope *scope, struct lower_error *error) {
    bool gesture = false;
    EACH (a, siblings)
        gesture |= slice_is(a->name, "gesture");
    if (!gesture)
        return true;
    bool text = types_ty_is_string(ty);
    // An optional value is matched against `none`, which leaves its type open.
    if (scale->value.kind == EXPR_MATCH && ty->kind == TYPES_TY_UNKNOWN) {
        struct types_ty inner = {};
        struct slice_syntax_span_pair probe_error = {};
        text =
            types_scope_probe(scope, scale->value.match.subject, &self->types->shapes, &inner, &probe_error)
            && inner.kind == TYPES_TY_OPTION && types_ty_is_string(inner.option);
    }
    if (gesture_handlers_factors_differ(&scale->value, text))
        return error_err(
            TEXT("lower-attr-value"),
            TEXT("a `gesture` moves `scale` with one factor for both axes: write a number, or put the two "
                 "factors on a box inside or around this one"),
            scale->span, error);
    return true;
}

// Whether a handler of kind `kind` is in `handlers`.
static bool gesture_handlers_has(struct event_kind_u32_plan_code_list_triple_list handlers,
                                 enum event_kind kind) {
    EACH (handler, handlers)
        if (handler->first == kind)
            return true;
    return false;
}

// The span of the first attribute named `name`, or `fallback` when there is none.
static struct syntax_span gesture_handlers_attr_span(struct ast_attr_list attrs, const char *name,
                                                     struct syntax_span fallback) {
    EACH (a, attrs)
        if (slice_is(a->name, name))
            return a->span;
    return fallback;
}

static void gesture_handlers_push_error(struct lower_error_list *errors, struct slice id,
                                        struct slice message, struct syntax_span span) {
    struct lower_error error = {};
    error_err(id, message, span, &error);
    PUSH(errors, error);
}

// Reports `attr` when the element has it but the gesture does not support it.
static void gesture_handlers_check_pair(struct ast_attr_list expanded, struct syntax_span span, bool present,
                                        bool supported, const char *attr, const char *expect,
                                        struct lower_error_list *errors) {
    if (present && !supported)
        gesture_handlers_push_error(
            errors, TEXT("lower-gesture-handler"),
            format("`{}` does not match this element's `gesture` declaration (requires `{}`)", attr, expect),
            gesture_handlers_attr_span(expanded, attr, span));
}

// gesture_handlers.rs:50-247
void lower_lowerer_check_gesture_handlers(struct lower_lowerer *self, struct ast_attr_list expanded,
                                          struct syntax_span span,
                                          struct event_kind_u32_plan_code_list_triple_list handlers) {
    // @ref LLP 1057.003 C6 — a transform drag needs both halves:
    // the page's geometry and the release. A handle with one is
    // never admitted by any host, so it would sit inert, unsaid.
    // @ref LLP 1215.003 D1 — `gesture="photo-transform(...)"` supplies
    // transform geometry directly, so `transformrelease` pairs with it alone.
    struct gesture_dsl dsl = {};
    bool parsed = false;
    EACH (a, expanded) {
        if (!slice_is(a->name, "gesture"))
            continue;
        if (a->value.kind == EXPR_STR) {
            struct gesture_error parse_error = {};
            parsed = dsl_parse_gesture_dsl(a->value.str.text, &dsl, &parse_error);
        }
        break;
    }
    bool has_photo_transform = false;
    if (parsed)
        EACH (c, dsl.clauses)
            has_photo_transform |=
                c->kind == GESTURE_CLAUSE_PROGRAM && c->program.kind == GESTURE_PROGRAM_TRANSFORM_PAIR;

    bool geometry = gesture_handlers_has(handlers, EVENT_KIND_TRANSFORMGEOMETRY);
    bool release = gesture_handlers_has(handlers, EVENT_KIND_TRANSFORMRELEASE);
    if (geometry != release && !(release && !geometry && has_photo_transform)) {
        const char *present = geometry ? "transformgeometry" : "transformrelease";
        const char *missing = geometry ? "transformrelease" : "transformgeometry";
        gesture_handlers_push_error(
            &self->errors, TEXT("lower-transform-drag-handlers"),
            format(
                "`{}` without `{}`: a transform drag needs both (the page's geometry and the release), or it "
                "never starts; add `{}=`",
                present, missing, missing),
            gesture_handlers_attr_span(expanded, present, span));
    }
    // @ref LLP 1215.003 D1 — validate literal `gesture="..."` against commit handlers.
    if (!parsed)
        return;
    bool sw_r = false, sw_l = false, det_t = false, det_h = false, xform = false;
    bool dbl = false, lp = false, pan_rec = false;
    EACH (c, dsl.clauses) {
        if (c->kind == GESTURE_CLAUSE_RECOGNIZER) {
            const struct gesture_spec *spec = &c->recognizer.spec;
            dbl |= spec->kind == GESTURE_SPEC_TAP && spec->tap.required_taps >= 2;
            lp |= spec->kind == GESTURE_SPEC_LONG_PRESS;
            pan_rec |= spec->kind == GESTURE_SPEC_PAN;
        } else if (c->program.kind == GESTURE_PROGRAM_TRANSFORM_PAIR) {
            xform = true;
        } else {
            const struct single_program *p = &c->program.single;
            const struct release_rule *r = &p->release;
            if (r->kind == RELEASE_RULE_COMMIT_THRESHOLD && p->property == PROPERTY_PROPERTY_TRANSLATE) {
                enum commit_direction d = r->commit_threshold.direction;
                sw_r |= d == COMMIT_DIRECTION_POSITIVE || d == COMMIT_DIRECTION_EITHER;
                sw_l |= d == COMMIT_DIRECTION_NEGATIVE || d == COMMIT_DIRECTION_EITHER;
            }
            det_t |= r->kind == RELEASE_RULE_SNAP_DETENTS && p->property == PROPERTY_PROPERTY_TRANSLATE;
            det_h |= (r->kind == RELEASE_RULE_SNAP_DETENTS || r->kind == RELEASE_RULE_RETURN_TO_REST)
                     && p->property == PROPERTY_PROPERTY_HEIGHT;
        }
    }
    gesture_handlers_check_pair(expanded, span, gesture_handlers_has(handlers, EVENT_KIND_SWIPERIGHT), sw_r,
                                "swiperight", "swipe(right|both, ...)", &self->errors);
    gesture_handlers_check_pair(expanded, span, gesture_handlers_has(handlers, EVENT_KIND_SWIPELEFT), sw_l,
                                "swipeleft", "swipe(left|both, ...)", &self->errors);
    gesture_handlers_check_pair(expanded, span, gesture_handlers_has(handlers, EVENT_KIND_DETENTRELEASE),
                                det_t, "detentrelease", "detents(translate, ...)", &self->errors);
    gesture_handlers_check_pair(expanded, span, gesture_handlers_has(handlers, EVENT_KIND_HEIGHTRELEASE),
                                det_h, "heightrelease", "detents(height, ...) or height-drag(...)",
                                &self->errors);
    gesture_handlers_check_pair(expanded, span, release && !geometry, xform, "transformrelease",
                                "photo-transform(...)", &self->errors);
    gesture_handlers_check_pair(expanded, span, gesture_handlers_has(handlers, EVENT_KIND_DBLCLICK), dbl,
                                "dblclick", "tap(taps=2)", &self->errors);
    gesture_handlers_check_pair(expanded, span, gesture_handlers_has(handlers, EVENT_KIND_LONGPRESS), lp,
                                "longpress", "long-press(...)", &self->errors);
    gesture_handlers_check_pair(expanded, span,
                                gesture_handlers_has(handlers, EVENT_KIND_PANRELEASE)
                                    && !gesture_handlers_has(handlers, EVENT_KIND_PAN),
                                pan_rec, "panrelease", "pan(...)", &self->errors);
    if (gesture_handlers_has(handlers, EVENT_KIND_PAN) && det_t)
        gesture_handlers_push_error(&self->errors, TEXT("lower-gesture-handler"),
                                    TEXT("`pan` cannot be combined with `gesture=\"detents(...)\"` on the "
                                         "same element; use `detentrelease=` "
                                         "instead"),
                                    gesture_handlers_attr_span(expanded, "pan", span));
}
