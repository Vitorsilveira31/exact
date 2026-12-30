// plan/src/builder.rs
#include "plan.h"

static struct type_kind_u32_option_u32_u32_str_id_u32_tuple builder_type_key(const struct types_row *row,
                                                                             uint32_t maximum);
static uint32_t plan_append_type(struct plan *self, struct types_row row, uint32_t maximum);
static uint32_t plan_builder_push_type_with_maximum(struct plan_builder *self, struct types_row row,
                                                    uint32_t maximum);
static void plan_builder_index_types(struct plan_builder *self);

// builder.rs:70-79
static struct type_kind_u32_option_u32_u32_str_id_u32_tuple builder_type_key(const struct types_row *row,
                                                                             uint32_t maximum) {
    return (struct type_kind_u32_option_u32_u32_str_id_u32_tuple){
        row->kind, row->elem, row->fields.start, row->fields.len, row->name, maximum};
}

// builder.rs:111-113
void body_hasher_mix(struct body_hasher *self, uint64_t word) {
    uint64_t rotated = (self->value << 5) | (self->value >> 59);
    self->value = (rotated ^ word) * 0x517cc1b727220a95ULL;
}

// builder.rs:118-126
// Append a type without interning it. A zero maximum leaves the type unbounded.
static uint32_t plan_append_type(struct plan *self, struct types_row row, uint32_t maximum) {
    uint32_t index = self->types.count;
    if (maximum != 0 || self->list_maxima.count) {
        while (self->list_maxima.count < index)
            PUSH(&self->list_maxima, {0});
        self->list_maxima.count = index;
        PUSH(&self->list_maxima, {maximum});
    }
    PUSH(&self->types, row);
    return index;
}

// builder.rs:132-134
void plan_builder_date_styles(struct plan_builder *self, uint8_t mask) {
    PUSH(&self->plan.date_styles, {mask});
}

// builder.rs:137-163
struct plan_builder plan_builder_new(uint64_t kernel_schema_digest, uint64_t compiler_identity) {
    struct plan_builder builder = {};
    builder.plan.kernel_schema_digest = kernel_schema_digest;
    builder.plan.compiler_identity = compiler_identity;
    // These eight distinct stack ids are part of the plan vocabulary.
    // A host may resolve several of them to one installed face; their
    // identities never collapse in the plan (LLP 1019 D3).
    static const enum stack_member_kind KINDS[] = {
        STACK_MEMBER_KIND_SYSTEM_UI, STACK_MEMBER_KIND_UI_SANS_SERIF, STACK_MEMBER_KIND_SANS_SERIF,
        STACK_MEMBER_KIND_UI_SERIF,  STACK_MEMBER_KIND_SERIF,         STACK_MEMBER_KIND_UI_MONOSPACE,
        STACK_MEMBER_KIND_MONOSPACE, STACK_MEMBER_KIND_UI_ROUNDED,
    };
    for (uint32_t i = 0; i < sizeof KINDS / sizeof *KINDS; i++) {
        struct stack_member_kind_u32_option_pair member = {KINDS[i], {}};
        plan_builder_font_stack(&builder, LIST_OF(struct stack_member_kind_u32_option_pair_list, member));
    }
    return builder;
}

// builder.rs:166-178
struct plan_builder plan_builder_from_plan(struct plan plan) {
    struct plan_builder builder = {};
    builder.plan = plan;
    for (uint32_t i = 0; i < builder.plan.strings.count; i++)
        slice_str_id_map_put(&builder.interned, builder.plan.strings.at[i], (struct str_id){i});
    return builder;
}

// builder.rs:181-189
struct str_id plan_builder_str(struct plan_builder *self, struct slice s) {
    struct str_id *found = slice_str_id_map_get(self->interned, s);
    if (found)
        return *found;
    struct str_id id = {self->plan.strings.count};
    PUSH(&self->plan.strings, s);
    slice_str_id_map_put(&self->interned, s, id);
    return id;
}

// builder.rs:193-210
struct plan_code plan_builder_code(struct plan_builder *self, struct asm_ asm_) {
    struct asm_expansion_list expansions = TAKE(&asm_.expansions);
    struct u8_list bytes = asm__finish(asm_);
    struct plan_code *found = u8_list_plan_code_map_get(self->bodies, bytes);
    if (found)
        return *found;
    struct u8_list *pool = plan_code_mut(&self->plan);
    struct plan_code code = {pool->count, bytes.count};
    EXTEND(pool, bytes);
    if (expansions.count)
        u8_list_asm_expansion_list_map_put(&self->expansions, u8_list_clone(bytes), expansions);
    u8_list_plan_code_map_put(&self->bodies, bytes, code);
    return code;
}

