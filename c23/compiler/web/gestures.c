// web/src/events.rs and motion.rs
#include "gestures.h"
#include "height-drag.h"
#include "keyframes.h"
#include "list-window.h"
#include "emit-expr.h"
#include "resources.h"
#include "module-packages.h"
#include "publish.h"
#include "../base/file.h"
#include "../base/outside.h"

bool web_gesture_event(enum event_kind event) {
    switch (event) {
    case EVENT_KIND_DBLCLICK:
    case EVENT_KIND_LONGPRESS:
    case EVENT_KIND_SWIPERIGHT:
    case EVENT_KIND_SWIPELEFT:
    case EVENT_KIND_DETENTRELEASE:
    case EVENT_KIND_HEIGHTRELEASE:
    case EVENT_KIND_TRANSFORMRELEASE:
    case EVENT_KIND_TRANSFORMGEOMETRY:
    case EVENT_KIND_PAN:
    case EVENT_KIND_PANRELEASE:
    case EVENT_KIND_PANCANCEL:
    case EVENT_KIND_REORDERDROP:
        return true;
    default:
        return false;
    }
}

bool web_gesture_arguments(enum event_kind event, uint32_t count, struct builder *out, struct slice *error) {
    uint32_t limit = 0;
    switch (event) {
    case EVENT_KIND_DBLCLICK:
        limit = 1;
        break;
    case EVENT_KIND_HEIGHTRELEASE:
    case EVENT_KIND_DETENTRELEASE:
    case EVENT_KIND_PAN:
        limit = 2;
        break;
    case EVENT_KIND_REORDERDROP:
    case EVENT_KIND_PANRELEASE:
        limit = 3;
        break;
    case EVENT_KIND_TRANSFORMGEOMETRY:
        limit = 4;
        break;
    case EVENT_KIND_TRANSFORMRELEASE:
        limit = 6;
        break;
    default:
        break;
    }
    if (count > limit) {
        *error = format("Too many event parameters for {}", event_kind_name(event));
        return false;
    }
    if (event == EVENT_KIND_DBLCLICK) {
        put(out, TEXT("e.detail"));
        return true;
    }
    for (uint32_t i = 0; i < count; i++) {
        if (i)
            put_byte(out, ',');
        if (event == EVENT_KIND_PANRELEASE && i == 2)
            put(out, TEXT("e.detail.slice(2,5)"));
        else
            put_format(out, "e.detail[{}]", i);
    }
    return true;
}

static bool has_prop(const struct plan *plan, const struct nodes_row *row, enum generated_prop_id prop) {
    for (uint32_t i = 0; i < row->bindings.len; i++) {
        if (bindings_row_is_prop(plan_binding(plan, row->bindings.start + i), prop))
            return true;
    }
    return false;
}

uint32_t web_motion_features(const struct plan *plan, const struct nodes_row *row) {
    struct dataset_key_option gesture = presentation_gesture_owner(plan, row);
    uint32_t features = gesture.some && gesture.value != DATASET_KEY_ABSENT ? WEB_SURFACE_GESTURE : 0;
    if (has_prop(plan, row, GENERATED_PROP_ID_REORDER_FOR)
        || has_prop(plan, row, GENERATED_PROP_ID_REORDER_GROUP))
        features |= WEB_REORDER;
    return features;
}

bool web_has_motion(const struct plan *plan) {
    EACH (row, plan->nodes)
        if (web_motion_features(plan, row))
            return true;
    return false;
}

