// web/src/commands.rs and focus.rs (LLP 1070.000)
#include "scroll.h"
#include "development.h"
#include "page-admission.h"
#include "inert.h"
#include "route-scroll.h"
#include "editor.h"
#include "emit-expr.h"
#include "list-window.h"
#include "media.h"
#include "resources.h"

static struct slice command_name(const struct plan *plan, struct bytecode_instruction op) {
    return plan_str(plan, (struct str_id){(uint32_t)op.args.at[0]});
}

void web_context_popovers(struct web_projection *context) {
    struct web_scroll *scroll = &context->page.scroll;
    const struct plan *plan = context->plan;
    EACH (binding, plan->bindings)
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_CONTEXT_POPOVER)) {
            scroll->context_popover = true;
            scroll->checked = scroll->list_keys = true;
            break;
        }
    if (!scroll->context_popover)
        return;
    EACH (node, plan->nodes) {
        bool trigger = false, selectable = false;
        EACH (binding, sites_node_bindings(plan, node)) {
            trigger |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_CONTEXT_POPOVER);
            if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_USER_SELECT)) {
                struct slice_option value = native_tables_literal_string(plan, binding->expr);
                selectable |= value.some && slice_is(value.value, "text");
            }
        }
        if (trigger && selectable) {
            scroll->context_selection = true;
            return;
        }
    }
}

bool web_scroll_command(struct web_projection *context, struct bytecode_instruction command) {
    struct slice name = command_name(context->plan, command);
    return slice_in(name, "scrollIntoView", "scrollBy", "focus", "blur", "selectText", "showPicker",
                    "setSelectionRange", "format", "setRangeText", "requestFullscreen", "exitFullscreen",
                    "showPopover", "hidePopover", "togglePopover")
           || web_media_command(name) || slice_starts(name, REVEAL_THEN) || slice_starts(name, MOTION_THEN);
}

static bool reads_target(struct web_projection *context, struct bytecode_instruction op) {
    if (op.op == OPCODE_COMMAND)
        return web_scroll_command(context, op);
    if (op.op != OPCODE_CALL)
        return false;
    switch (op.args.at[0]) {
    case STDLIB_FRAME:
    case STDLIB_MEASURE:
    case STDLIB_RANGE_FRAME:
    case STDLIB_SCROLL_METRICS:
    case STDLIB_LANG_OF:
        return true;
    default:
        return false;
    }
}

// A list can precede the button that seeks it.
bool web_scroll_seeks(struct web_projection *context) {
    struct web_scroll *scroll = &context->page.scroll;
    if (scroll->checked)
        return scroll->list_keys;
    scroll->checked = true;
    const struct plan *plan = context->plan;
    EACH (action, plan->actions)
        EACH (step, bytecode_instructions(plan_code(plan, action->body)))
            if (step->ok && reads_target(context, step->value)) {
                scroll->list_keys = true;
                return true;
            }
    return false;
}

bool web_scroll_node(struct web_projection *context, uint32_t site, struct slice *error) {
    web_route_scroll_node(context, site);
    const struct plan *plan = context->plan;
    const struct nodes_row *node = &plan->nodes.at[site];
    if (node->node_type == GENERATED_NODE_TYPE_SCROLL_VIEW && web_scroll_clip_margin(plan, site))
        web_attribute(&context->page.markup, TEXT("data-exact-scroll-clip"), format("{}", site));
    for (const struct web_scope *row = context->scope; row; row = row->caller) {
        if (!row->region.some)
            continue;
        const struct regions_row *region = plan_region(plan, row->region.value);
        if (region->kind != REGION_KIND_EACH)
            continue;
        if (row->item_js.length || (node->parent.some && !u32_option_equal(node->parent, region->parent))
            || !web_scroll_seeks(context))
            return true;
        const struct web_scope *saved = context->scope;
        context->scope = row;
        struct plan_value key;
        bool ok = web_evaluate(context, region->key, &key, error);
        context->scope = saved;
        if (!ok)
            return false;
        // Keep the event target's data-k intact. windowItemKey reads the key before its occurrence.
        struct builder text = {};
        if (key.kind == PLAN_VALUE_STR)
            value_quote_json(key.str, &text);
        else if (key.kind == PLAN_VALUE_NUMBER && key.number == 0)
            put_byte(&text, '0');
        else
            TRY(web_emit_value(key, &text, error));
        web_attribute(&context->page.markup, TEXT("data-exact-row-key"),
                      format("n{}:{}:{}", row->region.value, built(&text), row->index));
        return true;
    }
    return true;
}

