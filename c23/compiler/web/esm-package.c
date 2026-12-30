// js/ts-build/src/local.rs and local/bytes.rs
#include "esm-package.h"
#include "local-modules.h"
#include "../base/command.h"
#include "../driver/sources/ts-source.h"
#include "../modules/modules.h"

static struct slice member(const struct json *value, const char *key) {
    struct json slot = json_member(value, slice_of(key));
    return slot.kind == JSON_STRING ? slot.string : TEXT("");
}

static bool flag(const struct json *value, const char *key) {
    struct json slot = json_member(value, slice_of(key));
    return slot.kind == JSON_BOOL && slot.boolean;
}

static bool declaration(const struct web_projection *page, const struct modules_row *row, struct json *doc,
                        struct slice *error) {
    struct slice request = plan_str(page->plan, row->request), part, digest;
    const struct sources_sources *sources = page->sources;
    if (sources && slice_strip_prefix(request, TEXT("schema:"), &request)
        && slice_split_once(request, TEXT(":"), &part, &digest)) {
        for (uint32_t i = 0; i < sources->digests.count && i < sources->texts.count; ++i)
            if (slice_equal(digest, sources->digests.at[i]))
                return json_parse(sources->texts.at[i], doc, error);
    }
    *error = format("Missing compiled declaration for {}", plan_str(page->plan, row->package));
    return false;
}

struct codec {
    struct json shapes;
    struct slice_set conversions;
    bool local, bytes;
};

static bool converts(const struct codec *codec, struct json type) {
    for (;;) {
        struct slice kind = member(&type, "kind");
        if (slice_is(kind, "bytes"))
            return codec->local;
        if (slice_is(kind, "named"))
            return slice_set_has(codec->conversions, member(&type, "name"));
        if (!slice_in(kind, "option", "list"))
            return false;
        type = json_member(&type, slice_is(kind, "option") ? TEXT("inner") : TEXT("item"));
    }
}

static void select_shapes(struct codec *codec) {
    if (codec->shapes.kind != JSON_OBJECT)
        return;
    uint32_t previous;
    do {
        previous = codec->conversions.count;
        EACH (shape, codec->shapes.object) {
            if (shape->value.kind != JSON_OBJECT || slice_set_has(codec->conversions, shape->key))
                continue;
            EACH (field, shape->value.object) {
                if (flag(&field->value, "optional")
                    || converts(codec, json_member(&field->value, TEXT("wire")))) {
                    slice_set_add(&codec->conversions, shape->key);
                    break;
                }
            }
        }
    } while (previous != codec->conversions.count);
}

static uint32_t index_of(const struct codec *codec, struct slice name) {
    EACH (entry, codec->conversions)
        if (slice_equal(*entry, name))
            return (uint32_t)(entry - codec->conversions.at);
    UNREACHABLE("unknown shape conversion");
}

static struct slice expression(struct codec *codec, struct json type, struct slice value, bool encode) {
    struct slice kind = member(&type, "kind");
    struct slice prefix = encode ? TEXT("$encode") : TEXT("$decode");
    if (slice_is(kind, "bytes")) {
        codec->bytes = true;
        return format("{}Bytes({})", prefix, value);
    }
    if (slice_is(kind, "option"))
        return format("{}==null?null:{}", value,
                      expression(codec, json_member(&type, TEXT("inner")), value, encode));
    if (slice_is(kind, "list"))
        return format("{}.map(item=>({}))", value,
                      expression(codec, json_member(&type, TEXT("item")), TEXT("item"), encode));
    if (slice_is(kind, "named"))
        return format("{}{}({})", prefix, index_of(codec, member(&type, "name")), value);
    return value;
}

static struct slice record(struct codec *codec, struct json fields, struct slice value, bool encode) {
    struct builder members = {};
    if (fields.kind == JSON_OBJECT) {
        EACH (field, fields.object) {
            struct json wire = json_member(&field->value, TEXT("wire"));
            bool optional = flag(&field->value, "optional");
            if (!optional && !converts(codec, wire))
                continue;
            if (optional && slice_is(member(&wire, "kind"), "option"))
                wire = json_member(&wire, TEXT("inner"));
            struct slice key = json_print(json_text(field->key));
            struct slice field_value = format("{}[{}]", value, key);
            struct slice absent = encode ? TEXT("null") : TEXT("undefined");
            put_format(&members, ",[{}]:", key);
            if (!converts(codec, wire)) {
                put_format(&members, "{}??{}", field_value, absent);
                continue;
            }
            if (optional)
                put_format(&members, "{}==null?{}:", field_value, absent);
            put(&members, expression(codec, wire, field_value, encode));
        }
    }
    return members.length ? format("{{...{}{}}}", value, built(&members)) : value;
}

