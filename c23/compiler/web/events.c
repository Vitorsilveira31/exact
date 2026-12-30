// Event payloads shared by DOM listeners and native module views.
#include "events.h"
#include "account.h"
#include "gestures.h"
#include "observers.h"
#include "resources.h"
#include "modules.h"

static bool unsupported(struct slice *error, struct slice what) {
    *error = format("Use the full web publisher for {}", what);
    return false;
}

bool web_keyboard_event(enum event_kind event) {
    return event == EVENT_KIND_KEY || event == EVENT_KIND_KEYUP || event == EVENT_KIND_KEYCAPTURE;
}

// Activation can move the control, so sample its local coordinates at capture.
struct slice web_hold_point(bool offsets) {
    if (!offsets)
        return TEXT("");
    return TEXT("if(e.detail){const h=e.target.closest?.('[data-exact-point]');"
                "if(h)e._point=((t,m)=>(t.dispatchEvent(m),[m.offsetX,m.offsetY]))("
                "h,new MouseEvent('exactoffset',{clientX:e.clientX,clientY:e.clientY}));}");
}

static bool pointer_event(enum event_kind kind) {
    return kind == EVENT_KIND_POINTERDOWN || kind == EVENT_KIND_POINTERMOVE
           || kind == EVENT_KIND_POINTERUP || kind == EVENT_KIND_POINTERCANCEL;
}

struct drop_types {
    bool listed, files, text;
    struct slice refused;
};

static struct drop_types drop_types(const struct plan *plan, const struct nodes_row *node) {
    struct slice_option list = sites_literal_text(plan, node, GENERATED_PROP_ID_DROP_ACCEPT);
    if (!list.some)
        return (struct drop_types){.files = true};
    struct drop_types types = {.listed = true};
    EACH (word, slice_split(list.value, TEXT(","))) {
        struct slice token = slice_trim(*word);
        struct slice lower = slice_ascii_lower(token);
        if (slice_starts(lower, TEXT("x-exact/")) && !slice_is(lower, "x-exact/file")) {
            types.refused = token;
            break;
        }
        if (slice_in(lower, "text/plain", "text/uri-list"))
            types.text = true;
        else
            types.files = true;
    }
    return types;
}

bool web_dom_retire(const struct plan *plan) {
    EACH (handler, plan->handlers)
        if (pointer_event(handler->event) || handler->event == EVENT_KIND_BEFOREUNLOAD)
            return true;
    return false;
}

bool web_dom_listener(const struct nodes_row *site, enum event_kind event, uint32_t node, struct builder *out) {
    if (pointer_event(event))
        put_format(out, "$domEvents.pointer(n{},'{}',e=>{{", node, event_kind_name(event));
    else if (event == EVENT_KIND_BEFOREUNLOAD)
        put_format(out, "$domEvents.unload(n{},e=>{{", node);
    else if (event == EVENT_KIND_SCROLLSNAPCHANGE)
        put_format(out, "$domEvents.snap(n{},e=>{{", node);
    else if (event == EVENT_KIND_REFRESH)
        put_format(out, "$domEvents.refresh(n{},e=>{{", node);
    else if (event == EVENT_KIND_SCROLLEND)
        put_format(out, "$domEvents.end(n{},e=>{{", node);
    else if ((event == EVENT_KIND_SELECT || event == EVENT_KIND_SELECTIONCHANGE)
             && site->node_type != GENERATED_NODE_TYPE_TEXT_INPUT)
        put_format(out, "$domEvents.selection(n{},'{}',e=>{{", node, event_kind_name(event));
    else if (event == EVENT_KIND_WHEEL || event == EVENT_KIND_CONTEXTMENU || event == EVENT_KIND_TOGGLE
             || event == EVENT_KIND_FULLSCREENCHANGE)
        put_format(out, "n{}.addEventListener('{}',e=>{{", node, event_kind_name(event));
    else
        return false;
    if (event == EVENT_KIND_FULLSCREENCHANGE)
        put_format(out, "if(e.target!==n{})return;", node);
    put_format(out, "if(!n{}.isConnected||n{}._retired)return;", node, node);
    if (event != EVENT_KIND_POINTERDOWN && event != EVENT_KIND_POINTERUP && event != EVENT_KIND_POINTERCANCEL)
        put(out, TEXT("e.stopPropagation();"));
    return true;
}

