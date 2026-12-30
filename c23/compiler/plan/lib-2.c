// plan/src/lib.rs
#include "plan.h"

static struct u32_list plan_actions_after(const struct plan *self, bool (*then)(void *context, struct slice),
                                          void *context);

// Whether a site's parent is in another arm than the site (`arm` is the site's own arm).
static bool parent_arm_differs(const struct plan *self, struct u32_option parent, struct u32_option arm) {
    return parent.some && !u32_option_equal(plan_node(self, parent.value).arm, arm);
}

// The site above `site`, nodes first and then regions, when it has one.
static bool site_above(const struct plan *self, size_t first_region, size_t site, size_t *above) {
    struct u32_option parent = {};
    struct u32_option arm = {};
    if (site < first_region) {
        struct nodes_row node = plan_node(self, (uint32_t)site);
        parent = node.parent;
        arm = node.arm;
    } else {
        parent = self->regions.at[site - first_region].parent;
        arm = self->regions.at[site - first_region].arm;
    }
    if (parent.some) {
        *above = parent.value;
        return true;
    }
    if (arm.some) {
        *above = first_region + plan_arm(self, arm.value)->region;
        return true;
    }
    return false;
}

static struct plan_error site_too_deep(size_t first_region, size_t site) {
    if (site < first_region)
        return (struct plan_error){.kind = PLAN_ERROR_SITE_TOO_DEEP,
                                   .site_too_deep = {TEXT("nodes"), (uint32_t)site}};
    return (struct plan_error){.kind = PLAN_ERROR_SITE_TOO_DEEP,
                               .site_too_deep = {TEXT("regions"), (uint32_t)(site - first_region)}};
}

// lib.rs:777-846
bool plan_validate_site_depth(const struct plan *self, struct plan_error *error) {
    for (uint32_t i = 0; i < self->nodes.count; i++) {
        if (parent_arm_differs(self, self->nodes.at[i].parent, self->nodes.at[i].arm)) {
            *error = (struct plan_error){.kind = PLAN_ERROR_BAD_REFERENCE,
                                         .bad_reference = {TEXT("nodes"), i, TEXT("arm")}};
            return false;
        }
    }
    for (uint32_t i = 0; i < self->regions.count; i++) {
        if (parent_arm_differs(self, self->regions.at[i].parent, self->regions.at[i].arm)) {
            *error = (struct plan_error){.kind = PLAN_ERROR_BAD_REFERENCE,
                                         .bad_reference = {TEXT("regions"), i, TEXT("arm")}};
            return false;
        }
    }
    // Sites: nodes first, then regions. 0 = unknown, u32::MAX = on the path.
    size_t first_region = self->nodes.count;
    size_t sites = first_region + self->regions.count;
    uint32_t *depth = allocate(sites * sizeof *depth);
    size_t path[MAX_SITE_DEPTH];
    size_t path_len = 0;
    for (size_t start = 0; start < sites; start++) {
        size_t site = start;
        bool has_site = true;
        while (has_site && depth[site] == 0) {
            if (path_len >= MAX_SITE_DEPTH) {
                *error = site_too_deep(first_region, start);
                return false;
            }
            depth[site] = UINT32_MAX;
            path[path_len++] = site;
            has_site = site_above(self, first_region, site, &site);
        }
        uint32_t below = 0;
        if (has_site) {
            if (depth[site] == UINT32_MAX) {
                *error = site_too_deep(first_region, site);
                return false;
            }
            below = depth[site];
        }
        while (path_len) {
            size_t on_path = path[--path_len];
            below++;
            if (below > MAX_SITE_DEPTH) {
                *error = site_too_deep(first_region, on_path);
                return false;
            }
            depth[on_path] = below;
        }
    }
    return true;
}

// lib.rs:850-865
bool plan_persistable(const struct plan *self, uint32_t ty) {
    bool *seen = allocate(self->types.count * sizeof *seen);
    struct u32_list next = {};
    PUSH(&next, ty);
    uint32_t *top;
    while ((top = POP(&next))) {
        uint32_t t = *top;
        if (seen[t])
            continue;
        seen[t] = true;
        const struct types_row *row = plan_type(self, t);
        if (row->kind == TYPE_KIND_UNIT)
            return false;
        if (row->elem.some)
            PUSH(&next, row->elem.value);
        for (uint32_t f = 0; f < row->fields.len; f++)
            PUSH(&next, plan_field(self, row->fields.start + f)->ty);
    }
    return true;
}

