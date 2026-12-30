#include "plan.h"

enum codec : uint8_t {
    CODEC_END,
    CODEC_U8,
    CODEC_U16,
    CODEC_U32,
    CODEC_I32,
    CODEC_F64,
    CODEC_BOOL,
    CODEC_STR,
    CODEC_CODE,
    CODEC_BYTES,
    CODEC_ENUM,
    CODEC_INDEX,
    CODEC_OPTION,
    CODEC_RANGE
};
// `target` is a table, or the number of members of an enumeration.
struct field_layout {
    const char *name;
    enum codec codec;
    uint8_t offset, target;
};
struct table_layout {
    const char *name;
    uint64_t digest; // of an optional table
    uint16_t first_field;
    uint8_t field_count, width;
    bool optional;
};
struct operand_layout {
    enum codec codec;
    uint8_t target;
};
#define PLAN_LAYOUTS
#include "plan-tables.h"

static const uint8_t codec_width[] = {
    [CODEC_U8] = 1,    [CODEC_U16] = 2,    [CODEC_U32] = 4,  [CODEC_I32] = 4,   [CODEC_F64] = 8,
    [CODEC_BOOL] = 1,  [CODEC_STR] = 4,    [CODEC_CODE] = 8, [CODEC_BYTES] = 8, [CODEC_ENUM] = 1,
    [CODEC_INDEX] = 4, [CODEC_OPTION] = 4, [CODEC_RANGE] = 8};

enum : uint32_t { MAX_SITE_DEPTH = 256, MAX_COMPONENT_DEPTH = 16 };

struct opening {
    struct plan *plan;
    const uint8_t *at, *end;
    struct builder *reason;
};

static bool refuse(struct opening *o, const char *what, const char *table, uint32_t row) {
    put_text(o->reason, what);
    if (table) {
        put_text(o->reason, " in ");
        put_text(o->reason, table);
        put_byte(o->reason, ' ');
        put_unsigned(o->reason, row);
    }
    return false;
}

static bool take(struct opening *o, uint32_t size, const uint8_t **out) {
    if ((size_t)(o->end - o->at) < size) return refuse(o, "truncated", nullptr, 0);
    *out = o->at;
    o->at += size;
    return true;
}
static bool take_byte(struct opening *o, uint8_t *n) {
    const uint8_t *p;
    if (!take(o, 1, &p)) return false;
    *n = *p;
    return true;
}
static bool take_u32(struct opening *o, uint32_t *n) {
    const uint8_t *p;
    if (!take(o, 4, &p)) return false;
    *n = read_u32(p);
    return true;
}
static bool take_u64(struct opening *o, uint64_t *n) {
    const uint8_t *p;
    if (!take(o, 8, &p)) return false;
    memcpy(n, p, 8);
    return true;
}
static bool take_string(struct opening *o, struct slice *s) {
    const uint8_t *p;
    if (!take_u32(o, &s->length) || !take(o, s->length, &p)) return false;
    s->at = (const char *)p;
    return valid_utf8(s->at, s->length) || refuse(o, "a string is not UTF-8", nullptr, 0);
}

// The parts that a header leaves out are absent, never empty.
static bool take_optional_row(struct opening *o, bool present, uint32_t *row) {
    *row = NONE;
    return !present || (take_u32(o, row) && (*row != NONE || refuse(o, "a noncanonical header", nullptr, 0)));
}
static bool take_optional_string(struct opening *o, bool present, struct slice *s) {
    *s = (struct slice){"", 0};
    return !present || (take_string(o, s) && (s->length || refuse(o, "a noncanonical header", nullptr, 0)));
}