// Only targets guaranteed to coexist can make a literal command ambiguous at publication.
// A row shadows matches outside its nearest enclosing list.
static bool validate_target(struct web_projection *context, struct slice name, struct slice args,
                            struct slice *error) {
    const struct json *mounted = json_get(&context->manifest->json, TEXT("web_mounted_references"));
    if (mounted && mounted->kind == JSON_BOOL && mounted->boolean)
        return true;
    struct json parsed;
    struct slice ignored = {};
    if (!slice_starts(args, TEXT("[\"")) || !json_parse(args, &parsed, &ignored)
        || parsed.kind != JSON_ARRAY || !parsed.array.count || parsed.array.at[0].kind != JSON_STRING)
        return true;
    struct slice id = parsed.array.at[0].string;
    const struct plan *plan = context->plan;
    uint32_t nearest = 0, total = 0, local = 0;
    EACH (node, plan->nodes) {
        struct slice_option label = sites_literal_text(plan, node, GENERATED_PROP_ID_ID);
        if (!label.some || !slice_equal(label.value, id))
            continue;
        bool within = true, certain = true, possible = true;
        uint32_t depth = 0, count = 1;
        for (struct u32_option arm = node->arm; arm.some;) {
            uint32_t region = plan_arm(plan, arm.value)->region;
            const struct regions_row *row = plan_region(plan, region);
            struct plan_value value;
            bool known = unsettled_is_literal(plan, plan_code(plan, row->subject))
                         && web_evaluate(context, row->subject, &value, &ignored);
            if (row->kind == REGION_KIND_EACH) {
                const struct web_scope *owner = context->scope;
                while (owner && (!owner->region.some || owner->region.value != region))
                    owner = owner->caller;
                within &= owner != nullptr;
                depth++;
                if (!known || value.kind != PLAN_VALUE_LIST)
                    count = 0;
                else if (!value.list.count)
                    possible = false;
                else if (count && value.list.count > 1)
                    count = 2;
            } else if (row->kind == REGION_KIND_WHEN && known && value.kind == PLAN_VALUE_BOOL) {
                possible &= row->arms.start + !value.bool_ == arm.value;
            } else
                certain = false;
            arm = row->arm;
        }
        if (!possible)
            continue;
        if (within && depth) {
            if (depth > nearest) {
                nearest = depth;
                local = 0;
            }
            if (depth == nearest && certain)
                local++;
        }
        if (certain)
            total += count;
    }
    if ((nearest ? local : total) <= 1)
        return true;
    *error = format("browser Command {} target {} is ambiguous. Use an id unique to the mount or call "
                    "{} from its keyed row.", name, json_print(parsed.array.at[0]), name);
    return false;
}

