// session/verify/src/failure_view.rs.
#include "failure_view.h"
#include "../../core-engine/development-scene.h"
#include "../../core-engine/development-verify.h"
#include "../../schema/schema.h"
#include "../../scene/scene.h"

struct verify_failure_target_option verify_failure_target_of(const struct plan *plan,
                                                             struct slice name) {
    for (uint32_t i = 0; i < plan->resources.count; i++)
        if (slice_equal(plan_str(plan, plan->resources.at[i].name), name))
            return (struct verify_failure_target_option){
                true, {VERIFY_FAILURE_TARGET_RESOURCE, i}};
    for (uint32_t i = 0; i < plan->mutations.count; i++)
        if (slice_equal(plan_str(plan, plan->mutations.at[i].name), name))
            return (struct verify_failure_target_option){
                true, {VERIFY_FAILURE_TARGET_MUTATION, i}};
    return (struct verify_failure_target_option){};
}

struct verify_failure_target verify_failure_target_at_release(
    struct verify_failure_target target, struct core_engine_core_engine *engine,
    struct slice name) {
    if (target.kind == VERIFY_FAILURE_TARGET_RESOURCE
        && core_engine_core_engine_pending_more(engine, name))
        target.kind = VERIFY_FAILURE_TARGET_TAIL;
    return target;
}

bool verify_failure_target_guards(struct verify_failure_target target, enum opcode op,
                                  uint64_t index) {
    if (target.index != index)
        return false;
    switch (target.kind) {
    case VERIFY_FAILURE_TARGET_RESOURCE:
        return op == OPCODE_FAILED_RESOURCE;
    case VERIFY_FAILURE_TARGET_TAIL:
        return op == OPCODE_FAILED_MORE_RESOURCE;
    case VERIFY_FAILURE_TARGET_MUTATION:
        return op == OPCODE_FAILED_MUTATION;
    }
    return false;
}

bool verify_failure_read(struct core_engine_core_engine *engine,
                         struct verify_failure_target target, bool *read,
                         struct slice *error) {
    struct snapshot_snapshot scene = {};
    if (!dev_read_scene_raw(engine, &scene, error))
        return false;
    struct u32_list order = snapshot_snapshot_reading_order(&scene);
    struct u32_list visible = {};
    EACH (node, order)
        if (!snapshot_snapshot_inert(&scene, *node))
            PUSH(&visible, *node);
    struct u32_option resource = {
        target.kind != VERIFY_FAILURE_TARGET_MUTATION, (uint32_t)target.index};
    struct u32_option mutation = {
        target.kind == VERIFY_FAILURE_TARGET_MUTATION, (uint32_t)target.index};
    return core_engine_core_engine_failure_read(engine, &visible, resource, mutation, read, error);
}

static bool failure_view_guard_code(const struct plan *plan, struct plan_code code,
                                    struct verify_failure_target target) {
    struct bytecode_instruction_bytecode_decode_error_result_list decoded =
        bytecode_instructions_of(plan_code_at(plan, code));
    if (decoded.count != 2 || !decoded.at[0].ok || !decoded.at[1].ok)
        return false;
    enum opcode expected = target.kind == VERIFY_FAILURE_TARGET_TAIL
                               ? OPCODE_FAILED_MORE_RESOURCE
                           : target.kind == VERIFY_FAILURE_TARGET_MUTATION
                               ? OPCODE_FAILED_MUTATION
                               : OPCODE_FAILED_RESOURCE;
    if (decoded.at[0].value.op != expected || !decoded.at[0].value.args.at[0])
        return false;
    return verify_failure_target_guards(target, decoded.at[0].value.op,
                                        decoded.at[0].value.args.at[0])
           && decoded.at[1].value.op == OPCODE_RETURN;
}

static bool failure_view_component_argument(const struct plan *plan, uint32_t use_id,
                                            uint32_t derive_id, struct plan_code *argument) {
    if (use_id >= plan->component_uses.count)
        return false;
    const struct component_uses_row *use = &plan->component_uses.at[use_id];
    if (use->def >= plan->component_defs.count)
        return false;
    const struct component_defs_row *definition = &plan->component_defs.at[use->def];
    for (uint32_t i = 0; i < definition->props.len; i++) {
        if (definition->props.start + i != derive_id || i >= use->args.len)
            continue;
        *argument = plan->args.at[use->args.start + i].expr;
        return true;
    }
    return false;
}

