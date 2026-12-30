// engine/core/src/style_ir/tokens.rs
#include "../core.h"

// A declaration on the path of one walk through the `var()` references, with its fallback.
struct tokens_path_step {
    size_t index;
    struct value_style_value_option fallback;
};
LIST(tokens_path_list, struct tokens_path_step);

struct cascade_context {
    const struct token_work *work;
};

// The cascade of a token: by token, and within a token the later declaration first.
static int declaration_cascade(void *context, const void *a, const void *b) {
    token_work_visit(((struct cascade_context *)context)->work);
    const struct tokens_declaration *x = a, *y = b;
    if (x->token != y->token)
        return x->token < y->token ? -1 : 1;
    if (x->order != y->order)
        return x->order > y->order ? -1 : 1;
    return 0;
}

// `Vec::dedup_by_key(|d| d.token)`: nonzero when the two declarations have different tokens.
static int declaration_token_differs(const void *a, const void *b) {
    return ((const struct tokens_declaration *)a)->token != ((const struct tokens_declaration *)b)->token;
}

// The index of `token` in the sorted `local`, or `found` false. The probes are those of Rust's
// `binary_search_by_key`, each one a visit.
static size_t tokens_find(const struct token_work *work, struct tokens_declaration_list local, uint16_t token,
                          bool *found) {
    if (!local.count) {
        *found = false;
        return 0;
    }
    size_t base = 0, size = local.count;
    while (size > 1) {
        size_t half = size / 2, mid = base + half;
        token_work_visit(work);
        if (local.at[mid].token <= token)
            base = mid;
        size -= half;
    }
    token_work_visit(work);
    *found = local.at[base].token == token;
    return base + (!*found && local.at[base].token < token);
}

static struct tokens_resolution resolution_done(struct value_style_value_option value) {
    return (struct tokens_resolution){.kind = TOKENS_RESOLUTION_DONE, .done = value};
}

// tokens.rs:17-23
struct tokens_declaration tokens_declaration(uint16_t token, size_t order, struct style_operand operand) {
    return (struct tokens_declaration){
        .token = token,
        .order = order,
        .resolution = {.kind = TOKENS_RESOLUTION_FRESH, .fresh = operand},
    };
}

// tokens.rs:25-122
bool tokens_resolve_tokens(struct tokens_declaration_list local, const struct computed_style *parent,
                           const struct token_work *work, struct style_ir_tokens *out,
                           struct core_fault *error) {
    struct u16_value_style_value_option_pair_list inherited =
        parent ? computed_style_custom_tokens(parent) : (struct u16_value_style_value_option_pair_list){};
    if (!local.count) {
        if (parent && style_ir_tokens_deref(&parent->tokens).count == inherited.count) {
            out->value = SHARE(parent->tokens.value);
            return true;
        }
        struct u16_value_style_value_option_pair_list copy;
        TRY(inline_copy_slice_u16_value_style_value_option_pair(inherited, &copy, error));
        out->value = BOX(copy);
        return true;
    }
    // Within a token the last matching declaration wins the cascade.
    struct cascade_context cascade = {work};
    SORT_WITH(&local, declaration_cascade, &cascade);
    DEDUP(&local, declaration_token_differs);

    struct tokens_path_list path = {};
    for (size_t start = 0; start < local.count; start++) {
        size_t at = start;
        struct value_style_value_option value;
        for (;;) {
            token_work_visit(work);
            struct tokens_resolution resolution = local.at[at].resolution;
            if (resolution.kind == TOKENS_RESOLUTION_DONE) {
                value = resolution.done;
                break;
            }
            if (resolution.kind == TOKENS_RESOLUTION_ACTIVE) {
                // Fallbacks inside a cycle do not validate any of its members.
                for (uint32_t k = (uint32_t)resolution.active; k < path.count; k++) {
                    token_work_visit(work);
                    local.at[path.at[k].index].resolution =
                        resolution_done((struct value_style_value_option){});
                }
                path.count = (uint32_t)resolution.active;
                value = (struct value_style_value_option){};
                break;
            }
            struct style_operand operand = resolution.fresh;
            if (operand.kind == STYLE_OPERAND_VALUE || operand.kind == STYLE_OPERAND_IMPLIED) {
                value = (struct value_style_value_option){
                    true, operand.kind == STYLE_OPERAND_VALUE ? operand.value : operand.implied};
                local.at[at].resolution = resolution_done(value);
                break;
            }
            local.at[at].resolution =
                (struct tokens_resolution){.kind = TOKENS_RESOLUTION_ACTIVE, .active = path.count};
            PUSH(&path, ((struct tokens_path_step){at, operand.var.fallback}));
            bool found;
            size_t next = tokens_find(work, local, operand.var.token, &found);
            if (!found) {
                value = parent ? computed_style_token(parent, operand.var.token)
                               : (struct value_style_value_option){};
                break;
            }
            at = next;
        }
        struct tokens_path_step *step;
        while ((step = POP(&path))) {
            token_work_visit(work);
            if (!value.some)
                value = step->fallback;
            local.at[step->index].resolution = resolution_done(value);
        }
    }

    // The visits of this walk over the two sorted lists, as in Rust.
    if (inherited.count) {
        size_t inh = 0;
        for (uint32_t i = 0; i < local.count; i++) {
            token_work_visit(work);
            while (inh < inherited.count && inherited.at[inh].first < local.at[i].token) {
                token_work_visit(work);
                inh++;
            }
            if (inh < inherited.count && inherited.at[inh].first == local.at[i].token)
                inh++;
        }
    }

    struct u16_value_style_value_option_pair_list tokens = {};
    size_t inh = 0;
    for (uint32_t i = 0; i < local.count; i++) {
        struct tokens_declaration *d = &local.at[i];
        while (inh < inherited.count && inherited.at[inh].first < d->token) {
            token_work_visit(work);
            PUSH(&tokens, inherited.at[inh++]);
        }
        if (inh < inherited.count && inherited.at[inh].first == d->token)
            inh++;
        if (d->resolution.kind != TOKENS_RESOLUTION_DONE)
            UNREACHABLE("internal error: entered unreachable code");
        PUSH(&tokens, ((struct u16_value_style_value_option_pair){d->token, d->resolution.done}));
    }
    while (inh < inherited.count)
        PUSH(&tokens, inherited.at[inh++]);
    out->value = BOX(tokens);
    return true;
}
