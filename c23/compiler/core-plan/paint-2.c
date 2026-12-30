// engine/core-plan/src/paint.rs
#include "shared.h"

enum : uint32_t { LENGTH_SHIFT = 48 };
enum : uint64_t { START_MASK = 281474976710655ull };

// The paint of a declaration with a scalar operation.
static struct core_plan_paint_op_option paint_op_from_paint(struct paint_op op) {
    // The detail of the field: its index, or the vector metric.
    struct u32_x2 detail = {};
    switch (op.field.kind) {
    case PAINT_FIELD_VECTOR_METRIC:
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
        if (op.field.vector_metric >= 10)
            return (struct core_plan_paint_op_option){};
        detail.at[0] = op.field.vector_metric;
        break;
#else
        return (struct core_plan_paint_op_option){};
#endif
    case PAINT_FIELD_BORDER:
        if (op.field.border >= 4)
            return (struct core_plan_paint_op_option){};
        detail.at[0] = op.field.border;
        break;
    case PAINT_FIELD_CORNER:
        if (op.field.corner >= 4)
            return (struct core_plan_paint_op_option){};
        detail.at[0] = op.field.corner;
        break;
    case PAINT_FIELD_SYMBOL_PALETTE:
    case PAINT_FIELD_SHADOWS:
    case PAINT_FIELD_GRADIENT:
    case PAINT_FIELD_ANIMATION:
    case PAINT_FIELD_EXIT_ANIMATION:
        return (struct core_plan_paint_op_option){};
    default:
        break;
    }
    struct u32_x2 value = {};
    switch (op.value.kind) {
    case PAINT_VALUE_NONE:
    case PAINT_VALUE_CURRENT:
        break;
    case PAINT_VALUE_PAIR:
        value = op.value.pair;
        break;
    case PAINT_VALUE_ACCENT:
        value = op.value.accent;
        break;
    case PAINT_VALUE_ROTATION:
        value = (struct u32_x2){{op.value.rotation.first.at[0], op.value.rotation.first.at[1]}};
        detail = (struct u32_x2){{op.value.rotation.first.at[2], op.value.rotation.second}};
        break;
    case PAINT_VALUE_ORIGIN:
        value = op.value.origin.first;
        detail.at[0] = op.value.origin.second;
        break;
    case PAINT_VALUE_ROLE:
    case PAINT_VALUE_ACCENT_ROLE:
        detail.at[0] += op.field.kind == PAINT_FIELD_BORDER;
        value.at[0] = op.value.kind == PAINT_VALUE_ROLE ? op.value.role : op.value.accent_role;
        break;
    case PAINT_VALUE_INDEX:
        value.at[0] = op.value.index.some ? (uint32_t)op.value.index.value : 0;
        value.at[1] = op.value.index.some;
        break;
    case PAINT_VALUE_OPACITY:
        value.at[0] = op.value.opacity;
        break;
    case PAINT_VALUE_FIT:
        value.at[0] = op.value.fit;
        break;
    case PAINT_VALUE_EM:
        value.at[0] = op.value.em;
        break;
    case PAINT_VALUE_REM:
        value.at[0] = op.value.rem;
        break;
    case PAINT_VALUE_POINTS:
        value.at[0] = op.value.points;
        break;
    case PAINT_VALUE_PERCENT:
        value.at[0] = op.value.percent;
        break;
    case PAINT_VALUE_CONCENTRIC:
        value.at[0] = op.value.concentric;
        break;
    default:
        break;
    }
    struct paint_scalar scalar = {op.apply, value, detail};
    struct core_plan_paint_op out = {};
    if (op.value.kind == PAINT_VALUE_REM) {
        out.kind = CORE_PLAN_PAINT_OP_ROOT_SCALAR;
        out.root_scalar = scalar;
    } else {
        out.kind = CORE_PLAN_PAINT_OP_SCALAR;
        out.scalar = scalar;
    }
    return (struct core_plan_paint_op_option){true, out};
}

// The placeholder colour of a text field: `out.placeholder = Some(pair)`.
static void paint_placeholder_apply(struct paint_inputs *out, struct u32_x2 pair, struct u32_x2,
                                    struct basis) {
    out->placeholder = (struct u32_x2_option){true, pair};
}

