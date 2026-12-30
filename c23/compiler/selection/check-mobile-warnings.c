// contract/cli/src/{admission_sites,page_growth}.rs
#include "check-mobile.h"
#include "apk-resources.h"
#include "queries.h"
#include "../driver/ios-presenter.h"
#include "../base/file.h"

struct mobile_warning {
    struct slice message;
    struct admission_site_set sites;
};
LIST(mobile_warning_list, struct mobile_warning);

static void warn(struct mobile_warning_list *warnings, struct admission_site site, struct slice message) {
    EACH (warning, *warnings)
        if (slice_equal(warning->message, message)) {
            admission_site_set_add(&warning->sites, site);
            return;
        }
    struct mobile_warning warning = {.message = message};
    admission_site_set_add(&warning.sites, site);
    PUSH(warnings, warning);
}

static struct admission_site binding_site(uint32_t node, uint32_t binding) {
    return (struct admission_site){.kind = ADMISSION_SITE_NODE_BINDING, .node_binding = {node, binding}};
}

static bool varies(const struct plan *plan, struct plan_code subject) {
    struct u32_set seen = {};
    struct u32_list pending = {};
    for (;;) {
        struct bytecode_instruction_bytecode_decode_error_result_list code =
            bytecode_instructions_of(plan_code_at(plan, subject));
        struct bytecode_instruction tail[4] = {};
        uint32_t count = 0;
        bool stack = false;
        EACH (step, code) {
            if (!step->ok)
                continue;
            struct bytecode_instruction op = step->value;
            tail[count++ % 4] = op;
            stack |= op.op == OPCODE_CALL && op.args.at[0] == STDLIB_STACK;
        }
        // A written list or a short slice has the height its author saw.
        struct bytecode_instruction last = tail[(count + 2) % 4];
        struct bytecode_instruction start = tail[count % 4];
        struct bytecode_instruction end = tail[(count + 1) % 4];
        bool few = count >= 4 && start.op == OPCODE_NUMBER && end.op == OPCODE_NUMBER
                   && last.op == OPCODE_CALL && last.args.at[0] == STDLIB_SLICE && end.number - start.number <= 5;
        if (!stack && !few && !(count >= 2 && last.op == OPCODE_LIST)) {
            EACH (step, code) {
                if (!step->ok)
                    continue;
                struct bytecode_instruction op = step->value;
                if (op.op == OPCODE_LOAD_PARAM || op.op == OPCODE_LOAD_RESOURCE || op.op == OPCODE_LOAD_SLOT)
                    return true;
                if (op.op == OPCODE_LOAD_DERIVE && u32_set_add(&seen, op.args.at[0]))
                    PUSH(&pending, (uint32_t)op.args.at[0]);
            }
        }
        if (!pending.count)
            return false;
        subject = plan->derives.at[pending.at[--pending.count]].body;
    }
}

static bool layers(const struct plan *plan, uint32_t region) {
    EACH (node, plan->nodes) {
        if (node->parent.some || !node->arm.some || plan_arm(plan, node->arm.value)->region != region)
            continue;
        EACH (id, bindings_range_iter(node->bindings)) {
            struct bindings_row binding = plan_binding(plan, *id);
            if (!bindings_row_is_style(binding, GENERATED_STYLE_ID_POSITION_TYPE))
                continue;
            struct slice_option position = bindings_row_direct_text(binding, plan);
            if (position.some && slice_is(position.value, "absolute"))
                return true;
        }
    }
    return false;
}

static bool stacks(const struct plan *plan, const struct nodes_row *node) {
    bool row = false;
    EACH (id, bindings_range_iter(node->bindings)) {
        struct bindings_row binding = plan_binding(plan, *id);
        struct slice_option word = bindings_row_direct_text(binding, plan);
        if (bindings_row_is_style(binding, GENERATED_STYLE_ID_FLEX_WRAP)
            && (!word.some || !slice_is(word.value, "nowrap")))
            return true;
        if (bindings_row_is_style(binding, GENERATED_STYLE_ID_FLEX_DIRECTION))
            row |= !word.some || slice_starts(word.value, TEXT("row"));
    }
    return !row;
}

