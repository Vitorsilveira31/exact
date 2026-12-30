// modules/schema/src/codegen/names.rs
#include "../modules.h"

static struct slice_list names_slug_parts(struct slice s);

static uint32_t names_ascii_upper(uint32_t c) {
    return is_ascii_lower(c) ? c - 'a' + 'A' : c;
}

static uint32_t names_ascii_lower(uint32_t c) {
    return is_ascii_upper(c) ? c - 'A' + 'a' : c;
}

// Splits at `-` and `_` as Rust's `split` does: empty pieces are kept, and there is always one.
static struct slice_list names_split_dash_underscore(struct slice s) {
    struct slice_list out = {};
    uint32_t start = 0;
    for (uint32_t i = 0; i <= s.length; i++)
        if (i == s.length || s.at[i] == '-' || s.at[i] == '_') {
            PUSH(&out, slice_range(s, start, i));
            start = i + 1;
        }
    return out;
}

// names.rs:47-84
static const struct slice SWIFT_KEYWORDS[] = {
    TEXT("Any"),
    TEXT("Self"),
    TEXT("as"),
    TEXT("associatedtype"),
    TEXT("await"),
    TEXT("break"),
    TEXT("case"),
    TEXT("catch"),
    TEXT("class"),
    TEXT("continue"),
    TEXT("default"),
    TEXT("defer"),
    TEXT("deinit"),
    TEXT("do"),
    TEXT("else"),
    TEXT("enum"),
    TEXT("extension"),
    TEXT("fallthrough"),
    TEXT("false"),
    TEXT("fileprivate"),
    TEXT("for"),
    TEXT("func"),
    TEXT("guard"),
    TEXT("if"),
    TEXT("import"),
    TEXT("in"),
    TEXT("init"),
    TEXT("inout"),
    TEXT("internal"),
    TEXT("is"),
    TEXT("let"),
    TEXT("nil"),
    TEXT("open"),
    TEXT("operator"),
    TEXT("precedencegroup"),
    TEXT("private"),
    TEXT("protocol"),
    TEXT("public"),
    TEXT("repeat"),
    TEXT("rethrows"),
    TEXT("return"),
    TEXT("self"),
    TEXT("static"),
    TEXT("struct"),
    TEXT("subscript"),
    TEXT("super"),
    TEXT("switch"),
    TEXT("throw"),
    TEXT("throws"),
    TEXT("true"),
    TEXT("try"),
    TEXT("typealias"),
    TEXT("var"),
    TEXT("where"),
    TEXT("while"),
};
static const struct slice SWIFT_MEMBER[] = {TEXT("Protocol"), TEXT("Type")};
static const struct slice SWIFT_TYPE_KEYWORD[] = {TEXT("any"), TEXT("async"), TEXT("each"), TEXT("some")};
static const struct slice SWIFT_NUMBER_TYPE[] = {TEXT("Double")};
static const struct slice SWIFT_ENUM_PROTOCOL[] = {TEXT("CaseIterable")};
static const struct slice SWIFT_STREAM_LOOP[] = {TEXT("CancellationError")};
static const struct slice SWIFT_STREAM_SOURCE[] = {TEXT("AsyncStream")};
static const struct slice SWIFT_VIEW_BASE[] = {
    TEXT("ExactNativeInstance"),
    TEXT("ExactNativeEvents"),
    TEXT("ExactNativeFactory"),
};
static const struct slice SWIFT_ARGUMENT[] = {TEXT("validate")};
static const struct slice SWIFT_VALIDATION[] = {TEXT("ModuleCallError")};
static const struct slice SWIFT_VIEW_TYPE[] = {TEXT("Props")};
static const struct slice SWIFT_COMMAND_TYPE[] = {TEXT("Command")};
static const struct slice SWIFT_FIELD[] = {TEXT("CodingKeys")};
static const struct slice SWIFT_VALUE[] = {TEXT("context"), TEXT("destroy")};
static const struct slice SWIFT_CASE[] = {
    TEXT("rawValue"),
    TEXT("RawValue"),
    TEXT("allCases"),
    TEXT("AllCases"),
};
static const struct slice SWIFT_TYPE[] = {
    TEXT("Bool"),
    TEXT("CallContext"),
    TEXT("CallbackAuthority"),
    TEXT("Codable"),
    TEXT("Data"),
    TEXT("Decodable"),
    TEXT("Equatable"),
    TEXT("ExactByteLayout"),
    TEXT("ExactLatestSamples"),
    TEXT("ExactModule"),
    TEXT("ExactModuleSlice"),
    TEXT("Int64"),
    TEXT("JSONDecoder"),
    TEXT("JSONEncoder"),
    TEXT("JSONSerialization"),
    TEXT("ModuleCallError"),
    TEXT("ModuleHandleRef"),
    TEXT("Self"),
    TEXT("Sendable"),
    TEXT("String"),
    TEXT("Swift"),
    TEXT("UInt32"),
    TEXT("UInt64"),
    TEXT("UInt8"),
    TEXT("Void"),
};
static struct names_position_slice_list_pair SWIFT_CONFLICTS[] = {
    {{NAMES_POSITION_MEMBER}, {(void *)SWIFT_MEMBER, sizeof SWIFT_MEMBER / sizeof *SWIFT_MEMBER, 0}},
    {{NAMES_POSITION_TYPE_KEYWORD},
     {(void *)SWIFT_TYPE_KEYWORD, sizeof SWIFT_TYPE_KEYWORD / sizeof *SWIFT_TYPE_KEYWORD, 0}},
    {{NAMES_POSITION_NUMBER_TYPE},
     {(void *)SWIFT_NUMBER_TYPE, sizeof SWIFT_NUMBER_TYPE / sizeof *SWIFT_NUMBER_TYPE, 0}},
    {{NAMES_POSITION_ENUM_PROTOCOL},
     {(void *)SWIFT_ENUM_PROTOCOL, sizeof SWIFT_ENUM_PROTOCOL / sizeof *SWIFT_ENUM_PROTOCOL, 0}},
    {{NAMES_POSITION_STREAM_LOOP},
     {(void *)SWIFT_STREAM_LOOP, sizeof SWIFT_STREAM_LOOP / sizeof *SWIFT_STREAM_LOOP, 0}},
    {{NAMES_POSITION_STREAM_SOURCE},
     {(void *)SWIFT_STREAM_SOURCE, sizeof SWIFT_STREAM_SOURCE / sizeof *SWIFT_STREAM_SOURCE, 0}},
    {{NAMES_POSITION_VIEW_BASE},
     {(void *)SWIFT_VIEW_BASE, sizeof SWIFT_VIEW_BASE / sizeof *SWIFT_VIEW_BASE, 0}},
    {{NAMES_POSITION_ARGUMENT}, {(void *)SWIFT_ARGUMENT, sizeof SWIFT_ARGUMENT / sizeof *SWIFT_ARGUMENT, 0}},
    {{NAMES_POSITION_VALIDATION},
     {(void *)SWIFT_VALIDATION, sizeof SWIFT_VALIDATION / sizeof *SWIFT_VALIDATION, 0}},
    {{NAMES_POSITION_VIEW_TYPE},
     {(void *)SWIFT_VIEW_TYPE, sizeof SWIFT_VIEW_TYPE / sizeof *SWIFT_VIEW_TYPE, 0}},
    {{NAMES_POSITION_COMMAND_TYPE},
     {(void *)SWIFT_COMMAND_TYPE, sizeof SWIFT_COMMAND_TYPE / sizeof *SWIFT_COMMAND_TYPE, 0}},
    {{NAMES_POSITION_FIELD}, {(void *)SWIFT_FIELD, sizeof SWIFT_FIELD / sizeof *SWIFT_FIELD, 0}},
    {{NAMES_POSITION_VALUE}, {(void *)SWIFT_VALUE, sizeof SWIFT_VALUE / sizeof *SWIFT_VALUE, 0}},
    {{NAMES_POSITION_CASE}, {(void *)SWIFT_CASE, sizeof SWIFT_CASE / sizeof *SWIFT_CASE, 0}},
    {{NAMES_POSITION_TYPE}, {(void *)SWIFT_TYPE, sizeof SWIFT_TYPE / sizeof *SWIFT_TYPE, 0}},
};
#define SWIFT_HOST                                                                                           \
    {TEXT("Swift"),                                                                                          \
     {(void *)SWIFT_KEYWORDS, sizeof SWIFT_KEYWORDS / sizeof *SWIFT_KEYWORDS, 0},                            \
     {SWIFT_CONFLICTS, sizeof SWIFT_CONFLICTS / sizeof *SWIFT_CONFLICTS, 0}}
