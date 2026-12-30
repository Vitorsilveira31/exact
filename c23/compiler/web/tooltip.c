// web/src/tooltip.rs and contract/cli/src/manifest.rs
#include "tooltip.h"
#include "resources.h"
#include "shortcuts.h"

static bool pixels_or_ms(const struct json *value, uint16_t *out) {
    if (value->kind != JSON_UNSIGNED || value->whole > UINT16_MAX)
        return false;
    *out = (uint16_t)value->whole;
    return true;
}

bool web_tooltip_options(const struct json *manifest, struct web_tooltips *settings, struct slice *error) {
    *settings = (struct web_tooltips){.focus = 180, .hover = 380};
    const struct json *options = json_get(manifest, TEXT("web_tooltips"));
    if (!options)
        return true;
    if (options->kind != JSON_OBJECT) {
        *error = TEXT("Check the web_tooltips settings in app.json. Use an object.");
        return false;
    }
    EACH (member, options->object) {
        struct slice key = member->key;
        const struct json *value = &member->value;
        bool valid = false;
        if (slice_is(key, "dismiss_on_keydown"))
            valid = json_is_bool(value, &settings->dismiss_key);
        else if (slice_is(key, "placement")) {
            valid = value->kind == JSON_STRING && slice_in(value->string, "above", "below");
            settings->below = valid && slice_is(value->string, "below");
        } else if (slice_is(key, "viewport_inset"))
            valid = pixels_or_ms(value, &settings->inset);
        else if (slice_is(key, "show_shortcuts"))
            valid = json_is_bool(value, &settings->shortcuts);
        else if (slice_is(key, "focus_delay_ms"))
            valid = value->kind == JSON_NULL || pixels_or_ms(value, &settings->focus);
        else if (slice_is(key, "hover_delay_ms"))
            valid = value->kind == JSON_NULL || pixels_or_ms(value, &settings->hover);
        else if (slice_is(key, "pointer_center_max_width"))
            valid = pixels_or_ms(value, &settings->center);
        else if (slice_is(key, "follow_on_resize"))
            valid = json_is_bool(value, &settings->follow);
        else if (slice_is(key, "ignore_drags"))
            valid = json_is_bool(value, &settings->ignore_drags);
        else if (slice_is(key, "dismiss_on_background_move"))
            valid = json_is_bool(value, &settings->dismiss_background);
        if (!valid) {
            *error = format("Check the web_tooltips settings in app.json. Invalid setting {}.", key);
            return false;
        }
    }
    return true;
}

void web_tooltip_node(struct web_projection *context, uint32_t site, struct slice tag, struct slice role,
                      struct slice popover) {
    struct web_page *page = &context->page;
    const struct nodes_row *node = &context->plan->nodes.at[site];
    bool manual = slice_is(popover, "manual") && slice_is(role, "tooltip");
    page->tooltip |= manual;
    page->dialog_popover |= slice_is(tag, "dialog");
    EACH (binding, sites_node_bindings(context->plan, node)) {
        if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_DISPLAY)
            || bindings_row_is_style(*binding, GENERATED_STYLE_ID_LINE_CLAMP))
            page->popover_display = true;
        if ((manual || slice_is(popover, "hint"))
            && bindings_row_is_prop(*binding, GENERATED_PROP_ID_BACKGROUND_MATERIAL))
            page->hint_blur = true;
    }
}

