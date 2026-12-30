// engine/core/src/scene_delta_properties.rs
#include "../core-plan/core-plan.h"

static bool properties_properties_matches_retained(const struct properties_properties *self,
                                                   const struct core_styles_retained *fields);
static void recent_properties_dedup_parts(struct recent_properties *self,
                                          struct core_styles_retained *fields);
static bool property_storage_is_noop(const struct properties_properties *current,
                                     const struct property_write *write);
static bool property_storage_apply_one(struct core_styles_retained *fields,
                                       const struct property_write *write, struct core_fault *error);

// The node's own fields, or null when it has none.
static const struct properties_fields *properties_own(const struct properties_properties *self) {
    return self->value ? core_styles_retained_own(self->value) : nullptr;
}

// Index of `key` in `rows`, or where it would be inserted.
static struct size_size_result strings_search(struct string_property_scene_delta_text_pair_list rows,
                                              enum string_property key) {
    size_t low = 0, high = rows.count;
    while (low < high) {
        size_t middle = low + (high - low) / 2;
        enum string_property here = rows.at[middle].first;
        if (here == key)
            return (struct size_size_result){.ok = true, .value = middle};
        if (here < key)
            low = middle + 1;
        else
            high = middle;
    }
    return (struct size_size_result){.ok = false, .error = low};
}

// The hash of `text` as the bytes of a list, so that the digest matches the one of the bytes.
static uint64_t mix_text(uint64_t hash, struct slice text) {
    return styles_mix_bytes(hash, (struct u8_list){(uint8_t *)text.at, text.length, text.length});
}

// The role of the first word of `text` that names one of `roles`, ignoring ASCII case.
static struct u32_option role_named_by(struct slice text, struct slice_u32_pair_list roles) {
    struct slice_list words = slice_split_ascii_whitespace(text);
    EACH (word, words) {
        EACH (role, roles) {
            if (slice_equal_ignore_case(role->first, *word))
                return (struct u32_option){true, role->second};
        }
    }
    return (struct u32_option){};
}

// Copy the two unchanged runs into their final positions. A removal
// reserves the smaller size so boxing the result needs no reallocation.
// scene_delta_properties.rs:38-53
bool properties_edited_string_property_scene_delta_text_pair(
    struct string_property_scene_delta_text_pair_list rows, struct size_size_result at,
    struct string_property_scene_delta_text_pair_option value,
    struct string_property_scene_delta_text_pair_list *out, struct core_fault *error) {
    size_t start = at.ok ? at.value : at.error;
    size_t end = at.ok ? at.value + 1 : at.error;
    struct string_property_scene_delta_text_pair_list next = {};
    EXTEND(&next, SUBLIST(rows, 0, start));
    if (value.some)
        PUSH(&next, value.value);
    EXTEND(&next, SUBLIST(rows, end, rows.count));
    *out = next;
    (void)error;
    return true;
}

// scene_delta_properties.rs:38-53
bool properties_edited_styles_part_mut(struct styles_part_mut_list rows, struct size_size_result at,
                                       struct styles_part *value, struct styles_part_mut_list *out,
                                       struct core_fault *error) {
    size_t start = at.ok ? at.value : at.error;
    size_t end = at.ok ? at.value + 1 : at.error;
    struct styles_part_mut_list next = {};
    // The unchanged parts are clones of Rc values: each one gains an owner.
    for (size_t i = 0; i < start; i++)
        PUSH(&next, SHARE(rows.at[i]));
    if (value)
        PUSH(&next, value);
    for (size_t i = end; i < rows.count; i++)
        PUSH(&next, SHARE(rows.at[i]));
    *out = next;
    (void)error;
    return true;
}

