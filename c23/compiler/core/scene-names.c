// engine/core/src/scene_names.rs
#include "core.h"

enum : size_t { NUMBER_PAGE = 256 };

static bool slot_set_remove_and_is_empty(struct slot_set *self, uint32_t slot);
static bool name_bucket_remove_and_is_empty(struct name_bucket *self, struct slice name, uint32_t slot);

// scene_names.rs:15-20
struct slot_id_option slot_set_first(const struct slot_set *self) {
    if (self->kind == SLOT_SET_ONE)
        return (struct slot_id_option){true, self->one};
    struct u64_slot_id_pair_list ids = directory_directory_slot_id_iter(&self->many);
    if (!ids.count)
        return (struct slot_id_option){};
    return (struct slot_id_option){true, ids.at[0].second};
}

// scene_names.rs:21-32
void slot_set_insert(struct slot_set *self, struct slot_id id) {
    if (self->kind == SLOT_SET_MANY) {
        directory_directory_slot_id_put(&self->many, id.slot, id);
        return;
    }
    struct slot_id cur = self->one;
    if (cur.slot == id.slot) {
        self->one = id;
        return;
    }
    struct directory_directory_slot_id ids = directory_directory_slot_id_default();
    directory_directory_slot_id_put(&ids, cur.slot, cur);
    directory_directory_slot_id_put(&ids, id.slot, id);
    self->kind = SLOT_SET_MANY;
    self->many = ids;
}

// scene_names.rs:33-49
static bool slot_set_remove_and_is_empty(struct slot_set *self, uint32_t slot) {
    if (self->kind == SLOT_SET_ONE)
        return self->one.slot == slot;
    directory_directory_slot_id_remove(&self->many, slot);
    struct u64_slot_id_pair_list ids = directory_directory_slot_id_iter(&self->many);
    if (!ids.count)
        return true;
    struct slot_id first = ids.at[0].second;
    if (ids.count == 1) {
        self->kind = SLOT_SET_ONE;
        self->one = first;
    }
    return false;
}

// scene_names.rs:58-71
static bool name_bucket_remove_and_is_empty(struct name_bucket *self, struct slice name, uint32_t slot) {
    if (self->kind == NAME_BUCKET_ONE)
        return slice_equal(self->one.first, name) && slot_set_remove_and_is_empty(&self->one.second, slot);
    RETAIN(entry, &self->many,
           !slice_equal(entry->first, name) || !slot_set_remove_and_is_empty(&entry->second, slot));
    if (self->many.count == 1) {
        struct slice_slot_set_pair last = *POP(&self->many);
        self->kind = NAME_BUCKET_ONE;
        self->one.first = last.first;
        self->one.second = last.second;
        return false;
    }
    return self->many.count == 0;
}

// scene_names.rs:72-95
struct slice name_bucket_insert(struct name_bucket *self, struct slice name, struct slot_id id) {
    if (self->kind == NAME_BUCKET_ONE) {
        if (slice_equal(self->one.first, name)) {
            slot_set_insert(&self->one.second, id);
            return self->one.first;
        }
        struct name_bucket old = *self;
        self->kind = NAME_BUCKET_MANY;
        self->many = (struct slice_slot_set_pair_list){};
        PUSH(&self->many, ((struct slice_slot_set_pair){old.one.first, old.one.second}));
        PUSH(&self->many, ((struct slice_slot_set_pair){name, {.kind = SLOT_SET_ONE, .one = id}}));
        return name;
    }
    EACH (entry, self->many) {
        if (slice_equal(entry->first, name)) {
            slot_set_insert(&entry->second, id);
            return entry->first;
        }
    }
    PUSH(&self->many, ((struct slice_slot_set_pair){name, {.kind = SLOT_SET_ONE, .one = id}}));
    return name;
}

// scene_names.rs:106-110
uint64_t scene_names_fingerprint(struct slice name) {
    uint64_t hash = 0xcbf29ce484222325;
    for (uint32_t i = 0; i < name.length; i++)
        hash = (hash ^ (unsigned char)name.at[i]) * 0x100000001b3;
    return hash;
}

// scene_names.rs:114-121
bool scene_names_names_show(struct scene_names_names *self, struct slot_id id, bool text,
                            struct core_fault *error) {
    struct slot_id_slice_option_bool_triple *entry =
        directory_directory_slot_id_slice_option_bool_triple_get_mut(&self->order, id.slot);
    if (!entry) {
        directory_directory_slot_id_slice_option_bool_triple_put(
            &self->order, id.slot, (struct slot_id_slice_option_bool_triple){id, {}, text});
        return true;
    }
    if (!slot_id_equal(entry->first, id)) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
        return false;
    }
    entry->third = text;
    return true;
}