static bool pointer_payload(const struct plan *plan, bool pointers, bool character, struct builder *script,
                            struct slice *error) {
    static const char payload[] = {
#embed "../../../web/src/pointer-payload.js"
    };
    struct slice js = slice_replace((struct slice){payload, sizeof payload}, TEXT("/*pointer.owner*/"),
                                    pointers ? TEXT("pointerOwner??") : TEXT(""));
    TRY(web_alternative(&js, TEXT("character"), character, error));
    TRY(web_alternative(&js, TEXT("primary"), plan_names_primary(plan), error));
    put(script, js);
    if (character) {
        static const char ranges[] = {
#embed "../../../web/src/character-range.js"
        };
        put(script, (struct slice){ranges, sizeof ranges});
    }
    return true;
}

bool web_selects_source(const struct plan *plan, const struct nodes_row *node) {
    if (node->node_type == GENERATED_NODE_TYPE_TEXT || node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT
        || !sites_handles(plan, node, EVENT_KIND_SELECTIONCHANGE))
        return false;
    EACH (binding, sites_node_bindings(plan, node)) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_DATASET))
            continue;
        EACH (step, bytecode_instructions(plan_code(plan, binding->expr))) {
            if (step->ok && step->value.op == OPCODE_STR) {
                struct str_id id = {(uint32_t)step->value.args.at[0]};
                if (slice_is(plan_str(plan, id), "markdown-source"))
                    return true;
            }
        }
    }
    return false;
}

static bool reader_selection(bool source, struct builder *script, struct slice *error) {
    if (source) {
        static const char ranges[] = {
#embed "../../../web/src/source-selection.js"
        };
        put(script, (struct slice){ranges, sizeof ranges});
    }
    static const char selection[] = {
#embed "../../../web/src/selection.js"
    };
    struct slice js = {selection, sizeof selection};
    TRY(web_alternative(&js, TEXT("source"), source, error));
    put(script, js);
    return true;
}

// Selection endpoints can name the preview itself and a child offset. Keep
// branch templates out of that sequence until the branch needs to swap.
static void source_markers(struct builder *script) {
    put(script, TEXT("function sourceMarkers(n){if(!n.hasAttribute('data-markdown-source'))return;"
                     "const nodes=[...n.childNodes],marks=new Set(nodes.filter(e=>"
                     "e.tagName==='TEMPLATE'&&/^[rz]\\d+$/.test(e.dataset.k)));"
                     "function restore(){let next=null;for(let i=nodes.length;i--;){const e=nodes[i];"
                     "if(marks.has(e))n.insertBefore(e,next);if(e.parentNode===n)next=e}}"
                     "for(const m of marks){m._restore=restore;m._capture=()=>sourceMarkers(n);m.remove()}}"));
}

