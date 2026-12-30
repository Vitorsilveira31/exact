// plan/src/lib.rs
#include "plan.h"

static const struct slice SOUND_COMMANDS_1[] = {TEXT("playSound"), TEXT("playSounds"), TEXT("stopSounds"),
                                                TEXT("setSounds")};
const struct slice_list SOUND_COMMANDS = {(void *)SOUND_COMMANDS_1, 4, 0};
static const struct slice ACTIVITY_PLACEMENTS_1[] = {
    TEXT("lockScreen"),       TEXT("compactLeading"),    TEXT("compactTrailing"), TEXT("minimal"),
    TEXT("expanded.leading"), TEXT("expanded.trailing"), TEXT("expanded.center"), TEXT("expanded.bottom"),
};
const struct slice_list ACTIVITY_PLACEMENTS = {(void *)ACTIVITY_PLACEMENTS_1, 8, 0};
static const struct slice HAPTIC_KINDS_1[] = {
    TEXT("selection"),    TEXT("impact"),      TEXT("impact-light"), TEXT("impact-medium"),
    TEXT("impact-heavy"), TEXT("impact-soft"), TEXT("impact-rigid"), TEXT("success"),
    TEXT("warning"),      TEXT("error"),
};
const struct slice_list HAPTIC_KINDS = {(void *)HAPTIC_KINDS_1, 10, 0};

static const struct slice COMMAND_THEN_PREFIXES[] = {REVEAL_THEN, SELECTION_THEN, MOTION_THEN};

static bool plan_validate_list_maxima(const struct plan *self, struct plan_error *error);

static bool bad_table_ref(struct plan_error *error, struct slice table, uint32_t row, struct slice field);
static bool plan_wrong_entry(struct plan_error *error);
static bool plan_is_slot(struct u32_option id, uint32_t i);
static bool plan_has_snapshot_state(const struct plan *self);
static bool plan_same_face(const struct faces_row *a, const struct faces_row *b);
static struct u8_list_option plan_reader_range(struct u8_list code, struct plan_code c);

static bool bad_table_ref(struct plan_error *error, struct slice table, uint32_t row, struct slice field) {
    *error = (struct plan_error){PLAN_ERROR_BAD_REFERENCE, .bad_reference = {table, row, field}};
    return false;
}

static bool plan_wrong_entry(struct plan_error *error) {
    *error = (struct plan_error){PLAN_ERROR_WRONG_ENTRY};
    return false;
}

// Whether `id` is the slot with index `i`.
static bool plan_is_slot(struct u32_option id, uint32_t i) {
    return id.some && id.value == i;
}

static bool plan_has_snapshot_state(const struct plan *self) {
    for (uint32_t i = 0; i < self->slots.count; i++) {
        const struct slots_row *s = &self->slots.at[i];
        if (slice_is(plan_str(self, s->name), "snapshot_state") && !s->owner.some
            && plan_type(self, s->ty)->kind == TYPE_KIND_RECORD)
            return true;
    }
    return false;
}

static bool plan_same_face(const struct faces_row *a, const struct faces_row *b) {
    return a->weight == b->weight && a->weight_max == b->weight_max && a->stretch_min == b->stretch_min
           && a->stretch_max == b->stretch_max && a->italic == b->italic;
}

// The bytes of a bytecode range of the reader, or none when the range leaves the reader.
static struct u8_list_option plan_reader_range(struct u8_list code, struct plan_code c) {
    if (c.offset > code.count || c.len > code.count - c.offset)
        return (struct u8_list_option){};
    return (struct u8_list_option){true, {code.at + c.offset, c.len, c.len}};
}

// lib.rs:134-139
struct slice_option plan_command_result(struct slice command) {
    for (size_t i = 0; i < sizeof COMMAND_THEN_PREFIXES / sizeof COMMAND_THEN_PREFIXES[0]; i++) {
        struct slice rest = {};
        if (slice_strip_prefix(command, COMMAND_THEN_PREFIXES[i], &rest))
            return (struct slice_option){true, rest};
    }
    return (struct slice_option){};
}

// lib.rs:211-218
struct jump_checks jump_checks_default(void) {
    return (struct jump_checks){};
}

