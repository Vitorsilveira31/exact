// forma/src/check/fold_tokens.rs
#include "../forma.h"

// The checker's names for the folds: the scope answers them, as `Names` does in the Rust.
static bool scope_named(void *self, struct slice name, struct fold_named *out, struct fold_error *error) {
    return forma_scope_scope_named(self, name, out, error);
}

static bool scope_base(void *self, struct slice name) {
    return forma_scope_scope_base(self, name);
}

static struct fold_runtime_dial_option scope_runtime(void *self, struct slice name) {
    return forma_scope_scope_runtime(self, name);
}

static struct fold_error scope_runtime_use(void *self, size_t dial, bool mixed) {
    return forma_scope_scope_runtime_use(self, dial, mixed);
}

static struct fold_names scope_names(struct forma_scope_scope *scope) {
    return (struct fold_names){
        .self = scope,
        .named = scope_named,
        .base = scope_base,
        .runtime = scope_runtime,
        .runtime_use = scope_runtime_use,
    };
}

static struct fold_folded_option check_checker_fold_at(struct check_checker *self, size_t tuple,
                                                       const struct syntax_at_slice *value);

// `.map(Value::Color)` of a folded colour.
static struct forma_measure_value_option color_value(struct fold_folded_option folded) {
    if (!folded.some)
        return (struct forma_measure_value_option){};
    return (struct forma_measure_value_option){true,
                                               {.kind = FORMA_MEASURE_VALUE_COLOR, .color = folded.value}};
}

// A refusal of a fold: reported unless its id is empty, which is a refusal already reported.
static struct forma_measure_value_option fold_refused(struct check_checker *self,
                                                      const struct syntax_at_slice *value,
                                                      struct fold_error error) {
    if (error.id.length)
        check_checker_at_slice(self, value, error.id, error.message);
    return (struct forma_measure_value_option){};
}

// Whether a value's items are one measure, which a colour may only vary by when the kernel picks a slice
// without the scheme: a single function of `calc`-like names, or a single number, percentage, dimension or string.
static bool is_measure(struct item_list items) {
    if (items.count == 1 && items.at[0].kind == ITEM_FUNC)
        return slice_in(items.at[0].func.name, "calc", "min", "max", "clamp", "round");
    if (items.count == 1) {
        enum item_kind kind = items.at[0].kind;
        return kind == ITEM_NUMBER || kind == ITEM_PERCENT || kind == ITEM_DIM || kind == ITEM_STR;
    }
    return true;
}

