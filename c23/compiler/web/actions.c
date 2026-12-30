// web/src/active.rs, lowering.rs, expr_ops.rs and events.rs
#include "cold-controls.h"
#include "actions.h"
#include "symbol.h"
#include "route-slide.h"
#include "tx-lazy.h"
#include "paint-parts.h"
#include "page-scroll.h"
#include "preview.h"
#include "development.h"
#include "closure.h"
#include "publish.h"
#include "styles-ground.h"
#include "value-types.h"
#include "../base/command.h"
#include "markdown.h"
#include "editor.h"
#include "field-input.h"
#include "inert.h"
#include "decorations.h"
#include "world.h"
#include "drawing.h"
#include "module-views.h"
#include "modules.h"
#include "emit-expr.h"
#include "routes.h"
#include "route-loading.h"
#include "route-views.h"
#include "regions.h"
#include "route-split.h"
#include "route-split-runtime.h"
#include "route-modal.h"
#include "live-styles.h"
#include "keyframes.h"
#include "viewport-pointer.h"
#include "timers.h"
#include "head.h"
#include "host-sources.h"
#include "shortcuts.h"
#include "tab-keys.h"
#include "shapes.h"
#include "tooltip.h"
#include "resources.h"
#include "instances.h"
#include "dialogs.h"
#include "gestures.h"
#include "media.h"
#include "scroll.h"
#include "list-window.h"
#include "observers.h"
#include "events.h"
#include "outbound.h"
#include "mutation.h"
#include "persistence.h"
#include "account.h"
#include "route-requests.h"
#include "guard-opening.h"
#include "streams.h"
#include "action-body.h"
#include "login-form.h"
#include "select.h"

// The same reads decide which bindings change and which initial values must reach the browser.
bool web_action_depends(struct web_projection *context, struct plan_code code, bool capture) {
    const struct plan *plan = context->plan;
    struct web_actions *actions = context->actions;
    bool changing = false;
    EACH (step, bytecode_input_instructions(plan, plan_code(plan, code))) {
        if (!step->ok)
            continue;
        if (step->value.op == OPCODE_LOAD_BOUND || step->value.op == OPCODE_LOAD_ITEM
            || step->value.op == OPCODE_LOAD_INDEX) {
            const struct web_scope *scope = context->scope;
            for (uint32_t i = 0; scope && i < step->value.args.at[0]; ++i)
                scope = scope->caller;
            changing |= scope && scope->item_js.length;
        }
        if (step->value.op == OPCODE_LOAD_RESOURCE || step->value.op == OPCODE_CURRENT_RESOURCE
            || step->value.op == OPCODE_PENDING_MORE_RESOURCE || step->value.op == OPCODE_HAS_MORE_RESOURCE
            || step->value.op == OPCODE_CAPPED_RESOURCE || step->value.op == OPCODE_FAILED_MORE_RESOURCE
            || step->value.op == OPCODE_FAILURE_MORE_RESOURCE
            || step->value.op == OPCODE_PENDING_RESOURCE || step->value.op == OPCODE_FAILED_RESOURCE
            || step->value.op == OPCODE_FAILURE_RESOURCE || step->value.op == OPCODE_PENDING_MUTATION
            || step->value.op == OPCODE_FAILED_MUTATION || step->value.op == OPCODE_FAILURE_MUTATION
            || step->value.op == OPCODE_PENDING_KEY)
            changing = true;
        if (step->value.op != OPCODE_LOAD_SLOT)
            continue;
        uint32_t id = (uint32_t)step->value.args.at[0];
        // A dormant branch first reads its slots when it mounts. Even a slot
        // without a writer can have an invalid sample value before that turn.
        changing |= context->page.hidden || u32_set_has(actions->writable, id);
        if (capture)
            u32_set_add(&actions->slots, id);
    }
    return changing;
}

static bool action_function(struct web_projection *context, uint32_t id, uint32_t node, struct slice *name,
                            struct slice *error);

bool web_mount(struct web_projection *context, struct web_scope *scope, struct slice *error) {
    struct web_actions *live = context->actions;
    if (!live)
        return true;
    TRY(web_instance_mount(context, scope, &live->timers, &live->values, live->guard, error));
    const struct web_scope *saved = context->scope;
    context->scope = scope;
    bool ok = web_mutation_mount(context, action_function, &live->bodies, error);
    context->scope = saved;
    return ok;
}

bool web_actions_begin(struct web_projection *context, struct slice *error) {
    bool reader;
    TRY(web_reader_option(context, &reader, error));
    bool styled;
    TRY(web_editor_option(context, &styled, error));
    const struct plan *plan = context->plan;
    context->actions = nullptr;
    bool dynamic = plan->router.some && web_route_dynamic(context);
    bool languages = plan->locales.count > 1
                     && (plan->locale.some || plan->format.some || web_clock_language(plan));
    struct u32_set hydration = web_persistence_slots(plan);
    if (dynamic)
        web_route_initializers(plan, &hydration);
    TRY(web_part_rules(context, error));
    web_media_prepare(context);
    context->page.static_routes = true;
    if (context->snapshot && !web_development(context))
        return true;
    struct web_tool_list tools = {};
    TRY(web_agent_tools(plan, &tools, error));
    web_context_popovers(context);
    bool embed = context->recording && context->recording->embed;
    if (!tools.count && !embed && !web_development(context) && !context->page.media
        && !context->worlds && !context->drawings && !web_modules_enabled(context)
        && !context->page.decorations && !web_has_motion(plan) && !web_scroll_offsets(plan)
        && !context->page.scroll.context_popover) {
        if (!languages && !hydration.count && !web_list_windows(plan) && web_markdown_static(context))
            return true;
        if (!web_editor_enabled(plan))
            context->page.cold_outlet = web_cold_outlet(context);
        if (context->page.cold_outlet.some)
            return true;
    }
    if (!tools.count && !web_development(context) && !context->page.media && !plan->handlers.count
        && !dynamic && !context->window_mode && !plan->timers.count
        && (!plan->resources.count || web_pointer_only(context)) && !plan->mutations.count
        && !languages && !context->worlds && !context->drawings
        && !web_list_windows(plan) && !web_modules_enabled(context) && !hydration.count
        && !web_scroll_offsets(plan) && !web_editor_enabled(plan)
        && !web_has_motion(plan) && !context->page.scroll.context_popover)
        return true;
    struct web_actions *live = allocate(sizeof *live);
    context->page.static_routes = false;
    context->actions = live;
    live->tools = tools;
    live->root = embed ? TEXT("r") : TEXT("document");
    live->route_dynamic = dynamic;
    if (web_test_hooks(context))
        for (uint32_t i = 0; i < plan->slots.count; ++i)
            if (!plan_slot(plan, i)->owner.some)
                u32_set_add(&live->slots, i);
    EACH (guard, plan->route_guards)
        web_action_depends(context, guard->predicate, true);
    struct u32_option hold = plan_route_hold_slot(plan);
    if (hold.some) {
        u32_set_add(&live->slots, hold.value);
        u32_set_add(&live->writable, hold.value);
    }
    live->languages = languages;
    live->hydration = hydration;
    EACH (slot, hydration)
        u32_set_add(&live->writable, *slot);
    if (languages && plan->locale.some)
        u32_set_add(&live->writable, plan->locale.value);
    if (languages && plan->format.some)
        u32_set_add(&live->writable, plan->format.value);
    if (dynamic)
        u32_set_add(&live->writable, plan->router.value);
    // A new visit initializes the slot from its own route parameters even when
    // no action writes the value after mounting.
    EACH (input, plan->visit_inputs) {
        u32_set_add(&live->writable, input->slot);
        u32_set_add(&live->checks, plan_slot(plan, input->slot)->ty);
    }
    for (uint32_t i = 0; i < plan->slots.count; ++i)
        if (plan->slots.at[i].late && !plan->slots.at[i].owner.some)
            u32_set_add(&live->writable, i);
    struct u32_set targets = {};
    EACH (tool, tools)
        u32_set_add(&targets, plan->tools.at[tool->index].action);
    EACH (handler, plan->handlers)
        u32_set_add(&targets, handler->action);
    EACH (event, plan->module_events)
        u32_set_add(&targets, event->action);
    EACH (callback, plan->component_use_actions)
        u32_set_add(&targets, callback->target);
    EACH (result, plan_result_actions(plan))
        u32_set_add(&targets, *result);
    EACH (row, plan->route_results)
        if (row->receiver.some)
            u32_set_add(&targets, row->receiver.value);
    struct slice streams;
    TRY(web_stream_targets(context, &targets, &streams, error));
    EACH (id, targets) {
        const struct actions_row *action = plan_action(plan, *id);
        EACH (step, bytecode_instructions(plan_code(plan, action->body))) {
            if (!step->ok) {
                *error = TEXT("Invalid action bytecode");
                return false;
            }
            uint32_t id = (uint32_t)step->value.args.at[0];
            if (step->value.op == OPCODE_STORE_SLOT && (!plan->router.some || plan->router.value != id))
                u32_set_add(&live->writable, id);
        }
    }
    TRY(web_mutation_prepare(context, &live->writable, action_function, &live->mutation_helpers, error));
    TRY(web_module_events(context, action_function, error));
    TRY(web_timers_prepare(context, &live->timers, &live->writable, web_action_depends, action_function, error));
    if (context->page.kept.count)
        u32_set_add(&live->slots, plan->router.value);
    EACH (id, context->page.kept) {
        u32_set_add(&live->writable, *id);
        u32_set_add(&live->checks, plan_slot(plan, *id)->ty);
    }
    if (!web_pointer_only(context))
        TRY(web_resources_prepare(context, &live->resources, web_action_depends, error));
    if (streams.length)
        TRY(web_stream_runtime(context, streams, action_function, &live->resources.script, error));
    return web_tool_actions(context, error);
}