bool web_gesture_listener(const struct plan *plan, uint32_t site, uint32_t node, enum event_kind event,
                          uint32_t *features, struct builder *out, struct slice *error) {
    const struct nodes_row *row = &plan->nodes.at[site];
    bool declared = web_motion_features(plan, row) & WEB_SURFACE_GESTURE;
    struct slice name = event_kind_name(event);
    switch (event) {
    case EVENT_KIND_REORDERDROP:
        *features |= WEB_REORDER;
        if (lists_is_grouped(plan, row))
            *features |= WEB_REORDER_SECTIONS;
        else if (!web_list_window(plan, site))
            *features |= WEB_REORDER_TILES;
        break;
    case EVENT_KIND_PAN:
    case EVENT_KIND_PANCANCEL:
    case EVENT_KIND_PANRELEASE:
        *features |= declared && event == EVENT_KIND_PANRELEASE ? WEB_SURFACE_GESTURE : WEB_LAYOUT_PAN;
        break;
    case EVENT_KIND_HEIGHTRELEASE:
        if (!declared && !has_prop(plan, row, GENERATED_PROP_ID_HEIGHT_DRAG_FOR)) {
            *error = TEXT("heightrelease needs heightDragFor on the same handle. "
                          "Add the target's quoted id.");
            return false;
        }
        *features |= declared ? WEB_SURFACE_GESTURE : WEB_HEIGHT_HANDLE;
        break;
    case EVENT_KIND_TRANSFORMGEOMETRY:
    case EVENT_KIND_TRANSFORMRELEASE:
        if (event == EVENT_KIND_TRANSFORMRELEASE)
            *features |= WEB_PHOTO_RELEASE;
        if (has_prop(plan, row, GENERATED_PROP_ID_TRANSFORM_DRAG_FOR)) {
            if (declared) {
                *error = TEXT("A `gesture` on a `transformDragFor` handle blocks `transformrelease` on the web.");
                return false;
            }
            *features |= WEB_PHOTO_HANDLE | WEB_SURFACE_GESTURE;
        } else if (event == EVENT_KIND_TRANSFORMGEOMETRY) {
            *error = TEXT("Only a transform drag handle sends `transformgeometry` on the web.");
            return false;
        } else
            *features |= WEB_SURFACE_GESTURE;
        break;
    default:
        if (!declared) {
            *error = format("The web needs a gesture on this element to deliver `{}`.", name);
            return false;
        }
        *features |= WEB_SURFACE_GESTURE;
        break;
    }
    put_format(out, "gesture(n{},'{}',e=>{{", node, name);
    return true;
}

static bool handles(const struct plan *plan, const struct nodes_row *node, enum event_kind event) {
    for (uint32_t i = 0; i < node->handlers.len; i++)
        if (plan_handler(plan, node->handlers.start + i)->event == event)
            return true;
    return false;
}

// web/src/press_haptic.rs
static bool has_cue(const struct plan *plan, const struct nodes_row *node) {
    EACH (binding, sites_node_bindings(plan, node))
        if (code_selected_press_cue(plan, *binding, UINT32_MAX))
            return true;
    return false;
}

static void press_marker(struct web_page *page, const struct plan *plan, const struct nodes_row *node,
                         struct slice tag) {
    bool native = slice_in(tag, "button", "a", "input", "select", "textarea", "summary");
    if (!native && !handles(plan, node, EVENT_KIND_PRESS))
        return;
    if (has_cue(plan, node)) {
        page->press_haptic = true;
        page->has_press_haptic = (struct bool_option){true, true};
        web_attribute(&page->markup, TEXT("data-exact-press-haptic"), TEXT(""));
        return;
    }
    if (native)
        return;
    // A nested press target owns the pointer down even if only its parent requests feedback.
    if (!page->has_press_haptic.some) {
        page->has_press_haptic.some = true;
        EACH (row, plan->nodes) {
            if (has_cue(plan, row)) {
                page->has_press_haptic.value = true;
                break;
            }
        }
    }
    if (page->has_press_haptic.value)
        web_attribute(&page->markup, TEXT("data-exact-press-owner"), TEXT(""));
}

// A disabled fieldset still admits controls in its first legend. Let :disabled resolve inheritance.
static bool can_disable_fieldset(const struct plan *plan, const struct nodes_row *node) {
    EACH (binding, sites_node_bindings(plan, node)) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_DISABLED))
            continue;
        struct plan_value_option value = code_binding_literal_value(plan, *binding);
        return !value.some || value.value.kind != PLAN_VALUE_BOOL || value.value.bool_;
    }
    return false;
}

static struct slice disabled_guard(const struct web_page *page, struct slice script) {
    if (page->fieldset)
        return script;
    script = slice_replace(script, TEXT(":is([disabled],:disabled):not(fieldset)"), TEXT("[disabled]"));
    return slice_replace(script, TEXT(":not(fieldset)"), TEXT(""));
}