// fold_tokens.rs:266-319
struct forma_measure_value_option check_checker_fold_kind(struct check_checker *self, size_t tuple,
                                                          const struct syntax_at_slice *value,
                                                          enum measure_kind kind) {
    struct forma_measure_value_option_option inherited =
        check_checker_inherited_value(self, tuple, value, kind);
    if (inherited.some)
        return inherited.value;
    if (kind == MEASURE_KIND_COLOR)
        return color_value(check_checker_fold_at(self, tuple, value));
    // A shadow list's commas are its own, and a family's: their folds split the text.
    bool shadow = kind == MEASURE_KIND_BOX_SHADOW || kind == MEASURE_KIND_TEXT_SHADOW
                  || kind == MEASURE_KIND_TYPE || kind == MEASURE_KIND_FAMILY;
    struct item_list items = {};
    struct slice why = {};
    if (!css_parse(value->value, &items, &why)) {
        if (!shadow) {
            check_checker_at_slice(self, value, css_refusal_id(value->value, why), why);
            return (struct forma_measure_value_option){};
        }
        items = (struct item_list){};
    }
    struct forma_scope_scope scope = {self, tuple};
    struct fold_names names = scope_names(&scope);
    struct fold_error error = {};
    switch (kind) {
    case MEASURE_KIND_LENGTH: {
        struct measure_length length = {};
        if (measure_length(items, &names, self->named_length, self->named_length_context, &length, &error))
            return (struct forma_measure_value_option){
                true, {.kind = FORMA_MEASURE_VALUE_LENGTH, .length = length}};
        break;
    }
    case MEASURE_KIND_BOX_SHADOW:
    case MEASURE_KIND_TEXT_SHADOW: {
        struct shadows folded = {};
        if (shadow_fold(value->value, kind == MEASURE_KIND_TEXT_SHADOW, &names, &folded, &error))
            return (struct forma_measure_value_option){
                true, {.kind = FORMA_MEASURE_VALUE_SHADOW, .shadow = folded}};
        break;
    }
    case MEASURE_KIND_DURATION: {
        double ms = 0;
        if (motion_duration(items, &names, &ms, &error))
            return (struct forma_measure_value_option){
                true, {.kind = FORMA_MEASURE_VALUE_DURATION, .duration = ms}};
        break;
    }
    case MEASURE_KIND_EASING: {
        struct slice easing = {};
        if (motion_easing(items, &names, &easing, &error))
            return (struct forma_measure_value_option){
                true, {.kind = FORMA_MEASURE_VALUE_EASING, .easing = easing}};
        break;
    }
    case MEASURE_KIND_TYPE: {
        struct typeface_type folded = {};
        if (typeface_fold(value->value, &names, self->named_length, self->named_length_context, &folded,
                          &error))
            return (struct forma_measure_value_option){true,
                                                       {.kind = FORMA_MEASURE_VALUE_TYPE, .type = folded}};
        break;
    }
    case MEASURE_KIND_FAMILY: {
        struct slice family = {};
        if (forma_typeface_family(value->value, &names, &family, &error))
            return (struct forma_measure_value_option){
                true, {.kind = FORMA_MEASURE_VALUE_FAMILY, .family = family}};
        break;
    }
    default: {
        double number = 0;
        if (measure_number(items, &names, &number, &error))
            return (struct forma_measure_value_option){
                true, {.kind = FORMA_MEASURE_VALUE_NUMBER, .number = number}};
        break;
    }
    }
    return fold_refused(self, value, error);
}

// fold_tokens.rs:321-345
void check_checker_note_bases(struct check_checker *self, const struct forma_measure_value *v) {
    // An unset base name it reads bare, noted on the token folding.
    // And each an expression over base names reads (stage 12 B2),
    // and a shadow's lengths (B3).
    struct slice_list named = {};
    switch (v->kind) {
    case FORMA_MEASURE_VALUE_LENGTH:
        if (v->length.kind == MEASURE_LENGTH_NAMED)
            PUSH(&named, v->length.named);
        else if (v->length.kind == MEASURE_LENGTH_BASE)
            named = residual_bases(&v->length.base);
        else
            return;
        break;
    case FORMA_MEASURE_VALUE_SHADOW:
        named = shadows_bases(&v->shadow);
        break;
    case FORMA_MEASURE_VALUE_TYPE:
        if (v->type.size.kind != MEASURE_LENGTH_NAMED)
            return;
        PUSH(&named, v->type.size.named);
        break;
    default:
        return;
    }
    if (!self->stack.count)
        return;
    size_t i = self->stack.at[self->stack.count - 1];
    EACH (n, named) {
        if (!slice_list_has(self->bases, *n))
            continue;
        check_checker_note_base(self, *n);
        if (!slice_list_has(self->based.at[i], *n))
            PUSH(&self->based.at[i], *n);
    }
}

// fold_tokens.rs:347-367
static struct fold_folded_option check_checker_fold_at(struct check_checker *self, size_t tuple,
                                                       const struct syntax_at_slice *value) {
    struct item_list items = {};
    struct slice why = {};
    if (!css_parse(value->value, &items, &why)) {
        check_checker_at_slice(self, value, css_refusal_id(value->value, why), why);
        return (struct fold_folded_option){};
    }
    struct forma_scope_scope scope = {self, tuple};
    struct fold_names names = scope_names(&scope);
    struct fold_folded folded = {};
    struct fold_error error = {};
    if (fold_color(items, &names, &folded, &error))
        return (struct fold_folded_option){true, folded};
    if (error.id.length)
        check_checker_at_slice(self, value, error.id, error.message);
    return (struct fold_folded_option){};
}