// scene_delta_properties.rs:38-53
bool properties_edited_u16_columns_value_pair(struct u16_columns_value_pair_list rows,
                                              struct size_size_result at,
                                              struct u16_columns_value_pair_option value,
                                              struct u16_columns_value_pair_list *out,
                                              struct core_fault *error) {
    size_t start = at.ok ? at.value : at.error;
    size_t end = at.ok ? at.value + 1 : at.error;
    struct u16_columns_value_pair_list next = {};
    EXTEND(&next, SUBLIST(rows, 0, start));
    if (value.some)
        PUSH(&next, value.value);
    EXTEND(&next, SUBLIST(rows, end, rows.count));
    *out = next;
    (void)error;
    return true;
}

// scene_delta_properties.rs:38-53
bool properties_edited_u16_u32_pair(struct u16_u32_pair_list rows, struct size_size_result at,
                                    struct u16_u32_pair_option value, struct u16_u32_pair_list *out,
                                    struct core_fault *error) {
    size_t start = at.ok ? at.value : at.error;
    size_t end = at.ok ? at.value + 1 : at.error;
    struct u16_u32_pair_list next = {};
    EXTEND(&next, SUBLIST(rows, 0, start));
    if (value.some)
        PUSH(&next, value.value);
    EXTEND(&next, SUBLIST(rows, end, rows.count));
    *out = next;
    (void)error;
    return true;
}

// scene_delta_properties.rs:38-53
bool properties_edited_u16_u32_x2_pair(struct u16_u32_x2_pair_list rows, struct size_size_result at,
                                       struct u16_u32_x2_pair_option value, struct u16_u32_x2_pair_list *out,
                                       struct core_fault *error) {
    size_t start = at.ok ? at.value : at.error;
    size_t end = at.ok ? at.value + 1 : at.error;
    struct u16_u32_x2_pair_list next = {};
    EXTEND(&next, SUBLIST(rows, 0, start));
    if (value.some)
        PUSH(&next, value.value);
    EXTEND(&next, SUBLIST(rows, end, rows.count));
    *out = next;
    (void)error;
    return true;
}

// scene_delta_properties.rs:57-63
struct string_property_scene_delta_text_pair_list strings_as_slice(const struct strings *self) {
    switch (self->kind) {
    case STRINGS_EMPTY:
        return (struct string_property_scene_delta_text_pair_list){};
    case STRINGS_ONE:
        return (struct string_property_scene_delta_text_pair_list){
            (struct string_property_scene_delta_text_pair *)&self->one, 1, 0};
    case STRINGS_MANY:
        return self->many;
    }
    UNREACHABLE("unknown strings kind");
}

// scene_delta_properties.rs:64-81
bool strings_set(struct strings *self, enum string_property key, struct scene_delta_text_option text,
                 struct core_fault *error) {
    struct string_property_scene_delta_text_pair_list slice = strings_as_slice(self);
    struct size_size_result at = strings_search(slice, key);
    if (at.ok && text.some) {
        if (scene_delta_text_equal(&slice.at[at.value].second, &text.value))
            return true;
        if (self->kind == STRINGS_ONE)
            self->one.second = text.value;
        else
            self->many.at[at.value].second = text.value;
        return true;
    }
    if (!at.ok && !text.some)
        return true;
    if (at.ok && !text.some && slice.count == 1) {
        *self = (struct strings){};
        return true;
    }
    if (!at.ok && text.some && slice.count == 0) {
        *self = (struct strings){.kind = STRINGS_ONE, .one = {key, text.value}};
        return true;
    }
    if (at.ok && !text.some && slice.count == 2) {
        *self = (struct strings){.kind = STRINGS_ONE, .one = slice.at[1 - at.value]};
        return true;
    }
    struct string_property_scene_delta_text_pair_option value = {};
    if (text.some)
        value = (struct string_property_scene_delta_text_pair_option){true, {key, text.value}};
    struct string_property_scene_delta_text_pair_list rows = {};
    TRY(properties_edited_string_property_scene_delta_text_pair(slice, at, value, &rows, error));
    *self = (struct strings){.kind = STRINGS_MANY, .many = rows};
    return true;
}

// scene_delta_properties.rs:95-97
bool properties_fields_is_empty(const struct properties_fields *self) {
    return !self->role.some && !self->level.some && self->strings.kind == STRINGS_EMPTY;
}