static void emit_codec(struct codec *codec, struct builder *out) {
    EACH (shape, codec->conversions) {
        struct json fields = json_member(&codec->shapes, *shape);
        uint32_t index = index_of(codec, *shape);
        put_format(out, "function $encode{}(v){{return {};}}\n", index,
                   record(codec, fields, TEXT("v"), true));
        put_format(out, "function $decode{}(v){{return {};}}\n", index,
                   record(codec, fields, TEXT("v"), false));
    }
    if (codec->bytes)
        put(out,
            TEXT("function $encodeBytes(b){if(!(b instanceof Uint8Array))throw TypeError('expected "
                 "Uint8Array');"
                 "let s='';for(let i=0;i<b.length;i+=16384)s+=String.fromCharCode(...b.subarray(i,i+16384));"
                 "return btoa(s)}\n"
                 "function $decodeBytes(s){if(typeof s!=='string'||s.length%4)throw TypeError('invalid "
                 "base64');"
                 "const b=Uint8Array.from(atob(s),c=>c.charCodeAt(0));"
                 "if($encodeBytes(b)!==s)throw TypeError('invalid base64');return b}\n"));
}

static struct slice options(struct codec *codec, struct slice package, struct json fields) {
    if (fields.kind != JSON_OBJECT || !fields.object.count)
        return TEXT("{}");
    if (codec->local)
        return record(codec, fields, TEXT("options"), true);
    struct builder withheld = {};
    if (slice_equal(package, NOTIFICATIONS) || slice_equal(package, CLIPBOARD_PACKAGE_ID))
        EACH (field, fields.object)
            if (local_records_presence(package, field->key))
                put_format(&withheld, ",[{}]:null", json_print(json_text(field->key)));
    return withheld.length ? format("{{...options{}}}", built(&withheld)) : TEXT("options");
}

static bool identifier(struct slice name) {
    if (!name.length)
        return false;
    for (uint32_t i = 0; i < name.length; ++i) {
        char c = name.at[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (i && c >= '0' && c <= '9') || c == '_'
              || c == '$'))
            return false;
    }
    return true;
}

static bool emit_bindings(const struct web_projection *page, struct slice package, struct slice *text,
                          struct slice *error) {
    const struct plan *plan = page->plan;
    struct slice_set selected = {};
    struct json schema = {};
    EACH (row, plan->modules) {
        if (!row->send || !slice_equal(plan_str(plan, row->package), package))
            continue;
        if (!selected.count)
            TRY(declaration(page, row, &schema, error));
        slice_set_add(&selected, plan_str(plan, row->declared));
    }
    struct json ops = json_member(&schema, TEXT("operations"));
    if (ops.kind != JSON_ARRAY) {
        *error = format("Missing operations for {}", package);
        return false;
    }
    struct codec codec = {.local = !slice_starts(package, TEXT("@exact/")),
                          .shapes = json_member(&schema, TEXT("shapes"))};
    select_shapes(&codec);
    struct builder out = {};
    put(&out, TEXT("import {invoke as $invoke} from './bridge.mjs';\n"));
    EACH (op, ops.array) {
        struct slice name = member(op, "name");
        if (!slice_set_has(selected, name) || flag(op, "readOnly") || flag(op, "activation")
            || !identifier(name))
            continue;
        struct json fields = json_member(op, TEXT("options"));
        struct slice args = options(&codec, package, fields);
        struct json result = json_member(op, TEXT("result"));
        struct slice parameters = fields.kind == JSON_OBJECT && fields.object.count ? TEXT("options") : TEXT("");
        struct slice operation = json_print(json_text(format("{}#{}", package, name)));
        put_format(&out, "function _{}({}){{return $invoke({},{})", name, parameters, operation, args);
        if (converts(&codec, result))
            put_format(&out, ".then(value=>({}))", expression(&codec, result, TEXT("value"), false));
        put_format(&out, ";}}\nexport {{_{} as {}}};\n", name, name);
    }
    emit_codec(&codec, &out);
    *text = built(&out);
    return true;
}