const struct names_host NAMES_SWIFT = SWIFT_HOST;

// names.rs:86-99
static const struct slice KOTLIN_KEYWORDS[] = {
    TEXT("as"),    TEXT("break"), TEXT("class"),  TEXT("continue"), TEXT("do"),        TEXT("else"),
    TEXT("false"), TEXT("for"),   TEXT("fun"),    TEXT("if"),       TEXT("in"),        TEXT("interface"),
    TEXT("is"),    TEXT("null"),  TEXT("object"), TEXT("package"),  TEXT("return"),    TEXT("super"),
    TEXT("this"),  TEXT("throw"), TEXT("true"),   TEXT("try"),      TEXT("typealias"), TEXT("typeof"),
    TEXT("val"),   TEXT("var"),   TEXT("when"),   TEXT("while"),
};
static const struct slice KOTLIN_LIST_TYPE[] = {TEXT("List")};
static const struct slice KOTLIN_TYPE[] = {
    TEXT("Answer"),       TEXT("Arguments"),          TEXT("Boolean"), TEXT("ByteArray"),
    TEXT("ExactCommand"), TEXT("ExactModuleContext"), TEXT("Long"),    TEXT("Unit"),
};
static struct names_position_slice_list_pair KOTLIN_CONFLICTS[] = {
    {{NAMES_POSITION_LIST_TYPE},
     {(void *)KOTLIN_LIST_TYPE, sizeof KOTLIN_LIST_TYPE / sizeof *KOTLIN_LIST_TYPE, 0}},
    {{NAMES_POSITION_TYPE}, {(void *)KOTLIN_TYPE, sizeof KOTLIN_TYPE / sizeof *KOTLIN_TYPE, 0}},
};
#define KOTLIN_HOST                                                                                          \
    {TEXT("Kotlin"),                                                                                         \
     {(void *)KOTLIN_KEYWORDS, sizeof KOTLIN_KEYWORDS / sizeof *KOTLIN_KEYWORDS, 0},                         \
     {KOTLIN_CONFLICTS, sizeof KOTLIN_CONFLICTS / sizeof *KOTLIN_CONFLICTS, 0}}
