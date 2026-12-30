// engine/core-plan/src/paint.rs
#include "shared.h"

enum : uint32_t { LENGTH_SHIFT = 48 };

typedef typeof(((struct paint_rows *)0)->parse) paint_parser;
typedef typeof(((struct metric_reader *)0)->call) paint_metric;
typedef struct u16_bool_u32_u32_tuple_bool_option_map body_reads;

enum paint_mode { PAINT_LITERALS, PAINT_CHOICES_ONLY, PAINT_OPEN };
struct paint_selection {
    enum paint_mode mode;
    uint32_t rows;
};
static const struct paint_selection loader = {PAINT_OPEN, ROOT_FONT | LINKS_GUARD_CALLS};

struct choice_choices_core_plan_paint_op_list_pair_option choice_keys_add_selected(
    uint32_t selection, struct choice_keys *self, const struct plan *p, struct bindings_row b,
    paint_parser parse, bool index_literals, uint32_t ops_start);

static bool dynamic_paint(uint32_t selection, const struct plan *p, struct bindings_row b);

static void paint_count_entry(void *context, struct table_counters *c) {
    (void)context;
    c->entries_compared += 1;
}

static bool paint_accept_value(void *context, struct plan_value value) {
    (void)context;
    (void)value;
    return true;
}

// Whether the operation at `index` paints nothing: an empty one, or one that clears the animations.
static bool paint_blank_fixed(struct paint_rows *rows, uint32_t index) {
    const struct core_plan_paint_op *op = op_slab_get(&rows->ops, index);
    return op && (op->kind == CORE_PLAN_PAINT_OP_EMPTY || op->kind == CORE_PLAN_PAINT_OP_CLEAR_ANIMS);
}

// The index of the winner for `id` when it is there, else the place where it goes to keep the list sorted.
static bool paint_winner_find(const struct u16_paint_source_pair_list *winners, uint16_t id, uint32_t *at) {
    uint32_t low = 0, high = winners->count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        if (winners->at[mid].first == id) {
            *at = mid;
            return true;
        }
        if (winners->at[mid].first < id)
            low = mid + 1;
        else
            high = mid;
    }
    *at = low;
    return false;
}

// The `apply` of the operation that names the press owner.
static void paint_press_owner_apply(struct paint_inputs *out, struct u32_x2 value, struct u32_x2 detail,
                                    struct basis basis) {
    (void)detail;
    (void)basis;
    out->press_owner = (struct u32_option){true, value.at[0]};
}

// The source of one binding, found once for each key: the closure that `or_insert_with` runs.
static struct paint_source_option paint_resolve_binding(struct paint_selection selected,
                                                        struct paint_rows *rows, const struct plan *p,
                                                        struct paint_cache *cache, struct bindings_row b) {
    struct plan_value_option literal = computed_literal_value(p, b);
    if (literal.some) {
        struct core_plan_paint_op_option op = paint_parse_literal_op(rows, p, b, &literal.value);
        if (!op.some)
            return (struct paint_source_option){};
        struct u32_option at = op_slab_push(&rows->ops, op.value);
        if (!at.some)
            return (struct paint_source_option){};
        return (struct paint_source_option){true, {PAINT_SOURCE_FIXED, .fixed = at.value}};
    }
    if (selected.mode == PAINT_LITERALS)
        return (struct paint_source_option){};
    struct choice_choices_core_plan_paint_op_list_pair_option keyed = choice_keys_add_selected(
        selected.rows, &cache->keys, p, b, rows->parse, rows->mounted, rows->ops.len);
    if (keyed.some) {
        EACH (op, keyed.value.second) {
            if (!op_slab_push(&rows->ops, *op).some)
                return (struct paint_source_option){};
        }
        uint32_t at = cache->choices.count;
        PUSH(&cache->choices, keyed.value.first);
        return (struct paint_source_option){true, {PAINT_SOURCE_CHOICE, .choice = {b.id, at}}};
    }
    if (selected.mode != PAINT_OPEN || !dynamic_paint(selected.rows, p, b))
        return (struct paint_source_option){};
    struct paint_field_option kind = paint_inline_kind(b.id);
    if (kind.some)
        return (struct paint_source_option){
            true, {PAINT_SOURCE_INLINE, .inline_ = {.bytes = b.id, .length = kind.value}}};
    return (struct paint_source_option){true, {PAINT_SOURCE_DYNAMIC, .dynamic = b.id}};
}