// builder.rs:213-217
struct plan_code plan_builder_constant(struct plan_builder *self, const struct plan_value *v) {
    struct asm_ asm_ = asm__new();
    plan_builder_push_literal(self, &asm_, v);
    return plan_builder_code(self, asm_);
}

// builder.rs:219-249
void plan_builder_push_literal(struct plan_builder *self, struct asm_ *asm_, const struct plan_value *v) {
    switch (v->kind) {
    case PLAN_VALUE_NUMBER:
        asm__number(asm_, v->number);
        break;
    case PLAN_VALUE_BOOL:
        asm__bool(asm_, v->bool_);
        break;
    case PLAN_VALUE_STR:
        asm__str(asm_, plan_builder_str(self, v->str));
        break;
    case PLAN_VALUE_UNIT:
        asm__simple(asm_, OPCODE_UNIT);
        break;
    case PLAN_VALUE_OPTION:
        if (!v->option) {
            asm__simple(asm_, OPCODE_NONE);
            break;
        }
        plan_builder_push_literal(self, asm_, v->option);
        asm__simple(asm_, OPCODE_SOME);
        break;
    case PLAN_VALUE_LIST:
        EACH (item, v->list)
            plan_builder_push_literal(self, asm_, item);
        asm__list(asm_, v->list.count);
        break;
    case PLAN_VALUE_RECORD:
        UNREACHABLE("a record literal needs its type; use Asm::record");
    }
}

// builder.rs:252-260
struct bytes plan_builder_data(struct plan_builder *self, const struct plan_value *v) {
    struct u8_list bytes = plan_value_to_bytes(v);
    uint32_t offset = self->plan.data.count;
    EXTEND(&self->plan.data, bytes);
    return (struct bytes){offset, bytes.count};
}

// builder.rs:263-268
struct bytes plan_builder_no_data(const struct plan_builder *self) {
    return (struct bytes){self->plan.data.count, 0};
}

// builder.rs:271-283
uint32_t plan_builder_primitive(struct plan_builder *self, enum type_kind kind) {
    if (kind != TYPE_KIND_NUMBER && kind != TYPE_KIND_BOOL && kind != TYPE_KIND_STRING
        && kind != TYPE_KIND_UNIT)
        panic(TEXT("assertion failed: matches!(kind, TypeKind::Number | TypeKind::Bool | TypeKind::String | "
                   "TypeKind::Unit)"));
    struct str_id name = plan_builder_str(self, type_kind_name(kind));
    return plan_builder_push_type(self, (struct types_row){.kind = kind, .name = name});
}

// builder.rs:288-307
uint32_t plan_builder_string_enum(struct plan_builder *self, struct slice_list values) {
    uint32_t string_type = plan_builder_primitive(self, TYPE_KIND_STRING);
    struct str_id_list members = {};
    EACH (value, values)
        PUSH(&members, plan_builder_str(self, *value));
    uint32_t *found = str_id_list_u32_map_get(self->enums_by, members);
    if (found)
        return *found;
    uint32_t start = self->plan.fields.count;
    EACH (name, members)
        PUSH(&self->plan.fields, {*name, string_type});
    struct str_id name = plan_builder_str(self, TEXT("enum"));
    return plan_builder_push_type(
        self, (struct types_row){.kind = TYPE_KIND_STRING, .fields = {start, members.count}, .name = name});
}

// builder.rs:310-318
uint32_t plan_builder_option(struct plan_builder *self, uint32_t elem) {
    struct str_id name = plan_builder_str(self, TEXT("option"));
    return plan_builder_push_type(
        self, (struct types_row){.kind = TYPE_KIND_OPTION, .elem = {true, elem}, .name = name});
}

// builder.rs:326-341
uint32_t plan_builder_list_with_maximum(struct plan_builder *self, uint32_t elem, struct u32_option maximum) {
    struct str_id name = plan_builder_str(self, TEXT("list"));
    return plan_builder_push_type_with_maximum(
        self, (struct types_row){.kind = TYPE_KIND_LIST, .elem = {true, elem}, .name = name},
        maximum.some ? maximum.value : 0);
}

// builder.rs:343-345
uint32_t plan_builder_push_type(struct plan_builder *self, struct types_row row) {
    return plan_builder_push_type_with_maximum(self, row, 0);
}

// builder.rs:347-357
static uint32_t plan_builder_push_type_with_maximum(struct plan_builder *self, struct types_row row,
                                                    uint32_t maximum) {
    // Structural interning keeps equal types equal by id, which is what
    // `Record` opcodes and `conforms` compare against.
    plan_builder_index_types(self);
    uint32_t *found = type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map_get(
        self->types_by, builder_type_key(&row, maximum));
    if (found)
        return *found;
    uint32_t id = plan_append_type(&self->plan, row, maximum);
    plan_builder_index_types(self);
    return id;
}

