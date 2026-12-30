// vector/src/lower/loops.rs
#include "vector.h"
#include "vector-loops.h"
#include "../schema/schema.h"

struct vector_place vector_inside(uint32_t site) {
    return (struct vector_place){.parent = {true, site}};
}

static struct vector_place in_arm(uint32_t arm) {
    return (struct vector_place){.arm = {true, arm}};
}

static bool drawn(const struct plan *plan, struct u32_option parent, struct u32_option arm) {
    while (!parent.some) {
        if (!arm.some)
            return false;
        const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
        parent = region->parent;
        arm = region->arm;
    }
    struct generated_node_type_option type = generated_node_type_from_wire(plan_node(plan, parent.value).node_type);
    return type.some && (type.value == GENERATED_NODE_TYPE_SVG || generated_node_type_is_svg_element(type.value));
}

// Keep the plan IDs sorted so a contiguous range also serves as the iterator over a group's children.
struct children {
    const struct plan *plan;
    bool regions;
};

struct position {
    struct vector_place place;
    uint32_t order;
};

static struct position position_of(const struct children *children, uint32_t id) {
    if (children->regions) {
        const struct regions_row *row = plan_region(children->plan, id);
        return (struct position){row->parent.some ? vector_inside(row->parent.value) : in_arm(row->arm.value),
                                 row->order};
    }
    struct nodes_row row = plan_node(children->plan, id);
    return (struct position){row.parent.some ? vector_inside(row.parent.value) : in_arm(row.arm.value), row.order};
}

static int place_order(struct vector_place a, struct vector_place b) {
    int arm = u32_option_compare(a.arm, b.arm);
    return arm ? arm : u32_option_compare(a.parent, b.parent);
}

static int child_order(void *context, const void *a, const void *b) {
    struct position left = position_of(context, *(const uint32_t *)a);
    struct position right = position_of(context, *(const uint32_t *)b);
    int place = place_order(left.place, right.place);
    return place ? place : u32_order(&left.order, &right.order);
}

struct vector_tree vector_tree_of(const struct plan *plan) {
    struct vector_tree tree = {.plan = plan};
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        struct nodes_row node = plan_node(plan, i);
        if (node.node_type == IDS_NODE_TYPE_SVG)
            PUSH(&tree.roots, i);
        if (drawn(plan, node.parent, node.arm))
            PUSH(&tree.nodes, i);
    }
    if (!tree.roots.count)
        return tree;
    for (uint32_t i = 0; i < plan->regions.count; i++) {
        const struct regions_row *region = plan_region(plan, i);
        if (drawn(plan, region->parent, region->arm))
            PUSH(&tree.regions, i);
    }
    struct children nodes = {.plan = plan}, regions = {.plan = plan, .regions = true};
    SORT_WITH(&tree.nodes, child_order, &nodes);
    SORT_WITH(&tree.regions, child_order, &regions);
    return tree;
}

