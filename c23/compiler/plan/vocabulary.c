// What the plan's tables name: the enumerations, the library's functions, the
// instructions, and the rows by their identifiers. tables.c makes the data from
// plan/tables/format.json.
#include "plan.h"

static struct slice name_of(const char *text) {
    return (struct slice){text, (uint32_t)strlen(text)};
}
#define COUNT_OF(array) (sizeof(array) / sizeof *(array))

// ---- enumerations ------------------------------------------------------------------------------

// Each value's name is at its number, which is the byte a plan carries.
#define ENUMERATION(type, ...)                                                                     \
    static const char *const type##_names[] = {__VA_ARGS__};                                       \
    struct slice type##_name(enum type self) {                                                     \
        return name_of(type##_names[self]);                                                        \
    }                                                                                              \
    struct type##_option type##_from_wire(uint8_t v) {                                             \
        if (v < COUNT_OF(type##_names)) return (struct type##_option){true, (enum type)v};         \
        return (struct type##_option){};                                                           \
    }                                                                                              \
    struct type##_option type##_from_name(struct slice s) {                                        \
        for (size_t i = 0; i < COUNT_OF(type##_names); ++i)                                        \
            if (slice_is(s, type##_names[i])) return (struct type##_option){true, (enum type)i};   \
        return (struct type##_option){};                                                           \
    }

// What the compiler passes after the arguments that a call writes.
enum supplied : uint8_t { SUPPLIES_NOTHING, SUPPLIES_LOCALE, SUPPLIES_PLATFORM, SUPPLIES_PAGE };
enum taken : uint8_t { TAKES_BOOL, TAKES_NUMBER, TAKES_STRING, TAKES_NUMBER_OR_STRING, TAKES_ROUTER, TAKES_ENTRY, TAKES_NUMBERS, TAKES_STRINGS };
enum given : uint8_t {
    GIVES_NOTHING_FIXED, // the result depends on more than the arguments' kinds
    GIVES_BOOL,
    GIVES_NUMBER,
    GIVES_STRING,
    GIVES_ROUTER,
    GIVES_ENTRY,
    GIVES_ENTRIES,
    GIVES_GRAPHEMES,
    GIVES_NUMBERS,
    GIVES_STRINGS,
    GIVES_NUMBER_OPTION,
    GIVES_STRING_OPTION,
};
struct call_layout {
    uint8_t count;
    enum supplied supplied;
    struct slice *params;
    struct slice returns;
    uint8_t default_count;
    struct stdlib_default *defaults;
    enum given given;
    enum taken takes[8];
};
struct instruction_layout {
    bool pages; // reads the table of resource pages
    uint8_t count;
    struct generated_operand *operands;
};
#include "plan-tables.h"

// ---- the library's functions -------------------------------------------------------------------

struct slice_list stdlib_params(enum stdlib self) {
    const struct call_layout *call = &call_layouts[self];
    return (struct slice_list){call->params, call->count, call->count};
}
struct slice stdlib_returns(enum stdlib self) {
    return call_layouts[self].returns;
}
bool stdlib_localized(enum stdlib self) {
    return call_layouts[self].supplied == SUPPLIES_LOCALE;
}
bool stdlib_platform(enum stdlib self) {
    return call_layouts[self].supplied == SUPPLIES_PLATFORM;
}
bool stdlib_paged(enum stdlib self) {
    return call_layouts[self].supplied == SUPPLIES_PAGE;
}
size_t stdlib_arity(enum stdlib self) {
    return (size_t)call_layouts[self].count + (call_layouts[self].supplied != SUPPLIES_NOTHING);
}
struct stdlib_default_list stdlib_defaults(enum stdlib self) {
    const struct call_layout *call = &call_layouts[self];
    return (struct stdlib_default_list){call->defaults, call->default_count, call->default_count};
}
size_t stdlib_min_arity(enum stdlib self) {
    return (size_t)call_layouts[self].count - call_layouts[self].default_count;
}
struct stdlib_default_list stdlib_omitted(enum stdlib self, size_t given) {
    struct stdlib_default_list defaults = stdlib_defaults(self);
    size_t written = given + defaults.count, declared = call_layouts[self].count;
    size_t skipped = written > declared ? written - declared : 0;
    return SUBLIST(defaults, skipped < defaults.count ? skipped : defaults.count, defaults.count);
}

static bool same_shape(struct detail a, struct detail_option b) {
    return b.some && detail_equal(a, b.value);
}
static bool list_of(struct type_kind_detail_pair value, enum type_kind item) {
    return value.first == TYPE_KIND_LIST
           && (value.second.kind == DETAIL_EMPTY || (value.second.kind == DETAIL_SCALAR && value.second.scalar == item));
}
static bool takes(enum taken taken, const struct plan *plan, struct type_kind_detail_pair value) {
    switch (taken) {
    case TAKES_BOOL:
        return value.first == TYPE_KIND_BOOL;
    case TAKES_NUMBER:
        return value.first == TYPE_KIND_NUMBER;
    case TAKES_STRING:
        return value.first == TYPE_KIND_STRING;
    case TAKES_NUMBER_OR_STRING:
        return value.first == TYPE_KIND_NUMBER || value.first == TYPE_KIND_STRING;
    case TAKES_ROUTER:
        return value.first == TYPE_KIND_RECORD && same_shape(value.second, stack_router(plan));
    case TAKES_ENTRY:
        return value.first == TYPE_KIND_RECORD && same_shape(value.second, stack_entry(plan));
    case TAKES_NUMBERS:
        return list_of(value, TYPE_KIND_NUMBER);
    case TAKES_STRINGS:
        return list_of(value, TYPE_KIND_STRING);
    }
    return false;
}

// The result of a call whose result depends only on the kinds of its
// arguments. `pop` gives them from the last to the first.
struct type_kind_detail_pair_option stdlib_fixed_result(enum stdlib self, const struct plan *plan,
                                                        struct type_kind_detail_pair_option (*pop)(void *context),
                                                        void *context) {
    const struct call_layout *call = &call_layouts[self];
    struct type_kind_detail_pair_option none = {}, given = {.some = true};
    if (call->given == GIVES_NOTHING_FIXED) return none;
    // The last argument may be one that the compiler supplies, a string.
    for (size_t i = stdlib_arity(self); i-- > 0;) {
        struct type_kind_detail_pair_option value = pop(context);
        if (!value.some || !takes(i < call->count ? call->takes[i] : TAKES_STRING, plan, value.value)) return none;
    }
    static const enum type_kind kinds[] = {
        [GIVES_BOOL] = TYPE_KIND_BOOL,           [GIVES_NUMBER] = TYPE_KIND_NUMBER,
        [GIVES_STRING] = TYPE_KIND_STRING,       [GIVES_ROUTER] = TYPE_KIND_RECORD,
        [GIVES_ENTRY] = TYPE_KIND_RECORD,        [GIVES_ENTRIES] = TYPE_KIND_LIST,
        [GIVES_GRAPHEMES] = TYPE_KIND_LIST,      [GIVES_NUMBERS] = TYPE_KIND_LIST,
        [GIVES_STRINGS] = TYPE_KIND_LIST,        [GIVES_NUMBER_OPTION] = TYPE_KIND_OPTION,
        [GIVES_STRING_OPTION] = TYPE_KIND_OPTION};
    given.value.first = kinds[call->given];
    struct detail_option shape = {true, {.kind = DETAIL_PLAIN}};
    switch (call->given) {
    case GIVES_NOTHING_FIXED:
    case GIVES_BOOL:
    case GIVES_NUMBER:
    case GIVES_STRING:
        break;
    case GIVES_ROUTER:
        shape = stack_router(plan);
        break;
    case GIVES_ENTRY:
    case GIVES_ENTRIES:
        shape = stack_entry(plan);
        break;
    case GIVES_GRAPHEMES:
        shape = stack_grapheme(plan);
        break;
    case GIVES_NUMBERS:
    case GIVES_NUMBER_OPTION:
        shape.value = (struct detail){.kind = DETAIL_SCALAR, .scalar = TYPE_KIND_NUMBER};
        break;
    case GIVES_STRINGS:
    case GIVES_STRING_OPTION:
        shape.value = (struct detail){.kind = DETAIL_SCALAR, .scalar = TYPE_KIND_STRING};
        break;
    }
    if (!shape.some) return none;
    given.value.second = shape.value;
    return given;
}

// ---- instructions ------------------------------------------------------------------------------

void opcode_debug(struct builder *b, enum opcode self) {
    put(b, opcode_name(self));
}
bool opcode_requires_pages(enum opcode self) {
    return instruction_layouts[self].pages;
}
struct generated_operand_list opcode_operands(enum opcode self) {
    const struct instruction_layout *op = &instruction_layouts[self];
    return (struct generated_operand_list){op->operands, op->count, op->count};
}

// ---- rows --------------------------------------------------------------------------------------

[[noreturn]] static void beyond(const char *table, uint32_t id, uint32_t count) {
    panic(format("row {} of {} in `{}`", id, count, table));
}
static struct u32_list ids_of(uint32_t start, uint32_t count) {
    struct u32_list ids = {allocate((size_t)count * sizeof(uint32_t)), count, count};
    for (uint32_t i = 0; i < count; ++i)
        ids.at[i] = start + i;
    return ids;
}

#define ROW(rows, row)                                                                             \
    const struct rows##_row *plan_##row(const struct plan *self, uint32_t id) {                    \
        if (id >= self->rows.count) beyond(#rows, id, self->rows.count);                           \
        return &self->rows.at[id];                                                                 \
    }
#define RANGE(rows)                                                                                \
    struct u32_list rows##_range_iter(struct rows##_range self) {                                  \
        return ids_of(self.start, self.len);                                                       \
    }                                                                                              \
    bool rows##_range_is_empty(struct rows##_range self) {                                         \
        return !self.len;                                                                          \
    }
#undef ENUMERATION
#include "plan-tables.h"

struct nodes_row plan_node(const struct plan *self, uint32_t id) {
    if (id >= self->nodes.count) beyond("nodes", id, self->nodes.count);
    return self->nodes.at[id];
}
struct bindings_row plan_binding(const struct plan *self, uint32_t id) {
    if (id >= self->bindings.count) beyond("bindings", id, self->bindings.count);
    return self->bindings.at[id];
}
