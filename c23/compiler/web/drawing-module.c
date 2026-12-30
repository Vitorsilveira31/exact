// web/src/drawing_module.rs (LLP 1172.011 E10)
#include "drawing-module.h"
#include "../base/file.h"

enum { I32 = 0x7f, I32_CONST = 0x41, WASM_END = 0x0b, GLOBAL_GET = 0x23 };

struct reader {
    struct slice bytes;
    uint32_t pos;
    bool invalid;
};

static struct slice take(struct reader *r, uint32_t n) {
    if (n > r->bytes.length - r->pos) {
        r->invalid = true;
        return (struct slice){};
    }
    uint32_t start = r->pos;
    r->pos += n;
    return slice_range(r->bytes, start, r->pos);
}

static uint8_t byte(struct reader *r) {
    if (r->pos == r->bytes.length) {
        r->invalid = true;
        return 0;
    }
    return (uint8_t)r->bytes.at[r->pos++];
}

// Read a ULEB32 or the two's-complement bits of an SLEB32, including padded encodings.
static uint32_t leb(struct reader *r, bool sign) {
    uint32_t value = 0;
    for (unsigned shift = 0; shift < 32; shift += 7) {
        uint8_t part = byte(r);
        value |= (uint32_t)(part & 0x7f) << shift;
        if (!(part & 0x80)) {
            if (sign && shift < 28 && (part & 0x40))
                value |= UINT32_MAX << (shift + 7);
            return value;
        }
    }
    r->invalid = true;
    return 0;
}

static uint32_t number(struct reader *r) {
    return leb(r, false);
}

static struct slice blob(struct reader *r) {
    uint32_t length = number(r);
    return take(r, length);
}

static uint8_t value_type(struct reader *r) {
    uint8_t kind = byte(r);
    if (kind == 0x63 || kind == 0x64) // ref null or ref with a heap type
        number(r);
    return kind;
}

static bool finished(const struct reader *r) {
    return !r->invalid && r->pos == r->bytes.length;
}

