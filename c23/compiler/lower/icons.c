// contract/lower/src/icons.rs
#include "lower.h"

enum : size_t { MAX_SVG = 65536 };

MAP(icon_source_map, struct slice, const struct icon_icon *, slice_order);

static bool icons_svg_of(const struct icon_icon *icon, struct home home, struct slice_list *paths,
                         struct lower_reads *reads, struct svg_option *out, struct slice *error);

static struct lower_error icons_refuse(struct slice id, struct slice message, struct syntax_span span) {
    return (struct lower_error){id, message, span};
}

// The text of Rust's `Utf8Error` for `text`, which is false when `text` is valid UTF-8.
static bool icons_utf8_error(struct slice text, struct slice *why) {
    uint32_t at = 0;
    while (at < text.length) {
        uint8_t first = text.at[at];
        if (first < 0x80) {
            at++;
            continue;
        }
        uint32_t width = first >= 0xC2 && first <= 0xDF   ? 2
                         : first >= 0xE0 && first <= 0xEF ? 3
                         : first >= 0xF0 && first <= 0xF4 ? 4
                                                          : 0;
        if (!width) {
            *why = format("invalid utf-8 sequence of {} bytes from index {}", 1, at);
            return true;
        }
        for (uint32_t k = 1; k < width; k++) {
            if (at + k >= text.length) {
                *why = format("incomplete utf-8 byte sequence from index {}", at);
                return true;
            }
            uint8_t next = text.at[at + k];
            uint8_t low = 0x80, high = 0xBF;
            if (k == 1) {
                if (first == 0xE0)
                    low = 0xA0;
                else if (first == 0xED)
                    high = 0x9F;
                else if (first == 0xF0)
                    low = 0x90;
                else if (first == 0xF4)
                    high = 0x8F;
            }
            if (next < low || next > high) {
                *why = format("invalid utf-8 sequence of {} bytes from index {}", k, at);
                return true;
            }
        }
        at += width;
    }
    return false;
}

// The file name of an icon's SVG in a refusal's suggestion: `icon.reply.fill` is `reply-fill`.
static struct slice icons_file_name(struct slice name) {
    while (slice_starts(name, TEXT("icon.")))
        name = slice_from(name, 5);
    return slice_replace(name, TEXT("."), TEXT("-"));
}

static int icons_target_order(const void *a, const void *b) {
    return slice_compare(((const struct icons_target *)a)->name, ((const struct icons_target *)b)->name);
}

// Adds `from` to the target named `name`, which is made when absent.
static void icons_add_target(struct icons_target_list *out, struct slice name, struct slice from) {
    EACH (target, *out) {
        if (slice_equal(target->name, name)) {
            PUSH(&target->from, from);
            return;
        }
    }
    struct icons_target target = {name, {}};
    PUSH(&target.from, from);
    PUSH(out, target);
}

// Adds each key of the object `keys` as a target, from `path.key`.
static void icons_add_keys(struct icons_target_list *out, const struct json *keys, const char *path) {
    struct slice_json_map *map = json_is_object(keys);
    if (!map)
        return;
    EACH (entry, *map)
        icons_add_target(out, entry->key, format("app.json `{}.{}`", path, entry->key));
}

// The manifest `file` under `root`, when it is there and is JSON.
static bool icons_read_manifest(struct slice_option root, struct slice file, struct json *out) {
    if (!root.some)
        return false;
    struct slice text;
    struct file_error read_error;
    if (!file_read_text(path_join(root.value, file), &text, &read_error))
        return false;
    struct slice parse_error;
    return json_parse(text, out, &parse_error);
}

// icons.rs:35-40
struct slice icons_resolved_form(const struct icons_resolved *self) {
    return format("icon|{}|{}|{}|{}", self->sf, self->view_box, self->path, self->svg);
}

// icons.rs:44-46
void icons_mark_refused(struct lower_cx *cx, struct slice_list names) {
    EXTEND(&cx->icons_refused, names);
}

// icons.rs:50-52
bool icons_is_refused(struct lower_cx *cx, struct slice name) {
    return slice_list_has(cx->icons_refused, name);
}

// icons.rs:61-63
bool icons_apple(struct slice target) {
    return slice_in(target, "ios", "macos", "tvos", "watchos");
}

// icons.rs:70-83
struct slice_option icons_drawn(struct slice target, const struct icon_icon *icon, const struct svg *svg) {
    bool template = svg && !svg->not_template.some;
    if (icons_apple(target)) {
        if (icon->sf.some)
            return (struct slice_option){true, TEXT("sf")};
        if (svg && !slice_equal(target, TEXT("watchos")))
            return (struct slice_option){true, TEXT("svg")};
        return (struct slice_option){};
    }
    if (template || (slice_in(target, "web", "linux") && svg))
        return (struct slice_option){true, TEXT("svg")};
    return (struct slice_option){};
}

