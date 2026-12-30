// layout/api/src/space.rs
#include "layout.h"

enum : uint64_t { SPACE_NAMED = 1048576 };

static struct space_id space_pack_fields(struct available a0, struct available a1,
                                         struct layout_unit_definite_pair_option f0,
                                         struct layout_unit_definite_pair_option f1,
                                         struct layout_unit_option p0, struct layout_unit_option p1,
                                         const struct constraint_space *space);
static bool space_id_unpacked_answers(struct space_id self, const struct constraint_space *asked,
                                      const struct node_info *info, struct interner_constraint_space *named);
static void space_remove_interned(struct hash_index *index, uint32_t *next, uint32_t id, uint64_t hash,
                                  uint64_t (*hash_of)(void *context, uint32_t), void *context);

// space.rs:423-459
static struct space_id space_pack_fields(struct available a0, struct available a1,
                                         struct layout_unit_definite_pair_option f0,
                                         struct layout_unit_definite_pair_option f1,
                                         struct layout_unit_option p0, struct layout_unit_option p1,
                                         const struct constraint_space *space) {
    struct u64_u32_pair pa0 = space_pack_available(a0), pa1 = space_pack_available(a1);
    struct u64_u32_pair pf0 = space_pack_fixed(f0), pf1 = space_pack_fixed(f1);
    struct u64_u32_pair pp0 = space_pack_opt_unit(p0), pp1 = space_pack_opt_unit(p1);
    uint64_t w0 = pa0.first | (pa1.first << 2) | (pf0.first << 4) | (pf1.first << 6) | (pp0.first << 8)
                  | (pp1.first << 9) | ((uint64_t)space->ignore_own_size.at[0] << 10)
                  | ((uint64_t)space->ignore_own_size.at[1] << 11)
                  | ((uint64_t)space->ignore_own_bounds.at[0] << 12)
                  | ((uint64_t)space->ignore_own_bounds.at[1] << 13) | ((uint64_t)space->layout_root << 14)
                  | ((uint64_t)space->new_formatting_context << 15) | ((uint64_t)space->writing.mode << 16)
                  | ((uint64_t)space->writing.direction << 19) | (space->env.value << 32);
    return (struct space_id){.value.at = {w0, (uint64_t)pa0.second | ((uint64_t)pa1.second << 32),
                                          (uint64_t)pf0.second | ((uint64_t)pf1.second << 32),
                                          (uint64_t)pp0.second | ((uint64_t)pp1.second << 32)}};
}

// space.rs:464-466
bool constraint_space_packs(const struct constraint_space *self) {
    return !constraint_space_has_rare(self) && self->env.value <= UINT32_MAX;
}

// space.rs:468-478
struct space_id constraint_space_pack(const struct constraint_space *self) {
    return space_pack_fields(self->available.at[0], self->available.at[1], self->fixed.at[0],
                             self->fixed.at[1], self->percent_basis.at[0], self->percent_basis.at[1], self);
}

// space.rs:483-485
struct space_id space_id_named(struct space_name name) {
    return (struct space_id){.value.at = {SPACE_NAMED, name.value, 0, 0}};
}

// space.rs:487-489
struct space_name_option space_id_name(struct space_id self) {
    if (!(self.value.at[0] & SPACE_NAMED))
        return (struct space_name_option){};
    return (struct space_name_option){true, {(uint32_t)self.value.at[1]}};
}

// space.rs:492-494
struct space_id_option space_id_of(const struct constraint_space *normalized) {
    if (!constraint_space_packs(normalized))
        return (struct space_id_option){};
    return (struct space_id_option){true, constraint_space_pack(normalized)};
}

