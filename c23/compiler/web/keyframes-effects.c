// web/src/keyframes.rs
#include "keyframes.h"
#include "route-slide.h"
#include "publish.h"
#include "emit-expr.h"
#include "resources.h"
#include "list-window.h"
#include "../base/css.h"
#include "../core-regions/core-regions.h"

LIST(exit_groups, struct schedule_group);

static void check_arm(struct exit_groups *pending, struct u32_set *seen, uint32_t arm) {
    if (u32_set_add(seen, arm))
        PUSH(pending, {.kind = SCHEDULE_GROUP_ARM, .arm = arm});
}

// A copied branch can contain another component, including content in a caller's slot.
bool web_exit_copyable(const struct web_projection *context, uint32_t site, bool *fields, struct slice *error) {
    const struct plan *plan = context->plan;
    struct exit_groups pending = {};
    struct u32_set seen = {};
    PUSH(&pending, {.kind = SCHEDULE_GROUP_NODE, .node = site});
    while (pending.count) {
        struct schedule_group group = pending.at[--pending.count];
        if (group.kind == SCHEDULE_GROUP_NODE) {
            const struct nodes_row *node = &plan->nodes.at[group.node];
            switch (node->node_type) {
            case GENERATED_NODE_TYPE_VIDEO:
            case GENERATED_NODE_TYPE_CANVAS:
            case GENERATED_NODE_TYPE_WEB_VIEW:
            case GENERATED_NODE_TYPE_NATIVE_VIEW:
                *error = TEXT("Move media, canvas, iframe or custom views outside the departing element");
                return false;
            default:
                break;
            }
            *fields |= node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT
                       || generated_node_type_scrolls_by_default(node->node_type);
            EACH (binding, sites_node_bindings(plan, node))
                *fields |= bindings_row_is_style(*binding, GENERATED_STYLE_ID_OVERFLOW_X)
                           || bindings_row_is_style(*binding, GENERATED_STYLE_ID_OVERFLOW_Y);
        }
        EACH (packed, topology_children(context->tree, group)) {
            struct schedule_site child = packed_site_unpack(*packed);
            switch (child.kind) {
            case SCHEDULE_SITE_NODE:
                PUSH(&pending, {.kind = SCHEDULE_GROUP_NODE, .node = child.node});
                break;
            case SCHEDULE_SITE_BRANCH: {
                const struct regions_row *region = plan_region(plan, child.branch);
                for (uint32_t i = 0; i < region->arms.len; i++)
                    check_arm(&pending, &seen, region->arms.start + i);
                break;
            }
            case SCHEDULE_SITE_USE: {
                const struct component_use_frames_row *frame = plan_use_frame(plan, child.use);
                if (frame && frame->slot_arm.some)
                    check_arm(&pending, &seen, frame->slot_arm.value);
                uint32_t def = plan_component_use(plan, child.use)->def;
                check_arm(&pending, &seen, plan_component_def(plan, def)->arm);
                break;
            }
            case SCHEDULE_SITE_SLOT: {
                uint32_t def = plan->component_slots.at[child.slot].def;
                if (!u32_set_has(seen, plan_component_def(plan, def)->arm))
                    EACH (frame, plan->component_use_frames)
                        if (frame->slot_arm.some && plan_component_use(plan, frame->use_id)->def == def)
                            check_arm(&pending, &seen, frame->slot_arm.value);
                break;
            }
            }
        }
    }
    return true;
}

static struct slice animation_key(struct slice name) {
    if (slice_starts(name, TEXT("--")))
        return name;
    struct builder result = {};
    bool upper = false;
    for (uint32_t i = 0; i < name.length; i++) {
        char ch = name.at[i];
        if (ch != '-')
            put_byte(&result, upper && ch >= 'a' && ch <= 'z' ? ch - 'a' + 'A' : ch);
        upper = ch == '-';
    }
    return built(&result);
}

static bool quoted(struct builder *out, struct slice text, struct slice *error) {
    return web_emit_value(plan_value_str(text), out, error);
}

// Read the motion engine's canonical declarations. CSS tokens preserve separators
// inside a quoted font axis or a transform function.
static bool frame_properties(struct animation_keyframe *frame, struct slice_set *seen,
                             struct builder *initial, struct builder *out, struct slice *error) {
    struct keyframes single = {.value = {.at = frame, .count = 1}};
    struct slice text = keyframes_css(&single), unused, declarations;
    if (!slice_split_once(text, TEXT("{"), &unused, &declarations) || !declarations.length) {
        *error = TEXT("Missing CSS declarations in exit keyframe");
        return false;
    }
    struct css_parser parser = css_parser_new(slice_to(declarations, declarations.length - 1));
    struct css_token token;
    struct css_error problem;
    while (!css_is_exhausted(&parser)) {
        struct slice name;
        if (!css_expect_ident(&parser, &name, &problem)
            || !css_next(&parser, &token, &problem) || token.kind != CSS_COLON) {
            *error = TEXT("Expected a keyframe property");
            return false;
        }
        size_t start = css_position(&parser);
        while (css_next(&parser, &token, &problem) && token.kind != CSS_SEMICOLON) {}
        if (token.kind != CSS_SEMICOLON) {
            *error = TEXT("Expected a complete keyframe declaration");
            return false;
        }
        if (slice_is(name, "animation-timing-function"))
            continue;
        struct slice value = css_slice(&parser, start, css_position(&parser) - 1);
        struct slice key = animation_key(name);
        if (seen && slice_set_add(seen, name) && frame->offset > 0) {
            put_byte(initial, ',');
            TRY(quoted(initial, key, error));
            put(initial, TEXT(":css.getPropertyValue("));
            TRY(quoted(initial, name, error));
            put_byte(initial, ')');
        }
        put_byte(out, ',');
        TRY(quoted(out, key, error));
        put_byte(out, ':');
        TRY(quoted(out, value, error));
    }
    return true;
}