void web_press_haptic_setup(struct web_page *page) {
    if (!page->press_haptic)
        return;
    static const char source[] = {
#embed "../../../web/src/press-haptic.js"
    };
    put(&page->markup, TEXT("<script>("));
    put(&page->markup, disabled_guard(page, (struct slice){source, sizeof source}));
    put(&page->markup, TEXT(")(document.currentScript.parentElement);</script>"));
}

bool web_gesture_row(struct web_projection *context, uint32_t site, struct slice tag, struct slice *error) {
    const struct plan *plan = context->plan;
    const struct nodes_row *node = &plan->nodes.at[site];
    struct builder *markup = &context->page.markup;
    web_height_attributes(&context->page, site);
    if (slice_is(tag, "fieldset") && can_disable_fieldset(plan, node))
        context->page.fieldset = true;
    press_marker(&context->page, plan, node, tag);
    if (has_prop(plan, node, GENERATED_PROP_ID_REORDER_FOR)
        && !has_prop(plan, node, GENERATED_PROP_ID_TAB_INDEX))
        web_attribute(markup, TEXT("tabindex"), TEXT("0"));
    if (handles(plan, node, EVENT_KIND_REORDERDROP)) {
        if (!has_prop(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE))
            web_attribute(markup, TEXT("role"), TEXT("list"));
        web_attribute(markup, TEXT("data-exact-reorder"), TEXT(""));
    }
    if (node->node_type == GENERATED_NODE_TYPE_SCROLL_VIEW) {
        for (struct u32_option at = plan_layout_parent(plan, node); at.some;
             at = plan_layout_parent(plan, &plan->nodes.at[at.value])) {
            const struct nodes_row *parent = &plan->nodes.at[at.value];
            if (presentation_may_have_gesture(plan, parent)) {
                web_attribute(markup, TEXT("data-scroll"), TEXT(""));
                break;
            }
        }
    }
    const struct web_scope *scope = context->scope;
    if (!scope || !scope->region.some)
        return true;
    const struct regions_row *region = plan_region(plan, scope->region.value);
    if (region->kind != REGION_KIND_EACH || !region->parent.some
        || (node->parent.some && node->parent.value != region->parent.value)
        || !handles(plan, &plan->nodes.at[region->parent.value], EVENT_KIND_REORDERDROP)
        || web_list_window(plan, region->parent.value))
        return true;
    if (!has_prop(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE))
        web_attribute(markup, TEXT("role"), TEXT("listitem"));
    if (!scope->item_js.length) {
        struct plan_value key;
        TRY(web_evaluate(context, region->key, &key, error));
        struct builder value = {};
        if (key.kind == PLAN_VALUE_STR)
            put(&value, key.str);
        else if (key.kind == PLAN_VALUE_NUMBER && key.number == 0)
            put_byte(&value, '0');
        else
            TRY(web_emit_value(key, &value, error));
        web_attribute(markup, TEXT("data-row-key"), built(&value));
    }
    return true;
}

#ifdef EXACT_MOTION_WASM
static struct slice digest(struct slice bytes) {
    struct slice_slice_map files = {};
    slice_slice_map_put(&files, TEXT(""), bytes);
    return web_modules_digest(files);
}

static bool percent_knee(struct slice text) {
    struct slice before, tail;
    while (slice_split_once(text, TEXT("knee"), &before, &tail)) {
        text = tail;
        if (!slice_strip_prefix(slice_trim_start(tail), TEXT("="), &tail))
            continue;
        uint32_t i = 0;
        for (; i < tail.length && tail.at[i] != ',' && tail.at[i] != ')'; i++)
            if (tail.at[i] == '%')
                return true;
        if (i == tail.length)
            return true;
    }
    return false;
}

// The C publisher keeps a row's authored key separate from the DOM key used by live listeners.
// Template elements mark the bounds of a keyed region and don't participate in layout.
static struct slice reorder_keys(struct slice module, bool tiles) {
    module = slice_replace(module, TEXT("const path = row.dataset.k;"),
                           TEXT("if(row.dataset.rowKey!==undefined)return row.dataset.rowKey;"
                                "const path = row.dataset.k;"));
    module = slice_replace(module, TEXT("[...(rail || n).children]"),
                           TEXT("[...(rail || n).children].filter(el=>el.localName!=='template')"));
    if (tiles) {
        module = slice_replace(module, TEXT("[...from.children]"),
                               TEXT("[...from.children].filter(el=>el.localName!=='template')"));
        module = slice_replace(module, TEXT("[...n.children]"),
                               TEXT("[...n.children].filter(el=>el.localName!=='template')"));
    }
    return module;
}