// scene_delta_properties.rs:99-104
const struct scene_delta_text *properties_fields_string(const struct properties_fields *self,
                                                        enum string_property field) {
    struct string_property_scene_delta_text_pair_list rows = strings_as_slice(&self->strings);
    EACH (pair, rows) {
        if (pair->first == field)
            return &pair->second;
    }
    return nullptr;
}

// scene_delta_properties.rs:105-116
uint64_t properties_fields_digest(const struct properties_fields *self) {
    if (properties_fields_is_empty(self))
        return FNV_OFFSET;
    uint64_t hash =
        styles_mix_u64(styles_mix_u64(FNV_OFFSET, self->role.some ? self->role.value : UINT64_MAX),
                       self->level.some ? self->level.value : UINT64_MAX);
    struct string_property_scene_delta_text_pair_list rows = strings_as_slice(&self->strings);
    EACH (pair, rows)
        hash = mix_text(styles_mix_u64(hash, (uint64_t)pair->first), pair->second.value);
    return hash;
}

// scene_delta_properties.rs:118-126
size_t properties_fields_bytes(const struct properties_fields *self) {
    size_t total = 2 + 4 * ((self->role.some ? 1 : 0) + (self->level.some ? 1 : 0));
    struct string_property_scene_delta_text_pair_list rows = strings_as_slice(&self->strings);
    EACH (pair, rows)
        total += 4 + scene_delta_text_len(&pair->second);
    return total;
}

// scene_delta_properties.rs:157-159
static bool properties_properties_matches_retained(const struct properties_properties *self,
                                                   const struct core_styles_retained *fields) {
    return self->value && core_styles_retained_equal(self->value, fields);
}

// scene_delta_properties.rs:163-165
struct u32_option properties_properties_role(const struct properties_properties *self) {
    const struct properties_fields *own = properties_own(self);
    return own ? own->role : (struct u32_option){};
}

// scene_delta_properties.rs:166-168
struct u32_option properties_properties_heading_level(const struct properties_properties *self) {
    const struct properties_fields *own = properties_own(self);
    return own ? own->level : (struct u32_option){};
}

// scene_delta_properties.rs:169-178
bool properties_properties_navigation_mode(struct slice text, uint32_t *out, struct core_fault *error) {
    if (slice_is(text, "auto"))
        *out = 0;
    else if (slice_is(text, "none"))
        *out = 1;
    else if (slice_is(text, "transparent"))
        *out = 2;
    else if (slice_is(text, "clear"))
        *out = 3;
    else if (slice_is(text, "opaque"))
        *out = 4;
    else {
        *error = (struct core_fault){CORE_FAULT_TYPE_MISMATCH};
        return false;
    }
    return true;
}

// scene_delta_properties.rs:179-181
bool properties_properties_owned(const struct properties_properties *self, enum string_property field,
                                 struct slice_option *out, struct core_fault *error) {
    *out = (struct slice_option){};
    struct scene_delta_text_option text = properties_properties_string(self, field);
    if (!text.some)
        return true;
    struct slice owned = {};
    TRY(scene_delta_owned_text(text.value.value, &owned, error));
    *out = (struct slice_option){true, owned};
    return true;
}

// scene_delta_properties.rs:182-184
struct scene_delta_text_option properties_properties_string(const struct properties_properties *self,
                                                            enum string_property field) {
    const struct properties_fields *own = properties_own(self);
    const struct scene_delta_text *text = own ? properties_fields_string(own, field) : nullptr;
    return text ? (struct scene_delta_text_option){true, *text} : (struct scene_delta_text_option){};
}

// scene_delta_properties.rs:185-193
struct bool_option properties_properties_with_string_bool(const struct properties_properties *self,
                                                          enum string_property field,
                                                          bool (*read)(void *context, struct slice),
                                                          void *context) {
    struct scene_delta_text_option text = properties_properties_string(self, field);
    if (!text.some)
        return (struct bool_option){};
    return (struct bool_option){true, read(context, text.value.value)};
}

