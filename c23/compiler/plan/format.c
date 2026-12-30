// The plan's wire form: its encoding, its decoding and the check of every
// reference. The tables, their fields and the instructions are data that
// tables.c makes from plan/tables/format.json, so each task is one loop.
#include "plan.h"
#include "format.h"
#if EXACT_ENGINE_DEVELOPMENT
#include "design.h"
#endif
#if EXACT_CANVAS_DRAW
#include "table-strings.h"
#endif

enum codec : uint8_t {
    CODEC_U8,
    CODEC_BOOL,
    CODEC_ENUM, // the target is the number of values
    CODEC_U16,
    CODEC_U32,
    CODEC_STR,
    CODEC_INDEX, // of the target table
    CODEC_OPTION,
    CODEC_RANGE,
    CODEC_CODE,
    CODEC_BYTES,
    CODEC_F64,
    CODEC_STRING, // the last four are outside the tables: in the header and in a collection's envelope
    CODEC_SHORT_BYTES,
    CODEC_STRINGS,
    CODEC_SITES,
};
struct field_layout {
    const char *name;
    enum codec codec;
    uint8_t target;
    uint16_t offset; // in the row
};
struct table_layout {
    const char *name;
    uint64_t digest; // of an optional table
    const struct field_layout *fields;
    uint8_t count, width;
    bool optional;
    uint16_t rows, size; // the list's place in the plan and a row's size in memory
};
struct opcode_layout {
    const char *name;
    bool pages;
    uint8_t count;
    struct {
        enum codec codec;
        uint8_t target;
        const char *name;
    } operands[3];
};

#define PLAN_LAYOUTS
#include "plan-tables.h"
#define COUNT_OF(array) (sizeof(array) / sizeof *(array))

typedef unsigned __int128 mask;

static struct slice name_of(const char *text) {
    return (struct slice){text, (uint32_t)strlen(text)};
}

// ---- rows of any table -------------------------------------------------------------------------

struct rows {
    char *at;
    uint32_t count, room;
};

static struct rows rows_of(const struct plan *plan, size_t table) {
    struct rows rows;
    memcpy(&rows, (const char *)plan + table_layouts[table].rows, sizeof rows);
    return rows;
}

static uint32_t word(const char *row, const struct field_layout *f) {
    uint32_t value;
    memcpy(&value, row + f->offset, sizeof value);
    return value;
}
static struct u32_option option(const char *row, const struct field_layout *f) {
    struct u32_option value;
    memcpy(&value, row + f->offset, sizeof value);
    return value;
}
// A range, a body or a run of data: where it starts and how long it is.
struct extent {
    uint32_t start, count;
};
static struct extent extent(const char *row, const struct field_layout *f) {
    struct extent value;
    memcpy(&value, row + f->offset, sizeof value);
    return value;
}
static_assert(sizeof(struct extent) == sizeof(struct plan_code) && sizeof(struct extent) == sizeof(struct bytes)
              && sizeof(struct extent) == sizeof(struct fields_range) && sizeof(struct str_id) == sizeof(uint32_t));

mask plan_populated_tables_mask(const struct plan *self) {
    mask populated = 0;
    for (size_t t = 0; t < COUNT; ++t)
        if (rows_of(self, t).count) populated |= (mask)1 << t;
    return populated;
}

bool plan_uses_frames_format(const struct plan *self) {
    return (plan_populated_tables_mask(self) & FRAMES_MASK) != 0;
}

struct slice table_id_name(uint8_t id) {
    return id < COUNT ? name_of(table_layouts[id].name) : TEXT("unknown");
}

uint64_t table_id_table_digest(uint8_t id) {
    return id < COUNT ? table_layouts[id].digest : 0;
}

// Each field that holds a body, row by row, in the order of the declarations.
static void each_code(const struct plan *self, void (*f)(void *context, struct plan_code *), void *context) {
    for (size_t t = 0; t < COUNT; ++t) {
        const struct table_layout *table = &table_layouts[t];
        struct rows rows = rows_of(self, t);
        for (size_t i = 0; i < table->count; ++i)
            if (table->fields[i].codec == CODEC_CODE)
                for (uint32_t r = 0; r < rows.count; ++r)
                    f(context, (struct plan_code *)(rows.at + (size_t)r * table->size + table->fields[i].offset));
    }
}

void plan_each_code_mut(struct plan *self, void (*f)(void *context, struct plan_code *), void *context) {
    each_code(self, f, context);
}

#if EXACT_CANVAS_DRAW
// The string operands of code are visited separately from the table fields.
void plan_each_table_string(const struct plan *plan, void (*visit)(void *, struct str_id), void *context) {
    for (size_t t = 0; t < COUNT; ++t) {
        const struct table_layout *table = &table_layouts[t];
        struct rows rows = rows_of(plan, t);
        for (size_t i = 0; i < table->count; ++i) {
            const struct field_layout *field = &table->fields[i];
            if (field->codec != CODEC_STR)
                continue;
            for (uint32_t r = 0; r < rows.count; ++r) {
                const char *row = rows.at + (size_t)r * table->size;
                visit(context, (struct str_id){word(row, field)});
            }
        }
    }
}
#endif

// The body of a function is arithmetic, which no evaluator step holds.
void plan_each_step_body(const struct plan *self, void (*f)(void *context, struct plan_code), void *context) {
    for (size_t t = 0; t < COUNT; ++t) {
        const struct table_layout *table = &table_layouts[t];
        if (t == TABLE_ID_FUNCTIONS) continue;
        struct rows rows = rows_of(self, t);
        for (size_t i = 0; i < table->count; ++i)
            if (table->fields[i].codec == CODEC_CODE)
                for (uint32_t r = 0; r < rows.count; ++r) {
                    struct plan_code code;
                    memcpy(&code, rows.at + (size_t)r * table->size + table->fields[i].offset, sizeof code);
                    f(context, code);
                }
    }
}

// ---- encoding ----------------------------------------------------------------------------------

static void put_fields(struct bytes_writer *w, const struct field_layout *fields, size_t count, const void *record);

