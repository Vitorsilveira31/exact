// layout/api/src/space.rs
#include "layout.h"

const uint64_t FAST_HASHER_K = 5871781006564002453ull;

static bool constraint_space_eq_rare(const struct constraint_space *self,
                                     const struct constraint_space *other);
static void constraint_space_hash_rare(const struct constraint_space *self, struct fast_hasher *state);
static bool constraint_space_is_normal_form_of(const struct constraint_space *self,
                                               const struct constraint_space *asked,
                                               const struct node_info *info);

static uint64_t rotate_left(uint64_t x, unsigned n) {
    return (x << n) | (x >> (64 - n));
}

static uint64_t fast_hasher_finish(const struct fast_hasher *self) {
    uint64_t z = self->value;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}

// space.rs:18-20
void fast_hasher_mix(struct fast_hasher *self, uint64_t word) {
    self->value = (rotate_left(self->value, 5) ^ word) * FAST_HASHER_K;
}

// space.rs:42-44
void fast_hasher_write_u8(struct fast_hasher *self, uint8_t i) {
    fast_hasher_mix(self, i);
}

// space.rs:50-52
void fast_hasher_write_u32(struct fast_hasher *self, uint32_t i) {
    fast_hasher_mix(self, i);
}

// space.rs:54-56
void fast_hasher_write_u64(struct fast_hasher *self, uint64_t i) {
    fast_hasher_mix(self, i);
}

// space.rs:58-60
void fast_hasher_write_usize(struct fast_hasher *self, size_t i) {
    fast_hasher_mix(self, i);
}

// space.rs:62-64
void fast_hasher_write_i32(struct fast_hasher *self, int32_t i) {
    fast_hasher_mix(self, (uint32_t)i);
}

// space.rs:642-652
uint64_t space_fast_hash_constraint_space(const struct constraint_space *value) {
    // The Hash of ConstraintSpace, then the finish of its hasher.
    struct fast_hasher state = {};
    struct space_id packed = constraint_space_pack(value);
    const uint64_t *c = packed.value.at;
    fast_hasher_write_u64(&state, c[0] ^ rotate_left(value->env.value, 20));
    fast_hasher_write_u64(&state, c[1]);
    if ((c[0] & 0xf0) != 0)
        fast_hasher_write_u64(&state, c[2]);
    if ((c[0] & 0x300) != 0)
        fast_hasher_write_u64(&state, c[3]);
    constraint_space_hash_rare(value, &state);
    return fast_hasher_finish(&state);
}

// space.rs:657-669
uint64_t space_fast_hash_exclusion_space(const struct exclusion_space *value) {
    // The derived Hash: the length of each list, then the fields in order; an enum hashes its discriminant.
    struct fast_hasher state = {};
    fast_hasher_write_usize(&state, value->rects.count);
    EACH (rect, value->rects) {
        fast_hasher_write_i32(&state, rect->rect.x.value);
        fast_hasher_write_i32(&state, rect->rect.y.value);
        fast_hasher_write_i32(&state, rect->rect.width.value);
        fast_hasher_write_i32(&state, rect->rect.height.value);
        fast_hasher_write_usize(&state, rect->side);
    }
    fast_hasher_write_usize(&state, value->bands_from.some);
    if (value->bands_from.some)
        fast_hasher_write_i32(&state, value->bands_from.value.value);
    return fast_hasher_finish(&state);
}

// space.rs:130-132
bool constraint_space_needs_orthogonal_fallback(const struct constraint_space *self,
                                                struct subtree_deps deps) {
    return deps.viewport != 0
           || (types_writing_mode_is_vertical(self->writing.mode)
               && subtree_deps_reads_basis(deps, 0, false));
}

// space.rs:136-141
struct available constraint_space_orthogonal_fallback(const struct constraint_space *self) {
    if (self->fixed.at[1].some && !self->fixed.at[1].value.second.value)
        return (struct available){.kind = AVAILABLE_MAX_CONTENT};
    return self->available.at[1];
}