// scene_delta_properties.rs:185-193
struct slice_core_fault_result_option properties_properties_with_string_slice_core_fault_result(
    const struct properties_properties *self, enum string_property field,
    bool (*read)(void *context, struct slice, struct slice *out, struct core_fault *error), void *context) {
    struct scene_delta_text_option text = properties_properties_string(self, field);
    if (!text.some)
        return (struct slice_core_fault_result_option){};
    struct slice out = {};
    struct core_fault error = {};
    struct slice_core_fault_result result = {};
    if (read(context, text.value.value, &out, &error))
        result = (struct slice_core_fault_result){.ok = true, .value = out};
    else
        result = (struct slice_core_fault_result){.ok = false, .error = error};
    return (struct slice_core_fault_result_option){true, result};
}

// scene_delta_properties.rs:185-193
struct u64_option_option properties_properties_with_string_u64_option(
    const struct properties_properties *self, enum string_property field,
    struct u64_option (*read)(void *context, struct slice), void *context) {
    struct scene_delta_text_option text = properties_properties_string(self, field);
    if (!text.some)
        return (struct u64_option_option){};
    return (struct u64_option_option){true, read(context, text.value.value)};
}

// scene_delta_properties.rs:185-193
struct u64_unit_result_option properties_properties_with_string_u64_unit_result(
    const struct properties_properties *self, enum string_property field,
    bool (*read)(void *context, struct slice, uint64_t *out), void *context) {
    struct scene_delta_text_option text = properties_properties_string(self, field);
    if (!text.some)
        return (struct u64_unit_result_option){};
    uint64_t value = 0;
    bool ok = read(context, text.value.value, &value);
    return (struct u64_unit_result_option){true, {.ok = ok, .value = value}};
}

// scene_delta_properties.rs:194-198
bool properties_properties_has_string(const struct properties_properties *self, enum string_property field) {
    const struct properties_fields *own = properties_own(self);
    return own && properties_fields_string(own, field);
}

// scene_delta_properties.rs:201-208
bool properties_properties_navigates(const struct properties_properties *self) {
    if (properties_properties_has_string(self, STRING_PROPERTY_NAVIGATION_KEY)
        || properties_properties_has_string(self, STRING_PROPERTY_NAVIGATION_BACK))
        return true;
    struct set *set = properties_properties_carried(self);
    if (!set)
        return false;
    struct u16_columns_value_pair_list rows = set->rows(set->self);
    EACH (row, rows) {
        if (row->second.kind == COLUMNS_VALUE_STR && slice_is(row->second.str.value, "placeholder"))
            return true;
    }
    return false;
}

// scene_delta_properties.rs:214-216
bool properties_properties_string_eq(const struct properties_properties *self, enum string_property field,
                                     struct slice expected) {
    struct scene_delta_text_option text = properties_properties_string(self, field);
    return text.some && slice_equal(text.value.value, expected);
}

// scene_delta_properties.rs:219-221
struct u32_option properties_properties_style_choice(const struct properties_properties *self,
                                                     uint16_t field) {
    if (!self->value)
        return (struct u32_option){};
    return core_styles_retained_entry_u32_1(self->value, field);
}

// scene_delta_properties.rs:222-224
struct u32_x2_option properties_properties_style_choice_pair(const struct properties_properties *self,
                                                             uint16_t field) {
    if (!self->value)
        return (struct u32_x2_option){};
    return core_styles_retained_entry_u32_x2_3(self->value, field);
}

#if EXACT_MOVED_ROWS
// scene_delta_properties.rs:226-229
struct u32_x2_x2_option properties_properties_moved(const struct properties_properties *self,
                                                    const struct properties_properties *was, uint16_t field) {
    if (!self->value || !was->value)
        return (struct u32_x2_x2_option){};
    return core_styles_retained_moved(self->value, was->value, field);
}
#endif

// scene_delta_properties.rs:230-232
struct set *properties_properties_carried(const struct properties_properties *self) {
    return self->value ? columns_held(self->value) : nullptr;
}