// fold_tokens.rs:372-432
struct fold_folded_option check_checker_under_value(struct check_checker *self, size_t i, size_t tuple,
                                                    size_t w, struct size_option base) {
    const struct syntax_token *t = &self->design->tokens.at[i];
    const struct when *when = &t->whens.at[w];
    const struct syntax_at_slice *base_value = base.some ? &t->whens.at[base.value].value : &t->value;
    // The kernel picks a slice without knowing the scheme, so only a
    // colour may vary by such an axis.
    const struct syntax_at_slice *sides[] = {base_value, &when->value};
    for (size_t k = 0; k < 2; k++) {
        struct item_list items = {};
        struct slice why = {};
        if (css_parse(sides[k]->value, &items, &why) && is_measure(items)) {
            struct syntax_at_unit at = {when->line, when->col};
            check_checker_at_unit(
                self, &at, TEXT("forma-under-kind"),
                TEXT("only a colour may vary by an axis `under scheme=dark`: the kernel picks a "
                     "length's slice without knowing the scheme"));
            return (struct fold_folded_option){};
        }
    }
    struct fold_folded_option light = check_checker_fold_at(self, tuple, base_value);
    if (!light.some)
        return (struct fold_folded_option){};
    struct fold_folded_option dark = check_checker_fold_at(self, tuple, &when->value);
    if (!dark.some)
        return (struct fold_folded_option){};
    struct syntax_at_unit at = {when->line, when->col};
    const struct fold_folded *host = light.value.kind == FOLD_FOLDED_HOST  ? &light.value
                                     : dark.value.kind == FOLD_FOLDED_HOST ? &dark.value
                                                                           : nullptr;
    if (host) {
        check_checker_at_unit(self, &at, TEXT("forma-under-role"),
                              format("`{}` has no light side to keep under an axis `under scheme=dark`, and "
                                     "a `light-dark()` with a "
                                     "role as a side is not supported yet: write the light and dark colours",
                                     fold_folded_css(host)));
        return (struct fold_folded_option){};
    }
    struct half keep = {};
    const struct fold_host *keep_error = nullptr;
    if (!fold_folded_side(&light.value, false, &keep, &keep_error))
        return (struct fold_folded_option){};
    struct half dark_side = {};
    switch (dark.value.kind) {
    case FOLD_FOLDED_ONE:
        dark_side = dark.value.one;
        break;
    case FOLD_FOLDED_PAIR:
        if (!check_same(dark.value.pair.first, keep)) {
            check_checker_at_unit(self, &at, TEXT("forma-under-light"),
                                  format("the light side `{}` is not the default's `{}`: an axis `under "
                                         "scheme=dark` varies the dark "
                                         "side only",
                                         half_css(dark.value.pair.first), half_css(keep)));
            return (struct fold_folded_option){};
        }
        dark_side = dark.value.pair.second;
        break;
    default:
        return (struct fold_folded_option){};
    }
    return (struct fold_folded_option){true, {.kind = FOLD_FOLDED_PAIR, .pair = {keep, dark_side}}};
}

// fold_tokens.rs:434-452
void check_checker_completeness(struct check_checker *self) {
    const struct design *design = self->design;
    struct size_set moving = {};
    EACH (sets, self->used)
        EACH (i, *sets)
            size_set_add(&moving, *i);
    EACH (d, design->dials) {
        struct size_dial_value_pair *entry = slice_size_dial_value_pair_map_get(self->dials, d->name.value);
        if (!entry)
            continue;
        if (!size_set_has(moving, entry->first))
            check_checker_at_slice(
                self, &d->name, TEXT("forma-dial-inert"),
                format("`{}` moves no token; every dial moves at least one", d->name.value));
    }
}

// fold_tokens.rs:454-476
void check_checker_exports(struct check_checker *self) {
    if (!self->design->exports.some)
        return;
    EACH (e, self->design->exports.value) {
        struct slice_slice_pair_option role = check_checker_role_key(self, e->value);
        struct slice key = role.some ? slice_ascii_lower(role.value.second) : e->value;
        bool has = slice_size_map_has(self->names, key);
        // An icon may be exported too: generated bindings name it (D12).
        bool icon = slice_set_has(self->icons, e->value);
        if (!has && !icon)
            check_checker_at_slice(self, e, TEXT("forma-unknown-token"),
                                   format("`{}` is no token this design declares", e->value));
    }
}
