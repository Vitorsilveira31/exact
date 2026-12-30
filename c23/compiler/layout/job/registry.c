// layout/api/src/job/registry.rs
#include "../layout.h"

static bool solver_registry_frame_non_leaf(const struct solver_registry *self, const struct job_question *q,
                                           struct solver_frame **out, struct layout_refusal *error);

// A solver that is not linked answers with its name.
static bool registry_unlinked(struct slice solver, struct layout_refusal *error) {
    *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_UNLINKED_SOLVER, .unlinked_solver = solver};
    return false;
}

static bool registry_unlinked_flex(struct node_key node, const struct question_kind *kind,
                                   struct solver_frame **out, struct layout_refusal *error) {
    (void)node, (void)kind, (void)out;
    return registry_unlinked(TEXT("flex"), error);
}

static bool registry_unlinked_grid(struct node_key node, const struct question_kind *kind,
                                   struct solver_frame **out, struct layout_refusal *error) {
    (void)node, (void)kind, (void)out;
    return registry_unlinked(TEXT("grid"), error);
}

static bool registry_unlinked_table(struct node_key node, const struct question_kind *kind,
                                    struct solver_frame **out, struct layout_refusal *error) {
    (void)node, (void)kind, (void)out;
    return registry_unlinked(TEXT("table"), error);
}

static bool registry_unlinked_sticky(struct node_key node, const struct question_kind *kind,
                                     struct solver_frame **out, struct layout_refusal *error) {
    (void)node, (void)kind, (void)out;
    return registry_unlinked(TEXT("sticky"), error);
}

static bool registry_unlinked_columns(struct node_key node, const struct question_kind *kind,
                                      struct solver_frame **out, struct layout_refusal *error) {
    (void)node, (void)kind, (void)out;
    return registry_unlinked(TEXT("columns"), error);
}

static bool registry_unlinked_shapes(struct node_key node, const struct question_kind *kind,
                                     struct solver_frame **out, struct layout_refusal *error) {
    (void)node, (void)kind, (void)out;
    return registry_unlinked(TEXT("shapes"), error);
}

static bool registry_unlinked_balance(struct node_key node, const struct question_kind *kind,
                                      struct solver_frame **out, struct layout_refusal *error) {
    (void)node, (void)kind, (void)out;
    return registry_unlinked(TEXT("balance"), error);
}

// registry.rs:6-8
bool solver_registry_is_default(const struct solver_registry *self) {
    return !self->configured
           || (self->configured_active && !self->configured_active(self->configured_active_context));
}

// registry.rs:10-12
bool solver_registry_has_leaf_factory(const struct solver_registry *self) {
    return self->leaf != nullptr;
}

// registry.rs:13-27
struct solver_registry solver_registry_new(bool (*block)(struct node_key, const struct question_kind *,
                                                         struct solver_frame **out,
                                                         struct layout_refusal *error)) {
    return (struct solver_registry){
        .block = block,
        .flex = registry_unlinked_flex,
        .grid = registry_unlinked_grid,
        .table = registry_unlinked_table,
        .sticky = registry_unlinked_sticky,
        .columns = registry_unlinked_columns,
        .shapes = registry_unlinked_shapes,
        .balance = registry_unlinked_balance,
    };
}

// registry.rs:37-43
void solver_registry_register_measured_leaves(struct solver_registry *self) {
    static const struct leaf_factory MEASURED_LEAVES = {
        .frame = leaf_frame,
        .answer = leaf_answer_inline,
        .apply_offer = leaf_apply_block_offer,
    };
    self->leaf = &MEASURED_LEAVES;
}

// registry.rs:45-50
struct solver_frame_mut_layout_refusal_result_option solver_registry_configured_frame(
    const struct solver_registry *self, const struct job_question *q) {
    if (!self->configured)
        return (struct solver_frame_mut_layout_refusal_result_option){};
    return self->configured(self->configured_context, q);
}

// registry.rs:52-58
static bool solver_registry_frame_non_leaf(const struct solver_registry *self, const struct job_question *q,
                                           struct solver_frame **out, struct layout_refusal *error) {
    struct solver_frame_mut_layout_refusal_result_option configured =
        solver_registry_configured_frame(self, q);
    if (configured.some) {
        struct solver_frame_mut_layout_refusal_result result = configured.value;
        if (result.ok) {
            *out = result.value;
            return true;
        }
        *error = result.error;
        return false;
    }
    return solver_registry_factory(self, q->solver, q->node, &q->kind, out, error);
}

// registry.rs:61-72
bool solver_registry_factory(const struct solver_registry *self, enum solver solver, struct node_key arg2,
                             const struct question_kind *arg3, struct solver_frame **out,
                             struct layout_refusal *error) {
    switch (solver) {
    case SOLVER_BLOCK:
        return self->block(arg2, arg3, out, error);
    case SOLVER_FLEX:
        return self->flex(arg2, arg3, out, error);
    case SOLVER_GRID:
        return self->grid(arg2, arg3, out, error);
    case SOLVER_TABLE:
        return self->table(arg2, arg3, out, error);
    case SOLVER_STICKY:
        return self->sticky(arg2, arg3, out, error);
    case SOLVER_COLUMNS:
        return self->columns(arg2, arg3, out, error);
    case SOLVER_SHAPES:
        return self->shapes(arg2, arg3, out, error);
    case SOLVER_BALANCE:
        return self->balance(arg2, arg3, out, error);
    }
    UNREACHABLE("unknown solver");
}

// registry.rs:78-101
bool registry_probe_builtin(const struct solver_registry *registry, struct job_state *state,
                            enum solver solver, size_t slot) {
    struct job_question q = {
        .solver = solver,
        .kind = {QUESTION_KIND_LAYOUT, .layout = constraint_space_default()},
    };
    struct solver_frame *frame = nullptr;
    struct layout_refusal refusal = {};
    bool ok = false;
    if (solver_registry_frame_non_leaf(registry, &q, &frame, &refusal)) {
        bool allowed = frame->allows_cold_inline_dispatch(frame->self);
        if (allowed || frame->prepare_for_pool(frame->self))
            state->cold_dispatch.at[slot] = frame;
        ok = allowed;
    }
    state->builtin_solvers.at[slot] = ok ? 2 : 1;
    return ok;
}