bool web_emit_scroll_command(struct web_projection *context, struct plan_code code, uint32_t start,
                             uint32_t end, uint32_t locals, struct bytecode_instruction command,
                             struct builder *out, struct slice *error) {
    struct web_scroll *scroll = &context->page.scroll;
    struct slice name = command_name(context->plan, command);
    uint32_t count = (uint32_t)command.args.at[1];
    if (slice_starts(name, REVEAL_THEN)) {
        *error = TEXT("The web cannot run an action when `scrollIntoView` ends. Remove `then=`.");
        return false;
    }
    struct slice function;
    if (web_media_command(name)) {
        struct builder args = {};
        if (count)
            TRY(web_emit_arguments(context, code, start, end, locals, count, &args, error));
        if (count)
            TRY(validate_target(context, name, built(&args), error));
        scroll->pending = true;
        return web_emit_media_command(context, name, count, built(&args), out, error);
    } else if (slice_is(name, "scrollBy") && (count == 2 || count == 3)) {
        scroll->by = true;
        function = TEXT("by");
    } else if (slice_is(name, "scrollIntoView") && count == 4) {
        scroll->reveal = true;
        function = TEXT("reveal");
    } else if (slice_is(name, "scrollIntoView") && count == 7) {
        scroll->seek = true;
        function = TEXT("seek");
    } else if (slice_is(name, "focus") && count == 1) {
        scroll->focus = true;
        function = TEXT("focus");
    } else if (slice_is(name, "selectText") && count == 1) {
        scroll->select_text = true;
        function = TEXT("selectText");
    } else if (slice_is(name, "showPicker") && count == 1) {
        scroll->picker = true;
        function = TEXT("showPicker");
    } else if (slice_is(name, "requestFullscreen") && count == 1) {
        scroll->fullscreen = true;
        function = name;
    } else if (slice_is(name, "requestFullscreen") && !count) {
        scroll->page_fullscreen = true;
        function = TEXT("enterFullscreen");
    } else if (slice_is(name, "exitFullscreen") && !count) {
        scroll->exit_fullscreen = true;
        function = TEXT("leaveFullscreen");
    } else if ((slice_in(name, "showPopover", "togglePopover") && count == 2)
               || (slice_is(name, "hidePopover") && count == 1)) {
        scroll->popover = true;
        function = TEXT("popoverCommand");
    } else if (slice_is(name, "setSelectionRange") && (count == 3 || count == 4)) {
        scroll->selection = true;
        function = TEXT("setSelectionRange");
    } else if ((slice_is(name, "format") && (count == 2 || count == 3))
               || (slice_is(name, "setRangeText") && (count == 2 || count == 4 || count == 5))) {
        function = name;
    } else if (slice_is(name, "blur") && count <= 1) {
        scroll->blur = true;
        function = TEXT("blur");
    } else {
        *error = format("Unsupported browser Command {} with {} arguments", name, count);
        return false;
    }
    scroll->pending = true;
    struct builder args = {};
    struct slice command_name = {};
    if (slice_is(name, "format"))
        TRY(web_emit_format_arguments(context, code, start, end, locals, count, &args, &command_name, error));
    else if (count)
        TRY(web_emit_arguments(context, code, start, end, locals, count, &args, error));
    else
        put(&args, TEXT("[]"));
    if (slice_in(function, "format", "setRangeText")) {
        if (slice_in(command_name, "moveBlockUp", "moveBlockDown")) {
            bool markdown = false;
            EACH (row, context->plan->nodes)
                markdown |= web_editor_site(context->plan, row)
                            && sites_literal_text(context->plan, row, GENERATED_PROP_ID_MARKUP).some;
            if (count != 2 || !markdown) {
                *error = format("Use format(id, \"{}\") with a Markdown textarea.", command_name);
                return false;
            }
            scroll->moves = true;
            put_format(out, "$scroll.queueBlockMove(browserCommands,{}[0],e?.currentTarget,{});",
                       built(&args), slice_is(command_name, "moveBlockDown"));
            return true;
        }
        scroll->fields = true;
    }
    if (slice_in(function, "focus", "selectText", "reveal", "requestFullscreen"))
        TRY(validate_target(context, name, built(&args), error));
    struct slice values = slice_is(function, "popoverCommand") ? format("['{}',...{}]", name, built(&args))
                                                               : built(&args);
    put_format(out, "browserCommands.push([$scroll.{},{},e?.currentTarget]);", function, values);
    return true;
}

bool web_motion_target(struct web_projection *context, struct slice args, struct slice *error) {
    return validate_target(context, TEXT("motion"), args, error);
}

static void seek_rows(struct builder *out, bool windows, bool development) {
    static const char item[] = {
#embed "../../../web/src/list-window-item.js"
    };
    static const char reveal[] = {
#embed "../../../web/src/reveal-row.js"
    };
    struct slice script = {reveal, sizeof reveal}, error = {};
    if (!web_alternative(&script, TEXT("development"), development, &error))
        panic(error);
    script = slice_replace(script, TEXT("child.dataset.k"), TEXT("child.dataset.exactRowKey"));
    put(out, (struct slice){item, sizeof item});
    if (windows) {
        if (!web_alternative(&script, TEXT("holds-end"), true, &error)
            || !web_alternative(&script, TEXT("padded"), true, &error)
            || !web_alternative(&script, TEXT("glides"), true, &error))
            panic(error);
        put(out, slice_replace(script, TEXT("state.inset"), TEXT("(state.inset??0)")));
        return;
    }
    // A list with all its rows in the DOM needs only the mounted row alternative.
    struct slice start, rest;
    if (!slice_split_once(script, TEXT("    const state="), &start, &rest)
        || !slice_split_once(rest, TEXT("    if(!state){"), nullptr, &rest)
        || !slice_split_once(rest, TEXT("    const i=state.next"), &rest, nullptr))
        panic(TEXT("Missing the mounted row alternative in reveal-row.js"));
    put(out, start);
    put_byte(out, '{');
    put(out, rest);
    put(out, TEXT("});}"));
}