// The row's parser, for the forms of a guarded value.
static struct computed_declaration_option paint_parse_thunk(void *context, const struct plan *p,
                                                            struct bindings_row b,
                                                            const struct plan_value *v) {
    struct paint_rows *rows = context;
    return rows->parse(p, b, v);
}

// Whether a binding reads the root font size: one entry of the cold table of body reads.
static struct bool_option paint_cold_read(struct paint_selection selected, struct paint_rows *rows,
                                          const struct plan *p, struct bindings_row b) {
    struct plan_value_option literal = computed_literal_value(p, b);
    if (literal.some) {
        struct core_plan_paint_op_option op = paint_parse_literal_op(rows, p, b, &literal.value);
        if (!op.some)
            return (struct bool_option){};
        return (struct bool_option){true, op.value.kind == CORE_PLAN_PAINT_OP_ROOT_SCALAR};
    }
    if (selected.mode == PAINT_LITERALS)
        return (struct bool_option){};
    struct plan_value_computed_declaration_pair_list_option forms =
        computed_guarded_forms(selected.rows, p, b, paint_parse_thunk, rows);
    if (forms.some) {
        bool reads = false;
        EACH (form, forms.value) {
            struct core_plan_paint_op_option op = core_plan_paint_op_from(form->second);
            if (!op.some)
                return (struct bool_option){};
            reads = reads || op.value.kind == CORE_PLAN_PAINT_OP_ROOT_SCALAR;
        }
        return (struct bool_option){true, reads};
    }
    if (selected.mode != PAINT_OPEN || !dynamic_paint(selected.rows, p, b))
        return (struct bool_option){};
    return (struct bool_option){true, true};
}

// paint.rs:1007-1038
static bool reads_body(struct paint_selection selected, struct paint_rows *rows, const struct plan *p,
                       uint32_t id, struct u16_bool_u32_u32_tuple_bool_option_map *cold) {
    bool corner[4] = {};
    EACH (at, bindings_range_iter(plan_node(p, id).bindings)) {
        struct bindings_row b = plan_binding(p, *at);
        struct size_option index = paint_corner_index(b.id);
        if (!index.some || !paint_is_paint_style(b))
            continue;
        bool fresh = false;
        struct bool_option *reads =
            u16_bool_u32_u32_tuple_bool_option_map_entry(cold, paint_binding_key(b), &fresh);
        if (fresh)
            *reads = paint_cold_read(selected, rows, p, b);
        if (reads->some)
            corner[index.value] = reads->value;
    }
    return corner[0] || corner[1] || corner[2] || corner[3];
}

bool paint_reads_body_cold(struct paint_rows *rows, const struct plan *p, uint32_t id, body_reads *cold) {
    return reads_body(loader, rows, p, id, cold);
}

