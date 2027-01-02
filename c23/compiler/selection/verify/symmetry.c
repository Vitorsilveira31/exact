// session/verify/src/symmetry.rs (LLP 1196 D2a).
#include "symmetry.h"

struct verify_orbit_id {
    struct slice entity, spelling;
    uint32_t ordinal;
};
struct verify_orbit_id_list {
    struct verify_orbit_id *at;
    uint32_t count, room;
};
struct verify_orbit_entity {
    struct slice name;
    struct verify_orbit_id_list ids;
};
struct verify_orbit_entity_list {
    struct verify_orbit_entity *at;
    uint32_t count, room;
};

struct verify_symmetry_report verify_symmetry_report_make(const struct verify_symmetry_scan *scan) {
    struct verify_symmetry_report report = {
        .entities = scan->entities,
        .entity_count = scan->entity_count,
    };
    if (scan->parse_id_hits)
        PUSH(&report.disabled_reasons,
             format("guard (i): verified closure contains {} `parseId<T>` call(s)",
                    scan->parse_id_hits));
    if (scan->literal_route_id_hits)
        PUSH(&report.disabled_reasons,
             format("guard (i): verified closure contains {} literal route ID(s)",
                    scan->literal_route_id_hits));
    if (scan->format_id_hits)
        PUSH(&report.disabled_reasons,
             format("guard (ii): verified closure observes ID representation via `formatId` ({} site(s))",
                    scan->format_id_hits));
    if (scan->raw_url_hits)
        PUSH(&report.disabled_reasons,
             format("guard (ii): verified closure reads ID-bearing raw `.url` ({} site(s))",
                    scan->raw_url_hits));
    if (!scan->world_equivariant)
        PUSH(&report.disabled_reasons,
             TEXT("guard (iii): world answer domain is not declared equivariant"));
    if (scan->reaches_store_collection)
        PUSH(&report.disabled_reasons,
             TEXT("guard (iv): verified closure reaches `store/collection` (deferred to LLP 1192 D2)"));
    if (scan->refusal.length)
        PUSH(&report.disabled_reasons, format("symmetry analysis incomplete: {}", scan->refusal));
    return report;
}

bool verify_symmetry_report_eligible(const struct verify_symmetry_report *report) {
    return report->entity_count && !report->disabled_reasons.count;
}

static bool orbit_put_u32(struct builder *out, size_t n, struct slice *error) {
    if (n > UINT32_MAX) {
        *error = TEXT("orbit component exceeds the 32-bit encoding limit");
        return false;
    }
    uint32_t value = (uint32_t)n;
    for (unsigned i = 0; i < 4; i++)
        put_byte(out, (uint8_t)(value >> (i * 8)));
    return true;
}

static bool orbit_put_slice(struct builder *out, struct slice value, struct slice *error) {
    if (!orbit_put_u32(out, value.length, error))
        return false;
    put(out, value);
    return true;
}

static bool orbit_plain(const struct plan_value *value, struct builder *out,
                        struct slice *error) {
    switch (value->kind) {
    case PLAN_VALUE_UNIT:
        put_byte(out, 0);
        return true;
    case PLAN_VALUE_BOOL:
        put_byte(out, 1);
        put_byte(out, value->bool_ ? 1 : 0);
        return true;
    case PLAN_VALUE_NUMBER: {
        put_byte(out, 2);
        uint64_t bits;
        memcpy(&bits, &value->number, sizeof bits);
        for (unsigned i = 0; i < 8; i++)
            put_byte(out, (uint8_t)(bits >> (i * 8)));
        return true;
    }
    case PLAN_VALUE_STR:
        put_byte(out, 3);
        return orbit_put_slice(out, value->str, error);
    case PLAN_VALUE_OPTION:
        if (!value->option) {
            put_byte(out, 4);
            return true;
        }
        put_byte(out, 5);
        return orbit_plain(value->option, out, error);
    case PLAN_VALUE_LIST:
    case PLAN_VALUE_RECORD:
        put_byte(out, value->kind == PLAN_VALUE_LIST ? 6 : 7);
        if (!orbit_put_u32(out, value->list.count, error))
            return false;
        EACH (item, value->list)
            if (!orbit_plain(item, out, error))
                return false;
        return true;
    }
    *error = TEXT("unknown plan value kind in orbit encoding");
    return false;
}

static struct verify_orbit_entity *orbit_entity(struct verify_orbit_entity_list *entities,
                                                struct slice name) {
    EACH (item, *entities)
        if (slice_equal(item->name, name))
            return item;
    struct verify_orbit_entity item = {.name = name};
    PUSH(entities, item);
    return &entities->at[entities->count - 1];
}