// A moded declaration: the operation of each mode, each distinct one once. Any mode without an
// operation makes the whole declaration without one.
static struct core_plan_paint_op_option paint_op_from_moded(struct moded *moded) {
    struct core_plan_paint_op out = {.kind = CORE_PLAN_PAINT_OP_MODED};
    out.moded.by = moded->by;
    if (moded->dials.count)
        out.moded.dialed = BOX(moded_clone(moded));
    EACH (value, moded->values) {
        struct core_plan_paint_op_option op = core_plan_paint_op_from(*value);
        if (!op.some)
            return (struct core_plan_paint_op_option){};
        PUSH(&out.moded.ops, op.value);
    }
    return (struct core_plan_paint_op_option){true, out};
}

// paint.rs:653-736
struct core_plan_paint_op_option core_plan_paint_op_from(struct computed_declaration declaration) {
    struct core_plan_paint_op out = {};
    switch (declaration.kind) {
    case COMPUTED_DECLARATION_PAINT:
        return paint_op_from_paint(declaration.paint);
    case COMPUTED_DECLARATION_PALETTE:
        out.kind = CORE_PLAN_PAINT_OP_PALETTE;
        out.palette = declaration.palette;
        break;
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
    case COMPUTED_DECLARATION_DASHES:
        out.kind = CORE_PLAN_PAINT_OP_DASHES;
        out.dashes = declaration.dashes;
        break;
#endif
    case COMPUTED_DECLARATION_GRADIENT:
        out.kind = CORE_PLAN_PAINT_OP_GRADIENT;
        out.gradient = declaration.gradient;
        break;
    case COMPUTED_DECLARATION_SHADOWS:
        out.kind = CORE_PLAN_PAINT_OP_SHADOWS;
        out.shadows = declaration.shadows;
        break;
    case COMPUTED_DECLARATION_TRANSITION:
        out.kind = CORE_PLAN_PAINT_OP_TRANSITION;
        out.transition = declaration.transition;
        break;
    case COMPUTED_DECLARATION_TIMELINE:
        out.kind = CORE_PLAN_PAINT_OP_TIMELINE;
        out.timeline = declaration.timeline;
        break;
    case COMPUTED_DECLARATION_KEYFRAME_ANIMS:
        out.kind = CORE_PLAN_PAINT_OP_ANIMS;
        out.anims = declaration.keyframe_anims;
        break;
    case COMPUTED_DECLARATION_EMPTY_ANIM:
        out.kind = CORE_PLAN_PAINT_OP_CLEAR_ANIMS;
        out.clear_anims = declaration.empty_anim;
        break;
    case COMPUTED_DECLARATION_EMPTY_SHADOW:
    case COMPUTED_DECLARATION_CLEAR:
        out.kind = CORE_PLAN_PAINT_OP_EMPTY;
        break;
    case COMPUTED_DECLARATION_MODED:
        return paint_op_from_moded(declaration.moded);
    case COMPUTED_DECLARATION_PLACEHOLDER_COLOUR:
        out.kind = CORE_PLAN_PAINT_OP_SCALAR;
        out.scalar = (struct paint_scalar){paint_placeholder_apply, declaration.placeholder_colour, {}};
        break;
    default:
        return (struct core_plan_paint_op_option){};
    }
    return (struct core_plan_paint_op_option){true, out};
}

// paint.rs:759-763
struct size_size_pair op_slab_loc(uint32_t index) {
    uint64_t pos = (uint64_t)index + 8;
    size_t chunk = (size_t)(63 - __builtin_clzll(pos)) - 3;
    return (struct size_size_pair){chunk, (size_t)(pos - ((uint64_t)8 << chunk))};
}