static bool wasm_u32(struct slice *bytes, uint32_t *value) {
    *value = 0;
    for (uint32_t shift = 0; shift <= 28 && bytes->length; shift += 7) {
        uint8_t byte = (uint8_t)*bytes->at++;
        bytes->length--;
        if (shift == 28 && byte > 15)
            return false;
        *value |= (uint32_t)(byte & 127) << shift;
        if (!(byte & 128))
            return true;
    }
    return false;
}

static bool wasm_part(struct slice *bytes, struct slice *part) {
    uint32_t size;
    if (!wasm_u32(bytes, &size) || size > bytes->length)
        return false;
    *part = slice_to(*bytes, size);
    *bytes = slice_range(*bytes, size, bytes->length);
    return true;
}

// Read the export directory of a standalone motion module. Custom sections may contain
// the same names, so looking for the strings alone would also accept a debug table.
static bool motion_exports(struct slice bytes, struct slice_u32_map *exports) {
    if (!slice_strip_prefix(bytes, TEXT("\0asm\1\0\0\0"), &bytes))
        return false;
    uint32_t seen = 0, functions = 0, memories = 0, bodies = 0;
    while (bytes.length) {
        uint8_t id = (uint8_t)*bytes.at++;
        bytes.length--;
        struct slice part;
        if (id > 13 || !wasm_part(&bytes, &part))
            return false;
        if (!id)
            continue;
        if (seen & (1u << id))
            return false;
        seen |= 1u << id;
        if (id != 2 && id != 3 && id != 5 && id != 7 && id != 10)
            continue;
        uint32_t count;
        if (!wasm_u32(&part, &count))
            return false;
        if (id == 2 && count)
            return false;
        if (id == 3)
            functions = count;
        if (id == 5) {
            memories = count;
            continue;
        }
        if (id == 10)
            bodies = count;
        for (uint32_t i = 0; i < count; i++) {
            uint32_t index;
            struct slice item;
            if (id == 3) {
                if (!wasm_u32(&part, &index))
                    return false;
            } else if (id == 10) {
                if (!wasm_part(&part, &item) || !item.length || item.at[item.length - 1] != 0x0b)
                    return false;
            } else {
                if (!wasm_part(&part, &item) || !part.length || slice_u32_map_has(*exports, item))
                    return false;
                uint8_t kind = (uint8_t)*part.at++;
                part.length--;
                if (kind > 4 || !wasm_u32(&part, &index) || (kind == 0 && index >= functions)
                    || (kind == 2 && index >= memories))
                    return false;
                slice_u32_map_put(exports, item, kind);
            }
        }
        if (part.length)
            return false;
    }
    return functions == bodies;
}

static bool motion_override(struct slice path, uint32_t features, struct slice *wasm, struct slice *error) {
    struct file_error io;
    struct u8_list bytes;
    if (!file_read(path, &bytes, &io)) {
        *error = format("Cannot read motion.wasm from EXACT_WEB_MOTION_WASM {}: {}", path, io.text);
        return false;
    }
    *wasm = text_of_bytes(bytes);
    struct slice_u32_map exports = {};
    if (!motion_exports(*wasm, &exports)) {
        *error = format("Invalid motion.wasm at EXACT_WEB_MOTION_WASM {}", path);
        return false;
    }
    if (!(features & WEB_MULTI_TAP) && slice_u32_map_has(exports, TEXT("m_gp_tap_positions"))) {
        *error = format("{} includes tap positions. Use the default motion module for this app.", path);
        return false;
    }
    struct slice_list required = TEXTS(TEXT("memory"), TEXT("m_in"), TEXT("m_out"), TEXT("m_lower"),
                                      TEXT("m_set_still"), TEXT("m_scratch"), TEXT("m_gp_translate_target"),
                                      TEXT("m_gp_register_dsl"), TEXT("m_gp_pointer"));
    if (features & WEB_MULTI_TAP)
        PUSH(&required, TEXT("m_gp_tap_positions"));
    if (features & WEB_REORDER) {
        PUSH(&required, TEXT("m_order_reset"));
        PUSH(&required, TEXT("m_order_list"));
        PUSH(&required, TEXT("m_order_row"));
        PUSH(&required, TEXT("m_order_sample"));
        PUSH(&required, TEXT("m_order_scroll"));
    }
    if (features & WEB_PHOTO_HANDLE) {
        PUSH(&required, TEXT("m_gp_register_photo_drag"));
        PUSH(&required, TEXT("m_gp_cancel_pointer"));
    }
    EACH (name, required) {
        const uint32_t *kind = slice_u32_map_get(exports, *name);
        if (!kind || *kind != (slice_is(*name, "memory") ? 2u : 0u)) {
            *error = format("{} is missing the motion runtime export {}", path, *name);
            return false;
        }
    }
    return true;
}