// space.rs:143-158
struct intrinsic_input constraint_space_intrinsic_input(const struct constraint_space *self,
                                                        struct epoch epoch) {
    struct layout_unit_option definite_block = {};
    if (self->fixed.at[1].some && self->fixed.at[1].value.second.value)
        definite_block = (struct layout_unit_option){true, self->fixed.at[1].value.first};
    return (struct intrinsic_input){
        .writing = self->writing,
        .epoch = epoch,
        .env = self->env,
        .percent_basis = self->percent_basis,
        .stretch_fit = self->stretch_fit,
        .orthogonal_flow = self->orthogonal_flow,
        .definite_block = definite_block,
        .ignore_preferred_inline_size = self->ignore_own_size.at[0],
        .ignore_preferred_block_size = self->ignore_own_size.at[1],
        .ignore_inline_bounds = self->ignore_own_bounds.at[0],
        .max_content_only = false,
        .fits_nested_table = false,
    };
}

// space.rs:162-177
struct constraint_space intrinsic_input_constraint_space(const struct intrinsic_input *self) {
    struct constraint_space out = constraint_space_default();
    out.writing = self->writing;
    out.env = self->env;
    out.percent_basis = self->percent_basis;
    out.stretch_fit = self->stretch_fit;
    out.orthogonal_flow = self->orthogonal_flow;
    out.fixed.at[0] = (struct layout_unit_definite_pair_option){};
    out.fixed.at[1] = (struct layout_unit_definite_pair_option){};
    if (self->definite_block.some)
        out.fixed.at[1] =
            (struct layout_unit_definite_pair_option){true, {self->definite_block.value, {true}}};
    out.ignore_own_size =
        (struct bool_x2){{self->ignore_preferred_inline_size, self->ignore_preferred_block_size}};
    out.ignore_own_bounds = (struct bool_x2){{self->ignore_inline_bounds, false}};
    return out;
}

// space.rs:180-185
struct constraint_space intrinsic_input_content_space(const struct intrinsic_input *self) {
    struct constraint_space out = intrinsic_input_constraint_space(self);
    out.ignore_own_size = (struct bool_x2){{true, self->ignore_preferred_block_size}};
    return out;
}

// space.rs:191-196
struct layout_unit_option constraint_space_block_measurement_target(const struct constraint_space *self) {
    if (self->available.at[1].kind == AVAILABLE_DEFINITE && self->ignore_own_size.at[1]
        && !self->fixed.at[1].some)
        return (struct layout_unit_option){true, self->available.at[1].definite};
    return (struct layout_unit_option){};
}

// space.rs:198-200
struct layout_unit_option constraint_space_padding_basis(const struct constraint_space *self) {
    return self->percent_basis.at[self->orthogonal_flow ? 1 : 0];
}

// space.rs:203-219
bool constraint_space_has_rare(const struct constraint_space *self) {
    return ((self->margin_strut.positive.value | self->margin_strut.negative.value
             | self->margin_origin.value)
            != 0)
           || self->leading_margin_only || self->adjoining_floats != 0
           || self->auto_inline != AUTO_INLINE_NORMAL || self->orthogonal_flow || self->bfc_offset.some
           || self->clearance_floor.some || self->exclusions.some || self->fragmentainer.some
           || self->incoming_break.some || self->stretch_fit.at[0].some || self->stretch_fit.at[1].some;
}

// space.rs:223-236
static bool constraint_space_eq_rare(const struct constraint_space *self,
                                     const struct constraint_space *other) {
    return margin_strut_equal(self->margin_strut, other->margin_strut)
           && self->leading_margin_only == other->leading_margin_only
           && layout_unit_equal(self->margin_origin, other->margin_origin)
           && self->adjoining_floats == other->adjoining_floats
           && layout_point_option_equal(self->bfc_offset, other->bfc_offset)
           && layout_unit_option_equal(self->clearance_floor, other->clearance_floor)
           && exclusion_space_id_option_equal(self->exclusions, other->exclusions)
           && fragmentainer_option_equal(self->fragmentainer, other->fragmentainer)
           && break_token_id_option_equal(self->incoming_break, other->incoming_break)
           && self->auto_inline == other->auto_inline && self->orthogonal_flow == other->orthogonal_flow
           && layout_unit_option_x2_equal(&self->stretch_fit, &other->stretch_fit);
}