// scene_delta_properties.rs:233-238
struct bool_option properties_properties_flag(const struct properties_properties *self, uint16_t column) {
    struct set *set = properties_properties_carried(self);
    if (!set)
        return (struct bool_option){};
    const struct columns_value *value = set->get(set->self, column);
    if (!value || value->kind != COLUMNS_VALUE_BOOL)
        return (struct bool_option){};
    return (struct bool_option){true, value->bool_};
}

// scene_delta_properties.rs:239-248
size_t properties_properties_bytes(const struct properties_properties *self) {
    if (!self->value)
        return 0;
    const struct properties_fields *own = core_styles_retained_own(self->value);
    struct styles_part_mut_list parts = core_styles_retained_parts(self->value);
    size_t total = own ? properties_fields_bytes(own) : 2;
    if (parts.count)
        total++;
    EACH (part, parts)
        total += (*part)->bytes((*part)->self);
    return total;
}

// scene_delta_properties.rs:269-275
bool properties_properties_equal(const struct properties_properties *self,
                                 const struct properties_properties *other) {
    if (self->value && other->value)
        return self->value == other->value || core_styles_retained_equal(self->value, other->value);
    return !self->value && !other->value;
}

// scene_delta_properties.rs:306-308
struct recent_properties_properties recent_properties_properties_default(void) {
    return (struct recent_properties_properties){};
}

// scene_delta_properties.rs:306-308
struct recent_styles_part_mut recent_styles_part_mut_default(void) {
    return (struct recent_styles_part_mut){};
}

// scene_delta_properties.rs:311-313
struct u64_properties_properties_pair_option_x2 *recent_properties_properties_bucket(
    struct recent_properties_properties *self, uint64_t hash) {
    return &self->value.at[(hash ^ (hash >> 32)) & 31];
}

// scene_delta_properties.rs:311-313
struct u64_styles_part_mut_pair_option_x2 *recent_styles_part_mut_bucket(struct recent_styles_part_mut *self,
                                                                         uint64_t hash) {
    return &self->value.at[(hash ^ (hash >> 32)) & 31];
}

// scene_delta_properties.rs:314-328
struct properties_properties_option recent_properties_properties_get(
    struct recent_properties_properties *self, uint64_t hash,
    bool (*same)(void *context, const struct properties_properties *), void *context) {
    struct u64_properties_properties_pair_option_x2 *bucket = recent_properties_properties_bucket(self, hash);
    for (int i = 0; i < 2; i++) {
        struct u64_properties_properties_pair_option *entry = &bucket->at[i];
        if (entry->some && entry->value.first == hash && same(context, &entry->value.second)) {
            struct properties_properties hit = {SHARE(entry->value.second.value)};
            if (i == 1)
                SWAP(&bucket->at[0], &bucket->at[1]);
            return (struct properties_properties_option){true, hit};
        }
    }
    return (struct properties_properties_option){};
}

// scene_delta_properties.rs:314-328
struct styles_part *recent_styles_part_mut_get(struct recent_styles_part_mut *self, uint64_t hash,
                                               bool (*same)(void *context, struct styles_part *),
                                               void *context) {
    struct u64_styles_part_mut_pair_option_x2 *bucket = recent_styles_part_mut_bucket(self, hash);
    for (int i = 0; i < 2; i++) {
        struct u64_styles_part_mut_pair_option *entry = &bucket->at[i];
        if (entry->some && entry->value.first == hash && same(context, entry->value.second)) {
            struct styles_part *hit = SHARE(entry->value.second);
            if (i == 1)
                SWAP(&bucket->at[0], &bucket->at[1]);
            return hit;
        }
    }
    return nullptr;
}

// scene_delta_properties.rs:329-333
void recent_properties_properties_put(struct recent_properties_properties *self, uint64_t hash,
                                      struct properties_properties value) {
    struct u64_properties_properties_pair_option_x2 *bucket = recent_properties_properties_bucket(self, hash);
    bucket->at[1] = bucket->at[0];
    bucket->at[0] = (struct u64_properties_properties_pair_option){true, {hash, value}};
}

