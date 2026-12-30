// apple/tool/src/build.rs, core_product.rs, hook_selection.rs and swift_hooks.rs
#include "ios-links.h"
#include "ios-hooks.h"
#include "ios-header.h"
#include "ios-bridge.h"
#include "plist.h"
#include <stdlib.h>

bool ios_flag(const struct ios_links *h, const char *flag) {
    for (uint32_t i = 3; i < h->flags.count; i++)
        if (slice_is(h->flags.at[i], flag))
            return true;
    return false;
}

bool ios_read(struct ios_links *h, const char *path, struct slice *out) {
    struct file_error io;
    struct slice file = path_join(path_join(h->root, TEXT("apple")), slice_of(path));
    if (!file_read_text(file, out, &io)) {
        *h->error = format("read {}: {}", file, io.text);
        return false;
    }
    return true;
}

bool ios_include(struct ios_links *h, const char *path) {
    struct slice source;
    TRY(ios_read(h, path, &source));
    put(&h->out, source);
    return true;
}

void ios_method(struct ios_links *h, const char *attribute, const char *signature, const char *body) {
    const char *pad = !body || !*body || *body == '\n' ? "" : " ";
    put_format(&h->out, "  {}func {} {{{}{}{}}}\n", attribute, signature, pad, body ? body : "", pad);
}

void ios_fallback(struct ios_links *h, const char *signature, const char *body) {
    ios_method(h, "@inline(__always) ", signature, body);
}

void ios_suite_hook(struct ios_links *h, const char *signature, struct slice_list lines) {
    if (!lines.count) {
        ios_fallback(h, signature, "");
        return;
    }
    struct builder body = {};
    EACH (line, lines) {
        put(&body, TEXT("\n    "));
        put(&body, *line);
    }
    put(&body, TEXT("\n  "));
    ios_method(h, "", signature, slice_c(built(&body)));
}

static void worlds(struct ios_links *h) {
    struct json games = json_member(&h->manifest->json, TEXT("worlds"));
    struct json surfaces = json_member(&h->manifest->json, TEXT("surfaces"));
    struct json apple = json_member(&h->manifest->json, TEXT("apple"));
    struct json contacts = json_member(&apple, TEXT("twoFingerWorlds"));
    struct slice_list drawn = {};
    if (surfaces.kind == JSON_OBJECT)
        EACH (row, surfaces.object)
            PUSH(&drawn, row->key);
    if (contacts.kind == JSON_ARRAY)
        EACH (value, contacts.array)
            if (value->kind == JSON_STRING)
                PUSH(&h->contact_surfaces, value->string);
    struct slice fallback = games.kind == JSON_OBJECT && games.object.count
                                ? games.object.at[0].key
                                : drawn.count ? drawn.at[0] : TEXT("world");
    if (drawn.count && slice_compare(drawn.at[0], fallback) < 0)
        fallback = drawn.at[0];
    h->world_selector = ios_world_selector(h->plan, fallback, drawn);
}

static bool start_registry(struct ios_links *h) {
    struct builder *out = &h->out;
    put_text(out, "import UIKit\n"
                  "func appLinks(_ openAtCreation: Bool = true) -> UnsafeMutableRawPointer? { openAtCreation ? nil : UnsafeMutableRawPointer(bitPattern: 1) }\n");
    if (!h->navigation)
        put_text(out, "extension SessionView { func presentEntries() throws {} }\n");
    if (h->images)
        put_text(out, "func exact_images_snapshot_source(_ raw: UnsafeRawPointer?, _ id: UInt32, _ count: UnsafeMutablePointer<Int>?) -> UnsafePointer<UInt8>? {\n"
                      "  exact_snapshot_side_text(raw, SceneTable.imagesource.rawValue, UInt64(id), count)\n"
                      "}\n");
    if (!h->development && !h->app_modules && !h->worlds && !h->tier2_text
        && selection_plain_text_root(h->plan) && !(plan_populated_tables_mask(h->plan) & ~TEXT_ROOT_TABLES))
        put_text(out, "struct FixedTextPublication {\n"
                      "  var sequence: UInt64 { get { 0 } set {} }\n"
                      "  var unapplied: Bool { get { false } set {} }\n"
                      "  var failure: String? { get { nil } set {} }\n"
                      "}\n"
                      "func initialPublication(_: SessionView.Type) -> FixedTextPublication { .init() }\n"
                      "@inline(__always) func fixedTextRoot(_: SessionView) -> Bool { true }\n");
    if (h->paragraphs)
        TRY(ios_include(h, "swift/InlineParagraph.swift"));
    if (h->sheet_return)
        TRY(ios_include(h, "swift/SheetReturn.swift"));
    if (h->dialog_owner || ((h->owner.enabled || h->owner.reloadable) && h->navigation))
        put_format(out, "\nlet readsFirstSectionTop = {}\n", h->first_section_top);
    return true;
}