static struct slice target_nodes(bool covered) {
    return covered ? TEXT("commandTargets(group,focusPath(key))")
                   : TEXT("focusRowTargets(group.rows,focusPath(key))||group.nodes");
}

static void focus_targets(struct builder *out, const struct web_projection *context, struct slice covered) {
    static const char target[] = {
#embed "../../../web/src/focus-target.js"
    };
    struct slice script = {target, sizeof target}, error = {};
    bool claims = context->plan->router.some && context->page.scroll.focus;
    if (!web_alternative(&script, TEXT("covered"), covered.length != 0, &error)
        || !web_alternative(&script, TEXT("focus-claim"), claims, &error))
        panic(error);
    if (claims)
        script = slice_replace(script, TEXT("r._claim=true;"), TEXT("r._claim=node;"));
    if (covered.length) {
        struct slice pages = context->split ? TEXT("[data-route-pane],[data-route-top]") : TEXT("[data-route-pane]");
        struct slice under = context->split ? TEXT("[data-route-pane=\"\"][inert],[data-route-top=\"false\"]") : covered;
        script = slice_replace(script, TEXT("COVERED"), covered);
        script = slice_replace(script, TEXT("UNDER"), under);
        script = slice_replace(script, TEXT("PAGE"), pages);
        script = slice_replace(script, TEXT("routeTop()[0]"),
                               context->route_history ? TEXT("routeLeaf(state[routerSlot])[0]") : TEXT("null"));
        script = slice_replace(script, TEXT("page?.dataset.k?.replace(/^n[0-9]+/,'').slice(0,-1)"),
                               TEXT("focusPath(page)?.slice(0,-1)"));
    }
    if (web_inert_modal(context)) {
        struct slice blocked = covered.length ? format("||parent.matches('{}')", covered) : TEXT("");
        script = slice_replace(script, TEXT("parent.hasAttribute('inert')"),
                               format("parent.hasAttribute('inert')&&(parent===node.closest('[inert],dialog:modal'){})",
                                      blocked));
    }
    // All roots of one row carry the same key. The path includes each enclosing list.
    put(out, TEXT("function focusPath(node){const path=[];"
                  "for(let p=node?.closest?.('[data-exact-row-key]');p;"
                  "p=p.parentElement?.closest('[data-exact-row-key]'))path.unshift(p.dataset.exactRowKey);"
                  "if(path.length)return JSON.stringify(path)}"));
    script = slice_replace(script, TEXT("const row=focusRows.get(node);"),
                           TEXT("const row=[null,focusPath(node)];"));
    script = slice_replace(script, TEXT("/*control.targets*/"), target_nodes(covered.length != 0));
    script = slice_replace(script, TEXT("/*control.target-arg*/"), TEXT(",apply,includeAriaHidden"));
    script = slice_replace(script, TEXT("/*control.target-action*/"), TEXT("if(apply)return apply(node);"));
    script = slice_replace(script, TEXT("/*control.check-aria*/"), TEXT("!includeAriaHidden&&"));
    EACH (key, TEXTS(TEXT("missing"), TEXT("ambiguous"), TEXT("inert"), TEXT("hidden")))
        script = slice_replace(script, format("/*control.focus-{}*/", *key), TEXT("return;"));
    put(out, script);
}

static const char page[] = "[data-exact-scroll-document]:not([data-route-pane=\"\"][inert] *,[data-route-modal] *)";

static void read_targets(struct builder *out, const struct web_scroll *scroll, bool covered) {
    if (scroll->lang) {
        static const char language[] = {
#embed "../../../web/src/lang-of.js"
        };
        put(out, slice_replace((struct slice){language, sizeof language}, TEXT("/*lang.targets*/"),
                               target_nodes(covered)));
    }
    if (scroll->geometry) {
        static const char geometry[] = {
#embed "../../../web/src/geometry.js"
        };
        put(out, (struct slice){geometry, sizeof geometry});
    }
    if (scroll->range) {
        static const char range[] = {
#embed "../../../web/src/range-frame.js"
        };
        put(out, (struct slice){range, sizeof range});
    }
    if (scroll->metrics) {
        static const char metrics[] = {
#embed "../../../web/src/scroll-metrics.js"
        };
        struct slice script = {metrics, sizeof metrics}, error = {};
        if (!web_alternative(&script, TEXT("page"), true, &error))
            panic(error);
        put(out, slice_replace(script, TEXT("$page"), slice_of(page)));
    }
}

