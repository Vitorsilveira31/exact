// contract/lower/src/dataset.rs
#include "lower.h"

#define PAN_KEY TEXT("exact-pan")
static const struct slice_slice_slice_triple PAINT_PARTS_1[] = {
    {TEXT("frame-sizing"), TEXT("exact-frame-sizing"), TEXT("frame-sizing")},
    {TEXT("-exact-block-handles"), TEXT("exact-block-handles"), TEXT("-exact-block-handles")},
    {TEXT("-exact-pan-start"), TEXT("exact-pan-start"), TEXT("-exact-pan-start")},
    {TEXT("::slider-track height"), TEXT("exact-slider-track-height"), TEXT("height")},
    {TEXT("::slider-track background-color"), TEXT("exact-slider-track-color"), TEXT("background-color")},
    {TEXT("::slider-fill background-color"), TEXT("exact-slider-fill"), TEXT("background-color")},
    {TEXT("::slider-thumb box-shadow"), TEXT("exact-slider-thumb-shadow"), TEXT("box-shadow")},
    {TEXT(":hover::slider-thumb box-shadow"), TEXT("exact-slider-thumb-hover-shadow"), TEXT("box-shadow")},
    {TEXT(":active::slider-thumb box-shadow"), TEXT("exact-slider-thumb-active-shadow"), TEXT("box-shadow")},
    {TEXT("::slider-thumb transition"), TEXT("exact-slider-thumb-transition"), TEXT("transition")},
    {TEXT("::slider-thumb width"), TEXT("exact-slider-thumb-size"), TEXT("width")},
    {TEXT("::slider-thumb background-color"), TEXT("exact-slider-thumb-color"), TEXT("background-color")},
    {TEXT("::color-swatch border-width"), TEXT("exact-swatch-border"), TEXT("border-width")},
    {TEXT("::color-swatch border-radius"), TEXT("exact-swatch-radius"), TEXT("border-radius")},
    {TEXT("::backdrop backdrop-filter"), TEXT("exact-backdrop-filter"), TEXT("backdrop-filter")},
};
static const struct slice_slice_slice_triple_list PAINT_PARTS = {(void *)PAINT_PARTS_1, 15, 0};

// The keyed `data-` words of a node, sorted by key.
MAP(dataset_keyed, struct slice, const struct ast_attr *, slice_order);

// A gesture handler check: the event, the scalars its record follows, whether a literal
// declaration is missing, and the refusal.
struct dataset_gesture_check {
    struct slice event;
    size_t scalars;
    bool unmet;
    struct slice message;
};

static bool lower_lowerer_check_custom(struct lower_lowerer *self, const struct ast_attr *attr,
                                       const struct types_scope *scope, struct lower_error *error);
static bool lower_lowerer_dataset_bindings(struct lower_lowerer *self, struct ast_attr_ref_list attrs,
                                           const struct types_scope *scope, uint16_t locals,
                                           struct bindings_row_list *bindings, struct lower_error *error);

// The first attribute called `name`, or null.
static const struct ast_attr *first_named_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// Whether an attribute `type` is the literal `text`.
static bool dataset_type_is(struct ast_attr_list attrs, struct slice text) {
    EACH (a, attrs)
        if (slice_is(a->name, "type") && a->value.kind == EXPR_STR && slice_equal(a->value.str.text, text))
            return true;
    return false;
}

// Whether an attribute `markup` is the literal `markdown`.
static bool dataset_is_markdown(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (slice_is(a->name, "markup") && a->value.kind == EXPR_STR
            && slice_is(a->value.str.text, "markdown"))
            return true;
    return false;
}

// Whether a paint part `name` takes `value`, a literal, as one of its values.
static bool dataset_paints(struct slice name, struct slice_option value) {
    EACH (part, PAINT_PARTS)
        if (slice_equal(part->first, name) && value.some && dataset_part_value(part->third, value.value))
            return true;
    return false;
}

static bool dataset_is_scalar(const struct types_ty *t) {
    return t->kind == TYPES_TY_STRING || t->kind == TYPES_TY_ENUM || t->kind == TYPES_TY_NUMBER
           || t->kind == TYPES_TY_BOOL || t->kind == TYPES_TY_UNKNOWN;
}

static bool dataset_is_auto(struct slice start) {
    return slice_is(start, "auto");
}

static bool dataset_is_pan_start(struct slice start) {
    return dataset_part_value(PAN_START, start);
}

static void dataset_get_or_insert(struct syntax_span_option *option, struct syntax_span span) {
    if (!option->some)
        *option = (struct syntax_span_option){true, span};
}

