// web/src/tab_keys.rs
#include "tab-keys.h"
#include "actions.h"
#include "action-body.h"
#include "choices.h"
#include "resources.h"
#include "inert.h"
#include "publish.h"
#include "../markdown/markdown.h"

void web_press_keys(struct web_projection *context) {
    if (context->actions)
        context->actions->press_keys = true;
}

void web_press_install(struct builder *out, bool embed) {
    static const char keys[] = {
#embed "../../../web/src/press-keys.js"
    };
    put(out, (struct slice){keys, sizeof keys});
    put(out, embed ? TEXT("(r,routeEmbedAc.signal);") : TEXT("(document);"));
}

struct web_tab_keys {
    struct u32_set authored, supplied, guarded;
    bool tabs, panels, roving, menus, menu, ends, replace, widgets, grid;
};

struct tab_group {
    struct slice role;
    bool authored, automatic, keyed, panel, roving, replace, supplied, indexed;
    uint32_t members;
};

static bool has(const struct plan *plan, const struct nodes_row *node, enum generated_prop_id prop) {
    EACH (binding, sites_node_bindings(plan, node))
        if (bindings_row_is_prop(*binding, prop))
            return true;
    return false;
}

static bool handles(const struct plan *plan, const struct nodes_row *node) {
    for (uint32_t i = 0; i < node->handlers.len; i++)
        if (web_keyboard_event(plan_handler(plan, node->handlers.start + i)->event))
            return true;
    return false;
}

static bool has_role(const struct plan *plan, const struct nodes_row *node, struct slice role, const char *name) {
    if (role.length)
        return slice_is(role, name);
    EACH (binding, sites_node_bindings(plan, node)) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_ACCESSIBILITY_ROLE))
            continue;
        struct plan_value_list names = {};
        if (web_finite_choices(plan, binding->expr, &names))
            EACH (value, names)
                if (value->kind == PLAN_VALUE_STR && slice_is(value->str, name))
                    return true;
    }
    return false;
}

static bool group_boundary(void *data, uint32_t id, uint32_t, bool) {
    const struct tab_group *groups = data;
    return groups[id].role.length != 0;
}

static bool focusable(const struct plan *plan, const struct nodes_row *node) {
    switch (node->node_type) {
    case GENERATED_NODE_TYPE_PRESSABLE:
    case GENERATED_NODE_TYPE_TEXT_INPUT:
    case GENERATED_NODE_TYPE_CONTROL:
    case GENERATED_NODE_TYPE_VIDEO:
    case GENERATED_NODE_TYPE_WEB_VIEW:
    case GENERATED_NODE_TYPE_NATIVE_VIEW:
    case GENERATED_NODE_TYPE_CANVAS:
        return true;
    }
    if (has(plan, node, GENERATED_PROP_ID_TAB_INDEX) || has(plan, node, GENERATED_PROP_ID_HREF)
        || has(plan, node, GENERATED_PROP_ID_REORDER_FOR))
        return true;
    struct slice role = sites_literal_text(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE).value;
    if (slice_in(role, "dialog", "alertdialog")
        || slice_is(sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG).value, "dialog"))
        return true;
    if (sites_handles(plan, node, EVENT_KIND_PRESS)
        && (slice_in(role, "button", "link", "checkbox", "switch")
            || (!role.length && has(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE))))
        return true;
    if (!has(plan, node, GENERATED_PROP_ID_MARKUP))
        return false;
    struct slice_option text = sites_literal_text(plan, node, GENERATED_PROP_ID_TEXT);
    if (!text.some)
        return true; // A live Markdown row can receive a link with its data.
    struct atoms atoms = atoms_parse(sites_literal_text(plan, node, GENERATED_PROP_ID_ATOMS).value,
                                     sites_literal_text(plan, node, GENERATED_PROP_ID_ATOM_FACES).value);
    struct style_analysis analysis = style_analyze_for_pieces(text.value, &atoms, false);
    EACH (run, pieces_flatten(text.value, &atoms, &analysis, false))
        if (run->href.length)
            return true;
    return false;
}