// scene_names.rs:123-159
bool scene_names_names_rename(struct scene_names_names *self, struct slot_id id, struct slice_option name,
                              struct core_fault *error) {
    struct slot_id_slice_option_bool_triple *entry =
        directory_directory_slot_id_slice_option_bool_triple_get_mut(&self->order, id.slot);
    if (!entry || !slot_id_equal(entry->first, id)) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
        return false;
    }
    struct slice_option *old = &entry->second;
    if (old->some == name.some && (!old->some || slice_equal(old->value, name.value)))
        return true;
    struct slice_option taken = TAKE(old);
    if (taken.some) {
        uint64_t key = scene_names_fingerprint(taken.value);
        if (name_bucket_remove_and_is_empty(directory_directory_name_bucket_get_mut(&self->buckets, key),
                                            taken.value, id.slot))
            directory_directory_name_bucket_remove(&self->buckets, key);
    }
    if (name.some) {
        uint64_t key = scene_names_fingerprint(name.value);
        struct name_bucket *bucket = directory_directory_name_bucket_get_mut(&self->buckets, key);
        struct slice shared;
        if (bucket) {
            shared = name_bucket_insert(bucket, name.value, id);
        } else {
            shared = name.value;
            directory_directory_name_bucket_put(
                &self->buckets, key,
                (struct name_bucket){.kind = NAME_BUCKET_ONE,
                                     .one = {shared, {.kind = SLOT_SET_ONE, .one = id}}});
        }
        *old = (struct slice_option){true, shared};
    }
    return true;
}

// scene_names.rs:160-163
struct bool_slice_option_pair_option scene_names_names_role(const struct scene_names_names *self,
                                                            struct slot_id id) {
    const struct slot_id_slice_option_bool_triple *entry =
        directory_directory_slot_id_slice_option_bool_triple_get(&self->order, id.slot);
    if (!entry || !slot_id_equal(entry->first, id))
        return (struct bool_slice_option_pair_option){};
    return (struct bool_slice_option_pair_option){true, {entry->third, entry->second}};
}

// scene_names.rs:164-171
struct slot_id_option scene_names_names_find(const struct scene_names_names *self, struct slice name) {
    const struct name_bucket *bucket =
        directory_directory_name_bucket_get(&self->buckets, scene_names_fingerprint(name));
    if (!bucket)
        return (struct slot_id_option){};
    if (bucket->kind == NAME_BUCKET_ONE)
        return slice_equal(bucket->one.first, name) ? slot_set_first(&bucket->one.second)
                                                    : (struct slot_id_option){};
    EACH (entry, bucket->many) {
        if (slice_equal(entry->first, name))
            return slot_set_first(&entry->second);
    }
    return (struct slot_id_option){};
}

// scene_names.rs:172-176
struct slot_id_slice_bool_triple_list scene_names_names_iter(const struct scene_names_names *self) {
    struct slot_id_slice_bool_triple_list named = {};
    struct u64_slot_id_slice_option_bool_triple_ref_pair_list entries =
        directory_directory_slot_id_slice_option_bool_triple_iter(&self->order);
    EACH (entry, entries) {
        const struct slot_id_slice_option_bool_triple *site = entry->second;
        if (site->second.some)
            PUSH(&named, ((struct slot_id_slice_bool_triple){site->first, site->second.value, site->third}));
    }
    return named;
}

// scene_names.rs:208-222
struct slot_id_option scene_names_names_target(const struct scene_names_names *self, const struct core_session *core, struct region_position_option region, struct slice name) {
    struct slot_id_option static_id = scene_names_names_find(self, name);
    if (!region.some)
        return static_id;
    if (static_id.some && (size_t)static_id.value.slot < region.value.cut)
        return static_id;
    struct slot_id_option keyed = text_find(core, region.value.parent, name);
    return keyed.some ? keyed : static_id;
}

// scene_names.rs:234-236
struct number_index_slot_id number_index_slot_id_default(void) {
    return (struct number_index_slot_id){};
}

// scene_names.rs:234-236
struct number_index_slot_id_u32_pair number_index_slot_id_u32_pair_default(void) {
    return (struct number_index_slot_id_u32_pair){};
}