// dataset.rs:574-580
bool dataset_literals(const struct expr *value, bool (*accepts)(struct slice)) {
    switch (value->kind) {
    case EXPR_STR:
        return accepts(value->str.text);
    case EXPR_TERNARY:
        return dataset_literals(value->ternary.yes, accepts) && dataset_literals(value->ternary.no, accepts);
    default:
        return false;
    }
}

// dataset.rs:582-593
bool dataset_paint_part(struct slice name) {
    return slice_starts(name, TEXT("::selection ")) || slice_is(name, "scrollbar-color")
           || slice_equal(name, FRAME_SIZING) || slice_equal(name, BLOCK_HANDLES)
           || slice_equal(name, PAN_START) || slice_starts(name, TEXT("::backdrop "))
           || slice_starts(name, TEXT("::color-swatch ")) || slice_starts(name, TEXT("::slider-"))
           || slice_starts(name, TEXT(":hover::slider-thumb "))
           || slice_starts(name, TEXT(":active::slider-thumb "));
}

// dataset.rs:596-616
static bool lower_lowerer_check_custom(struct lower_lowerer *self, const struct ast_attr *attr,
                                       const struct types_scope *scope, struct lower_error *error) {
    struct lower_error_option refusal = dataset_refused(attr);
    if (refusal.some) {
        *error = refusal.value;
        return false;
    }
    struct types_ty ty = {};
    struct type_error failure = {};
    if (!inference_infer(&attr->value, scope, &self->types->shapes, &ty, &failure)) {
        *error = (struct lower_error){failure.id, failure.message, failure.span};
        return false;
    }
    const struct types_ty *scalar = ty.kind == TYPES_TY_OPTION ? ty.option : &ty;
    if (scalar->kind != TYPES_TY_STRING && scalar->kind != TYPES_TY_ENUM && scalar->kind != TYPES_TY_NUMBER
        && scalar->kind != TYPES_TY_UNKNOWN)
        return error_err(TEXT("lower-attr-value"), dataset_custom_type_error(attr->name), attr->span, error);
    return true;
}