// lib.rs:343-345
struct u32_option plan_list_maximum(const struct plan *self, uint32_t ty) {
    if (ty >= self->list_maxima.count)
        return (struct u32_option){};
    uint32_t maximum = self->list_maxima.at[ty].maximum;
    return maximum ? (struct u32_option){true, maximum} : (struct u32_option){};
}

// lib.rs:348-355
struct u32_option plan_list_length_violation(const struct plan *self, uint32_t ty, size_t length) {
    struct u32_option maximum = plan_list_maximum(self, ty);
    return maximum.some && length > maximum.value ? maximum : (struct u32_option){};
}

// lib.rs:357-376
static bool plan_validate_list_maxima(const struct plan *self, struct plan_error *error) {
    const struct list_maxima_row_list *rows = &self->list_maxima;
    if (rows->count == 0)
        return true;
    bool all_zero = true;
    for (uint32_t i = 0; i < rows->count; i++)
        all_zero &= rows->at[i].maximum == 0;
    if (rows->count != self->types.count || all_zero)
        return bad_table_ref(error, TEXT("list_maxima"), 0, TEXT("count"));
    for (uint32_t i = 0; i < rows->count; i++) {
        const struct types_row *ty = &self->types.at[i];
        if (rows->at[i].maximum != 0 && (ty->kind != TYPE_KIND_LIST || !ty->elem.some))
            return bad_table_ref(error, TEXT("list_maxima"), i, TEXT("maximum"));
    }
    return true;
}

// lib.rs:396-401
const struct resource_pages_row *plan_pagination(const struct plan *self, uint32_t resource) {
    size_t lo = 0, hi = self->resource_pages.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        uint32_t key = self->resource_pages.at[mid].resource;
        if (key == resource)
            return &self->resource_pages.at[mid];
        if (key < resource)
            lo = mid + 1;
        else
            hi = mid;
    }
    return nullptr;
}

// lib.rs:403-447
bool plan_validate_resource_pages_in(const struct plan *self, struct u8_list *code,
                                            struct plan_error *error) {
    struct u32_option previous = {};
    for (uint32_t i = 0; i < self->resource_pages.count; i++) {
        const struct resource_pages_row *row = &self->resource_pages.at[i];
        const struct resources_row *resource = plan_resource(self, row->resource);
        if ((previous.some && previous.value >= row->resource)
            || sources_host_owned_source(plan_str(self, resource->source)) || resource->each.len != 0
            || resource->context != 0 || resource->keep || resource->placeholder.some
            || resource->placeholder_value.len != 0 || resource->initial.len != 0)
            return bad_table_ref(error, TEXT("resource_pages"), i, TEXT("resource"));
        previous = (struct u32_option){true, row->resource};
        enum type_kind kind = plan_type(self, row->cursor_ty)->kind;
        if (kind != TYPE_KIND_STRING && kind != TYPE_KIND_NUMBER && kind != TYPE_KIND_BOOL
            && kind != TYPE_KIND_RECORD)
            return bad_table_ref(error, TEXT("resource_pages"), i, TEXT("cursor_ty"));
        struct asm_ key;
        struct slice reason = {};
        if (!bytecode_page_query_key_in(self, code, row->resource, row->next_expr, &key, &reason))
            return bad_table_ref(error, TEXT("resource_pages"), i, reason);
        struct u8_list_option query = plan_reader_range(*code, row->query_key_expr);
        if (!query.some)
            return bad_table_ref(error, TEXT("resource_pages"), i, TEXT("query_key_expr"));
        if (!u8_list_equal(query.value, asm__finish(key)))
            return bad_table_ref(error, TEXT("resource_pages"), i, TEXT("query_key_expr"));
        struct u32_option maximum = plan_list_maximum(self, resource->ty);
        if (!maximum.some || maximum.value != row->max_pages)
            return bad_table_ref(error, TEXT("resource_pages"), i, TEXT("max_pages"));
    }
    return true;
}

