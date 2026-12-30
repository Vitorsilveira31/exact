// android/tool/src/hybrid_verify.rs, verify.rs and game.rs
#include "apk-symbols.h"
#include "apk-world.h"

static const struct slice palette = TEXT("Java_exact_android_DynamicPaletteNative_setDynamicPalette");

static bool refuse(struct slice *error, struct slice reason) {
    *error = reason;
    return false;
}

// Read even a large demangled symbol table without allocating a list of words for every row.
static struct slice next_word(struct slice *line) {
    *line = slice_trim_start(*line);
    for (uint32_t i = 0; i < line->length;) {
        uint32_t start = i;
        if (is_whitespace(next_code_point(*line, &i))) {
            struct slice field = slice_to(*line, start);
            *line = slice_from(*line, i);
            return field;
        }
    }
    struct slice rest = *line;
    *line = (struct slice){};
    return rest;
}

bool apk_nm_symbol(struct slice line, char *kind, struct slice *name) {
    struct slice addr = next_word(&line);
    if (!addr.length)
        return false;
    for (uint32_t i = 0; i < addr.length; i++)
        if (!is_ascii_hex((unsigned char)addr.at[i]))
            return false;
    struct slice type = next_word(&line);
    if (type.length != 1 || !is_ascii_letter((unsigned char)type.at[0]) || type.at[0] == 'U'
        || type.at[0] == 'u')
        return false;
    struct slice symbol = next_word(&line);
    if (!symbol.length || slice_trim_start(line).length)
        return false;
    *name = symbol;
    *kind = type.at[0];
    return true;
}

static bool dynamic_colours(const struct apk_options *options, struct slice_list lines, struct slice *error) {
    bool parsed = false, exported = false, leaked = false;
    EACH (line, lines) {
        char kind;
        struct slice name;
        if (!apk_nm_symbol(*line, &kind, &name))
            continue;
        parsed = true;
        exported |= (kind == 'T' || kind == 'W') && slice_equal(name, palette);
        leaked |= slice_starts(name, TEXT("Java_exact_android_DynamicPaletteNative_"));
    }
    if (!parsed)
        return refuse(
            error,
            format("{} dynamic symbol table contains zero parseable symbols; verify packaged JNI exports",
                   APK_HYBRID_LIB));
    if (options->expect_dynamic_colours && !exported)
        return refuse(
            error,
            format("{} is missing exported {}; build with --cfg exact_dynamic_colours and JNI version script",
                   APK_HYBRID_LIB, palette));
    if (!options->expect_dynamic_colours && leaked)
        return refuse(error, format("{} leaked {} into a non-dynamic-colour build (violates P9)",
                                    APK_HYBRID_LIB, palette));
    return true;
}

bool apk_check_exports(const struct apk_options *options, struct slice symbols, struct slice *error) {
    return dynamic_colours(options, slice_lines(symbols), error);
}

struct slice_list apk_export_names(struct slice symbols) {
    struct slice_list names = {};
    EACH (row, slice_lines(symbols)) {
        struct slice line = *row;
        struct slice name = next_word(&line);
        if (name.length)
            PUSH(&names, name);
    }
    return names;
}

static struct slice debug_names(struct slice_list names) {
    struct builder out = {};
    slice_list_debug(&out, names);
    return built(&out);
}

bool apk_check_surface_exports(struct slice symbols, struct slice *error) {
    struct slice_list names = apk_export_names(symbols);
    if (names.count != 1 || !slice_is(names.at[0], "JNI_OnLoad"))
        return refuse(error,
                      format("{} exports {}; expected only JNI_OnLoad", APK_SURFACE_LIB, debug_names(names)));
    return true;
}

bool apk_check_host_exports(struct slice name, struct slice class_name, struct slice_list methods,
                            struct slice symbols, struct slice *error) {
    struct slice_list actual = apk_export_names(symbols);
    SORT(&actual, slice_order);
    struct slice_list expected = {};
    EACH (method, methods)
        PUSH(&expected, format("Java_exact_android_{}_{}", class_name, *method));
    if (!slice_list_equal(actual, expected))
        return refuse(error,
                      format("{} exports {}, expected {}", name, debug_names(actual), debug_names(expected)));
    return true;
}

static bool surface_dev_guard(struct slice line) {
    struct slice last = {};
    for (struct slice word = next_word(&line); word.length; word = next_word(&line))
        last = word;
    return slice_in(last, "exact_game_core::development::topic_reserved",
                    "exact_game_core::development::reserved", "exact_game_core::development::capsule_input",
                    "exact_game_core::development::delivery", "exact_game_core::development::recording");
}

static bool check_release_symbols(struct slice_list lines, bool surface, struct slice *error) {
    static const struct slice markers[] = {
        TEXT("_development::"),
        TEXT("::development::"),
        TEXT("read_development"),
        TEXT("agent_driver"),
        TEXT("agentdriver"),
        TEXT("dev_driver"),
        TEXT("devdriver"),
        TEXT("exactdrive"),
        TEXT("exact_runner::agent::handle"),
        TEXT("exact_runner::runner::modules::agent::"),
        TEXT("exact_session::test_driver::run"),
        TEXT("exact_session::cli::authored_test"),
        TEXT("exact_session::serve"),
    };
    struct slice translator = {};
    EACH (line, lines) {
        struct slice lower = slice_ascii_lower(*line);
        if (surface && !translator.length
            && (slice_contains(lower, TEXT("naga::")) || slice_contains(lower, TEXT("4naga"))
                || slice_contains(lower, TEXT("libnaga"))))
            translator = *line;
        EACH (marker, LIST_AT(struct slice_list, markers)) {
            if (!slice_contains(lower, *marker))
                continue;
            if (surface && surface_dev_guard(*line))
                break;
            return refuse(
                error, format("development or agent driver symbol {}; link only the release session", *line));
        }
    }
    if (translator.length)
        return refuse(error, format("surface library linked forbidden shader translator symbol {}; build "
                                    "with --cfg exact_baked_shaders",
                                    translator));
    return true;
}