// dataset.rs:620-835
void lower_lowerer_data_row(struct lower_lowerer *self, struct slice tag, struct ast_attr_list attrs,
                            const struct types_scope *scope, uint16_t locals,
                            struct bindings_row_list *bindings, struct sites_origin_list_option *origins) {
    const struct ast_attr *hatch = first_named_attr(attrs, TEXT("hatch"));
    if (hatch) {
        struct lower_error_option refusal = dataset_hatch_refusal(tag, hatch);
        if (refusal.some)
            PUSH(&self->errors, refusal.value);
    }
    const struct ast_attr *gesture_attr = first_named_attr(attrs, TEXT("gesture"));
    bool gesture_ok = false;
    if (gesture_attr) {
        struct lower_error_option refusal = dataset_gesture_refusal(tag, gesture_attr);
        if (refusal.some)
            PUSH(&self->errors, refusal.value);
        else
            gesture_ok = true;
    }
    bool literal = gesture_attr && gesture_attr->value.kind == EXPR_STR;
    // A layout pan has no clause, so its release carries only the velocity.
    bool layout_pan = first_named_attr(attrs, TEXT("pan")) != nullptr;
    struct dataset_gesture_check checks[] = {
        {TEXT("dblclick"), 0, !literal,
         TEXT("`dblclick` with a `TapEvent` needs a literal tap declaration. Use `gesture=\"tap(taps=2)\"` "
              "on this "
              "element.")},
        {TEXT("panrelease"), 2, !literal || layout_pan,
         TEXT("`panrelease` with a `PanEvent` needs a literal pan declaration and no `pan` handler. Use "
              "`gesture=\"pan(y)\"` on this element.")},
    };
    for (size_t c = 0; c < sizeof checks / sizeof checks[0]; c++) {
        const struct ast_attr *found = nullptr;
        EACH (a, attrs) {
            if (!slice_equal(a->name, checks[c].event))
                continue;
            struct slice_expr_list_size_types_ty_list_tuple target = {};
            struct lower_error ignored = {};
            if (lower_lowerer_handler_target(self, a, &target, &ignored)
                && target.fourth.count > target.second.count + checks[c].scalars) {
                found = a;
                break;
            }
        }
        if (found && checks[c].unmet)
            PUSH(&self->errors,
                 ((struct lower_error){TEXT("lower-gesture-handler"), checks[c].message, found->span}));
    }
    struct ast_attr_ref_list words = {};
    EACH (a, attrs) {
        if (dataset_word(a->name).some)
            PUSH(&words, a);
    }
    const struct ast_attr *pan_attr = first_named_attr(attrs, TEXT("pan"));
    struct ast_attr_option pan = pan_attr ? dataset_pan_switch(pan_attr) : (struct ast_attr_option){};
    if (pan.some) {
        if (self->sites)
            dataset_get_or_insert(&self->sites->pan_switch, pan.value.span);
        PUSH(&words, &pan.value);
    }
    EACH (a, attrs) {
        if (!dataset_custom(tag, a->name))
            continue;
        struct lower_error error = {};
        if (!lower_lowerer_check_custom(self, a, scope, &error))
            PUSH(&self->errors, error);
        else if (self->cx.web_target || slice_is(tag, "head"))
            PUSH(&words, a);
    }
    EACH (a, attrs) {
        if (!dataset_paint_part(a->name))
            continue;
        if (slice_equal(a->name, BLOCK_HANDLES)) {
            bool markdown = slice_is(tag, "textarea") && dataset_is_markdown(attrs);
            if (!markdown || a->value.kind != EXPR_BOOL) {
                PUSH(&self->errors,
                     ((struct lower_error){
                         TEXT("lower-attr-value"),
                         TEXT("Use `-exact-block-handles=true` or `false` on a `textarea` with "
                              "`markup=\"markdown\"`."),
                         a->span}));
            } else if (a->value.bool_.value) {
                if (self->sites)
                    dataset_get_or_insert(&self->sites->block_handles, a->span);
                PUSH(&words, a);
            }
            continue;
        }
        if (slice_equal(a->name, PAN_START)) {
            if (!dataset_literals(&a->value, dataset_is_pan_start)) {
                PUSH(&self->errors,
                     ((struct lower_error){
                         TEXT("lower-attr-value"),
                         TEXT("Set `-exact-pan-start` to `auto` or to a side and a positive length "
                              "in px, as in \"inline-start 20px\". The sides are left, right, top, "
                              "bottom, inline-start and inline-end. Write a literal or a choice "
                              "between literals."),
                         a->span}));
            } else if (!dataset_literals(&a->value, dataset_is_auto)) {
                if (self->sites)
                    dataset_get_or_insert(&self->sites->pan_start, a->span);
                PUSH(&words, a);
            }
            continue;
        }
        if (slice_equal(a->name, FRAME_SIZING)) {
            if (slice_is(tag, "iframe") && a->value.kind == EXPR_STR
                && dataset_part_value(FRAME_SIZING, a->value.str.text)) {
                if (self->sites)
                    syntax_span_set_add(&self->sites->frame_sizing, a->span);
                if (!slice_is(a->value.str.text, "auto"))
                    PUSH(&words, a);
            } else if (slice_is(tag, "iframe")) {
                PUSH(&self->errors,
                     ((struct lower_error){
                         TEXT("lower-attr-value"),
                         TEXT("Set `frame-sizing` to the literal `auto` or `content-height`."), a->span}));
            } else {
                PUSH(&self->errors,
                     ((struct lower_error){TEXT("lower-attr-tag"),
                                           TEXT("Use `frame-sizing` only on an `iframe`."), a->span}));
            }
            continue;
        }
        if (slice_starts(a->name, TEXT("::backdrop "))) {
            if (!slice_is(tag, "dialog")) {
                PUSH(&self->errors,
                     ((struct lower_error){TEXT("lower-attr-tag"), TEXT("Use `::backdrop` only on a dialog."),
                                           a->span}));
                continue;
            }
            if (self->sites)
                dataset_get_or_insert(&self->sites->backdrop, a->span);
        }
        if (part_colors_key(a->name).some) {
            struct lower_error error = {};
            if (lower_lowerer_check_part_colors(self, a, scope, &error))
                PUSH(&words, a);
            else
                PUSH(&self->errors, error);
            continue;
        }
        bool swatch = slice_starts(a->name, TEXT("::color-swatch "));
        bool slider = slice_contains(a->name, TEXT("::slider-"));
        bool owner = true;
        if (swatch || slider) {
            struct slice input_type = slider ? TEXT("range") : TEXT("color");
            owner = slice_is(tag, "input") && dataset_type_is(attrs, input_type);
        }
        struct slice_option literal_value = {};
        if (a->value.kind == EXPR_STR)
            literal_value = (struct slice_option){true, a->value.str.text};
        else if (a->value.kind == EXPR_NUMBER && (swatch || slider))
            literal_value = (struct slice_option){true, format("{}", a->value.number.value)};
        if (owner && dataset_paints(a->name, literal_value)) {
            PUSH(&words, a);
        } else {
            struct slice message;
            if (slice_starts(a->name, TEXT("::selection ")))
                message = TEXT("Use color or background-color in ::selection.");
            else if (slider)
                message = TEXT(
                    "Use a range input with a literal track height, thumb width, thumb box-shadow, thumb "
                    "transition on box-shadow or part background-color.");
            else if (swatch)
                message = TEXT(
                    "Use literal border-width or border-radius in whole pixels on an input type=\"color\" "
                    "::color-swatch.");
            else
                message =
                    TEXT("Use `background-color` or a single `backdrop-filter` blur from 0px to 64px in "
                         "`::backdrop`.");
            PUSH(&self->errors, ((struct lower_error){TEXT("lower-attr-tag"), message, a->span}));
        }
    }
    if (gesture_ok && gesture_attr)
        PUSH(&words, gesture_attr);
    if (words.count == 0)
        return;
    struct lower_error lowered_error = {};
    bool lowered;
    if (slice_is(tag, "head"))
        lowered = error_err(TEXT("lower-attr-tag"),
                            format("`head` takes only {}; `{}` is not one",
                                   slice_join(TAGS_HEAD_FIELDS, TEXT(", ")), words.at[0]->name),
                            words.at[0]->span, &lowered_error);
    else
        lowered = lower_lowerer_dataset_bindings(self, words, scope, locals, bindings, &lowered_error);
    if (!lowered)
        PUSH(&self->errors, lowered_error);
    if (origins && origins->some) {
        struct sites_origin_list *list = &origins->value;
        if (list->count > bindings->count)
            list->count = bindings->count;
        while (list->count < bindings->count)
            PUSH(list, ((struct sites_origin){SITES_ORIGIN_OWN}));
    }
}