// A repeated tooltip and its invokers must agree before activation, even if
// the button is visited before the target. Only a literal ID is row-local.
static const struct web_scope *row_scope(const struct web_projection *context, uint32_t site,
                                         const struct nodes_row *target) {
    const struct plan *plan = context->plan;
    struct u32_option arm = target->arm;
    while (arm.some) {
        uint32_t region = plan_arm(plan, arm.value)->region;
        if (region >= plan->regions.count)
            break;
        const struct regions_row *owner = plan_region(plan, region);
        if (owner->kind == REGION_KIND_EACH) {
            for (const struct web_scope *frame = context->scope; frame; frame = frame->caller)
                if (frame->region.some && frame->region.value == region)
                    return frame;
            return nullptr;
        }
        arm = owner->arm;
    }
    if (u32_option_equal(target->arm, plan->nodes.at[site].arm))
        for (const struct web_scope *frame = context->scope; frame; frame = frame->caller)
            if (frame->region.some && plan_region(plan, frame->region.value)->kind == REGION_KIND_EACH)
                return frame;
    return nullptr;
}

static struct slice row_name(struct web_projection *context, uint32_t site, struct slice id,
                             bool declaration) {
    const struct plan *plan = context->plan;
    const struct web_scope *frame = context->scope;
    while (frame && (!frame->region.some || plan_region(plan, frame->region.value)->kind != REGION_KIND_EACH))
        frame = frame->caller;
    if (!frame)
        return id;
    uint32_t end = declaration ? site + 1 : plan->nodes.count;
    for (uint32_t index = declaration ? site : 0; index < end; index++) {
        const struct nodes_row *target = &plan->nodes.at[index];
        struct slice_option name = sites_literal_text(plan, target, GENERATED_PROP_ID_ID);
        if (!name.some || !slice_equal(name.value, id))
            continue;
        struct slice_option popover = sites_literal_text(plan, target, GENERATED_PROP_ID_POPOVER);
        if (!popover.some
            || (!slice_is(popover.value, "hint")
                && !(slice_is(popover.value, "manual")
                     && slice_is(sites_literal_text(plan, target, GENERATED_PROP_ID_ACCESSIBILITY_ROLE).value,
                                 "tooltip"))))
            continue;
        const struct web_scope *scope = row_scope(context, site, target);
        if (!scope)
            continue;
        struct builder key = {};
        put_format(&key, "{}@{}", id, index);
        bool live = false;
        for (; scope; scope = scope->caller) {
            if (!scope->region.some || plan_region(plan, scope->region.value)->kind != REGION_KIND_EACH)
                continue;
            live |= scope->item_js.length != 0;
            put_format(&key, ":{}.{}", scope->region.value, scope->index);
        }
        if (live && declaration) {
            context->page.hint_rows = true;
            put(&context->page.markup, TEXT(" data-exact-row-hint"));
        }
        return built(&key);
    }
    return id;
}

struct slice web_tooltip_reference(struct web_projection *context, uint32_t site, enum generated_prop_id prop,
                                   struct slice value) {
    switch (prop) {
    case GENERATED_PROP_ID_ID:
    case GENERATED_PROP_ID_INTERESTFOR:
    case GENERATED_PROP_ID_POPOVERTARGET:
        return row_name(context, site, value, prop == GENERATED_PROP_ID_ID);
    case GENERATED_PROP_ID_ACCESSIBILITY_CONTROLS:
    case GENERATED_PROP_ID_ACCESSIBILITY_DESCRIBED_BY:
    case GENERATED_PROP_ID_ACCESSIBILITY_LABELLED_BY: {
        struct slice_list names = slice_split_whitespace(value);
        bool changed = false;
        EACH (name, names) {
            struct slice resolved = row_name(context, site, *name, false);
            changed |= !slice_equal(*name, resolved);
            *name = resolved;
        }
        return changed ? slice_join(names, TEXT(" ")) : value;
    }
    default:
        return value;
    }
}