static bool open_header(struct opening *o, uint64_t declared[2]) {
    struct plan *p = o->plan;
    const uint8_t *magic;
    uint32_t version;
    uint64_t format, kernel;
    if (!take(o, 4, &magic)) return false;
    if (memcmp(magic, "EXPL", 4)) return refuse(o, "not a plan", nullptr, 0);
    if (!take_u32(o, &version)) return false;
    if (version != FORMAT_VERSION) return refuse(o, "an unknown format version", nullptr, 0);
    if (!take_u64(o, &format) || !take_u64(o, &kernel)) return false;
    if (format != FORMAT_DIGEST) return refuse(o, "a plan for another format", nullptr, 0);
    if (!take_string(o, &p->app_id)) return false;
    uint8_t mask;
    if (!take_byte(o, &mask) || !take_optional_row(o, mask & 1, &p->router)
        || !take_optional_row(o, mask & 2, &p->locale) || !take_optional_row(o, mask & 4, &p->format)
        || !take_optional_string(o, mask & 8, &p->snapshot_entry)
        || !take_optional_string(o, mask & 16, &p->surface)
        || !take_optional_row(o, mask & 32, &p->snapshot_refresh))
        return false;
    if (mask & 0x40) {
        uint64_t masks[2];
        uint8_t count, last = 0;
        if (!take_u64(o, &masks[0]) || !take_u64(o, &masks[1]) || !take_byte(o, &count)) return false;
        for (uint8_t i = 0; i < count; ++i) {
            uint8_t table;
            uint64_t digest;
            if (!take_byte(o, &table) || !take_u64(o, &digest)) return false;
            if (table >= TABLE_COUNT || !table_layouts[table].optional || (i && table <= last))
                return refuse(o, "an unknown optional table", nullptr, 0);
            if (digest != table_layouts[table].digest)
                return refuse(o, "another definition of a table", table_layouts[table].name, 0);
            declared[table / 64] |= 1ull << table % 64;
            last = table;
        }
        if (!count || masks[0] != declared[0] || masks[1] != declared[1])
            return refuse(o, "a noncanonical header", nullptr, 0);
    }
    if (mask & 0x80) {
        uint64_t compiler;
        if (!take_u64(o, &compiler)) return false;
        if (!compiler) return refuse(o, "a noncanonical header", nullptr, 0);
    }
    return true;
}

static bool open_pools(struct opening *o) {
    struct plan *p = o->plan;
    uint8_t mask;
    if (!take_byte(o, &mask)) return false;
    if (mask & ~7) return refuse(o, "an unknown pool", nullptr, 0);
    if (mask & 1) {
        if (!take_u32(o, &p->string_count)) return false;
        // Each string takes at least its length.
        if (!p->string_count || p->string_count > (size_t)(o->end - o->at) / 4)
            return refuse(o, "truncated", nullptr, 0);
        p->strings = heap_allocate(p->string_count * sizeof *p->strings);
        for (uint32_t i = 0; i < p->string_count; ++i)
            if (!take_string(o, &p->strings[i])) return false;
    }
    if (mask & 2) {
        if (!take_u32(o, &p->code_size) || !take(o, p->code_size, &p->code)) return false;
        if (!p->code_size) return refuse(o, "an empty pool", nullptr, 0);
    }
    if (mask & 4) {
        if (!take_u32(o, &p->data_size) || !take(o, p->data_size, &p->data)) return false;
        if (!p->data_size) return refuse(o, "an empty pool", nullptr, 0);
    }
    return true;
}

static bool open_rows(struct opening *o, const uint64_t declared[2]) {
    struct plan *p = o->plan;
    uint8_t count;
    const uint8_t *directory;
    uint64_t present[2] = {};
    if (!take_byte(o, &count) || !take(o, count * 4u, &directory)) return false;
    for (uint32_t i = 0, last = 0; i < count; ++i) {
        uint32_t entry = read_u32(directory + 4 * i), table = entry >> 24, rows = entry & 0xffffff;
        if (table >= TABLE_COUNT || (i && table <= last) || !rows)
            return refuse(o, "a noncanonical directory", nullptr, 0);
        const struct table_layout *t = &table_layouts[table];
        if (!t->width && rows != 1) return refuse(o, "a noncanonical directory", nullptr, 0);
        if (t->optional) present[table / 64] |= 1ull << table % 64;
        if ((uint64_t)rows * t->width > (size_t)(o->end - o->at)) return refuse(o, "truncated", nullptr, 0);
        p->rows[table] = o->at;
        p->count[table] = rows;
        o->at += (size_t)rows * t->width;
        last = table;
    }
    if (present[0] != declared[0] || present[1] != declared[1])
        return refuse(o, "a noncanonical directory", nullptr, 0);
    return o->at == o->end || refuse(o, "trailing bytes", nullptr, 0);
}