static void put_field(struct bytes_writer *w, const struct field_layout *f, const char *row) {
    switch (f->codec) {
    case CODEC_U8:
    case CODEC_BOOL:
    case CODEC_ENUM:
        bytes_writer_u8(w, (uint8_t)row[f->offset]);
        break;
    case CODEC_U16: {
        uint16_t value;
        memcpy(&value, row + f->offset, sizeof value);
        bytes_writer_u16(w, value);
        break;
    }
    case CODEC_U32:
    case CODEC_STR:
    case CODEC_INDEX:
        bytes_writer_u32(w, word(row, f));
        break;
    case CODEC_OPTION: {
        struct u32_option value = option(row, f);
        bytes_writer_u32(w, value.some ? value.value : UINT32_MAX);
        break;
    }
    case CODEC_RANGE:
    case CODEC_CODE:
    case CODEC_BYTES: {
        struct extent value = extent(row, f);
        bytes_writer_u32(w, value.start);
        bytes_writer_u32(w, value.count);
        break;
    }
    case CODEC_F64: {
        double value;
        memcpy(&value, row + f->offset, sizeof value);
        bytes_writer_f64(w, value);
        break;
    }
    case CODEC_STRING: {
        struct slice value;
        memcpy(&value, row + f->offset, sizeof value);
        bytes_writer_string(w, value);
        break;
    }
    case CODEC_SHORT_BYTES: {
        struct u8_list value;
        memcpy(&value, row + f->offset, sizeof value);
        bytes_writer_u8(w, (uint8_t)value.count);
        bytes_writer_bytes(w, value);
        break;
    }
    case CODEC_STRINGS: {
        struct slice_list value;
        memcpy(&value, row + f->offset, sizeof value);
        bytes_writer_u32(w, value.count);
        EACH(text, value)
            bytes_writer_string(w, *text);
        break;
    }
    case CODEC_SITES: {
        struct write_site_list value;
        memcpy(&value, row + f->offset, sizeof value);
        bytes_writer_u32(w, value.count);
        EACH(site, write_site_list_read(value))
            write_site_write_fields(site, w);
        break;
    }
    }
}

static void put_fields(struct bytes_writer *w, const struct field_layout *fields, size_t count, const void *record) {
    for (size_t i = 0; i < count; ++i)
        put_field(w, &fields[i], record);
}

void plan_write_ext_features(struct bytes_writer *w, mask tables) {
    bytes_writer_u64(w, (uint64_t)tables);
    bytes_writer_u64(w, (uint64_t)(tables >> 64));
    bytes_writer_u8(w, (uint8_t)(__builtin_popcountll((uint64_t)tables) + __builtin_popcountll((uint64_t)(tables >> 64))));
    for (size_t t = 0; t < COUNT; ++t)
        if (tables & (mask)1 << t) {
            bytes_writer_u8(w, (uint8_t)t);
            bytes_writer_u64(w, table_layouts[t].digest);
        }
}

// Whether a header field has a value. The first, the app's identity, always has.
static bool header_has(const struct plan *self, const struct field_layout *f) {
    if (f->codec == CODEC_OPTION) return option((const char *)self, f).some;
    struct slice value;
    memcpy(&value, (const char *)self + f->offset, sizeof value);
    return value.length != 0;
}

static struct bytes_writer encode_prefix(const struct plan *self) {
    struct bytes_writer w = {};
    for (size_t i = 0; i < 4; ++i)
        bytes_writer_u8(&w, GENERATED_MAGIC->at[i]);
    bytes_writer_u32(&w, FORMAT_VERSION);
    bytes_writer_u64(&w, FORMAT_DIGEST);
    bytes_writer_u64(&w, self->kernel_schema_digest);
    bytes_writer_string(&w, self->app_id);
    mask populated = plan_populated_tables_mask(self), optional = populated & OPTIONAL_MASK;
    uint8_t header = optional ? HEADER_EXT_FEATURES : 0;
    for (size_t i = 1; i < COUNT_OF(header_layouts); ++i)
        if (header_has(self, &header_layouts[i])) header |= (uint8_t)(1u << (i - 1));
    if (self->compiler_identity) header |= HEADER_COMPILER_IDENTITY;
    bytes_writer_u8(&w, header);
    for (size_t i = 1; i < COUNT_OF(header_layouts); ++i)
        if (header & 1u << (i - 1)) put_field(&w, &header_layouts[i], (const char *)self);
    if (optional) plan_write_ext_features(&w, optional);
    if (self->compiler_identity) bytes_writer_u64(&w, self->compiler_identity);
    bytes_writer_u8(&w, (uint8_t)((self->strings.count != 0) | (self->code.count != 0) << 1 | (self->data.count != 0) << 2));
    if (self->strings.count) {
        bytes_writer_u32(&w, self->strings.count);
        EACH(s, self->strings)
            bytes_writer_string(&w, *s);
    }
    if (self->code.count) {
        bytes_writer_u32(&w, self->code.count);
        bytes_writer_bytes(&w, self->code);
    }
    if (self->data.count) {
        bytes_writer_u32(&w, self->data.count);
        bytes_writer_bytes(&w, self->data);
    }
    uint8_t tables = 0;
    for (size_t t = 0; t < COUNT; ++t)
        tables += (populated & (mask)1 << t) != 0;
    bytes_writer_u8(&w, tables);
    for (size_t t = 0; t < COUNT; ++t) {
        struct rows rows = rows_of(self, t);
        if (!rows.count) continue;
        if (rows.count > MAX_TABLE_ROWS)
            panic(format("table `{}` exceeds Format-7 24-bit row limit", table_layouts[t].name));
        bytes_writer_u32(&w, (uint32_t)t << 24 | rows.count);
    }
    return w;
}

struct u8_list plan_encode(const struct plan *self) {
    struct bytes_writer w = encode_prefix(self);
    for (size_t t = 0; t < COUNT; ++t) {
        const struct table_layout *table = &table_layouts[t];
        struct rows rows = rows_of(self, t);
        for (uint32_t r = 0; r < rows.count; ++r)
            put_fields(&w, table->fields, table->count, rows.at + (size_t)r * table->size);
    }
    return w.buf;
}

#if EXACT_ENGINE_DEVELOPMENT
struct design_scan {
    bool *values, *starts;
    uint32_t length;
    bool whole;
    struct u32_u32_pair_list operands;
};

static void check_design_start(void *context, struct plan_code *code) {
    struct design_scan *scan = context;
    if (code->len && (code->offset >= scan->length || !scan->starts[code->offset]))
        scan->whole = false;
}