static struct u32_list children_at(const struct vector_tree *tree, struct vector_place place, bool regions) {
    struct children items = {tree->plan, regions};
    struct u32_list ids = regions ? tree->regions : tree->nodes;
    uint32_t lo = 0, hi = ids.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (place_order(position_of(&items, ids.at[mid]).place, place) < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    uint32_t end = lo;
    while (end < ids.count && !place_order(position_of(&items, ids.at[end]).place, place))
        end++;
    return SUBLIST(ids, lo, end);
}

struct u32_list vector_tree_nodes(const struct vector_tree *tree, uint32_t site) {
    return children_at(tree, vector_inside(site), false);
}

static const struct slice CONSTANT_CHILDREN =
    TEXT("Choose SVG children with literal component arguments and constants.");
static const struct slice ONE_IF =
    TEXT("An `svg` can have one `if` that follows state, directly inside it and beside plain shapes only. "
         "Elsewhere keep the shape and hide it with a value: fill=(on ? colour : \"none\"), or r=(on ? 10 : 0).");
static const struct slice ONE_PATH =
    TEXT("Draw the items as one `path` whose `d` a `fn` computes from the list: path d=dots(points), "
         "with fn dots(points: number[]) -> string = points.map(x => `M${x} 50h4`).join(\"\").");
const struct slice VECTOR_SERIES_HINT =
    TEXT("Overlay one absolutely positioned SVG per series, keyed by a stable series ID.\n"
         "    column width=20 height=20 position=\"relative\":\n"
         "      for s in series key=s.id:\n"
         "        svg position=\"absolute\" inset=0 width=20 height=20 viewBox=\"0 0 20 20\":\n"
         "          path d=s.d stroke=\"#127654\" fill=\"none\"");

static bool independent_styles(const struct plan *plan, struct nodes_row node) {
    for (uint32_t i = 0; i < node.bindings.len; i++) {
        struct bindings_row binding = plan_binding(plan, node.bindings.start + i);
        if (binding.kind != BINDING_KIND_STYLE)
            continue;
        struct ids_style_id_option id = ids_style_id_from_bit(binding.id);
        if (!id.some || (!vector_is_paint(id.value) && id.value != IDS_STYLE_ID_WIDTH
                         && id.value != IDS_STYLE_ID_HEIGHT && id.value != IDS_STYLE_ID_OVERFLOW_X
                         && id.value != IDS_STYLE_ID_OVERFLOW_Y))
            return false;
    }
    return true;
}

static bool independent_path(const struct plan *plan, struct nodes_row root, struct u32_list body) {
    if (body.count != 1)
        return false;
    struct nodes_row path = plan_node(plan, body.at[0]);
    return path.node_type == IDS_NODE_TYPE_SVG_PATH && independent_styles(plan, root) && independent_styles(plan, path);
}

static struct slice read_name(const struct plan *plan, struct plan_code code) {
    EACH (step, bytecode_instructions_of(plan_read_code_at(plan, code).first)) {
        if (!step->ok)
            continue;
        struct generated_operand_list operands = opcode_operands(step->value.op);
        for (uint32_t i = 0; i < operands.count && i < 3; i++) {
            if (operands.at[i].kind != GENERATED_OPERAND_IDX)
                continue;
            struct slice table = operands.at[i].idx;
            uint32_t id = (uint32_t)step->value.args.at[i];
            struct str_id key;
            if (slice_is(table, "slots"))
                key = plan_slot(plan, id)->name;
            else if (slice_is(table, "derives"))
                key = plan_derive(plan, id)->name;
            else if (slice_is(table, "resources"))
                key = plan_resource(plan, id)->name;
            else
                continue;
            struct slice name = plan_str(plan, key);
            for (uint32_t j = 0; j < name.length; j++)
                if (name.at[j] == '#' || name.at[j] == '@')
                    return slice_to(name, j);
            return name;
        }
    }
    return (struct slice){};
}

void vector_refuse_regions(struct vector_lowering *self, uint32_t site, struct vector_place place, bool loops) {
    const struct plan *plan = self->plan;
    const struct vector_tree *tree = self->tree;
    struct u32_list regions = children_at(tree, place, true);
    EACH (id, regions) {
        const struct regions_row *region = plan_region(plan, *id);
        bool each = region->kind == REGION_KIND_EACH;
        if (each && loops)
            continue;
        struct slice what = TEXT("a `for` loop inside an SVG");
        if (!each) {
            struct lower_value diagnostic = lower_value(plan, region->key);
            if (diagnostic.kind == LOWER_VALUE_STR) {
                vector_refuse(self, site, diagnostic.str, CONSTANT_CHILDREN);
                continue;
            }
            struct slice name = read_name(plan, region->subject);
            what = name.length ? format("an `if` on `{}` inside an SVG", name)
                               : TEXT("an `if` inside an SVG, on a value that the build does not know");
        }
        struct nodes_row root = plan_node(plan, site);
        struct vector_place body = in_arm(region->arms.start);
        struct u32_list nodes = children_at(tree, body, false);
        struct slice fix = CONSTANT_CHILDREN;
        if (root.node_type == IDS_NODE_TYPE_SVG || root.node_type == IDS_NODE_TYPE_SVG_GROUP) {
            fix = each ? ONE_PATH : ONE_IF;
            if (each && root.node_type == IDS_NODE_TYPE_SVG && regions.count == 1
                && !children_at(tree, place, false).count && !children_at(tree, body, true).count
                && independent_path(plan, root, nodes))
                fix = VECTOR_SERIES_HINT;
        }
        vector_refuse(self, nodes.count ? nodes.at[0] : site, what, fix);
    }
}

static void repeat(struct vector_lowering *self, uint32_t site, const struct regions_row *region,
                   struct u16_option parent, const struct vector_inherited *inherited) {
    bool outermost = !self->scratch.in_loop;
    struct u16_option group = parent;
    if (outermost) {
        group = vector_next_node(self, site, 0);
        if (!group.some)
            return;
        PUSH(&self->scratch.record.nodes, ((struct record_node){.parent = parent, .opacity = 1.0f}));
        self->scratch.in_loop = true;
    }
    for (uint32_t i = 0; i < region->arms.len; i++) {
        struct vector_place place = in_arm(region->arms.start + i);
        vector_refuse_regions(self, site, place, true);
        vector_draw(self, site, place, group, inherited);
    }
    self->scratch.in_loop = !outermost;
}

void vector_draw(struct vector_lowering *self, uint32_t site, struct vector_place place,
                 struct u16_option parent, const struct vector_inherited *inherited) {
    const struct vector_tree *tree = self->tree;
    struct u32_list nodes = children_at(tree, place, false);
    struct u32_list regions = self->apple ? children_at(tree, place, true) : (struct u32_list){};
    uint32_t i = 0;
    EACH (node, nodes) {
        uint32_t order = plan_node(self->plan, *node).order;
        while (i < regions.count) {
            const struct regions_row *region = plan_region(self->plan, regions.at[i]);
            if (region->order >= order)
                break;
            if (region->kind == REGION_KIND_EACH)
                repeat(self, site, region, parent, inherited);
            i++;
        }
        vector_node(self, *node, parent, inherited, nullptr);
    }
    for (; i < regions.count; i++) {
        const struct regions_row *region = plan_region(self->plan, regions.at[i]);
        if (region->kind == REGION_KIND_EACH)
            repeat(self, site, region, parent, inherited);
    }
}

void vector_part(struct vector_lowering *self, uint32_t site, uint16_t node) {
    if (self->scratch.in_loop) {
        uint8_t count = (uint8_t)(self->scratch.record.nodes.count - node);
        PUSH(&self->scratch.parts, ((struct record_part){site, node, count}));
    }
}