static bool grows(const struct plan *plan, const struct nodes_row *node) {
    if (node->node_type != GENERATED_NODE_TYPE_VIEW)
        return false;
    EACH (id, bindings_range_iter(node->bindings)) {
        struct bindings_row binding = plan_binding(plan, *id);
        if (bindings_row_is_style(binding, GENERATED_STYLE_ID_HEIGHT)) {
            struct plan_value_option value = code_binding_literal_value(plan, binding);
            if (!value.some)
                return false;
            struct slice_option height = plan_value_as_str(&value.value);
            if (!height.some || !slice_in(height.value, "auto", "100%", "100vh", "100dvh", "100svh"))
                return false;
        }
        if (bindings_row_is_style(binding, GENERATED_STYLE_ID_MAX_HEIGHT)
            || bindings_row_is_style(binding, GENERATED_STYLE_ID_OVERFLOW_X)
            || bindings_row_is_style(binding, GENERATED_STYLE_ID_OVERFLOW_Y)
            || bindings_row_is_prop(binding, GENERATED_PROP_ID_POPOVER))
            return false;
        if (bindings_row_is_prop(binding, GENERATED_PROP_ID_SEMANTIC_TAG)) {
            struct slice_option tag = bindings_row_direct_text(binding, plan);
            if (tag.some && slice_is(tag.value, "dialog"))
                return false;
        }
    }
    return true;
}

static void unscrolled_rows(const struct plan *plan, struct mobile_warning_list *warnings) {
    struct component_cache cache = {};
    struct mounts_mounts mounts = mounts_mounts_new(plan, &cache);
    for (uint32_t i = 0; i < plan->regions.count; ++i) {
        const struct regions_row *each = &plan->regions.at[i];
        if (each->kind != REGION_KIND_EACH || !varies(plan, each->subject) || layers(plan, i))
            continue;
        struct nodes_row row = {.parent = each->parent, .arm = each->arm};
        struct u32_list around = mounts_mounts_ancestors(&mounts, &row);
        if (!around.count || !stacks(plan, &plan->nodes.at[around.at[0]]))
            continue;
        bool unbounded = true;
        EACH (parent, around)
            if (!grows(plan, &plan->nodes.at[*parent])) {
                unbounded = false;
                break;
            }
        if (!unbounded)
            continue;
        struct admission_site site = {.kind = ADMISSION_SITE_NODE, .node = around.at[0]};
        warn(warnings, site,
             TEXT("This box repeats rows and nothing around it scrolls. A browser scrolls a page that is taller "
                  "than its window, but this host does not, so the last rows can be out of reach. Put the page "
                  "in `scroll width=\"100%\" height=\"100%\":`. Ignore this if the rows always fit the smallest "
                  "window. A list that ends in `.slice(0, 5)`, or fewer, is not reported."));
        return;
    }
}

static bool binds(const struct plan *plan, const struct nodes_row *node, enum generated_prop_id id) {
    EACH (binding, bindings_range_iter(node->bindings))
        if (bindings_row_is_prop(plan_binding(plan, *binding), id))
            return true;
    return false;
}