static bool action_function(struct web_projection *context, uint32_t id, uint32_t node, struct slice *name,
                            struct slice *error) {
    struct web_actions *live = context->actions;
    *name = context->scope ? format("a{}_{}", id, node) : format("a{}", id);
    uint64_t key = (uint64_t)id << 32 | (context->scope ? node : UINT32_MAX);
    if (!u64_set_add(&live->emitted, key))
        return true;
    put_format(&live->bodies, "function {}(s,p,e){{", *name);
    TRY(web_action_update(context, id, error));
    put_byte(&live->bodies, '}');
    return true;
}

bool web_action_update(struct web_projection *context, uint32_t id, struct slice *error) {
    struct web_actions *live = context->actions;
    // Contract reads the old state for the entire action, including later assignments.
    put(&live->bodies, TEXT("const w=s.slice();"));
    if (context->window_mode)
        put(&live->bodies, TEXT("w.mode=s.mode||0;"));
    live->opens_window = false;
    TRY(web_action_body(context, id, error));
    web_dialog_commit(context, &live->bodies);
    if (context->plan->mutations.count)
        put(&live->bodies, TEXT("if(w.sends)commitSends(w);else "));
    put(&live->bodies, TEXT("if(w.some((x,i)=>x!==s[i])"));
    if (context->window_mode)
        put(&live->bodies, TEXT("||w.mode!==(s.mode||0)"));
    put(&live->bodies, TEXT(")paint(w);"));
    if (live->router_writes && context->plan->route_guards.count)
        put(&live->bodies, TEXT("w.navigate?.();"));
    web_dialog_finish(context, &live->bodies);
    web_outbound_finish(context, &live->bodies);
    web_module_commands_finish(context, &live->bodies);
    if (context->worlds)
        put(&live->bodies, TEXT("if(w.posts)for(const [send,args]of w.posts)send(...args);"));
    if (context->plan->resources.count && !web_pointer_only(context))
        put(&live->bodies, TEXT("if(w.refresh)refresh(w.refresh);"));
    if (context->plan->resource_pages.count)
        put(&live->bodies, TEXT("if(w.pages)for(const [id,retry]of w.pages)pageMore(id,retry);"));
    if (live->router_writes && !context->plan->route_guards.count)
        put(&live->bodies, TEXT("w.navigate?.();"));
    if (live->opens_window)
        put(&live->bodies, TEXT("if(w.windows)for(const deliver of w.windows)deliver();"));
    return true;
}

static bool any_tap_action(void *, uint32_t) {
    return true;
}

