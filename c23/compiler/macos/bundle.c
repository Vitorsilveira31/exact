// host/macos/src/bundle_plan.rs and build.rs, engine/core-link/src/fonts.rs
#include "macos.h"
#include "../driver/driver.h"
#include "../base/file.h"
#include "../base/outside.h"
#if defined(__APPLE__)
#include <compression.h>
#endif

// Keep raw plans unless the frame pays for the reader and signed metadata (LLP 1252 D1).
struct u8_list macos_bundle_plan(const struct plan *plan, struct slice_option *framed_digest) {
    struct u8_list bytes = plan_encode(plan);
    *framed_digest = (struct slice_option){};
#if defined(__APPLE__)
    enum { savings = 32 * 1024, header = 16 };
    if (bytes.count > savings + header && bytes.count <= 512 * 1024 * 1024) {
        uint32_t cap = bytes.count - savings;
        uint8_t *frame = allocate(cap);
        size_t n = compression_encode_buffer(frame + header, cap - header, bytes.at, bytes.count, nullptr,
                                             COMPRESSION_LZFSE);
        if (n) {
            memcpy(frame, "EXACTZ1\0", 8);
            for (uint32_t i = 0; i < 8; ++i)
                frame[8 + i] = (uint8_t)((uint64_t)bytes.count >> (8 * i));
            struct u8_x32 digest = sha256(text_of_bytes(bytes));
            *framed_digest = (struct slice_option){true, hex_text(digest.at, sizeof digest.at)};
            return (struct u8_list){frame, (uint32_t)n + header, cap};
        }
    }
#endif
    return bytes;
}

static struct slice font_stacks(const struct plan *plan) {
    if (plan->stacks.count <= 8 && !plan->families.count)
        return TEXT("");
    struct builder out = {};
    put_text(&out, "{\"stacks\":{");
    bool stacks = false, faces = false;
    for (uint32_t i = 8; i < plan->stacks.count; ++i) {
        struct stack_members_range members = plan->stacks.at[i].members;
        bool first = true;
        for (uint32_t j = 0; j < members.len; ++j) {
            const struct stack_members_row *member = &plan->stack_members.at[members.start + j];
            struct slice name;
            if (member->kind == STACK_MEMBER_KIND_FAMILY)
                name = member->family.some ? plan_str(plan, plan->families.at[member->family.value].name)
                                           : TEXT("");
            else
                name = stack_member_kind_name(member->kind);
            if (!name.length)
                continue;
            if (first) {
                put_format(&out, "{}\"{}\":[", stacks ? "," : "", i);
                stacks = true;
                first = false;
            } else
                put_byte(&out, ',');
            value_quote_json(name, &out);
        }
        if (!first)
            put_byte(&out, ']');
    }
    put_text(&out, "},\"faces\":{");
    EACH (family, plan->families) {
        struct slice name = plan_str(plan, family->name);
        if (!name.length)
            continue;
        bool first = true;
        for (uint32_t j = 0; j < family->faces.len; ++j) {
            const struct faces_row *face = &plan->faces.at[family->faces.start + j];
            struct slice src = plan_str(plan, face->source);
            if (!src.length)
                continue;
            if (first) {
                if (faces)
                    put_byte(&out, ',');
                value_quote_json(name, &out);
                put_text(&out, ":[");
                faces = true;
                first = false;
            } else
                put_byte(&out, ',');
            put_text(&out, "{\"source\":");
            value_quote_json(src, &out);
            put_format(&out, ",\"weight\":{},\"weightMax\":{},\"italic\":{}}}", face->weight,
                       face->weight_max, face->italic);
        }
        if (!first)
            put_byte(&out, ']');
    }
    put_text(&out, "}}");
    return stacks || faces ? built(&out) : TEXT("");
}

static bool app_languages(struct slice app, const struct manifest *manifest, struct slice_list *out,
                          struct slice *error) {
    struct strings_strings *strings = nullptr;
    struct compile_error_list errors = {};
    if (!strings_load_with_manifest(app, manifest, &strings, &errors)) {
        struct slice_list reasons = {};
        EACH (reason, errors)
            PUSH(&reasons, reason->message);
        *error = slice_join(reasons, TEXT("\n"));
        return false;
    }
    if (strings) {
        PUSH(out, strings->base);
        EACH (table, strings->tables)
            if (!slice_equal(table->key, strings->base))
                PUSH(out, table->key);
    } else {
        struct json lang = json_member(&manifest->json, TEXT("lang"));
        if (lang.kind == JSON_STRING)
            PUSH(out, lang.string);
    }
    return true;
}

static bool write_new(struct slice dir, struct slice name, struct slice bytes, struct slice *error) {
    struct file_options options = {.write = true, .create_new = true, .no_follow = true};
    struct file_error e;
    int32_t fd;
    if (file_open(path_join(dir, name), options, &fd, &e)) {
        bool ok = file_write_to(fd, bytes, &e);
        file_close(fd);
        if (ok)
            return true;
    }
    *error = format("write {}: {}", name, e.text);
    return false;
}

static bool needs_vectors(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (node->node_type == GENERATED_NODE_TYPE_SVG)
            return true;
    EACH (row, plan->icons)
        if (!icons_text(plan, row->sf).length && icons_text(plan, row->svg).length
            && icons_text(plan, icon_path_id_raw_for_icon(row->path)).length)
            return true;
    return false;
}