// space.rs:240-253
static void constraint_space_hash_rare(const struct constraint_space *self, struct fast_hasher *state) {
    // Options hash their discriminant (None is 0, Some is 1) and then the value.
    fast_hasher_write_i32(state, self->margin_strut.positive.value);
    fast_hasher_write_i32(state, self->margin_strut.negative.value);
    fast_hasher_write_u8(state, self->leading_margin_only);
    fast_hasher_write_i32(state, self->margin_origin.value);
    fast_hasher_write_u8(state, self->adjoining_floats);
    fast_hasher_write_usize(state, self->bfc_offset.some);
    if (self->bfc_offset.some) {
        fast_hasher_write_i32(state, self->bfc_offset.value.x.value);
        fast_hasher_write_i32(state, self->bfc_offset.value.y.value);
    }
    fast_hasher_write_usize(state, self->clearance_floor.some);
    if (self->clearance_floor.some)
        fast_hasher_write_i32(state, self->clearance_floor.value.value);
    fast_hasher_write_usize(state, self->exclusions.some);
    if (self->exclusions.some)
        fast_hasher_write_u32(state, self->exclusions.value.value);
    fast_hasher_write_usize(state, self->fragmentainer.some);
    if (self->fragmentainer.some) {
        fast_hasher_write_i32(state, self->fragmentainer.value.available_block.value);
        fast_hasher_write_u32(state, self->fragmentainer.value.break_rules.value);
    }
    fast_hasher_write_usize(state, self->incoming_break.some);
    if (self->incoming_break.some)
        fast_hasher_write_u32(state, self->incoming_break.value.value);
    fast_hasher_write_usize(state, self->auto_inline);
    fast_hasher_write_u8(state, self->orthogonal_flow);
    // An array hashes its length, then its items.
    fast_hasher_write_usize(state, 2);
    for (int i = 0; i < 2; i++) {
        fast_hasher_write_usize(state, self->stretch_fit.at[i].some);
        if (self->stretch_fit.at[i].some)
            fast_hasher_write_i32(state, self->stretch_fit.at[i].value.value);
    }
}

// space.rs:263-269
bool constraint_space_own_box_reads_no_inline_basis(const struct constraint_space *self,
                                                    struct subtree_hints hints) {
    if (self->fixed.at[0].some)
        return subtree_hints_node_no_inline_basis_at_given_width(hints);
    return subtree_hints_node_fixed_px_inline(hints) && !self->ignore_own_size.at[0];
}

// space.rs:273-285
bool constraint_space_reads_block_offer(const struct constraint_space *self, struct subtree_deps deps,
                                        struct subtree_hints hints) {
    if (self->available.at[1].kind == AVAILABLE_MAX_CONTENT)
        return false;
    if (self->available.at[1].kind == AVAILABLE_DEFINITE && subtree_hints_node_no_own_block_offer(hints))
        return constraint_space_block_measurement_target(self).some;
    return deps.available_block != 0 || constraint_space_needs_orthogonal_fallback(self, deps)
           || constraint_space_block_measurement_target(self).some;
}

// space.rs:288-320
void constraint_space_normalize_in_place(struct constraint_space *self, struct subtree_deps deps,
                                         struct subtree_hints hints) {
    if (!subtree_deps_reads_basis(deps, 0, self->orthogonal_flow)
        || (constraint_space_own_box_reads_no_inline_basis(self, hints) && !self->fragmentainer.some
            && self->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB)) {
        self->percent_basis.at[0] = (struct layout_unit_option){};
    }
    if (!subtree_deps_reads_basis(deps, 1, self->orthogonal_flow)
        || (subtree_hints_node_no_own_block_basis(hints) && !self->fragmentainer.some
            && !self->orthogonal_flow && self->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB)) {
        self->percent_basis.at[1] = (struct layout_unit_option){};
    }
    if (subtree_hints_node_fixed_px_inline(hints) && self->available.at[0].kind == AVAILABLE_DEFINITE
        && !self->fixed.at[0].some && !self->ignore_own_size.at[0]
        && self->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB && !self->fragmentainer.some
        && !self->exclusions.some) {
        self->available.at[0] = (struct available){.kind = AVAILABLE_MAX_CONTENT};
    }
    if (!constraint_space_reads_block_offer(self, deps, hints))
        self->available.at[1] = (struct available){.kind = AVAILABLE_MAX_CONTENT};
    if (!self->exclusions.some && !self->clearance_floor.some && deps.clearance == 0)
        self->bfc_offset = (struct layout_point_option){};
}