bool web_keyframe_effect(const struct plan *plan, const struct animations *list, struct slice *effect,
                         struct slice *error) {
    struct animations_option resolved = motion_named_animations(plan, animations_css(list));
    if (!resolved.some) {
        *error = TEXT("Resolve every exit animation to a named keyframes rule");
        return false;
    }
    struct builder effects = {};
    bool reads = false;
    EACH (a, resolved.value.value) {
        struct animation_keyframe_list stops = a->keyframes.value;
        bool only_to = stops.count == 1 && stops.at[0].offset == 1;
        bool needs_start = !only_to && a->easing.kind != EASING_LINEAR;
        struct slice_set seen = {};
        struct builder initial = {}, frames = {};
        EACH (frame, stops) {
            if (frames.length)
                put_byte(&frames, ',');
            put_format(&frames, "{{offset:{}", frame->offset);
            if (frame->offset < 1) {
                put(&frames, TEXT(",easing:"));
                TRY(quoted(&frames, parse_easing_css(frame->easing.some ? &frame->easing.value : &a->easing), error));
            }
            TRY(frame_properties(frame, needs_start ? &seen : nullptr, &initial, &frames, error));
            put_byte(&frames, '}');
        }
        if (effects.length)
            put_byte(&effects, ',');
        put(&effects, TEXT("[["));
        if (initial.length) {
            reads = true;
            put(&effects, TEXT("{offset:0,easing:"));
            TRY(quoted(&effects, parse_easing_css(&a->easing), error));
            put(&effects, built(&initial));
            put(&effects, TEXT("},"));
        }
        put(&effects, built(&frames));
        put_format(&effects, "],{{duration:{},delay:{},iterations:{},direction:'{}',fill:'{}'",
                   a->duration * 1000, a->delay * 1000, a->iterations, animation_direction_name(a->direction),
                   fill_mode_name(a->fill));
        if (only_to) {
            put(&effects, TEXT(",easing:"));
            TRY(quoted(&effects, parse_easing_css(&a->easing), error));
        }
        put(&effects, TEXT("}]"));
    }
    *effect = format("{}[{}]", reads ? TEXT("css=>") : TEXT(""), built(&effects));
    return true;
}

// The C publisher identifies an arm by its template pair and a keyed row by its
// comment pair. The browser-side copy, placement and animation use the shared runtime.
bool web_exit_script(const struct web_projection *context, struct slice_list effects, bool fields,
                     struct builder *out, struct slice *error) {
    static const char source[] = {
#embed "../../../web/src/exit.js"
    };
    struct slice script = {source, sizeof source}, header, tail, unused, helpers;
    if (!slice_split_once(script, TEXT("function patch("), &header, &tail)
        || !slice_split_once(tail, TEXT("function captureExit("), &unused, &helpers)) {
        *error = TEXT("Missing exit capture helper");
        return false;
    }
    TRY(web_alternative(&helpers, TEXT("ends"), context->page.commands.motion_result, error));
    TRY(web_alternative(&helpers, TEXT("fields"), fields, error));
    TRY(web_alternative(&helpers, TEXT("modes"), context->plan->axes.count != 0, error));
    TRY(web_alternative(&helpers, TEXT("windows"), web_list_windows(context->plan), error));
    TRY(web_alternative(&helpers, TEXT("embed"), context->recording && context->recording->embed, error));
    put(out, TEXT("const $exit=(()=>{const r=document.body,effects=["));
    put(out, slice_join(effects, TEXT(",")));
    put(out, TEXT("];"));
    put(out, header);
    put(out, TEXT("function captureExit("));
    put(out, helpers);
    bool slide = web_slide_enabled(context);
    put(out, TEXT("\nlet removed=[],kept=[];"));
    if (slide)
        put(out, TEXT("let changed;function begin(next){removed=[];kept=[];"
                      "changed=routeLeaf(state[routerSlot])[0]!==routeLeaf(next[routerSlot])[0];"
                      "if(changed)clearExits()}"));
    else
        put(out, TEXT("function begin(){removed=[];kept=[]}"));
    put(out, TEXT("function keep(region,key){kept.push([region,key])}"
                  "function remove(region,key,a,b,owner=a.parentElement){"));
    if (slide)
        put(out, TEXT("if(changed)return;"));
    put(out, TEXT("if(exitMotion.matches||!owner?.isConnected)return;"
                  "const lost={owner,region,key};"
                  "function visit(n){if(n.nodeType!==1)return;"
                  "const effect=effects[n.dataset.exactLeave];"
                  "if(effect)captureExit(n,effect,lost,removed);"
                  "else for(const child of n.children)visit(child)}"
                  "for(let n=a.nextSibling;n&&n!==b;n=n.nextSibling)visit(n)}"
                  "function apply(write){"
                  "for(const entry of exitCopies){if(!entry.layer.isConnected||"
                  "kept.some(([region,key])=>entry.region===region&&entry.key===key))retireExit(entry);"
                  "else{entry.at=exitPoint(entry.mark=entry.layer);entry.layer.remove()}}"
                  "const leaving=removed;try{write();for(const e of leaving)exitCopies.add(e)}"
                  "finally{placeExits()}for(const e of leaving)if(exitCopies.has(e))playExit(e)}"
                  "function slot(node,key,box){remove(node,key,{nextSibling:box.firstChild},null,node)}"
                  "return{begin,keep,remove,slot,apply}})();"));
    return true;
}