// space.rs:497-542
struct space_id_option space_id_of_normal_form(const struct constraint_space *space, struct subtree_deps deps,
                                               struct subtree_hints hints) {
    if (!constraint_space_packs(space))
        return (struct space_id_option){};
    bool horiz = space->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB;
    struct layout_unit_option p0 = space->percent_basis.at[0];
    if (!subtree_deps_reads_basis(deps, 0, false)
        || (constraint_space_own_box_reads_no_inline_basis(space, hints) && horiz))
        p0 = (struct layout_unit_option){};
    struct layout_unit_option p1 = space->percent_basis.at[1];
    if (!subtree_deps_reads_basis(deps, 1, false) || (subtree_hints_node_no_own_block_basis(hints) && horiz))
        p1 = (struct layout_unit_option){};
    struct available a0 = space->available.at[0];
    if (subtree_hints_node_fixed_px_inline(hints) && a0.kind == AVAILABLE_DEFINITE && !space->fixed.at[0].some
        && !space->ignore_own_size.at[0] && horiz)
        a0 = (struct available){.kind = AVAILABLE_MAX_CONTENT};
    struct available a1 = (struct available){.kind = AVAILABLE_MAX_CONTENT};
    if (constraint_space_reads_block_offer(space, deps, hints))
        a1 = space->available.at[1];
    return (struct space_id_option){
        true, space_pack_fields(a0, a1, space->fixed.at[0], space->fixed.at[1], p0, p1, space)};
}

// space.rs:545-562
bool space_id_answers(struct space_id self, const struct constraint_space *asked,
                      const struct node_info *info, struct interner_constraint_space *named) {
    // In a resize the width mostly tells, and a name holds none.
    if (!(space_id_name(self).some || space_id_same_width(self, asked)))
        return false;
    struct space_id_option normal = space_id_of_normal_form(asked, info->deps, info->hints);
    if (!normal.some)
        return space_id_unpacked_answers(self, asked, info, named);
    for (uint32_t i = 0; i < 4; i++)
        if (self.value.at[i] != normal.value.value.at[i])
            return false;
    return true;
}

// space.rs:564-575
static bool space_id_unpacked_answers(struct space_id self, const struct constraint_space *asked,
                                      const struct node_info *info, struct interner_constraint_space *named) {
    struct space_name_option name = space_id_name(self);
    struct constraint_space space;
    if (name.some) {
        const struct constraint_space *known = interner_constraint_space_get(named, name.value.value);
        if (!known)
            UNREACHABLE("unknown space");
        space = *known;
    } else {
        space = space_id_unpack(self);
    }
    return constraint_space_answers(&space, asked, info);
}

// space.rs:578-590
uint32_t space_id_digest(struct space_id self) {
    const uint64_t *words = self.value.at;
    struct fast_hasher h = {};
    fast_hasher_mix(&h, words[0]);
    fast_hasher_mix(&h, words[1]);
    if (words[0] & 0xf0)
        fast_hasher_mix(&h, words[2]);
    if (words[0] & 0x300)
        fast_hasher_mix(&h, words[3]);
    // FastHasher::finish, whose finisher has no declaration in the headers.
    uint64_t z = h.value;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    z ^= z >> 31;
    return (uint32_t)(z >> 36);
}

// space.rs:592-598
bool space_id_same_width(struct space_id self, const struct constraint_space *asked) {
    uint64_t w0 = self.value.at[0];
    uint32_t available = (uint32_t)self.value.at[1], fixed = (uint32_t)self.value.at[2];
    struct u64_u32_pair pf = space_pack_fixed(asked->fixed.at[0]);
    struct u64_u32_pair pa = space_pack_available(asked->available.at[0]);
    return ((w0 >> 4) & 3) == pf.first && fixed == pf.second
           && (((w0 & 3) == 2) || ((w0 & 3) == pa.first && available == pa.second));
}

// Bit `i` of a packed word, as Rust's `w >> i & 1 != 0`.
static bool space_word_bit(uint64_t word, uint32_t i) {
    return ((word >> i) & 1) != 0;
}

// The `axis`-th 32-bit half of a packed word, as a layout unit.
static struct layout_unit space_word_unit(uint64_t word, uint32_t axis) {
    return layout_unit_from_raw((int32_t)(uint32_t)(word >> (32 * axis)));
}