// space.rs:324-326
bool constraint_space_answers(const struct constraint_space *self, const struct constraint_space *asked,
                              const struct node_info *info) {
    return constraint_space_same_width(self, asked, info)
           && constraint_space_is_normal_form_of(self, asked, info);
}

// space.rs:331-337
bool constraint_space_same_width(const struct constraint_space *self, const struct constraint_space *asked,
                                 const struct node_info *info) {
    (void)info;
    return layout_unit_definite_pair_option_equal(self->fixed.at[0], asked->fixed.at[0])
           && (available_equal(self->available.at[0], asked->available.at[0])
               || self->available.at[0].kind == AVAILABLE_MAX_CONTENT);
}

// space.rs:340-342
static bool constraint_space_is_normal_form_of(const struct constraint_space *self,
                                               const struct constraint_space *asked,
                                               const struct node_info *info) {
    struct constraint_space normal = constraint_space_normalize_for(asked, info->deps, info->hints);
    return constraint_space_equal(self, &normal);
}

// space.rs:345-349
struct constraint_space constraint_space_normalize_for(const struct constraint_space *self,
                                                       struct subtree_deps deps, struct subtree_hints hints) {
    struct constraint_space key = *self;
    constraint_space_normalize_in_place(&key, deps, hints);
    return key;
}

// space.rs:354-379
bool constraint_space_equal(const struct constraint_space *self, const struct constraint_space *other) {
    if (!available_equal(self->available.at[0], other->available.at[0])
        || !layout_unit_definite_pair_option_equal(self->fixed.at[0], other->fixed.at[0])
        || !layout_unit_definite_pair_option_equal(self->fixed.at[1], other->fixed.at[1])
        || !available_equal(self->available.at[1], other->available.at[1])
        || !layout_unit_option_equal(self->percent_basis.at[0], other->percent_basis.at[0])
        || !layout_unit_option_equal(self->percent_basis.at[1], other->percent_basis.at[1])
        || !env_revision_equal(self->env, other->env)
        || self->new_formatting_context != other->new_formatting_context
        || !bool_x2_equal(&self->ignore_own_size, &other->ignore_own_size)
        || !bool_x2_equal(&self->ignore_own_bounds, &other->ignore_own_bounds)
        || self->layout_root != other->layout_root || !writing_equal(self->writing, other->writing)) {
        return false;
    }
    bool rare_a = constraint_space_has_rare(self);
    bool rare_b = constraint_space_has_rare(other);
    if (!(rare_a || rare_b))
        return true;
    if (rare_a != rare_b)
        return false;
    return constraint_space_eq_rare(self, other);
}

// space.rs:392-395
struct space_id space_id_default(void) {
    // `Available::MaxContent` twice.
    return (struct space_id){.value = {.at = {2 | (2 << 2)}}};
}

// space.rs:398-404
struct u64_u32_pair space_pack_available(struct available a) {
    if (a.kind == AVAILABLE_DEFINITE)
        return (struct u64_u32_pair){0, (uint32_t)a.definite.value};
    if (a.kind == AVAILABLE_MIN_CONTENT)
        return (struct u64_u32_pair){1, 0};
    return (struct u64_u32_pair){2, 0};
}

// space.rs:407-412
struct u64_u32_pair space_pack_fixed(struct layout_unit_definite_pair_option f) {
    if (!f.some)
        return (struct u64_u32_pair){0, 0};
    return (struct u64_u32_pair){1 + f.value.second.value, (uint32_t)f.value.first.value};
}

// space.rs:415-420
struct u64_u32_pair space_pack_opt_unit(struct layout_unit_option u) {
    if (!u.some)
        return (struct u64_u32_pair){0, 0};
    return (struct u64_u32_pair){1, (uint32_t)u.value.value};
}