// icons.rs:92-104
struct slice_slice_option_pair_option icons_written_in(const struct icon_icon *icon,
                                                       struct design_source_list packages,
                                                       struct param_token_list params) {
    struct size_u32_pair_option band = packages_band(icon->written);
    if (band.some) {
        if (band.value.first >= packages.count)
            return (struct slice_slice_option_pair_option){};
        const struct design_source *p = &packages.at[band.value.first];
        if (!p->package.some)
            return (struct slice_slice_option_pair_option){};
        return (struct slice_slice_option_pair_option){true, {p->package.value, p->root}};
    }
    if (icon->written < LOWER_PARAMS_LINE)
        return (struct slice_slice_option_pair_option){};
    size_t at = icon->written - LOWER_PARAMS_LINE;
    if (at >= params.count)
        return (struct slice_slice_option_pair_option){};
    const struct param_token *p = &params.at[at];
    if (!p->package.some)
        return (struct slice_slice_option_pair_option){};
    return (struct slice_slice_option_pair_option){true, {p->package.value, p->root}};
}

// icons.rs:119-135
struct home home_of(const struct icon_icon *icon, struct slice_option app, struct design_source_list packages,
                    struct param_token_list params) {
    struct slice_slice_option_pair_option written = icons_written_in(icon, packages, params);
    if (written.some)
        return (struct home){written.value.second, {true, written.value.first}};
    return (struct home){app, {}};
}

// icons.rs:138-140
struct slice_option home_svg(const struct home *self, struct slice file) {
    if (!self->root.some)
        return (struct slice_option){};
    return (struct slice_option){true, path_join(path_join(self->root.value, TEXT("assets")), file)};
}

// icons.rs:156-169
bool home_read(const struct home *self, struct slice file, struct u8_list *out, struct slice *error) {
    if (!self->root.some) {
        *error = TEXT("the asset has no app directory");
        return false;
    }
    struct slice root = self->root.value;
    struct slice path = path_join(path_join(root, TEXT("assets")), file);
    if (!self->package.some) {
        struct file_error read_error;
        if (file_read(path, out, &read_error))
            return true;
        *error = format("{}: {}", home_shown(self, file), read_error.text);
        return false;
    }
    struct unread why;
    if (confined_read(path, root, out, &why))
        return true;
    switch (why.kind) {
    case UNREAD_LEAVES:
        *error = format(
            "{} leaves the package (a link to a file outside its `assets/`): a package's SVG is its own file",
            home_shown(self, file));
        break;
    case UNREAD_MISSING:
        *error = format("{}: {}", home_shown(self, file), why.missing);
        break;
    case UNREAD_FAILED:
        *error = format("{}: {}", home_shown(self, file), why.failed);
        break;
    }
    return false;
}

// icons.rs:172-177
struct slice home_shown(const struct home *self, struct slice file) {
    if (self->package.some)
        return format("the package `{}`'s `assets/{}`", self->package.value, file);
    return format("`assets/{}`", file);
}