static bool listener(struct web_projection *context, const struct handlers_row *handler, uint32_t site,
                     uint32_t node, bool link, struct slice *error) {
    if (context->plan->nodes.at[site].node_type == GENERATED_NODE_TYPE_NATIVE_VIEW) {
        struct slice action;
        TRY(action_function(context, handler->action, node, &action, error));
        struct slice_args_range_pair_option event = plan_view_event(context->plan, handler);
        struct args_range args = event.some ? event.value.second : handler->args;
        for (uint32_t i = 0; i < args.len; i++)
            web_action_depends(context, plan_arg(context->plan, args.start + i)->expr, true);
        return web_module_view_listener(context, node, handler, action, &context->actions->listeners, error);
    }
    bool media = context->plan->nodes.at[site].node_type == GENERATED_NODE_TYPE_VIDEO
                 && web_media_event(handler->event);
    struct slice event;
    switch (handler->event) {
    case EVENT_KIND_ATOMPRESS:
    case EVENT_KIND_PASTE:
    case EVENT_KIND_COPY:
    case EVENT_KIND_DROP:
    case EVENT_KIND_DRAGENTER:
    case EVENT_KIND_DRAGLEAVE:
        event = event_kind_name(handler->event);
        break;
    case EVENT_KIND_CUT:
        *error = TEXT("cut needs its own web delivery mechanism");
        return false;
    case EVENT_KIND_HOVER:
        event = TEXT("pointerenter");
        break;
    case EVENT_KIND_MESSAGE:
        if (!context->worlds && context->plan->nodes.at[site].node_type != GENERATED_NODE_TYPE_WEB_VIEW)
            return web_action_unsupported(error, TEXT("message handlers outside a surface"));
        event = TEXT("message");
        break;
    case EVENT_KIND_NAVIGATE:
        event = TEXT("exact-navigate");
        break;
    case EVENT_KIND_TOGGLE:
        if (swipes_has_swipe(context->plan, &context->plan->nodes.at[site])) {
            *error = TEXT("the web has no swipe actions, so it reports no `toggle` for them. "
                          "Remove `toggle` here and use explicit buttons");
            return false;
        }
        event = event_kind_name(handler->event);
        break;
    case EVENT_KIND_SCROLLSNAPCHANGE:
        // Snap targets report the key of the innermost row containing the element.
        context->page.scroll.checked = true;
        context->page.scroll.list_keys = true;
        event = event_kind_name(handler->event);
        break;
    case EVENT_KIND_CONTEXTMENU:
    case EVENT_KIND_BEFOREUNLOAD:
    case EVENT_KIND_WHEEL:
    case EVENT_KIND_POINTERDOWN:
    case EVENT_KIND_POINTERUP:
    case EVENT_KIND_POINTERCANCEL:
    case EVENT_KIND_POINTERMOVE:
    case EVENT_KIND_REFRESH:
    case EVENT_KIND_FULLSCREENCHANGE:
    case EVENT_KIND_RESIZE:
    case EVENT_KIND_INTERSECT:
    case EVENT_KIND_CLOSE:
    case EVENT_KIND_CANCEL:
    case EVENT_KIND_ERROR:
    case EVENT_KIND_LOAD:
    case EVENT_KIND_KEYUP:
    case EVENT_KIND_FOCUSIN:
    case EVENT_KIND_FOCUSOUT:
    case EVENT_KIND_REACHSTART:
    case EVENT_KIND_REACHEND:
    case EVENT_KIND_SCROLL:
    case EVENT_KIND_SCROLLEND:
    case EVENT_KIND_SELECT:
    case EVENT_KIND_SELECTIONCHANGE:
    case EVENT_KIND_BEFOREINPUT:
    case EVENT_KIND_COMPOSITIONSTART:
    case EVENT_KIND_COMPOSITIONEND:
        event = event_kind_name(handler->event);
        break;
    case EVENT_KIND_KEYCAPTURE:
    case EVENT_KIND_KEY:
        event = TEXT("keydown");
        break;
    case EVENT_KIND_FOCUS:
        event = TEXT("focus");
        break;
    case EVENT_KIND_BLUR:
        event = TEXT("blur");
        break;
    case EVENT_KIND_PRESS:
        event = TEXT("click");
        break;
    case EVENT_KIND_INPUT:
        event = TEXT("input");
        break;
    case EVENT_KIND_CHANGE:
        event = TEXT("change");
        break;
    case EVENT_KIND_SUBMIT:
        event = TEXT("submit");
        break;
    default:
        if (!media && !web_gesture_event(handler->event))
            return web_action_unsupported(error, format("{} handlers", event_kind_name(handler->event)));
        event = event_kind_name(handler->event);
        break;
    }
    struct slice name;
    context->page.dialogs.handler = (uint32_t)(handler - context->plan->handlers.at) + 1;
    bool emitted = action_function(context, handler->action, node, &name, error);
    context->page.dialogs.handler = 0;
    if (!emitted)
        return false;
    struct builder *out = &context->actions->listeners;
    if (context->route_history && (handler->event == EVENT_KIND_BLUR
        || (handler->event == EVENT_KIND_CHANGE && context->plan->nodes.at[site].arm.some
            && context->plan->nodes.at[site].node_type == GENERATED_NODE_TYPE_TEXT_INPUT)))
        put_format(out, "n{}._retireBlur=true;", node);
    bool handled = false;
    TRY(web_dialog_listener(context, handler, node, out, &handled, error));
    if (!handled && u32_set_has(context->shape_buttons, site))
        return web_shape_listener(context, handler, site, node, name, error);
    if (web_gesture_event(handler->event)) {
        if (handler->event == EVENT_KIND_DBLCLICK) {
            struct handlers_row_ref_list one = {.at = &handler, .count = 1};
            if (plan_takes_record(context->plan, one, 0, any_tap_action, nullptr)) {
                web_attribute(&context->page.markup, TEXT("data-exact-tap"), TEXT(""));
                context->actions->gestures |= WEB_MULTI_TAP;
            }
        }
        TRY(web_gesture_listener(context->plan, site, node, handler->event, &context->actions->gestures, out,
                                 error));
        handled = true;
    }
    bool window_listener = web_window_listener(context->plan, site, handler->event, node, out);
    bool page_listener = !window_listener
                         && (handler->event == EVENT_KIND_SCROLL || handler->event == EVENT_KIND_SCROLLEND)
                         && web_page_scroller(context->plan, site);
    bool files = (handler->event == EVENT_KIND_INPUT || handler->event == EVENT_KIND_CHANGE)
                 && sites_file_input(context->plan, &context->plan->nodes.at[site])
                 && plan_action(context->plan, handler->action)->params.len > handler->args.len;
    if (window_listener)
        handled = true;
    else if (page_listener) {
        put_format(out, "pageListen(n{},'{}',e=>{{", node,
                   handler->event == EVENT_KIND_SCROLL ? TEXT("scroll") : TEXT("scrollend"));
        handled = true;
    }
    else if (web_editor_listener(context->plan, site, node, handler->event, out))
        handled = true;
    else if (web_field_listener(context, site, node, handler->event, out))
        handled = true;
    else if (web_observer_listener(handler->event, node, out))
        handled = true;
    else if (!media && web_dom_listener(&context->plan->nodes.at[site], handler->event, node, out))
        handled = true;
    else if (handler->event == EVENT_KIND_ATOMPRESS) {
        put_format(out, "attachAtomPress(n{},e=>{{", node);
        handled = true;
    } else if (files || handler->event == EVENT_KIND_PASTE || handler->event == EVENT_KIND_COPY
               || handler->event == EVENT_KIND_DROP || handler->event == EVENT_KIND_DRAGENTER
               || handler->event == EVENT_KIND_DRAGLEAVE) {
        web_clipboard_listener(context->plan, site, node, handler, out);
        handled = true;
    } else if (handler->event == EVENT_KIND_HOVER) {
        context->actions->hover = true;
        const struct actions_row *action = plan_action(context->plan, handler->action);
        context->actions->hover_box |= action->params.len > handler->args.len + 1;
        put_format(out, "$hover.listen(n{},e=>{{return ", node);
        handled = true;
    } else if (handler->event == EVENT_KIND_SCROLL) {
        put_format(out,
                   "{{let frame=0;n{}.addEventListener('scroll',e=>{{if(frame)return;"
                   "frame=requestAnimationFrame(()=>{{frame=0;if(!e.target.isConnected)return;",
                   node);
        handled = true;
    }
    if (!handled) {
        if (handler->event == EVENT_KIND_NAVIGATE)
            put_format(out, "n{}.dataset.routeNavigate='';", node);
        if (handler->event == EVENT_KIND_PRESS && context->page.cold && !context->actions->template
            && u32_set_has(context->page.cold->buttons, site))
            put_format(out, "n{}._earlySite={};", node, site);
        put_format(out, "n{}", node);
        if (handler->event == EVENT_KIND_SUBMIT)
            put(out, TEXT(".closest('form')"));
        bool click = handler->event == EVENT_KIND_PRESS && context->plan->nodes.at[site].handlers.len == 1;
        if (click)
            put(out, TEXT(".onclick=("));
        else
            put_format(out, ".addEventListener('{}',", event);
        web_cold_handler(context, site, handler->event, node, out);
        if (media && handler->event == EVENT_KIND_ERROR)
            put_format(out, "n{}._mediaError=", node);
        if (media && handler->event == EVENT_KIND_PICTUREINPICTUREERROR)
            put_format(out, "n{}._pictureError=", node);
        put(out, TEXT("e=>{"));
        // Navigation for local links runs on the document after the action.
        if (click && !(link && context->route_history))
            put(out, TEXT("e.stopPropagation();"));
    }
    if (web_keyboard_event(handler->event))
        put(out, TEXT("if(typeof e.key!=='string')return;"));
    if (media && handler->event == EVENT_KIND_FULLSCREENCHANGE)
        put_format(out, "if(e.target!==n{})return;", node);
    if (media && (handler->event == EVENT_KIND_ENTERPICTUREINPICTURE
                  || handler->event == EVENT_KIND_LEAVEPICTUREINPICTURE))
        put_format(out, "if(!n{}.isConnected&&!e.isTrusted)return;", node);
    else if (media && handler->event != EVENT_KIND_PICTUREINPICTUREERROR)
        put_format(out, "if(!n{}.isConnected)return;", node);
    if (handler->event == EVENT_KIND_NAVIGATE)
        put(out, TEXT("e.stopPropagation();e.preventDefault();"));
    if (handler->event == EVENT_KIND_SUBMIT)
        put(out, TEXT("e.preventDefault();"));
    bool menu = handler->event == EVENT_KIND_CONTEXTMENU && context->page.scroll.context_popover;
    bool slide = web_slide_press(context, site, handler);
    if (menu)
        put(out, TEXT("if("));
    if (slide)
        put(out, TEXT("routeSlide(()=>"));
    put_format(out, "turn(s=>{}(s,[", name);
    for (uint32_t i = 0; i < handler->args.len; i++) {
        struct plan_code arg = plan_arg(context->plan, handler->args.start + i)->expr;
        if (i)
            put_byte(out, ',');
        web_action_depends(context, arg, true);
        TRY(web_emit_expr(context, arg, out, error));
    }
    if (files) {
        if (handler->args.len)
            put_byte(out, ',');
        put(out, TEXT("e.picked.map(f=>[f.path,f.name,f.type,f.size,f.width?"
                      "?null,"
                      "f.height?"
                      "?null,f.duration?"
                      "?null])"));
    } else if (media)
        TRY(web_media_carried(context->plan, handler, out, error));
    else
        TRY(web_carried_at(context->plan, site, handler, out, error));
    if (slide)
        put(out, TEXT("],e)))});"));
    else if (menu)
        put(out, TEXT("],e))==='Accepted')$scroll.contextPopover(e)});"));
    else if (handler->event == EVENT_KIND_KEYCAPTURE)
        put(out, TEXT("],e))},true);"));
    else if (handler->event == EVENT_KIND_SCROLL && !window_listener && !page_listener)
        put(out, web_viewport_source(context->plan)
                     ? TEXT("],e))});viewportAfterScroll()},{passive:true})}")
                     : TEXT("],e))})},{passive:true})}"));
    else
        put(out, TEXT("],e))});"));
    if (context->plan->nodes.at[site].node_type == GENERATED_NODE_TYPE_WEB_VIEW)
        web_preview_listener(context, handler->event, node, out);
    return true;
}