// lib.rs:874-891
bool plan_validate_mutation_slot(const struct plan *self, uint32_t mutation, struct plan_error *error) {
    const struct mutations_row *row = plan_mutation(self, mutation);
    const struct slots_row *slot = plan_slot(self, row->slot);
    if (!plan_valid_mutation_owner(self, mutation, slot->owner)) {
        *error = (struct plan_error){.kind = PLAN_ERROR_MUTATION_SLOT_OWNED,
                                     .mutation_slot_owned = {mutation, row->slot}};
        return false;
    }
    const struct types_row *slot_ty = plan_type(self, slot->ty);
    if (slot_ty->kind != TYPE_KIND_OPTION || !(slot_ty->elem.some && slot_ty->elem.value == row->ty)) {
        *error = (struct plan_error){.kind = PLAN_ERROR_MUTATION_SLOT_TYPE,
                                     .mutation_slot_type = {mutation, row->slot}};
        return false;
    }
    return true;
}

// lib.rs:952-963
bool plan_is_portable_asset_path(struct slice source) {
    if (!source.length || slice_starts(source, TEXT("/")))
        return false;
    for (uint32_t i = 0; i < source.length; i++) {
        uint8_t byte = (uint8_t)source.at[i];
        if (byte < ' ' || byte == 0x7f || byte == ':' || byte == '?' || byte == '#' || byte == '%'
            || byte == '\\')
            return false;
    }
    struct slice_list segments = slice_split(source, TEXT("/"));
    EACH (segment, segments) {
        if (!segment->length || slice_in(*segment, ".", ".."))
            return false;
    }
    return true;
}

// lib.rs:973-978
uint16_t plan_hatch_platform_bit(struct slice platform) {
    for (uint32_t i = 0; i < PLATFORMS.count; i++) {
        if (slice_equal(PLATFORMS.at[i], platform))
            return (uint16_t)(1u << i);
    }
    return 0;
}

// lib.rs:982-985
void plan_add_hatch(struct plan *self, struct slice word, uint16_t platforms) {
    struct str_id id = plan_intern(self, word);
    struct hatches_row row = {id, platforms};
    PUSH(&self->hatches, row);
}

// lib.rs:1025-1042
void plan_add_view(struct plan *self, struct slice tag, struct slice_slice_pair interface, bool displayed,
                   struct slice_list binds, struct slice agent) {
    struct views_row row = {};
    row.tag = plan_intern(self, tag);
    row.extension = plan_intern(self, interface.first);
    row.package = plan_intern(self, interface.second);
    row.displayed = displayed;
    row.binds = plan_intern(self, slice_join(binds, TEXT(" ")));
    row.agent = plan_intern(self, agent);
    PUSH(&self->views, row);
}

// lib.rs:1047-1050
void plan_set_module_substitute(struct plan *self, size_t i, struct slice json) {
    struct str_id id = plan_intern(self, json);
    self->modules.at[i].substitute = id;
}

// lib.rs:1054-1057
void plan_set_tool_face(struct plan *self, size_t i, struct slice json) {
    struct str_id id = plan_intern(self, json);
    self->tools.at[i].face = id;
}

// lib.rs:1105-1115
struct str_id plan_intern(struct plan *self, struct slice text) {
    for (uint32_t i = 0; i < self->strings.count; i++) {
        if (slice_equal(self->strings.at[i], text))
            return (struct str_id){i};
    }
    struct str_id id = {self->strings.count};
    PUSH(&self->strings, text);
    return id;
}

// True when a code range lies inside the pool; the Rust `CodePool::range` refuses the rest.
static bool code_in_pool(const struct plan *self, struct plan_code c) {
    return (uint64_t)c.offset + c.len <= self->code.count;
}