// paint.rs:766-777
struct u32_option op_slab_push(struct op_slab *self, struct core_plan_paint_op op) {
    uint32_t index = self->len;
    filled_hold(&self->dials, index, &op);
    struct size_size_pair at = op_slab_loc(index);
    if (!self->chunks.some)
        self->chunks = (struct core_plan_paint_op_option_list_option_x30_box_option){
            true, NEW(struct core_plan_paint_op_option_list_option_x30)};
    struct core_plan_paint_op_option_list_option *chunk = &self->chunks.value->at[at.first];
    if (!chunk->some) {
        struct core_plan_paint_op_option_list slots = {};
        for (size_t i = 0; i < ((size_t)8 << at.first); i++)
            PUSH(&slots, (struct core_plan_paint_op_option){});
        *chunk = (struct core_plan_paint_op_option_list_option){true, slots};
    }
    struct core_plan_paint_op_option *cell = &chunk->value.at[at.second];
    if (cell->some)
        return (struct u32_option){};
    *cell = (struct core_plan_paint_op_option){true, op};
    if (index == UINT32_MAX)
        return (struct u32_option){};
    self->len = index + 1;
    return (struct u32_option){true, index};
}

// paint.rs:780-783
const struct core_plan_paint_op *op_slab_get(struct op_slab *self, uint32_t index) {
    if (!self->chunks.some)
        return nullptr;
    struct size_size_pair at = op_slab_loc(index);
    const struct core_plan_paint_op_option_list_option *chunk = &self->chunks.value->at[at.first];
    if (!chunk->some)
        return nullptr;
    const struct core_plan_paint_op_option *cell = &chunk->value.at[at.second];
    return cell->some ? &cell->value : nullptr;
}

// paint.rs:789-791
struct u16_bool_u32_u32_tuple paint_binding_key(struct bindings_row b) {
    return (struct u16_bool_u32_u32_tuple){b.id, b.written, b.expr.offset, b.expr.len};
}

// paint.rs:808-813
uint64_t paint_cache_tag(const struct paint_cache *self, uint32_t id) {
    size_t page = id / PAINT_PAGE_SIZE;
    if (page >= self->pages.count || !self->pages.at[page])
        return 0;
    return self->pages.at[page]->at[id % PAINT_PAGE_SIZE];
}

// paint.rs:815-820
struct paint_source_list_option paint_cache_slice(const struct paint_cache *self, uint64_t tag) {
    if (tag < 2)
        return (struct paint_source_list_option){};
    uint64_t start = tag & START_MASK;
    uint64_t end = start + (tag >> LENGTH_SHIFT);
    return (struct paint_source_list_option){true, SUBLIST(self->sources, start, end)};
}

// paint.rs:822-827
const struct choice_choices *paint_cache_choice_for(const struct paint_cache *self, uint64_t tag,
                                                    uint16_t ordinal) {
    struct paint_source_list_option sources = paint_cache_slice(self, tag);
    if (!sources.some)
        return nullptr;
    EACH (source, sources.value) {
        if (source->kind != PAINT_SOURCE_CHOICE || source->choice.first != ordinal)
            continue;
        if (source->choice.second < self->choices.count)
            return &self->choices.at[source->choice.second];
    }
    return nullptr;
}

// paint.rs:872-875
bool paint_filter_calls(const struct plan *p, struct bindings_row b) {
    struct bytecode_instruction_bytecode_decode_error_result_list steps =
        bytecode_input_instructions(p, plan_code_at(p, b.expr));
    EACH (step, steps) {
        if (step->ok && step->value.op == OPCODE_CALL)
            return true;
    }
    return false;
}

// The bind of a unit with its open-filters flag set or cleared: a unit's bind takes no flag.
struct bound_style *paint_bind_open(const struct plan *p, struct bindings_row b,
                                    struct computed_declaration_option (*parse)(const struct plan *,
                                                                                struct bindings_row,
                                                                                const struct plan_value *),
                                    struct computed_mounted_option mounted) {
    return paint_bind(true, p, b, parse, mounted);
}

struct bound_style *paint_bind_closed(const struct plan *p, struct bindings_row b,
                                      struct computed_declaration_option (*parse)(const struct plan *,
                                                                                  struct bindings_row,
                                                                                  const struct plan_value *),
                                      struct computed_mounted_option mounted) {
    return paint_bind(false, p, b, parse, mounted);
}

// paint.rs:941-951
struct size_option paint_corner_index(uint16_t ordinal) {
    static const uint16_t CORNERS[4] = {
        GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT,
        GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT,
        GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT,
        GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT,
    };
    for (size_t i = 0; i < 4; i++) {
        if (CORNERS[i] == ordinal)
            return (struct size_option){true, i};
    }
    return (struct size_option){};
}

