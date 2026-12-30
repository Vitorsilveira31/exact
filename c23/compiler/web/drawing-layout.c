// web/src/drawing_layout.rs
#include "drawing-layout.h"
#include "output.h"
#include "../base/outside.h"

enum { frame_bytes = 24, layout_version = 3 };
enum writer { DRAW_NUMBER, DRAW_TEXT, DRAW_BOOLEAN, DRAW_LIST, DRAW_RECORD, DRAW_UNSUPPORTED };
static const struct slice writer_names[] = {
    TEXT("number"), TEXT("text"), TEXT("boolean"), TEXT("list"), TEXT("record"),
};

struct drawing_layout {
    struct surface_type_list args;
    uint32_t fixed_bytes;
};

static bool refuse(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static enum writer writer_of(const struct surface_type *type) {
    switch (type->kind) {
    case SURFACE_TYPE_BOOL:
        return DRAW_BOOLEAN;
    case SURFACE_TYPE_STRING:
    case SURFACE_TYPE_ENUM:
        return DRAW_TEXT;
    case SURFACE_TYPE_NUMBER:
        return DRAW_NUMBER;
    case SURFACE_TYPE_LIST:
        return DRAW_LIST;
    case SURFACE_TYPE_RECORD:
        return DRAW_RECORD;
    default:
        return DRAW_UNSUPPORTED;
    }
}

static struct slice kind(const struct surface_type *type) {
    switch (type->kind) {
    case SURFACE_TYPE_BOOL:
        return TEXT("bool");
    case SURFACE_TYPE_STRING:
        return TEXT("string");
    case SURFACE_TYPE_ENUM:
        return TEXT("enum");
    default:
        return writer_names[writer_of(type)];
    }
}

static struct slice unsupported(const struct surface_type *type) {
    switch (type->kind) {
    case SURFACE_TYPE_OPTION:
        return TEXT("option");
    case SURFACE_TYPE_NESTED_RECORD:
        return TEXT("nested record");
    case SURFACE_TYPE_NESTED_LIST:
        return TEXT("nested list");
    case SURFACE_TYPE_UNIT:
        return TEXT("unit");
    case SURFACE_TYPE_ACTION:
        return TEXT("action reference");
    case SURFACE_TYPE_UNKNOWN:
        return TEXT("unknown type");
    default:
        return TEXT("expected number, string, bool, list or flat record");
    }
}

static uint32_t shape_size(const struct surface_type *type) {
    return type->kind == SURFACE_TYPE_RECORD ? 8 * type->record.count : 8;
}

static struct slice rust_field(struct slice name) {
    return slice_replace(name, TEXT("-"), TEXT("_"));
}

// Lists carry a span in the fixed frame. Their elements and record fields must have a fixed stride.
static bool check_type(const struct surface_type *type, struct slice at, bool item, uint32_t *writers,
                       struct slice *error) {
    enum writer writer = writer_of(type);
    if (writer == DRAW_UNSUPPORTED)
        return refuse(error, format("{} refuses {}", at, unsupported(type)));
    *writers |= 1u << writer;
    if (writer == DRAW_LIST) {
        if (item)
            return refuse(error, format("{} refuses nested list", at));
        return check_type(type->list, format("{}[]", at), true, writers, error);
    }
    if (writer != DRAW_RECORD)
        return true;
    if (!type->record.count)
        return refuse(error, format("{} refuses empty record", at));
    struct slice_slice_map mapped = {};
    EACH (field, type->record) {
        struct slice name = field->first;
        struct slice key = rust_field(name);
        if (slice_in(key, "_", "self", "Self", "super", "crate"))
            return refuse(error, format("{}.{} cannot be a raw Rust identifier", at, name));
        struct slice *other = slice_slice_map_get(mapped, key);
        if (other)
            return refuse(error, format("{}: fields `{}` and `{}` both map to Rust field `{}`",
                                        at, *other, name, key));
        slice_slice_map_put(&mapped, key, name);
        enum writer scalar = writer_of(&field->second);
        if (scalar >= DRAW_LIST) {
            struct slice why = !item && field->second.kind == SURFACE_TYPE_NESTED_LIST
                                   ? TEXT("list in a record") : unsupported(&field->second);
            return refuse(error, format("{}.{} refuses {}", at, name, why));
        }
        *writers |= 1u << scalar;
    }
    return true;
}

static struct slice enum_words(struct slice_list words) {
    struct slice_list quoted = {};
    EACH (word, words)
        PUSH(&quoted, format("{:?}", *word));
    return format("[{}]", slice_join(quoted, TEXT(", ")));
}

static bool compare_type(const struct surface_type *a, const struct surface_type *b, struct slice at,
                         struct slice other, struct slice *error) {
    if (a->kind != b->kind)
        return refuse(error, format("{}: call type {}, {} type {}", at, kind(a), other, kind(b)));
    if (a->kind == SURFACE_TYPE_LIST)
        return compare_type(a->list, b->list, format("{}[]", at), other, error);
    if (a->kind == SURFACE_TYPE_ENUM && !slice_list_equal(a->enum_, b->enum_))
        return refuse(error, format("{}: call enum {}, {} enum {}", at, enum_words(a->enum_), other,
                                    enum_words(b->enum_)));
    if (a->kind != SURFACE_TYPE_RECORD)
        return true;
    for (uint32_t i = 0; i < a->record.count; i++) {
        const struct slice_surface_type_pair *left = &a->record.at[i];
        if (i == b->record.count)
            return refuse(error, format("{}.{}: call field `{}`, {} has no field", at, left->first,
                                        left->first, other));
        const struct slice_surface_type_pair *right = &b->record.at[i];
        if (!slice_equal(left->first, right->first))
            return refuse(error, format("{}.{}: call field `{}`, {} field `{}`", at, right->first,
                                        left->first, other, right->first));
        TRY(compare_type(&left->second, &right->second, format("{}.{}", at, left->first), other, error));
    }
    if (b->record.count > a->record.count) {
        struct slice name = b->record.at[a->record.count].first;
        return refuse(error, format("{}.{}: call has no field, {} field `{}`", at, name, other, name));
    }
    return true;
}

static bool compare_args(struct surface_type_list a, struct surface_type_list b, struct slice other,
                         struct slice *error) {
    uint32_t count = a.count < b.count ? a.count : b.count;
    for (uint32_t i = 0; i < count; i++)
        TRY(compare_type(&a.at[i], &b.at[i], format("argument {}", i + 1), other, error));
    if (a.count != b.count)
        return refuse(error, format("argument {}: call has {} arguments, {} has {}", count + 1, a.count,
                                    other, b.count));
    return true;
}

static bool read_call(const struct surfaces_row *surface, const struct sites *sites, uint32_t id,
                      struct drawing_layout **out, uint32_t *writers, struct slice *error) {
    if (surface->mode == SURFACE_ARGS_MODE_NAMED && surface->args.len)
        return refuse(error, TEXT("use positional surface arguments"));
    const struct surface_type_list *args = sites && sites->surface_signatures.some
        ? u32_surface_type_list_map_get(sites->surface_signatures.value, id) : nullptr;
    if (!args || args->count != surface->args.len)
        return refuse(error, TEXT("missing a checked Contract signature"));
    uint64_t fixed = frame_bytes;
    for (uint32_t i = 0; i < args->count; i++) {
        TRY(check_type(&args->at[i], format("argument {}", i + 1), false, writers, error));
        fixed += shape_size(&args->at[i]);
    }
    if (fixed > UINT32_MAX)
        return refuse(error, TEXT("fixed arguments exceed the drawer address space"));
    if (*out)
        return compare_args(*args, (*out)->args, TEXT("first call"), error);
    *out = BOX((struct drawing_layout){*args, (uint32_t)fixed});
    return true;
}

bool drawing_layout_select(const struct plan *plan, const struct sites *sites, const struct json *rows,
                           struct drawing_layouts *layouts, uint32_t *writers, struct slice *error) {
    if (!rows || rows->kind != JSON_OBJECT)
        return refuse(error, TEXT("web_drawers needs an object keyed by surface name"));
    *layouts = (struct drawing_layouts){};
    *writers = 1u << DRAW_NUMBER;
    struct drawing_layout **selected = allocate(rows->object.count * sizeof(*selected));
    for (uint32_t id = 0; id < plan->surfaces.count; id++) {
        const struct surfaces_row *surface = plan_surface(plan, id);
        struct slice name = plan_str(plan, surface->name);
        uint32_t index = sorted_find(rows->object.at, rows->object.count, sizeof *rows->object.at,
                                     &name, slice_order);
        if (index != NONE && !read_call(surface, sites, id, &selected[index], writers, error))
            return refuse(error, format("Drawer {}: {}", name, *error));
    }
    for (uint32_t i = 0; i < rows->object.count; i++)
        if (selected[i])
            PUSH(layouts, {rows->object.at[i].key, selected[i]});
    return true;
}

bool drawing_layout_from_contract(struct slice entry, struct slice name, struct drawing_layout **out,
                                  struct slice *error) {
    struct slice directory;
    struct port_compiled compiled = {};
    TRY(web_compile_publication(entry, &compiled, &directory, error));
    struct drawing_layouts layouts = {};
    uint32_t writers;
    struct json rows = OBJECT({name, json_null()});
    TRY(drawing_layout_select(&compiled.ordinary.first, compiled.ordinary.second.sites, &rows,
                              &layouts, &writers, error));
    if (!layouts.count)
        return refuse(error, format("Drawer {}: no surface call in {}", name, entry));
    *out = layouts.at[0].layout;
    return true;
}

uint32_t drawing_layout_fixed_bytes(const struct drawing_layout *layout) {
    return layout->fixed_bytes;
}

static struct json scalar_json(const struct surface_type *type) {
    switch (type->kind) {
    case SURFACE_TYPE_NUMBER:
        return json_text(TEXT("Number"));
    case SURFACE_TYPE_BOOL:
        return json_text(TEXT("Boolean"));
    case SURFACE_TYPE_STRING:
        return json_text(TEXT("Text"));
    case SURFACE_TYPE_ENUM:
        return OBJECT({TEXT("Enum"), json_texts(type->enum_)});
    default:
        UNREACHABLE("checked drawer scalar");
    }
}

static struct json shape_json(const struct surface_type *type) {
    if (type->kind == SURFACE_TYPE_LIST)
        return OBJECT({TEXT("List"), shape_json(type->list)});
    if (type->kind == SURFACE_TYPE_RECORD) {
        struct json_list fields = {};
        EACH (field, type->record)
            PUSH(&fields, JSON_LIST(json_text(field->first), scalar_json(&field->second)));
        return OBJECT({TEXT("Record"), json_array(fields)});
    }
    return OBJECT({TEXT("Scalar"), scalar_json(type)});
}

static struct slice descriptor(const struct drawing_layout *layout) {
    struct json_list args = {};
    EACH (arg, layout->args)
        PUSH(&args, shape_json(arg));
    // The ABI hashes the struct members in declaration order.
    return format("{{\"version\":{},\"args\":{}}}", (uint32_t)layout_version, json_print(json_array(args)));
}

static uint32_t signature_id(struct slice bytes) {
    struct sha256 hash = sha256_start();
    sha256_add(&hash, TEXT("exact-rectangle-drawer\0"));
    sha256_add(&hash, bytes);
    struct u8_x32 digest = sha256_finish(&hash);
    uint32_t id = 0;
    for (unsigned i = 0; i < 4; i++)
        id |= (uint32_t)digest.at[i] << (i * 8);
    return id;
}

static bool parse_scalar(struct json value, struct surface_type *out) {
    if (value.kind == JSON_STRING) {
        if (slice_is(value.string, "Number"))
            out->kind = SURFACE_TYPE_NUMBER;
        else if (slice_is(value.string, "Text"))
            out->kind = SURFACE_TYPE_STRING;
        else if (slice_is(value.string, "Boolean"))
            out->kind = SURFACE_TYPE_BOOL;
        else
            return false;
        return true;
    }
    if (value.kind != JSON_OBJECT || value.object.count != 1)
        return false;
    struct json words = json_member(&value, TEXT("Enum"));
    if (words.kind != JSON_ARRAY)
        return false;
    out->kind = SURFACE_TYPE_ENUM;
    EACH (word, words.array) {
        if (word->kind != JSON_STRING)
            return false;
        PUSH(&out->enum_, word->string);
    }
    return true;
}

static bool parse_shape(struct json value, struct surface_type *out) {
    if (value.kind != JSON_OBJECT || value.object.count != 1)
        return false;
    struct slice tag = value.object.at[0].key;
    struct json data = value.object.at[0].value;
    if (slice_is(tag, "Scalar"))
        return parse_scalar(data, out);
    if (slice_is(tag, "List")) {
        if (data.kind == JSON_ARRAY && data.array.count == 2)
            data = data.array.at[0];
        out->kind = SURFACE_TYPE_LIST;
        out->list = NEW(struct surface_type);
        return parse_shape(data, out->list);
    }
    if (!slice_is(tag, "Record") || data.kind != JSON_ARRAY)
        return false;
    out->kind = SURFACE_TYPE_RECORD;
    EACH (field, data.array) {
        struct surface_type scalar = {};
        if (field->kind != JSON_ARRAY || field->array.count != 2 || field->array.at[0].kind != JSON_STRING
            || !parse_scalar(field->array.at[1], &scalar))
            return false;
        PUSH(&out->record, {field->array.at[0].string, scalar});
    }
    return true;
}

bool drawing_layout_verify(const struct drawing_layout *layout, struct slice signature, uint32_t id,
                           struct slice *error) {
    struct json data;
    struct slice issue = {};
    if (!json_parse(signature, &data, &issue))
        return refuse(error, format("cannot read the module's layout signature: {}", issue));
    struct json args = json_member(&data, TEXT("args"));
    uint64_t version;
    if (args.kind != JSON_ARRAY || !json_is_u64(json_get(&data, TEXT("version")), &version)
        || version > UINT32_MAX)
        return refuse(error, TEXT("cannot read the module's layout signature: expected version and args"));
    struct surface_type_list types = {};
    EACH (arg, args.array) {
        struct surface_type type = {};
        if (!parse_shape(*arg, &type))
            return refuse(error, format("cannot read the module's layout signature: argument {}", types.count + 1));
        PUSH(&types, type);
    }
    if (version != 2 && version != layout_version)
        return refuse(error, format("ABI version: call {}, module {}", (uint32_t)layout_version, version));
    TRY(compare_args(layout->args, types, TEXT("module"), error));
    // Version 2 included the list maximum. Its identifier covers the original bytes.
    uint32_t expected = signature_id(version == 2 ? signature : descriptor(layout));
    if (id != expected)
        return refuse(error, format("layout identifier: call {}, module {}", expected, id));
    return true;
}

struct slice drawing_writer_args(uint32_t writers) {
    struct slice_list selected = {};
    for (unsigned i = 0; i < DRAW_UNSUPPORTED; i++)
        if (writers & (1u << i))
            PUSH(&selected, writer_names[i]);
    return slice_join(selected, TEXT(","));
}

static void write_shape(struct builder *js, const struct surface_type *type, struct slice at, struct slice value) {
    if (type->kind == SURFACE_TYPE_LIST) {
        put_format(js, "list({},{},{},(at,row)=>{{", at, value, shape_size(type->list));
        write_shape(js, type->list, TEXT("at"), TEXT("row"));
        put(js, TEXT("});"));
    } else if (type->kind == SURFACE_TYPE_RECORD) {
        put_format(js, "record({},{});", value, type->record.count);
        for (uint32_t i = 0; i < type->record.count; i++) {
            const struct surface_type *scalar = &type->record.at[i].second;
            put_format(js, "{}({}+{},{}[{}]);", writer_names[writer_of(scalar)], at, i * 8, value, i);
        }
    } else {
        put_format(js, "{}({},{});", writer_names[writer_of(type)], at, value);
    }
}

struct slice drawing_layout_js(const struct drawing_layout *layout, struct slice arguments) {
    struct builder js = {};
    put_format(&js, "(args,box,scale)=>packDrawing({},({})=>{{number(0,box.width);"
                    "number(8,box.height);number(16,scale);", layout->fixed_bytes, arguments);
    uint32_t offset = frame_bytes;
    for (uint32_t i = 0; i < layout->args.count; i++) {
        const struct surface_type *arg = &layout->args.at[i];
        write_shape(&js, arg, format("{}", offset), format("args[{}]", i));
        offset += shape_size(arg);
    }
    put(&js, TEXT("})"));
    return built(&js);
}

void drawing_writers_emit(struct builder *js, uint32_t writers, struct slice arguments) {
    static const char pack[] = {
#embed "../../../web/src/drawing-pack.js"
    };
    if (writers & (1u << DRAW_TEXT))
        put(js, TEXT("const drawEncoder = new TextEncoder();\n"));
    put(js, (struct slice){pack, sizeof pack});
    if (writers & ((1u << DRAW_TEXT) | (1u << DRAW_LIST)))
        put(js, TEXT("    function span(at, start, length) {\n"
                     "        view.setUint32(at,start,true);\n"
                     "        view.setUint32(at+4,length,true);\n"
                     "    }\n"));
    if (writers & (1u << DRAW_TEXT))
        put(js, TEXT("    function text(at, s) {\n"
                     "        if (typeof s !== 'string') throw drawingShapeError('drawer string needs text');\n"
                     "        if (s.length > limit-end) throw new DrawingValueError('drawer arguments exceed 1 MiB');\n"
                     "        const bytes = drawEncoder.encode(s);\n"
                     "        const start = reserve((bytes.length+7)&~7);\n"
                     "        new Uint8Array(buffer,start,bytes.length).set(bytes);\n"
                     "        span(at,start,bytes.length);\n"
                     "    }\n"));
    if (writers & (1u << DRAW_BOOLEAN))
        put(js, TEXT("    function boolean(at, b) {\n"
                     "        if (typeof b !== 'boolean') throw drawingShapeError('drawer boolean needs true or false');\n"
                     "        view.setUint32(at,+b,true);\n"
                     "    }\n"));
    if (writers & (1u << DRAW_LIST))
        put(js, TEXT("    function list(at, rows, size, writeRow) {\n"
                     "        if (!Array.isArray(rows)) throw drawingShapeError('drawer list needs an array');\n"
                     "        const start = reserve(rows.length*size);\n"
                     "        span(at,start,rows.length);\n"
                     "        for (let i = 0; i < rows.length; i++) writeRow(start+i*size,rows[i]);\n"
                     "    }\n"));
    if (writers & (1u << DRAW_RECORD))
        put(js, TEXT("    function record(row, length) {\n"
                     "        if (!Array.isArray(row) || row.length !== length)\n"
                     "            throw drawingShapeError('drawer record differs from its declared field count');\n"
                     "    }\n"));
    put_format(js, "    reserve(fixed);\n    write({});\n    return buffer.slice(0,end);\n}}\n", arguments);
}

// The drawer crate includes these declarations at build time.
static struct slice rust_type(const struct surface_type *type, uint32_t index, struct builder *definitions) {
    switch (type->kind) {
    case SURFACE_TYPE_NUMBER:
        return TEXT("f64");
    case SURFACE_TYPE_STRING:
    case SURFACE_TYPE_ENUM:
        return TEXT("Text");
    case SURFACE_TYPE_BOOL:
        return TEXT("Boolean");
    case SURFACE_TYPE_LIST:
        return format("List<{}>", rust_type(type->list, index, definitions));
    case SURFACE_TYPE_RECORD: {
        struct slice row = format("Arg{}Row", index);
        put_format(definitions, "#[repr(C)]\n#[derive(Clone, Copy)]\n#[allow(non_snake_case)]\nstruct {} {{\n", row);
        EACH (field, type->record) {
            struct slice scalar = rust_type(&field->second, index, definitions);
            put_format(definitions, "    r#{}: {},\n", rust_field(field->first), scalar);
        }
        put(definitions, TEXT("}\n"));
        return row;
    }
    default:
        UNREACHABLE("checked drawer type");
    }
}

struct slice drawing_layout_rust(const struct drawing_layout *layout) {
    struct slice signature = descriptor(layout);
    struct builder definitions = {}, fields = {};
    put_format(&definitions, "const DRAW_LAYOUT: u32 = {};\n#[allow(dead_code)]\n"
                             "#[unsafe(link_section = {:?})]\nstatic DRAW_SIGNATURE: [u8; {}] = [",
               signature_id(signature), DRAWING_LAYOUT_SECTION, signature.length);
    for (uint32_t i = 0; i < signature.length; i++) {
        if (i)
            put(&definitions, TEXT(", "));
        put_format(&definitions, "{}", (uint32_t)(uint8_t)signature.at[i]);
    }
    put(&definitions, TEXT("];\n"));
    put(&fields, TEXT("    width: f64,\n    height: f64,\n    scale: f64,\n"));
    for (uint32_t i = 0; i < layout->args.count; i++) {
        struct slice type = rust_type(&layout->args.at[i], i, &definitions);
        put_format(&fields, "    a{}: {},\n", i, type);
    }
    return format("{}#[repr(C)]\nstruct Args {{\n{}}}\n", built(&definitions), built(&fields));
}
