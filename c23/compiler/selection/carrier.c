// apple/transport/build.rs
#include "carrier.h"
#include "../base/file.h"

static const char carrier_header[] = {
#embed "../../../apple/transport/Carrier.h"
};

// Each selected entry uses the prototype of its public counterpart.
static bool bind_calls(struct slice_list lines, struct slice prefix, struct slice_list names,
                       struct builder *header, struct builder *swift, struct slice *error) {
    EACH (name, names) {
        struct slice public = format("exact_carrier_{}", *name);
        struct slice selected = format("{}carrier_{}", prefix, *name);
        struct slice needle = format("{}(", public);
        struct slice prototype = {};
        EACH (line, lines) {
            if (slice_contains(*line, needle) && slice_ends(*line, TEXT(");"))) {
                prototype = slice_replace_first(*line, public, selected);
                break;
            }
        }
        if (!prototype.length) {
            *error = format("Carrier.h has no declaration for {}", public);
            return false;
        }
        put_format(header, "{}\n", prototype);
        put_format(swift, "let {} = {}\n", public, selected);
    }
    return true;
}

bool apple_carrier(enum apple_carrier_owner owner, struct slice directory, struct slice *error) {
    struct slice base = {carrier_header, sizeof carrier_header};
    struct builder header = {}, swift = {};
    put(&header, base);
    if (owner != APPLE_CARRIER_SESSION) {
        bool worker = owner == APPLE_CARRIER_WORKER;
        struct slice prefix = worker ? TEXT("exact_worker_") : TEXT("exact_clock_shown_");
        struct slice_list lines = slice_lines(base);
        TRY(bind_calls(lines, prefix,
                       TEXTS(TEXT("poll"), TEXT("deliver"), TEXT("open_kept"), TEXT("take_kept")),
                       &header, &swift, error));
        // A worker owns the request ticket, so its accessors must follow the same session.
        if (worker)
            TRY(bind_calls(lines, prefix,
                           TEXTS(TEXT("release"), TEXT("ticket"), TEXT("url"), TEXT("method"),
                                 TEXT("request_body"), TEXT("header_count"), TEXT("header_name"),
                                 TEXT("header_value"), TEXT("request_debug")),
                           &header, &swift, error));
    }
    struct slice path = path_join(directory, TEXT("Carrier.h")), old;
    struct file_error io;
    if (!directory_make_all(directory, &io))
        goto failed;
    // Swift records the bridging header's timestamp in the imported module.
    if (!file_read_text(path, &old, nullptr) || !slice_equal(old, built(&header))) {
        if (!file_write_text(path, built(&header), &io))
            goto failed;
    }
    if (owner != APPLE_CARRIER_SESSION
        && !file_write_text(path_join(directory, TEXT("CarrierSelection.swift")), built(&swift), &io))
        goto failed;
    return true;
failed:
    *error = io.text;
    return false;
}