bool web_event_helpers(struct web_projection *context, bool *source_branches, struct builder *script,
                       struct slice *error) {
    const struct plan *plan = context->plan;
    bool pointers = false, payload = false, wheel = false, snap = false;
    bool end = false, refresh = false, unload = false, selects = false;
    EACH (handler, plan->handlers) {
        enum event_kind kind = handler->event;
        pointers |= pointer_event(kind);
        if (pointer_event(kind) || kind == EVENT_KIND_CONTEXTMENU || kind == EVENT_KIND_WHEEL) {
            bool record = plan_action(plan, handler->action)->params.len > handler->args.len;
            payload |= record && kind != EVENT_KIND_WHEEL;
            wheel |= record && kind == EVENT_KIND_WHEEL;
        }
        selects |= kind == EVENT_KIND_SELECT || kind == EVENT_KIND_SELECTIONCHANGE;
        snap |= kind == EVENT_KIND_SCROLLSNAPCHANGE;
        end |= kind == EVENT_KIND_SCROLLEND;
        refresh |= kind == EVENT_KIND_REFRESH;
        unload |= kind == EVENT_KIND_BEFOREUNLOAD;
    }
    bool reader = false, source_ranges = false;
    if (selects) {
        EACH (site, plan->nodes) {
            if (site->node_type == GENERATED_NODE_TYPE_TEXT_INPUT)
                continue;
            reader |= sites_handles(plan, site, EVENT_KIND_SELECT)
                      || sites_handles(plan, site, EVENT_KIND_SELECTIONCHANGE);
            source_ranges |= web_selects_source(plan, site);
        }
    }
    *source_branches &= source_ranges;
    if (!pointers && !payload && !wheel && !snap && !end && !refresh && !unload && !reader)
        return true;

    put(script, TEXT("const $domEvents=(r=>{"));
    bool character = payload && plan_names_character(plan);
    if (reader || character) {
        static const char ranges[] = {
#embed "../../../web/src/reader-selection.js"
        };
        put(script, (struct slice){ranges, sizeof ranges});
    }
    if (reader)
        TRY(reader_selection(source_ranges, script, error));
    if (*source_branches)
        source_markers(script);
    if (payload)
        TRY(pointer_payload(plan, pointers, character, script, error));
    if (pointers) {
        static const char source[] = {
#embed "../../../web/src/pointer.js"
        };
        put(script, (struct slice){source, sizeof source});
    }
    if (wheel) {
        static const char source[] = {
#embed "../../../web/src/wheel.js"
        };
        put(script, (struct slice){source, sizeof source});
    }
    if (snap) {
        static const char source[] = {
#embed "../../../web/src/snap-change.js"
        };
        put(script, slice_replace((struct slice){source, sizeof source}, TEXT("e.dataset?.k"),
                                  TEXT("e.dataset?.exactRowKey??e.dataset?.k")));
    }
    if (refresh) {
        put(&context->page.look_css,
            TEXT("[data-exact-pull]{overscroll-behavior-y:contain}"
                 "[data-exact-pull=ready],[data-exact-refreshing=true]{box-shadow:inset 0 3px currentColor}"));
        static const char source[] = {
#embed "../../../web/src/refresh.js"
        };
        put(script, (struct slice){source, sizeof source});
    }
    // A row prepared for a refused turn must never acquire a window listener.
    if (unload)
        put(script, TEXT("function off(n){if(n._unload)window.removeEventListener('beforeunload',n._unload)}"
                         "function on(n){if(n._unload&&!n._retired&&n.isConnected)"
                         "window.addEventListener('beforeunload',n._unload)}"));
    put(script, TEXT("return{"));
    if (source_ranges)
        put(script, TEXT("sourceLines,clearSource,"));
    if (*source_branches)
        put(script, TEXT("selection(n,t,f){attachSelection(n,t,f);sourceMarkers(n)},"));
    else if (reader)
        put(script, TEXT("selection:attachSelection,"));
    if (pointers)
        put(script, TEXT("pointer:attachPointer,"));
    if (payload)
        put(script, TEXT("payload:pointerPayload,"));
    if (wheel)
        put(script, TEXT("wheel:wheelPayload,"));
    if (snap)
        put(script, TEXT("snap:attachSnap,"));
    if (refresh)
        put(script, TEXT("refresh:attachRefresh,"));
    if (end)
        put(script, TEXT("end(n,run){n.addEventListener('scrollend',e=>requestAnimationFrame(()=>run(e)))},"));
    if (unload)
        put(script, TEXT("unload(n,run){n._unload=e=>n.isConnected?run(e):off(n);"
                         "if(n.isConnected)on(n);else queueMicrotask(()=>on(n))},"));
    if (pointers || unload) {
        put(script, TEXT("retire(n){n._retired=true;"));
        if (pointers)
            put(script, TEXT("retirePointer(n);"));
        if (unload)
            put(script, TEXT("off(n);"));
        put(script, TEXT("},resume(n){n._retired=false;"));
        if (unload)
            put(script, TEXT("on(n);"));
        put_byte(script, '}');
    }
    put(script, TEXT("}})(document);"));
    return true;
}

static void selection_detail(struct builder *out) {
    put(out, TEXT("((v,t)=>[e.target.value??t.value,!!(e.target.checked??t.checked),t.selectionStart??0,"
                  "t.selectionEnd??0,t.selectionDirection??\"none\",v.inputType??\"\",v.data??null,!!v.cancelable,"
                  "!!(v.isComposing||t.composing||t._eventComposing)])(e.raw??e,e.field??e.target)"));
}

bool web_carried(const struct plan *plan, const struct handlers_row *handler, struct builder *out,
                 struct slice *error) {
    return web_carried_at(plan, UINT32_MAX, handler, out, error);
}