static bool binding_writer(struct web_projection *context, uint32_t site, uint32_t node, struct slice tag,
                           const struct bindings_row *binding, struct slice *error) {
    web_closure_writer(context, binding);
    struct web_actions *live = context->actions;
    const struct nodes_row *row = &context->plan->nodes.at[site];
    uint32_t value = live->value_count++;
    if (row->node_type == GENERATED_NODE_TYPE_HEAD) {
        web_action_depends(context, binding->expr, true);
        return web_head_binding(context, binding, node, value, &live->values, &live->updates, live->guard,
                                error);
    }
    if (binding->kind == BINDING_KIND_STYLE) {
        web_action_depends(context, binding->expr, true);
        put_format(&live->values, "const v{}=", value);
        if (live->guard.length) {
            put_format(&live->values, "{}?", live->guard);
            put_format(&live->updates, "if({}){{", live->guard);
        }
        if (binding->id == GENERATED_STYLE_ID_EXIT_ANIMATION || binding->id == GENERATED_STYLE_ID_LAYOUT_TRANSITION)
            TRY(web_closing_writer(context, site, binding, node, value, &live->values, &live->updates, error));
        else
            TRY(web_style_writer(context, site, binding, node, value, &live->values, &live->updates, error));
        put(&live->values, live->guard.length ? TEXT(":null;") : TEXT(";"));
        if (live->guard.length)
            put_byte(&live->updates, '}');
        return true;
    }
    enum generated_prop_id prop = binding->id;
    struct slice field = {}, attribute = {};
    bool plain_markup = false;
    switch (prop) {
    case GENERATED_PROP_ID_BACKGROUND_MATERIAL:
        attribute = TEXT("data-exact-material");
        break;
    case GENERATED_PROP_ID_PROGRESSIVE_BLUR_RADIUS:
        attribute = TEXT("data-exact-blur");
        break;
    case GENERATED_PROP_ID_VIRTUALIZED:
        attribute = TEXT("data-exact-list");
        break;
    case GENERATED_PROP_ID_ESTIMATED_ITEM_HEIGHT:
    case GENERATED_PROP_ID_ESTIMATED_ITEM_WIDTH:
        break;
    case GENERATED_PROP_ID_DATASET:
        web_action_depends(context, binding->expr, true);
        return web_emit_live_dataset(context, binding->expr, node, value, &live->values, &live->updates,
                                     live->guard, error);
    case GENERATED_PROP_ID_SCROLL_TOP:
    case GENERATED_PROP_ID_SCROLL_LEFT:
        context->page.scroll.offsets = true;
        break;
    case GENERATED_PROP_ID_IMAGE_SOURCE:
    case GENERATED_PROP_ID_POSTER:
    case GENERATED_PROP_ID_SRC:
        if (row->node_type == GENERATED_NODE_TYPE_WEB_VIEW && prop == GENERATED_PROP_ID_SRC) {
            attribute = TEXT("src");
            break;
        }
        web_action_depends(context, binding->expr, true);
        if (prop == GENERATED_PROP_ID_IMAGE_SOURCE && web_symbol_changes(context, site))
            return web_symbol_binding(context, site, binding, node, value, error);
        return web_image_binding(context, binding, node, value, &live->values, &live->updates, live->guard,
                                 error);
    case GENERATED_PROP_ID_TEXT: {
        EACH (other, sites_node_bindings(context->plan, row)) {
            if (!bindings_row_is_prop(*other, GENERATED_PROP_ID_MARKUP))
                continue;
            if (web_guard_documents(context) && web_guard_parameter(context->plan, binding->expr))
                return true;
            // A development session can move between build-time documents.
            // Without the live reader its dynamic view only has the source text.
            bool reader;
            TRY(web_reader_option(context, &reader, error));
            plain_markup = web_development(context) && !reader && web_route_dynamic(context);
            if (!plain_markup)
                TRY(web_reader_site(context, site, error));
        }
        struct schedule_group group = {.kind = SCHEDULE_GROUP_NODE, .node = site};
        if (topology_children(context->tree, group).count)
            return web_action_unsupported(error, TEXT("changing text with inline children"));
        field = TEXT("textContent");
        break;
    }
    case GENERATED_PROP_ID_NAVIGATION_KEY:
        web_action_depends(context, binding->expr, true);
        return web_route_key_binding(context, site, binding, node, value, &live->values, &live->updates,
                                     live->guard, error);
    case GENERATED_PROP_ID_HREF: {
        if (slice_is(tag, "use"))
            return web_action_unsupported(error, TEXT("changing SVG references"));
        attribute = TEXT("href");
        break;
    }
    case GENERATED_PROP_ID_VALUE:
        field = TEXT("value");
        break;
    case GENERATED_PROP_ID_INERT:
        field = TEXT("inert");
        break;
    case GENERATED_PROP_ID_RETAIN_FOCUS:
        context->page.commands.retain_focus = true;
        break;
    case GENERATED_PROP_ID_ACCESSIBILITY_ROLE:
        attribute = sites_literal_text(context->plan, row, GENERATED_PROP_ID_LIST_STYLE).some
                        ? TEXT("data-exact-group-role") : TEXT("role");
        break;
    case GENERATED_PROP_ID_DISABLED:
        field = TEXT("disabled");
        break;
    case GENERATED_PROP_ID_CHECKED:
        field = slice_is(tag, "option") ? TEXT("selected") : TEXT("checked");
        break;
    case GENERATED_PROP_ID_ACCESSIBILITY_EXPANDED:
        if (slice_is(tag, "details"))
            field = TEXT("open");
        else
            attribute = web_plain_attribute(prop, tag);
        break;
    case GENERATED_PROP_ID_EDITABLE:
        field = TEXT("readOnly");
        break;
    default: {
        attribute = web_plain_attribute(prop, tag);
        if (!attribute.length)
            return web_action_unsupported(error, format("changing {}", generated_prop_id_name(prop)));
        break;
    }
    }
    web_action_depends(context, binding->expr, true);
    put_format(&live->values, "const v{}=", value);
    if (live->guard.length)
        put_format(&live->values, "{}?", live->guard);
    if (prop == GENERATED_PROP_ID_EDITABLE)
        put(&live->values, TEXT("!("));
    if (prop == GENERATED_PROP_ID_VALUE || prop == GENERATED_PROP_ID_TEXT)
        put(&live->values, TEXT("String("));
    if (prop == GENERATED_PROP_ID_ACCESSIBILITY_KEY_SHORTCUTS) {
        context->page.live_shortcuts = true;
        put(&live->values, TEXT("$shortcuts("));
        TRY(web_emit_expr(context, binding->expr, &live->values, error));
        put_byte(&live->values, ')');
    } else if (prop == GENERATED_PROP_ID_BACKGROUND_MATERIAL || prop == GENERATED_PROP_ID_PROGRESSIVE_BLUR_RADIUS)
        TRY(web_material_live(context, site, tag, binding, &live->values, error));
    else if (prop == GENERATED_PROP_ID_HREF)
        TRY(web_href_binding(context, binding, &live->values, error));
    else
        TRY(web_emit_expr(context, binding->expr, &live->values, error));
    if (prop == GENERATED_PROP_ID_EDITABLE || prop == GENERATED_PROP_ID_VALUE
        || prop == GENERATED_PROP_ID_TEXT)
        put_byte(&live->values, ')');
    if (live->guard.length) {
        put(&live->values, TEXT(":null"));
        put_format(&live->updates, "if({}){{", live->guard);
    }
    put_byte(&live->values, ';');
    if (web_scroll_offset(prop)) {
        put_format(&live->updates, "$offset(n{},'{}',v{});", node, generated_prop_id_name(prop), value);
    } else if (prop == GENERATED_PROP_ID_ESTIMATED_ITEM_WIDTH || prop == GENERATED_PROP_ID_ESTIMATED_ITEM_HEIGHT) {
        put_format(&live->updates, "if(n{}.dataset.exactEstimate!==String(v{})){{"
                                   "n{}.dataset.exactEstimate=v{};"
                                   "n{}.style.setProperty('--exact-estimate-{}',v{}+'px')}}",
                   node, value, node, value, node, site, value);
    } else if (prop == GENERATED_PROP_ID_RETAIN_FOCUS) {
        put_format(&live->updates, "n{}.toggleAttribute('data-exact-retain-focus',v{});", node, value);
    } else if (prop == GENERATED_PROP_ID_INERT && context->plan->router.some) {
        put_format(&live->updates, "{{const e=n{};e._exactInert=!!v{};e.inert=e._exactInert||"
                                   "e.dataset.routePane===''||(e.dataset.routeTop==='false'&&"
                                   "e.dataset.routeList===undefined);}}", node, value);
    } else if (prop == GENERATED_PROP_ID_CHECKED && slice_is(tag, "input")
               && sites_handles(context->plan, row, EVENT_KIND_PRESS)) {
        // A checkbox toggles before click dispatch. An unrelated press must not
        // undo the toggle before the browser delivers input and change.
        put_format(&live->updates, "if(n{}.model!==v{})n{}.checked=n{}.model=v{};", node, value, node, node, value);
    } else if (plain_markup) {
        put_format(&live->updates, "if(n{}.textContent!==v{})n{}.textContent=v{};", node, value, node, value);
    } else if (prop == GENERATED_PROP_ID_TEXT && u32_set_has(context->page.live_readers, site)) {
        put_format(&live->updates, "patchMarkdown(n{},v{},{});", node, value,
                   web_markdown_preview(context->plan, site) ? TEXT("true") : TEXT("false"));
    } else if (prop == GENERATED_PROP_ID_TEXT && slice_is(tag, "option") && web_option_lines(context, site)) {
        put_format(&live->updates, "$option(n{},v{});", node, value);
    } else if (prop == GENERATED_PROP_ID_TEXT && context->scope && context->plan->component_uses.count > 1) {
        live->text_patch = true;
        put_format(&live->updates, "$text(n{},v{});", node, value);
    } else if (prop == GENERATED_PROP_ID_TEXT) {
        put_format(&live->updates, "if(!n{}.firstChild)n{}.append(document.createTextNode(''));", node, node);
        put_format(&live->updates, "if(n{}.firstChild.data!==v{})n{}.firstChild.data=v{};", node, value, node,
                   value);
    } else if (prop == GENERATED_PROP_ID_VALUE && web_field_binding(context, row, node, value, &live->updates)) {
        // The field defers writes until composition ends.
    } else if ((prop == GENERATED_PROP_ID_EDITABLE || prop == GENERATED_PROP_ID_DISABLED)
               && web_editor_site(context->plan, row)) {
        put_format(&live->updates, "n{}.toggleAttribute('{}',v{});", node, field, value);
    } else if (prop == GENERATED_PROP_ID_ACCESSIBILITY_ROLE && slice_is(tag, "select")) {
        put_format(&live->updates,
                   "if(v{}==null||v{}==='{}')n{}.removeAttribute('role');else n{}.setAttribute('role',v{});",
                   value, value, context->selection.menu ? TEXT("combobox") : TEXT("listbox"), node, node, value);
    } else if (prop == GENERATED_PROP_ID_ACCESSIBILITY_LABEL && row->node_type == GENERATED_NODE_TYPE_IMAGE
               && (slice_is(tag, "svg") || web_symbol_changes(context, site))) {
        web_image_label(context->plan, row, node, value, &live->updates);
    } else if (attribute.length) {
        put_format(&live->updates,
                   "if(v{}==null)n{}.removeAttribute('{}');"
                   "else if(n{}.getAttribute('{}')!==String(v{}))n{}.setAttribute('{}',v{});",
                   value, node, attribute, node, attribute, value, node, attribute, value);
    } else {
        // Assigning an unchanged field value would reset its selection.
        put_format(&live->updates, "if(n{}.{}!==v{})n{}.{}=v{};", node, field, value, node, field, value);
        if (row->node_type == GENERATED_NODE_TYPE_CONTROL && slice_is(tag, "input")
            && (prop == GENERATED_PROP_ID_CHECKED || prop == GENERATED_PROP_ID_VALUE)
            && (context->authored_inert || web_inert_covered(context).length))
            put_format(&live->updates, "n{}.model=n{}.{};", node, node, field);
    }
    if (live->guard.length)
        put_byte(&live->updates, '}');
    return true;
}