// lib.rs:1125-1141
bool plan_visit_resource(const struct plan *self, const struct resources_row *row) {
    struct plan_code_plan_code_pair_option each = plan_resource_each(self, row);
    if (!self->router.some || !each.some)
        return false;
    struct plan_code list = each.value.first;
    if (!code_in_pool(self, list))
        return false;
    struct bytecode_instruction_bytecode_decode_error_result_list instructions =
        bytecode_instructions(plan_code_at(self, list));
    struct bytecode_instruction_bytecode_decode_error_result *first = FIRST(instructions);
    struct asm_ id = asm__new();
    asm__field(asm__load_param(&id, 0), 0);
    if (!slice_contains(plan_str(self, row->name), TEXT("#")))
        return false;
    if (!first || !first->ok || first->value.op != OPCODE_LOAD_SLOT
        || first->value.args.at[0] != self->router.value)
        return false;
    struct plan_code key = each.value.second;
    if (!code_in_pool(self, key))
        return false;
    return u8_list_equal(plan_code_at(self, key), asm__finish(id));
}

// lib.rs:1145-1148
struct plan_code_plan_code_pair_option plan_resource_each(const struct plan *self,
                                                          const struct resources_row *r) {
    struct plan_code_plan_code_pair_option out = {};
    if (r->each.len < 2)
        return out;
    out.some = true;
    out.value.first = plan_arg(self, r->each.start)->expr;
    out.value.second = plan_arg(self, r->each.start + 1)->expr;
    return out;
}

// lib.rs:1158-1162
const struct fetches_row *plan_fetch_named(const struct plan *self, struct slice name) {
    EACH (f, self->fetches) {
        if (slice_equal(plan_str(self, plan_source(self, f->source)->name), name))
            return f;
    }
    return nullptr;
}

// lib.rs:1166-1171
struct slice_option plan_refusal_field(const struct plan *self, uint32_t source) {
    uint32_t low = 0, high = self->refusals.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        uint32_t key = self->refusals.at[mid].source;
        if (key == source)
            return (struct slice_option){true, plan_str(self, self->refusals.at[mid].field)};
        if (key < source)
            low = mid + 1;
        else
            high = mid;
    }
    return (struct slice_option){};
}

// Whether a fetch from `*next` on has source `source`. As `Iterator::any` does, it moves `*next`
// past the fetch that it finds.
static bool fetch_any_source(const struct fetches_row_list *fetches, uint32_t *next, uint32_t source) {
    while (*next < fetches->count) {
        if (fetches->at[(*next)++].source == source)
            return true;
    }
    return false;
}

// lib.rs:1173-1190
bool plan_validate_refusals(const struct plan *self, struct plan_error *error) {
    uint32_t next_fetch = 0;
    struct u32_option previous = {};
    for (uint32_t i = 0; i < self->refusals.count; i++) {
        const struct refusals_row *row = &self->refusals.at[i];
        if ((previous.some && previous.value >= row->source)
            || !fetch_any_source(&self->fetches, &next_fetch, row->source)
            || slice_in(plan_str(self, row->field), "", "reason")) {
            *error = (struct plan_error){.kind = PLAN_ERROR_BAD_REFERENCE,
                                         .bad_reference = {TEXT("refusals"), i, TEXT("source or field")}};
            return false;
        }
        previous = (struct u32_option){true, row->source};
    }
    return true;
}

// lib.rs:1193-1198
struct slice_slice_pair_list plan_fetch_parts(const struct plan *self, struct fetch_parts_range range) {
    struct slice_slice_pair_list out = {};
    size_t end = (size_t)range.start + range.len;
    for (size_t i = range.start; i < end; i++) {
        const struct fetch_parts_row *part = &self->fetch_parts.at[i];
        struct slice_slice_pair pair = {plan_str(self, part->name), plan_str(self, part->value)};
        PUSH(&out, pair);
    }
    return out;
}

// The action that takes the result of a command (`command_result`).
// lib.rs:1201-1205
struct u32_option plan_result_action(const struct plan *self, struct slice command) {
    struct slice_option name = plan_command_result(command);
    if (!name.some)
        return (struct u32_option){};
    EACH (a, self->actions) {
        if (slice_equal(plan_str(self, a->name), name.value))
            return (struct u32_option){true, (uint32_t)(a - self->actions.at)};
    }
    return (struct u32_option){};
}