// A separately validated body may start inside an operand of another body.
// Only remap the pool if the linear scan saw every instruction boundary.
static bool design_operands(const struct plan *plan, struct design_scan *scan) {
    struct bytes_reader reader = bytes_reader_new(plan->code);
    struct plan_error ignored;
    while (!bytes_reader_is_empty(&reader)) {
        scan->starts[bytes_reader_position(&reader)] = true;
        uint8_t op;
        if (!bytes_reader_u8(&reader, &op, &ignored) || op >= COUNT_OF(opcode_layouts))
            return false;
        for (size_t i = 0; i < opcode_layouts[op].count; ++i) {
            enum codec codec = opcode_layouts[op].operands[i].codec;
            if (codec == CODEC_U8 || codec == CODEC_ENUM) {
                uint8_t small;
                TRY(bytes_reader_u8(&reader, &small, &ignored));
            } else if (codec == CODEC_U16) {
                uint16_t small;
                TRY(bytes_reader_u16(&reader, &small, &ignored));
            } else if (codec == CODEC_F64) {
                double number;
                TRY(bytes_reader_f64(&reader, &number, &ignored));
            } else {
                uint32_t at = (uint32_t)bytes_reader_position(&reader), value;
                TRY(bytes_reader_u32(&reader, &value, &ignored));
                if (codec == CODEC_STR) {
                    if (value >= plan->strings.count)
                        return false;
                    scan->values[value] = false;
                    PUSH(&scan->operands, {at, value});
                }
            }
        }
    }
    if (plan->code.count)
        each_code(plan, check_design_start, scan);
    return scan->whole;
}

static bool design_field(const struct table_layout *table, const struct field_layout *field) {
    return (table->fields == theme_fields && field->offset == offsetof(struct theme_row, value))
           || (table->fields == theme_slices_fields && field->offset == offsetof(struct theme_slices_row, value));
}

static int design_text_order(const void *a, const void *b) {
    const struct slice_u32_pair *left = a, *right = b;
    int order = slice_compare(left->first, right->first);
    return order ? order : (left->second > right->second) - (left->second < right->second);
}

struct u8_list plan_structure_parts(const struct plan *self, bool **values) {
    bool *private = allocate(self->strings.count * sizeof(bool));
    EACH (row, self->theme)
        private[row->value.value] = !slice_contains(plan_str(self, row->value), TEXT("(--"));
    EACH (row, self->theme_slices)
        private[row->value.value] = !slice_contains(plan_str(self, row->value), TEXT("(--"));
    for (size_t t = 0; t < COUNT; ++t) {
        const struct table_layout *table = &table_layouts[t];
        struct rows rows = rows_of(self, t);
        for (size_t i = 0; i < table->count; ++i) {
            const struct field_layout *field = &table->fields[i];
            if (field->codec != CODEC_STR || design_field(table, field))
                continue;
            for (uint32_t r = 0; r < rows.count; ++r)
                private[word(rows.at + (size_t)r * table->size, field)] = false;
        }
    }
    struct design_scan scan = {private, allocate(self->code.count * sizeof(bool)), self->code.count, true, {}};
    bool whole = design_operands(self, &scan);
    if (!whole && self->strings.count)
        memset(private, 0, self->strings.count * sizeof(bool));
    if (values)
        *values = private;
    struct slice_u32_pair_list kept = {};
    for (uint32_t i = 0; i < self->strings.count; ++i)
        if (!private[i])
            PUSH(&kept, {self->strings.at[i], i});
    if (whole)
        SORT(&kept, design_text_order);
    uint32_t *ids = allocate(self->strings.count * sizeof(uint32_t));
    struct plan canonical = *self;
    canonical.strings = (struct slice_list){};
    EACH (entry, kept) {
        ids[entry->second] = canonical.strings.count;
        PUSH(&canonical.strings, entry->first);
    }
    if (whole && scan.operands.count) {
        canonical.code = u8_list_clone(self->code);
        EACH (operand, scan.operands) {
            uint32_t id = ids[operand->second];
            for (unsigned i = 0; i < 4; ++i)
                canonical.code.at[operand->first + i] = (uint8_t)(id >> (8 * i));
        }
    }
    struct bytes_writer writer = encode_prefix(&canonical);
    for (size_t t = 0; t < COUNT; ++t) {
        const struct table_layout *table = &table_layouts[t];
        struct rows rows = rows_of(self, t);
        for (uint32_t r = 0; r < rows.count; ++r) {
            const char *row = rows.at + (size_t)r * table->size;
            for (size_t i = 0; i < table->count; ++i) {
                const struct field_layout *field = &table->fields[i];
                if (field->codec != CODEC_STR) {
                    put_field(&writer, field, row);
                } else if (design_field(table, field)) {
                    struct slice text = self->strings.at[word(row, field)];
                    if (slice_contains(text, TEXT("(--")))
                        bytes_writer_string(&writer, text);
                } else {
                    bytes_writer_u32(&writer, ids[word(row, field)]);
                }
            }
        }
    }
    return writer.buf;
}
#endif

// ---- decoding ----------------------------------------------------------------------------------

struct plan_error plan_bad_reference(uint8_t table, size_t row, struct slice field) {
    return (struct plan_error){.kind = PLAN_ERROR_BAD_REFERENCE, .bad_reference = {table_id_name(table), (uint32_t)row, field}};
}

struct plan_error plan_unadmitted(uint8_t id) {
    return (struct plan_error){.kind = PLAN_ERROR_UNADMITTED_TABLE, .unadmitted_table = {id, table_id_name(id)}};
}

static struct plan_error bad_header(struct slice table, uint32_t row, struct slice field) {
    return (struct plan_error){.kind = PLAN_ERROR_BAD_REFERENCE, .bad_reference = {table, row, field}};
}
static struct plan_error bad_count(uint32_t count) {
    return (struct plan_error){.kind = PLAN_ERROR_BAD_COUNT, .bad_count = count};
}

#define FAIL(...)            \
    do {                     \
        *error = __VA_ARGS__; \
        return false;        \
    } while (0)

