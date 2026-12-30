// apple/tool/src/build/world_audit.rs (LLP 1225.002 D2, D3).
#ifndef COMPILER_APPLE_WORLD_AUDIT_H
#define COMPILER_APPLE_WORLD_AUDIT_H

static bool allowed_guard(struct slice symbol) {
    EACH (guard, TEXTS(TEXT("exact_game_core::development::topic_reserved"),
                       TEXT("exact_game_core::development::reserved"),
                       TEXT("exact_game_core::development::capsule_input"),
                       TEXT("exact_game_core::development::delivery"),
                       TEXT("exact_game_core::development::recording"),
                       TEXT("15exact_game_core11development14topic_reserved"),
                       TEXT("15exact_game_core11development8reserved"),
                       TEXT("15exact_game_core11development13capsule_input"),
                       TEXT("15exact_game_core11development8delivery"),
                       TEXT("15exact_game_core11development9recording")))
        if (slice_contains(symbol, *guard))
            return true;
    return false;
}

static bool archive_symbols(struct world_build *build, struct slice archive, struct slice *error) {
    struct slice output;
    TRY(run(build->sdk, TEXTS(TEXT("xcrun"), TEXT("llvm-nm"), TEXT("--defined-only"), TEXT("--demangle"),
                               TEXT("--no-llvm-bc"), TEXT("-j"), archive), &output, error));
    if (!output.length)
        return refuse(error, TEXT("World archive has no symbols"));
    EACH (symbol, slice_lines(output)) {
        if (slice_ends(*symbol, TEXT(":")) || (!slice_contains(*symbol, TEXT("naga"))
            && !slice_contains(*symbol, TEXT("development")) && !slice_contains(*symbol, TEXT("driver"))))
            continue;
        if (allowed_guard(*symbol))
            continue;
        EACH (pattern, TEXTS(TEXT("naga::"), TEXT("4naga"), TEXT("libnaga"), TEXT("::development::"),
                             TEXT("_development::"), TEXT("11development"), TEXT("agent_driver"),
                             TEXT("dev_driver"), TEXT("exact_session::test_driver")))
            if (slice_contains(*symbol, *pattern))
                return refuse(error, format("Release world archive contains {}", *symbol));
    }
    return true;
}

static bool expected_exports(struct world_build *build, struct slice file, struct slice_set *exports,
                             struct slice *error) {
    struct slice source, path = path_join(path_join(build->sdk, TEXT("apple/world/include")), file);
    struct file_error failure;
    if (!file_read_text(path, &source, &failure))
        return refuse(error, failure.text);
    while (source.length) {
        if (slice_strip_prefix(source, TEXT("/*"), &source)) {
            if (!slice_split_once(source, TEXT("*/"), nullptr, &source))
                return refuse(error, format("Unclosed comment in {}", path));
            continue;
        }
        if (slice_strip_prefix(source, TEXT("//"), &source)) {
            if (!slice_split_once(source, TEXT("\n"), nullptr, &source))
                break;
            continue;
        }
        uint32_t i = 0;
        while (i < source.length && (is_ascii_alphanumeric(source.at[i]) || source.at[i] == '_'))
            ++i;
        if (!i) {
            source = slice_from(source, 1);
            continue;
        }
        struct slice name = slice_to(source, i);
        source = slice_trim_start(slice_from(source, i));
        if (slice_starts(name, TEXT("exact_world_")) && slice_starts(source, TEXT("(")))
            slice_set_add(exports, format("_{}", name));
    }
    return true;
}

static bool check_exports(struct world_build *build, struct slice object, struct slice *error) {
    struct slice_set expected = {}, actual = {};
    TRY(expected_exports(build, TEXT("exact_world.h"), &expected, error));
    if (build->drawers)
        TRY(expected_exports(build, TEXT("exact_world_surface.h"), &expected, error));
    if (build->contacts)
        TRY(expected_exports(build, TEXT("exact_world_contacts.h"), &expected, error));
    struct slice output;
    TRY(run(build->sdk, TEXTS(TEXT("xcrun"), TEXT("llvm-nm"), TEXT("-gU"), TEXT("-j"),
                               TEXT("--no-llvm-bc"), object), &output, error));
    EACH (symbol, slice_lines(output)) {
        if (!slice_set_has(expected, *symbol))
            return refuse(error, format("Unexpected world export {}", *symbol));
        slice_set_add(&actual, *symbol);
    }
    EACH (symbol, expected)
        if (!slice_set_has(actual, *symbol))
            return refuse(error, format("Missing world export {}", *symbol));
    return actual.count != 0 || refuse(error, TEXT("Isolated world object exports no symbols"));
}

static void topics(struct slice dir, struct slice_set *markers) {
    struct directory_entry_list entries;
    if (!directory_entries(dir, &entries, nullptr))
        return;
    EACH (entry, entries) {
        if (entry->kind == FILE_DIRECTORY) {
            topics(entry->path, markers);
            continue;
        }
        struct slice source, tail, topic;
        if (entry->kind != FILE_REGULAR || !slice_ends(entry->name, TEXT(".rs"))
            || !file_read_text(entry->path, &source, nullptr))
            continue;
        while (slice_split_once(source, TEXT("\"exact.dev/"), nullptr, &tail) &&
               slice_split_once(tail, TEXT("\""), &topic, &source))
            if (topic.length && !slice_contains(topic, TEXT("{")))
                slice_set_add(markers, format("exact.dev/{}", topic));
    }
}

// Remove only whole verified blobs from the scratch copy before inspecting the remaining object bytes.
static bool audit_bytes(struct world_build *build, struct slice object, struct slice *error) {
    struct u8_list bytes;
    struct file_error failure;
    if (!file_read(object, &bytes, &failure))
        return refuse(error, failure.text);
    EACH (path, build->bundles) {
        struct u8_list blob;
        if (!file_read(*path, &blob, &failure))
            return refuse(error, failure.text);
        if (!blob.count)
            return refuse(error, format("Empty world bundle {}", *path));
        struct slice text = text_of_bytes(bytes), before, after;
        while (slice_split_once(text, text_of_bytes(blob), &before, &after)) {
            memset(bytes.at + (bytes.count - text.length) + before.length, 0, blob.count);
            text = after;
        }
    }
    struct slice_set markers = {};
    EACH (field, build->dependencies.object) {
        if (slice_is(field->key, "exact-apple-world"))
            continue;
        struct json path = table(field->value, "path");
        if (path.kind == JSON_STRING)
            topics(path_join(path.string, TEXT("src")), &markers);
    }
    EACH (marker, TEXTS(TEXT("@vertex"), TEXT("@fragment"), TEXT("@compute"), TEXT("@workgroup_size"),
                        TEXT("fn vs_main"), TEXT("fn fs_main"), TEXT("@group("), TEXT("@binding("),
                        TEXT("var<uniform>"), TEXT("var<storage"), TEXT("fn exact_cloud_transmittance"),
                        TEXT("fn fx_translucency"), TEXT("fn exact_road_elevation"), TEXT("fn particle_picture"),
                        TEXT("fn sdf_box"), TEXT("lit_payloads[")))
        slice_set_add(&markers, *marker);
    EACH (marker, markers)
        if (slice_contains(text_of_bytes(bytes), *marker))
            return refuse(error, format("Release world object contains {:?}", *marker));
    return true;
}

#endif