static struct u32_option failure_view_first_enclosing_arm(const struct plan *plan,
                                                           struct u32_option parent,
                                                           struct u32_option arm) {
    uint32_t remaining = plan->nodes.count + plan->regions.count + 1;
    while (remaining--) {
        if (arm.some)
            return arm;
        if (!parent.some || parent.value >= plan->nodes.count)
            return (struct u32_option){};
        const struct nodes_row *node = &plan->nodes.at[parent.value];
        parent = node->parent;
        arm = node->arm;
    }
    return (struct u32_option){};
}

// Unwinds the Some and singleton List constructors made by resolved aliases.
static bool failure_view_argument_alias(const struct plan *plan, uint32_t use_id,
                                        struct plan_code code, struct u32_option arm,
                                        struct plan_code *argument) {
    enum opcode constructors[321];
    uint32_t constructor_count = 0;
    for (uint32_t pass = 0; pass <= 320; pass++) {
        struct bytecode_instruction_bytecode_decode_error_result_list decoded =
            bytecode_instructions_of(plan_code_at(plan, code));
        if (!decoded.count)
            return false;
        for (uint32_t i = 0; i < decoded.count; i++)
            if (!decoded.at[i].ok)
                return false;
        uint32_t ops = decoded.count - 1;
        if (decoded.at[ops].value.op != OPCODE_RETURN)
            return false;
        while (ops && constructor_count) {
            const struct bytecode_instruction *last = &decoded.at[ops - 1].value;
            enum opcode constructor = constructors[constructor_count - 1];
            if (last->op != constructor
                || (constructor == OPCODE_LIST && last->args.at[0] != 1))
                break;
            ops--;
            constructor_count--;
        }
        if (ops != 1)
            return false;
        const struct bytecode_instruction *op = &decoded.at[0].value;
        if (op->op == OPCODE_LOAD_DERIVE) {
            uint32_t derive_id = (uint32_t)op->args.at[0];
            if (failure_view_component_argument(plan, use_id, derive_id, argument))
                return constructor_count == 0;
            if (derive_id >= plan->derives.count)
                return false;
            const struct derives_row *derive = &plan->derives.at[derive_id];
            code = derive->body;
            arm = derive->owner;
            continue;
        }
        if (op->op != OPCODE_LOAD_ITEM && op->op != OPCODE_LOAD_BOUND)
            return false;
        uint64_t depth = op->args.at[0];
        if (depth > 320)
            return false;
        bool resolved = false;
        for (uint64_t i = 0; i <= depth; i++) {
            if (!arm.some || arm.value >= plan->arms.count)
                return false;
            uint32_t region_id = plan->arms.at[arm.value].region;
            if (region_id >= plan->regions.count)
                return false;
            const struct regions_row *region = &plan->regions.at[region_id];
            if (i == depth) {
                if (op->op == OPCODE_LOAD_ITEM && region->kind == REGION_KIND_EACH)
                    constructors[constructor_count++] = OPCODE_LIST;
                else if (op->op == OPCODE_LOAD_BOUND && region->kind == REGION_KIND_MATCH)
                    constructors[constructor_count++] = OPCODE_SOME;
                else
                    return false;
                code = region->subject;
                resolved = true;
            }
            arm = failure_view_first_enclosing_arm(plan, region->parent, region->arm);
        }
        if (!resolved)
            return false;
    }
    return false;
}

static bool failure_view_alias_guard(const struct plan *plan, struct plan_code code,
                                     uint32_t use_id, struct u32_option arm,
                                     struct verify_failure_target target) {
    struct plan_code argument = {};
    return failure_view_argument_alias(plan, use_id, code, arm, &argument)
           && failure_view_guard_code(plan, argument, target);
}

static struct slice_option failure_view_test_id(const struct plan *plan,
                                                const struct nodes_row *node,
                                                uint32_t use_id, bool has_use) {
    struct slice_option direct = sites_literal_text(plan, node, GENERATED_PROP_ID_TEST_ID);
    if (direct.some || !has_use)
        return direct;
    for (uint32_t i = 0; i < node->bindings.len; i++) {
        const struct bindings_row *binding = &plan->bindings.at[node->bindings.start + i];
        if (binding->kind != BINDING_KIND_PROP || binding->id != GENERATED_PROP_ID_TEST_ID)
            continue;
        struct plan_code argument = {};
        if (!failure_view_argument_alias(plan, use_id, binding->expr, node->arm, &argument))
            return (struct slice_option){};
        struct u32_option string = bytecode_direct(plan_code_at(plan, argument), OPCODE_STR);
        return string.some ? (struct slice_option){
                                 true, plan_str(plan, (struct str_id){string.value})}
                           : (struct slice_option){};
    }
    return (struct slice_option){};
}