static bool read_field(struct bytes_reader *r, const struct field_layout *f, struct slice table, char *row,
                       struct plan_error *error) {
    char *at = row + f->offset;
    switch (f->codec) {
    case CODEC_U8:
    case CODEC_BOOL:
    case CODEC_ENUM: {
        uint8_t value = 0;
        TRY(bytes_reader_u8(r, &value, error));
        if (f->codec != CODEC_U8 && value >= (f->codec == CODEC_BOOL ? 2 : f->target))
            FAIL((struct plan_error){.kind = PLAN_ERROR_UNKNOWN_ENUM, .unknown_enum = {table, name_of(f->name), value}});
        *at = (char)value;
        return true;
    }
    case CODEC_U16: {
        uint16_t value = 0;
        TRY(bytes_reader_u16(r, &value, error));
        memcpy(at, &value, sizeof value);
        return true;
    }
    case CODEC_U32:
    case CODEC_STR:
    case CODEC_INDEX: {
        uint32_t value = 0;
        TRY(bytes_reader_u32(r, &value, error));
        memcpy(at, &value, sizeof value);
        return true;
    }
    case CODEC_OPTION: {
        struct u32_option value = {};
        TRY(bytes_reader_u32(r, &value.value, error));
        value.some = value.value != UINT32_MAX;
        if (!value.some) value.value = 0;
        memcpy(at, &value, sizeof value);
        return true;
    }
    case CODEC_RANGE:
    case CODEC_CODE:
    case CODEC_BYTES: {
        struct extent value = {};
        TRY(bytes_reader_u32(r, &value.start, error));
        TRY(bytes_reader_u32(r, &value.count, error));
        memcpy(at, &value, sizeof value);
        return true;
    }
    case CODEC_F64: {
        double value = 0;
        TRY(bytes_reader_f64(r, &value, error));
        memcpy(at, &value, sizeof value);
        return true;
    }
    case CODEC_STRING: {
        struct slice value = {};
        TRY(bytes_reader_str(r, &value, error));
        memcpy(at, &value, sizeof value);
        return true;
    }
    case CODEC_SHORT_BYTES: {
        struct u8_list value = {};
        uint8_t count = 0;
        TRY(bytes_reader_u8(r, &count, error));
        TRY(bytes_reader_bytes(r, count, &value, error));
        memcpy(at, &value, sizeof value);
        return true;
    }
    case CODEC_STRINGS: {
        struct slice_list value = {};
        size_t count = 0;
        TRY(bytes_reader_count(r, &count, error));
        if (count > bytes_reader_remaining(r) / 4) FAIL(bad_count((uint32_t)count));
        for (size_t i = 0; i < count; ++i) {
            struct slice text = {};
            TRY(bytes_reader_str(r, &text, error));
            PUSH(&value, text);
        }
        memcpy(at, &value, sizeof value);
        return true;
    }
    case CODEC_SITES: {
        struct write_site_list value = {};
        TRY(collection_read_sites(r, &value, error));
        memcpy(at, &value, sizeof value);
        return true;
    }
    }
    UNREACHABLE("an unknown codec");
}

static bool read_fields(struct bytes_reader *r, const struct field_layout *fields, size_t count, struct slice table,
                        void *record, struct plan_error *error) {
    for (size_t i = 0; i < count; ++i)
        TRY(read_field(r, &fields[i], table, record, error));
    return true;
}

// The optional tables that the plan says it uses, each with its digest.
static bool read_features(struct bytes_reader *r, mask admitted, mask *declared, struct plan_error *error) {
    uint64_t low = 0, high = 0;
    TRY(bytes_reader_u64(r, &low, error));
    TRY(bytes_reader_u64(r, &high, error));
    mask required = (mask)high << 64 | low, missing = required & ~admitted;
    if (missing) {
        uint64_t part = (uint64_t)missing;
        FAIL(plan_unadmitted((uint8_t)(part ? __builtin_ctzll(part) : 64 + __builtin_ctzll((uint64_t)(missing >> 64)))));
    }
    uint8_t count = 0;
    TRY(bytes_reader_u8(r, &count, error));
    if (!count || count > 128) FAIL(bad_count(count));
    int before = -1;
    for (uint8_t i = 0; i < count; ++i) {
        uint8_t id = 0;
        uint64_t digest = 0;
        TRY(bytes_reader_u8(r, &id, error));
        TRY(bytes_reader_u64(r, &digest, error));
        if (id <= before || id >= 128) FAIL(bad_header(TEXT("header"), id, TEXT("ext_features")));
        before = id;
        if (id >= COUNT) FAIL(plan_unadmitted(id));
        mask bit = (mask)1 << id;
        if (!(OPTIONAL_MASK & bit) || !(required & bit)) FAIL(bad_header(TEXT("header"), id, TEXT("ext_features")));
        if (!(admitted & bit)) FAIL(plan_unadmitted(id));
        if (digest != table_layouts[id].digest)
            FAIL((struct plan_error){.kind = PLAN_ERROR_TABLE_DIGEST_MISMATCH,
                                     .table_digest_mismatch = {table_id_name(id), table_layouts[id].digest, digest}});
        *declared |= bit;
    }
    if (required != *declared) FAIL(bad_header(TEXT("header"), 0, TEXT("ext_features")));
    return true;
}

// The strings, the code or the data, as many bytes as the count before them says.
static bool read_pool(struct bytes_reader *r, struct u8_list *out, struct plan_error *error) {
    size_t count = 0;
    TRY(bytes_reader_count(r, &count, error));
    if (!count) FAIL(bad_count(0));
    return bytes_reader_bytes(r, count, out, error);
}

static bool read_rows(struct bytes_reader *r, struct plan *plan, uint8_t id, uint32_t count, bool skip,
                      struct plan_error *error) {
    const struct table_layout *table = &table_layouts[id];
    struct rows rows = {};
    size_t kept = count;
    if (table->width) {
        // A count beyond the bytes is refused at the row that lacks them.
        size_t whole = bytes_reader_reserve(r, count, table->width);
        if (skip) {
            struct u8_list ignored;
            TRY(bytes_reader_bytes(r, whole * table->width, &ignored, error));
            if (whole == count) return true;
        } else
            kept = whole;
    } else if (count != 1)
        FAIL(bad_count(count));
    char *beyond = allocate(table->size);
    if (!skip && kept) rows = (struct rows){allocate(kept * table->size), (uint32_t)kept, (uint32_t)kept};
    for (uint32_t i = 0; i < count; ++i) {
        char *row = !skip && i < kept ? rows.at + (size_t)i * table->size : beyond;
        TRY(read_fields(r, table->fields, table->count, name_of(table->name), row, error));
    }
    memcpy((char *)plan + table->rows, &rows, sizeof rows);
    return true;
}