bool web_live_node(struct web_projection *context, uint32_t site, struct slice tag, struct slice *error) {
    TRY(web_gesture_row(context, site, tag, error));
    struct web_actions *live = context->actions;
    if (!live)
        return true;
    const struct plan *plan = context->plan;
    const struct nodes_row *row = &plan->nodes.at[site];
    live->gestures |= web_motion_features(plan, row);
    uint32_t node = live->node_count;
    bool editor = web_editor_site(plan, row);
    bool select = context->selection.menu && slice_is(tag, "select");
    bool needed = editor || select || row->handlers.len != 0;
    const struct web_scope *visit = web_split_row(context, site);
    if (visit && visit->item_js.length && !web_split_pane(plan, site)) {
        if (live->guard.length)
            put_format(&live->updates, "if({})", live->guard);
        put_format(&live->updates, "{{const nav=s[{}],visit={}[0],pane=n{};"
                                   "pane.dataset.exactVisit=visit;"
                                   "pane.dataset.routeTop=nav[1].find(t=>t[0]===nav[0])[1].at(-1)[0]===visit;}}",
                   plan->router.value, visit->item_js, node);
        needed = true;
    }
    if (row->node_type == GENERATED_NODE_TYPE_VIDEO) {
        needed = true;
        TRY(web_media_node(context, site, node, live->guard, &live->values, &live->updates, web_action_depends, error));
    }
    TRY(web_module_view_node(context, site, node, &live->listeners, &live->values, &live->updates,
                             live->guard, &needed, error));
    if (row->surface.some) {
        needed = true;
        TRY(web_world_values(context, site, node, live->guard, &live->values, &live->updates, web_action_depends, error));
    }
    TRY(web_control_mode(context, site, node, live->value_count++, &live->values, &live->updates, live->guard,
                         &needed, error));
    if (context->ink && context->ink[site].pin)
        web_ink_pin(context, site, node, live->value_count++, &live->values, &live->updates, live->guard, &needed);
    bool atom_binding = false;
    TRY(web_atom_binding(context, site, node, live->guard, &live->values, &live->updates, web_action_depends,
                         &atom_binding, error));
    needed |= atom_binding;
    bool changing_animation = false;
    const struct bindings_row *decorations = nullptr;
    const struct bindings_row *timeline[2] = {};
    for (uint32_t j = 0; j < row->bindings.len; ++j) {
        const struct bindings_row *binding = &plan->bindings.at[row->bindings.start + j];
        if (select && bindings_row_is_prop(*binding, GENERATED_PROP_ID_VALUE))
            continue;
        if (binding->kind == BINDING_KIND_STYLE && web_pointer_style(context, site, binding->id, false))
            continue;
        if (editor && bindings_row_is_prop(*binding, GENERATED_PROP_ID_ATOM_FACES))
            continue;
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_DECORATION_STYLES))
            continue;
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_DECORATIONS)) {
            decorations = binding;
            continue;
        }
        if (atom_binding
            && (bindings_row_is_prop(*binding, GENERATED_PROP_ID_TEXT)
                || bindings_row_is_prop(*binding, GENERATED_PROP_ID_ATOM_FACES)))
            continue;
        if (row->node_type == GENERATED_NODE_TYPE_VIDEO && web_media_binding(binding))
            continue;
        if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_MODE)) {
            web_action_depends(context, binding->expr, true);
            continue;
        }
        if (row->node_type == GENERATED_NODE_TYPE_NATIVE_VIEW && binding->kind == BINDING_KIND_PROP
            && (binding->id == GENERATED_PROP_ID_NATIVE_VIEW_PROPS
                || binding->id == GENERATED_PROP_ID_NATIVE_VIEW_MODULE_NAME)) {
            web_action_depends(context, binding->expr, true);
            continue;
        }
        if (binding->kind == BINDING_KIND_PROP && web_inert_prop(binding->id))
            continue;
        if (row->node_type == GENERATED_NODE_TYPE_LIST
            && bindings_row_is_prop(*binding, GENERATED_PROP_ID_KEEP_MOUNTED))
            continue;
        if ((bindings_row_is_prop(*binding, GENERATED_PROP_ID_ESTIMATED_ITEM_HEIGHT)
             || bindings_row_is_prop(*binding, GENERATED_PROP_ID_ESTIMATED_ITEM_WIDTH))
            && (!web_list_styles_rows(plan, site) || binding->id != web_list_estimate(plan, site)))
            continue;
        if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_ANIMATION_TIMELINE)
            || bindings_row_is_style(*binding, GENERATED_STYLE_ID_ANIMATION_RANGE)) {
            timeline[binding->id == GENERATED_STYLE_ID_ANIMATION_RANGE] = binding;
            continue;
        }
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_ID)
            || bindings_row_is_prop(*binding, GENERATED_PROP_ID_COMMANDFOR)) {
            bool handled = false;
            TRY(web_dialog_binding(context, site, node, binding, live->guard, &live->values, &live->updates,
                                   &handled, error));
            if (handled) {
                needed = true;
                continue;
            }
        }
        bool key = plan->router.some && bindings_row_is_prop(*binding, GENERATED_PROP_ID_NAVIGATION_KEY);
        bool route_key = key && web_route_dynamic(context);
        // A cloned outlet starts with the template's covered panes. Its own visit decides which pane opens.
        if (key && !binding->written && !plan->route_splits.count
            && (!route_key || !web_split_pane(plan, site) || !web_visit_row(plan, context->scope, binding->expr)))
            continue;
        bool offset = binding->kind == BINDING_KIND_PROP && web_scroll_offset(binding->id);
        bool inert = plan->router.some && bindings_row_is_prop(*binding, GENERATED_PROP_ID_INERT);
        if (!route_key && !offset && !inert && !web_action_depends(context, binding->expr, false)
            && !web_style_follows(context, binding))
            continue;
        if (binding->kind == BINDING_KIND_STYLE && web_style_merged(plan, row, binding))
            continue;
        changing_animation |= bindings_row_is_style(*binding, GENERATED_STYLE_ID_ANIMATION);
        TRY(binding_writer(context, site, node, tag, binding, error));
        needed = true;
    }
    // The animation shorthand resets both longhands, even when their own values are constant.
    for (uint32_t i = 0; i < 2; i++) {
        const struct bindings_row *binding = timeline[i];
        if (binding && (changing_animation || web_action_depends(context, binding->expr, false)
                        || web_style_follows(context, binding))) {
            TRY(binding_writer(context, site, node, tag, binding, error));
            needed = true;
        }
    }
    if (editor)
        TRY(web_editor_binding(context, site, node, live->guard, &live->values, &live->updates, web_action_depends, error));
    if (decorations) {
        TRY(web_decoration_binding(context, row, node, decorations, error));
        needed = true;
    }
    if (!needed) {
        if (context->scope && context->scope->reader_table) {
            context->scope->reader_table->capture = true;
            web_attribute(&context->page.markup, TEXT("data-k"),
                          format("m{}-0:{}", site, context->scope->row_key));
        }
        return true;
    }
    bool redraw = web_symbol_changes(context, site);
    if (redraw && row->handlers.len)
        put_format(&live->listeners, "n{}.$bindSymbol=()=>{{", node);
    for (uint32_t i = 0; i < row->handlers.len; i++) {
        const struct handlers_row *handler = plan_handler(plan, row->handlers.start + i);
        TRY(listener(context, handler, site, node, slice_is(tag, "a"), error));
    }
    if (redraw && row->handlers.len)
        put_format(&live->listeners, "}};n{}.$bindSymbol();", node);
    if (select)
        TRY(web_select_bind(context, site, node, error));
    struct slice key = context->scope ? format("n{}_{}", site, node) : format("n{}", site);
    web_attribute(&context->page.markup, TEXT("data-k"), key);
    put(&live->nodes, redraw ? TEXT("let ") : TEXT("const "));
    put_format(&live->nodes, "n{}={}{}.querySelector('[data-k=\"{}\"]'){};", node,
               editor ? TEXT("$editor.mount(") : TEXT(""), live->root, key, editor ? TEXT(")") : TEXT(""));
    live->node_count++;
    return true;
}

bool web_head_hidden(const struct web_projection *context) {
    return context->page.hidden > 0;
}

bool web_defer_binding(struct web_projection *context, struct plan_code code) {
    return context->page.hidden && context->actions && web_action_depends(context, code, false);
}

bool web_changing_branch(const struct web_projection *context) {
    return context->actions && (context->actions->guard.length || context->actions->template);
}

static struct slice condition(uint32_t id, bool value) {
    return format("b{}==={}", id, value ? TEXT("true") : TEXT("false"));
}

static bool adjacent_panes(const struct web_projection *context) {
    return web_declared_sheets(context) || web_has_route_modal(context->plan);
}