static bool refuse(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

// Check instruction types and stack depth without instantiating the module.
static bool validate(struct slice bytes, struct slice *error) {
    struct process command = {
        .words = LIST_OF(struct slice_list, TEXT("node"), TEXT("--input-type=commonjs"), TEXT("-e"),
                         TEXT("process.exitCode=WebAssembly.validate(require('node:fs').readFileSync(0))?0:1")),
        .input = {true, bytes},
        .output = PROCESS_DISCARDED,
        .errors = PROCESS_CAPTURED,
    };
    struct process_result result;
    struct file_error io;
    if (!process_run(&command, &result, &io))
        return refuse(error, format("cannot read drawer module: node: {}", io.text));
    if (result.code == 0)
        return true;
    struct slice detail = slice_trim(result.errors);
    return refuse(error, format("cannot read drawer module: {}",
                                detail.length ? detail : TEXT("invalid WebAssembly bytecode")));
}

struct exported {
    bool present;
    uint8_t kind;
    uint32_t index;
};

struct initializer {
    struct u32_option value;
    bool constant;
};
LIST(initializers, struct initializer);

struct drawer {
    uint64_t pages, data_end;
    bool memory;
    struct slice_option signature;
    struct u32_option layout_id;
    struct u32_list types, functions, stack;
    struct initializers globals;
    struct exported layout, run, rgba, memory_export, heap;
    struct builder served;
};

static bool fixed_memory(const struct drawer *module, struct slice *error) {
    return refuse(error, format("use one fixed memory of {} pages as declared in memory_pages", module->pages));
}

static bool all_i32(struct reader *r, uint32_t count) {
    bool ok = true;
    for (uint32_t i = 0; i < count && !r->invalid; ++i)
        ok &= value_type(r) == I32;
    return ok;
}

// The worker accepts only functions taking i32 values and returning a single i32.
static bool read_types(struct drawer *module, struct reader *section, struct slice *error) {
    uint32_t count = number(section);
    for (uint32_t i = 0; i < count && !section->invalid; ++i) {
        uint8_t form = byte(section);
        if (form == 0x4e && number(section) == 1) // one-type recursive group
            form = byte(section);
        if (form == 0x4f && number(section) == 0) // final, no supertype
            form = byte(section);
        if (form != 0x60)
            return refuse(error, TEXT("cannot read drawer module: expected a function type"));
        uint32_t params = number(section);
        bool ok = all_i32(section, params);
        uint32_t results = number(section);
        ok &= all_i32(section, results);
        PUSH(&module->types, ok && results == 1 ? params : UINT32_MAX);
    }
    return true;
}

static void read_exports(struct drawer *module, struct reader *section) {
    uint32_t count = number(section);
    for (uint32_t i = 0; i < count && !section->invalid; ++i) {
        struct slice name = blob(section);
        struct exported item = {.present = true, .kind = byte(section)};
        item.index = number(section);
        if (slice_is(name, "draw_layout"))
            module->layout = item;
        else if (slice_is(name, "draw_run"))
            module->run = item;
        else if (slice_is(name, "draw_rgba"))
            module->rgba = item;
        else if (slice_is(name, "memory"))
            module->memory_export = item;
        else if (slice_is(name, "__heap_base"))
            module->heap = item;
    }
}

static bool function_type(const struct drawer *module, struct exported item, uint32_t params) {
    return item.present && item.kind == 0 && item.index < module->functions.count
        && module->functions.at[item.index] == params;
}

static void read_code(struct drawer *module, struct reader *section) {
    uint32_t count = number(section);
    for (uint32_t i = 0; i < count && !section->invalid; ++i) {
        struct reader body = {.bytes = blob(section)};
        if (!module->layout.present || module->layout.kind != 0 || module->layout.index != i)
            continue;
        uint32_t locals = number(&body);
        for (uint32_t j = 0; j < locals && !body.invalid; ++j) {
            number(&body);
            value_type(&body);
        }
        if (byte(&body) == I32_CONST) {
            uint32_t value = leb(&body, true);
            if (byte(&body) == WASM_END && finished(&body))
                module->layout_id = (struct u32_option){true, value};
        }
    }
}

// Data offsets allow arithmetic on earlier immutable globals. The heap base and
// layout id have the stricter ABI of a single i32.const instruction.
static struct initializer initializer(struct drawer *module, struct reader *r) {
    struct u32_list *stack = &module->stack;
    stack->count = 0;
    bool known = true, literal = false;
    uint32_t start = r->pos;
    while (!r->invalid) {
        uint8_t op = byte(r);
        switch (op) {
        case WASM_END:
            if (known && stack->count == 1)
                return (struct initializer){{true, stack->at[0]}, literal};
            return (struct initializer){};
        case I32_CONST:
            literal = r->pos == start + 1;
            PUSH(stack, leb(r, true));
            break;
        case GLOBAL_GET: {
            uint32_t index = number(r);
            if (index >= module->globals.count || !module->globals.at[index].value.some)
                known = false;
            else
                PUSH(stack, module->globals.at[index].value.value);
            literal = false;
            break;
        }
        case 0x6a: // i32.add, i32.sub, i32.mul wrap at 32 bits.
        case 0x6b:
        case 0x6c:
            if (known && stack->count >= 2) {
                uint32_t right = stack->at[--stack->count];
                uint32_t *left = &stack->at[stack->count - 1];
                *left = op == 0x6a ? *left + right : op == 0x6b ? *left - right : *left * right;
            } else {
                known = false;
            }
            literal = false;
            break;
        case 0x42: // i64.const
        case 0xd0: // ref.null
        case 0xd2: // ref.func
            while (byte(r) & 0x80) {}
            known = false;
            break;
        case 0x43: // f32.const
        case 0x44: // f64.const
            take(r, op == 0x43 ? 4 : 8);
            known = false;
            break;
        case 0xfd: // v128.const
            if (number(r) != 12)
                r->invalid = true;
            take(r, 16);
            known = false;
            break;
        case 0x7c: // i64.add, i64.sub, i64.mul
        case 0x7d:
        case 0x7e:
            known = false;
            break;
        default:
            r->invalid = true;
            break;
        }
    }
    return (struct initializer){};
}

static void read_globals(struct drawer *module, struct reader *section) {
    uint32_t count = number(section);
    for (uint32_t i = 0; i < count && !section->invalid; ++i) {
        uint8_t type = value_type(section);
        uint8_t flags = byte(section);
        struct initializer value = initializer(module, section);
        if (type != I32 || (flags & 1))
            value.value.some = false;
        if (flags)
            value.constant = false;
        PUSH(&module->globals, value);
    }
}

static bool read_data(struct drawer *module, struct reader *section, struct slice *error) {
    uint32_t count = number(section);
    for (uint32_t i = 0; i < count && !section->invalid; ++i) {
        uint32_t mode = number(section);
        if (mode == 1) {
            blob(section);
            continue;
        }
        if (mode == 2)
            number(section); // memory index
        struct initializer offset = initializer(module, section);
        if (!offset.value.some)
            return refuse(error, TEXT("use a statically known i32 offset for each active data segment"));
        uint64_t end = (uint64_t)offset.value.value + blob(section).length;
        if (module->data_end < end)
            module->data_end = end;
    }
    return true;
}

static bool read_section(struct drawer *module, uint8_t kind, struct reader *section, struct slice *error) {
    switch (kind) {
    case 0: {
        struct slice name = blob(section);
        if (!valid_utf8(name.at, name.length))
            return refuse(error, TEXT("cannot read drawer module: invalid custom section name"));
        if (slice_equal(name, DRAWING_LAYOUT_SECTION)) {
            if (module->signature.some)
                return refuse(error, TEXT("module has more than one layout signature"));
            module->signature = (struct slice_option){true, slice_from(section->bytes, section->pos)};
        }
        section->pos = section->bytes.length;
        break;
    }
    case 1:
        TRY(read_types(module, section, error));
        break;
    case 2:
        if (number(section)) {
            struct slice path = blob(section);
            struct slice name = blob(section);
            if (byte(section) == 2)
                return fixed_memory(module, error);
            return refuse(error, format("remove import `{}::{}`; the drawer uses no imports", path, name));
        }
        break;
    case 3: {
        uint32_t count = number(section);
        for (uint32_t i = 0; i < count && !section->invalid; ++i) {
            uint32_t type = number(section);
            if (type >= module->types.count)
                return refuse(error, TEXT("cannot read drawer module: unknown function type"));
            PUSH(&module->functions, module->types.at[type]);
        }
        break;
    }
    case 5:
        // A limits flag of 1 means 32-bit, unshared, default page size and an explicit maximum.
        if (module->memory || number(section) != 1 || byte(section) != 1 ||
            number(section) != module->pages || number(section) != module->pages)
            return fixed_memory(module, error);
        module->memory = true;
        break;
    case 6:
        read_globals(module, section);
        break;
    case 7:
        read_exports(module, section);
        break;
    case 8:
        return refuse(error, TEXT("remove the Wasm start section; initialize the drawer in its drawing function"));
    case 10:
        read_code(module, section);
        break;
    case 11:
        TRY(read_data(module, section, error));
        break;
    default:
        section->pos = section->bytes.length;
        break;
    }
    return finished(section) || refuse(error, TEXT("cannot read drawer module: invalid section encoding"));
}

static bool check_exports(const struct drawer *module, const struct drawing_layout *layout,
                          struct slice *error) {
    const struct slice constant = TEXT("export draw_layout as a constant function () -> i32");
    if (!module->memory)
        return fixed_memory(module, error);
    if (!module->signature.some)
        return refuse(error, TEXT("layout signature: call has a checked signature, module has none; rebuild the drawer"));
    if (!function_type(module, module->layout, 0))
        return refuse(error, constant);
    if (module->rgba.present) {
        if (module->run.present)
            return refuse(error, TEXT("choose one output export, draw_run or draw_rgba"));
        if (!function_type(module, module->rgba, 4))
            return refuse(error, TEXT("export draw_rgba as (i32, i32, i32, i32) -> i32"));
    } else if (!function_type(module, module->run, 3)) {
        return refuse(error, TEXT("export draw_run as (i32, i32, i32) -> i32"));
    }
    if (module->memory_export.kind != 2 || module->memory_export.index != 0)
        return refuse(error, TEXT("export the fixed memory as memory"));
    const struct slice heap = TEXT("export __heap_base as an immutable i32 global at a positive address aligned to 8 bytes");
    if (module->heap.kind != 3 || module->heap.index >= module->globals.count)
        return refuse(error, heap);
    struct initializer address = module->globals.at[module->heap.index];
    uint64_t base = address.value.value;
    if (!address.constant || !address.value.some || base < 8 || base > INT32_MAX || base % 8)
        return refuse(error, heap);
    if (base < module->data_end)
        return refuse(error, format("__heap_base at byte {} is below the active data end at byte {}; "
                                    "move the heap base to or beyond the end of initialized data",
                                    base, module->data_end));
    uint64_t bytes = module->pages * 65536;
    uint64_t available = bytes > base ? bytes - base : 0;
    uint64_t needed = (uint64_t)drawing_layout_fixed_bytes(layout) + (module->rgba.present ? 4 : 120);
    if (available < needed)
        return refuse(error, format("the drawer needs {} bytes for one call, {} available after __heap_base; "
                                    "increase the fixed memory or lower the heap base", needed, available));
    if (!module->layout_id.some)
        return refuse(error, constant);
    return drawing_layout_verify(layout, module->signature.value, module->layout_id.value, error);
}

bool web_drawing_module_check(struct slice bytes, uint64_t pages, const struct drawing_layout *layout,
                              struct web_drawing_module *out, struct slice *error) {
    if (!slice_starts(bytes, TEXT("\0asm\1\0\0\0")))
        return refuse(error, TEXT("needs a WebAssembly module"));
    TRY(validate(bytes, error));
    struct drawer module = {.pages = pages};
    struct reader reader = {.bytes = bytes, .pos = 8};
    uint32_t start = 0;
    while (reader.pos < bytes.length) {
        uint32_t before = reader.pos;
        uint8_t kind = byte(&reader);
        struct reader section = {.bytes = blob(&reader)};
        if (reader.invalid)
            return refuse(error, TEXT("cannot read drawer module: truncated section"));
        TRY(read_section(&module, kind, &section, error));
        if (kind == 0) {
            put(&module.served, slice_range(bytes, start, before));
            start = reader.pos;
        }
    }
    TRY(check_exports(&module, layout, error));
    put(&module.served, slice_from(bytes, start));
    *out = (struct web_drawing_module){built(&module.served), module.rgba.present};
    return true;
}