// scene_names.rs:240-245
bool number_index_slot_id_equal(const struct number_index_slot_id *self,
                                const struct number_index_slot_id *other) {
    size_t pa = 0, ia = 0, pb = 0, ib = 0;
    for (;;) {
        while (pa < self->value.count && ia == self->value.at[pa]->count) {
            pa++;
            ia = 0;
        }
        while (pb < other->value.count && ib == other->value.at[pb]->count) {
            pb++;
            ib = 0;
        }
        bool a_end = pa == self->value.count, b_end = pb == other->value.count;
        if (a_end || b_end)
            return a_end && b_end;
        if (!u32_slot_id_pair_equal(self->value.at[pa]->at[ia], other->value.at[pb]->at[ib]))
            return false;
        ia++;
        ib++;
    }
}

// scene_names.rs:240-245
bool number_index_slot_id_u32_pair_equal(const struct number_index_slot_id_u32_pair *self,
                                         const struct number_index_slot_id_u32_pair *other) {
    size_t pa = 0, ia = 0, pb = 0, ib = 0;
    for (;;) {
        while (pa < self->value.count && ia == self->value.at[pa]->count) {
            pa++;
            ia = 0;
        }
        while (pb < other->value.count && ib == other->value.at[pb]->count) {
            pb++;
            ib = 0;
        }
        bool a_end = pa == self->value.count, b_end = pb == other->value.count;
        if (a_end || b_end)
            return a_end && b_end;
        if (!u32_slot_id_u32_pair_pair_equal(self->value.at[pa]->at[ia], other->value.at[pb]->at[ib]))
            return false;
        ia++;
        ib++;
    }
}

// scene_names.rs:248-252
void scene_names_shrink_vec_u32_slot_id_pair_list_shared(struct u32_slot_id_pair_list_shared_list *v) {
    (void)v;
}

// scene_names.rs:248-252
void scene_names_shrink_vec_u32_slot_id_u32_pair_pair_list_shared(
    struct u32_slot_id_u32_pair_pair_list_shared_list *v) {
    (void)v;
}

// scene_names.rs:248-252
void scene_names_shrink_vec_u32_x64_shared(struct u32_x64_shared_list *v) {
    (void)v;
}