// Reads the tables without checking what they refer to. A plan that is read
// for its types keeps only the tables that describe them.
static bool read_tables(struct u8_list bytes, mask admitted, bool types_only, struct slice snapshot, bool terminal,
                        struct plan *out, struct plan_error *error) {
    struct bytes_reader r = bytes_reader_new(bytes);
    struct u8_list magic = {};
    TRY(bytes_reader_bytes(&r, 4, &magic, error));
    if (memcmp(magic.at, GENERATED_MAGIC->at, 4)) FAIL((struct plan_error){.kind = PLAN_ERROR_BAD_MAGIC});
    uint32_t version = 0;
    TRY(bytes_reader_u32(&r, &version, error));
    if (version != FORMAT_VERSION)
        FAIL((struct plan_error){.kind = PLAN_ERROR_UNSUPPORTED_VERSION, .unsupported_version = version});
    uint64_t digest = 0;
    TRY(bytes_reader_u64(&r, &digest, error));
    if (digest != FORMAT_DIGEST)
        FAIL((struct plan_error){.kind = PLAN_ERROR_FORMAT_DIGEST_MISMATCH,
                                 .format_digest_mismatch = {FORMAT_DIGEST, digest}});
    struct plan plan = {};
    TRY(bytes_reader_u64(&r, &plan.kernel_schema_digest, error));
    TRY(bytes_reader_str(&r, &plan.app_id, error));
    uint8_t header = 0;
    TRY(bytes_reader_u8(&r, &header, error));
    for (size_t i = 1; i < COUNT_OF(header_layouts); ++i) {
        const struct field_layout *f = &header_layouts[i];
        if (!(header & 1u << (i - 1))) continue;
        TRY(read_field(&r, f, TEXT("header"), (char *)&plan, error));
        if (!header_has(&plan, f)) FAIL(bad_header(TEXT("header"), 0, name_of(f->name)));
    }
    mask declared = 0, used = 0;
    if (header & HEADER_EXT_FEATURES) TRY(read_features(&r, admitted, &declared, error));
    if (header & HEADER_COMPILER_IDENTITY) {
        TRY(bytes_reader_u64(&r, &plan.compiler_identity, error));
        if (!plan.compiler_identity) FAIL(bad_header(TEXT("header"), 0, TEXT("compiler_identity")));
    }
    if (!slice_equal(plan.snapshot_entry, snapshot)) FAIL((struct plan_error){.kind = PLAN_ERROR_WRONG_ENTRY});
    if (slice_is(plan.surface, "terminal") != terminal)
        FAIL((struct plan_error){
            .kind = PLAN_ERROR_WRONG_SURFACE,
            .wrong_surface = {plan.surface.length ? plan.surface : TEXT("gui"), terminal ? TEXT("terminal") : TEXT("gui")}});
    uint8_t pools = 0;
    TRY(bytes_reader_u8(&r, &pools, error));
    if (pools & ~7) FAIL(bad_header(TEXT("header"), 0, TEXT("pool_mask")));
    if (pools & 1) {
        size_t count = 0;
        TRY(bytes_reader_count(&r, &count, error));
        if (!count) FAIL(bad_count(0));
        for (size_t i = 0; i < count; ++i) {
            struct slice text = {};
            TRY(bytes_reader_str(&r, &text, error));
            PUSH(&plan.strings, text);
        }
    }
    if (pools & 2) TRY(read_pool(&r, &plan.code, error));
    if (pools & 4) TRY(read_pool(&r, &plan.data, error));
    if (types_only) plan.code = plan.data = (struct u8_list){};
    uint8_t count = 0;
    TRY(bytes_reader_u8(&r, &count, error));
    if (count > 128) FAIL(bad_count(count));
    uint32_t directory[128];
    int before = -1;
    for (uint8_t i = 0; i < count; ++i) {
        TRY(bytes_reader_u32(&r, &directory[i], error));
        uint8_t id = (uint8_t)(directory[i] >> 24);
        if (id >= COUNT) FAIL((struct plan_error){.kind = PLAN_ERROR_UNADMITTED_TABLE, .unadmitted_table = {id, TEXT("unknown")}});
        if (!(directory[i] & MAX_TABLE_ROWS)) FAIL(bad_count(0));
        if (id <= before) FAIL(bad_header(TEXT("directory"), id, TEXT("table_id")));
        before = id;
        mask bit = (mask)1 << id;
        used |= bit & OPTIONAL_MASK;
        if (!(admitted & bit)) FAIL(plan_unadmitted(id));
    }
    if (used != declared) FAIL(bad_header(TEXT("header"), 0, TEXT("ext_features")));
    for (uint8_t i = 0; i < count; ++i) {
        uint8_t id = (uint8_t)(directory[i] >> 24);
        TRY(read_rows(&r, &plan, id, directory[i] & MAX_TABLE_ROWS, types_only && !(PLAN_SCHEMA_TABLES >> id & 1), error));
    }
    if (!bytes_reader_is_empty(&r))
        FAIL((struct plan_error){.kind = PLAN_ERROR_TRAILING_BYTES, .trailing_bytes = bytes_reader_remaining(&r)});
    if (types_only) plan.app_id = plan.snapshot_entry = plan.surface = (struct slice){};
    *out = plan;
    return true;
}

// ---- the envelope of a collection --------------------------------------------------------------

bool collection_operation_read(struct bytes_reader *r, enum collection_operation *out, struct plan_error *error) {
    uint8_t value = 0;
    TRY(bytes_reader_u8(r, &value, error));
    if (value >= OPERATIONS)
        FAIL((struct plan_error){.kind = PLAN_ERROR_UNKNOWN_ENUM,
                                 .unknown_enum = {TEXT("collection_sites"), TEXT("operation"), value}});
    *out = (enum collection_operation)value;
    return true;
}