static void member(const struct plan *plan, const struct nodes_row *node, uint32_t owner, struct tab_group *g,
                   bool panels) {
    struct slice role = sites_literal_text(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE).value;
    struct slice type = sites_literal_text(plan, node, GENERATED_PROP_ID_TYPE).value;
    bool button = node->node_type == GENERATED_NODE_TYPE_CONTROL || node->node_type == GENERATED_NODE_TYPE_PRESSABLE;
    bool keys = handles(plan, node);
    bool varying = !u32_option_equal(node->arm, plan->nodes.at[owner].arm);
    bool indexed = has(plan, node, GENERATED_PROP_ID_TAB_INDEX);
    bool changing = varying || indexed || has(plan, node, GENERATED_PROP_ID_DISABLED)
                    || has(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_DISABLED);
    if (slice_in(g->role, "toolbar", "grid")) {
        bool widget = sites_handles(plan, node, EVENT_KIND_PRESS) && slice_in(role, "button", "link", "checkbox", "switch");
        bool cell = slice_in(role, "gridcell", "columnheader", "rowheader")
                    || slice_in(sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG).value, "td", "th");
        bool arrows = node->node_type == GENERATED_NODE_TYPE_CONTROL && type.length && !slice_in(type, "button", "checkbox");
        if ((!button || arrows) && !widget && !cell && !keys)
            return;
        g->keyed |= keys;
        g->supplied |= slice_is(g->role, "grid") || varying || g->members != 0;
        g->indexed |= button && indexed;
    } else {
        if (!button)
            return;
        if (slice_is(g->role, "tablist") && has_role(plan, node, role, "tab")) {
            g->roving |= changing;
            if (has(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_CONTROLS)) {
                g->replace |= varying;
                g->panel |= panels;
            }
        } else if (slice_is(g->role, "radiogroup") && has_role(plan, node, role, "radio"))
            g->roving = true;
        else if (slice_is(g->role, "menu"))
            g->roving |= changing || g->members != 0;
        else
            return;
        g->authored |= keys;
    }
    g->members++;
}

void web_tab_prepare(struct web_projection *context) {
    const struct plan *plan = context->plan;
    struct tab_group *groups = nullptr;
    bool panels = false, automatic = false;
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        const struct nodes_row *node = &plan->nodes.at[i];
        struct slice role = sites_literal_text(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE).value;
        if (!role.length)
            continue;
        panels |= slice_is(role, "tabpanel");
        EACH (rule, ROLE_KEYS) {
            if (!slice_equal(role, rule->role))
                continue;
            if (!groups)
                groups = allocate(sizeof *groups * plan->nodes.count);
            bool widget = slice_in(role, "toolbar", "grid");
            bool keys = handles(plan, node);
            struct tab_group *g = &groups[i];
            g->role = role;
            g->authored = !widget && keys;
            g->keyed = widget && keys;
            if (slice_is(role, "menu") && has(plan, node, GENERATED_PROP_ID_POPOVER)) {
                struct slice value = sites_literal_text(plan, node, GENERATED_PROP_ID_POPOVER).value;
                g->automatic = !value.length || slice_is(slice_ascii_lower(value), "auto");
                automatic |= g->automatic;
            }
        }
    }
    if (!groups)
        return;
    struct web_tab_keys *keys = context->tabs = allocate(sizeof *keys);
    struct component_cache cache = {};
    struct mounts_mounts mounts = mounts_mounts_new(plan, &cache);
    EACH (node, plan->nodes) {
        if (groups[node - plan->nodes.at].role.length)
            continue;
        // The nearest group owns arrow keys, but Tab can leave every enclosing menu.
        if (automatic && !keys->menu && focusable(plan, node)) {
            EACH (id, mounts_mounts_ancestors(&mounts, node))
                keys->menu |= groups[*id].automatic;
        }
        // A shared member can be mounted in different groups by its callers.
        struct u32_list parents = mounts_mounts_ancestors_until(UINT32_MAX, &mounts, node->parent, node->arm,
                                                               nullptr, nullptr, group_boundary, groups);
        EACH (id, parents)
            if (groups[*id].role.length)
                member(plan, node, *id, &groups[*id], panels);
    }
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        struct tab_group g = groups[i];
        if (!g.role.length)
            continue;
        if (g.authored) {
            u32_set_add(&keys->authored, i);
            continue;
        }
        if (g.supplied && !g.keyed) {
            u32_set_add(&keys->supplied, i);
            keys->widgets = true;
            keys->grid |= slice_is(g.role, "grid");
        }
        keys->panels |= g.panel;
        keys->replace |= g.replace;
        keys->tabs |= slice_is(g.role, "tablist");
        keys->roving |= g.roving || g.indexed || (g.supplied && !g.keyed);
        keys->ends |= g.roving && slice_is(g.role, "menu");
        keys->menus |= g.automatic && g.members;
    }
    if (keys->menus) {
        for (uint32_t i = 0; i < plan->nodes.count; i++) {
            const struct nodes_row *node = &plan->nodes.at[i];
            if (sites_handles(plan, node, EVENT_KIND_KEYUP)
                && (has(plan, node, GENERATED_PROP_ID_COMMANDFOR)
                    || has(plan, node, GENERATED_PROP_ID_POPOVERTARGET)))
                u32_set_add(&keys->guarded, i);
        }
    }
}

