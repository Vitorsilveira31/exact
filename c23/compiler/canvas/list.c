// canvas/src/list.rs, LLP 1056
#include "list.h"
#if EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);
enum { VERSION = 1, COMPOSITE_COUNT = 26 };

struct operation {
    const char *name;
    int arity;
};
#define SPEC(name, code, arity) [code] = {#name, arity},
static const struct operation operations[] = {CANVAS_OPERATIONS(SPEC)};
#undef SPEC

const char *canvas_op_name(enum canvas_op op) {
    return operations[op].name;
}

struct lookup {
    struct u32_list *ids;
    enum { LINEAR, CONTIGUOUS, INDEXED } mode;
    uint32_t first, last;
    struct hash_index index;
};

struct probe {
    struct u32_list ids;
    uint32_t id;
};

static bool same_id(void *context, uint32_t position) {
    const struct probe *probe = context;
    return probe->ids.at[position] == probe->id;
}

static bool indexed(const struct lookup *lookup, uint32_t id) {
    struct probe probe = {*lookup->ids, id};
    return hash_index_find(lookup->index, hash_add(0, id), same_id, &probe) != NONE;
}

static void index_one(struct lookup *lookup, uint32_t position) {
    uint32_t id = lookup->ids->at[position];
    if (!indexed(lookup, id))
        hash_index_add(&lookup->index, hash_add(0, id), position);
}

static void index_all(struct lookup *lookup) {
    lookup->mode = INDEXED;
    for (uint32_t i = 0; i < lookup->ids->count; i++)
        index_one(lookup, i);
}

static bool contains(struct lookup *lookup, uint32_t id) {
    // Lists that never refer to an object never scan the previous lists' ids.
    struct u32_list ids = *lookup->ids;
    if (lookup->mode == LINEAR && ids.count > 16) {
        lookup->mode = CONTIGUOUS;
        lookup->first = ids.at[0];
        lookup->last = ids.at[ids.count - 1];
        for (uint32_t i = 1; i < ids.count; i++) {
            if (ids.at[i - 1] == UINT32_MAX || ids.at[i - 1] + 1 != ids.at[i]) {
                index_all(lookup);
                break;
            }
        }
    }
    if (lookup->mode == CONTIGUOUS)
        return lookup->first <= id && id <= lookup->last;
    if (lookup->mode == INDEXED)
        return indexed(lookup, id);
    EACH (item, ids) {
        if (*item == id)
            return true;
    }
    return false;
}

static void insert(struct lookup *lookup, uint32_t id) {
    PUSH(lookup->ids, id);
    if (lookup->mode == INDEXED) {
        index_one(lookup, lookup->ids->count - 1);
    } else if (lookup->mode == CONTIGUOUS) {
        if (lookup->last != UINT32_MAX && lookup->last + 1 == id)
            lookup->last = id;
        else if (id < lookup->first || id > lookup->last)
            index_all(lookup);
    }
}

static uint32_t word(const uint8_t *raw) {
    uint32_t n;
    memcpy(&n, raw, sizeof n);
    return n;
}

double canvas_operand(struct canvas_record record, uint32_t i) {
    double value;
    memcpy(&value, record.raw + i * 8, sizeof value);
    return value;
}

static uint32_t unsigned_operand(double value) {
    return !(value > 0) ? 0 : value >= UINT32_MAX ? UINT32_MAX : (uint32_t)value;
}

static bool valid_enum(double value, uint32_t bound) {
    return value >= 0 && value < bound && (uint32_t)value == value;
}

static struct slice display(double value) {
    return shortest_text((struct shortest){value});
}

static bool malformed(struct slice *error, struct slice detail) {
    *error = format("malformed canvas list: {}", detail);
    return false;
}

static bool require_id(struct lookup *lookup, const char *name, double value, struct slice *error) {
    return contains(lookup, unsigned_operand(value))
        || malformed(error, format("{} names object {} before it was created", name, display(value)));
}