bool web_carried_at(const struct plan *plan, uint32_t site, const struct handlers_row *handler,
                    struct builder *out, struct slice *error) {
    const struct actions_row *action = plan_action(plan, handler->action);
    uint32_t authored = handler->args.len;
    if (action->params.len == authored)
        return true;
    if (authored > action->params.len)
        return unsupported(error, TEXT("excess handler arguments"));
    uint32_t count = action->params.len - authored;
    if (authored)
        put_byte(out, ',');
    if (web_gesture_event(handler->event))
        return web_gesture_arguments(handler->event, count, out, error);
    if (web_observer_arguments(handler->event, count, out))
        return true;
    if (count == 1) {
        if (pointer_event(handler->event) || handler->event == EVENT_KIND_CONTEXTMENU) {
            bool text = site != UINT32_MAX && plan->nodes.at[site].node_type == GENERATED_NODE_TYPE_TEXT
                        && plan_names_character(plan);
            put(out, text ? TEXT("$domEvents.payload(e,true)") : TEXT("$domEvents.payload(e)"));
            return true;
        }
        switch (handler->event) {
        case EVENT_KIND_WHEEL:
            put(out, TEXT("$domEvents.wheel(e)"));
            return true;
        case EVENT_KIND_TOGGLE:
            put(out, TEXT("[e.oldState,e.newState]"));
            return true;
        case EVENT_KIND_SCROLLSNAPCHANGE:
            put(out, TEXT("e.snapped"));
            return true;
        case EVENT_KIND_FULLSCREENCHANGE:
            put(out, TEXT("e.target.getRootNode().fullscreenElement===e.target"));
            return true;
        case EVENT_KIND_DROP:
        case EVENT_KIND_DRAGENTER:
        case EVENT_KIND_DRAGLEAVE: {
            bool text = handler->event == EVENT_KIND_DROP && site != UINT32_MAX
                        && drop_types(plan, &plan->nodes.at[site]).text;
            put(out, TEXT("[e.offsetX,e.offsetY,e.picked.map(f=>[f.path,f.name,f.type,f.size,"
                          "f.width??null,f.height??null,f.duration??null]),"
                          "e.shiftKey,e.ctrlKey,e.altKey,e.metaKey,e.clientX,e.clientY,e.types,"));
            put(out, text ? TEXT("e.items") : TEXT("[]"));
            put(out, TEXT(",e.dropEffect]"));
            return true;
        }
        default:
            break;
        }
    }
    uint32_t type = plan->params.at[action->params.start + authored].ty;
    const struct types_row *param = plan_type(plan, type);
    if (count == 1 && (handler->event == EVENT_KIND_COPY || handler->event == EVENT_KIND_PASTE)) {
        bool html = queries_paste_html_required(plan);
        if (handler->event == EVENT_KIND_COPY)
            put(out, html ? TEXT("['',[],null]") : TEXT("['',[]]"));
        else
            put(out, html ? TEXT("[e.text,e.picked.map(f=>f.path),e.html]")
                          : TEXT("[e.text,e.picked.map(f=>f.path)]"));
        return true;
    }
    if ((handler->event == EVENT_KIND_NAVIGATE || handler->event == EVENT_KIND_ATOMPRESS) && count == 1) {
        put(out, TEXT("e.detail"));
        return true;
    }
    if (handler->event == EVENT_KIND_MESSAGE && count == 1 && param->kind == TYPE_KIND_STRING) {
        put(out, TEXT("e.data"));
        return true;
    }
    if (handler->event == EVENT_KIND_ERROR && count == 1) {
        put(out, TEXT("e.message||'error'"));
        return true;
    }
    if (handler->event == EVENT_KIND_LOAD && count == 1 && param->kind == TYPE_KIND_RECORD) {
        put(out, TEXT("[e.target.naturalWidth,e.target.naturalHeight]"));
        return true;
    }
    if (web_keyboard_event(handler->event) && count <= 2) {
        put(out, TEXT("e.key"));
        if (count == 2)
            put(out, TEXT(",[e.key,e.shiftKey,e.ctrlKey,e.altKey,e.metaKey,e.code,e.repeat,!!(e.isComposing||"
                          "e.keyCode===229)]"));
        return true;
    }
    if ((handler->event == EVENT_KIND_FOCUS || handler->event == EVENT_KIND_BLUR
         || handler->event == EVENT_KIND_FOCUSIN || handler->event == EVENT_KIND_FOCUSOUT)
        && count == 1) {
        put(out, TEXT("[e.target.id??\"\",e.relatedTarget?.id||null"));
        if (param->fields.len > 2)
            put(out, TEXT(",e.relatedTarget!=null&&e.currentTarget.contains(e.relatedTarget)"));
        put_byte(out, ']');
        return true;
    }
    if (handler->event == EVENT_KIND_HOVER && count <= 2) {
        put(out, TEXT("e.type==='pointerenter'"));
        if (count == 2)
            put(out, TEXT(",hoverBox(e)"));
        return true;
    }
    if (handler->event == EVENT_KIND_SCROLL && count <= 3) {
        put(out, TEXT("e.target.scrollLeft"));
        if (count > 1)
            put(out, TEXT(",e.target.scrollTop"));
        if (count == 3)
            put(out,
                TEXT(",[e.target.scrollLeft,e.target.scrollTop,e.target.scrollWidth,e.target.scrollHeight,"
                     "e.target.clientWidth,e.target.clientHeight,e.firstVisibleKey??null,e."
                     "firstVisibleOffset??0]"));
        return true;
    }
    if ((handler->event == EVENT_KIND_BEFOREINPUT || handler->event == EVENT_KIND_SELECT
         || handler->event == EVENT_KIND_SELECTIONCHANGE)
        && count == 1) {
        put(out, TEXT("e.selection??"));
        selection_detail(out);
        return true;
    }
    if ((handler->event == EVENT_KIND_COMPOSITIONSTART || handler->event == EVENT_KIND_COMPOSITIONEND)
        && count <= 2) {
        put(out, TEXT("e.target.value"));
        if (count == 2)
            put(out, TEXT(",[e.data]"));
        return true;
    }
    if (handler->event == EVENT_KIND_PRESS && count == 1 && param->kind == TYPE_KIND_RECORD) {
        put(out,
            TEXT("[!!e.shiftKey,!!e.ctrlKey,!!e.altKey,!!e.metaKey,e.clientX??0,e.clientY??0,e.detail??0"));
        if (param->fields.len > 7) {
            put(out, TEXT(",...(e.detail?e._point?" "?=((t,m)=>(t.dispatchEvent(m),[m.offsetX,m.offsetY]))("
                          "e.currentTarget??e.target,new "
                          "MouseEvent('exactoffset',{clientX:e.clientX,clientY:e.clientY})):[0,0])"));
        }
        put_byte(out, ']');
        return true;
    }
    if ((handler->event == EVENT_KIND_INPUT || handler->event == EVENT_KIND_CHANGE) && count <= 2) {
        switch (param->kind) {
        case TYPE_KIND_STRING:
            put(out, TEXT("e.target.value"));
            break;
        case TYPE_KIND_BOOL:
            put(out, TEXT("e.target.checked"));
            break;
        case TYPE_KIND_NUMBER:
            put(out, TEXT("Number(e.target.value)"));
            break;
        default:
            return unsupported(error, TEXT("non-scalar control values"));
        }
        if (count == 2) {
            put_byte(out, ',');
            selection_detail(out);
        }
        return true;
    }
    return unsupported(error, TEXT("additional event parameters"));
}