const struct names_host KOTLIN = KOTLIN_HOST;

// names.rs:101-120
static const struct slice TYPESCRIPT_KEYWORDS[] = {
    TEXT("arguments"),  TEXT("await"),     TEXT("break"),      TEXT("case"),     TEXT("catch"),
    TEXT("class"),      TEXT("const"),     TEXT("continue"),   TEXT("debugger"), TEXT("default"),
    TEXT("delete"),     TEXT("do"),        TEXT("else"),       TEXT("enum"),     TEXT("eval"),
    TEXT("export"),     TEXT("extends"),   TEXT("false"),      TEXT("finally"),  TEXT("for"),
    TEXT("function"),   TEXT("if"),        TEXT("implements"), TEXT("import"),   TEXT("in"),
    TEXT("instanceof"), TEXT("interface"), TEXT("let"),        TEXT("new"),      TEXT("null"),
    TEXT("package"),    TEXT("private"),   TEXT("protected"),  TEXT("public"),   TEXT("return"),
    TEXT("static"),     TEXT("super"),     TEXT("switch"),     TEXT("this"),     TEXT("throw"),
    TEXT("true"),       TEXT("try"),       TEXT("typeof"),     TEXT("var"),      TEXT("void"),
    TEXT("while"),      TEXT("with"),      TEXT("yield"),
};
static const struct slice TYPESCRIPT_TYPE_KEYWORD[] = {
    TEXT("any"),       TEXT("as"),     TEXT("bigint"),  TEXT("infer"),    TEXT("intrinsic"),
    TEXT("keyof"),     TEXT("never"),  TEXT("object"),  TEXT("readonly"), TEXT("symbol"),
    TEXT("undefined"), TEXT("unique"), TEXT("unknown"),
};
static const struct slice TYPESCRIPT_LIST_TYPE[] = {TEXT("Array")};
static const struct slice TYPESCRIPT_BYTES_TYPE[] = {TEXT("Uint8Array")};
static const struct slice TYPESCRIPT_HANDLE_TYPE[] = {TEXT("ExactHandle")};
static const struct slice TYPESCRIPT_TYPE[] = {TEXT("Promise"), TEXT("boolean"), TEXT("number"),
                                               TEXT("string")};