static bool write_input(struct slice root, struct slice name, struct slice code, struct slice *error) {
    struct file_error io;
    if (file_write_text(path_join(root, name), code, &io))
        return true;
    *error = format("Cannot write browser input {}: {}", name, io.text);
    return false;
}

static bool bundle(const struct web_projection *page, struct slice directory, struct slice tool,
                   struct slice_list code, struct slice_list packages, struct slice *out,
                   struct slice *error) {
    for (uint32_t i = 0; i < code.count; ++i)
        TRY(write_input(directory, format("m{}.mjs", i), code.at[i], error));
    if (packages.count) {
        struct slice bridge =
            TEXT("export function invoke(op,args) {\n"
                 "const i=op.indexOf('#'), id=op.slice(0,i);\n"
                 "const reply=__exactNativeCall(id.replace('@exact/',''),op.slice(i+1),args);\n"
                 "if(!id.startsWith('@exact/')) return reply;\n"
                 "return reply.then(value=>{\n"
                 "if(typeof value?.error==='string') throw Object.assign(new Error(value.error),{code:value.error});\n"
                 "return value;\n"
                 "});\n}\n");
        TRY(write_input(directory, TEXT("bridge.mjs"), bridge, error));
    }
    for (uint32_t i = 0; i < packages.count; ++i) {
        struct slice source;
        TRY(emit_bindings(page, packages.at[i], &source, error));
        TRY(write_input(directory, format("p{}.mjs", i), source, error));
    }
    struct process command = {.directory = directory, .output = PROCESS_CAPTURED, .errors = PROCESS_CAPTURED};
#if !defined(_WIN32)
    command.words = TEXTS(TEXT("/usr/bin/env"), TEXT("-u"), TEXT("NODE_PATH"));
#endif
    PUSH(&command.words, tool);
    if (packages.count) {
        EXTEND(&command.words, TEXTS(TEXT("./m0.mjs"), TEXT("--global-name=__exactApp"), TEXT("--format=iife")));
    } else {
        // The browser caches only the factory. Every login runs the initializers of the whole graph.
        TRY(write_input(directory, TEXT("__exact_login.mjs"),
                        TEXT("import * as app from './m0.mjs'; __exactLogin.sources=app;"), error));
        EXTEND(&command.words, TEXTS(TEXT("./__exact_login.mjs"), TEXT("--format=esm"),
                                     TEXT("--supported:top-level-await=true"),
                                     TEXT("--banner:js=export async function create(__exactLogin){"),
                                     TEXT("--footer:js=return __exactLogin.sources;}")));
    }
    EXTEND(&command.words, TEXTS(TEXT("--bundle"), TEXT("--minify"), TEXT("--platform=browser"),
                                 TEXT("--target=es2020"), TEXT("--tsconfig-raw={}")));
    struct process_result result;
    struct file_error io;
    if (!process_run(&command, &result, &io)) {
        *error = format("Cannot start {}: {}", tool, io.text);
        return false;
    }
    if (result.code != 0) {
        *error = slice_trim(result.errors);
        return false;
    }
    if (packages.count) {
        *out = format("export function bind(__exactNativeCall){{\n{}\nreturn __exactApp;\n}}\n", result.output);
        return true;
    }
#if CONTRACT_TS_IMPORTS
    struct ts_module linked = {.text = result.output};
    if (!ts_lex(linked.text, &linked.tokens)) {
        *error = TEXT("Invalid account module");
        return false;
    }
    struct ts_imports imports = {};
    ts_collect_imports(&linked, &imports);
    if (imports.count) {
        *error = TEXT("Use static import paths so every account module is instantiated per login");
        return false;
    }
#endif
    *out = result.output;
    return true;
}

bool web_esm_bundle(const struct web_projection *page, struct slice_list code, struct slice_list packages,
                    struct slice *out, struct slice *error) {
    struct slice tool, directory;
    TRY(web_bundler_path(&tool, error));
    struct file_error io;
    if (!temporary_directory_new((struct temporary_options){}, &directory, &io)) {
        *error = io.text;
        return false;
    }
    bool ok = bundle(page, directory, tool, code, packages, out, error);
    directory_remove_all(directory, nullptr);
    return ok;
}