// A field can be the only focus target in a subtree. It keeps its own clipboard events.
static bool stops(const struct plan *plan, const struct nodes_row *node) {
    return node->node_type != GENERATED_NODE_TYPE_TEXT_INPUT
           && (node->node_type == GENERATED_NODE_TYPE_CONTROL
               || node->node_type == GENERATED_NODE_TYPE_PRESSABLE
               || style_selection_binds_focus_or_link(plan, node));
}

static bool takes_focus(const struct plan *plan, uint32_t site) {
    if (stops(plan, &plan->nodes.at[site]))
        return true;
    struct component_cache cache = {};
    struct mounts_mounts mounts = mounts_mounts_new(plan, &cache);
    EACH (child, plan->nodes)
        if (stops(plan, child))
            EACH (ancestor, mounts_mounts_ancestors(&mounts, child))
                if (*ancestor == site)
                    return true;
    return false;
}

static void paste_type(void *plain, struct slice word) {
    struct slice type = slice_ascii_lower(word);
    if (slice_is(type, "password") || slice_is(type, "search"))
        *(bool *)plain = false;
}

static bool hears_paste(const struct plan *plan, const struct nodes_row *node) {
    EACH (binding, sites_node_bindings(plan, node)) {
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_MULTIPLE)) {
            struct plan_value_option value = code_binding_literal_value(plan, *binding);
            if (!value.some || value.value.kind != PLAN_VALUE_BOOL || value.value.bool_)
                return false;
        } else if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_TYPE)) {
            bool plain = true;
            if (!code_closed_string_words(plan, *binding, paste_type, &plain) || !plain)
                return false;
        }
    }
    return true;
}

