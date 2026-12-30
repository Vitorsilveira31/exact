// apple/tool/src/build/clipboard.rs
#include "ios-clipboard.h"
#include "ios-module-bindings.h"
#include "queries.h"
#include "../base/file.h"
#include "../clipboard/clipboard.h"

bool ios_clipboard(const struct plan *plan, struct slice app, struct slice_slice_map *files, struct slice *error) {
    struct slice manifest = path_join(app, TEXT("app.json"));
    struct slice selected;
    if (select_manifest(plan, TEXT("--has-clipboard-writer"), manifest, &selected, error) != QUERY_OK)
        return false;
    if (!slice_is(selected, "1"))
        return true;
    struct module_schema schema = clipboard_schema();
    struct slice swift;
    TRY(ios_swift6(&schema, IDENTITY_CORE, &swift, error));
    slice_slice_map_put(files, TEXT("ExactClipboardCore.swift"), swift);
    return true;
}