// scene_delta_properties.rs:329-333
void recent_styles_part_mut_put(struct recent_styles_part_mut *self, uint64_t hash,
                                struct styles_part *value) {
    struct u64_styles_part_mut_pair_option_x2 *bucket = recent_styles_part_mut_bucket(self, hash);
    bucket->at[1] = bucket->at[0];
    bucket->at[0] = (struct u64_styles_part_mut_pair_option){true, {hash, value}};
}

// Whether a cached part is the same part as `context`.
static bool same_part(void *context, struct styles_part *cached) {
    struct styles_part *part = context;
    return cached == part || cached->same(cached->self, part);
}

// Whether a cached record equals the record in `context`.
static bool matches_fields(void *context, const struct properties_properties *cached) {
    return properties_properties_matches_retained(cached, context);
}

// Whether a cached record equals the record in `context`.
static bool equal_to_props(void *context, const struct properties_properties *cached) {
    return properties_properties_equal(cached, context);
}

// scene_delta_properties.rs:342-354
static void recent_properties_dedup_parts(struct recent_properties *self,
                                          struct core_styles_retained *fields) {
    struct styles_part_mut_list *parts = core_styles_retained_parts_mut(fields);
    EACH (part, *parts) {
        uint64_t hash = styles_mix_u64((*part)->digest((*part)->self), (*part)->bit((*part)->self));
        struct styles_part *hit = recent_styles_part_mut_get(&self->parts, hash, same_part, *part);
        if (hit)
            *part = hit;
        else
            recent_styles_part_mut_put(&self->parts, hash, SHARE(*part));
    }
}

// scene_delta_properties.rs:355-363
void recent_properties_dedup(struct recent_properties *self, struct properties_properties *props) {
    if (!props->value)
        return;
    uint64_t hash = core_styles_retained_digest(props->value);
    struct properties_properties_option hit =
        recent_properties_properties_get(&self->slots, hash, equal_to_props, props);
    if (hit.some)
        *props = hit.value;
    else
        recent_properties_properties_put(&self->slots, hash,
                                         (struct properties_properties){SHARE(props->value)});
}

// scene_delta_properties.rs:371-387
static bool property_storage_is_noop(const struct properties_properties *current,
                                     const struct property_write *write) {
    switch (write->kind) {
    case PROPERTY_WRITE_CHOICE: {
        struct u32_option now = properties_properties_style_choice(current, write->choice.first);
        return now.some && now.value == write->choice.second;
    }
    case PROPERTY_WRITE_CLEAR_CHOICE:
        return !properties_properties_style_choice(current, write->clear_choice).some;
    case PROPERTY_WRITE_CHOICE_PAIR: {
        struct u32_x2_option now = properties_properties_style_choice_pair(current, write->choice_pair.first);
        return now.some && u32_x2_equal(&now.value, &write->choice_pair.second);
    }
    case PROPERTY_WRITE_CLEAR_CHOICE_PAIR:
        return !properties_properties_style_choice_pair(current, write->clear_choice_pair).some;
    case PROPERTY_WRITE_ROLE:
        return u32_option_equal(properties_properties_role(current), write->role);
    case PROPERTY_WRITE_HEADING:
        return u32_option_equal(properties_properties_heading_level(current), write->heading);
    case PROPERTY_WRITE_STRING: {
        if (!current->value)
            return !write->string.second.some;
        const struct properties_fields *own = properties_own(current);
        const struct scene_delta_text *now =
            own ? properties_fields_string(own, write->string.first) : nullptr;
        if (!now || !write->string.second.some)
            return !now && !write->string.second.some;
        return scene_delta_text_equal(now, &write->string.second.value);
    }
    case PROPERTY_WRITE_SECTION:
        return false;
    }
    UNREACHABLE("unknown property write");
}