bool web_scroll_offset(enum generated_prop_id prop) {
    return prop == GENERATED_PROP_ID_SCROLL_LEFT || prop == GENERATED_PROP_ID_SCROLL_TOP;
}

bool web_scroll_offsets(const struct plan *plan) {
    EACH (binding, plan->bindings)
        if (binding->kind == BINDING_KIND_PROP && web_scroll_offset(binding->id))
            return true;
    return false;
}

// Place both axes after the children have established the scroll range.
static bool offset_runtime(const struct plan *plan, struct builder *out, struct slice *error) {
    static const char source[] = {
#embed "../../../web/src/scroll-offsets.js"
    };
    struct slice text = {source, sizeof source};
    bool page = false;
    EACH (binding, plan->bindings)
        page |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_SCROLL_DOCUMENT);
    TRY(web_alternative(&text, TEXT("page"), page, error));
    put(out, text);
    put(out, TEXT("let $offsets;function $offset(n,k,v){"
                  "if(!$offsets)return scrollOffsets(n,{[k]:v});"
                  "let a=$offsets.get(n);if(!a)$offsets.set(n,a={});a[k]=v}"));
    return true;
}

static bool uses_targets(const struct web_projection *context) {
    const struct web_scroll *scroll = &context->page.scroll;
    return scroll->seek || scroll->by || scroll->reveal || scroll->focus || scroll->select_text
           || scroll->picker || scroll->selection || scroll->geometry || scroll->metrics || scroll->range
           || scroll->lang || scroll->fields || scroll->moves || web_media_target(context)
           || scroll->fullscreen || scroll->popover || scroll->context_popover
           || context->page.commands.motion_result || context->page.commands.selection_result;
}

bool web_scroll_visits(const struct web_projection *context) {
    return context->route_history && context->page.scroll.pending && uses_targets(context)
           && web_inert_covered(context).length;
}

