// The shared click listener for sibling columns in web/src/shapes.rs.
#include "shapes.h"
#include "action-body.h"
#include "cold-controls.h"
#include "emit-expr.h"
#include "inert.h"
#include "publish.h"
#include "../core-regions/core-regions.h"

struct column_shape {
    uint32_t root, button, text, action;
    bool stringify;
};

static struct packed_site_list children(const struct web_projection *context, uint32_t node) {
    struct schedule_group group = {.kind = SCHEDULE_GROUP_NODE, .node = node};
    return topology_children(context->tree, group);
}

static bool only(const struct web_projection *context, uint32_t node, uint32_t *child) {
    struct packed_site_list next = children(context, node);
    if (next.count != 1)
        return false;
    struct schedule_site site = packed_site_unpack(next.at[0]);
    if (site.kind != SCHEDULE_SITE_NODE)
        return false;
    *child = site.node;
    return true;
}

static bool slot_text(const struct plan *plan, struct plan_code code, bool *cast) {
    struct bytecode_instruction_bytecode_decode_error_result_list ops = bytecode_instructions(plan_code(plan, code));
    if ((ops.count != 2 && ops.count != 3) || !ops.at[0].ok || ops.at[0].value.op != OPCODE_LOAD_SLOT
        || !ops.at[ops.count - 1].ok || ops.at[ops.count - 1].value.op != OPCODE_RETURN)
        return false;
    *cast = ops.count == 3;
    if (*cast && (!ops.at[1].ok || ops.at[1].value.op != OPCODE_CALL || ops.at[1].value.args.at[0] != STDLIB_TO_STRING))
        return false;
    uint32_t slot = ops.at[0].value.args.at[0];
    return !plan_slot(plan, slot)->owner.some && !(plan->router.some && plan->router.value == slot);
}

static bool literal_properties(const struct plan *plan, const struct nodes_row *node, struct column_shape *shape) {
    bool found = false;
    EACH (binding, sites_node_bindings(plan, node)) {
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_HATCH))
            continue;
        if (node->node_type == GENERATED_NODE_TYPE_TEXT && bindings_row_is_prop(*binding, GENERATED_PROP_ID_TEXT)) {
            found = slot_text(plan, binding->expr, &shape->stringify);
            continue;
        }
        if (node->node_type == GENERATED_NODE_TYPE_CONTROL && bindings_row_is_prop(*binding, GENERATED_PROP_ID_TEST_ID)) {
            if (!native_tables_literal_string(plan, binding->expr).some)
                return false;
            continue;
        }
        if (binding->written || !unsettled_is_literal(plan, plan_code(plan, binding->expr)))
            return false;
        if (node->node_type == GENERATED_NODE_TYPE_VIEW && bindings_row_is_style(*binding, GENERATED_STYLE_ID_FLEX_DIRECTION))
            found = slice_is(native_tables_literal_string(plan, binding->expr).value, "column");
        if (node->node_type == GENERATED_NODE_TYPE_CONTROL && bindings_row_is_prop(*binding, GENERATED_PROP_ID_TYPE))
            found = slice_is(native_tables_literal_string(plan, binding->expr).value, "button");
    }
    return found;
}

static bool candidate(const struct web_projection *context, uint32_t root, struct column_shape *shape) {
    const struct plan *plan = context->plan;
    shape->root = root;
    if (plan->nodes.at[root].node_type != GENERATED_NODE_TYPE_VIEW || !only(context, root, &shape->button)
        || !only(context, shape->button, &shape->text) || children(context, shape->text).count)
        return false;
    const struct nodes_row *column = &plan->nodes.at[root];
    const struct nodes_row *button = &plan->nodes.at[shape->button];
    const struct nodes_row *text = &plan->nodes.at[shape->text];
    if (button->node_type != GENERATED_NODE_TYPE_CONTROL || text->node_type != GENERATED_NODE_TYPE_TEXT
        || column->surface.some || button->surface.some || text->surface.some || column->handlers.len
        || button->handlers.len != 1 || text->handlers.len)
        return false;
    const struct handlers_row *handler = plan_handler(plan, button->handlers.start);
    if (handler->event != EVENT_KIND_PRESS || handler->args.len != plan_action(plan, handler->action)->params.len)
        return false;
    shape->action = handler->action;
    for (uint32_t i = 0; i < handler->args.len; i++)
        if (!unsettled_is_literal(plan, plan_code(plan, plan_arg(plan, handler->args.start + i)->expr)))
            return false;
    return literal_properties(plan, column, shape) && literal_properties(plan, button, shape)
           && literal_properties(plan, text, shape);
}