// space.rs:600-639
struct constraint_space space_id_unpack(struct space_id self) {
    uint64_t w0 = self.value.at[0], available = self.value.at[1], fixed = self.value.at[2];
    uint64_t basis = self.value.at[3];
    struct constraint_space space = constraint_space_default();
    for (uint32_t axis = 0; axis < 2; axis++) {
        switch ((w0 >> (2 * axis)) & 3) {
        case 0:
            space.available.at[axis] =
                (struct available){.kind = AVAILABLE_DEFINITE, .definite = space_word_unit(available, axis)};
            break;
        case 1:
            space.available.at[axis] = (struct available){.kind = AVAILABLE_MIN_CONTENT};
            break;
        default:
            space.available.at[axis] = (struct available){.kind = AVAILABLE_MAX_CONTENT};
            break;
        }
        uint64_t given = (w0 >> (4 + 2 * axis)) & 3;
        if (given)
            space.fixed.at[axis] =
                (struct layout_unit_definite_pair_option){true, {space_word_unit(fixed, axis), {given == 2}}};
        if (space_word_bit(w0, 8 + axis))
            space.percent_basis.at[axis] = (struct layout_unit_option){true, space_word_unit(basis, axis)};
    }
    space.ignore_own_size.at[0] = space_word_bit(w0, 10);
    space.ignore_own_size.at[1] = space_word_bit(w0, 11);
    space.ignore_own_bounds.at[0] = space_word_bit(w0, 12);
    space.ignore_own_bounds.at[1] = space_word_bit(w0, 13);
    space.layout_root = space_word_bit(w0, 14);
    space.new_formatting_context = space_word_bit(w0, 15);
    uint64_t mode = (w0 >> 16) & 7;
    space.writing.mode = mode < TYPES_WRITING_MODE_SIDEWAYS_LR ? (enum types_writing_mode)mode
                                                               : TYPES_WRITING_MODE_SIDEWAYS_LR;
    space.writing.direction = space_word_bit(w0, 19) ? TYPES_DIRECTION_RTL : TYPES_DIRECTION_LTR;
    space.env.value = w0 >> 32;
    return space;
}

// space.rs:672-695
static void space_remove_interned(struct hash_index *index, uint32_t *next, uint32_t id, uint64_t hash,
                                  uint64_t (*hash_of)(void *context, uint32_t), void *context) {
    // Shrinking the index only gives memory back, so it is left out with the callback that sizes it.
    (void)hash_of;
    (void)context;
    if (!hash_index_remove(index, hash, id))
        UNREACHABLE("missing interned id");
    if (index->count == 0) {
        *next = 0;
    } else if (id + 1 == *next) {
        *next = id;
    }
}

// The probe of an interned constraint space: the value and hash that an index entry must hold.
struct constraint_space_probe {
    struct interner_constraint_space *self;
    const struct constraint_space *value;
    uint64_t hash;
};

// The probe of an interned exclusion space.
struct exclusion_space_probe {
    struct interner_exclusion_space *self;
    const struct exclusion_space *value;
    uint64_t hash;
};

static bool constraint_space_probe_equal(void *context, uint32_t id) {
    const struct constraint_space_probe *probe = context;
    const struct u64_constraint_space_size_triple *entry =
        layout_pages_pages_u64_constraint_space_size_triple_get(&probe->self->values, u32_slot(id));
    return entry && entry->first == probe->hash && constraint_space_equal(&entry->second, probe->value);
}

static bool exclusion_space_probe_equal(void *context, uint32_t id) {
    const struct exclusion_space_probe *probe = context;
    const struct u64_exclusion_space_size_triple *entry =
        layout_pages_pages_u64_exclusion_space_size_triple_get(&probe->self->values, u32_slot(id));
    return entry && entry->first == probe->hash && exclusion_space_equal(&entry->second, probe->value);
}

// space.rs:705-711
struct interner_constraint_space interner_constraint_space_default(void) {
    return (struct interner_constraint_space){
        .values = layout_pages_pages_u64_constraint_space_size_triple_default()};
}