bool web_scroll_runtime(struct web_projection *context, struct builder *out, struct slice *error) {
    const struct web_scroll *scroll = &context->page.scroll;
    if (scroll->offsets)
        TRY(offset_runtime(context->plan, out, error));
    bool targets = uses_targets(context);
    if (!targets && !scroll->blur && !scroll->page_fullscreen && !scroll->exit_fullscreen)
        return true;
    put(out, TEXT("const $scroll=(()=>{const r=document.body;"));
    struct slice covered = web_inert_covered(context);
    if (targets)
        focus_targets(out, context, covered);
    read_targets(out, scroll, covered.length != 0);
    if (context->page.commands.selection_result) {
        static const char selection[] = {
#embed "../../../web/src/selection-result.js"
        };
        put(out, TEXT("function elementCommand([method,id,...args],key){focusById(id,key,node=>{"
                      "if(node.selectionStart!=null)node.setSelectionRange(...args)})}"));
        put(out, slice_replace((struct slice){selection, sizeof selection},
                               TEXT("[call[1],after]"), TEXT("[['setSelectionRange',...call[1]],after]")));
    }
    if (context->page.commands.motion_result) {
        static const char motions[] = {
#embed "../../../web/src/motion-end.js"
        };
        struct slice script = slice_replace((struct slice){motions, sizeof motions}, TEXT("/*motion.targets*/"),
                                             target_nodes(covered.length != 0));
        // A paused transition reversed at time zero is cancelled without a
        // replacement. After getAnimations flushes style, it is idle even if
        // a later finish() resolves the old promise in the same task.
        script = slice_replace(script, TEXT("!wait.motions.includes(a)))wait.lost=true;"),
                               TEXT("!wait.motions.includes(a))||wait.motions.some(a=>"
                                    "a.transitionProperty&&a.playState==='idle'))wait.lost=true;"));
        put(out, script);
    }
    if (scroll->fullscreen) {
        static const char request[] = {
#embed "../../../web/src/request-fullscreen.js"
        };
        put(out, (struct slice){request, sizeof request});
    }
    if (scroll->page_fullscreen) {
        static const char enter[] = {
#embed "../../../web/src/page-fullscreen.js"
        };
        put(out, (struct slice){enter, sizeof enter});
    }
    if (scroll->exit_fullscreen) {
        static const char leave[] = {
#embed "../../../web/src/exit-fullscreen.js"
        };
        struct slice script = {leave, sizeof leave};
        TRY(web_alternative(&script, TEXT("page"), scroll->page_fullscreen, error));
        put(out, script);
    }
    if (scroll->popover || scroll->context_popover) {
        static const char popover[] = {
#embed "../../../web/src/popover.js"
        };
        struct slice script = {popover, sizeof popover};
        TRY(web_alternative(&script, TEXT("selection"), scroll->context_selection, error));
        TRY(web_alternative(&script, TEXT("context"), scroll->context_popover, error));
        script = slice_replace(script, TEXT("trigger.dataset.k?.replace(/^n[0-9]+/,'')"), TEXT("trigger"));
        put(out, script);
    }
    if (scroll->blur) {
        static const char blur[] = {
#embed "../../../web/src/blur-target.js"
        };
        put(out, (struct slice){blur, sizeof blur});
    }
    if (scroll->seek)
        seek_rows(out, web_list_windows(context->plan), web_development(context));
    if (scroll->reveal)
        put(out, TEXT("function reveal([id,block,inline,behavior],from){focusById(id,from,node=>"
                      "node.scrollIntoView({block:block??undefined,inline:inline??undefined,"
                      "behavior:behavior??undefined}))}"));
    if (scroll->by)
        put_format(out, "function by(args,from){{if(args.length===2)window.scrollBy(...args);"
                        "else focusById(args[0],from,node=>{{if(node.matches('{}')&&node.getClientRects().length)"
                        "node=window;node.scrollBy(args[1],args[2])}})}}", slice_of(page));
    if (scroll->fields) {
        static const char commands[] = {
#embed "../../../web/src/field-command.js"
        };
        if (web_editor_enabled(context->plan))
            put(out, TEXT("const {formatEditor,replaceEditor}=$editor;"));
        put(out, (struct slice){commands, sizeof commands});
    }
    put(out, TEXT("return{"));
    if (web_scroll_visits(context))
        put(out, TEXT("beginVisit(){commandVisit=null;return routeLeaf(state[routerSlot])[0]},"
                      "apply(visit,fn,args,key){commandVisit=visit;try{fn(args,key)}finally{commandVisit=null}},"));
    if (context->page.commands.selection_result)
        put(out, TEXT("selectionThen,"));
    if (context->page.commands.motion_result)
        put(out, TEXT("beginMotion,startMotions,"));
    if (scroll->popover)
        put(out, TEXT("popoverCommand,"));
    if (scroll->context_popover)
        put(out, TEXT("contextPopover,"));
    if (scroll->fullscreen)
        put(out, TEXT("requestFullscreen:([id],from)=>requestFullscreenById(id,from),"));
    if (scroll->page_fullscreen)
        put(out, TEXT("enterFullscreen,"));
    if (scroll->exit_fullscreen)
        put(out, TEXT("leaveFullscreen,"));
    if (scroll->moves)
        put(out, TEXT("queueBlockMove:$editor.queueBlockMove,focusById,"));
    if (scroll->fields)
        put(out, TEXT("format:(args,from)=>fieldCommand(['format',...args],from),"
                      "setRangeText:(args,from)=>fieldCommand(['setRangeText',...args],from),"));
    if (web_media_target(context) && !scroll->moves)
        put(out, TEXT("focusById,"));
    if (scroll->lang)
        put(out, TEXT("langOf,"));
    if (scroll->geometry)
        put(out, TEXT("elementGeometry,"));
    if (scroll->range)
        put(out, TEXT("rangeFrame,"));
    if (scroll->metrics)
        put(out, TEXT("scrollMetrics,"));
    if (scroll->focus)
        put(out, TEXT("focus:([id],from)=>focusById(id,from),"));
    if (scroll->blur)
        put(out, TEXT("blur:([id])=>blurActive(id),"));
    if (scroll->select_text)
        put(out, context->plan->router.some
                 ? TEXT("selectText:([id],from)=>focusById(id,from,n=>{r._claim=n;n.select?.()}),")
                 : TEXT("selectText:([id],from)=>focusById(id,from,n=>n.select?.()),"));
    if (scroll->picker)
        put(out, TEXT("showPicker:([id],from)=>focusById(id,from,n=>{if(n.type==='file')n.value='';"
                      "n.showPicker?.()}),"));
    if (scroll->selection)
        put(out, TEXT("setSelectionRange:([id,...args],from)=>focusById(id,from,n=>{"
                      "if(n.selectionStart!=null)n.setSelectionRange(...args)}),"));
    if (scroll->seek)
        put(out, TEXT("seek,"));
    if (scroll->reveal)
        put(out, TEXT("reveal,"));
    if (scroll->by)
        put(out, TEXT("by,"));
    put(out, TEXT("}})();"));
    return true;
}