static const struct slice TYPESCRIPT_OPERATION[] = {TEXT("calls")};
static struct names_position_slice_list_pair TYPESCRIPT_CONFLICTS[] = {
    {{NAMES_POSITION_TYPE_KEYWORD},
     {(void *)TYPESCRIPT_TYPE_KEYWORD, sizeof TYPESCRIPT_TYPE_KEYWORD / sizeof *TYPESCRIPT_TYPE_KEYWORD, 0}},
    {{NAMES_POSITION_LIST_TYPE},
     {(void *)TYPESCRIPT_LIST_TYPE, sizeof TYPESCRIPT_LIST_TYPE / sizeof *TYPESCRIPT_LIST_TYPE, 0}},
    {{NAMES_POSITION_BYTES_TYPE},
     {(void *)TYPESCRIPT_BYTES_TYPE, sizeof TYPESCRIPT_BYTES_TYPE / sizeof *TYPESCRIPT_BYTES_TYPE, 0}},
    {{NAMES_POSITION_HANDLE_TYPE},
     {(void *)TYPESCRIPT_HANDLE_TYPE, sizeof TYPESCRIPT_HANDLE_TYPE / sizeof *TYPESCRIPT_HANDLE_TYPE, 0}},
    {{NAMES_POSITION_TYPE}, {(void *)TYPESCRIPT_TYPE, sizeof TYPESCRIPT_TYPE / sizeof *TYPESCRIPT_TYPE, 0}},
    {{NAMES_POSITION_OPERATION},
     {(void *)TYPESCRIPT_OPERATION, sizeof TYPESCRIPT_OPERATION / sizeof *TYPESCRIPT_OPERATION, 0}},
};
#define TYPESCRIPT_HOST                                                                                      \
    {TEXT("TypeScript"),                                                                                     \
     {(void *)TYPESCRIPT_KEYWORDS, sizeof TYPESCRIPT_KEYWORDS / sizeof *TYPESCRIPT_KEYWORDS, 0},             \
     {TYPESCRIPT_CONFLICTS, sizeof TYPESCRIPT_CONFLICTS / sizeof *TYPESCRIPT_CONFLICTS, 0}}
const struct names_host TYPESCRIPT = TYPESCRIPT_HOST;