static bool range_in(struct range r, uint32_t count) {
    return r.count <= count && r.start <= count - r.count;
}

// Bodies are read only after every one of them has been checked.
bool next_instruction(const struct plan *p, struct range body, uint32_t *at, struct instruction *out) {
    if (*at >= body.count) return false;
    const uint8_t *code = p->code + body.start;
    out->pc = *at;
    out->op = code[(*at)++];
    const struct operand_layout *layout = operand_layouts[out->op];
    for (int i = 0; i < 3 && layout[i].codec; ++i) {
        const uint8_t *here = code + *at;
        uint32_t width = codec_width[layout[i].codec];
        if (layout[i].codec == CODEC_F64)
            out->number = read_f64(here);
        else
            out->operand[i] = width == 1 ? *here : width == 2 ? read_u16(here) : read_u32(here);
        *at += width;
    }
    out->end = *at;
    return true;
}

// The first row that names `key` in its leading field. Such tables are sorted.
static uint32_t row_for(const struct plan *p, enum table table, uint32_t key) {
    uint32_t low = 0, high = p->count[table], width = table_layouts[table].width;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (read_u32(p->rows[table] + (size_t)middle * width) < key)
            low = middle + 1;
        else
            high = middle;
    }
    return low < p->count[table] && read_u32(p->rows[table] + (size_t)low * width) == key ? low : NONE;
}

static bool is_action_prop(const struct plan *p, uint32_t action) {
    for (uint32_t i = 0; i < p->count[TABLE_COMPONENT_DEF_FRAMES]; ++i) {
        struct range props = component_def_frames_action_props(p, i);
        if (action - props.start < props.count) return true;
    }
    return false;
}

static bool jumps(enum opcode op) {
    return op == OP_JUMP || op == OP_JUMP_IF_FALSE || op == OP_JUMP_IF_NONE || op == OP_MAP
           || op == OP_FILTER;
}

static void mark(uint64_t *bits, uint32_t i) {
    bits[i / 64] |= 1ull << i % 64;
}
static bool marked(const uint64_t *bits, uint32_t i) {
    return bits[i / 64] >> i % 64 & 1;
}