// An action can project ClipboardEvent.files or forward the whole event to another action.
static bool reads_files(void *raw, uint32_t id) {
    const struct plan *plan = raw;
    const struct actions_row *action = plan_action(plan, id);
    bool loaded = false;
    EACH (step, bytecode_instructions_of(plan_code_at(plan, action->body))) {
        if (!step->ok)
            continue;
        struct bytecode_instruction op = step->value;
        if (loaded && (op.op != OPCODE_FIELD || op.args.at[0] == 1))
            return true;
        loaded = op.op == OPCODE_LOAD_PARAM && op.args.at[0] == action->params.len - 1u;
    }
    return loaded;
}

// A drop may be heard on either side of a component boundary, but never by a sibling.
static bool meets_drop(const struct plan *plan, const struct nodes_row *site,
                       const struct mounts_mounts *mounts) {
    if (sites_handles(plan, site, EVENT_KIND_DROP))
        return true;
    EACH (ancestor, mounts_mounts_ancestors(mounts, site))
        if (sites_handles(plan, &plan->nodes.at[*ancestor], EVENT_KIND_DROP))
            return true;
    EACH (child, plan->nodes)
        if (sites_handles(plan, child, EVENT_KIND_DROP))
            EACH (ancestor, mounts_mounts_ancestors(mounts, child))
                if (site == &plan->nodes.at[*ancestor])
                    return true;
    return false;
}

struct drop_features {
    bool target, listed, files, text, drag, marks, record, picker;
};

static bool drop_features(const struct web_projection *context, struct drop_features *use,
                          struct slice *error) {
    const struct plan *plan = context->plan;
    EACH (handler, plan->handlers) {
        enum event_kind event = handler->event;
        if (event == EVENT_KIND_DROP)
            use->target = true;
        else if (event == EVENT_KIND_DRAGENTER || event == EVENT_KIND_DRAGLEAVE) {
            use->drag = true;
            use->marks |= event == EVENT_KIND_DRAGLEAVE;
        } else
            continue;
        use->record |= plan_action(plan, handler->action)->params.len > handler->args.len;
    }
    if (!use->target && !use->drag)
        return true;
    struct component_cache cache = {};
    struct mounts_mounts mounts = mounts_mounts_new(plan, &cache);
    EACH (node, plan->nodes) {
        for (uint32_t i = 0; i < node->handlers.len; i++) {
            const struct handlers_row *handler = plan_handler(plan, node->handlers.start + i);
            if (handler->event == EVENT_KIND_DROP) {
                struct drop_types types = drop_types(plan, node);
                if (types.refused.length) {
                    *error = format("no drag on the web can carry `{}`, because the web refuses `draggable`. "
                                    "In `dropAccept`, name files, `text/plain` or `text/uri-list`",
                                    types.refused);
                    return false;
                }
                use->listed |= types.listed;
                use->files |= types.files;
                use->text |= types.text;
                use->picker |= types.files && plan_action(plan, handler->action)->params.len > handler->args.len;
            } else if ((handler->event == EVENT_KIND_DRAGENTER || handler->event == EVENT_KIND_DRAGLEAVE)
                       && !meets_drop(plan, node, &mounts)) {
                *error = format("{} needs a `drop` action on this element, around it or inside it",
                                event_kind_name(handler->event));
                return false;
            }
        }
    }
    if (use->picker && !web_app_sources(context)) {
        *error = TEXT("a drop action taking DragEvent needs an app-sources web module with pickFiles");
        return false;
    }
    return true;
}