static struct u32_set heard_keys(const struct plan *plan) {
    struct component_cache cache = {};
    struct mounts_mounts mounts = mounts_mounts_new(plan, &cache);
    struct u32_set bubbling = code_bubbling_keys(plan), heard = {};
    EACH (surface, plan->nodes) {
        if ((surface->node_type != GENERATED_NODE_TYPE_VIEW && surface->node_type != GENERATED_NODE_TYPE_CANVAS)
            || !sites_handles(plan, surface, EVENT_KIND_KEY) || !binds(plan, surface, GENERATED_PROP_ID_TAB_INDEX))
            continue;
        struct u32_list around = mounts_mounts_ancestors(&mounts, surface);
        bool bubbles = true;
        for (uint32_t i = 0; i <= around.count; i++) {
            const struct nodes_row *node = i ? &plan->nodes.at[around.at[i - 1]] : surface;
            EACH (id, handlers_range_iter(node->handlers)) {
                const struct handlers_row *handler = plan_handler(plan, *id);
                if (handler->event == EVENT_KIND_KEYCAPTURE)
                    u32_set_add(&heard, *id);
                else if (handler->event == EVENT_KIND_KEY && bubbles) {
                    u32_set_add(&heard, *id);
                    bubbles = u32_set_has(bubbling, handler->action);
                }
            }
        }
    }
    return heard;
}

struct animation_warning {
    const struct plan *plan;
    bool exit, plays, paints;
};

static bool read_animation(void *context, struct plan_value value) {
    struct animation_warning *frames = context;
    struct computed_declaration_option list = motion_parse_keyframe_animation(frames->plan, frames->exit, &value);
    if (!list.some)
        return false;
    if (list.value.kind == COMPUTED_DECLARATION_KEYFRAME_ANIMS) {
        frames->plays = true;
        EACH (anim, list.value.keyframe_anims.entries)
            EACH (stop, anim->stops)
                frames->paints |= stop->background.some;
    }
    return true;
}

static void android_uses(const struct plan *plan, struct mobile_warning_list *warnings) {
    struct u32_set photos = {}, heard = heard_keys(plan);
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        struct u32_u32_pair_option drag = presentation_drag(plan, i, true);
        if (drag.some)
            u32_set_add(&photos, drag.value.first);
    }
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        const struct nodes_row *node = &plan->nodes.at[i];
        EACH (id, handlers_range_iter(node->handlers)) {
            enum event_kind event = plan_handler(plan, *id)->event;
            if (u32_set_has(heard, *id))
                continue;
            struct slice sends;
            if (event == EVENT_KIND_KEY && !sites_is_own_spinbutton(plan, node))
                sends = TEXT("sends `keydown` only to a `canvas` or `view` with `tabindex`, and to what is around it");
            else if (event == EVENT_KIND_KEYCAPTURE)
                sends = TEXT("sends `keycapture` only around a `canvas` or `view` with `tabindex` and `keydown`");
            else if (event == EVENT_KIND_KEYUP)
                sends = TEXT("does not send `keyup`");
            else
                continue;
            warn(warnings, (struct admission_site){.kind = ADMISSION_SITE_HANDLER, .handler = {i, *id}},
                 format("Android {}, so this action never runs, even with a hardware keyboard. Offer the same "
                        "action as a button, or as `submit` on a field.", sends));
        }
        EACH (id, bindings_range_iter(node->bindings)) {
            struct bindings_row binding = plan_binding(plan, *id);
            bool exit = bindings_row_is_style(binding, GENERATED_STYLE_ID_EXIT_ANIMATION);
            if (!exit && !bindings_row_is_style(binding, GENERATED_STYLE_ID_ANIMATION))
                continue;
            struct animation_warning frames = {.plan = plan, .exit = exit};
            if (code_binding_closed_values(plan, binding, read_animation, &frames) && !frames.plays)
                continue;
            if (!exit && (presentation_may_have_gesture(plan, node) || u32_set_has(photos, i)))
                warn(warnings, binding_site(i, *id), TEXT("Android does not play `animation` on a box that a "
                    "`gesture` or `transformDragFor` moves. Put the animation on a box around it or inside it."));
            else if (frames.paints)
                warn(warnings, binding_site(i, *id), TEXT("Android does not play `background-color` keyframes. "
                    "The view keeps its resting background."));
        }
    }
}