static bool check_body(struct opening *o, struct range body, const char *table, uint32_t row) {
    struct plan *p = o->plan;
    if (!body.count) return refuse(o, "an empty body", table, row);
    const uint8_t *code = p->code + body.start;
    uint32_t at = 0, branches = 0, keyed = NONE;
    enum opcode last = OP_UNIT;
    while (at < body.count) {
        enum opcode op = code[at];
        if (op >= OPCODE_COUNT) return refuse(o, "an unknown instruction", table, row);
        uint32_t next = at + 1, first = 0;
        const struct operand_layout *layout = operand_layouts[op];
        for (int i = 0; i < 3 && layout[i].codec; ++i) {
            uint32_t width = codec_width[layout[i].codec];
            if (width > body.count - next) return refuse(o, "a truncated body", table, row);
            const uint8_t *here = code + next;
            uint32_t n = width == 1 ? *here : width == 2 ? read_u16(here) : read_u32(here);
            bool valid = true;
            switch (layout[i].codec) {
            case CODEC_F64: valid = is_finite(read_f64(here)); break;
            case CODEC_STR: valid = n < p->string_count; break;
            case CODEC_ENUM: valid = n < layout[i].target; break;
            case CODEC_INDEX: valid = n < p->count[layout[i].target]; break;
            default: break;
            }
            if (!valid) return refuse(o, "a bad operand", table, row);
            if (!i) first = n;
            next += width;
        }
        // A key goes with the send that directly follows it.
        bool wants_key = op == OP_SEND && row_for(p, TABLE_SEND_KEYS, first) != NONE;
        if (keyed != NONE && op != OP_SEND) return refuse(o, "a key without its send", table, row);
        if (op == OP_SEND) {
            if (keyed != (wants_key ? first : NONE)) return refuse(o, "a send without its key", table, row);
            keyed = NONE;
        }
        if (op == OP_SEND_KEY || op == OP_PENDING_KEY) {
            if (row_for(p, TABLE_SEND_KEYS, first) == NONE) return refuse(o, "a bad operand", table, row);
            if (op == OP_SEND_KEY) keyed = first;
        }
        if (op == OP_COUNT_SCALARS && !p->count[TABLE_SCALAR_COUNTS])
            return refuse(o, "a bad operand", table, row);
        if (op == OP_CALL_ACTION_PROP
            && (!p->count[TABLE_COMPONENT_USE_ACTIONS] || !is_action_prop(p, first)))
            return refuse(o, "a bad operand", table, row);
        if (op >= OP_MORE_RESOURCE && op <= OP_FAILURE_MORE_RESOURCE
            && row_for(p, TABLE_RESOURCE_PAGES, first) == NONE)
            return refuse(o, "a bad operand", table, row);
        branches += jumps(op);
        last = op;
        at = next;
    }
    if (last != OP_RETURN) return refuse(o, "a body without an end", table, row);
    if (!branches) return true;

    // Every target is a later instruction or the end. A callback runs from
    // its instruction to its target once per item, so nothing jumps out of
    // it or into it.
    struct jump {
        uint32_t pc, target;
        bool callback;
    };
    ARRAY(struct jump) all = {};
    uint64_t *starts = heap_allocate((body.count / 64 + 1) * sizeof *starts);
    struct instruction in;
    for (at = 0; next_instruction(p, body, &at, &in);) {
        // A send stays with the key before it.
        if (in.op != OP_SEND || row_for(p, TABLE_SEND_KEYS, in.operand[0]) == NONE) mark(starts, in.pc);
        if (jumps(in.op))
            array_push(&all, (struct jump){in.pc, in.operand[0], in.op == OP_MAP || in.op == OP_FILTER});
    }
    mark(starts, body.count);
    bool valid = true;
    for (uint32_t i = 0; i < all.count; ++i) {
        struct jump j = all.at[i];
        valid &= j.target > j.pc && j.target <= body.count && marked(starts, j.target);
        for (uint32_t k = 0; j.callback && k < all.count; ++k) {
            struct jump other = all.at[k];
            bool inside = other.pc > j.pc && other.pc < j.target;
            valid &= inside ? other.target <= j.target : other.target <= j.pc || other.target >= j.target;
        }
    }
    heap_release(starts);
    array_free(&all);
    return valid || refuse(o, "a bad jump", table, row);
}

// --- Rows ---

static bool check_rows(struct opening *o) {
    struct plan *p = o->plan;
    // Rows share bodies. These are the ones checked last, by their start.
    struct range checked[256] = {};
    bool valid = true;
    for (int table = 0; table < TABLE_COUNT && valid; ++table) {
        const struct table_layout *t = &table_layouts[table];
        for (uint32_t row = 0; row < p->count[table] && valid; ++row) {
            const uint8_t *bytes = p->rows[table] + (size_t)row * t->width;
            for (uint32_t i = 0; i < t->field_count && valid; ++i) {
                const struct field_layout *f = &field_layouts[t->first_field + i];
                const uint8_t *at = bytes + f->offset;
                bool fits = true;
                switch (f->codec) {
                case CODEC_BOOL: fits = *at <= 1; break;
                case CODEC_ENUM: fits = *at < f->target; break;
                case CODEC_F64: fits = is_finite(read_f64(at)); break;
                case CODEC_STR: fits = read_u32(at) < p->string_count; break;
                case CODEC_INDEX: fits = read_u32(at) < p->count[f->target]; break;
                case CODEC_OPTION: fits = read_u32(at) == NONE || read_u32(at) < p->count[f->target]; break;
                case CODEC_RANGE: fits = range_in(read_range(at), p->count[f->target]); break;
                case CODEC_BYTES: fits = range_in(read_range(at), p->data_size); break;
                case CODEC_CODE: {
                    struct range body = read_range(at);
                    struct range *seen = &checked[body.start % 256];
                    fits = range_in(body, p->code_size);
                    if (!fits || (body.count && body.start == seen->start && body.count == seen->count))
                        break;
                    valid = check_body(o, body, t->name, row);
                    *seen = body;
                    break;
                }
                default: break;
                }
                if (!fits) {
                    put_text(o->reason, f->name);
                    valid = refuse(o, ": a bad reference", t->name, row);
                }
            }
        }
    }
    return valid;
}