static bool same(const struct plan *plan, uint32_t left, uint32_t right) {
    struct bindings_row_list a = sites_node_bindings(plan, &plan->nodes.at[left]);
    struct bindings_row_list b = sites_node_bindings(plan, &plan->nodes.at[right]);
    if (a.count != b.count)
        return false;
    for (uint32_t i = 0; i < a.count; i++) {
        struct bindings_row x = a.at[i], y = b.at[i];
        if (x.kind != y.kind || x.id != y.id)
            return false;
        if (bindings_row_is_prop(x, GENERATED_PROP_ID_TEST_ID) || bindings_row_is_prop(x, GENERATED_PROP_ID_TEXT)
            || bindings_row_is_prop(x, GENERATED_PROP_ID_HATCH))
            continue;
        if (!u8_list_equal(plan_code(plan, x.expr), plan_code(plan, y.expr)))
            return false;
    }
    return true;
}

static void group_buttons(struct web_projection *context, struct packed_site_list entries) {
    const struct plan *plan = context->plan;
    struct column_shape previous = {};
    bool adjacent = false;
    EACH (entry, entries) {
        struct schedule_site site = packed_site_unpack(*entry);
        struct column_shape current = {};
        if (site.kind != SCHEDULE_SITE_NODE || !candidate(context, site.node, &current)) {
            adjacent = false;
            continue;
        }
        if (adjacent && current.action == previous.action && current.stringify == previous.stringify
            && plan->nodes.at[current.root].order == plan->nodes.at[previous.root].order + 1
            && same(plan, current.root, previous.root) && same(plan, current.button, previous.button)
            && same(plan, current.text, previous.text)) {
            u32_set_add(&context->shape_buttons, previous.button);
            u32_set_add(&context->shape_buttons, current.button);
        }
        previous = current;
        adjacent = true;
    }
}

void web_shapes_prepare(struct web_projection *context) {
    const struct plan *plan = context->plan;
    if (plan->handlers.count < 2 || (context->recording && context->recording->has_fragment))
        return;
    // Repeated row factories close over their own item and keep their original listeners.
    for (uint32_t id = 0; id <= plan->nodes.count; id++) {
        struct packed_site_list entries = children(context, id);
        if (entries.count < 2)
            continue;
        if (id != plan->nodes.count && plan->nodes.at[id].arm.some)
            continue;
        group_buttons(context, entries);
    }
}

bool web_shape_listener(struct web_projection *context, const struct handlers_row *handler, uint32_t site,
                        uint32_t node, struct slice action, struct slice *error) {
    if (!context->page.shape_door) {
        context->page.shape_door = true;
        struct builder *body = &context->actions->bodies;
        put(body, TEXT("function shapeDoor(e){const [key,run,args]=this._shape;"
                       "if((this._k?" "?this.dataset.k)!==key||this.disabled||"));
        put(body, web_inert_blocks(context, TEXT("this")));
        put(body, TEXT(")return 'Dropped';return turn(s=>run(s,args,e))}"));
    }
    struct builder *out = &context->actions->listeners;
    put_format(out, "n{}._shape=[n{}.dataset.k,{},[", node, node, action);
    for (uint32_t i = 0; i < handler->args.len; i++) {
        if (i)
            put_byte(out, ',');
        TRY(web_emit_expr(context, plan_arg(context->plan, handler->args.start + i)->expr, out, error));
    }
    if (context->page.cold && !context->actions->template && u32_set_has(context->page.cold->buttons, site))
        put_format(out, "]];n{}._earlySite={};n{}.addEventListener('click',n{}._earlyClick=shapeDoor);",
                   node, site, node, node);
    else
        put_format(out, "]];n{}.addEventListener('click',shapeDoor);", node);
    return true;
}