// names.rs:122-146
static const struct slice RUST_KEYWORDS[] = {
    TEXT("Self"),    TEXT("abstract"), TEXT("as"),     TEXT("async"),    TEXT("await"),   TEXT("become"),
    TEXT("box"),     TEXT("break"),    TEXT("const"),  TEXT("continue"), TEXT("crate"),   TEXT("do"),
    TEXT("dyn"),     TEXT("else"),     TEXT("enum"),   TEXT("extern"),   TEXT("false"),   TEXT("final"),
    TEXT("fn"),      TEXT("for"),      TEXT("gen"),    TEXT("if"),       TEXT("impl"),    TEXT("in"),
    TEXT("let"),     TEXT("loop"),     TEXT("macro"),  TEXT("match"),    TEXT("mod"),     TEXT("move"),
    TEXT("mut"),     TEXT("override"), TEXT("priv"),   TEXT("pub"),      TEXT("ref"),     TEXT("return"),
    TEXT("self"),    TEXT("static"),   TEXT("struct"), TEXT("super"),    TEXT("trait"),   TEXT("true"),
    TEXT("try"),     TEXT("type"),     TEXT("typeof"), TEXT("unsafe"),   TEXT("unsized"), TEXT("use"),
    TEXT("virtual"), TEXT("where"),    TEXT("while"),  TEXT("yield"),
};
static const struct slice RUST_OPTIONAL_TYPE[] = {TEXT("Option")};
static const struct slice RUST_LIST_TYPE[] = {TEXT("Vec")};
static const struct slice RUST_PRESENTATION[] = {TEXT("Presentations"), TEXT("Presenter")};
static const struct slice RUST_EDITOR[] = {TEXT("Editor")};
static const struct slice RUST_WRITE_TEXT[] = {TEXT("WriteText")};
static const struct slice RUST_REQUEST_CAMERA[] = {TEXT("RequestCamera")};
static const struct slice RUST_TYPE[] = {
    TEXT("Context"), TEXT("Fields"), TEXT("Json"),    TEXT("Operations"), TEXT("Provider"),
    TEXT("Result"),  TEXT("Send"),   TEXT("Service"), TEXT("Sync"),       TEXT("bool"),
    TEXT("f64"),     TEXT("i64"),    TEXT("u64"),     TEXT("u8"),
};
static const struct slice RUST_METHOD[] = {TEXT("destroy")};
static const struct slice RUST_RECORD_RESULT[] = {TEXT("From"), TEXT("Default")};
static const struct slice RUST_COMMAND_ARGUMENT[] = {TEXT("target")};
static struct names_position_slice_list_pair RUST_CONFLICTS[] = {
    {{NAMES_POSITION_OPTIONAL_TYPE},
     {(void *)RUST_OPTIONAL_TYPE, sizeof RUST_OPTIONAL_TYPE / sizeof *RUST_OPTIONAL_TYPE, 0}},
    {{NAMES_POSITION_LIST_TYPE}, {(void *)RUST_LIST_TYPE, sizeof RUST_LIST_TYPE / sizeof *RUST_LIST_TYPE, 0}},
    {{NAMES_POSITION_BYTES_TYPE},
     {(void *)RUST_LIST_TYPE, sizeof RUST_LIST_TYPE / sizeof *RUST_LIST_TYPE, 0}},
    {{NAMES_POSITION_PRESENTATION},
     {(void *)RUST_PRESENTATION, sizeof RUST_PRESENTATION / sizeof *RUST_PRESENTATION, 0}},
    {{.kind = NAMES_POSITION_EFFECT, .effect = LINUX_ACCESS_PLAIN},
     {(void *)RUST_EDITOR, sizeof RUST_EDITOR / sizeof *RUST_EDITOR, 0}},
    {{.kind = NAMES_POSITION_EFFECT, .effect = LINUX_ACCESS_CLIPBOARD_WRITE},
     {(void *)RUST_WRITE_TEXT, sizeof RUST_WRITE_TEXT / sizeof *RUST_WRITE_TEXT, 0}},
    {{.kind = NAMES_POSITION_EFFECT, .effect = LINUX_ACCESS_CAMERA},
     {(void *)RUST_REQUEST_CAMERA, sizeof RUST_REQUEST_CAMERA / sizeof *RUST_REQUEST_CAMERA, 0}},
    {{NAMES_POSITION_TYPE}, {(void *)RUST_TYPE, sizeof RUST_TYPE / sizeof *RUST_TYPE, 0}},
    {{NAMES_POSITION_METHOD}, {(void *)RUST_METHOD, sizeof RUST_METHOD / sizeof *RUST_METHOD, 0}},
    {{NAMES_POSITION_RECORD_RESULT},
     {(void *)RUST_RECORD_RESULT, sizeof RUST_RECORD_RESULT / sizeof *RUST_RECORD_RESULT, 0}},
    {{NAMES_POSITION_COMMAND_ARGUMENT},
     {(void *)RUST_COMMAND_ARGUMENT, sizeof RUST_COMMAND_ARGUMENT / sizeof *RUST_COMMAND_ARGUMENT, 0}},
};
#define RUST_HOST                                                                                            \
    {TEXT("Rust"),                                                                                           \
     {(void *)RUST_KEYWORDS, sizeof RUST_KEYWORDS / sizeof *RUST_KEYWORDS, 0},                               \
     {RUST_CONFLICTS, sizeof RUST_CONFLICTS / sizeof *RUST_CONFLICTS, 0}}