// icons.rs:186-231
// An icon's SVG as the build reads it: none without one; refused where its path has a `|` (it
// joins the source form's parts), it is not under its design file's `assets/` (the app's, or its
// package's), it doesn't read as one, a template is over its size (its path travels in the plan
// and in every literal source), or a package's is no template (stage 13, Q2: non-template files
// are loaded from the app's `assets/` only).
static bool icons_svg_of(const struct icon_icon *icon, struct home home, struct slice_list *paths,
                         struct lower_reads *reads, struct svg_option *out, struct slice *error) {
    *out = (struct svg_option){};
    if (!icon->svg.some)
        return true;
    struct slice file = icon->svg.value;
    if (!home.root.some) {
        *error = format(
            "`{}`: an icon's SVG is under the app's `assets/`; compile this source with `compile_path`",
            icon->name);
        return false;
    }
    if (slice_contains(file, TEXT("|"))) {
        *error = format("`{}`: an SVG's path has no `|`", icon->name);
        return false;
    }
    if (paths) {
        struct slice_option path = home_svg(&home, file);
        if (path.some)
            PUSH(paths, path.value);
    }
    struct u8_list bytes = {};
    struct slice why;
    if (!home_read(&home, file, &bytes, &why)) {
        *error = format("`{}`: {}", icon->name, why);
        return false;
    }
    if (reads) {
        struct slice path = home_svg(&home, file).value;
        struct u8_x32 digest = cx_digest(bytes);
        struct asset_read read = {};
        if (home.package.some && home.root.some)
            read = (struct asset_read){.kind = ASSET_READ_PACKAGE_ICON,
                                       .package_icon = {path, home.root.value, digest}};
        else
            read = (struct asset_read){.kind = ASSET_READ_SVG, .svg = {path, {true, digest}}};
        PUSH(&reads->assets, read);
    }
    struct slice text = {(const char *)bytes.at, bytes.count};
    struct slice cause;
    struct svg parsed = {};
    if (icons_utf8_error(text, &cause) || !icon_svg_read(text, &parsed, &cause)) {
        *error = format("`{}`: {}: {}", icon->name, home_shown(&home, file), cause);
        return false;
    }
    if (!parsed.not_template.some && bytes.count > MAX_SVG)
        cause = format("it is over {} KiB", (uint32_t)(MAX_SVG / 1024));
    else if (parsed.not_template.some && home.package.some)
        cause = format(
            "a package's pictures are one-colour templates in v1 ({}), and this is not ({}). To fix it, {}",
            TEMPLATE, parsed.not_template.value, parsed.fix);
    else {
        *out = (struct svg_option){true, parsed};
        return true;
    }
    *error = format("`{}`: {}: {}", icon->name, home_shown(&home, file), cause);
    return false;
}

// icons.rs:267-269
struct slice icons_target_described(const struct icons_target *self) {
    return format("{} ({})", self->name, slice_join(self->from, TEXT(", ")));
}

// icons.rs:275-316
struct icons_target_list icons_targets(struct slice_option root, const struct json *admitted) {
    struct icons_target_list out = {};
    struct json owned = {};
    const struct json *app = nullptr;
    if (admitted) {
        if (admitted->kind == JSON_NULL)
            return out;
        app = admitted;
    } else {
        if (!icons_read_manifest(root, TEXT(".shells/app.json"), &owned)
            && !icons_read_manifest(root, TEXT("app.json"), &owned))
            return out;
        app = &owned;
    }
    static const struct slice TARGET_DIRS[] = {TEXT("android"), TEXT("linux"), TEXT("web"), TEXT("windows")};
    for (uint32_t i = 0; i < sizeof TARGET_DIRS / sizeof *TARGET_DIRS; i++) {
        struct slice dir = TARGET_DIRS[i];
        if (root.some && path_is_file(path_join(path_join(root.value, dir), TEXT("Cargo.toml"))))
            icons_add_target(&out, dir, format("the `{}/` crate", dir));
    }
    struct json host = json_member(app, TEXT("host"));
    struct json deploy = json_member(app, TEXT("deploy"));
    struct json store = json_member(&deploy, TEXT("store"));
    struct json binaries = json_member(&deploy, TEXT("binaries"));
    icons_add_keys(&out, &host, "host");
    icons_add_keys(&out, &store, "deploy.store");
    icons_add_keys(&out, &binaries, "deploy.binaries");
    SORT(&out, icons_target_order);
    return out;
}