static bool isolated_world(const struct apk_expected *expected, struct slice symbols, struct slice *error) {
    if (slice_contains(symbols, TEXT("exact_apple_world::")))
        return refuse(error, TEXT("libexact_surface.so leaked exact_apple_world symbols into an Android "
                                  "build (LLP 1225.001 D1)"));
    struct slice_list built_in = apk_builtin_worlds();
    // A wrapper may re-export one world that it links directly.
    bool can_wrap = !slice_list_has(built_in, expected->world_package);
    EACH (world, built_in) {
        struct slice prefix = format("{}::", slice_replace(*world, TEXT("-"), TEXT("_")));
        if (slice_equal(expected->world_package, *world) || !slice_contains(symbols, prefix))
            continue;
        if (can_wrap && slice_list_has(expected->world_dependencies, *world)) {
            can_wrap = false;
            continue;
        }
        return refuse(
            error,
            format("libexact_surface.so for {} leaked unrelated world symbol prefix {} (LLP 1225.001 D2)",
                   expected->world_package, prefix));
    }
    return true;
}

bool apk_check_unstripped(const struct apk_options *options, const struct apk_expected *expected,
                          struct slice android_symbols, struct slice surface_symbols, struct slice *error) {
    if (options->unstripped_android.length) {
        if (!slice_trim(android_symbols).length)
            return refuse(error,
                          TEXT("native symbol table is empty; inspect the release library before stripping"));
        struct slice_list lines = slice_lines(android_symbols);
        TRY(check_release_symbols(lines, false, error));
        TRY(dynamic_colours(options, lines, error));
    }
    if (!options->unstripped_surface.length)
        return true;
    if (!expected->world.length)
        return refuse(error, TEXT("non-world hybrid app supplied an unstripped libexact_surface.so; omit "
                                  "world artifacts (P9)"));
    if (!slice_trim(surface_symbols).length)
        return refuse(error, TEXT("surface symbol table is empty; build libexact_surface.so with strip=false "
                                  "before stripping"));
    TRY(check_release_symbols(slice_lines(surface_symbols), true, error));
    return isolated_world(expected, surface_symbols, error);
}

static bool no_wgsl_payload(struct slice bytes, struct slice *error) {
    static const struct slice markers[] = {
        TEXT("@vertex"),
        TEXT("@fragment"),
        TEXT("@compute"),
        TEXT("@workgroup_size"),
        TEXT("fn vs_main"),
        TEXT("fn fs_main"),
        TEXT("@group("),
        TEXT("@binding("),
        TEXT("var<uniform>"),
        TEXT("var<storage"),
        TEXT("fn exact_cloud_transmittance"),
        TEXT("fn fx_translucency"),
        TEXT("fn exact_road_elevation"),
        TEXT("fn particle_picture"),
        TEXT("fn sdf_box"),
        TEXT("lit_payloads["),
    };
    EACH (marker, LIST_AT(struct slice_list, markers))
        if (slice_contains(bytes, *marker))
            return refuse(error,
                          format("{} contains raw WGSL marker `{}`; build with --cfg exact_baked_shaders",
                                 APK_SURFACE_LIB, *marker));
    return true;
}

struct slice_list apk_needed(struct slice dynamic) {
    struct slice_list needed = {};
    EACH (line, slice_lines(dynamic)) {
        struct slice rest, name;
        if (slice_contains(*line, TEXT("(NEEDED)"))
            && slice_split_once(*line, TEXT("Shared library: ["), nullptr, &rest)
            && slice_strip_suffix(rest, TEXT("]"), &name))
            PUSH(&needed, name);
    }
    return needed;
}

bool apk_check_needed(struct slice name, struct slice dynamic, struct slice_list provided,
                      struct slice *error) {
    struct slice_list needed = apk_needed(dynamic);
    if (!needed.count)
        return refuse(error, format("{} names no needed library", name));
    EACH (lib, needed)
        if (!slice_list_has(provided, *lib))
            return refuse(
                error,
                format("{} needs {}. Link it statically because Android does not provide it.", name, *lib));
    return true;
}

bool apk_check_library(struct slice name, struct slice bytes, struct slice needed, struct slice *error) {
    static const struct slice platform[] = {
        TEXT("libaaudio.so"), TEXT("libandroid.so"), TEXT("libc.so"),      TEXT("libdl.so"),
        TEXT("liblog.so"),    TEXT("libm.so"),       TEXT("libvulkan.so"),
    };
    if (slice_equal(name, APK_SURFACE_LIB))
        TRY(no_wgsl_payload(bytes, error));
    return apk_check_needed(name, needed, LIST_AT(struct slice_list, platform), error);
}