// --- Structure ---

// Every site hangs from a node of its own arm, from an arm, or from the root.
struct site {
    uint32_t parent, arm;
};
static struct site site_of(const struct plan *p, uint32_t site) {
    uint32_t nodes = p->count[TABLE_NODES];
    if (site < nodes) return (struct site){nodes_parent(p, site), nodes_arm(p, site)};
    return (struct site){regions_parent(p, site - nodes), regions_arm(p, site - nodes)};
}

static bool check_sites(struct opening *o) {
    struct plan *p = o->plan;
    uint32_t nodes = p->count[TABLE_NODES], sites = nodes + p->count[TABLE_REGIONS];
    for (uint32_t i = 0; i < sites; ++i) {
        struct site s = site_of(p, i);
        if (s.parent != NONE && nodes_arm(p, s.parent) != s.arm)
            return refuse(o, "another arm's parent in site", "nodes", i);
        // Walking out is bounded, which also refuses a cycle.
        uint32_t up = i, depth = 0;
        while (up != NONE && depth <= MAX_SITE_DEPTH) {
            struct site at = site_of(p, up);
            up = at.parent != NONE ? at.parent : at.arm != NONE ? nodes + arms_region(p, at.arm) : NONE;
            ++depth;
        }
        if (depth > MAX_SITE_DEPTH) return refuse(o, "a site that is too deep", "nodes", i);
    }
    for (uint32_t i = 0; i < p->count[TABLE_REGIONS]; ++i) {
        struct range arms = regions_arms(p, i);
        if (arms.count != (regions_kind(p, i) == REGION_KIND_EACH ? 1u : 2u))
            return refuse(o, "a bad number of arms", "regions", i);
        for (uint32_t a = 0; a < arms.count; ++a)
            if (arms_region(p, arms.start + a) != i)
                return refuse(o, "an arm of another region", "regions", i);
    }
    return true;
}

// Depth of a graph from one vertex, or a value past `most` for a cycle.
struct edges {
    const struct plan *plan;
    uint8_t *depth; // 0 unknown, 255 on the path
    uint8_t most;
};
static uint8_t type_depth(struct edges *e, uint32_t type) {
    if (e->depth[type]) return e->depth[type];
    e->depth[type] = 255;
    uint32_t element = types_elem(e->plan, type);
    struct range fields = types_fields(e->plan, type);
    uint8_t deepest = element == NONE ? 0 : type_depth(e, element);
    for (uint32_t i = 0; i < fields.count && deepest < e->most; ++i) {
        uint8_t depth = type_depth(e, fields_ty(e->plan, fields.start + i));
        if (depth > deepest) deepest = depth;
    }
    return e->depth[type] = deepest >= e->most ? 255 : (uint8_t)(deepest + 1);
}

