// android/tool/src/sdk.rs, verify.rs and hybrid_verify.rs
#include "apk-tools.h"
#include "apk-symbols.h"
#include "apk.h"
#include "../base/command.h"

static bool refuse(struct slice *error, struct slice reason) {
    *error = reason;
    return false;
}

static bool tool_directory(struct slice key, struct slice *out, struct slice *error) {
    struct slice_option value = environment(key);
    if (!value.some || !path_is_absolute(value.value) || !path_is_directory(value.value))
        return refuse(error, format("Set {} to an absolute directory of Android tools.", key));
    *out = value.value;
    return true;
}

// Pass the path as one absolute argument, including paths that start with '-' or '@'.
static bool run(struct slice_list words, struct slice path, struct slice step, struct slice *out,
                struct slice *error) {
    struct file_error io;
    if (!path_is_absolute(path)) {
        struct slice current;
        if (!directory_current(&current, &io))
            return refuse(error, format("{}: {}", step, io.text));
        path = path_join(current, path);
    }
    PUSH(&words, path);
    struct process command = {
        .words = words, .input = {true, TEXT("")}, .output = PROCESS_CAPTURED, .errors = PROCESS_CAPTURED};
    struct process_result result;
    if (!process_run(&command, &result, &io))
        return refuse(error, format("{}: {}", step, io.text));
    if (result.code)
        return refuse(error, format("{} failed (exit status: {}): {}{}", step, result.code,
                                    lossy_utf8(result.errors.at, result.errors.length),
                                    lossy_utf8(result.output.at, result.output.length)));
    if (!text_is_utf8(result.output))
        return refuse(error, format("{}: invalid UTF-8 output", step));
    if (out)
        *out = result.output;
    return true;
}

static bool signed_apk(struct slice sdk, struct slice apk, struct slice *error) {
    struct slice zipalign = path_join(sdk, TEXT("zipalign"));
    TRY(run(TEXTS(zipalign, TEXT("-c"), TEXT("-P"), TEXT("16"), TEXT("-v"), TEXT("4")), apk,
            TEXT("verify APK ZIP alignment"), nullptr, error));
#ifdef _WIN32
    struct slice home;
    TRY(tool_directory(TEXT("JAVA_HOME"), &home, error));
    struct slice_list signer =
        TEXTS(path_join(home, TEXT("bin/java.exe")), TEXT("-jar"), path_join(sdk, TEXT("lib/apksigner.jar")));
#else
    struct slice_list signer = TEXTS(path_join(sdk, TEXT("apksigner")));
#endif
    EXTEND(&signer, TEXTS(TEXT("verify"), TEXT("--verbose"), TEXT("--Werr")));
    struct slice signature;
    TRY(run(signer, apk, TEXT("verify APK signature"), &signature, error));
    EACH (line, slice_lines(signature)) {
        if (slice_ends(*line, TEXT(": true"))
            && (slice_starts(*line, TEXT("Verified using v2 scheme"))
                || slice_starts(*line, TEXT("Verified using v3 scheme"))
                || slice_starts(*line, TEXT("Verified using v3.1 scheme"))))
            return true;
    }
    return refuse(error, TEXT("APK signature requires v2 or later; sign the aligned APK with apksigner"));
}

static bool inspect(struct slice sdk, struct slice apk, struct apk_expected *expected, struct slice *badging,
                    struct slice *tree, struct slice *error) {
    TRY(signed_apk(sdk, apk, error));
    struct slice aapt = path_join(sdk, TEXT("aapt2"));
    TRY(run(TEXTS(aapt, TEXT("dump"), TEXT("badging")), apk, TEXT("verify Android manifest badging"), badging,
            error));
    TRY(run(TEXTS(aapt, TEXT("dump"), TEXT("xmltree"), TEXT("--file"), TEXT("AndroidManifest.xml")), apk,
            TEXT("read the signed Android manifest"), tree, error));
    struct slice network = TEXT("res/xml/exact_network.xml");
    expected->network_xml = (struct slice_option){};
    if (apk_find(expected->apk, network)) {
        struct slice xml;
        TRY(run(TEXTS(aapt, TEXT("dump"), TEXT("xmltree"), TEXT("--file"), network), apk,
                format("read {}", network), &xml, error));
        expected->network_xml = (struct slice_option){true, xml};
    }
    return true;
}