bool collection_declaration_read_fields(struct bytes_reader *r, struct slice name, struct served_part_option served,
                                        struct collection_declaration *out, struct plan_error *error) {
    struct collection_declaration declaration = {.name = name, .served = served};
    TRY(read_fields(r, declaration_fields, COUNT_OF(declaration_fields), TEXT("Declaration"), &declaration, error));
    *out = declaration;
    return true;
}
void collection_declaration_write_fields(const struct collection_declaration *self, struct bytes_writer *w) {
    put_fields(w, declaration_fields, COUNT_OF(declaration_fields), self);
}

bool write_site_read_fields(struct bytes_reader *r, struct write_site *out, struct plan_error *error) {
    struct write_site site = {};
    TRY(read_fields(r, site_fields, COUNT_OF(site_fields), TEXT("collection_sites"), &site, error));
    *out = site;
    return true;
}
void write_site_write_fields(const struct write_site *self, struct bytes_writer *w) {
    put_fields(w, site_fields, COUNT_OF(site_fields), self);
}

bool served_part_read_fields(struct bytes_reader *r, bool extended, struct served_part *out, struct plan_error *error) {
    struct served_part part = {};
    TRY(read_fields(r, served_fields, extended ? COUNT_OF(served_fields) : SERVED_FIELDS, TEXT("ServedPart"), &part, error));
    *out = part;
    return true;
}
void served_part_write_fields(const struct served_part *self, struct bytes_writer *w, bool extended) {
    put_fields(w, served_fields, extended ? COUNT_OF(served_fields) : SERVED_FIELDS, self);
}

bool origin_order_read_fields(struct bytes_reader *r, struct origin_order *out, struct plan_error *error) {
    struct origin_order order = {};
    TRY(read_fields(r, origin_order_fields, COUNT_OF(origin_order_fields), TEXT("OriginOrder"), &order, error));
    *out = order;
    return true;
}
void origin_order_write_fields(const struct origin_order *self, struct bytes_writer *w) {
    put_fields(w, origin_order_fields, COUNT_OF(origin_order_fields), self);
}

bool paging_read_fields(struct bytes_reader *r, struct paging *out, struct plan_error *error) {
    struct paging paging = {};
    TRY(read_fields(r, paging_fields, COUNT_OF(paging_fields), TEXT("Paging"), &paging, error));
    *out = paging;
    return true;
}
void paging_write_fields(const struct paging *self, struct bytes_writer *w) {
    put_fields(w, paging_fields, COUNT_OF(paging_fields), self);
}

void account_partition_write_fields(struct account_partition self, struct bytes_writer *w) {
    put_fields(w, account_fields, COUNT_OF(account_fields), &self);
}

// ---- validation --------------------------------------------------------------------------------

static bool validate_header(const struct plan *self, mask tables, struct plan_error *error) {
    for (size_t i = 1; i < COUNT_OF(header_layouts); ++i) {
        const struct field_layout *f = &header_layouts[i];
        if (f->codec != CODEC_OPTION || !(tables >> f->target & 1)) continue;
        struct u32_option value = option((const char *)self, f);
        if (value.some && value.value >= rows_of(self, f->target).count)
            FAIL(bad_header(TEXT("header"), 0, name_of(f->name)));
    }
    return true;
}

static bool check_code(const struct plan *self, struct u8_list code, struct plan_code c, bool pages,
                       struct jump_checks *scratch, struct code_error *error);

static bool validate_row(const struct plan *self, uint8_t id, uint32_t index, const char *row, struct u8_list code, bool pages,
                         struct jump_checks *scratch, struct plan_error *error) {
    const struct table_layout *table = &table_layouts[id];
    for (size_t i = 0; i < table->count; ++i) {
        const struct field_layout *f = &table->fields[i];
        bool good = true;
        switch (f->codec) {
        case CODEC_U8:
        case CODEC_BOOL:
        case CODEC_ENUM:
        case CODEC_U16:
        case CODEC_U32:
        case CODEC_STRING:
        case CODEC_SHORT_BYTES:
        case CODEC_STRINGS:
        case CODEC_SITES:
            break;
        case CODEC_STR:
            good = word(row, f) < self->strings.count;
            break;
        case CODEC_INDEX:
            good = word(row, f) < rows_of(self, f->target).count;
            break;
        case CODEC_OPTION: {
            struct u32_option value = option(row, f);
            good = !value.some || value.value < rows_of(self, f->target).count;
            break;
        }
        case CODEC_RANGE: {
            struct extent value = extent(row, f);
            good = (uint64_t)value.start + value.count <= rows_of(self, f->target).count;
            break;
        }
        case CODEC_BYTES: {
            struct extent value = extent(row, f);
            good = (uint64_t)value.start + value.count <= self->data.count;
            break;
        }
        case CODEC_F64: {
            double value;
            memcpy(&value, row + f->offset, sizeof value);
            good = isfinite(value);
            break;
        }
        case CODEC_CODE: {
            struct extent value = extent(row, f);
            good = (uint64_t)value.start + value.count <= code.count;
            struct code_error fault = {};
            if (good && !check_code(self, code, (struct plan_code){value.start, value.count}, pages, scratch, &fault))
                FAIL(code_error_at(fault, name_of(table->name), index, name_of(f->name)));
            break;
        }
        }
        if (!good) FAIL(plan_bad_reference(id, index, name_of(f->name)));
    }
    return true;
}

// The rows of `tables`. A table that is not admitted has to be empty.
static bool validate_tables(const struct plan *self, mask admitted, mask tables, struct u8_list code,
                            struct jump_checks *scratch, struct plan_error *error) {
    for (size_t t = 0; t < COUNT; ++t) {
        if (!(tables >> t & 1)) continue;
        struct rows rows = rows_of(self, t);
        if (!(admitted >> t & 1)) {
            if (rows.count) FAIL(plan_unadmitted((uint8_t)t));
            continue;
        }
        for (uint32_t r = 0; r < rows.count; ++r)
            TRY(validate_row(self, (uint8_t)t, r, rows.at + (size_t)r * table_layouts[t].size, code,
                             (admitted & PAGINATED_MASK) != 0, scratch, error));
    }
    return true;
}

bool plan_validate_base_rows_in(const struct plan *self, struct u8_list *code, struct jump_checks *scratch,
                                struct plan_error *error) {
    return validate_tables(self, PLAN_BASE_TABLES, PLAN_BASE_TABLES, *code, scratch, error);
}