// The unselected arm lives in a template. Moving its DOM nodes preserves their registered
// handlers. Only the selected arm evaluates bindings on a turn, including nested conditions.
bool web_live_when(struct web_projection *context, struct web_scope *scope, bool initial,
                   bool (*emit)(void *data, uint32_t arm, struct slice *error), void *data,
                   struct slice *error) {
    const struct regions_row *row = plan_region(context->plan, scope->region.value);
    struct web_actions *live = context->actions;
    struct slice name = web_view_route(context, row);
    bool own = name.length && web_route_entry(context, name);
    if (live && live->template && name.length && !own && web_regions_data(context))
        initial = false;
    uint32_t show = initial ? 0 : 1;
    if (!live || web_route_fixed(context, row) || !web_action_depends(context, row->subject, false))
        return show >= row->arms.len || emit(data, row->arms.start + show, error);
    web_action_depends(context, row->subject, true);
    uint32_t id = live->branch_count++;
    live->swaps = true;
    struct slice root = live->root, guard = live->guard;
    if (live->template && adjacent_panes(context))
        put_format(&live->nodes, "const r{}=$anchor({},'r{}'),z{}=$anchor({},'z{}');", id,
                   root, id, id, root, id);
    else
        put_format(&live->nodes,
                   "const r{}={}.querySelector('[data-k=\"r{}\"]'),z{}={}.querySelector('[data-k=\"z{}\"]');", id,
                   root, id, id, root, id);
    struct slice shared = web_tx_branch(context, id, initial);
    put_format(&live->values, "const b{}=", id);
    if (guard.length)
        put_format(&live->values, "{}?", guard);
    if (row->kind == REGION_KIND_MATCH) {
        struct builder bound = {};
        TRY(web_emit_expr(context, row->subject, &bound, error));
        scope->item_js = format("({})", built(&bound));
        put_format(&live->values, "{}!==null", scope->item_js);
    } else {
        TRY(web_emit_expr(context, row->subject, &live->values, error));
    }
    put(&live->values, guard.length ? TEXT(":null;") : TEXT(";"));
    put_format(&live->updates, "if(b{}!==null&&q{}!==b{}){{swap(r{},z{});q{}=b{};}}", id, id, id, id, id, id,
               id);
    struct builder *html = &context->page.markup;
    put_format(html, "<template data-k=\"r{}\"{}>", id, shared.length && initial ? TEXT(" data-exact-shown") : TEXT(""));
    live->root = shared.length && !initial ? shared : format("r{}.content", id);
    live->guard = condition(id, !initial);
    uint32_t preloads = context->page.preloads.count;
    uint32_t hide = 1 - show;
    if (hide < row->arms.len) {
        context->page.hidden++;
        bool ok = name.length && (!own || web_shell_views(context)) && !hide
                      ? web_deferred_view(context, id, row->arms.start, name, false, emit, data, error)
                      : web_development_view(context, row, hide, id, false, emit, data, error);
        context->page.hidden--;
        if (!ok)
            return false;
    }
    context->page.preloads.count = preloads;
    put(html, TEXT("</template>"));
    live->root = shared.length && initial ? shared : root;
    live->guard = condition(id, initial);
    size_t visible = html->length;
    if (initial && name.length && web_shell_views(context))
        TRY(web_deferred_view(context, id, row->arms.start, name, true, emit, data, error));
    else if (show < row->arms.len)
        TRY(web_development_view(context, row, show, id, true, emit, data, error));
    if (initial)
        web_region_visible(context, name, visible);
    live->root = root;
    put_format(html, "<template data-k=\"z{}\"></template>", id);
    if (web_leaves_copies(context))
        put_format(&live->values, "if(b{}!==null&&q{}!==b{}){{$exit.keep(r{},b{});"
                                  "$exit.remove(r{},q{},r{},z{});}}",
                   id, id, id, id, id, id, id, id, id);
    live->guard = guard;
    return true;
}

// A factory owns the listeners of a single keyed row. During a prospective turn its
// captures are temporary. Commit them only when all sibling expressions have succeeded.
static void factory(struct web_actions *parent, const struct web_actions *row, uint32_t id,
                    struct web_window window, bool hints, bool options, bool row_keys) {
    struct builder *out = &parent->nodes;
    put_format(out, "const list{}={}(", id, window.active ? TEXT("windowKeyed") : TEXT("keyed"));
    if (window.active)
        web_window_options(out, window);
    if (options)
        put_format(out, "...$optionMarks({},{}),", parent->root, id);
    else
        put_format(out, "{}.querySelector('template[data-k=\"t{}\"]'),"
                        "{}.querySelector('[data-k=\"e{}\"]'),", parent->root, id, parent->root, id);
    put_format(out, "{}=>{{let x{},i{};",
               row_keys && !window.active ? format("(root,$rowKeyx{})", id) : TEXT("root"), id, id);
    if (hints)
        put(out, TEXT("$hintRow(root);"));
    put(out, built(&row->nodes));
    put(out, built(&row->bodies));
    put(out, built(&row->listeners));
    put_format(out, "return(s,x,i)=>{{const px=x{},pi=i{};x{}=x;i{}=i;try{{", id, id, id, id);
    put(out, built(&row->values));
    put_format(out, "return()=>{{x{}=x;i{}=i;", id, id);
    put(out, built(&row->updates));
    put_format(out, "}}}}finally{{x{}=px;i{}=pi}}}}}});", id, id);
    parent->rows = row->rows;
    parent->baked_rows |= row->baked_rows;
    parent->text_patch |= row->text_patch;
    parent->child_handlers |= row->child_handlers || row->listeners.length != 0;
    parent->swaps |= row->swaps;
    EACH (ty, row->checks)
        u32_set_add(&parent->checks, *ty);
    parent->press_keys |= row->press_keys;
    parent->hover |= row->hover;
    parent->hover_box |= row->hover_box;
    parent->gestures |= row->gestures;
    parent->router_writes |= row->router_writes;
    EACH (slot, row->slots)
        u32_set_add(&parent->slots, *slot);
}

bool web_live_rows(struct web_projection *context, struct web_scope *scope, uint32_t initial_count,
                   bool (*emit)(void *data, uint32_t arm, struct slice *error), void *data,
                   bool (*initial)(void *data, struct slice *error), struct slice *error) {
    struct web_actions *live = context->actions;
    const struct regions_row *region = plan_region(context->plan, scope->region.value);
    uint32_t id = live->rows++;
    scope->item_js = format("x{}", id);
    scope->index_js = format("i{}", id);
    web_action_depends(context, region->subject, true);
    web_action_depends(context, region->key, true);
    const struct web_scope *tab = web_data_tab(context, scope);
    const struct web_scope *visit = web_outlet_visit(context, scope);
    if (tab && tab->item_js.length) {
        put_format(&live->nodes, "let entered{}=false;", id);
        put_format(&live->values, "const open{}=entered{}||{}[0]===s[{}][0];",
                   id, id, tab->item_js, context->plan->router.value);
        put_format(&live->updates, "entered{}=open{};", id, id);
    }
    put_format(&live->values, "const row{}=", id);
    if (live->guard.length)
        put_format(&live->values, "{}?", live->guard);
    put_format(&live->values, "list{}(s,", id);
    struct web_window window = web_window_region(context->plan, region);
    live->baked_rows |= window.active && initial_count > 0;
    if (tab && tab->item_js.length)
        put_format(&live->values, "open{}?", id);
    if (visit && visit->item_js.length)
        put_format(&live->values, "[{}]", visit->item_js);
    else if (window.page.length)
        put(&live->values, window.page);
    else
        TRY(web_emit_expr(context, region->subject, &live->values, error));
    if (tab && tab->item_js.length)
        put(&live->values, TEXT(":[]"));
    put_format(&live->values, ",({},{})=>", scope->item_js, scope->index_js);
    context->scope = scope;
    bool ok = web_emit_expr(context, region->key, &live->values, error);
    if (ok && window.fragments)
        ok = web_window_fragments(context, window, &live->values, web_action_depends, error);
    context->scope = scope->caller;
    if (!ok)
        return false;
    if (window.keep || window.estimate || window.foot) {
        put(&live->values, window.fragments ? TEXT(",{") : TEXT(",null,{"));
        if (window.foot) {
            put_format(&live->values, "foot:({},{})=>{{const m=", scope->item_js, scope->index_js);
            context->scope = scope;
            web_action_depends(context, window.foot->expr, true);
            ok = web_emit_expr(context, window.foot->expr, &live->values, error);
            context->scope = scope->caller;
            if (!ok)
                return false;
            put(&live->values, TEXT(";return m==='-exact-grouped-section-bottom-footer'||parseFloat(m)<"));
            put_f64(&live->values, window.section_bare);
            put(&live->values, TEXT("},"));
        }
        if (window.keep) {
            web_action_depends(context, window.keep->expr, true);
            put(&live->values, TEXT("windowKeep:"));
            TRY(web_emit_expr(context, window.keep->expr, &live->values, error));
            put_byte(&live->values, ',');
        }
        if (window.estimate) {
            web_action_depends(context, window.estimate->expr, true);
            put(&live->values, TEXT("windowPitch:Math.max(1,("));
            TRY(web_emit_expr(context, window.estimate->expr, &live->values, error));
            put(&live->values, TEXT(")||32)"));
        }
        put_byte(&live->values, '}');
    }
    put(&live->values, live->guard.length ? TEXT("):null;") : TEXT(");"));
    put_format(&live->updates, "row{}?.();", id);
    struct web_actions *row = allocate(sizeof *row);
    row->writable = live->writable;
    row->hydration = live->hydration;
    row->root = TEXT("root");
    row->template = true;
    web_instances_child(&row->timers, &live->timers, &row->nodes);
    row->rows = live->rows;
    struct builder *html = &context->page.markup;
    bool options = context->selection.menu != nullptr;
    put_format(html, "<template data-k=\"t{}\">", id);
    // A parser that drops template tags inside a select still keeps options.
    if (options)
        put_format(html, "<option hidden disabled data-k=\"ot{}\"></option>", id);
    uint32_t preloads = context->page.preloads.count;
    context->actions = row;
    context->page.hidden++;
    ok = emit(data, region->arms.start, error);
    context->page.hidden--;
    context->actions = live;
    if (!ok)
        return false;
    context->page.preloads.count = preloads;
    if (options)
        put_format(html, "<option hidden disabled data-k=\"ox{}\"></option>", id);
    put(html, TEXT("</template>"));
    context->page.option_rows |= options;
    factory(live, row, id, window, context->page.hint_rows, options, context->page.row_keys);
    scope->item_js = (struct slice){};
    scope->index_js = (struct slice){};
    context->actions = nullptr;
    ok = web_inactive_tab(context, scope) || initial(data, error);
    context->actions = live;
    put_format(html, "<template data-k=\"e{}\">", id);
    if (options)
        put_format(html, "<option hidden disabled data-k=\"oe{}\"></option>", id);
    put(html, TEXT("</template>"));
    return ok;
}