const struct names_host RUST = RUST_HOST;

// names.rs:148-148
static struct names_host NAMES_HOST_TABLE[] = {SWIFT_HOST, KOTLIN_HOST, TYPESCRIPT_HOST, RUST_HOST};
const struct names_host_list NAMES_HOSTS = {NAMES_HOST_TABLE,
                                            sizeof NAMES_HOST_TABLE / sizeof *NAMES_HOST_TABLE, 0};

// names.rs:165-173
struct slice names_quoted(const struct names_host *host, struct slice name, struct names_position at) {
    if (slice_list_has(host->keywords, name) || names_host_reserves(host, name, at))
        return format("`{}`", name);
    return name;
}

// names.rs:180-182
struct slice names_swift_type_name(struct slice name) {
    return names_quoted(&NAMES_SWIFT, name, (struct names_position){NAMES_POSITION_TYPE_KEYWORD});
}

// names.rs:215-223
struct slice names_rust(struct slice name) {
    if (slice_in(name, "crate", "self", "Self", "super"))
        return format("__{}", name);
    if (slice_list_has(RUST.keywords, name))
        return format("r#{}", name);
    return name;
}

// names.rs:225-228
static struct slice_list names_slug_parts(struct slice s) {
    struct slice_list out = {};
    uint32_t start = 0;
    for (uint32_t i = 0; i <= s.length; i++)
        if (i == s.length || !is_ascii_alphanumeric((unsigned char)s.at[i])) {
            if (i > start)
                PUSH(&out, slice_range(s, start, i));
            start = i + 1;
        }
    return out;
}

// names.rs:230-237
struct scalar_list names_capitalized(struct slice s) {
    struct scalar_list out = {};
    uint32_t at = 0;
    bool first = true;
    while (at < s.length) {
        uint32_t c = next_code_point(s, &at);
        if (first)
            c = names_ascii_upper(c);
        first = false;
        PUSH(&out, c);
    }
    return out;
}

// names.rs:239-241
struct slice names_pascal_slug(struct slice s) {
    struct builder out = {};
    EACH (part, names_slug_parts(s))
        EACH (c, names_capitalized(*part))
            put_code_point(&out, *c);
    return built(&out);
}

// names.rs:243-245
struct slice names_pascal_ident(struct slice s) {
    struct builder out = {};
    EACH (c, names_capitalized(s))
        put_code_point(&out, *c);
    return built(&out);
}