// icons.rs:322-449
struct lower_error_list icons_declare(struct lower_cx *cx, struct icon_icon_list icons,
                                      struct home (*home)(void *context, const struct icon_icon *),
                                      void *home_context,
                                      struct syntax_span (*span)(void *context, uint32_t, uint32_t),
                                      void *span_context, bool (*exported)(void *context, struct slice),
                                      void *exported_context) {
    struct icons_target_list targets = icons_target_list_clone(cx->targets);
    struct lower_error_list errors = {};
    struct icons_resolved_list out = {};
    struct icon_source_map sources = {};
    for (uint32_t i = 0; i < icons.count; i++) {
        const struct icon_icon *icon = &icons.at[i];
        struct syntax_span at = span(span_context, icon->line, icon->col);
        struct home h = home(home_context, icon);
        struct slice_list *paths = cx->icon_paths.some ? &cx->icon_paths.value : nullptr;
        struct lower_reads *reads = cx->reads.some ? &cx->reads.value : nullptr;
        struct svg_option svg = {};
        struct slice why;
        if (!icons_svg_of(icon, h, paths, reads, &svg, &why)) {
            PUSH(&errors, icons_refuse(TEXT("forma-icon-svg"), why, at));
            continue;
        }
        bool template = svg.some && !svg.value.not_template.some;
        struct icons_resolved resolved = {
            .name = icon->name,
            .sf = icon->sf.some ? icon->sf.value : TEXT(""),
            .view_box = svg.some ? svg.value.view_box : TEXT(""),
            .path = template ? (svg.value.even_odd ? format("{}{}", SYMBOLS_ICON_EVEN_ODD, svg.value.path)
                                                   : svg.value.path)
                             : TEXT(""),
            .svg = icon->svg.some ? icon->svg.value : TEXT(""),
        };
        // Aliases share their source declaration's line. Material names are annotations.
        if (icon->line == icon->written) {
            bool fresh;
            const struct icon_icon **first =
                icon_source_map_entry(&sources, icons_resolved_form(&resolved), &fresh);
            if (fresh)
                *first = icon;
            if ((*first)->written != icon->written)
                PUSH(&errors,
                     icons_refuse(
                         TEXT("forma-icon-duplicate"),
                         format(
                             "`{}` and `{}` have identical icon sources: alias one to the other (`{} = {}`)",
                             (*first)->name, icon->name, icon->name, (*first)->name),
                         at));
        }
        for (uint32_t t = 0; t < targets.count; t++) {
            struct slice target = targets.at[t].name;
            if (icons_drawn(target, icon, svg.some ? &svg.value : nullptr).some)
                continue;
            if (svg.some && icon->svg.some && slice_is(target, "watchos")) {
                PUSH(&errors, icons_refuse(TEXT("forma-icon-missing"),
                                           format("{} has no source for {}: a watch draws an icon only as an "
                                                  "SF Symbol (an `sf` source)",
                                                  icon->name, target),
                                           at));
            } else if (svg.some && icon->svg.some) {
                struct slice file = icon->svg.value;
                struct slice_option step = icons_without(target);
                struct slice not_template =
                    svg.value.not_template.some ? svg.value.not_template.value : TEXT("");
                PUSH(&errors,
                     icons_refuse(
                         TEXT("forma-icon-svg"),
                         format("`{}`: {} is no one-colour shape ({}), and the app ships {}, which draws an "
                                "icon only as {}{} (the web, Linux, iOS, macOS and tvOS also draw "
                                "non-template SVG files). To fix it, {}; or start from an SVG already in "
                                "that form (Material Symbols' are){}",
                                icon->name, home_shown(&h, file), not_template, target, TEMPLATE,
                                icons_apple(target) ? TEXT(" or as an SF Symbol (an `sf` source)") : TEXT(""),
                                svg.value.fix,
                                step.some ? format(". Not shipping {}? {} removes it", target, step.value)
                                          : TEXT("")),
                         at));
            } else if (!svg.some && !icons_apple(target)) {
                // A bare SF Symbol blank on the web alone is one line of a build (the CLI's `web_only`).
                struct slice file = icons_file_name(icon->name);
                struct slice_list blank = {};
                for (uint32_t u = 0; u < targets.count; u++) {
                    struct slice name = targets.at[u].name;
                    if (!icons_apple(name))
                        PUSH(&blank, slice_equal(name, TEXT("web")) ? TEXT("the web") : name);
                }
                // An SF Symbol that is a role's Apple name is that role, which every host draws.
                struct slice sf = TEXT("");
                if (icon->sf.some) {
                    struct slice_option role = symbols_role_by_apple_name(icon->sf.value);
                    if (role.some) {
                        sf = format(". With no SVG for it, declare no icon and write `symbol:{}`, the role "
                                    "Apple draws as `{}`, which every host draws",
                                    role.value, icon->sf.value);
                    } else {
                        struct slice draws = blank.count == 1
                                                 ? format("{} draws", blank.at[0])
                                                 : format("{} draw", slice_join(blank, TEXT(" and ")));
                        bool web_only = blank.count == 1 && slice_equal(blank.at[0], TEXT("the web"));
                        sf = format(". With no SVG for it, declare no icon and write `symbol:sf/{}` where it "
                                    "is used: Apple draws it, and {} it blank, {}",
                                    icon->sf.value, draws,
                                    web_only ? TEXT("which the build says in one warning")
                                             : TEXT("with a warning at each use"));
                    }
                }
                struct slice_option step = icons_without(target);
                PUSH(&errors,
                     icons_refuse(TEXT("forma-icon-missing"),
                                  format("{} has no source for {}, which draws an icon only from an `svg` "
                                         "source: add `svg \"icons/{}.svg\"`, with `assets/icons/{}.svg` "
                                         "drawn as {} (a Material Symbols SVG is){}{}",
                                         icon->name, target, file, file, TEMPLATE, sf,
                                         step.some
                                             ? format(". Not shipping {}? {} removes it", target, step.value)
                                             : TEXT("")),
                                  at));
            } else {
                PUSH(&errors, icons_refuse(TEXT("forma-icon-missing"),
                                           format("{} has no source for {}", icon->name, target), at));
            }
        }
        PUSH(&out, resolved);
    }
    // One whose SVG was refused is out of the table; its uses say no more.
    struct slice_list refused = {};
    for (uint32_t i = 0; i < icons.count; i++) {
        bool found = false;
        for (uint32_t r = 0; r < out.count; r++)
            found |= slice_equal(out.at[r].name, icons.at[i].name);
        if (!found)
            PUSH(&refused, icons.at[i].name);
    }
    icons_mark_refused(cx, refused);
    struct slice_list kept = {};
    for (uint32_t r = 0; r < out.count; r++) {
        if (exported(exported_context, out.at[r].name))
            PUSH(&kept, out.at[r].name);
    }
    cx->icons = out;
    cx->targets = targets;
    cx->icons_used = kept;
    cx->icons_computed = false;
    return errors;
}