static void shared_elements(const struct plan *plan, struct mobile_warning_list *warnings) {
    struct component_cache cache = {};
    struct mounts_mounts mounts = mounts_mounts_new(plan, &cache);
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        const struct nodes_row *node = &plan->nodes.at[i];
        EACH (id, bindings_range_iter(node->bindings)) {
            if (!bindings_row_is_prop(plan_binding(plan, *id), GENERATED_PROP_ID_SHARED_ELEMENT))
                continue;
            bool page = false;
            if (plan->router.some)
                EACH (parent, mounts_mounts_ancestors(&mounts, node))
                    page |= binds(plan, &plan->nodes.at[*parent], GENERATED_PROP_ID_NAVIGATION_KEY);
            if (page)
                break;
            struct slice message = TEXT("iOS moves a `sharedElement` only between two screens of a stack. "
                                        "On one screen the element shows in its new place at once.");
            if (node->node_type == GENERATED_NODE_TYPE_TEXT)
                message = format("{} To move a label on one screen, keep it mounted in one row with "
                                 "`-exact-layout-transition`, and put only what appears beside it in an `if`.", message);
            warn(warnings, binding_site(i, *id), message);
            break;
        }
    }
}

static void silent_attributes(const struct plan *plan, bool ios, struct mobile_warning_list *warnings) {
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        EACH (id, bindings_range_iter(plan->nodes.at[i].bindings)) {
            struct bindings_row binding = plan_binding(plan, *id);
            struct generated_prop_id_option prop = generated_prop_id_from_wire(binding.id);
            if (!prop.some || !bindings_row_is_prop(binding, prop.value)
                || (!ios && prop.value != GENERATED_PROP_ID_ACCESSIBILITY_READ_ONLY))
                continue;
            const struct widget_aria *attr = generated_prop_id_widget_aria(prop.value);
            if (attr)
                warn(warnings, binding_site(i, *id),
                     format("{} does not tell its screen reader about `{}`. What people need to know there "
                            "belongs in the `aria-label` of the element.", ios ? TEXT("iOS") : TEXT("Android"),
                            attr->name));
        }
    }
}

static const struct slice standalone_build =
    TEXT("On a Mac with an Exact checkout, `exact dev ios` builds that app and opens it.");

static void development_styles(const struct plan *plan, bool canvas, struct mobile_warning_list *warnings) {
    bool linked = !canvas && select_tier2(plan);
    for (uint32_t i = 0; i < plan->nodes.count; ++i) {
        const struct nodes_row *node = &plan->nodes.at[i];
        EACH (id, bindings_range_iter(node->bindings)) {
            struct bindings_row binding = plan_binding(plan, *id);
            if (!bindings_row_is_style(binding, GENERATED_STYLE_ID_TEXT_WRAP_STYLE) || ios_inactive_site(plan, i))
                continue;
            struct slice_option word = bindings_row_direct_text(binding, plan);
            struct slice value = word.some ? format("=\"{}\"", word.value) : TEXT("");
            struct slice message = format("The iOS development app cannot present `text-wrap-style{}`. "
                                          "Remove the style.", value);
            if (linked)
                message = format("{} A standalone app presents it. {}", message, standalone_build);
            warn(warnings, binding_site(i, *id), message);
        }
    }
}

static bool nonempty(struct json obj, const char *key) {
    struct json array = json_member(&obj, slice_of(key));
    return array.kind == JSON_ARRAY && array.array.count;
}

static bool blank_icon(struct json manifest) {
    if (!nonempty(manifest, "icons") || nonempty(manifest, "alternate_icons"))
        return false;
    struct json icons = json_member(&manifest, TEXT("icons"));
    EACH (item, icons.array) {
        struct json src = json_member(item, TEXT("src"));
        struct json sizes = json_member(item, TEXT("sizes"));
        if (src.kind == JSON_STRING && slice_ends(slice_lower(src.string), TEXT(".png"))
            && sizes.kind == JSON_STRING && slice_is(sizes.string, "1024x1024"))
            return false;
    }
    return true;
}

