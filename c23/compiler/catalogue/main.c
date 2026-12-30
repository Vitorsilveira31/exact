// scene/images/generator/build.rs
#include "catalogue.h"
#include "../base/file.h"
#include <stdlib.h>
#include <stdio.h>

static struct json load(struct slice path) {
    struct slice text = {}, error = {};
    struct file_error io = {};
    struct json table = {};
    if (!file_read_text(path, &text, &io))
        panic(format("{}: {}", path, io.text));
    if (!json_parse(text, &table, &error))
        panic(format("{}: {}", path, error));
    return table;
}

static void save(struct slice name, struct slice output) {
    struct slice path = path_join(slice_of(getenv("OUT_DIR")), name);
    struct file_error error = {};
    if (!file_write_text(path, output, &error))
        panic(format("{}: {}", path, error.text));
}

static void apple_catalogue(struct catalogue cat, bool vectors) {
    cat_select(&cat, false, vectors);
    put(&cat.header, TEXT("#pragma once\n#include <stdint.h>\n"));
    put(&cat.swift, TEXT("// Generated from scene/tables/scene.json.\n"
                        "#if canImport(CoreGraphics)\nimport CoreGraphics\n#endif\n"
                        "import Foundation\n#if canImport(UIKit)\nimport UIKit\n"
                        "#elseif canImport(AppKit)\nimport AppKit\n#endif\n"));
    put_format(&cat.swift, "let sceneSchema: UInt32 = {}\n", cat.version);
    cat_enums(&cat);
    cat_kinds(&cat);
    cat_records(&cat);
    cat_access(&cat);
    cat_revision(&cat);
    struct slice suffix = vectors ? TEXT("-images-vectors-admission") : TEXT("-images-admission");
    save(format("Scene{}.h", suffix), built(&cat.header));
    save(format("Scene{}.swift", suffix), built(&cat.swift));
    save(format("SceneAccessibility{}.swift", suffix), built(&cat.access));
    save(format("scene{}.records", suffix), built(&cat.records));
}

static void android_catalogue(struct catalogue cat) {
    cat_select(&cat, true, false);
    cat_kotlin(&cat);
    save(TEXT("SceneGenerated.kt"), built(&cat.kotlin));
    save(TEXT("config.h"), format("#define EXACT_ANDROID_CATALOGUE_FINGERPRINT 0x{:016x}ULL\n"
                                 "#define SCENE_SCHEMA {}u\n", cat.fingerprint, cat.version));
}

int main(void) {
    const char *target = getenv("CARGO_CFG_TARGET_OS");
    if (!getenv("OUT_DIR") || !target || !slice_in(slice_of(target), "ios", "android")) {
        fputs("Set OUT_DIR and CARGO_CFG_TARGET_OS to generate the iOS or Android catalogue.\n", stderr);
        return 1;
    }
    struct arena *arena = arena_begin();
    struct catalogue cat = {.table = load(TEXT("tables/scene.json")),
                            .kernel = load(TEXT("../kernel/tables/schema.json"))};
    if (slice_is(slice_of(target), "android"))
        android_catalogue(cat);
    else {
        apple_catalogue(cat, false);
        if (cat_feature("VECTORS") && !cat_feature("TIER2_TEXT"))
            apple_catalogue(cat, true);
    }
    arena_end(arena);
    return 0;
}