static bool publish_motion(struct web_projection *context, uint32_t features, struct builder *out,
                           struct slice *error) {
    static const char bytes[] = {
#embed EXACT_MOTION_WASM
    };
    static const char source[] = {
#embed "../../../web/src/motion-runtime.js"
    };
    struct slice wasm = {bytes, sizeof bytes};
    struct slice_option path = environment(TEXT("EXACT_WEB_MOTION_WASM"));
    if (path.some) {
        TRY(motion_override(path.value, features, &wasm, error));
    } else if (features & WEB_MULTI_TAP) {
#ifdef EXACT_MOTION_TAP_WASM
        static const char tap_bytes[] = {
#embed EXACT_MOTION_TAP_WASM
        };
        wasm = (struct slice){tap_bytes, sizeof tap_bytes};
#else
        *error = TEXT("This double tap reads a position. Build exact-c with web/motion.mk.");
        return false;
#endif
    }
    struct slice module = disabled_guard(&context->page, (struct slice){source, sizeof source});
    bool surface = features & WEB_SURFACE_GESTURE, order = features & WEB_REORDER;
    bool cancel = false, haptic = false, percent = false;
    if (surface) {
        EACH (text, context->plan->strings) {
            cancel |= presentation_cancels_presses(*text);
            haptic |= presentation_swipe_haptic(*text);
            percent |= percent_knee(*text);
        }
    }
    // Each inner choice is resolved before its enclosing template.
    TRY(web_alternative(&module, TEXT("drag"), false, error));
    TRY(web_alternative(&module, TEXT("knee"), cancel, error));
    TRY(web_alternative(&module, TEXT("haptic"), haptic, error));
    TRY(web_alternative(&module, TEXT("rules"), cancel || haptic, error));
    TRY(web_alternative(&module, TEXT("surface"), surface, error));
    TRY(web_alternative(&module, TEXT("photo"), features & WEB_PHOTO_HANDLE, error));
    TRY(web_alternative(&module, TEXT("sections"), features & WEB_REORDER_SECTIONS, error));
    TRY(web_alternative(&module, TEXT("widgets"), order && web_list_windows(context->plan), error));
    TRY(web_alternative(&module, TEXT("tap"), features & WEB_MULTI_TAP, error));
    TRY(web_alternative(&module, TEXT("exits"), web_leaves_copies(context), error));
    TRY(web_alternative(&module, TEXT("tiles"), features & WEB_REORDER_TILES, error));
    TRY(web_alternative(&module, TEXT("order"), order, error));
    TRY(web_alternative(&module, TEXT("release"), features & WEB_PHOTO_RELEASE, error));
    TRY(web_alternative(&module, TEXT("percent"), percent, error));
    if (order)
        module = reorder_keys(module, features & WEB_REORDER_TILES);
    if (features & WEB_REORDER_SECTIONS)
        module = slice_replace(module, TEXT("REORDER_DROP_MAX_PAYLOAD_BYTES"),
                               format("{}", COMMIT_REORDER_DROP_MAX_PAYLOAD_BYTES));
    if (features & WEB_PHOTO_HANDLE)
        put(&context->page.look_css, TEXT(":where([data-transformdragfor]){touch-action:none}"));
    struct slice engine = format("motion.{}.wasm", digest(wasm));
    if (context->recording) {
        struct u8_x32 *hash = BOX(sha256(wasm));
        slice_slice_map_put(&context->recording->inputs, TEXT("\0motion.wasm"),
                            (struct slice){(const char *)hash->at, sizeof hash->at});
    }
    module = slice_replace(module, TEXT("URL('motion.wasm'"), format("URL('{}'", engine));
    struct slice runtime = format("exact-motion.{}.mjs", digest(module));
    slice_slice_map_put(&context->assets.files, engine, wasm);
    slice_slice_map_put(&context->assets.files, runtime, module);
    context->page.uses_wasm = true;

    put(out, TEXT("let motion,closed=false;"
                  "function retire(){closed=true;motion?.close();motion=null;"
                  "r.removeEventListener('exact-retire',retire);removeEventListener('pagehide',hide)}"
                  "function hide(e){if(!e.persisted)retire()}"
                  "r.addEventListener('exact-retire',retire);addEventListener('pagehide',hide);"));
    if (context->recording && context->recording->embed)
        put(out, TEXT("if(routeEmbedAc.signal.aborted)retire();"
                      "else routeEmbedAc.signal.addEventListener('abort',retire,{once:true});"));
    put_format(out, "import('/{}')", runtime);
    put(out, TEXT(".then(m=>m.mountMotion(r)).then(h=>{if(closed||!r.isConnected)h.close();else motion=h})"
                  ".catch(e=>{if(!closed)console.error('Exact motion startup failed',e)});"));
    return true;
}
#endif

