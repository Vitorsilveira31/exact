// Android and Apple builders share the plan, the event streams and the launch requests.
#include "android.h"
#include "apk-verify.h"
#include "apk-stage.h"
#include "apk-stage-delivery.h"
#include "apple-icons.h"
#include "carrier.h"
#include "ios-links.h"
#include "ios-sdk-host.h"
#include "ios-images.h"
#include "ios-modules.h"
#include "moments.h"
#include "plist.h"
#include "../base/file.h"

// apple/tool/src/build/paths.rs
static bool list_fixtures(struct slice app, struct slice output, struct slice *error) {
    struct json_list rows = {};
    struct file_error io;
    for (unsigned i = 1; i <= 5; i++) {
        struct slice name = i == 5 ? TEXT("data/search.json") : format("data/page-{}.json", i);
        struct slice input = path_join(app, name), body;
        if (!file_read_text(input, &body, &io)) {
            *error = format("read {}: {}", input, io.text);
            return false;
        }
        struct slice url = i == 5 ? TEXT("https://list.example/search/") : format("https://list.example/rows/{}", i);
        struct json row = json_object();
        json_set(&row, TEXT("body"), json_text(body));
        json_set(&row, TEXT("method"), json_text(TEXT("GET")));
        json_set(&row, TEXT("prefix"), json_text(url));
        PUSH(&rows, row);
    }
    if (!file_write_text(output, json_print(json_array(rows)), &io)) {
        *error = format("write {}: {}", output, io.text);
        return false;
    }
    return true;
}

static bool produce(int argc, char **argv, struct slice *error) {
    struct slice operation = slice_of(argv[0]), source = slice_of(argv[1]);
    if (slice_is(operation, "verify-hybrid"))
        return apk_verify(argc - 1, argv + 1, error);
    if (slice_is(operation, "stage-delivery"))
        return apk_stage_delivery(argc - 1, argv + 1, error);
    if (slice_is(operation, "stage-native-views"))
        return apk_stage(argc - 1, argv + 1, error);
    if (argc == 2 && slice_is(operation, "check-hybrid-entries"))
        return android_check_entries(source, error);
    if (argc >= 3 && slice_is(operation, "gen-moments"))
        return apple_moments(argc - 2, argv + 2, source, error);
    struct slice target = argc >= 3 ? slice_of(argv[2]) : TEXT("");
    if (argc == 3 && slice_is(operation, "list-fixtures"))
        return list_fixtures(source, target, error);
    if (argc == 3 && slice_is(operation, "ios-images"))
        return ios_images(source, target, error);
    if (argc == 3 && slice_is(operation, "ios-icons")) {
        bool written = false;
        TRY(apple_icons(source, target, &written, error));
        print(written ? TEXT("1\n") : TEXT("0\n"));
        return true;
    }
    if (argc == 3 && slice_is(operation, "ios-sources")) {
        struct plan plan = {};
        struct u8_list bytes = {};
        struct builder sources = {};
        TRY(selection_read(source, &plan, &bytes, error));
        TRY(ios_app_host(target, &plan, &sources, error));
        print(built(&sources));
        return true;
    }
    if (argc >= 7 && slice_is(operation, "ios-links")) {
        struct plan plan = {};
        struct u8_list bytes = {};
        TRY(selection_read(source, &plan, &bytes, error));
        struct slice_list flags = {};
        for (int i = 4; i < argc; i++)
            PUSH(&flags, slice_of(argv[i]));
        return apple_links(&plan, target, slice_of(argv[3]), flags, error);
    }
    if (argc == 4 && slice_in(operation, "ios-plist", "ios-modules")) {
        struct plan plan = {};
        struct u8_list bytes = {};
        TRY(selection_read(source, &plan, &bytes, error));
        if (slice_is(operation, "ios-modules"))
            return ios_modules(&plan, target, slice_of(argv[3]), error);
        return apple_plist(&plan, target, slice_of(argv[3]), error);
    }
    if (argc == 3 && slice_is(operation, "gen-carrier") && slice_in(source, "shown", "worker", "session")) {
        enum apple_carrier_owner owner = slice_is(source, "worker") ? APPLE_CARRIER_WORKER
                                         : slice_is(source, "shown") ? APPLE_CARRIER_SHOWN
                                                                     : APPLE_CARRIER_SESSION;
        return apple_carrier(owner, target, error);
    }
    if (argc == 3 && slice_is(operation, "hybrid-manifest") && slice_in(target, "apk", "play")) {
        struct slice settings;
        TRY(android_settings(source, slice_is(target, "play"), &settings, error));
        print(format("{}\n", settings));
        return true;
    }
    if (argc == 3 && slice_is(operation, "stage-icon"))
        return android_stage_icon(source, target, error);
    if (argc == 3 && slice_is(operation, "gen-world-table")) {
        struct slice metadata;
        TRY(android_world_table(source, target, &metadata, error));
        print(metadata);
        return true;
    }
    if (argc == 3 && slice_in(operation, "event-streams", "android-profile")) {
        struct plan plan = {};
        struct u8_list bytes = {};
        struct slice result;
        TRY(selection_read(source, &plan, &bytes, error));
        if (slice_is(operation, "android-profile")) {
            TRY(android_profile(&plan, target, &result, error));
        } else {
            struct manifest manifest;
            TRY(manifest_read(target, &manifest, error));
            TRY(selected_streams(&manifest, &plan, &result, error));
        }
        print(result);
        return true;
    }
    if ((argc == 3 || argc == 4) && slice_is(operation, "gen-launch-exls")) {
        struct file_error io = {};
        struct u8_list bytes = {}, launch = {};
        if (!file_read(source, &bytes, &io)) {
            *error = format("read plan {}: {}", source, io.text);
            return false;
        }
        struct plan plan = {};
        struct plan_error decode = {};
        if (plan_decode(bytes, &plan, &decode))
            launch = selected_launch(&plan, bytes, argc == 4 ? slice_of(argv[3]) : TEXT(""));
        if (!launch.count) {
            print(TEXT("exls_none=1\n"));
            return true;
        }
        if (!file_write(target, launch, &io)) {
            *error = format("write exls {}: {}", target, io.text);
            return false;
        }
        print(format("exls_bytes={}\n", launch.count));
        return true;
    }
    if (argc == 3 && slice_in(operation, "bake-vectors", "bake-vectors-ios")) {
        struct plan plan = {};
        struct u8_list bytes = {}, vectors = {};
        TRY(selection_read(source, &plan, &bytes, error));
        if (slice_is(operation, "bake-vectors-ios"))
            TRY(apple_vectors(&plan, &vectors, error));
        else
            TRY(selected_vectors(&plan, false, &vectors, error));
        if (!vectors.count) {
            print(TEXT("vectors_none=1\n"));
            return true;
        }
        struct file_error io = {};
        if (!file_write(target, vectors, &io)) {
            *error = format("write vectors {}: {}", target, io.text);
            return false;
        }
        print(format("vectors_bytes={}\n", vectors.count));
        return true;
    }
    *error = format("Unknown mobile operation or invalid arguments for {}", operation);
    return false;
}

int assets_run(int argc, char **argv) {
    struct slice error = {};
    if (produce(argc, argv, &error))
        return 0;
    print_error(format("{}\n", error));
    return 1;
}