// scene_delta_properties.rs:389-414
static bool property_storage_apply_one(struct core_styles_retained *fields,
                                       const struct property_write *write, struct core_fault *error) {
    switch (write->kind) {
    case PROPERTY_WRITE_STRING: {
        const struct properties_fields *own = core_styles_retained_own(fields);
        if (write->string.second.some || (own && properties_fields_string(own, write->string.first)))
            return strings_set(&core_styles_retained_own_mut(fields)->strings, write->string.first,
                               write->string.second, error);
        return true;
    }
    case PROPERTY_WRITE_ROLE: {
        const struct properties_fields *own = core_styles_retained_own(fields);
        struct u32_option now = own ? own->role : (struct u32_option){};
        if (!u32_option_equal(now, write->role))
            core_styles_retained_own_mut(fields)->role = write->role;
        return true;
    }
    case PROPERTY_WRITE_HEADING: {
        const struct properties_fields *own = core_styles_retained_own(fields);
        struct u32_option now = own ? own->level : (struct u32_option){};
        if (!u32_option_equal(now, write->heading))
            core_styles_retained_own_mut(fields)->level = write->heading;
        return true;
    }
    case PROPERTY_WRITE_CHOICE:
        return core_styles_retained_set_entry_u32_1(fields, write->choice.first,
                                                    (struct u32_option){true, write->choice.second}, error);
    case PROPERTY_WRITE_CLEAR_CHOICE:
        return core_styles_retained_set_entry_u32_1(fields, write->clear_choice, (struct u32_option){},
                                                    error);
    case PROPERTY_WRITE_CHOICE_PAIR:
        return core_styles_retained_set_entry_u32_x2_3(
            fields, write->choice_pair.first, (struct u32_x2_option){true, write->choice_pair.second}, error);
    case PROPERTY_WRITE_CLEAR_CHOICE_PAIR:
        return core_styles_retained_set_entry_u32_x2_3(fields, write->clear_choice_pair,
                                                       (struct u32_x2_option){}, error);
    case PROPERTY_WRITE_SECTION:
        return write->section->apply(write->section->self, fields, error);
    }
    UNREACHABLE("unknown property write");
}

// scene_delta_properties.rs:427-485
bool property_storage_update_run_in_place(struct property_storage *self,
                                          struct properties_properties *current,
                                          struct property_write_ref_list writes,
                                          struct recent_properties *recent, struct core_fault *error) {
    (void)self;
    // Skip equal assignments before copying or mutating a retained optional section.
    uint32_t first = 0;
    while (first < writes.count && property_storage_is_noop(current, writes.at[first]))
        first++;
    if (first == writes.count)
        return true;
    if (current->value && !is_shared(current->value)) {
        struct core_styles_retained *fields = current->value;
        for (uint32_t i = first; i < writes.count; i++)
            TRY(property_storage_apply_one(fields, writes.at[i], error));
        core_styles_retained_compact(fields);
        if (recent)
            recent_properties_dedup_parts(recent, fields);
        if (core_styles_retained_is_empty(fields))
            *current = (struct properties_properties){};
        else if (recent)
            recent_properties_dedup(recent, current);
        return true;
    }
    struct core_styles_retained fields =
        current->value ? core_styles_retained_clone(current->value) : (struct core_styles_retained){};
    for (uint32_t i = first; i < writes.count; i++)
        TRY(property_storage_apply_one(&fields, writes.at[i], error));
    core_styles_retained_compact(&fields);
    if (core_styles_retained_is_empty(&fields)) {
        *current = (struct properties_properties){};
        return true;
    }
    if (properties_properties_matches_retained(current, &fields))
        return true;
    uint64_t hash = 0;
    if (recent) {
        hash = core_styles_retained_digest(&fields);
        struct properties_properties_option cached =
            recent_properties_properties_get(&recent->slots, hash, matches_fields, &fields);
        if (cached.some) {
            *current = cached.value;
            return true;
        }
        recent_properties_dedup_parts(recent, &fields);
    }
    struct properties_properties next = {BOX(fields)};
    if (recent)
        recent_properties_properties_put(&recent->slots, hash,
                                         (struct properties_properties){SHARE(next.value)});
    *current = next;
    return true;
}