// icons.rs:453-460
void icons_clear(struct lower_cx *cx, struct icons_target_list targets) {
    cx->icons.count = 0;
    cx->targets = targets;
    cx->icons_refused.count = 0;
    cx->icons_used.count = 0;
    cx->icons_computed = false;
    cx->icons_read = true;
}

// icons.rs:464-473
struct icons_resolved_option icons_named(struct lower_cx *cx, struct slice name) {
    if (slice_starts(name, TEXT("sf/"))) {
        struct slice sf = slice_from(name, 3);
        for (uint32_t i = 0; i < cx->icons.count; i++) {
            if (sf.length && slice_equal(cx->icons.at[i].sf, sf))
                return (struct icons_resolved_option){true, icons_resolved_clone(&cx->icons.at[i])};
        }
        return (struct icons_resolved_option){};
    }
    for (uint32_t i = 0; i < cx->icons.count; i++) {
        if (slice_equal(cx->icons.at[i].name, name))
            return (struct icons_resolved_option){true, icons_resolved_clone(&cx->icons.at[i])};
    }
    return (struct icons_resolved_option){};
}

// icons.rs:478-485
struct slice_option icons_role_or_accessory(struct lower_cx *cx, struct slice name) {
    struct slice_option role = generated_symbol_role(name);
    if (role.some)
        return role;
    struct icons_resolved_option icon = icons_named(cx, name);
    if (!icon.some)
        return (struct slice_option){};
    struct slice_option accessory = generated_symbol_role(icon.value.sf);
    if (accessory.some && slice_in(accessory.value, "forward-chevron", "checkmark", "info"))
        return accessory;
    return (struct slice_option){};
}

// icons.rs:488-492
void icons_used(struct lower_cx *cx, struct slice icon) {
    if (!slice_list_has(cx->icons_used, icon))
        PUSH(&cx->icons_used, icon);
}

// icons.rs:495-497
void icons_computed(struct lower_cx *cx) {
    cx->icons_computed = true;
}

// icons.rs:501-505
struct icons_target_list icons_shipped(struct lower_cx *cx) {
    struct icons_target_list targets = icons_target_list_clone(cx->targets);
    RETAIN(t, &targets, !cx->named_host.some || slice_equal(t->name, cx->named_host.value));
    return targets;
}

// icons.rs:508-513
bool icons_concerns_ios(struct lower_cx *cx) {
    if (cx->named_host.some)
        return slice_equal(cx->named_host.value, TEXT("ios"));
    if (cx->targets.count == 0)
        return true;
    for (uint32_t i = 0; i < cx->targets.count; i++) {
        if (slice_equal(cx->targets.at[i].name, TEXT("ios")))
            return true;
    }
    return false;
}

// icons.rs:516-520
struct icons_target_list icons_non_apple_targets(struct lower_cx *cx) {
    struct icons_target_list targets = icons_shipped(cx);
    RETAIN(t, &targets, !icons_apple(t->name));
    return targets;
}

// icons.rs:525-527
struct slice_option icons_without(struct slice target) {
    if (slice_in(target, "linux", "android"))
        return (struct slice_option){true, format("removing `{}` from `app.json`", target)};
    return (struct slice_option){};
}

// icons.rs:531-537
struct icons_resolved_list icons_kept(struct lower_cx *cx) {
    struct icons_resolved_list out = {};
    for (uint32_t i = 0; i < cx->icons.count; i++) {
        if (cx->icons_computed || slice_list_has(cx->icons_used, cx->icons.at[i].name))
            PUSH(&out, icons_resolved_clone(&cx->icons.at[i]));
    }
    return out;
}