// paint.rs:1047-1142
static struct paint_inputs_option read_inputs(bool bound, struct paint_rows *rows, const struct plan *plan,
                                              uint32_t declaration, struct basis basis) {
    uint64_t tag = paint_rows_ensure(rows, plan, declaration);
    const struct paint_cache *cache = &rows->cache;
    struct paint_source_list_option entries = paint_cache_slice(cache, tag);
    if (!entries.some)
        return (struct paint_inputs_option){};
    const struct table_work_table_work *work = core_session_table_work(basis.core);
    const struct properties_properties *props = &basis.row->properties;
    table_work_table_work_count(work, paint_count_entry, nullptr);
    struct paint_inputs out = {};
    EACH (source, entries.value) {
        table_work_table_work_count(work, paint_count_entry, nullptr);
        const struct core_plan_paint_op *op = nullptr;
        if (source->kind == PAINT_SOURCE_FIXED) {
            op = op_slab_get(&rows->ops, source->fixed);
            if (!op)
                return (struct paint_inputs_option){};
        } else if (!bound) {
            UNREACHABLE("fixed paint contains only literals");
        } else if (source->kind == PAINT_SOURCE_CHOICE) {
            const struct choice_choices *choice = &cache->choices.at[source->choice.second];
            struct u32_option style = properties_properties_style_choice(props, source->choice.first);
            if (!style.some)
                continue;
            // `ops.nth(style)` on a copy of the range.
            uint64_t slot = (uint64_t)choice->ops.start + style.value;
            if (slot >= choice->ops.end)
                continue;
            op = op_slab_get(&rows->ops, (uint32_t)slot);
            if (!op)
                return (struct paint_inputs_option){};
        } else if (rows->dynamic && source->kind == PAINT_SOURCE_DYNAMIC
                   && source->dynamic == GENERATED_STYLE_ID_ROTATE) {
            struct u32_option bits = properties_properties_style_choice(props, source->dynamic);
            if (bits.some)
                out.rotation = (struct rotation_option){
                    true, {ROTATION_AXIS, .axis = {IDENTITY_ROTATION.first, bits_float(bits.value)}}};
            else
                out.rotation = (struct rotation_option){};
            continue;
#if !EXACT_CORE_PRODUCT
        } else if (source->kind == PAINT_SOURCE_DYNAMIC && source->dynamic == GENERATED_STYLE_ID_FILTER) {
            struct u32_option index = properties_properties_style_choice(props, source->dynamic);
            if (!index.some)
                continue;
            out.foreground_blur = (struct f32_option){};
            out.drop_shadows = (struct core_plan_shadows_shadow_layer_list){};
            if (!rows->filters.some)
                continue;
            op = op_slab_get(&rows->filters.value->ops, index.value);
            if (!op)
                continue;
#endif
        } else if (source->kind == PAINT_SOURCE_DYNAMIC) {
            struct u32_option index = properties_properties_style_choice(props, source->dynamic);
            if (!index.some)
                continue;
            op = op_slab_get(&rows->dynamic_ops, index.value);
            if (!op)
                continue;
        } else if (source->kind == PAINT_SOURCE_INLINE
                   && source->inline_.length.kind == PAINT_FIELD_TRANSLATE_Z) {
            struct u32_option bits = properties_properties_style_choice(props, source->inline_.bytes);
            if (bits.some)
                out.translate_z = (struct f32_option){true, bits_float(bits.value)};
            continue;
        } else if (source->kind == PAINT_SOURCE_INLINE) {
            struct u32_x2_option pair = properties_properties_style_choice_pair(props, source->inline_.bytes);
            if (pair.some) {
                struct f32_x2_option v = {true,
                                          {{bits_float(pair.value.at[0]), bits_float(pair.value.at[1])}}};
                enum paint_field_kind kind = source->inline_.length.kind;
                if (kind == PAINT_FIELD_TRANSLATE)
                    out.translate = v;
                else if (kind == PAINT_FIELD_SCALE)
                    out.scale = v;
                else
                    out.translate_percent = v;
            }
            continue;
        } else {
            UNREACHABLE("fixed paint contains only literals");
        }
        // The theme's mode picks the operation of a `moded` declaration.
        if (op->kind == CORE_PLAN_PAINT_OP_MODED) {
            uint8_t mode = basis.row->layout.some ? basis.row->layout.value.mode
                                                  : core_session_modes(basis.core)->window;
            if (mode >= op->moded.by.count)
                return (struct paint_inputs_option){};
            uint8_t index = op->moded.by.at[mode];
            if (index >= op->moded.ops.count)
                return (struct paint_inputs_option){};
            op = &op->moded.ops.at[index];
        }
        switch (op->kind) {
        case CORE_PLAN_PAINT_OP_SCALAR:
            op->scalar.apply(&out, op->scalar.value, op->scalar.detail, basis);
            break;
        case CORE_PLAN_PAINT_OP_ROOT_SCALAR:
            op->root_scalar.apply(&out, op->root_scalar.value, op->root_scalar.detail, basis);
            break;
        case CORE_PLAN_PAINT_OP_PALETTE:
            out.symbol_palette = (struct u32_x3_list_option){true, u32_x3_list_clone(op->palette)};
            break;
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
        case CORE_PLAN_PAINT_OP_DASHES:
            out.dashes = (struct slice_option){true, op->dashes};
            break;
#endif
        case CORE_PLAN_PAINT_OP_GRADIENT:
            out.gradient = SHARE(op->gradient);
            break;
        case CORE_PLAN_PAINT_OP_SHADOWS:
            op->shadows.read(&op->shadows, &out);
            break;
        case CORE_PLAN_PAINT_OP_TRANSITION:
            out.transition = &op->transition;
            break;
        case CORE_PLAN_PAINT_OP_TIMELINE:
            motion_timeline_apply(&op->timeline, &out.timeline);
            break;
        case CORE_PLAN_PAINT_OP_ANIMS:
            out.animations.at[anim_list_is_exit(&op->anims)] = anim_list_entries(&op->anims);
            break;
        case CORE_PLAN_PAINT_OP_CLEAR_ANIMS:
            out.animations.at[op->clear_anims] = (struct anim_entry_list){};
            break;
#if !EXACT_CORE_PRODUCT
        case CORE_PLAN_PAINT_OP_INVALID_FILTER:
#endif
        case CORE_PLAN_PAINT_OP_MODED:
            return (struct paint_inputs_option){};
        case CORE_PLAN_PAINT_OP_EMPTY:
            break;
        }
    }
    return (struct paint_inputs_option){true, out};
}