static bool drop_runtime(struct drop_features use, struct builder *script, struct slice *error) {
    if (use.record) {
        static const char read[] = {
#embed "../../../web/src/read-drop.js"
        };
        struct slice js = {read, sizeof read};
        TRY(web_alternative(&js, TEXT("text"), use.text, error));
        TRY(web_alternative(&js, TEXT("drag"), use.drag || use.text, error));
        put(script, js);
    }
    if (use.listed) {
        static const char accept[] = {
#embed "../../../web/src/drop-accept.js"
        };
        struct slice js = {accept, sizeof accept};
        TRY(web_alternative(&js, TEXT("text"), use.text, error));
        put(script, js);
    }
    if (use.drag) {
        static const char drag[] = {
#embed "../../../web/src/drag.js"
        };
        struct slice js = {drag, sizeof drag};
        TRY(web_alternative(&js, TEXT("text"), use.text, error));
        TRY(web_alternative(&js, TEXT("record"), use.record, error));
        TRY(web_alternative(&js, TEXT("accept"), use.listed, error));
        put(script, js);
    }
    if (use.files) {
        static const char guard[] = {
#embed "../../../web/src/drop-guard.js"
        };
        put(script, (struct slice){guard, sizeof guard});
    }
    return true;
}

static void drop_methods(struct drop_features use, struct builder *script) {
    if (use.drag)
        put(script, TEXT("drag(n,type,run){(n._drag?" "?={})[type]=run},"));
    put(script, TEXT("drop(n,files,text,run){"));
    if (use.drag)
        put(script, TEXT("(n._drag?" "?={}).drop=true;"));
    if (use.picker)
        put(script, use.marks ? TEXT("const pick=fileDrop;") : TEXT("const pick=h=>fileChange(h,readDrop);"));
    if (use.text && use.record)
        put(script, use.picker ? TEXT("if(text)run=textDrop(run,files?pick:null);else if(files)run=pick(run);")
                               : TEXT("if(text)run=textDrop(run);"));
    else if (use.picker)
        put(script, TEXT("if(files)run=pick(run);"));
    if (use.listed)
        put(script, TEXT("const takes=e=>(e._drop?" "?=n)===n&&e.dataTransfer&&dropFits(e,n);"
                         "n.addEventListener('dragover',e=>{if(takes(e))e.preventDefault()});"
                         "n.addEventListener('drop',e=>{if(takes(e)){e.preventDefault();run(e)}})"));
    else
        put(script, TEXT("n.addEventListener('dragover',e=>{if(e.dataTransfer?.types.includes('Files'))"
                         "e.preventDefault()});n.addEventListener('drop',e=>{if(e.dataTransfer?.files.length)"
                         "{e.preventDefault();run(e)}})"));
    put(script, TEXT("},"));
}

void web_clipboard_listener(const struct plan *plan, uint32_t site, uint32_t node,
                            const struct handlers_row *handler, struct builder *out) {
    if (handler->event == EVENT_KIND_DROP || handler->event == EVENT_KIND_DRAGENTER
        || handler->event == EVENT_KIND_DRAGLEAVE) {
        if (handler->event == EVENT_KIND_DROP) {
            bool record = plan_action(plan, handler->action)->params.len > handler->args.len;
            struct drop_types types = drop_types(plan, &plan->nodes.at[site]);
            put_format(out, "$clipboard.drop(n{},{},{},e=>{{", node, record && types.files, record && types.text);
        } else
            put_format(out, "$clipboard.drag(n{},'{}',e=>{{", node, event_kind_name(handler->event));
        put_format(out, "if(!n{}.isConnected||n{}._retired)return;e.stopPropagation();", node, node);
    } else if (handler->event == EVENT_KIND_COPY) {
        put_format(out, "$clipboard.copy(n{},e=>{{", node);
    } else if (handler->event == EVENT_KIND_PASTE) {
        struct handlers_row_ref_list one = {.at = &handler, .count = 1};
        bool files = plan_takes_record(plan, one, 0, reads_files, (void *)plan);
        bool field = plan->nodes.at[site].node_type == GENERATED_NODE_TYPE_TEXT_INPUT;
        put_format(out, "$clipboard.{}(n{},{},e=>{{", field ? TEXT("field") : TEXT("paste"), node, files);
    } else {
        put_format(out, "$clipboard.pick(n{},'{}',e=>{{", node,
                   handler->event == EVENT_KIND_INPUT ? TEXT("input") : TEXT("change"));
    }
}