// The occurrence number disambiguates equal keys as in core_regions_keys_numbered.
// Keep a whole row together, including empty rows and rows with several root nodes.
static void keyed_rows(struct builder *out, bool seek, bool reorder, bool exits, bool retire, bool row_keys) {
    put(out,
        TEXT("function keyed(t,z,build){let rows=new Map(),start=t;"
             "function span(r){const range=document.createRange();range.setStartBefore(r.a);"
             "range.setEndAfter(r.b);return range}"
             "return(s,items,key)=>{const next=new Map(),counts=new Map();"
             "const updates=items.map((x,i)=>{const k=key(x,i);"
             "if(typeof k!=='string'&&typeof k!=='boolean'&&!Number.isFinite(k))throw Error('invalid key');"
             "const count=counts.get(k)||0;counts.set(k,count+1);"
             "const id=JSON.stringify([k,count]);let r=rows.get(id);"
             "if(!r){const "
             "root=t.content.cloneNode(true),a=document.createComment(''),b=document.createComment('');"));
    if (seek)
        put(out, TEXT("for(const child of root.children)if(child.tagName!=='TEMPLATE')"
                      "child.dataset.exactRowKey='n'+t.dataset.k.slice(1)+':'+JSON.stringify(k)+':'+count;"));
    if (reorder)
        put(out,
            TEXT("if(start.parentElement?.hasAttribute('data-exact-reorder'))"
                 "for(const child of root.children)if(child.tagName!=='TEMPLATE')child.dataset.rowKey=k;"));
    put(out, TEXT("root.prepend(a);root.append(b);r={a,b,plan:build(root"));
    if (row_keys)
        put(out, TEXT(",JSON.stringify(k)+':'+count"));
    put(out, TEXT(")}}next.set(id,r);return r.plan(s,x,i)});"));
    if (exits)
        put(out, TEXT("for(const k of next.keys())$exit.keep(t,k);"
                      "for(const [k,r]of rows)if(!next.has(k))$exit.remove(t,k,r.a,r.b);"));
    // Leave only the mounted rows among the parent's elements.
    put(out, TEXT("return()=>{if(z){const range=document.createRange();range.setStartAfter(t);"
                  "range.setEndBefore(z);range.deleteContents();z.remove();z=null;"
                  "start=document.createComment('');t.replaceWith(start)}"
                  "for(const [k,r]of rows)if(!next.has(k))"));
    put(out, retire ? TEXT("$retireTree(span(r).extractContents());") : TEXT("span(r).deleteContents();"));
    // Extracting the row in focus would blur its control. Move its siblings around it.
    put(out, TEXT("let before=start;const focus=start.getRootNode().activeElement;"
                  "for(const r of next.values()){if(before.nextSibling!==r.a){const range=span(r);"
                  "if(!focus||focus.contains(start)||!range.intersectsNode(focus))"
                  "before.after(range.extractContents())}before=r.b}"
                  "rows=next;for(const apply of updates)apply()}}}"));
}