static void host_warning(struct compile_error_list *warnings, struct slice setting, struct slice message) {
    PUSH(warnings, {.pass = TEXT("mobile-warning"), .id = setting, .message = message});
}

static void settings(struct json manifest, bool ios, bool collection, bool drawers, struct compile_error_list *out) {
    EACH (key, TEXTS(TEXT("shortcuts"), TEXT("file_handlers"))) {
        struct json value = json_member(&manifest, *key);
        if (value.kind == JSON_ARRAY && value.array.count)
            host_warning(out, *key, format("`{}` in app.json has no effect on {}. Only a web app uses it.", *key,
                                           ios ? TEXT("ios") : TEXT("android")));
    }
    if (ios && blank_icon(manifest))
        host_warning(out, TEXT("icons"), TEXT("No PNG in `icons` of app.json has `\"sizes\": \"1024x1024\"`, so "
                                              "the app that `exact build ios` links whole has a blank icon. List "
                                              "an opaque PNG of 1024 × 1024 pixels with that size."));
    if (!nonempty(manifest, "widgets"))
        return;
    if (!ios) {
        host_warning(out, TEXT("widgets"),
                     TEXT("`widgets` in app.json has no effect on android. An iPhone app has them: run `exact build ios`."));
        return;
    }
    struct json widgets = json_member(&manifest, TEXT("widgets"));
    struct slice_set missing = {};
    EACH (item, widgets.array) {
        struct json kind = json_member(item, TEXT("kind"));
        if (kind.kind == JSON_STRING && (collection || drawers || !json_get(item, TEXT("refresh"))))
            slice_set_add(&missing, kind.string);
    }
    EACH (kind, missing) {
        struct slice why = collection || drawers
            ? format("An app with {} gives its widgets no values yet.", collection ? TEXT("a collection") : TEXT("canvas drawers"))
            : TEXT("An iPhone calls no function for it: name a `derive`, `state` or `resource` of the root component in `refresh`.");
        host_warning(out, TEXT("widgets"), format("widget {}: on the Home Screen it shows only the app's name. {}", *kind, why));
    }
}

static bool rust_disabled(const struct json *policy) {
    struct json platforms = json_member(policy, TEXT("platforms"));
    struct json ios = json_member(&platforms, TEXT("ios"));
    struct json layers[] = {*policy, json_member(policy, TEXT("dev")), ios, json_member(&ios, TEXT("dev"))};
    bool disabled = false;
    for (size_t i = 0; i < sizeof layers / sizeof *layers; i++) {
        struct json mode = layers[i];
        if (mode.kind == JSON_OBJECT)
            mode = json_member(&mode, TEXT("mode"));
        if (mode.kind == JSON_BOOL)
            disabled = !mode.boolean;
        else if (mode.kind == JSON_STRING)
            disabled = slice_is(mode.string, "off");
    }
    return disabled;
}

// Keep the development host's native requirements in sync with app.schema.json.
static struct slice native_setting(const struct manifest *app, struct slice key, const struct json *value) {
    const struct json *impact = schema_resolve(format("/properties/{}/x-ios-impact", key));
    if (!impact || impact->kind != JSON_STRING || !slice_is(impact->string, "native-binary")
        || slice_in(key, "grants", "protocol_handlers", "apple", "config", "packages"))
        return (struct slice){};
    if ((slice_is(key, "frame_health") && !manifest_frame_health_core(app))
        || (slice_is(key, "rust") && rust_disabled(value))
        || (slice_is(key, "color_scheme_dark") && !json_get(value, TEXT("icons"))))
        return (struct slice){};
    if (slice_in(key, "worlds", "surfaces") && value->kind == JSON_OBJECT)
        return value->object.count ? format("build a standalone app on macOS to link the Rust crates in `{}`", key)
                                   : (struct slice){};
    if (value->kind == JSON_ARRAY) {
        if (!value->array.count && slice_in(key, "link", "modules", "launch", "widgets", "live_activities",
                                            "data", "background_tasks"))
            return (struct slice){};
        if (slice_is(key, "modules")) {
            bool web_only = true;
            EACH (item, value->array)
                web_only &= item->kind == JSON_STRING && slice_is(item->string, "app-sources");
            if (web_only)
                return (struct slice){};
        }
        if (slice_is(key, "link")) {
            EACH (item, value->array)
                if (item->kind == JSON_STRING && slice_is(item->string, "sqlite"))
                    return TEXT("`link` requests `sqlite`, excluded from prebuilt hosts (rules/DEFERRED.md)");
            return format("`link` requests native capabilities: {}", json_print(*value));
        }
    }
    return format("`{}` requires a native iOS binary", key);
}