// builder.rs:360-371
// Index the `types` rows not indexed yet, each under its structure.
static void plan_builder_index_types(struct plan_builder *self) {
    for (size_t i = self->types_indexed; i < self->plan.types.count; i++) {
        uint32_t maximum = i < self->plan.list_maxima.count ? self->plan.list_maxima.at[i].maximum : 0;
        const struct types_row *row = &self->plan.types.at[i];
        bool fresh = false;
        uint32_t *first = type_kind_u32_option_u32_u32_str_id_u32_tuple_u32_map_entry(
            &self->types_by, builder_type_key(row, maximum), &fresh);
        if (fresh)
            *first = (uint32_t)i;
        if (row->kind == TYPE_KIND_STRING && row->fields.len != 0) {
            struct str_id_list members = {};
            for (uint32_t f = row->fields.start; f < row->fields.start + row->fields.len; f++)
                PUSH(&members, plan_field(&self->plan, f)->name);
            bool enum_fresh = false;
            uint32_t *enum_first = str_id_list_u32_map_entry(&self->enums_by, members, &enum_fresh);
            if (enum_fresh)
                *enum_first = (uint32_t)i;
        }
    }
    self->types_indexed = self->plan.types.count;
}

// builder.rs:374-396
uint32_t plan_builder_font_family(struct plan_builder *self, struct slice name,
                                  struct builder_face_list faces) {
    uint32_t start = self->plan.faces.count;
    EACH (face, faces) {
        struct str_id source = plan_builder_str(self, face->source);
        PUSH(&self->plan.faces, {source, face->weight.at[0], face->weight.at[1], face->stretch.at[0],
                                 face->stretch.at[1], face->italic});
    }
    struct str_id family_name = plan_builder_str(self, name);
    PUSH(&self->plan.families, {family_name, {start, faces.count}});
    return self->plan.families.count - 1;
}

// builder.rs:399-403
uint32_t plan_builder_keyframes(struct plan_builder *self, struct slice name, struct slice css) {
    struct str_id name_id = plan_builder_str(self, name);
    struct str_id css_id = plan_builder_str(self, css);
    PUSH(&self->plan.keyframes, {name_id, css_id});
    return self->plan.keyframes.count - 1;
}

// builder.rs:407-416
void plan_builder_sound(struct plan_builder *self, struct slice src, uint32_t frames, uint32_t rate,
                        uint8_t channels, struct slice digest) {
    struct str_id src_id = plan_builder_str(self, src);
    struct str_id digest_id = plan_builder_str(self, digest);
    PUSH(&self->plan.sounds, {src_id, frames, rate, channels, digest_id});
}

// builder.rs:420-424
uint32_t plan_builder_color_profile(struct plan_builder *self, struct slice name, struct slice src,
                                    struct slice intent) {
    struct str_id name_id = plan_builder_str(self, name);
    struct str_id src_id = plan_builder_str(self, src);
    struct str_id intent_id = plan_builder_str(self, intent);
    PUSH(&self->plan.profiles, {name_id, src_id, intent_id});
    return self->plan.profiles.count - 1;
}

// builder.rs:435-471
uint32_t plan_builder_theme_token(struct plan_builder *self, struct slice name, struct slice role,
                                  struct slice value, uint8_t kind, struct slice_list slices) {
    struct str_id name_id = plan_builder_str(self, name);
    struct str_id role_id = plan_builder_str(self, role);
    // The values wait for `finish`; the empty string stands until then.
    struct str_id pending = plan_builder_str(self, TEXT(""));
    uint32_t start = self->plan.theme_slices.count;
    EACH (s, slices) {
        PUSH(&self->values, {{VALUE_AT_SLICE, .slice = self->plan.theme_slices.count}, *s});
        PUSH(&self->plan.theme_slices, {pending});
    }
    PUSH(&self->values, {{VALUE_AT_THEME, .theme = self->plan.theme.count}, value});
    PUSH(&self->plan.theme, ((struct theme_row){.name = name_id,
                                                .role = role_id,
                                                .value = pending,
                                                .kind = kind,
                                                .slices = {start, slices.count}}));
    return self->plan.theme.count - 1;
}

// builder.rs:474-477
void plan_builder_axis(struct plan_builder *self, struct slice name, struct slice_list values) {
    struct str_id name_id = plan_builder_str(self, name);
    struct str_id values_id = plan_builder_str(self, slice_join(values, TEXT("|")));
    PUSH(&self->plan.axes, {name_id, values_id});
}

// builder.rs:481-488
void plan_builder_dial(struct plan_builder *self, struct slice name, uint32_t value, double initial) {
    struct str_id name_id = plan_builder_str(self, name);
    PUSH(&self->plan.dials, {name_id, value, initial});
}