// space.rs:705-711
struct interner_exclusion_space interner_exclusion_space_default(void) {
    return (struct interner_exclusion_space){
        .values = layout_pages_pages_u64_exclusion_space_size_triple_default()};
}

// space.rs:705-711
struct interner_u8_list interner_u8_list_default(void) {
    return (struct interner_u8_list){.values = layout_pages_pages_u64_u8_list_size_triple_default()};
}

// space.rs:714-717
uint32_t interner_constraint_space_intern(struct interner_constraint_space *self,
                                          struct constraint_space value) {
    return interner_constraint_space_intern_hashed(self, value, space_fast_hash_constraint_space(&value));
}

// space.rs:714-717
uint32_t interner_exclusion_space_intern(struct interner_exclusion_space *self,
                                         struct exclusion_space value) {
    return interner_exclusion_space_intern_hashed(self, value, space_fast_hash_exclusion_space(&value));
}

// space.rs:720-744
uint32_t interner_constraint_space_intern_hashed(struct interner_constraint_space *self,
                                                 struct constraint_space value, uint64_t hash) {
    struct constraint_space_probe probe = {self, &value, hash};
    uint32_t found = hash_index_find(self->by_value, hash, constraint_space_probe_equal, &probe);
    if (found != NONE) {
        struct u64_constraint_space_size_triple *entry =
            layout_pages_pages_u64_constraint_space_size_triple_get_mut(&self->values, u32_slot(found));
        if (!entry)
            UNREACHABLE("unknown interned value");
        entry->third += 1;
        return found;
    }
    uint32_t id = self->next;
    if (id == UINT32_MAX)
        UNREACHABLE("interner exhausted");
    self->next = id + 1;
    layout_pages_pages_u64_constraint_space_size_triple_insert(
        &self->values, u32_slot(id), (struct u64_constraint_space_size_triple){hash, value, 1});
    hash_index_add(&self->by_value, hash, id);
    return id;
}

// space.rs:720-744
uint32_t interner_exclusion_space_intern_hashed(struct interner_exclusion_space *self,
                                                struct exclusion_space value, uint64_t hash) {
    struct exclusion_space_probe probe = {self, &value, hash};
    uint32_t found = hash_index_find(self->by_value, hash, exclusion_space_probe_equal, &probe);
    if (found != NONE) {
        struct u64_exclusion_space_size_triple *entry =
            layout_pages_pages_u64_exclusion_space_size_triple_get_mut(&self->values, u32_slot(found));
        if (!entry)
            UNREACHABLE("unknown interned value");
        entry->third += 1;
        return found;
    }
    uint32_t id = self->next;
    if (id == UINT32_MAX)
        UNREACHABLE("interner exhausted");
    self->next = id + 1;
    layout_pages_pages_u64_exclusion_space_size_triple_insert(
        &self->values, u32_slot(id), (struct u64_exclusion_space_size_triple){hash, value, 1});
    hash_index_add(&self->by_value, hash, id);
    return id;
}

// space.rs:746-748
const struct constraint_space *interner_constraint_space_get(struct interner_constraint_space *self,
                                                             uint32_t id) {
    const struct u64_constraint_space_size_triple *entry =
        layout_pages_pages_u64_constraint_space_size_triple_get(&self->values, u32_slot(id));
    return entry ? &entry->second : nullptr;
}

// space.rs:746-748
const struct exclusion_space *interner_exclusion_space_get(struct interner_exclusion_space *self,
                                                           uint32_t id) {
    const struct u64_exclusion_space_size_triple *entry =
        layout_pages_pages_u64_exclusion_space_size_triple_get(&self->values, u32_slot(id));
    return entry ? &entry->second : nullptr;
}

// space.rs:750-754
const struct constraint_space *interner_constraint_space_retain(struct interner_constraint_space *self,
                                                                uint32_t id) {
    struct u64_constraint_space_size_triple *entry =
        layout_pages_pages_u64_constraint_space_size_triple_get_mut(&self->values, u32_slot(id));
    if (!entry)
        UNREACHABLE("unknown interned value");
    entry->third += 1;
    return &entry->second;
}