static void local_module(const struct plan *plan, const struct manifest *app, struct compile_error_list *out) {
    bool local = false;
    EACH (package, apk_package_extensions(plan))
        local |= slice_starts(package->value, TEXT("local/"));
    if (!local || app->json.kind != JSON_OBJECT)
        return;
    struct slice_list details = {};
    struct slice setting = {};
    EACH (pair, app->json.object) {
        struct slice detail = native_setting(app, pair->key, &pair->value);
        if (detail.length) {
            if (!setting.length)
                setting = format("/{}", pair->key);
            PUSH(&details, detail);
        }
    }
    EACH (hatch, plan->hatches)
        PUSH(&details, format("plan declares native hatch `{}`", plan_str(plan, hatch->word)));
    if (details.count)
        PUSH(out, {.pass = TEXT("module-warning"), .id = setting.length ? setting : TEXT("modules"),
                   .message = format("The prebuilt hosts of `exact dev ios` cannot run this app with its own "
                                     "module. {}.", slice_join(details, TEXT(". ")))});
}

void check_mobile_warnings(const struct plan *plan, const struct source_map *map, struct slice host,
                           bool admitted, bool strict, struct compile_error_list *out) {
    bool ios = slice_is(host, "ios");
    bool canvas = false, drawers = false;
    if (ios) {
        EACH (node, plan->nodes)
            canvas |= node->node_type == GENERATED_NODE_TYPE_CANVAS;
        if (canvas && map->sources && map->sources->paths.count) {
            struct slice root;
            struct compile_error_list errors = {};
            drawers = driver_app_root(map->sources->paths.at[0], &root, &errors)
                      && path_is_file(path_join(root, TEXT("data/Cargo.toml")));
        }
    }
    struct json manifest = map->sources && map->sources->manifest.some ? map->sources->manifest.value.json : json_null();
    settings(manifest, ios, map->collection != nullptr, drawers, out);
    if (!admitted || strict)
        return;
    if (ios && map->sources && map->sources->manifest.some)
        local_module(plan, &map->sources->manifest.value, out);
    struct mobile_warning_list warnings = {};
    unscrolled_rows(plan, &warnings);
    if (ios)
        shared_elements(plan, &warnings);
    silent_attributes(plan, ios, &warnings);
    if (!ios)
        android_uses(plan, &warnings);
    else if (!map->collection)
        development_styles(plan, canvas, &warnings);
    EACH (warning, warnings) {
        struct compile_error issue = {.pass = TEXT("warning"), .message = warning->message};
        check_mobile_locations(map, plan, &warning->sites, &issue);
        PUSH(out, issue);
    }
    if (drawers && !map->collection) {
        if (queries_has_app_sources(plan))
            host_warning(out, TEXT(""), format("The prebuilt host of `exact dev ios` cannot run `app.ts` in an "
                                               "app that draws a canvas. A standalone app runs it. {}", standalone_build));
        else if (plan->fetches.count) {
            struct slice source = plan_str(plan, plan_source(plan, plan->fetches.at[0].source)->name);
            host_warning(out, TEXT(""), format("`exact dev ios` cannot send requests for HTTP source `{}` in an "
                                               "app that draws a canvas. Remove the canvas or the source.", source));
        }
    }
}