static bool orbit_value(const struct verify_orbit_value *value,
                        struct verify_orbit_entity_list *entities, uint32_t *stored_ids,
                        struct builder *out, struct slice *error) {
    switch (value->kind) {
    case VERIFY_ORBIT_ID: {
        if (*stored_ids == UINT32_MAX) {
            *error = TEXT("orbit state exceeds the 32-bit stored-ID limit");
            return false;
        }
        (*stored_ids)++;
        struct verify_orbit_entity *entity = orbit_entity(entities, value->entity);
        uint32_t ordinal = entity->ids.count;
        EACH (id, entity->ids)
            if (slice_equal(id->spelling, value->spelling)) {
                ordinal = id->ordinal;
                break;
            }
        if (ordinal == entity->ids.count)
            PUSH(&entity->ids, ((struct verify_orbit_id){value->entity, value->spelling, ordinal}));
        put_byte(out, 0x10);
        return orbit_put_slice(out, value->entity, error) && orbit_put_u32(out, ordinal, error);
    }
    case VERIFY_ORBIT_PLAIN:
        put_byte(out, 0x20);
        return orbit_plain(&value->plain, out, error);
    case VERIFY_ORBIT_NONE:
        put_byte(out, 0x30);
        return true;
    case VERIFY_ORBIT_SOME:
        if (!value->inner) {
            *error = TEXT("orbit some value has no inner value");
            return false;
        }
        put_byte(out, 0x31);
        return orbit_value(value->inner, entities, stored_ids, out, error);
    case VERIFY_ORBIT_LIST:
    case VERIFY_ORBIT_RECORD:
        put_byte(out, value->kind == VERIFY_ORBIT_LIST ? 0x40 : 0x50);
        if (!value->items || !orbit_put_u32(out, value->items->count, error))
            return false;
        for (uint32_t i = 0; i < value->items->count; i++)
            if (!orbit_value(&value->items->at[i], entities, stored_ids, out, error))
                return false;
        return true;
    }
    *error = TEXT("unknown orbit value kind");
    return false;
}

static bool orbit_values(const struct verify_orbit_value_list *values,
                         struct verify_orbit_entity_list *entities, uint32_t *stored_ids,
                         struct builder *out, struct slice *error) {
    if (!orbit_put_u32(out, values->count, error))
        return false;
    for (uint32_t i = 0; i < values->count; i++)
        if (!orbit_value(&values->at[i], entities, stored_ids, out, error))
            return false;
    return true;
}

bool verify_orbit_encode(const struct verify_orbit_state *state,
                         struct verify_orbit_representative *out, struct slice *error) {
    struct builder bytes = {};
    struct verify_orbit_entity_list entities = {};
    uint32_t stored_ids = 0;
    put(&bytes, TEXT("EXACT3_ORBIT_V1"));
    if (!orbit_values(&state->slots, &entities, &stored_ids, &bytes, error)
        || !orbit_put_u32(&bytes, state->url_params.count, error))
        return false;
    for (uint32_t i = 0; i < state->url_params.count; i++) {
        const struct verify_orbit_named_value *item = &state->url_params.at[i];
        if (!orbit_put_slice(&bytes, item->name, error)
            || !orbit_value(&item->value, &entities, &stored_ids, &bytes, error))
            return false;
    }
    const struct verify_orbit_group_list *groups[] = {&state->requests, &state->world_events};
    for (size_t g = 0; g < sizeof groups / sizeof *groups; g++) {
        if (!orbit_put_u32(&bytes, groups[g]->count, error))
            return false;
        for (uint32_t i = 0; i < groups[g]->count; i++) {
            const struct verify_orbit_group *item = &groups[g]->at[i];
            if (!orbit_put_slice(&bytes, item->name, error)
                || !orbit_values(&item->args, &entities, &stored_ids, &bytes, error))
                return false;
        }
    }
    struct slice encoded = built(&bytes);
    struct verify_orbit_entity_count *counts =
        allocate(entities.count * sizeof *counts);
    for (uint32_t i = 0; i < entities.count; i++)
        counts[i] = (struct verify_orbit_entity_count){entities.at[i].name,
                                                       entities.at[i].ids.count};
    for (uint32_t i = 1; i < entities.count; i++) {
        struct verify_orbit_entity_count item = counts[i];
        uint32_t j = i;
        while (j && slice_order(&counts[j - 1].entity, &item.entity) > 0) {
            counts[j] = counts[j - 1];
            j--;
        }
        counts[j] = item;
    }
    *out = (struct verify_orbit_representative){
        .bytes = encoded,
        .digest = sha256(encoded),
        .entities = counts,
        .entity_count = entities.count,
        .stored_ids = stored_ids,
    };
    return true;
}

struct slice verify_orbit_receipt_scope(const struct verify_orbit_representative *representative) {
    uint32_t max = 0;
    struct builder entities = {};
    for (uint32_t i = 0; i < representative->entity_count; i++) {
        const struct verify_orbit_entity_count *item = &representative->entities[i];
        if (item->distinct > max)
            max = item->distinct;
        if (i)
            put(&entities, TEXT(", "));
        put_format(&entities, "Id<{}>", item->entity);
    }
    return format("bounded; symmetric in {} up to k={}, <= {} stored ids; assumes runner equivariance under Id<T> renaming",
                  built(&entities), max, representative->stored_ids);
}