void web_tab_marker(const struct web_projection *context, uint32_t site, struct builder *out) {
    const struct web_tab_keys *keys = context->tabs;
    if (!keys || !(keys->tabs || keys->roving || keys->menus))
        return;
    if (u32_set_has(keys->authored, site))
        put(out, TEXT(" data-exact-key"));
    else if (u32_set_has(keys->guarded, site))
        put(out, TEXT(" data-exact-keyup"));
    else if (u32_set_has(keys->supplied, site))
        put(out, TEXT(" data-exact-arrows"));
}

static struct slice rules(const struct web_tab_keys *keys, bool panels) {
    struct json rules = json_object();
    EACH (rule, ROLE_KEYS) {
        bool toolbar = slice_is(rule->role, "toolbar"), grid = slice_is(rule->role, "grid");
        if (grid && !keys->grid)
            continue;
        struct json row = json_object();
        if (!panels || slice_is(rule->role, "tablist")) {
            struct slice_list selectors = {};
            if (toolbar)
                PUSH(&selectors, TEXT("[tabindex]"));
            else {
                if (!rule->member_tags.count)
                    EACH (role, rule->member_roles)
                        PUSH(&selectors, format("[role={}]", *role));
                EACH (tag, rule->member_tags)
                    PUSH(&selectors, *tag);
                if (grid) {
                    PUSH(&selectors, TEXT("td"));
                    PUSH(&selectors, TEXT("th"));
                }
            }
            json_set(&row, TEXT("selector"), json_text(slice_join(selectors, TEXT(","))));
            if (!toolbar || keys->widgets) {
                struct slice axis = rule->axis == ROLE_AXIS_BOTH ? TEXT("both")
                                    : rule->axis == ROLE_AXIS_VERTICAL ? TEXT("vertical") : TEXT("horizontal");
                json_set(&row, TEXT("axis"), json_text(axis));
                if (!rule->descendants)
                    json_set(&row, TEXT("direct"), json_bool(true));
                if (rule->orientation)
                    json_set(&row, TEXT("orient"), json_bool(true));
                if (rule->press)
                    json_set(&row, TEXT("press"), json_bool(true));
                if (rule->tab_entry.some)
                    json_set(&row, TEXT("entry"), json_text(web_plain_attribute(rule->tab_entry.value, TEXT("button"))));
            }
        }
        json_set(&rules, rule->role, row);
    }
    return json_print(rules);
}