bool web_gesture_runtime(struct web_projection *context, uint32_t features, struct builder *out,
                         struct slice *error) {
    if (!features)
        return true;
    static const char velocity[] = {
#embed "../../../web/src/drag-velocity.js"
    };
    static const char start[] = {
#embed "../../../web/src/pan-start.js"
    };
    static const char layout[] = {
#embed "../../../web/src/layout-pan.js"
    };
    static const char height[] = {
#embed "../../../web/src/height-drag.js"
    };
    put(out, TEXT("const gesture=(()=>{const r=document.body;"));
    if (features & (WEB_SURFACE_GESTURE | WEB_REORDER)) {
#ifdef EXACT_MOTION_WASM
        TRY(publish_motion(context, features, out, error));
#else
        (void)context;
        *error = TEXT("This page needs the web motion engine. Build exact-c with web/motion.mk.");
        return false;
#endif
    }
    if (features & (WEB_LAYOUT_PAN | WEB_HEIGHT_HANDLE))
        put(out, (struct slice){velocity, sizeof velocity});
    if (features & WEB_LAYOUT_PAN) {
        bool band = false, optional = false;
        EACH (text, context->plan->strings) {
            band |= slice_is(*text, "exact-pan-start");
            optional |= slice_is(*text, "exact-pan");
        }
        if (band)
            put(out, (struct slice){start, sizeof start});
        struct slice pan = disabled_guard(&context->page, (struct slice){layout, sizeof layout});
        TRY(web_alternative(&pan, TEXT("start"), band, error));
        TRY(web_alternative(&pan, TEXT("switch"), optional, error));
        put(out, pan);
    }
    if (features & WEB_HEIGHT_HANDLE) {
        put(out, disabled_guard(&context->page, (struct slice){height, sizeof height}));
        web_height_script(&context->page, out);
    }
    put(out, TEXT("return(n,type,run)=>{"));
    if (features & WEB_REORDER)
        put(out, TEXT("if(type==='reorderdrop'){n.$reorderdrop=(item,before,ev)=>"
                      "run({detail:[item,before,[ev?.from ?? '',ev?.to ?? '']]});return}"));
    if (features & WEB_LAYOUT_PAN)
        put(out, TEXT("if(type==='pan'||type==='pancancel'||type==='panrelease'&&n.dataset.exactGesture===undefined)"
                      "return attachLayoutPan(n,type,run);"));
    if (features & WEB_HEIGHT_HANDLE)
        put(out, TEXT("if(type==='heightrelease'&&n.dataset.exactGesture===undefined)"
                      "return attachHeightDrag(n,e=>run({detail:[e.height,e.velocity]}));"));
    if (features & WEB_SURFACE_GESTURE)
        put(out, TEXT("const key=type==='swiperight'?'swipe':type==='transformrelease'?'trelease':"
                      "type==='transformgeometry'?'tgeometry':type;"
                      "n['$'+key]=(...detail)=>run({detail,stopPropagation(){}});"));
    put(out, TEXT("}})();"));
    return true;
}
