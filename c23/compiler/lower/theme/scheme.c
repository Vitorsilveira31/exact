// contract/lower/src/theme/scheme.rs
#include "../lower.h"

// A token name's key: the role it names, or else the name itself.
struct scheme_key {
    bool role;
    uint8_t x;
    struct slice name;
};

static int scheme_key_order(const void *a, const void *b) {
    const struct scheme_key *x = a, *y = b;
    if (x->role != y->role)
        return x->role ? -1 : 1;
    if (x->role)
        return (int)x->x - (int)y->x;
    return slice_order(&x->name, &y->name);
}

SET(scheme_key_set, struct scheme_key, scheme_key_order);
MAP(scheme_naming, struct scheme_key, struct size_list, scheme_key_order);

static struct scheme_key scheme_key_of(struct slice name) {
    struct u8_slice_pair_option role = theme_role_named(name);
    if (role.some)
        return (struct scheme_key){.role = true, .x = role.value.first};
    return (struct scheme_key){.name = name};
}

// scheme.rs:16-91
struct slice_slice_bool_triple_list scheme_one_scheme_tokens(const struct ast_file *file) {
    struct slice_slice_bool_triple_list out = {};
    struct design design;
    if (file->design.some) {
        struct forma_diagnostic_list parse_error = {};
        if (!syntax_parse(file->design.value.text, &design, &parse_error))
            return out;
    } else if (file->theme.some) {
        design = theme_inline_design(&file->theme.value);
    } else {
        return out;
    }
    // Folded with its packages' tokens, which an app token may name (D11);
    // only the app's own are judged.
    uint32_t app = design.tokens.count;
    struct design_option merged =
        packages_merge((struct design_option){true, design}, file->package_designs).first;
    if (!merged.some)
        return out;
    design = merged.value;
    // As the build stands one in (`profiles`): nothing to judge.
    theme_stand_in_profiles(&design);
    struct folding folding;
    struct forma_diagnostic_list error = {};
    if (!forma_check_design(design, theme_vocab_ref(), &folding, &error))
        return out;
    // A token fixed, or an alias of one (`ink = -exact-label` of a fixed
    // `label`), by every name it answers to.
    // Found from the fixed ones outwards, each name once (linear: the
    // checker bound's sweep), names compared as `same_name` does.
    uint32_t n = folding.tokens.count < folding.design.tokens.count ? folding.tokens.count
                                                                    : folding.design.tokens.count;
    struct scheme_naming naming = {};
    for (uint32_t i = 0; i < n; i++) {
        const struct syntax_token *declared = &folding.design.tokens.at[i];
        if (!declared->whens.count) {
            struct size_list *group =
                scheme_naming_entry(&naming, scheme_key_of(slice_trim(declared->value.value)), nullptr);
            PUSH(group, i);
        }
    }
    struct size_list queue = {};
    for (uint32_t i = 0; i < n; i++) {
        if (folding.tokens.at[i].fixed)
            PUSH(&queue, i);
    }
    struct slice_set fixed = {};
    struct scheme_key_set keys = {};
    size_t *popped;
    while ((popped = POP(&queue))) {
        uint32_t i = *popped;
        const struct forma_check_checked *t = &folding.tokens.at[i];
        const struct syntax_token *declared = &folding.design.tokens.at[i];
        if (!slice_set_add(&fixed, declared->name.value))
            continue;
        slice_set_add(&fixed, t->name);
        struct slice names[] = {declared->name.value, t->name};
        for (size_t k = 0; k < 2; k++) {
            struct scheme_key key = scheme_key_of(names[k]);
            if (scheme_key_set_add(&keys, key)) {
                struct size_list *group = scheme_naming_get(naming, key);
                if (group)
                    EXTEND(&queue, *group);
            }
        }
    }
    struct slice_set judged = {};
    for (uint32_t i = 0; i < app && i < folding.design.tokens.count; i++)
        slice_set_add(&judged, folding.design.tokens.at[i].name.value);
    for (uint32_t i = 0; i < n; i++) {
        const struct syntax_token *declared = &folding.design.tokens.at[i];
        const struct forma_check_checked *t = &folding.tokens.at[i];
        if (slice_set_has(fixed, declared->name.value) || !slice_set_has(judged, declared->name.value))
            continue;
        // Opaque only: a translucent one is an overlay, which reads over
        // either scheme's ground, and a transparent one paints nothing.
        const struct forma_measure_value *one = nullptr;
        EACH (v, t->values) {
            if (v->kind == FORMA_MEASURE_VALUE_COLOR && v->color.kind == FOLD_FOLDED_ONE
                && half_wide(v->color.one).alpha >= 1.0 - 1e-9) {
                one = v;
                break;
            }
        }
        if (!one)
            continue;
        bool every = true;
        EACH (v, t->values) {
            if (v->kind != FORMA_MEASURE_VALUE_COLOR || v->color.kind != FOLD_FOLDED_ONE) {
                every = false;
                break;
            }
        }
        PUSH(&out, {declared->name.value, forma_measure_value_css(one), every});
    }
    return out;
}