static bool menus(struct ios_links *h) {
    struct builder *out = &h->out;
    bool menus = h->bar_menus && h->alerts;
    h->menu_interactions |= menus && h->contexts;
    if (h->separator_keys)
        put_text(out, h->key_surface ? "typealias SeparatorBase = KeyBox\n" : "typealias SeparatorBase = PlatformBox\n");
    if (h->nav_chrome && menus)
        put_text(out, "@MainActor @inline(__always) func settleBarSelection(_ host: SessionView, _ accepted: Bool) {\n"
                      "  BarPop.settle(host, accepted)\n  refreshBarMenus(host)\n}\n");
    if (h->nav_chrome && !menus)
        put_text(out, "@MainActor @inline(__always) func barMenu(_ host: SessionView, _ id: UInt32, _ item: UIBarButtonItem) -> UIMenu? { nil }\n"
                      "@MainActor @inline(__always) func barMenuFlag(_ host: SessionView, _ id: UInt32) -> UInt32 { 0 }\n");
    if (menus) {
        put_text(out, "@MainActor @inline(__always) func menuHitHook(_ view: UIView, _ hit: UIView?) -> UIView? { menuHit(view, hit) }\n");
        if (h->scroll_touch)
            put_text(out, "extension ControlMenuButton: SceneTapTarget {}\n");
        if (h->images)
            TRY(ios_include(h, "swift/MenuSymbol.swift"));
        else
            put_text(out, "@MainActor func menuSymbol(_ host: SessionView, _ scene: Snapshot, _ id: UInt32, render: Bool) -> (key: String?, image: UIImage?) { (nil, nil) }\n");
    } else {
        put_text(out, "@inline(__always) func bindButtonMenu(_ host: SessionView, _ view: UIView, _ node: ExactSceneNode?) {}\n"
                      "@inline(__always) func refreshButtonMenus(_ host: SessionView) {}\n");
    }
    if (!menus || !h->contexts)
        put_text(out, "@inline(__always) func bindLinkMenu(_ host: SessionView, _ view: UIView, _ node: ExactSceneNode?) {}\n");
    return true;
}

static void foreground_blur(struct ios_links *h) {
    struct builder *out = &h->out;
    if (h->foreground_blur) {
        if (h->images)
            put_text(out, "extension SceneImageView: ImageBlurSurface {}\n");
        if (!h->tier2_text)
            put_text(out, "@MainActor @inline(__always) func foregroundGlyphType(_ base: UIView.Type) -> UIView.Type { base }\n");
        put_text(out, "@MainActor func foregroundTextType(_ host: SessionView, _ id: UInt32, _ base: UIView.Type) -> UIView.Type { host.blurLabelType(id, base) }\n"
                      "@MainActor func applyForegroundBlur(_ host: SessionView, _ id: UInt32) { host.configureBlurLabel(id) }\n");
    } else {
        put_text(out, "@MainActor @inline(__always) func foregroundTextType(_ host: SessionView, _ id: UInt32, _ base: UIView.Type) -> UIView.Type { base }\n"
                      "@MainActor @inline(__always) func applyForegroundBlur(_ host: SessionView, _ id: UInt32) {}\n");
    }
}