static bool stage_compiled(struct slice app_dir, struct slice contents, const struct plan *plan,
                           const struct u8_list *origin, struct slice *executable_name, struct slice *error) {
    struct manifest manifest;
    TRY(manifest_read(app_dir, &manifest, error));
    struct slice_option slug = path_file_name(app_dir);
    struct macos_app_config c;
    TRY(macos_parse_config(&manifest.json, slug.some ? slug.value : TEXT("exact-app"), &c, error));
    struct macos_plist_options options = {};
    if (!slice_json_map_has(c.info_keys, TEXT("CFBundleLocalizations")))
        TRY(app_languages(app_dir, &manifest, &options.languages, error));
    if (needs_vectors(plan)) {
        *error = TEXT("Use the Rust Mac builder for an app with a vector catalogue.");
        return false;
    }
    struct slice resources = path_join(contents, TEXT("Resources"));
    struct file_error e;
    if (!directory_make(path_join(contents, TEXT("MacOS")), &e) || !directory_make(resources, &e)) {
        *error = format("create a fresh bundle under {}: {}", contents, e.text);
        return false;
    }
    if (origin) {
        TRY(write_new(resources, TEXT("origin.plan"), text_of_bytes(*origin), error));
    } else {
        struct u8_list bytes = macos_bundle_plan(plan, &options.framed_digest);
        TRY(write_new(resources, TEXT("plan.bin"), text_of_bytes(bytes), error));
        struct slice stacks = font_stacks(plan);
        if (stacks.length)
            TRY(write_new(resources, TEXT("font-stacks.json"), stacks, error));
    }
    TRY(macos_stage_resources(app_dir, contents, &manifest.json, error));
    struct u8_list icon;
    TRY(macos_app_icon(app_dir, &manifest.json, &icon, error));
    options.icon = icon.count != 0;
    if (options.icon)
        TRY(write_new(resources, TEXT("ExactAppIcon.icns"), text_of_bytes(icon), error));
    options.fonts = !origin && (plan->faces.count || plan->families.count || plan->stacks.count > 8)
                    && path_is_directory(path_join(resources, TEXT("assets/fonts")));
    struct slice xml;
    TRY(macos_render_info_plist(&c, plan, &options, &xml, error));
    TRY(write_new(contents, TEXT("Info.plist"), xml, error));
    *executable_name = macos_executable_name(&c);
    return true;
}

bool macos_stage_bundle(struct slice app_dir, struct slice contents, const struct plan *plan,
                        struct slice *executable_name, struct slice *error) {
    return stage_compiled(app_dir, contents, plan, nullptr, executable_name, error);
}

bool macos_compile_stage_with_plan(struct slice contract, struct slice contents,
                                   struct slice *executable_name, struct plan *plan_out,
                                   struct slice *error) {
    struct file_error e;
    struct slice entry;
    if (!path_canonical(contract, &entry, &e)) {
        *error = format("resolve {}: {}", contract, e.text);
        return false;
    }
    struct slice_option parent = path_parent(entry);
    if (!parent.some) {
        *error = format("choose the app's Contract entry instead of {}", entry);
        return false;
    }
    struct slice target = TEXT("macos");
    struct compile_session session = compile_session_for_target((struct slice_option){true, target});
    struct port_compiled compiled = {};
    struct compile_error_list errors = {};
    if (!compile_session_compile_path_ported_for_target(&session, entry, target, &compiled, &errors)) {
        struct slice_list messages = {};
        EACH (reason, errors) {
            struct slice file = reason->file.some ? reason->file.value : contract;
            PUSH(&messages, format("{}:{}:{} [{}] {}", file, reason->span.line, reason->span.col, reason->id,
                                   reason->message));
        }
        *error = slice_join(messages, TEXT("\n"));
        return false;
    }
    if (!directory_make(contents, &e)) {
        *error = format("create a fresh bundle stage {}: {}", contents, e.text);
        return false;
    }
    bool collection = compiled.kind == PORT_COMPILED_COLLECTION;
    const struct plan *plan = collection ? &compiled.collection.plan.plan : &compiled.ordinary.first;
    const struct u8_list *origin = collection ? &compiled.collection.envelope : nullptr;
    if (stage_compiled(parent.value, contents, plan, origin, executable_name, error)) {
        if (plan_out)
            *plan_out = *plan;
        return true;
    }
    if (!directory_remove_all(contents, &e))
        *error = format("{}\nremove incomplete stage {}: {}", *error, contents, e.text);
    return false;
}

bool macos_compile_stage(struct slice contract, struct slice contents, struct slice *executable_name,
                         struct slice *error) {
    return macos_compile_stage_with_plan(contract, contents, executable_name, nullptr, error);
}

bool macos_compile_plan(struct slice contract, struct slice target, struct plan *plan_out,
                        struct slice *error) {
    struct file_error io;
    struct slice entry;
    if (!path_canonical(contract, &entry, &io)) {
        *error = format("resolve {}: {}", contract, io.text);
        return false;
    }
    struct compile_session session = compile_session_for_target((struct slice_option){true, target});
    struct port_compiled compiled = {};
    struct compile_error_list errors = {};
    if (!compile_session_compile_path_ported_for_target(&session, entry, target, &compiled, &errors)) {
        struct slice_list messages = {};
        EACH (reason, errors) {
            struct slice file = reason->file.some ? reason->file.value : contract;
            PUSH(&messages, format("{}:{}:{} [{}] {}", file, reason->span.line,
                                   reason->span.col, reason->id, reason->message));
        }
        *error = slice_join(messages, TEXT("\n"));
        return false;
    }
    if (compiled.kind == PORT_COMPILED_COLLECTION) {
        *error = TEXT("the C23 iOS bundle preparer does not yet stamp account collections.");
        return false;
    }
    *plan_out = compiled.ordinary.first;
    return true;
}