// space.rs:750-754
const struct exclusion_space *interner_exclusion_space_retain(struct interner_exclusion_space *self,
                                                              uint32_t id) {
    struct u64_exclusion_space_size_triple *entry =
        layout_pages_pages_u64_exclusion_space_size_triple_get_mut(&self->values, u32_slot(id));
    if (!entry)
        UNREACHABLE("unknown interned value");
    entry->third += 1;
    return &entry->second;
}

// space.rs:750-754
struct u8_list interner_u8_list_retain(struct interner_u8_list *self, uint32_t id) {
    struct u64_u8_list_size_triple *entry =
        layout_pages_pages_u64_u8_list_size_triple_get_mut(&self->values, u32_slot(id));
    if (!entry)
        UNREACHABLE("unknown interned value");
    entry->third += 1;
    return entry->second;
}

// space.rs:755-766
bool interner_constraint_space_release(struct interner_constraint_space *self, uint32_t id) {
    struct u64_constraint_space_size_triple *entry =
        layout_pages_pages_u64_constraint_space_size_triple_get_mut(&self->values, u32_slot(id));
    if (!entry)
        UNREACHABLE("unknown interned value");
    entry->third -= 1;
    if (entry->third > 0)
        return false;
    struct u64_constraint_space_size_triple_option removed =
        layout_pages_pages_u64_constraint_space_size_triple_remove(&self->values, u32_slot(id));
    space_remove_interned(&self->by_value, &self->next, id, removed.value.first, nullptr, nullptr);
    return true;
}

// space.rs:755-766
bool interner_exclusion_space_release(struct interner_exclusion_space *self, uint32_t id) {
    struct u64_exclusion_space_size_triple *entry =
        layout_pages_pages_u64_exclusion_space_size_triple_get_mut(&self->values, u32_slot(id));
    if (!entry)
        UNREACHABLE("unknown interned value");
    entry->third -= 1;
    if (entry->third > 0)
        return false;
    struct u64_exclusion_space_size_triple_option removed =
        layout_pages_pages_u64_exclusion_space_size_triple_remove(&self->values, u32_slot(id));
    space_remove_interned(&self->by_value, &self->next, id, removed.value.first, nullptr, nullptr);
    return true;
}

// space.rs:755-766
bool interner_u8_list_release(struct interner_u8_list *self, uint32_t id) {
    struct u64_u8_list_size_triple *entry =
        layout_pages_pages_u64_u8_list_size_triple_get_mut(&self->values, u32_slot(id));
    if (!entry)
        UNREACHABLE("unknown interned value");
    entry->third -= 1;
    if (entry->third > 0)
        return false;
    struct u64_u8_list_size_triple_option removed =
        layout_pages_pages_u64_u8_list_size_triple_remove(&self->values, u32_slot(id));
    space_remove_interned(&self->by_value, &self->next, id, removed.value.first, nullptr, nullptr);
    return true;
}

// space.rs:771-773
struct exclusion_space_id_option exclusion_space_interner_intern(struct exclusion_space_interner *self,
                                                                 struct exclusion_space value) {
    if (!value.rects.count)
        return (struct exclusion_space_id_option){};
    return (struct exclusion_space_id_option){
        true, exclusion_space_id_new(interner_exclusion_space_intern(&self->value, value))};
}

// space.rs:774-776
const struct exclusion_space *exclusion_space_interner_get(struct exclusion_space_interner *self,
                                                           struct exclusion_space_id id) {
    return interner_exclusion_space_get(&self->value, exclusion_space_id_get(id));
}

// space.rs:777-779
void exclusion_space_interner_retain(struct exclusion_space_interner *self, struct exclusion_space_id id) {
    interner_exclusion_space_retain(&self->value, exclusion_space_id_get(id));
}

// space.rs:780-782
bool exclusion_space_interner_release(struct exclusion_space_interner *self, struct exclusion_space_id id) {
    return interner_exclusion_space_release(&self->value, exclusion_space_id_get(id));
}