static void launch_hooks(struct ios_links *h) {
    bool transport = h->transport && h->plan->fetches.count;
    struct builder *out = &h->out;
    put_text(out, "import UIKit\n");
    if (h->development && transport) {
        put_text(out, "@inline(__always) func readLaunchAudit(_ view: SessionView) {}\n");
    } else {
        put_format(out, "typealias LaunchScreen = {}\ntypealias LaunchAppDelegate = {}\n",
                   transport ? "TransportScreen" : "UIViewController", transport ? "TransportAppDelegate" : "UIResponder");
        put_text(out, "@inline(__always) func observeLaunchForeground(_ screen: ScreenController) {}\n"
                      "@inline(__always) func observeLaunchCommit(_ view: SessionView, _ revision: UInt64) {}\n");
    }
    if (!transport)
        put_text(out, "@inline(__always) func prepareAppTransport(_ screen: ScreenController) {}\n"
                      "@inline(__always) func installAppTransport(_ screen: ScreenController, _ view: SessionView) {}\n"
                      "@inline(__always) func pumpAppTransport(_ view: SessionView) {}\n"
                      "@inline(__always) func openAppSession(_ view: SessionView, _ session: UnsafeMutableRawPointer, _ location: String, launching: Bool) -> Bool {\n"
                      "  let bytes = Array(location.utf8)\n"
                      "  return bytes.withUnsafeBufferPointer { exact_session_open(session, $0.baseAddress, $0.count) }\n"
                      "}\n");
    if (h->observation && !(h->development && transport))
        put_text(out, "extension ScreenController { @inline(__always) func armLaunchMark() {} }\n"
                      "extension FrameObserver { @inline(__always) func reportLaunchMark() {} }\n");
}

bool apple_links(const struct plan *plan, struct slice app, struct slice dest, struct slice_list flags,
                 struct slice *error) {
    if (flags.count < 3) {
        *error = TEXT("expected iOS profile, product, SDK and selected Swift flags");
        return false;
    }
    const char *root = getenv("EXACT_ROOT");
    struct manifest manifest = {};
    TRY(manifest_read(app, &manifest, error));
    struct ios_links h = {
        .plan = plan, .app = app, .dest = dest, .manifest = &manifest, .error = error,
        .flags = flags, .name = flags.at[0], .root = root ? slice_of(root) : TEXT("."),
        .simulator = slice_is(flags.at[2], "iphonesimulator"),
        .tier2_text = slice_is(flags.at[1], "tier2"),
    };
    struct ios_header header = {};
    worlds(&h);
    TRY(ios_features(&h));
    h.app_fonts = apple_font_paths(plan, app);
    h.custom_fonts |= h.app_fonts.count != 0;
    TRY(start_registry(&h));
    TRY(ios_header(&h, &header));
    TRY(menus(&h));
    TRY(ios_hooks(&h));
    TRY(ios_feature_hooks(&h));
    ios_acceptance_hooks(&h);
    put_text(&h.out, "}\n");
    TRY(ios_host_hooks(&h));
    foreground_blur(&h);
    if (ios_flag(&h, "CLIPBOARD_WRITER"))
        put_format(&h.out, "let takeClipboardWrites = {}take_clipboard\n",
                   h.captured ? "exact_clock_shown_" : "exact_session_");
    TRY(ios_haptic_hooks(&h));
    launch_hooks(&h);

    struct file_error io;
    if (!directory_make_all(dest, &io)) {
        *error = format("create {}: {}", dest, io.text);
        return false;
    }
    TRY(ios_bridge(&h));
    if (!file_write_text(path_join(dest, TEXT("Links.h")), header.text, &io)
        || !file_write_text(path_join(dest, TEXT("Links.swift")), built(&h.out), &io)) {
        *error = format("write iOS bindings in {}: {}", dest, io.text);
        return false;
    }
    return true;
}

bool ios_background_hooks(struct ios_links *h) {
    struct json tasks = json_member(&h->manifest->json, TEXT("background_tasks"));
    if (tasks.kind == JSON_NULL || (tasks.kind == JSON_ARRAY && !tasks.array.count))
        return true;
    *h->error = TEXT("background_tasks require bundled app bytecode (`app.ts` exporting each declared handler as a zero-argument Contract app source)");
    return false;
}