// The same browser helpers as web/src/events.rs. A clipboard listener outside fields
// belongs on the document because Safari may target the body while a control has focus.
bool web_clipboard_runtime(const struct web_projection *context, struct builder *script,
                           struct slice *error) {
    const struct plan *plan = context->plan;
    bool copy = false, outside = false;
    struct drop_features drops = {};
    TRY(drop_features(context, &drops, error));
    struct handlers_row_ref_list pastes = {};
    EACH (handler, plan->handlers) {
        copy |= handler->event == EVENT_KIND_COPY;
        if (handler->event == EVENT_KIND_PASTE)
            PUSH(&pastes, handler);
    }
    bool file_paste = plan_takes_record(plan, pastes, 0, reads_files, (void *)plan);
    if (file_paste && !web_app_sources(context)) {
        *error = TEXT("A paste action reading files needs an app-sources web module with pickFiles");
        return false;
    }
    bool file_input = false;
    if (web_app_sources(context))
        EACH (node, plan->nodes) {
            if (!sites_file_input(plan, node))
                continue;
            if (sites_handles(plan, node, EVENT_KIND_ERROR)) {
                *error = TEXT(
                    "Report failed file reads in the app web module instead of a file input error handler");
                return false;
            }
            file_input |=
                sites_handles(plan, node, EVENT_KIND_INPUT) || sites_handles(plan, node, EVENT_KIND_CHANGE);
        }
    if (!copy && !pastes.count && !file_input && !drops.target)
        return true;
    EACH (node, plan->nodes) {
        bool paste = sites_handles(plan, node, EVENT_KIND_PASTE);
        if (!paste && !sites_handles(plan, node, EVENT_KIND_COPY))
            continue;
        if (node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT) {
            if (paste && !hears_paste(plan, node)) {
                *error = TEXT("Password, search and multiple inputs keep the browser's paste");
                return false;
            }
        } else {
            if (!takes_focus(plan, (uint32_t)(node - plan->nodes.at))) {
                *error = TEXT(
                    "Clipboard actions need a text field or an element that takes focus. Add tabindex=0");
                return false;
            }
            outside |= paste;
        }
    }

    put(script, TEXT("const $clipboard=(r=>{"));
    if (drops.target)
        TRY(drop_runtime(drops, script, error));
    if (copy || outside) {
        static const char source[] = {
#embed "../../../web/src/clipboard.js"
        };
        struct slice js = {source, sizeof source};
        TRY(web_alternative(&js, TEXT("copy"), copy, error));
        TRY(web_alternative(&js, TEXT("paste"), outside, error));
        put(script, js);
    }
    if (pastes.count) {
        static const char source[] = {
#embed "../../../web/src/paste.js"
        };
        struct slice js = {source, sizeof source};
        TRY(web_alternative(&js, TEXT("clipboard"), outside, error));
        TRY(web_alternative(&js, TEXT("html"), queries_paste_html_required(plan), error));
        put(script, js);
    }
    if (file_input || file_paste || drops.picker) {
        static const char source[] = {
#embed "../../../web/src/file-picker.js"
        };
        struct slice js = {source, sizeof source};
        TRY(web_alternative(&js, TEXT("input"), file_input, error));
        TRY(web_alternative(&js, TEXT("drag"), drops.picker && drops.marks, error));
        TRY(web_alternative(&js, TEXT("paste"), file_paste, error));
        bool account = web_account_declared(plan);
        TRY(web_alternative(&js, TEXT("login"), account, error));
        if (account) {
            js = slice_replace(js, TEXT("accountGen"), TEXT("$account.gen()"));
            js = slice_replace(js, TEXT("accountHold"), TEXT("$account.held()"));
        }
        put(script, js);
    }
    put(script, TEXT("return{"));
    if (drops.target)
        drop_methods(drops, script);
    if (file_input)
        put(script, TEXT("pick(n,type,run){n.addEventListener(type,fileChange(run))},"));
    if (copy)
        put(script, TEXT("copy(n,run){(n._clipboard?"
                         "?={}).copy=run},"));
    if (pastes.count) {
        struct slice action = file_paste ? TEXT("files?filePaste(run):run") : TEXT("run");
        if (outside)
            put_format(script,
                       "paste(n,files,run){{(n._clipboard?"
                       "?={{}}).paste=readPaste(n,{})}},",
                       action);
        put_format(script, "field(n,files,run){{attachPaste(n,{})}}", action);
    }
    put(script, TEXT("}})(document.documentElement);"));
    return true;
}