// Whether a text holds `rem` in any case, as ASCII.
static bool paint_has_rem(struct slice text) {
    static const char REM[] = "rem";
    for (uint32_t i = 0; i + 3 <= text.length; i++) {
        bool same = true;
        for (uint32_t k = 0; k < 3; k++) {
            unsigned char c = (unsigned char)text.at[i + k];
            if (c >= 'A' && c <= 'Z')
                c += 'a' - 'A';
            same = same && c == (unsigned char)REM[k];
        }
        if (same)
            return true;
    }
    return false;
}

// paint.rs:953-968
bool paint_may_read_body(const struct plan *p, struct bindings_row b) {
    if (!paint_corner_index(b.id).some)
        return false;
    struct code_value_option scalar = code_scan_scalar(plan_code_at(p, b.expr));
    if (!scalar.some)
        return true;
    if (scalar.value.kind != CODE_VALUE_STR)
        return false;
    struct slice text = plan_str(p, scalar.value.str);
    struct slice_option token = theme_any_token(p, text);
    return paint_has_rem(token.some ? token.value : text);
}

// The parse of a literal value: the metric reader first, then the row's parser.
struct paint_literal_parse {
    struct paint_rows *rows;
    const struct plan *p;
    struct bindings_row b;
};

static struct computed_declaration_option paint_literal_parse_value(void *context,
                                                                    const struct plan_value *value) {
    struct paint_literal_parse *c = context;
    if (c->rows->metric.some) {
        struct metric_reader_metrics_column_pair metric = c->rows->metric.value;
        struct computed_declaration_option found = metric.first.call(c->p, c->b, value, metric.second);
        if (found.some)
            return found;
    }
    return c->rows->parse(c->p, c->b, value);
}

// paint.rs:970-980
struct core_plan_paint_op_option paint_parse_literal_op(struct paint_rows *rows, const struct plan *p,
                                                        struct bindings_row b, const struct plan_value *v) {
    const struct theme_row *token = paint_literal_token(p, v);
    if (token && rows->accent.some && str_id_equal(rows->accent.value, token->name))
        token = nullptr;
    struct paint_literal_parse context = {rows, p, b};
    struct computed_declaration_option declaration =
        paint_literal_declaration(p, v, token, paint_literal_parse_value, &context);
    if (!declaration.some)
        return (struct core_plan_paint_op_option){};
    return core_plan_paint_op_from(declaration.value);
}

// paint.rs:983-991
const struct theme_row *paint_literal_token(const struct plan *p, const struct plan_value *v) {
    const struct theme_row *token = nullptr;
    if (v->kind == PLAN_VALUE_STR)
        token = theme_entry(p, v->str);
    if (token && token->kind == 2)
        token = nullptr;
    if (token && modes_follows(p, token))
        token = nullptr;
    return token;
}

// paint.rs:994-1005
struct computed_declaration_option paint_literal_declaration(
    const struct plan *p, const struct plan_value *v, const struct theme_row *token,
    struct computed_declaration_option (*parse)(void *context, const struct plan_value *), void *context) {
    // A replacement plan can give a token a different linked hex value.
    // Only fall back to the name when the product has no alias for its CSS.
    struct plan_value resolved = {};
    const struct plan_value *value = v;
    if (token) {
        resolved = plan_value_str(plan_str(p, token->value));
        value = &resolved;
    }
    struct computed_declaration_option found = parse(context, value);
    if (found.some)
        return found;
    if (token && token->kind == 0)
        return parse(context, v);
    return (struct computed_declaration_option){};
}

// paint.rs:1040-1045
// Admission rejects a plan declaring any unread row outside its product mask. On admitted plans
// testing the whole unread table here skips exactly the selected rows.
bool paint_is_paint_style(struct bindings_row b) {
    if (b.kind != BINDING_KIND_STYLE || support_unread_style(LINKS_UNREAD_ROWS, b.id))
        return false;
    struct support_lower_option lower = support_binding(b.kind, b.id);
    return !(lower.some && lower.value.kind == SUPPORT_LOWER_STYLE);
}