struct paint_inputs_option paint_read(struct paint_rows *rows, const struct plan *plan, uint32_t declaration,
                                      struct basis basis) {
    return read_inputs(true, rows, plan, declaration, basis);
}

static struct paint_inputs_option read_fixed(struct paint_rows *rows, const struct plan *plan,
                                             uint32_t declaration, struct basis basis) {
    return read_inputs(false, rows, plan, declaration, basis);
}

// A binding's table of choices and the range of it that the binding owns.
struct paint_keyed_choice {
    struct choice_keys keys;
    struct choice_choices range;
};

// paint_choices.rs:146-154
static bool paint_keyed_choice_publish(void *self, const struct plan_value *value, struct style_write write,
                                       struct core_fault *error) {
    const struct paint_keyed_choice *choice = self;
    struct u32_option index = write.field.kind == PROPERTIES_FIELD_HOST_STYLE
                                  ? choice_keys_index(&choice->keys, &choice->range, value)
                                  : (struct u32_option){};
    if (!index.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    return core_turn_set_style_choice(write.turn, write.site, write.field.host_style, index.value, error);
}

static bool paint_dynamic_choice_publish(void *self, const struct plan_value *value, struct style_write write,
                                         struct core_fault *error) {
    return dynamic_choice_publish(self, value, write, error);
}

// paint.rs:1151-1169
static struct bound_style *bind_selected(struct paint_selection selected, bool open_filters,
                                         const struct plan *p, struct bindings_row b, paint_parser parse) {
    struct choice_keys keys = {};
    struct choice_choices_core_plan_paint_op_list_pair_option added =
        choice_keys_add_selected(selected.rows, &keys, p, b, parse, true, 0);
    if (added.some) {
        struct paint_keyed_choice *choice = NEW(struct paint_keyed_choice);
        *choice = (struct paint_keyed_choice){keys, added.value.first};
        return BOX(((struct bound_style){choice, paint_keyed_choice_publish}));
    }
    if (selected.mode == PAINT_OPEN && (open_filters || !bindings_row_is_style(b, GENERATED_STYLE_ID_FILTER))
        && dynamic_paint(selected.rows, p, b)) {
        struct dynamic_choice *choice = NEW(struct dynamic_choice);
        *choice = (struct dynamic_choice){b};
        return BOX(((struct bound_style){choice, paint_dynamic_choice_publish}));
    }
    return nullptr;
}

struct bound_style *paint_bind(bool open_filters, const struct plan *p, struct bindings_row b,
                               paint_parser parse, struct computed_mounted_option) {
    return bind_selected(loader, open_filters, p, b, parse);
}

// paint.rs:1171-1182
static bool dynamic_paint(uint32_t selection, const struct plan *p, struct bindings_row b) {
    struct support_lower_option lower = support_binding(b.kind, b.id);
    bool paint =
        lower.some
        && (lower.value.kind == SUPPORT_LOWER_PAINT || lower.value.kind == SUPPORT_LOWER_PLACEHOLDER_COLOUR);
    bool styled = bindings_row_is_style(b, GENERATED_STYLE_ID_CURSOR)
                  || bindings_row_is_style(b, GENERATED_STYLE_ID_FONT_SMOOTHING) || paint;
    return styled && !code_guarded_values(selection, p, b, paint_accept_value, nullptr);
}

bool paint_dynamic_paint(const struct plan *p, struct bindings_row b) {
    return dynamic_paint(loader.rows, p, b);
}

// paint.rs:1184-1268
static uint64_t prepare_node(struct paint_selection selected, struct paint_rows *rows, const struct plan *p,
                             struct paint_cache *cache, uint32_t i) {
    struct nodes_row node = plan_node(p, i);
#if EXACT_CORE_PRODUCT && !EXACT_CORE_DYNAMIC
    // A look that is not linked is read only when the rows ask for pressed children.
    const struct looks_row *look =
        (selected.rows & PRESSED_CHILDREN) != 0 ? sites_pressed_look(p, i) : nullptr;
#else
    const struct looks_row *look = sites_pressed_look(p, i);
#endif
    struct u32_option owner = look ? plan_look_owner(p, look) : (struct u32_option){};
    bool pressed = owner.some;
    if (bindings_range_is_empty(node.bindings) && !pressed)
        return 1;
    struct bindings_row_list rows_of_node = sites_node_bindings(p, &node);
    if (pressed) {
        struct u32_list ids = bindings_range_iter(look->bindings);
        EACH (id, ids) {
            struct bindings_row_option row = sites_pressed_row(plan_binding(p, *id));
            if (row.some)
                PUSH(&rows_of_node, row.value);
        }
    }
    struct u16_paint_source_pair_list *winners = &cache->winners;
    EACH (b, rows_of_node) {
        if (!paint_is_paint_style(*b))
            continue;
        // A fixed transition list supersedes earlier choices in the declaration's policy.
        if (b->id == GENERATED_STYLE_ID_TRANSITION && code_scan_scalar(plan_code_at(p, b->expr)).some) {
            RETAIN(w, winners, w->first != b->id);
            continue;
        }
        bool fresh = false;
        struct u16_bool_u32_u32_tuple key = paint_binding_key(*b);
        struct paint_source_option *resolved =
            u16_bool_u32_u32_tuple_paint_source_option_map_entry(&cache->resolved, key, &fresh);
        if (fresh)
            *resolved = paint_resolve_binding(selected, rows, p, cache, *b);
        struct paint_source_option source = *resolved;
        if (!source.some)
            continue;
        if (source.value.kind == PAINT_SOURCE_DYNAMIC || source.value.kind == PAINT_SOURCE_INLINE) {
            struct u32_u16_pair at_node = {i, b->id};
            u32_u16_pair_bindings_row_map_put(&cache->dynamic_bindings, at_node, *b);
        }
        uint32_t at = 0;
        if (paint_winner_find(winners, b->id, &at)) {
            winners->at[at].second = source.value;
        } else {
            struct u16_paint_source_pair winner = {b->id, source.value};
            INSERT(winners, at, winner);
        }
    }
    if (pressed) {
        struct core_plan_paint_op op = {
            .kind = CORE_PLAN_PAINT_OP_SCALAR,
            .scalar = {.apply = paint_press_owner_apply, .value = {{owner.value, 0}}, .detail = {{0, 0}}}};
        struct u32_option at = op_slab_push(&rows->ops, op);
        if (at.some) {
            struct u16_paint_source_pair winner = {UINT16_MAX, {PAINT_SOURCE_FIXED, .fixed = at.value}};
            PUSH(winners, winner);
        }
    }
    RETAIN(w, winners, w->second.kind != PAINT_SOURCE_FIXED || !paint_blank_fixed(rows, w->second.fixed));
    uint32_t len = winners->count;
    if (len == 0)
        return 1;
    uint64_t start = cache->sources.count;
    EACH (w, *winners)
        PUSH(&cache->sources, w->second);
    winners->count = 0;
    return ((uint64_t)len << LENGTH_SHIFT) | start;
}

uint64_t paint_prepare_node(struct paint_rows *rows, const struct plan *p, struct paint_cache *cache,
                            uint32_t i) {
    return prepare_node(loader, rows, p, cache, i);
}

// paint.rs:1272-1309
static struct paint_rows_option prepare_selected(struct paint_selection selected,
                                                 typeof(&paint_prepare_node) node,
                                                 typeof(&paint_reads_body_cold) cold, const struct plan *p,
                                                 paint_parser parse, paint_metric metric,
                                                 struct metrics_column_option column) {
    bool has_paint = false, scoped = false, has_corner = false;
    EACH (b, p->bindings) {
        if (!paint_is_paint_style(*b))
            continue;
        has_paint = true;
        scoped |= b->id == GENERATED_STYLE_ID_COLOR_SCHEME || b->id == GENERATED_STYLE_ID_ACCENT_COLOR;
        has_corner = has_corner || paint_may_read_body(p, *b);
    }
    if (!has_paint)
        return (struct paint_rows_option){};
    struct paint_rows rows = {
        .link_body = has_corner && (selected.rows & ROOT_FONT) ? paint_rows_link_body_paint : nullptr,
        .parse = parse,
        .scoped = scoped,
        .has_corner = has_corner,
        .mounted = selected.mode != PAINT_LITERALS && p->regions.count > 0,
        .dynamic = selected.mode == PAINT_OPEN,
        .prepare_node = node,
        .reads_body_cold = cold,
        .read = selected.mode == PAINT_LITERALS ? read_fixed : paint_read,
    };
    if (metric && column.some)
        rows.metric = (struct metric_reader_metrics_column_pair_option){true, {{metric}, column.value}};
    return (struct paint_rows_option){true, rows};
}

struct paint_rows_option paint_prepare(const struct plan *p, paint_parser parse, paint_metric metric,
                                       struct metrics_column_option column) {
    return prepare_selected(loader, paint_prepare_node, paint_reads_body_cold, p, parse, metric, column);
}

// paint.rs:893-929. The unit and row callbacks carry no context. Specialize the callbacks for
// the bits they read so two products with different selections can run in the same process.
#define PAINT_NODES(name, mode, mask)                                                                        \
    static uint64_t name##_node(struct paint_rows *rows, const struct plan *p, struct paint_cache *cache,    \
                                uint32_t i) {                                                                \
        return prepare_node((struct paint_selection){mode, mask}, rows, p, cache, i);                        \
    }                                                                                                        \
    static bool name##_cold(struct paint_rows *rows, const struct plan *p, uint32_t id, body_reads *cold) {  \
        return reads_body((struct paint_selection){mode, mask}, rows, p, id, cold);                          \
    }                                                                                                        \
    static struct paint_rows_option name(const struct plan *p, paint_parser parse, paint_metric metric,      \
                                         struct metrics_column_option column) {                              \
        return prepare_selected((struct paint_selection){mode, mask}, name##_node, name##_cold, p, parse,    \
                                metric, column);                                                             \
    }                                                                                                        \
    static struct paint_rows_option name##_root(const struct plan *p, paint_parser parse,                    \
                                                paint_metric metric, struct metrics_column_option column) {  \
        return prepare_selected((struct paint_selection){mode, (mask) | ROOT_FONT}, name##_node,             \
                                name##_cold, p, parse, metric, column);                                      \
    }

#if EXACT_CORE_PRODUCT && !EXACT_CORE_DYNAMIC
#define PAINT_LINK(name, mode, mask)                                                                         \
    PAINT_NODES(name, mode, mask)                                                                            \
    PAINT_NODES(name##_pressed, mode, (mask) | PRESSED_CHILDREN)
#define PAINT_PREPARE(name, rows)                                                                            \
    ((rows) & PRESSED_CHILDREN ? ((rows) & ROOT_FONT ? name##_pressed_root : name##_pressed)                 \
                               : ((rows) & ROOT_FONT ? name##_root : name))
#else
// The loader always walks pressed bindings.
#define PAINT_LINK(name, mode, mask) PAINT_NODES(name, mode, mask)
#define PAINT_PREPARE(name, rows) ((rows) & ROOT_FONT ? name##_root : name)
#endif

#define PAINT_CHOICES(name, mode, mask)                                                                      \
    PAINT_LINK(name, mode, mask)                                                                             \
    static struct bound_style *name##_bind(const struct plan *p, struct bindings_row b, paint_parser parse,  \
                                           struct computed_mounted_option) {                                 \
        return bind_selected((struct paint_selection){mode, mask}, true, p, b, parse);                       \
    }

PAINT_LINK(fixed, PAINT_LITERALS, 0)
PAINT_CHOICES(bound, PAINT_CHOICES_ONLY, 0)
PAINT_CHOICES(bound_scheme, PAINT_CHOICES_ONLY, OPTIONAL_SCHEME)
PAINT_CHOICES(bound_guard, PAINT_CHOICES_ONLY, LINKS_GUARD_CALLS)
PAINT_CHOICES(bound_both, PAINT_CHOICES_ONLY, LINKS_GUARD_CALLS | OPTIONAL_SCHEME)
PAINT_CHOICES(dynamic, PAINT_OPEN, 0)
PAINT_CHOICES(dynamic_scheme, PAINT_OPEN, OPTIONAL_SCHEME)
PAINT_CHOICES(dynamic_guard, PAINT_OPEN, LINKS_GUARD_CALLS)
PAINT_CHOICES(dynamic_both, PAINT_OPEN, LINKS_GUARD_CALLS | OPTIONAL_SCHEME)

const struct paint_unit FIXED = {.prepare = fixed};
const struct paint_unit PAINT_BOUND = {.prepare = bound, .bind = bound_bind};

struct paint_unit paint_fixed_with(uint32_t rows) {
    return (struct paint_unit){.prepare = PAINT_PREPARE(fixed, rows)};
}

#define PAINT_UNIT(name, rows)                                                                               \
    ((struct paint_unit){.prepare = PAINT_PREPARE(name, rows), .bind = name##_bind})
#define PAINT_SELECT(name, rows)                                                                             \
    ((rows) & LINKS_GUARD_CALLS                                                                              \
         ? ((rows) & OPTIONAL_SCHEME ? PAINT_UNIT(name##_both, rows) : PAINT_UNIT(name##_guard, rows))       \
         : ((rows) & OPTIONAL_SCHEME ? PAINT_UNIT(name##_scheme, rows) : PAINT_UNIT(name, rows)))

struct paint_unit paint_bound_with(uint32_t rows) {
    return PAINT_SELECT(bound, rows);
}

struct paint_unit paint_dynamic_bound_with(uint32_t rows) {
    if ((rows & (ROOT_FONT | LINKS_GUARD_CALLS | OPTIONAL_SCHEME | PRESSED_CHILDREN)) == loader.rows)
        return (struct paint_unit){.prepare = paint_prepare, .bind = paint_bind_open};
    return PAINT_SELECT(dynamic, rows);
}

// paint.rs:933-939. Preflight accepts a filter only when its operands form a closed table.
#define CLOSED_BIND(name, mask)                                                                              \
    static struct bound_style *name(const struct plan *p, struct bindings_row b, paint_parser parse,         \
                                    struct computed_mounted_option) {                                        \
        return bind_selected((struct paint_selection){PAINT_OPEN, mask}, false, p, b, parse);                \
    }

CLOSED_BIND(closed_plain, 0)
CLOSED_BIND(closed_scheme, OPTIONAL_SCHEME)
CLOSED_BIND(closed_both, LINKS_GUARD_CALLS | OPTIONAL_SCHEME)

struct paint_unit paint_loader_with(uint32_t rows, bool preview) {
    struct paint_unit unit = paint_dynamic_bound_with(rows);
    if (!preview) {
        if (rows & LINKS_GUARD_CALLS)
            unit.bind = rows & OPTIONAL_SCHEME ? closed_both : paint_bind_closed;
        else
            unit.bind = rows & OPTIONAL_SCHEME ? closed_scheme : closed_plain;
    }
    return paint_unit_filter_checks(unit);
}

#undef CLOSED_BIND
#undef PAINT_SELECT
#undef PAINT_UNIT
#undef PAINT_CHOICES
#undef PAINT_PREPARE
#undef PAINT_LINK
#undef PAINT_NODES

// The text of the repeated row's key 0, when it is text.
static struct slice_option paint_row_path(const struct core_session *core, struct slot_id id) {
    const struct keyed_row *row = core_session_repeated_row(core, id);
    if (!row)
        return (struct slice_option){};
    const struct keyed_scalar *key = keyed_row_key(row, 0);
    if (!key || key->kind != KEYED_SCALAR_UTF8)
        return (struct slice_option){};
    return (struct slice_option){true, key->utf8};
}

// paint.rs:1321-1323
const struct core_session *core_plan_paint_reader_deref(const struct core_plan_paint_reader *self) {
    return self->core;
}

// paint.rs:1326-1339
struct slice_option paint_loop_key(const struct core_session *core, struct slot_id id) {
    struct slice_option path = paint_row_path(core, id);
    if (!path.some)
        return (struct slice_option){};
    struct slice_option found = {};
    EACH (identity, template_occurrences(path.value)) {
        struct slice tag, typed;
        if (!slice_split_once(*identity, TEXT(":"), &tag, &typed))
            continue;
        if (slice_in(tag, "s", "n", "b")) {
            found = (struct slice_option){true, typed};
        } else if (slice_starts(tag, TEXT("d"))) {
            // A repeated key is numbered: `d1:s:Harbor`.
            struct slice key;
            if (slice_split_once(typed, TEXT(":"), nullptr, &key))
                found = (struct slice_option){true, key};
        }
    }
    return found;
}

// paint.rs:1346-1348
struct u32_option core_plan_paint_reader_list_generation(const struct core_plan_paint_reader *self,
                                                         struct slot_id id) {
    if (!self->windows.some)
        return (struct u32_option){};
    return window_reader_generation(self->windows.value, self->core, id);
}

// paint.rs:1350-1352
struct scroll_placement_request_option core_plan_paint_reader_list_request(
    const struct core_plan_paint_reader *self, struct slot_id id) {
    if (!self->windows.some)
        return (struct scroll_placement_request_option){};
    return window_reader_request(self->windows.value, id);
}

// paint.rs:1354-1356
bool core_plan_paint_reader_list_counts(const struct core_plan_paint_reader *self, struct slot_id id) {
    return self->windows.some && window_reader_counts(self->windows.value, id);
}

// paint.rs:1357-1364
bool core_plan_paint_reader_section_reorder(const struct core_plan_paint_reader *self, uint32_t declaration) {
    struct nodes_row node = plan_node(self->plan, declaration);
    return sites_handles(self->plan, &node, EVENT_KIND_REORDERDROP)
           && !lists_enabled(self->plan, declaration);
}

// paint.rs:1367-1369
bool core_plan_paint_reader_tile_reorder(const struct core_plan_paint_reader *self, uint32_t declaration) {
    return TILE_REORDER && lists_is_tile_grid(self->plan, declaration);
}

// paint.rs:1372-1379
struct slice_option core_plan_paint_reader_row_string_key(const struct core_plan_paint_reader *self,
                                                          struct slot_id id) {
    struct slice_option path = paint_row_path(self->core, id);
    if (!path.some)
        return (struct slice_option){};
    struct slice_list identities = template_occurrences(path.value);
    if (!identities.count)
        return (struct slice_option){};
    struct slice rest;
    if (!slice_strip_prefix(identities.at[identities.count - 1], TEXT("s:"), &rest))
        return (struct slice_option){};
    return (struct slice_option){true, rest};
}

// paint.rs:1395-1397
struct u32_option core_plan_paint_reader_list_total_count(const struct core_plan_paint_reader *self,
                                                          struct slot_id id) {
    if (!self->windows.some)
        return (struct u32_option){};
    return window_reader_total_count(self->windows.value, id);
}

// paint.rs:1398-1418
struct paint_inputs_option core_plan_paint_reader_paint(const struct core_plan_paint_reader *self,
                                                        uint32_t declaration, const struct text_node *row,
                                                        struct f32_x2 size) {
    if (!self->paint)
        return (struct paint_inputs_option){};
    struct basis basis = {self->core, size, row};
#if EXACT_POSITIONS
    struct paint_inputs_option input = self->paint->read(self->paint, self->plan, declaration, basis);
    struct f32_x2_option offset = core_session_position(self->core, row->id);
    if (offset.some) {
        if (!input.some)
            return (struct paint_inputs_option){};
        input.value.translate = offset;
        return input;
    }
    return input;
#else
    return self->paint->read(self->paint, self->plan, declaration, basis);
#endif
}