// scene_delta_properties.rs:511-517
void properties_field_push_binding_properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple(
    struct properties_field self,
    struct
    properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_list
        *fields,
    struct properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple
        binding) {
#if EXACT_NATIVE
    if (self.kind == PROPERTIES_FIELD_STYLE && self.style.id.value == STYLE_PROP_ID_FIELD_SIZING.value)
        INSERT(fields, 0, binding);
    else
        PUSH(fields, binding);
#else
    (void)self;
    PUSH(fields, binding);
#endif
}

// scene_delta_properties.rs:511-517
void properties_field_push_binding_properties_field_u32_pair(struct properties_field self,
                                                             struct properties_field_u32_pair_list *fields,
                                                             struct properties_field_u32_pair binding) {
#if EXACT_NATIVE
    if (self.kind == PROPERTIES_FIELD_STYLE && self.style.id.value == STYLE_PROP_ID_FIELD_SIZING.value)
        INSERT(fields, 0, binding);
    else
        PUSH(fields, binding);
#else
    (void)self;
    PUSH(fields, binding);
#endif
}

// scene_delta_properties.rs:519-527
struct properties_field_option properties_field_border(uint16_t ordinal, struct style_prop_id p,
                                                       bool written) {
    if (!style_prop_id_paints_edge(p) || p.value > UINT8_MAX)
        return (struct properties_field_option){};
    uint8_t property = (uint8_t)(p.value | (written ? 128 : 0));
    struct properties_field field = {.kind = PROPERTIES_FIELD_BORDER, .border = {ordinal, property}};
    return (struct properties_field_option){true, field};
}

// scene_delta_properties.rs:530-532
bool properties_field_styles(struct properties_field self) {
    return self.kind == PROPERTIES_FIELD_STYLE || self.kind == PROPERTIES_FIELD_BORDER;
}

// scene_delta_properties.rs:536-538
bool properties_field_unsets_on_refusal(struct properties_field self) {
    return self.kind == PROPERTIES_FIELD_TEXT
           || (self.kind == PROPERTIES_FIELD_STRING && self.string == STRING_PROPERTY_TEST_ID);
}

// scene_delta_properties.rs:540-571
bool properties_field_set_string(struct properties_field self, struct core_turn *turn, struct slot_id id,
                                 struct slice text, struct slice_u32_pair_list roles,
                                 struct core_fault *error) {
    switch (self.kind) {
    case PROPERTIES_FIELD_TEXT:
        return core_turn_set_text(turn, id, text, error);
    case PROPERTIES_FIELD_STRING:
        return core_turn_set_string_property(turn, id, self.string, text, error);
    case PROPERTIES_FIELD_ROLE:
        if (slice_trim(text).length == 0) {
            TRY(core_turn_clear_string_property(turn, id, STRING_PROPERTY_ROLE_TOKENS, error));
            return core_turn_set_role(turn, id, (struct u32_option){}, error);
        }
        // Keep an unknown token list so the scene reader can refuse it by its spelling.
        struct u32_option role = role_named_by(text, roles);
        TRY(core_turn_set_string_property(turn, id, STRING_PROPERTY_ROLE_TOKENS, text, error));
        return core_turn_set_role(turn, id, role, error);
    case PROPERTIES_FIELD_HOST_STYLE:
    case PROPERTIES_FIELD_BORDER:
    case PROPERTIES_FIELD_STYLE:
    case PROPERTIES_FIELD_HEADING:
    case PROPERTIES_FIELD_COLUMN:
        break;
    }
    *error = (struct core_fault){CORE_FAULT_TYPE_MISMATCH};
    return false;
}

// scene_delta_properties.rs:585-594
bool properties_field_publish(struct properties_field self, struct core_turn *turn,
                              struct scene_names_names *names, struct slot_id id, struct operand_option value,
                              struct slice_u32_pair_list roles, struct core_fault *error) {
    return properties_field_publish_selected(self, turn, names, id, value, roles, error);
}