static bool command_has_result(void *context, struct slice command) {
    (void)context;
    return plan_command_result(command).some;
}

// lib.rs:1218-1220
struct u32_list plan_result_actions(const struct plan *self) {
    return plan_actions_after(self, command_has_result, nullptr);
}

// The state of one `actions_after` scan over the bytecode.
struct actions_after_scan {
    const struct plan *self;
    bool (*then)(void *context, struct slice);
    void *then_context;
    struct u32_list found;
};

static void actions_after_code(void *context, struct plan_code code) {
    struct actions_after_scan *scan = context;
    struct bytecode_instruction_bytecode_decode_error_result_list instructions =
        bytecode_instructions(plan_code_at(scan->self, code));
    EACH (result, instructions) {
        if (!result->ok)
            continue;
        const struct bytecode_instruction *op = &result->value;
        if (op->op != OPCODE_COMMAND)
            continue;
        struct slice command = plan_str(scan->self, (struct str_id){(uint32_t)op->args.at[0]});
        if (scan->then(scan->then_context, command)) {
            struct u32_option action = plan_result_action(scan->self, command);
            if (action.some)
                PUSH(&scan->found, action.value);
        }
    }
}

// lib.rs:1222-1238
static struct u32_list plan_actions_after(const struct plan *self, bool (*then)(void *context, struct slice),
                                          void *context) {
    bool named = false;
    for (uint32_t i = 0; !named && i < self->strings.count; i++)
        named = then(context, self->strings.at[i]);
    if (!named)
        return (struct u32_list){};
    struct actions_after_scan scan = {self, then, context, {}};
    plan_each_code(self, actions_after_code, &scan);
    SORT(&scan.found, u32_order);
    DEDUP(&scan.found, u32_order);
    return scan.found;
}

// lib.rs:1242-1246
const struct modules_row *plan_module_named(const struct plan *self, struct slice name) {
    EACH (m, self->modules) {
        if (slice_equal(plan_str(self, plan_source(self, m->source)->name), name))
            return m;
    }
    return nullptr;
}

// Root resource indices read transitively by `row.predicate` (`LLP 1212.001` D2), encoded as
// comma-separated decimal `u32` indices (`""` when synchronous).
// lib.rs:1263-1265
struct u32_list plan_route_guard_resources(const struct plan *self,
                                                  const struct route_guards_row *row) {
    return plan_route_guard_resource_ids(self, row);
}

// Iterate a guard's resource indices without materializing the list.
// lib.rs:1268-1272
struct u32_list plan_route_guard_resource_ids(const struct plan *self,
                                                     const struct route_guards_row *row) {
    struct u32_list ids = {};
    struct slice_list parts = slice_split(plan_str(self, row->resources), TEXT(","));
    EACH (part, parts) {
        uint32_t id = 0;
        if (slice_u32(*part, &id))
            PUSH(&ids, id);
    }
    return ids;
}

// The synthesized `@route_hold` root bool slot, if any route guard is resource-backed (`LLP
// 1212.001` D2).
// lib.rs:1276-1278
struct u32_option plan_route_hold_slot(const struct plan *self) {
    EACH (g, self->route_guards) {
        if (g->hold_slot.some)
            return g->hold_slot;
    }
    return (struct u32_option){};
}

// lib.rs:1284-1295
struct slice_list_option plan_route_static_pages(const struct plan *self, const struct routes_row *route) {
    struct slice_list_option none = {};
    if (!slice_equal(plan_str(self, route->pages), STATIC_PAGES))
        return none;
    struct plan_value value = {};
    struct plan_error ignored = {};
    if (!plan_value_from_bytes(plan_bytes(self, route->pages_args), &value, &ignored)
        || value.kind != PLAN_VALUE_LIST)
        return none;
    struct slice_list pages = {};
    EACH (item, value.list) {
        struct slice_option text = plan_value_as_str(item);
        if (!text.some)
            return none;
        PUSH(&pages, text.value);
    }
    return (struct slice_list_option){true, pages};
}