// lib.rs:449-771
bool plan_validate_base_semantics_in(const struct plan *self, struct u8_list *code,
                                            struct plan_error *error) {
    if (!plan_validate_unsettled_in(self, code, error))
        return false;
    if (!plan_validate_list_maxima(self, error))
        return false;
    if (!plan_validate_page_target(self, error))
        return false;
    if (!plan_validate_sheet_routes(self, error))
        return false;
    bool activity = self->activity_slots.count != 0;
    if (self->snapshot_entry.length == 0) {
        if (self->snapshot_refresh.some || activity)
            return plan_wrong_entry(error);
    } else if (self->snapshot_refresh.some == activity) {
        return plan_wrong_entry(error);
    }
    if (activity) {
        if (self->activity_slots.count != ACTIVITY_PLACEMENTS.count)
            return plan_wrong_entry(error);
        struct u32_list roots = {};
        for (uint32_t i = 0; i < self->nodes.count; i++) {
            const struct nodes_row *n = &self->nodes.at[i];
            if (n->parent.some && n->parent.value == 0 && !n->arm.some)
                PUSH(&roots, i);
        }
        for (uint32_t i = 0; i < self->activity_slots.count; i++) {
            const struct activity_slots_row *slot = &self->activity_slots.at[i];
            if (!slice_equal(plan_str(self, slot->name), ACTIVITY_PLACEMENTS.at[i]) || i >= roots.count
                || roots.at[i] != slot->root)
                return plan_wrong_entry(error);
        }
        if (roots.count != ACTIVITY_PLACEMENTS.count || !plan_has_snapshot_state(self))
            return plan_wrong_entry(error);
    }
    // @ref LLP 1038 D2 — declaration order and the one root router slot.
    bool notfound = false;
    for (uint32_t i = 0; i < self->routes.count; i++) {
        const struct routes_row *route = &self->routes.at[i];
        if (route->parent.some && route->parent.value >= i)
            return bad_table_ref(error, TEXT("routes"), i, TEXT("parent"));
        if (route->notfound && notfound)
            return bad_table_ref(error, TEXT("routes"), i, TEXT("notfound"));
        notfound |= route->notfound;
        // @ref LLP 1048.000 D2, LLP 1235 D2 — a pages source's arguments are a list;
        // `@static` holds strictly string parameter segments.
        struct slice pages_name = plan_str(self, route->pages);
        struct plan_value parsed = {};
        struct plan_error parse_error = {};
        bool parsed_ok = plan_value_from_bytes(plan_bytes(self, route->pages_args), &parsed, &parse_error);
        bool listed = false;
        if (parsed_ok && parsed.kind == PLAN_VALUE_LIST) {
            listed = true;
            if (slice_equal(pages_name, STATIC_PAGES)) {
                EACH (item, parsed.list) {
                    if (!plan_value_as_str(item).some) {
                        listed = false;
                        break;
                    }
                }
            }
        }
        if ((pages_name.length == 0) != (route->pages_args.len == 0)
            || (route->pages_args.len > 0 && !listed))
            return bad_table_ref(error, TEXT("routes"), i, TEXT("pages_args"));
    }
    if (self->router.some) {
        const struct slots_row *slot = plan_slot(self, self->router.value);
        if (plan_type(self, slot->ty)->kind != TYPE_KIND_RECORD || slot->owner.some || slot->late)
            return bad_table_ref(error, TEXT("header"), 0, TEXT("router"));
    }
    // A late slot is a root slot: an owned one is its instance's. A
    // persisted one is an authored root slot (LLP 1116 D5).
    for (uint32_t i = 0; i < self->slots.count; i++) {
        const struct slots_row *slot = &self->slots.at[i];
        if (slot->late && (slot->owner.some || plan_is_slot(self->locale, i)))
            return bad_table_ref(error, TEXT("slots"), i, TEXT("late"));
        if (slot->persist
            && (slot->owner.some || slot->late || plan_is_slot(self->locale, i)
                || plan_is_slot(self->router, i) || !plan_persistable(self, slot->ty)))
            return bad_table_ref(error, TEXT("slots"), i, TEXT("persist"));
    }
    // @ref LLP 1048.003 D6 — a placeholder row is another row of the
    // same type with no placeholder of its own.
    for (uint32_t i = 0; i < self->resources.count; i++) {
        const struct resources_row *resource = &self->resources.at[i];
        if (!resource->placeholder.some)
            continue;
        uint32_t p = resource->placeholder.value;
        const struct resources_row *row = &self->resources.at[p];
        if (p == i || row->ty != resource->ty || row->placeholder.some)
            return bad_table_ref(error, TEXT("resources"), i, TEXT("placeholder"));
    }
    // @ref LLP 1038 D5 — compiled data and its argument list form one cache entry.
    for (uint32_t i = 0; i < self->resources.count; i++) {
        const struct resources_row *resource = &self->resources.at[i];
        // @ref LLP 1027.005 D6 — the identity is the remaining prefix.
        if (resource->context > resource->args.len)
            return bad_table_ref(error, TEXT("resources"), i, TEXT("context"));
        bool valid = false;
        if (resource->initial.len == 0) {
            valid = resource->initial_args.len == 0;
        } else {
            struct plan_value args = {};
            struct plan_error ignored = {};
            valid = plan_value_from_bytes(plan_bytes(self, resource->initial_args), &args, &ignored)
                    && args.kind == PLAN_VALUE_LIST && args.list.count == resource->args.len;
        }
        if (!valid)
            return bad_table_ref(error, TEXT("resources"), i, TEXT("initial_args"));
        // @ref LLP 1017.000 P4c — over a list: its list and key, a list
        // type, and nothing compiled, placed or kept for it.
        const struct types_row *list =
            resource->ty < self->types.count ? &self->types.at[resource->ty] : nullptr;
        if (resource->each.len != 0
            && (resource->each.len != 2 || !(list && list->kind == TYPE_KIND_LIST && list->elem.some)
                || resource->initial.len != 0 || resource->placeholder.some
                || (resource->context != 0 && !plan_visit_resource(self, resource))))
            return bad_table_ref(error, TEXT("resources"), i, TEXT("each"));
    }
    for (uint32_t i = 0; i < self->surfaces.count; i++) {
        const struct surfaces_row *surface = &self->surfaces.at[i];
        enum surface_args_mode expected =
            surface->args.len != 0
                    && plan_str(self, plan_surface_arg(self, surface->args.start)->name).length == 0
                ? SURFACE_ARGS_MODE_POSITIONAL
                : SURFACE_ARGS_MODE_NAMED;
        if (surface->mode != expected)
            return bad_table_ref(error, TEXT("surfaces"), i, TEXT("mode"));
        // A surface's argument names are few: a scan, not a tree's code.
        struct slice_list names = {};
        bool positional = false;
        for (uint32_t id = surface->args.start; id < surface->args.start + surface->args.len; id++) {
            struct slice name = plan_str(self, plan_surface_arg(self, id)->name);
            positional |= name.length == 0;
            bool repeated = name.length != 0 && slice_list_has(names, name);
            if (name.length != 0 && !repeated)
                PUSH(&names, name);
            if (repeated || (positional && names.count != 0))
                return bad_table_ref(error, TEXT("surfaces"), i, TEXT("args"));
        }
    }
    for (uint32_t i = 0; i < self->regions.count; i++) {
        const struct regions_row *r = &self->regions.at[i];
        uint32_t want = r->kind == REGION_KIND_EACH ? 1 : 2;
        if (r->arms.len != want) {
            *error = (struct plan_error){PLAN_ERROR_REGION_ARMS, .region_arms = {i, r->kind, r->arms.len}};
            return false;
        }
        for (uint32_t a = r->arms.start; a < r->arms.start + r->arms.len; a++) {
            if (plan_arm(self, a)->region != i) {
                *error = (struct plan_error){PLAN_ERROR_ARM_OWNER, .arm_owner = {a}};
                return false;
            }
        }
    }
    if (!plan_validate_timers(self, error))
        return false;
    for (uint32_t i = 0; i < self->mutations.count; i++) {
        if (!plan_validate_mutation_slot(self, i, error))
            return false;
    }
    for (uint32_t i = 0; i < self->faces.count; i++) {
        const struct faces_row *face = &self->faces.at[i];
        if (!plan_is_portable_asset_path(plan_str(self, face->source))) {
            *error = (struct plan_error){PLAN_ERROR_FACE_SOURCE, .face_source = {i}};
            return false;
        }
        if (face->weight < 1 || face->weight > 1000 || face->weight_max < face->weight
            || face->weight_max > 1000) {
            *error = (struct plan_error){PLAN_ERROR_FACE_WEIGHT, .face_weight = {i, face->weight}};
            return false;
        }
        if (face->stretch_min == 0 || face->stretch_max < face->stretch_min) {
            *error = (struct plan_error){PLAN_ERROR_FACE_STRETCH, .face_stretch = {i}};
            return false;
        }
    }
    for (uint32_t i = 0; i < self->families.count; i++) {
        const struct families_row *family = &self->families.at[i];
        // A family's faces are few: a scan, not a hash table's code.
        uint32_t end = family->faces.start + family->faces.len;
        for (uint32_t k = family->faces.start; k < end; k++) {
            const struct faces_row *face = plan_face(self, k);
            for (uint32_t j = family->faces.start; j < k; j++) {
                if (plan_same_face(plan_face(self, j), face)) {
                    *error = (struct plan_error){PLAN_ERROR_DUPLICATE_FACE,
                                                 .duplicate_face = {i, k, face->weight, face->italic}};
                    return false;
                }
            }
        }
    }
    if (self->stacks.count > (size_t)UINT16_MAX + 1) {
        *error = (struct plan_error){PLAN_ERROR_TOO_MANY_STACKS, .too_many_stacks = self->stacks.count};
        return false;
    }
    for (uint32_t i = 0; i < self->stacks.count; i++) {
        const struct stacks_row *stack = &self->stacks.at[i];
        if (stack->members.len < 1 || stack->members.len > 64) {
            *error = (struct plan_error){PLAN_ERROR_STACK_MEMBERS, .stack_members = {i, stack->members.len}};
            return false;
        }
    }
    for (uint32_t i = 0; i < self->stack_members.count; i++) {
        const struct stack_members_row *member = &self->stack_members.at[i];
        bool valid = member->kind == STACK_MEMBER_KIND_FAMILY ? member->family.some : !member->family.some;
        if (!valid) {
            *error = (struct plan_error){PLAN_ERROR_STACK_MEMBER, .stack_member = {i}};
            return false;
        }
    }
    const enum stack_member_kind builtins[] = {
        STACK_MEMBER_KIND_SYSTEM_UI, STACK_MEMBER_KIND_UI_SANS_SERIF, STACK_MEMBER_KIND_SANS_SERIF,
        STACK_MEMBER_KIND_UI_SERIF,  STACK_MEMBER_KIND_SERIF,         STACK_MEMBER_KIND_UI_MONOSPACE,
        STACK_MEMBER_KIND_MONOSPACE, STACK_MEMBER_KIND_UI_ROUNDED,
    };
    size_t builtin_count = sizeof builtins / sizeof builtins[0];
    bool generic = self->stacks.count < builtin_count;
    for (size_t i = 0; !generic && i < builtin_count; i++) {
        const struct stacks_row *stack = &self->stacks.at[i];
        const struct stack_members_row *member = &self->stack_members.at[stack->members.start];
        generic = member->kind != builtins[i] || member->family.some;
    }
    if (generic) {
        *error = (struct plan_error){PLAN_ERROR_GENERIC_STACKS};
        return false;
    }
    // @ref LLP 1121 D8 — looks by node, then state, one a state a node
    // (hosts binary-search by node).
    for (uint32_t i = 0; i + 1 < self->looks.count; i++) {
        const struct looks_row *a = &self->looks.at[i];
        const struct looks_row *b = &self->looks.at[i + 1];
        if (a->node > b->node || (a->node == b->node && a->state >= b->state))
            return bad_table_ref(error, TEXT("looks"), i + 1, TEXT("node"));
    }
    for (uint32_t i = 0; i < self->looks.count; i++) {
        if (!looks_row_has_state(&self->looks.at[i]))
            return bad_table_ref(error, TEXT("looks"), i, TEXT("state"));
    }
    if (!plan_validate_texts(self, error))
        return false;
    if (!plan_validate_site_depth(self, error))
        return false;
    return plan_validate_acyclic_types(self, error);
}