// dataset.rs:841-898
// A node's `data-` words as its one `dataset` row: keys sorted, the last binding of a word
// winning, each value a string, number or bool (or an option of one, absent when none), evaluated
// with the node's bindings — the module props' rule (LLP 1024 D1).
static bool lower_lowerer_dataset_bindings(struct lower_lowerer *self, struct ast_attr_ref_list attrs,
                                           const struct types_scope *scope, uint16_t locals,
                                           struct bindings_row_list *bindings, struct lower_error *error) {
    struct dataset_keyed keyed = {};
    EACH (a, attrs) {
        const struct ast_attr *attr = *a;
        if (slice_is(attr->name, "gesture")) {
            dataset_keyed_put(&keyed, TEXT("exact-gesture"), attr);
            continue;
        }
        if (slice_is(attr->name, "pan")) {
            dataset_keyed_put(&keyed, PAN_KEY, attr);
            continue;
        }
        struct slice_option part_key = dataset_part_key(attr->name);
        if (part_key.some) {
            dataset_keyed_put(&keyed, part_key.value, attr);
            continue;
        }
        struct lower_error_option refusal = dataset_refused(attr);
        if (refusal.some) {
            *error = refusal.value;
            return false;
        }
        struct slice_option word = dataset_word(attr->name);
        dataset_keyed_put(&keyed, word.some ? word.value : attr->name, attr);
    }
    struct asm_ asm_ = asm__new();
    uint16_t depth = locals;
    EACH (entry, keyed) {
        const struct ast_attr *attr = entry->value;
        asm__str(&asm_, plan_builder_str(&self->b, entry->key));
        struct types_ty ty = {};
        if (!expr_compile(self, &asm_, &attr->value, scope, &depth, &ty, error))
            return false;
        bool admitted = ty.kind == TYPES_TY_OPTION ? dataset_is_scalar(ty.option) : dataset_is_scalar(&ty);
        if (!admitted)
            return error_err(TEXT("lower-data-value"),
                             format("`{}` is a string, number or bool, or an option of one", attr->name),
                             attr->span, error);
    }
    struct syntax_span at = {};
    if (keyed.count)
        at = keyed.at[keyed.count - 1].value->span;
    uint32_t members = 0;
    if (!expr_members(keyed.count, at, &members, error))
        return false;
    asm__native_props(&asm_, members);
    bool written = false;
    EACH (a, attrs)
        written |= (*a)->written;
    PUSH(bindings, lower_prop_row(GENERATED_PROP_ID_DATASET, plan_builder_code(&self->b, asm_), written));
    return true;
}