// names.rs:254-263
struct slice names_snake_case(struct slice s) {
    struct builder out = {};
    uint32_t at = 0;
    while (at < s.length) {
        uint32_t c = next_code_point(s, &at);
        if (is_ascii_upper(c) && out.length)
            put_byte(&out, '_');
        put_code_point(&out, names_ascii_lower(c));
    }
    return built(&out);
}

// names.rs:265-267
struct slice names_snake_ident(struct slice s) {
    return names_rust(names_snake_case(s));
}

// names.rs:276-281
struct slice names_swift_case(struct slice name) {
    struct slice_list words = names_split_dash_underscore(name);
    struct builder ident = {};
    put(&ident, words.at[0]);
    for (uint32_t i = 1; i < words.count; i++)
        EACH (c, names_capitalized(words.at[i]))
            put_code_point(&ident, *c);
    return built(&ident);
}

// names.rs:283-285
struct slice names_kotlin_case(struct slice name) {
    return slice_ascii_upper(slice_replace(name, TEXT("-"), TEXT("_")));
}

// names.rs:287-289
struct slice names_rust_case(struct slice name) {
    return names_rust(names_pascal_slug(name));
}

// names.rs:291-293
struct slice names_swift_provider(struct slice module) {
    struct slice base = module;
    slice_strip_prefix(module, TEXT("Local"), &base);
    return format("{}Module", base);
}

// names.rs:295-297
struct slice names_swift_view(struct slice module, struct slice tag) {
    return format("{}_{}", module, names_pascal_slug(tag));
}

// names.rs:299-301
struct slice names_swift_event(struct slice name) {
    return format("emit{}", names_pascal_slug(name));
}

// names.rs:303-305
struct slice names_rust_event(struct slice name) {
    return format("emit_{}", names_snake_case(name));
}

// names.rs:307-309
struct slice names_rust_command(struct slice name) {
    return names_rust(names_pascal_ident(name));
}

// names.rs:311-313
struct slice names_rust_args(struct slice name) {
    return format("{}Args", names_pascal_ident(name));
}

// names.rs:315-318
struct slice names_rust_shim(const struct module_schema *schema, struct slice slice) {
    struct slice prefix = names_pascal_slug(schema->package_id);
    return format("{}{}Shim", prefix, names_pascal_slug(slice));
}

// names.rs:321-328
bool names_host_reserves(const struct names_host *self, struct slice name, struct names_position at) {
    EACH (conflict, self->conflicts) {
        struct names_position position = conflict->first;
        bool here = names_position_equal(at, position)
                    || (position.kind == NAMES_POSITION_MEMBER && at.kind == NAMES_POSITION_TYPE_KEYWORD)
                    || (position.kind == NAMES_POSITION_FIELD
                        && (at.kind == NAMES_POSITION_ARGUMENT || at.kind == NAMES_POSITION_COMMAND_ARGUMENT
                            || at.kind == NAMES_POSITION_PROPERTY));
        if (here && slice_list_has(conflict->second, name))
            return true;
    }
    return false;
}

// names.rs:331-333
const struct names_host *names_conflict(struct slice name, struct names_position at) {
    EACH (host, NAMES_HOSTS)
        if (names_host_reserves(host, name, at))
            return host;
    return nullptr;
}

// names.rs:335-358
void names_check(struct slice name, struct names_position at, struct slice (*path)(void *context),
                 void *context, struct schema_error_list *errors) {
    struct slice ident = name;
    if (at.kind == NAMES_POSITION_METHOD)
        ident = names_snake_ident(name);
    else if (at.kind == NAMES_POSITION_CASE)
        ident = names_swift_case(name);
    const struct names_host *host = names_conflict(ident, at);
    if (!host)
        return;
    PUSH(errors, ((struct schema_error){
                     .code = TEXT("module.schema.reserved"),
                     .path = path(context),
                     .message = format("`{}` conflicts with the generated {} binding `{}`", name,
                                       host->language, ident),
                     .fix = format("rename `{}` to a distinct identifier such as `{}Value`", name, name),
                 }));
}