static bool check_types(struct opening *o) {
    struct plan *p = o->plan;
    struct edges e = {p, heap_allocate(p->count[TABLE_TYPES] + 1), 254};
    bool valid = true;
    for (uint32_t i = 0; i < p->count[TABLE_TYPES] && valid; ++i) {
        uint32_t element = types_elem(p, i);
        bool wrapper = types_kind(p, i) == TYPE_KIND_OPTION || types_kind(p, i) == TYPE_KIND_LIST;
        if (wrapper && element == NONE)
            valid = refuse(o, "no element", "types", i);
        else if (type_depth(&e, i) == 255)
            valid = refuse(o, "a type inside itself", "types", i);
    }
    heap_release(e.depth);
    if (valid && p->count[TABLE_LIST_MAXIMA] && p->count[TABLE_LIST_MAXIMA] != p->count[TABLE_TYPES])
        valid = refuse(o, "a bad number of rows", "list_maxima", 0);
    return valid;
}

bool plan_open(struct plan *p, const uint8_t *bytes, size_t size, struct builder *reason) {
    *p =
        (struct plan){.bytes = bytes, .size = (uint32_t)size, .router = NONE, .locale = NONE, .format = NONE};
    struct opening o = {p, bytes, bytes + size, reason};
    uint64_t declared[2] = {};
    bool valid = size < NONE ? open_header(&o, declared) && open_pools(&o) && open_rows(&o, declared)
                             : refuse(&o, "too large", nullptr, 0);
    if (valid) {
        uint32_t slots = p->count[TABLE_SLOTS];
        bool known = (p->router == NONE || p->router < slots) && (p->locale == NONE || p->locale < slots)
                     && (p->format == NONE || p->format < slots)
                     && (p->snapshot_refresh == NONE || p->snapshot_refresh < p->count[TABLE_ACTIONS]);
        valid = (known || refuse(&o, "a bad reference in the header", nullptr, 0)) && check_rows(&o)
                && check_types(&o) && check_sites(&o);
    }
    if (valid)
        p->texts = heap_allocate(p->string_count * sizeof *p->texts);
    else
        plan_close(p);
    return valid;
}

void plan_close(struct plan *p) {
    for (uint32_t i = 0; p->texts && i < p->string_count; ++i)
        drop(p->texts[i]);
    heap_release(p->texts);
    heap_release(p->strings);
    *p = (struct plan){};
}

struct value plan_text(struct plan *p, uint32_t string) {
    if (p->texts[string].kind == UNSET) p->texts[string] = text_value(p->strings[string]);
    return keep(&p->texts[string]);
}

bool value_has_type(const struct plan *p, const struct value *v, uint32_t type, bool strict) {
    struct range fields = types_fields(p, type);
    switch (types_kind(p, type)) {
    case TYPE_KIND_NUMBER: return v->kind == NUMBER && (!strict || is_finite(v->number));
    case TYPE_KIND_BOOL: return v->kind == BOOL;
    case TYPE_KIND_UNIT: return v->kind == UNIT;
    case TYPE_KIND_STRING:
        if (v->kind != STRING) return false;
        if (!strict || !fields.count) return true;
        // The members of an enumeration are the names of its fields.
        for (uint32_t i = 0; i < fields.count; ++i)
            if (slice_equal(plan_string(p, fields_name(p, fields.start + i)), text_of(v))) return true;
        return false;
    case TYPE_KIND_OPTION:
        return v->kind == ABSENT
               || (v->kind == SOME && value_has_type(p, item_of(v, 0), types_elem(p, type), strict));
    case TYPE_KIND_LIST: {
        if (v->kind != LIST) return false;
        uint32_t most = strict && p->count[TABLE_LIST_MAXIMA] ? list_maxima_maximum(p, type) : 0;
        if (most && count_of(v) > most) return false;
        for (uint32_t i = 0; i < count_of(v); ++i)
            if (!value_has_type(p, item_of(v, i), types_elem(p, type), strict)) return false;
        return true;
    }
    case TYPE_KIND_RECORD:
        if (v->kind != RECORD || count_of(v) != fields.count) return false;
        for (uint32_t i = 0; i < fields.count; ++i)
            if (!value_has_type(p, item_of(v, i), fields_ty(p, fields.start + i), strict)) return false;
        return true;
    }
    return false;
}