static bool linked_symbols(struct slice nm, struct slice path, struct slice *out, struct slice *error) {
    return run(TEXTS(nm, TEXT("--defined-only"), TEXT("--demangle")), path,
               TEXT("read linked symbols before stripping"), out, error);
}

static bool unstripped(struct slice nm, const struct apk_options *options, struct apk_expected *expected,
                       struct slice *error) {
    struct slice android = {}, surface = {};
    if (options->unstripped_android.length)
        TRY(linked_symbols(nm, options->unstripped_android, &android, error));
    if (options->unstripped_surface.length && expected->world.length)
        TRY(linked_symbols(nm, options->unstripped_surface, &surface, error));
    TRY(apk_check_unstripped(options, expected, android, surface, error));
    expected->unstripped_has_views = (struct bool_option){};
    if (options->unstripped_android.length)
        expected->unstripped_has_views =
            (struct bool_option){true, slice_contains(android, TEXT("exact_android::native_views::"))};
    return true;
}

static bool read_library(struct slice readelf, struct slice nm, struct slice path, struct slice name,
                         struct apk_expected *expected, struct slice *symbols, struct slice *error) {
    struct slice dynamic, exports;
    TRY(run(TEXTS(readelf, TEXT("--dynamic")), path, format("read {} dynamic section", name), &dynamic,
            error));
    TRY(run(TEXTS(nm, TEXT("--dynamic"), TEXT("--defined-only"), TEXT("--format=posix")), path,
            format("read {} dynamic exports", name), &exports, error));
    if (slice_equal(name, APK_HYBRID_LIB))
        TRY(run(TEXTS(nm, TEXT("--dynamic"), TEXT("--defined-only")), path,
                format("read {} dynamic symbols", name), symbols, error));
    slice_slice_map_put(&expected->needed, name, dynamic);
    slice_slice_map_put(&expected->exports, name, exports);
    return true;
}

static bool libraries(struct slice ndk, struct slice scratch, struct apk_expected *expected,
                      struct slice *symbols, struct slice *error) {
    struct slice readelf = path_join(ndk, TEXT("llvm-readelf"));
    struct slice nm = path_join(ndk, TEXT("llvm-nm"));
    // Never use a path from the ZIP to name an extracted file.
    struct temporary_options temp = {.directory = scratch, .suffix = TEXT(".so")};
    *symbols = (struct slice){};
    EACH (entry, *expected->apk) {
        if (!slice_starts(entry->name, TEXT("lib/arm64-v8a/")) || !slice_ends(entry->name, TEXT(".so")))
            continue;
        if (entry->method)
            return refuse(error, format("{} must be stored uncompressed (zip -0)", entry->name));
        struct slice bytes, path;
        TRY(apk_extract(entry, &bytes, error));
        int32_t fd;
        struct file_error io;
        if (!temporary_file_new(temp, &path, &fd, &io))
            return refuse(error, format("extract hybrid APK entry {}: {}", entry->name, io.text));
        bool written = file_write_to(fd, bytes, &io);
        file_close(fd);
        if (!written)
            return refuse(error, format("extract hybrid APK entry {}: {}", entry->name, io.text));
        TRY(read_library(readelf, nm, path, entry->name, expected, symbols, error));
        if (!file_remove(path, &io))
            return refuse(error, format("remove temporary library {}: {}", path, io.text));
    }
    return true;
}

bool apk_tools(const struct apk_options *options, struct apk_expected *expected, struct slice *badging,
               struct slice *tree, struct slice *nm, struct slice *error) {
    struct slice sdk, ndk;
    TRY(tool_directory(TEXT("ANDROID_BUILD_TOOLS"), &sdk, error));
    TRY(tool_directory(TEXT("NDK_BIN"), &ndk, error));
    TRY(unstripped(path_join(ndk, TEXT("llvm-nm")), options, expected, error));
    TRY(inspect(sdk, options->apk, expected, badging, tree, error));
    struct slice scratch;
    struct file_error io;
    if (!temporary_directory_new((struct temporary_options){.prefix = TEXT("exact-apk-")}, &scratch, &io))
        return refuse(error, format("create APK verification directory: {}", io.text));
    bool ok = libraries(ndk, scratch, expected, nm, error);
    if (!directory_remove_all(scratch, &io) && ok)
        return refuse(error, format("remove APK verification directory {}: {}", scratch, io.text));
    return ok;
}