// scene_names.rs:255-257
size_t number_index_slot_id_page(const struct number_index_slot_id *self, uint32_t key) {
    size_t lo = 0, hi = self->value.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        const struct u32_slot_id_pair_list *page = self->value.at[mid];
        if (page->at[page->count - 1].first < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

// scene_names.rs:255-257
size_t number_index_slot_id_u32_pair_page(const struct number_index_slot_id_u32_pair *self, uint32_t key) {
    size_t lo = 0, hi = self->value.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        const struct u32_slot_id_u32_pair_pair_list *page = self->value.at[mid];
        if (page->at[page->count - 1].first < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

// scene_names.rs:261-270
// Consecutive numbers need no search. Verify the candidate because earlier retirements can leave gaps
// anywhere in the page.
bool number_index_slot_id_position(struct u32_slot_id_pair_list entries, uint32_t key, size_t *out,
                                   size_t *error) {
    if (key < entries.at[0].first) {
        *error = 0;
        return false;
    }
    size_t guess = key - entries.at[0].first;
    if (guess < entries.count && entries.at[guess].first == key) {
        *out = guess;
        return true;
    }
    size_t lo = 0, hi = entries.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (entries.at[mid].first < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo < entries.count && entries.at[lo].first == key) {
        *out = lo;
        return true;
    }
    *error = lo;
    return false;
}

// scene_names.rs:261-270
// Consecutive numbers need no search. Verify the candidate because earlier retirements can leave gaps
// anywhere in the page.
bool number_index_slot_id_u32_pair_position(struct u32_slot_id_u32_pair_pair_list entries, uint32_t key,
                                            size_t *out, size_t *error) {
    if (key < entries.at[0].first) {
        *error = 0;
        return false;
    }
    size_t guess = key - entries.at[0].first;
    if (guess < entries.count && entries.at[guess].first == key) {
        *out = guess;
        return true;
    }
    size_t lo = 0, hi = entries.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (entries.at[mid].first < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo < entries.count && entries.at[lo].first == key) {
        *out = lo;
        return true;
    }
    *error = lo;
    return false;
}

// scene_names.rs:272-276
struct slot_id_option number_index_slot_id_get(const struct number_index_slot_id *self, uint32_t key) {
    size_t page = number_index_slot_id_page(self, key);
    if (page >= self->value.count)
        return (struct slot_id_option){};
    struct u32_slot_id_pair_list entries = *self->value.at[page];
    size_t i, gap;
    if (!number_index_slot_id_position(entries, key, &i, &gap))
        return (struct slot_id_option){};
    return (struct slot_id_option){true, entries.at[i].second};
}

// scene_names.rs:272-276
struct slot_id_u32_pair_option number_index_slot_id_u32_pair_get(
    const struct number_index_slot_id_u32_pair *self, uint32_t key) {
    size_t page = number_index_slot_id_u32_pair_page(self, key);
    if (page >= self->value.count)
        return (struct slot_id_u32_pair_option){};
    struct u32_slot_id_u32_pair_pair_list entries = *self->value.at[page];
    size_t i, gap;
    if (!number_index_slot_id_u32_pair_position(entries, key, &i, &gap))
        return (struct slot_id_u32_pair_option){};
    return (struct slot_id_u32_pair_option){true, entries.at[i].second};
}

// scene_names.rs:278-305
struct slot_id_option number_index_slot_id_insert(struct number_index_slot_id *self, uint32_t key,
                                                  struct slot_id value) {
    size_t page = number_index_slot_id_page(self, key);
    if (page == self->value.count) {
        struct u32_slot_id_pair_list **last = LAST(self->value);
        if (!last || (*last)->count == NUMBER_PAGE)
            PUSH(&self->value, NEW(struct u32_slot_id_pair_list));
        struct u32_slot_id_pair_list **tail = LAST(self->value);
        OWN(tail, u32_slot_id_pair_list_clone(**tail));
        PUSH(*tail, ((struct u32_slot_id_pair){key, value}));
        return (struct slot_id_option){};
    }
    OWN(&self->value.at[page], u32_slot_id_pair_list_clone(*self->value.at[page]));
    struct u32_slot_id_pair_list *entries = self->value.at[page];
    size_t i, gap;
    if (number_index_slot_id_position(*entries, key, &i, &gap)) {
        struct slot_id old = entries->at[i].second;
        entries->at[i].second = value;
        return (struct slot_id_option){true, old};
    }
    i = gap;
    if (entries->count < NUMBER_PAGE) {
        INSERT(entries, i, ((struct u32_slot_id_pair){key, value}));
        return (struct slot_id_option){};
    }
    size_t middle = NUMBER_PAGE / 2;
    struct u32_slot_id_pair_list right = COPY(SUBLIST(*entries, middle, entries->count));
    entries->count = middle;
    if (i < middle)
        INSERT(entries, i, ((struct u32_slot_id_pair){key, value}));
    else
        INSERT(&right, i - middle, ((struct u32_slot_id_pair){key, value}));
    INSERT(&self->value, page + 1, BOX(right));
    return (struct slot_id_option){};
}

// scene_names.rs:278-305
struct slot_id_u32_pair_option number_index_slot_id_u32_pair_insert(
    struct number_index_slot_id_u32_pair *self, uint32_t key, struct slot_id_u32_pair value) {
    size_t page = number_index_slot_id_u32_pair_page(self, key);
    if (page == self->value.count) {
        struct u32_slot_id_u32_pair_pair_list **last = LAST(self->value);
        if (!last || (*last)->count == NUMBER_PAGE)
            PUSH(&self->value, NEW(struct u32_slot_id_u32_pair_pair_list));
        struct u32_slot_id_u32_pair_pair_list **tail = LAST(self->value);
        OWN(tail, u32_slot_id_u32_pair_pair_list_clone(**tail));
        PUSH(*tail, ((struct u32_slot_id_u32_pair_pair){key, value}));
        return (struct slot_id_u32_pair_option){};
    }
    OWN(&self->value.at[page], u32_slot_id_u32_pair_pair_list_clone(*self->value.at[page]));
    struct u32_slot_id_u32_pair_pair_list *entries = self->value.at[page];
    size_t i, gap;
    if (number_index_slot_id_u32_pair_position(*entries, key, &i, &gap)) {
        struct slot_id_u32_pair old = entries->at[i].second;
        entries->at[i].second = value;
        return (struct slot_id_u32_pair_option){true, old};
    }
    i = gap;
    if (entries->count < NUMBER_PAGE) {
        INSERT(entries, i, ((struct u32_slot_id_u32_pair_pair){key, value}));
        return (struct slot_id_u32_pair_option){};
    }
    size_t middle = NUMBER_PAGE / 2;
    struct u32_slot_id_u32_pair_pair_list right = COPY(SUBLIST(*entries, middle, entries->count));
    entries->count = middle;
    if (i < middle)
        INSERT(entries, i, ((struct u32_slot_id_u32_pair_pair){key, value}));
    else
        INSERT(&right, i - middle, ((struct u32_slot_id_u32_pair_pair){key, value}));
    INSERT(&self->value, page + 1, BOX(right));
    return (struct slot_id_u32_pair_option){};
}

// scene_names.rs:307-314
struct number_index_slot_id number_index_slot_id_from_sorted(struct u32_slot_id_pair_list items) {
    struct number_index_slot_id result = {};
    for (size_t start = 0; start < items.count; start += NUMBER_PAGE) {
        size_t end = start + NUMBER_PAGE < items.count ? start + NUMBER_PAGE : items.count;
        PUSH(&result.value, BOX(COPY(SUBLIST(items, start, end))));
    }
    return result;
}

// scene_names.rs:307-314
struct number_index_slot_id_u32_pair number_index_slot_id_u32_pair_from_sorted(
    struct u32_slot_id_u32_pair_pair_list items) {
    struct number_index_slot_id_u32_pair result = {};
    for (size_t start = 0; start < items.count; start += NUMBER_PAGE) {
        size_t end = start + NUMBER_PAGE < items.count ? start + NUMBER_PAGE : items.count;
        PUSH(&result.value, BOX(COPY(SUBLIST(items, start, end))));
    }
    return result;
}

// scene_names.rs:316-334
void number_index_slot_id_remove(struct number_index_slot_id *self, uint32_t key) {
    size_t page = number_index_slot_id_page(self, key);
    if (page >= self->value.count)
        return;
    size_t i, gap;
    if (!number_index_slot_id_position(*self->value.at[page], key, &i, &gap))
        return;
    if (self->value.at[page]->count == 1) {
        REMOVE(&self->value, page, 1);
        return;
    }
    OWN(&self->value.at[page], u32_slot_id_pair_list_clone(*self->value.at[page]));
    REMOVE(self->value.at[page], i, 1);
}

// scene_names.rs:316-334
void number_index_slot_id_u32_pair_remove(struct number_index_slot_id_u32_pair *self, uint32_t key) {
    size_t page = number_index_slot_id_u32_pair_page(self, key);
    if (page >= self->value.count)
        return;
    size_t i, gap;
    if (!number_index_slot_id_u32_pair_position(*self->value.at[page], key, &i, &gap))
        return;
    if (self->value.at[page]->count == 1) {
        REMOVE(&self->value, page, 1);
        return;
    }
    OWN(&self->value.at[page], u32_slot_id_u32_pair_pair_list_clone(*self->value.at[page]));
    REMOVE(self->value.at[page], i, 1);
}

// scene_names.rs:354-356
struct slot_id_u32_pair_option node_numbers_rebound(const struct node_numbers *self, uint32_t slot) {
    if (!self->reused)
        return (struct slot_id_u32_pair_option){};
    return number_index_slot_id_u32_pair_get(&self->reused->rebound, slot);
}

// scene_names.rs:358-360
double node_numbers_scroll_offset(const struct node_numbers *self, struct slot_id id) {
    return node_numbers_scroll_offsets(self, id).first;
}

// scene_names.rs:363-369
struct f64_f64_pair node_numbers_scroll_offsets(const struct node_numbers *self, struct slot_id id) {
    if (!self->scroll_offsets)
        return (struct f64_f64_pair){};
    const struct f64_f64_pair *offsets = slot_id_f64_f64_pair_map_get(*self->scroll_offsets, id);
    return offsets ? *offsets : (struct f64_f64_pair){};
}

// scene_names.rs:370-372
void node_numbers_remember_offset(struct node_numbers *self, struct slot_id id, double offset) {
    node_numbers_remember_offsets(self, id, offset, offset);
}

// scene_names.rs:374-384
void node_numbers_remember_offsets(struct node_numbers *self, struct slot_id id, double offset,
                                   double reported) {
    if (offset != 0. || reported != 0.) {
        if (!self->scroll_offsets)
            self->scroll_offsets = NEW(struct slot_id_f64_f64_pair_map);
        OWN(&self->scroll_offsets, slot_id_f64_f64_pair_map_clone(*self->scroll_offsets));
        slot_id_f64_f64_pair_map_put(self->scroll_offsets, id, (struct f64_f64_pair){offset, reported});
    } else if (self->scroll_offsets && slot_id_f64_f64_pair_map_has(*self->scroll_offsets, id)) {
        OWN(&self->scroll_offsets, slot_id_f64_f64_pair_map_clone(*self->scroll_offsets));
        slot_id_f64_f64_pair_map_remove(self->scroll_offsets, id, nullptr);
        if (self->scroll_offsets->count == 0)
            self->scroll_offsets = nullptr;
    }
}
