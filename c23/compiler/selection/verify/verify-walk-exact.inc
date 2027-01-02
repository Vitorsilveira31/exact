// session/verify/src/walk.rs: exact-state projection status and degradation aggregation.
static bool verify_projection_opaque_contains(const struct verify_projection_opaque_fields *fields,
                                              enum verify_projection_opaque_field field) {
    EACH (item, *fields)
        if (*item == field)
            return true;
    return false;
}
static void verify_projection_record(struct verify_walk *walk,
                                     const struct verify_projection_result *projection) {
    if (projection->status == VERIFY_PROJECTION_DEGRADED)
        walk->projection_degraded = true;
    EACH (field, projection->opaque)
        if (!verify_projection_opaque_contains(&walk->projection_opaque, *field))
            PUSH(&walk->projection_opaque, *field);
}

static bool verify_projection_equal(const struct verify_projection_result *left,
                                    const struct verify_projection_result *right) {
    if (left->status != right->status || left->opaque.count != right->opaque.count)
        return false;
    for (uint32_t i = 0; i < left->opaque.count; i++)
        if (!verify_projection_opaque_contains(&right->opaque, left->opaque.at[i]))
            return false;
    return true;
}

static bool verify_walk_exact_is_exhaustive(const struct verify_walk *walk) {
    return walk->merge_kind == 1 && !walk->exact_falsified && !walk->projection_degraded
           && walk->projection_opaque.count == 0 && walk->cut == 0;
}