// A keyed copy keeps its ID through reordering. Templates for alternative
// branches belong to the copy. Nested lists allocate IDs in their own factory.
void web_tooltip_runtime(const struct web_page *page, struct builder *out) {
    if (!page->hint_rows)
        return;
    put(out,
        TEXT("let $hintSerial=0;function $hintRow(root){const ids=new Map,roots=[root];"
             "for(const part of roots){for(const t of "
             "part.querySelectorAll('template[data-k^=r]'))roots.push(t.content);"
             "for(const n of part.querySelectorAll('[data-exact-row-hint]')){"
             "const "
             "id=n.id;n.id=id+'@'+(++$hintSerial);ids.set(id,n.id);n.removeAttribute('data-exact-row-hint')}}"
             "if(!ids.size)return;for(const part of roots)for(const attr of "
             "['aria-controls','aria-describedby',"
             "'aria-labelledby','data-exact-interestfor','popovertarget'])for(const n of "
             "part.querySelectorAll('['+attr+']')){"
             "const prior=n.getAttribute(attr),next=prior.replace(/\\S+/g,k=>ids.get(k)??k);"
             "if(next!==prior)n.setAttribute(attr,next)}}"));
}

bool web_tooltip_publish(struct web_projection *context, const struct web_tooltips *settings,
                         struct slice *error) {
    struct web_page *page = &context->page;
    struct builder *css = &page->look_css;
    if (page->popover_display)
        put_format(css, "[popover]:not({}:popover-open){{display:none!important}}",
                   page->dialog_popover ? TEXT("dialog[open],") : TEXT(""));
    bool interest = false;
    EACH (binding, context->plan->bindings)
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_INTERESTFOR)) {
            interest = true;
            break;
        }
    if (!interest && !page->tooltip)
        return true;
    struct slice tip = interest ? TEXT(":is([role=tooltip][popover=manual],[data-exact-hint])")
                                : TEXT("[role=tooltip][popover=manual]");
    put_format(css,
               "{}:popover-open{{position:fixed;inset:auto;margin:0;pointer-events:none;max-height:100vh;box-"
               "sizing:border-box}}"
               ":where({}:popover-open){{width:max-content;max-width:100vw;white-space:normal;overflow-wrap:"
               "anywhere}}",
               tip, tip);
    if (settings->shortcuts) {
        if (page->hint_blur) {
            struct slice sheet = built(css);
            *css = (struct builder){};
            put(css, slice_replace(
                         sheet, TEXT("[data-exact-material=progressive-blur]::after"),
                         TEXT("[data-exact-material=progressive-blur]:not([data-tooltip-shortcut])::after,"
                              "[data-exact-material=progressive-blur][data-tooltip-shortcut]::before")));
        }
        put(css, TEXT("[data-tooltip-shortcut]::after{content:attr(data-tooltip-shortcut);"
                      "margin-inline-start:.5em;white-space:nowrap}"));
    }
    static const char tooltip[] = {
#embed "../../../web/src/tooltip.js"
    };
    struct slice source = {tooltip, sizeof tooltip};
    TRY(web_alternative(&source, TEXT("interest"), interest, error));
    TRY(web_alternative(&source, TEXT("chord"), settings->shortcuts, error));
    TRY(web_alternative(&source, TEXT("drag"), settings->ignore_drags, error));
    TRY(web_alternative(&source, TEXT("background"), settings->dismiss_background, error));
    TRY(web_alternative(&source, TEXT("keydown"), settings->dismiss_key, error));
    TRY(web_alternative(&source, TEXT("below"), settings->below, error));
    TRY(web_alternative(&source, TEXT("follow"), settings->follow, error));
    TRY(web_alternative(&source, TEXT("center"), settings->center > 0, error));
    source = slice_replace(source, TEXT("/*apple*/false"), TEXT(WEB_SHORTCUT_APPLE));
    source = slice_replace(source, TEXT("/*focus*/180"), format("{}", settings->focus));
    source = slice_replace(source, TEXT("/*hover*/380"), format("{}", settings->hover));
    source = slice_replace(source, TEXT("/*centerWidth*/0"), format("{}", settings->center));
    source = slice_replace(source, TEXT("/*inset*/0"), format("{}", settings->inset));
    put_format(&page->markup, "<script>{}</script>", source);
    return true;
}