static void append_lines(struct builder *out, struct slice js) {
    EACH (line, slice_lines(js))
        put(out, slice_trim(*line));
}

static bool recovery(const struct web_projection *context, struct builder *out, struct slice *error) {
    static const char source[] = {
#embed "../../../web/src/tab-recovery.js"
    };
    static const char grid[] = {
#embed "../../../web/src/grid-keys.js"
    };
    const struct web_tab_keys *keys = context->tabs;
    bool panels = keys->panels && !keys->menus && !keys->roving;
    put_format(out, "const rules={};", rules(keys, panels));
    struct slice js = {source, sizeof source};
    TRY(web_alternative(&js, TEXT("panels"), panels, error));
    TRY(web_alternative(&js, TEXT("widgets"), keys->widgets, error));
    TRY(web_alternative(&js, TEXT("grid"), keys->grid, error));
    js = slice_replace(js, TEXT("/*grid-keys*/"), (struct slice){grid, sizeof grid});
    TRY(web_alternative(&js, TEXT("menus"), keys->menus, error));
    TRY(web_alternative(&js, TEXT("replace"), keys->replace, error));
    if (!context->page.fieldset)
        js = slice_replace(js, TEXT(":not(fieldset)"), TEXT(""));
    if (web_inert_modal(context)) {
        js = slice_replace(js, TEXT("const eligible=n=>"),
                           format("const eligible=n=>!{}&&", web_inert_blocks(context, TEXT("n"))));
        js = slice_replace(js, TEXT("[inert],[aria-disabled=true],dialog"), TEXT("[aria-disabled=true],dialog"));
    }
    append_lines(out, js);
    return true;
}

bool web_tab_scripted(const struct web_projection *context) {
    const struct web_tab_keys *keys = context->tabs;
    return keys && (keys->menu || keys->menus || keys->tabs || keys->roving);
}

bool web_tab_install(const struct web_projection *context, struct builder *out, struct slice *error) {
    const struct web_tab_keys *keys = context->tabs;
    if (!web_tab_scripted(context))
        return true;
    bool fragment = context->recording && context->recording->has_fragment;
    put(out, TEXT("<script>(()=>{"));
    if (fragment)
        put(out, TEXT("const r=document.currentScript.parentElement,h=r.host??r;"
                      "if(h.hasAttribute('data-exact-tabs'))return;h.setAttribute('data-exact-tabs','');"));
    struct slice root = fragment ? TEXT("r") : TEXT("document");
    if (keys->menu) {
        static const char menu[] = {
#embed "../../../web/src/menu-tab.js"
        };
        put(out, TEXT("(root=>{"));
        append_lines(out, (struct slice){menu, sizeof menu});
        put_format(out, "}})({});", root);
    }
    if (keys->menus || keys->tabs || keys->roving) {
        static const char source[] = {
#embed "../../../web/src/tab-keys.js"
        };
        bool roving = keys->menus || keys->panels || keys->roving;
        if (roving) {
            put_format(out, "const root={};", root);
            TRY(recovery(context, out, error));
        }
        struct slice js = {source, sizeof source};
        TRY(web_alternative(&js, TEXT("pages"), keys->ends, error));
        TRY(web_alternative(&js, TEXT("widgets"), keys->widgets, error));
        TRY(web_alternative(&js, TEXT("grid"), keys->grid, error));
        TRY(web_alternative(&js, TEXT("fragment"), fragment, error));
        TRY(web_alternative(&js, TEXT("ends"), keys->ends || keys->widgets, error));
        TRY(web_alternative(&js, TEXT("menus"), keys->menus, error));
        TRY(web_alternative(&js, TEXT("guarded"), roving || keys->authored.count, error));
        TRY(web_alternative(&js, TEXT("roving"), roving, error));
        append_lines(out, js);
    }
    put(out, TEXT("})();</script>"));
    return true;
}