static bool failure_view_arm_guard(const struct plan *plan, uint32_t arm_id,
                                   bool has_use, uint32_t use_id,
                                   struct verify_failure_target target) {
    if (arm_id >= plan->arms.count)
        return false;
    uint32_t region_id = plan->arms.at[arm_id].region;
    if (region_id >= plan->regions.count)
        return false;
    const struct regions_row *region = &plan->regions.at[region_id];
    if (region->kind != REGION_KIND_WHEN || !region->arms.len
        || region->arms.start != arm_id)
        return false;
    return failure_view_guard_code(plan, region->subject, target)
           || (has_use && failure_view_alias_guard(plan, region->subject, use_id,
                                                    region->arm, target));
}

static struct u32_list failure_view_arm_chain(const struct plan *plan,
                                              struct u32_option parent,
                                              struct u32_option arm) {
    struct u32_list chain = {};
    uint32_t remaining = plan->nodes.count + plan->regions.count + 1;
    while (remaining--) {
        if (arm.some) {
            if (arm.value >= plan->arms.count)
                break;
            uint32_t region_id = plan->arms.at[arm.value].region;
            if (region_id >= plan->regions.count)
                break;
            PUSH(&chain, arm.value);
            const struct regions_row *region = &plan->regions.at[region_id];
            parent = region->parent;
            arm = region->arm;
        } else if (parent.some) {
            if (parent.value >= plan->nodes.count)
                break;
            const struct nodes_row *owner = &plan->nodes.at[parent.value];
            parent = owner->parent;
            arm = owner->arm;
        } else {
            break;
        }
    }
    return chain;
}

static bool failure_view_node_witness(const struct plan *plan, uint32_t node_id,
                                      bool has_use, uint32_t use_id,
                                      struct verify_failure_target target) {
    if (node_id >= plan->nodes.count)
        return false;
    const struct nodes_row *node = &plan->nodes.at[node_id];
    if (!failure_view_test_id(plan, node, use_id, has_use).some)
        return false;
    struct u32_list body =
        failure_view_arm_chain(plan, node->parent, node->arm);
    struct u32_list caller = {};
    uint32_t body_count = body.count;
    if (has_use) {
        if (use_id >= plan->component_uses.count)
            return false;
        const struct component_uses_row *use = &plan->component_uses.at[use_id];
        caller = failure_view_arm_chain(plan, use->parent, use->arm);
        if (body_count)
            body_count--;
    }
    for (uint32_t i = 0; i < caller.count; i++)
        if (failure_view_arm_guard(plan, caller.at[i], false, 0, target))
            return true;
    for (uint32_t i = 0; i < body_count; i++)
        if (failure_view_arm_guard(plan, body.at[i], has_use, use_id, target))
            return true;
    return false;
}

struct slice_option verify_failure_witness(const struct plan *plan,
                                           struct verify_failure_target target) {
    for (uint32_t node_id = 0; node_id < plan->nodes.count; node_id++) {
        const struct nodes_row *node = &plan->nodes.at[node_id];
        struct u32_list chain =
            failure_view_arm_chain(plan, node->parent, node->arm);
        bool component_body = false;
        uint32_t component_arm = 0;
        if (chain.count) {
            component_arm = chain.at[chain.count - 1];
            uint32_t region = plan->arms.at[component_arm].region;
            component_body = plan_is_component_region(plan, region);
        }
        if (!component_body) {
            if (failure_view_node_witness(plan, node_id, false, 0, target))
                return failure_view_test_id(plan, node, 0, false);
            continue;
        }
        for (uint32_t use_id = 0; use_id < plan->component_uses.count; use_id++) {
            const struct component_uses_row *use = &plan->component_uses.at[use_id];
            if (use->def >= plan->component_defs.count
                || plan->component_defs.at[use->def].arm != component_arm)
                continue;
            if (failure_view_node_witness(plan, node_id, true, use_id, target))
                return failure_view_test_id(plan, node, use_id, true);
        }
    }
    return (struct slice_option){};
}