bool web_actions_finish(struct web_projection *context, struct slice *error) {
    bool embed = context->recording && context->recording->embed;
    struct web_actions *live = context->actions;
    struct slice joined = {};
    if (live && web_launched(context)) {
        bool adjacent = context->early->constant && !web_startup(context) && !context->regions
                        && !context->client_shell && !embed && !web_editor_enabled(context->plan)
                        && !context->page.decorations && !context->page.live_readers.count;
        if (!adjacent || !slice_strip_suffix(context->early->script, TEXT("</script>"), &joined))
            put(&context->page.markup, context->early->script);
    }
    if (web_reload_document(context)) {
        static const char reload[] = {
#embed "../../../web/src/back-reload.js"
        };
        put_format(&context->page.markup, "<script>{}</script>", ((struct slice){reload, sizeof reload}));
    }
    web_press_haptic_setup(&context->page);
    TRY(web_shortcut_setup(context, live && live->press_keys, error));
    if (!embed)
        TRY(web_tab_install(context, &context->page.markup, error));
    if (live)
        TRY(web_timers_finish(&live->timers, error));
    if (!live
        || (!live->tools.count && !web_development(context) && !live->listeners.length && !live->child_handlers
            && !live->route_dynamic && !context->window_mode
            && !live->timers.active && !live->resources.script.length
            && !(live->languages && web_language_read(context, live->slots))
            && !context->worlds && !context->page.draws && !web_list_windows(context->plan)
            && !web_modules_enabled(context) && !live->hydration.count
            && !web_editor_enabled(context->plan) && !web_media_active(context) && !live->gestures
            && !context->page.scroll.offsets && !context->page.scroll.context_popover))
        return true;
    struct builder script = {};
    put(&script, TEXT("(()=>{'use strict';let state=[];"));
    if (context->page.login_rows)
        put(&script, TEXT("let $loginRow=0;"));
    if (embed && context->page.login_count) {
        context->page.login_embed = true;
        web_login_guard(&script, true);
    }
    if (context->plan->resources.count || context->plan->mutations.count)
        put(&script, web_regions_data(context) ? TEXT("const $sessionRoot=document.body;")
                                               : TEXT("const $sessionRoot=document.currentScript.parentElement;"));
    web_attach_launch(context, &script);
    web_startup_begin(context, &script);
    if (context->page.kept.count && web_local_history(context))
        put(&script, TEXT("function visitRecord(){return routeNavApi.currentEntry.getState()}"
                          "const visitOpen=visitRecord();"));
    else if (context->page.kept.count)
        put(&script, TEXT("function visitRecord(){try{return globalThis.navigation?.currentEntry?.getState()"
                          "||history.state}catch{}}const visitOpen=visitRecord();"));
    web_shortcut_runtime(&context->page, &script);
    web_tooltip_runtime(&context->page, &script);
    web_select_runtime(&context->page, &script);
    web_modules_runtime(context, &script);
    if (live->router_writes || live->route_dynamic || context->early) {
        u32_set_add(&live->slots, context->plan->router.value);
        TRY(web_route_helpers(context, &script, error));
    }
    struct builder late = {};
    TRY(web_root_initializers(context, &late, error));
    struct builder session = {}, settle = {};
    TRY(web_development_session(context, &session, &settle, error));
    web_closure_script(context);
    struct builder persistence = {};
    TRY(web_persistence_runtime(context, live->slots, &live->checks, &persistence, error));
    put(&script, built(&persistence));
    EACH (id, live->slots) {
        const struct slots_row *slot = plan_slot(context->plan, *id);
        if (slot->owner.some)
            continue;
        if (slot->late || u32_set_has(live->hydration, *id))
            continue;
        struct plan_value value;
        if (context->plan->router.some && context->plan->router.value == *id)
            value = context->launch.second;
        else
            TRY(web_evaluate(context, slot->init, &value, error));
        bool router = live->route_dynamic && *id == context->plan->router.value;
        bool mounted = router && web_embedded_routes(context);
        if (mounted)
            put(&script, TEXT("try{"));
        put_format(&script, "state[{}]=", *id);
        if (router)
            TRY(web_dynamic_router(context, &script, error));
        else
            TRY(web_emit_value(value, &script, error));
        put_byte(&script, ';');
        if (mounted) {
            put(&script, TEXT("}catch(refusal){r.textContent=JSON.stringify(refusal);"
                              "return {destroy,navigate(){},url:"));
            put(&script, web_local_history(context) ? TEXT("routeEmbedAddress()")
                                                    : TEXT("location.pathname+location.search"));
            put(&script, TEXT("}}"));
        }
    }
    TRY(web_route_guards(context, &script, error));
    web_route_window_runtime(context, &script);
    TRY(web_route_modal_runtime(context, &script, error));
    TRY(web_split_runtime(context, &script, error));
    TRY(web_emit_helpers(context, &script, error));
    TRY(web_reader_runtime(context, &script, error));
    TRY(web_mode_helpers(context, &script, error));
    web_dialog_runtime(context, &script);
    if (context->page.disclosure) {
        static const char disclosure[] = {
#embed "../../../web/src/disclosure.js"
        };
        put_format(&script, "({})({});", ((struct slice){disclosure, sizeof disclosure}),
                   embed ? TEXT("r,routeEmbedAc.signal") : TEXT("document"));
    }
    TRY(web_gesture_runtime(context, live->gestures, &script, error));
    TRY(web_field_runtime(context, &script, error));
    web_decoration_runtime(&context->page, &script);
    bool source_branches = live->swaps && !web_leaves_copies(context);
    TRY(web_event_helpers(context, &source_branches, &script, error));
    bool fields = (live->swaps || live->rows) && web_field_readers(&context->page);
    bool retire = web_observer_runtime(context->plan, web_dom_retire(context->plan), live->swaps, fields, &script);
    TRY(web_clipboard_runtime(context, &script, error));
    web_page_events(context->plan, &script);
    TRY(web_scroll_runtime(context, &script, error));
    TRY(web_commands_runtime(context, &script, error));
    TRY(web_media_runtime(context, &script, error));
    bool exits = web_leaves_copies(context);
    TRY(web_window_runtime(context, live->baked_rows, exits, retire, &script, error));
    TRY(web_exit_runtime(context, &script, error));
    TRY(web_layout_script(context, &script, error));
    TRY(web_outbound_runtime(context, &script, error));
    TRY(web_check_types(context->plan, live->checks, &script, error));
    if (live->rows)
        keyed_rows(&script, web_scroll_seeks(context) || context->route_history,
                   (live->gestures & WEB_REORDER) != 0, exits, retire,
                   context->page.row_keys);
    if (live->swaps)
        web_branch_swap(retire, source_branches, context->page.scroll.offsets, &script);
    // A modal must be its presenter's next element for the adjacent-sibling selector.
    if (live->swaps && live->rows && adjacent_panes(context)) {
        put(&script, TEXT("function $anchor(root,key){const t=root.querySelector('[data-k=\"'+key+'\"]');"
                          "if(t.parentElement)return t;const mark=document.createComment('');"));
        // Deferred routes and guarded development views fill the template
        // through its anchor after the row mounts.
        if (context->page.deferred_views || (web_development(context) && context->plan->route_guards.count))
            put(&script, TEXT("Object.defineProperty(mark,'innerHTML',{set:v=>{t.innerHTML=v}});"));
        put(&script, TEXT("mark.content=t.content;t.replaceWith(mark);return mark}"));
    }
    if (live->hover) {
        static const char hover[] = {
#embed "../../../web/src/hover.js"
        };
        put(&script, TEXT("const $hover=(r=>{"));
        put(&script, (struct slice){hover, sizeof hover});
        put(&script,
            TEXT("return{listen(n,deliver){const sample=e=>queueHover(n,deliver,e);"
                 "n.addEventListener('pointerenter',sample);n.addEventListener('pointerleave',sample)},"
                 "release(){for(const n of hover.active.keys())if(!n.isConnected)retireHover(n);"
                 "releaseHover()}}})("));
        put(&script, embed ? TEXT("r);") : TEXT("document);"));
    }
    if (live->hover_box) {
        static const char box[] = {
#embed "../../../web/src/hover-box.js"
        };
        put(&script, (struct slice){box, sizeof box});
    }
    if (live->press_keys)
        web_press_install(&script, embed);
    web_view_runtime(context, &script);
    web_drawing_runtime(context, &script);
    web_turn(context, &live->timers, live->resources.transactional, persistence.length != 0, &script);
    // Repeated component text has one string per parent. Keep its Text node
    // across updates without retaining a row graph for every instance.
    if (live->text_patch)
        put(&script, TEXT("const $text=function patch(parent,rows){const t=parent.firstChild;"
                          "if(!t)parent.append(rows);else if(t.data!==rows)t.data=rows};"));
    put(&script, built(&live->nodes));
    put(&script, built(&live->bodies));
    put(&script, built(&live->timers.script));
    put(&script, built(&live->resources.script));
    if (context->worlds)
        TRY(web_world_runtime(context, &script, error));
    put(&script, built(&live->mutation_helpers));
    put(&script, built(&session));
    TRY(web_head_helper(context, &script, error));
    web_symbol_runtime(context, &script);
    put(&script, context->page.draws ? TEXT("function paint(s){return $draw.run(()=>paintView(s))}function paintView(s){")
                                     : TEXT("function paint(s){"));
    bool blur = web_route_blur(context);
    if (blur)
        put(&script, TEXT("if(routeBlur.field){state=s;return}"));
    if (context->plan->route_results.count)
        put(&script, TEXT("const move=routeResultMove(s);"));
    if (context->plan->route_guards.count)
        put(&script, TEXT("const admission=guardRoutes(s);s=admission.check(s);"));
    if (blur)
        put(&script, TEXT("routeFocus(s);"));
    if (context->plan->route_results.count)
        put(&script, TEXT("if(move||routeReceivers.length)routeResults(s,move);"));
    put(&script, built(&live->timers.begin));
    put(&script, built(&live->resources.prepare));
    if (exits)
        put(&script, web_slide_enabled(context) ? TEXT("$exit.begin(s);") : TEXT("$exit.begin();"));
    put(&script, built(&live->values));
    put(&script, built(&live->timers.prepare));
    put(&script, built(&settle));
    web_ground_hold(context, &script);
    put(&script, TEXT("state=s;"));
    if (web_test_hooks(context))
        put(&script, TEXT("$held=$settled;"));
    if (context->page.scroll.offsets)
        put(&script, TEXT("const previous=$offsets;$offsets=new Map;try{"));
    if (exits)
        put(&script, TEXT("$exit.apply(()=>{"));
    put(&script, built(&live->updates));
    web_split_refresh_hosts(context, &script);
    web_ground_release(context, &script);
    web_split_commit(context, &script);
    web_route_modal_commit(context, &script);
    if (exits)
        put(&script, TEXT("});"));
    if (context->page.scroll.offsets)
        put(&script, TEXT("for(const [n,a]of $offsets)scrollOffsets(n,a)}finally{$offsets=previous}"));
    if (web_media_active(context))
        put(&script, TEXT("$player.sweep();"));
    if (context->worlds)
        put(&script, TEXT("$world.sweep();"));
    web_grouped_refresh(context, &script);
    web_head_refresh(context, &script);
    if (live->hover && (live->rows || live->swaps))
        put(&script, TEXT("$hover.release();"));
    put(&script, built(&live->timers.release));
    web_mutation_release(context->plan, &script);
    put(&script, built(&live->resources.release));
    if (context->plan->route_guards.count)
        put(&script, TEXT("admission.commit();"));
    if (context->route_history)
        put(&script, TEXT("$routeFocus.after();"));
    if (web_development(context))
        put(&script, TEXT("hostAdvance();"));
    put_byte(&script, '}');
    put(&script, built(&late));
    put(&script, built(&live->timers.initial));
    TRY(web_account_runtime(context, &script, error));
    put(&script, built(&live->listeners));
    if (web_sent_answers(context))
        put(&script, TEXT("readAnswers();"));
    if (web_development(context))
        put(&script, TEXT("function hostStart(){hostStarted=true;"));
    if ((web_development(context) && !live->resources.start.length) || live->route_dynamic || live->rows
        || context->plan->visit_inputs.count || context->page.kept.count
        || context->window_mode
        || live->timers.active || context->page.scroll.offsets || live->timers.conditional || late.length
        || web_modules_enabled(context) || web_media_active(context) || web_editor_enabled(context->plan)
        || context->page.decorations
        || ((context->worlds || context->page.draws)
            && (!context->plan->resources.count || web_pointer_only(context))))
        web_initial_paint(context, &live->resources.start, &script);
    if (context->route_history && context->browser_location && !web_route_writes(context->plan)
        && !web_embedded_routes(context) && !web_development(context))
        put(&script, TEXT("addEventListener('hashchange',()=>{const top=routeLeaf(state[routerSlot]);"
                          "if(top[2]!==location.pathname+location.search)return;"
                          "top[5]=location.hash.slice(1);paint(state)});"));
    if (web_development(context)) {
        put(&script, built(&live->resources.start));
        put(&script, TEXT("}if(hostStarted)hostStart();"));
    }
    web_preview_replay(&context->page, &script);
    web_field_activate(&context->page, &script);
    size_t before_drain = script.length;
    web_media_started(context, &script);
    if (live->languages || context->page.commands.locale)
        web_emit_languages(context, live->slots, &script);
    if (!web_development(context))
        put(&script, built(&live->resources.start));
    if (context->page.kept.count)
        put(&script, TEXT("saveVisits();"));
    if ((context->regions || web_revisit(context)) && context->route_history && !embed)
        put(&script, TEXT("routeResume();"));
    web_pointer_reveal(context, &script);
    if (context->worlds)
        put(&script, TEXT("$world.start();"));
    TRY(web_tool_runtime(context, &script, error));
    web_startup_end(context, &script);
    put(&script, TEXT("})();"));
    struct slice js = built(&script);
    bool linked = false;
    TRY(web_region_activation(context, js, &linked, error));
    if (linked)
        return true;
    if (embed) {
        context->page.activation = js;
        return true;
    }
    return web_inline_activation(context, js, joined, before_drain, error);
}