bool plan_validate_paged_base_rows_in(const struct plan *self, struct u8_list *code, struct jump_checks *scratch,
                                      struct plan_error *error) {
    return validate_tables(self, PLAN_BASE_TABLES | PAGINATED_MASK, PLAN_BASE_TABLES, *code, scratch, error);
}

static bool validate_rows(const struct plan *self, mask admitted, struct u8_list code, struct plan_error *error) {
    struct jump_checks *scratch = NEW(struct jump_checks);
    // The base tables go first when all of them are admitted.
    if ((admitted & PLAN_BASE_TABLES) == PLAN_BASE_TABLES) {
        TRY(validate_tables(self, admitted, PLAN_BASE_TABLES, code, scratch, error));
        return validate_tables(self, admitted, ~PLAN_BASE_TABLES, code, scratch, error);
    }
    return validate_tables(self, admitted, ~(mask)0, code, scratch, error);
}

static bool validate_admitted(const struct plan *self, mask admitted, struct plan_error *error) {
    struct u8_list code = self->code;
    TRY(validate_header(self, ALL_MASK, error));
    TRY(validate_rows(self, admitted, code, error));
    TRY(plan_validate_base_semantics_in(self, &code, error));
    if (admitted & REFUSAL_MASK) TRY(plan_validate_refusals(self, error));
    if (admitted & LIVE_MASK) TRY(plan_validate_lives(self, error));
    if (admitted & TIMEOUT_MASK) TRY(plan_validate_timeouts(self, error));
    if (admitted & DEFAULT_MASK) TRY(plan_validate_field_defaults(self, error));
    if (admitted & FUNCTION_MASK) TRY(plan_validate_functions_in(self, &code, error));
    TRY(plan_validate_send_keys_in(self, &code, error));
    if (admitted & FAILURE_MASK) TRY(plan_validate_mutation_failures(self, error));
    if (admitted & PAGINATED_MASK) TRY(plan_validate_resource_pages_in(self, &code, error));
    if (admitted & (COMPONENT_MASK | FRAMES_MASK)) TRY(plan_validate_components(self, error));
    return true;
}

static bool decode(struct u8_list bytes, mask admitted, struct slice snapshot, bool terminal, struct plan *out,
                   struct plan_error *error) {
    struct plan plan = {};
    TRY(read_tables(bytes, admitted, false, snapshot, terminal, &plan, error));
    TRY(validate_admitted(&plan, admitted, error));
    *out = plan;
    return true;
}
// Reads and validates a whole plan: every index, range, piece of code and of
// data is checked before the plan is given, and a failure names the row.
bool plan_decode(struct u8_list bytes, struct plan *out, struct plan_error *error) {
    return decode(bytes, ALL_MASK, (struct slice){}, false, out, error);
}
bool plan_decode_snapshot(struct u8_list bytes, struct slice kind, struct plan *out, struct plan_error *error) {
    if (!kind.length) FAIL((struct plan_error){.kind = PLAN_ERROR_WRONG_ENTRY});
    return decode(bytes, ALL_MASK, kind, false, out, error);
}
bool plan_decode_terminal(struct u8_list bytes, struct plan *out, struct plan_error *error) {
    return decode(bytes, ALL_MASK, (struct slice){}, true, out, error);
}
bool plan_validate(const struct plan *self, struct plan_error *error) {
    return validate_admitted(self, ALL_MASK, error);
}
bool plan_validate_admitted(const struct plan *self, unsigned __int128 admitted, struct plan_error *error) {
    return validate_admitted(self, admitted, error);
}
bool plan_decode_admitted(struct u8_list bytes, unsigned __int128 admitted, struct plan *out, struct plan_error *error) {
    return decode(bytes, admitted, (struct slice){}, false, out, error);
}

// ---- code --------------------------------------------------------------------------------------

#define FAULT(...)           \
    do {                     \
        *error = __VA_ARGS__; \
        return false;        \
    } while (0)

static struct code_error bad_index(size_t pc, struct slice table, uint32_t index) {
    return (struct code_error){.kind = CODE_ERROR_BAD_INDEX, .bad_index = {pc, table, index}};
}

// Checks what an index names beyond its table's length. `keyed` is the send
// whose key the instruction before made.
static bool check_index(const struct plan *self, enum opcode op, size_t pc, uint32_t index, bool pages,
                        struct u32_option *keyed, struct code_error *error) {
    if (op == OPCODE_CALL_ACTION_PROP
        && (!self->component_use_actions.count || !plan_component_action_prop(self, index).some))
        FAULT(bad_index(pc, TEXT("component_use_actions"), index));
    if (op == OPCODE_SEND || op == OPCODE_SEND_KEY || op == OPCODE_PENDING_KEY) {
        bool needed = plan_send_key_type(self, index).some;
        if (op == OPCODE_SEND) {
            struct u32_option made = *keyed;
            *keyed = (struct u32_option){};
            if (made.some != needed || (needed && made.value != index)) FAULT(bad_index(pc, TEXT("send_keys"), index));
        } else if (!needed)
            FAULT(bad_index(pc, TEXT("send_keys"), index));
        else if (op == OPCODE_SEND_KEY)
            *keyed = (struct u32_option){true, index};
    }
    if (opcode_layouts[op].pages && (!pages || !plan_pagination(self, index)))
        FAULT(bad_index(pc, TEXT("resource_pages"), index));
    return true;
}