static bool check_record(void *context, struct canvas_record record, struct slice *error) {
    struct lookup *lookup = context;
    uint32_t op = record.op, count = record.count;
    const char *name = operations[op].name;
    double first = count ? canvas_operand(record, 0) : 0;
    switch (op) {
    case OP_LinearGradient:
    case OP_RadialGradient:
    case OP_ConicGradient:
    case OP_Image:
        if (!count)
            return malformed(error, format("{} with no id", name));
        insert(lookup, unsigned_operand(first));
        break;
    case OP_Pattern:
        TRY(require_id(lookup, name, canvas_operand(record, 1), error));
        if (!valid_enum(canvas_operand(record, 2), 4))
            return malformed(error, format("Pattern repetition {}", display(canvas_operand(record, 2))));
        insert(lookup, unsigned_operand(first));
        break;
    case OP_ImageSmoothing:
        if (!valid_enum(first, 2) || !valid_enum(canvas_operand(record, 1), 3))
            return malformed(error, format("ImageSmoothing {} {}", display(first), display(canvas_operand(record, 1))));
        break;
    case OP_DrawImage:
    case OP_FillGradient:
    case OP_StrokeGradient:
    case OP_ColorStop:
    case OP_FillPattern:
    case OP_StrokePattern:
    case OP_PatternTransform:
        TRY(require_id(lookup, name, first, error));
        break;
    case OP_Font:
    case OP_FillText:
    case OP_StrokeText:
        if (count < (op == OP_Font ? 9u : 4u))
            return malformed(error, format("{} with {} operands", name, count));
        break;
    case OP_PutImageData:
        if (count < 4 || unsigned_operand(fmax(0, canvas_operand(record, 2)) * fmax(0, canvas_operand(record, 3))) != count - 4)
            return malformed(error, format("PutImageData with {} operands", count));
        break;
    case OP_Composite:
        if (!valid_enum(first, COMPOSITE_COUNT))
            return malformed(error, format("composite {}", display(first)));
        break;
    case OP_LineCap:
    case OP_LineJoin:
        if (!valid_enum(first, 3))
            return malformed(error, format("{} {}", name, display(first)));
        break;
    case OP_Fill:
    case OP_Clip:
    case OP_FillPath:
    case OP_ClipPath:
        if (!valid_enum(first, 2))
            return malformed(error, format("{} {}", name, display(first)));
        break;
    case OP_ShadowBlur:
        if (first < 0)
            return malformed(error, format("ShadowBlur {}", display(first)));
        break;
    }
    for (uint32_t i = 0; i < count; i++)
        if (!isfinite(canvas_operand(record, i)))
            return malformed(error, format("{} with a non-finite operand", name));
    return true;
}

bool canvas_list_each(struct u8_list bytes,
                      bool (*visit)(void *context, struct canvas_record record, struct slice *error),
                      void *context, size_t *out, struct slice *error) {
    if (bytes.count < 8)
        return malformed(error, TEXT("shorter than its header"));
    if (memcmp(bytes.at, "EC2D", 4))
        return malformed(error, TEXT("not a canvas list"));
    uint32_t version = word(bytes.at + 4);
    if (version != VERSION)
        return malformed(error, format("version {}, this host reads {}", version, VERSION));
    size_t records = 0;
    uint32_t at = 8;
    while (at < bytes.count) {
        if (bytes.count - at < 8)
            return malformed(error, format("record at byte {} is truncated", at));
        uint32_t code = word(bytes.at + at), count = word(bytes.at + at + 4);
        if (code >= sizeof operations / sizeof *operations || !operations[code].name)
            return malformed(error, format("unknown opcode {} at byte {}", code, at));
        struct operation op = operations[code];
        if (op.arity != CANVAS_VARIABLE && (uint32_t)op.arity != count)
            return malformed(error, format("{} with {} operands at byte {}", op.name, count, at));
        if (count > (bytes.count - at - 8) / 8)
            return malformed(error, format("{} at byte {} is truncated", op.name, at));
        TRY(visit(context, (struct canvas_record){code, count, bytes.at + at + 8}, error));
        records++;
        at += 8 + count * 8;
    }
    if (out)
        *out = records;
    return true;
}

bool canvas_list_check(struct u8_list bytes, struct u32_list *ids, struct slice *error) {
    struct lookup lookup = {.ids = ids};
    bool valid = canvas_list_each(bytes, check_record, &lookup, nullptr, error);
    release(lookup.index.at);
    return valid;
}
#endif