// One body: whole instructions with valid operands, jumps that land forward on
// an instruction, and a return at the end.
static bool check_code(const struct plan *self, struct u8_list code, struct plan_code c, bool pages,
                       struct jump_checks *scratch, struct code_error *error) {
    if ((uint64_t)c.offset + c.len > code.count) FAULT((struct code_error){.kind = CODE_ERROR_TRUNCATED});
    if (!c.len) FAULT((struct code_error){.kind = CODE_ERROR_EMPTY});
    uint64_t key = (uint64_t)c.offset << 32 | c.len;
    size_t slot = (size_t)(key * 0x9e3779b97f4a7c15u >> 55);
    if (scratch->validated.at[slot] == key) return true;

    struct bytes_reader r = bytes_reader_new(SUBLIST(code, c.offset, c.offset + c.len));
    struct u32_option keyed = {};
    int last = -1;
    scratch->jumps.count = scratch->bodies.count = scratch->boundaries.count = 0;
    while (!bytes_reader_is_empty(&r)) {
        size_t pc = bytes_reader_position(&r);
        struct code_error truncated = {.kind = CODE_ERROR_TRUNCATED, .truncated = {pc}};
        struct plan_error ignored = {};
        uint8_t byte = 0;
        if (!bytes_reader_u8(&r, &byte, &ignored)) FAULT(truncated);
        if (byte >= COUNT_OF(opcode_layouts))
            FAULT((struct code_error){.kind = CODE_ERROR_UNKNOWN_OPCODE, .unknown_opcode = {pc, byte}});
        enum opcode op = (enum opcode)byte;
        if (op == OPCODE_COUNT_SCALARS && !self->scalar_counts.count) FAULT(bad_index(pc, TEXT("scalar_counts"), 0));
        if (keyed.some && op != OPCODE_SEND) FAULT(bad_index(pc, TEXT("send_keys"), keyed.value));
        for (size_t i = 0; i < opcode_layouts[op].count; ++i) {
            enum codec codec = opcode_layouts[op].operands[i].codec;
            uint8_t target = opcode_layouts[op].operands[i].target;
            uint32_t value = 0;
            if (codec == CODEC_U8 || codec == CODEC_ENUM) {
                uint8_t small = 0;
                if (!bytes_reader_u8(&r, &small, &ignored)) FAULT(truncated);
                if (codec == CODEC_ENUM && small >= target)
                    FAULT((struct code_error){.kind = CODE_ERROR_BAD_ENUM,
                                              .bad_enum = {pc, name_of(opcode_layouts[op].operands[i].name), small}});
            } else if (codec == CODEC_U16) {
                uint16_t small = 0;
                if (!bytes_reader_u16(&r, &small, &ignored)) FAULT(truncated);
            } else if (codec == CODEC_F64) {
                double number = 0;
                if (!bytes_reader_f64(&r, &number, &ignored)) FAULT(truncated);
                if (!isfinite(number)) FAULT((struct code_error){.kind = CODE_ERROR_NON_FINITE, .non_finite = {pc}});
            } else {
                if (!bytes_reader_u32(&r, &value, &ignored)) FAULT(truncated);
                bool body = op == OPCODE_MAP || op == OPCODE_FILTER;
                if (codec == CODEC_U32
                    && (body || op == OPCODE_JUMP || op == OPCODE_JUMP_IF_FALSE || op == OPCODE_JUMP_IF_NONE)) {
                    PUSH(&scratch->jumps, (struct size_u32_pair){pc, value});
                    if (body) PUSH(&scratch->bodies, (struct size_size_pair){pc, value});
                }
                if (codec == CODEC_STR && value >= self->strings.count) FAULT(bad_index(pc, TEXT("strings"), value));
                if (codec == CODEC_INDEX) {
                    if (value >= rows_of(self, target).count) FAULT(bad_index(pc, table_id_name(target), value));
                    TRY(check_index(self, op, pc, value, pages, &keyed, error));
                }
            }
        }
        last = op;
        // A branch must not enter the send after skipping its key.
        if (keyed.some || !scratch->jumps.count) continue;
        while (scratch->boundaries.count <= c.len / 64)
            PUSH(&scratch->boundaries, 0);
        size_t end = bytes_reader_position(&r);
        scratch->boundaries.at[end / 64] |= (uint64_t)1 << end % 64;
    }
    if (last != OPCODE_RETURN) FAULT((struct code_error){.kind = CODE_ERROR_NO_RETURN});
    EACH(jump, scratch->jumps) {
        size_t target = jump->second;
        if (target <= jump->first || target > c.len || !(scratch->boundaries.at[target / 64] >> target % 64 & 1))
            FAULT((struct code_error){.kind = CODE_ERROR_BAD_JUMP, .bad_jump = {jump->first, jump->second}});
    }
    // No jump enters or leaves the body of a map or a filter.
    EACH(body, scratch->bodies)
        EACH(jump, scratch->jumps) {
            size_t target = jump->second;
            bool inside = body->first < jump->first && jump->first < body->second;
            if (inside ? target > body->second : body->first < target && target < body->second)
                FAULT((struct code_error){.kind = CODE_ERROR_BAD_JUMP, .bad_jump = {jump->first, jump->second}});
        }
    scratch->validated.at[slot] = key;
    return true;
}

bool plan_check_instructions_in_false(const struct plan *self, struct u8_list *code, struct plan_code c,
                                      struct jump_checks *scratch, struct code_error *error) {
    return check_code(self, *code, c, false, scratch, error);
}
bool plan_check_instructions_in_true(const struct plan *self, struct u8_list *code, struct plan_code c,
                                     struct jump_checks *scratch, struct code_error *error) {
    return check_code(self, *code, c, true, scratch, error);
}
bool plan_check_ordinary_code_in(const struct plan *self, struct u8_list *code, struct plan_code c,
                                 struct jump_checks *scratch, struct code_error *error) {
    return check_code(self, *code, c, false, scratch, error);
}
bool plan_check_paged_code_in(const struct plan *self, struct u8_list *code, struct plan_code c, struct jump_checks *scratch,
                              struct code_error *error) {
    return check_code(self, *code, c, true, scratch, error);
}
bool plan_check_code_in(const struct plan *self, struct u8_list *code, struct plan_code c, struct code_error *error) {
    return check_code(self, *code, c, true, NEW(struct jump_checks), error);
}

// ---- parts of a plan ---------------------------------------------------------------------------

struct slice plan_str(const struct plan *self, struct str_id id) {
    if (id.value >= self->strings.count) panic(format("string {} of {}", id.value, self->strings.count));
    return self->strings.at[id.value];
}
struct u8_list plan_code(const struct plan *self, struct plan_code c) {
    if ((uint64_t)c.offset + c.len > self->code.count) panic(format("code {}..+{} of {}", c.offset, c.len, self->code.count));
    return SUBLIST(self->code, c.offset, c.offset + c.len);
}
struct u8_list plan_bytes(const struct plan *self, struct bytes b) {
    if ((uint64_t)b.offset + b.len > self->data.count) panic(format("data {}..+{} of {}", b.offset, b.len, self->data.count));
    return SUBLIST(self->data, b.offset, b.offset + b.len);
}
