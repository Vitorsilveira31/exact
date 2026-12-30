// web/src/control/needs.rs
#include "field-admission.h"
#include "source-range.h"
#include "routes.h"

struct field {
    bool text, bound, reader, change, value, multiple, explicit_edit, editable;
    struct slice type, tag;
};

static struct field describe(struct web_projection *context, const struct nodes_row *node) {
    const struct plan *plan = context->plan;
    struct field f = {.text = node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT,
                      .change = sites_handles(plan, node, EVENT_KIND_CHANGE),
                      .type = sites_literal_text(plan, node, GENERATED_PROP_ID_TYPE).value,
                      .tag = TEXT("input")};
    f.reader = f.change || sites_handles(plan, node, EVENT_KIND_INPUT);
    f.editable = sites_handles(plan, node, EVENT_KIND_COMPOSITIONEND);
    EACH (binding, sites_node_bindings(plan, node)) {
        if (binding->kind != BINDING_KIND_PROP)
            continue;
        f.value |= binding->id == GENERATED_PROP_ID_VALUE;
        f.multiple |= binding->id == GENERATED_PROP_ID_MULTIPLE;
        if (binding->id == GENERATED_PROP_ID_VALUE || binding->id == GENERATED_PROP_ID_CHECKED)
            f.bound |= !unsettled_is_literal(plan, plan_code(plan, binding->expr));
        if (binding->id == GENERATED_PROP_ID_EDITABLE) {
            f.explicit_edit = true;
            struct plan_value value;
            struct slice error;
            f.editable = !unsettled_is_literal(plan, plan_code(plan, binding->expr))
                         || !web_evaluate(context, binding->expr, &value, &error)
                         || value.kind != PLAN_VALUE_BOOL || value.bool_;
        }
    }
    if (f.text) {
        if (slice_is(sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG).value, "textarea"))
            f.tag = TEXT("textarea");
    } else if (slice_in(f.type, "button", "select"))
        f.tag = f.type;
    else if (slice_is(f.type, "progress")
             || slice_is(sites_literal_text(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE).value, "progressbar"))
        f.tag = TEXT("progress");
    return f;
}

static bool discrete(const struct plan *plan, const struct nodes_row *node, const struct field *f) {
    if (f->text || !slice_in(f->tag, "select", "input") || slice_is(f->type, "file")
        || (f->multiple && slice_is(f->tag, "select")))
        return false;
    return f->bound || f->reader || sites_handles(plan, node, EVENT_KIND_PRESS);
}

static struct json source(const struct web_projection *context, const struct source_map *map,
                          uint32_t site, struct slice tag, struct json parts) {
    const struct plan *plan = context->plan;
    struct json row = OBJECT({TEXT("site"), json_u64(site)}, {TEXT("parts"), parts}, {TEXT("tag"), json_text(tag)});
    struct slice_option id = sites_literal_text(plan, &plan->nodes.at[site], GENERATED_PROP_ID_TEST_ID);
    if (id.some)
        json_set(&row, TEXT("test_id"), json_text(id.value));
    if (map->sources && map->sites && site < map->sites->nodes.count) {
        const struct node_site *at = &map->sites->nodes.at[site];
        struct json range = web_source_range(map, context->directory, at->span, at->end);
        if (range.kind == JSON_OBJECT) {
            struct slice file = json_member(&range, TEXT("file")).string;
            json_set(&row, TEXT("source"), json_text(format("{}:{}", file, at->span.line)));
        }
    }
    return row;
}

void web_field_needs(struct web_projection *context, const struct source_map *map, struct slice file,
                     struct web_build *build) {
    const struct plan *plan = context->plan;
    struct json report = {};
    struct u32_set sites = web_field_admission(context, map, &report);
    if (!sites.count && report.kind != JSON_OBJECT)
        return;
    bool turns = plan->handlers.count || plan->resources.count || plan->timers.count || plan->mutations.count
                 || (plan->router.some && web_route_writes(plan));
    bool controlled = false;
    struct field *fields = allocate(sites.count * sizeof *fields);
    size_t index = 0;
    EACH (site, sites) {
        const struct nodes_row *node = &plan->nodes.at[*site];
        struct field f = describe(context, node);
        fields[index++] = f;
        controlled |= discrete(plan, node, &f)
                   || (f.text && (f.reader || (f.bound && turns)))
                   || (slice_is(f.tag, "textarea") && (f.bound || plan->resources.count));
    }
    struct json_list controls = {}, sources = {};
    struct slice_set all = {};
    index = 0;
    EACH (site, sites) {
        const struct nodes_row *node = &plan->nodes.at[*site];
        struct field f = fields[index++];
        bool managed = f.text ? controlled && (f.bound || f.reader || (node->handlers.len && !f.value))
                              : discrete(plan, node, &f);
        if (!managed && !f.text)
            continue;
        bool readonly = f.text && f.bound && !f.reader && !f.explicit_edit && controlled
                        && !sites_handles(plan, node, EVENT_KIND_COMPOSITIONEND);
        if (readonly && plan->handlers.count)
            u32_set_add(&build->readonly_sites, *site);
        const struct { struct slice part; bool selected; } choices[] = {
            {TEXT("cancel"), f.change && !f.text && slice_in(f.type, "range", "select")},
            {TEXT("composition"), f.text && (f.reader || (f.bound && f.editable)) && turns},
            {TEXT("early"), f.reader},
            {TEXT("hold"), f.text && f.reader && turns},
            {TEXT("offer"), f.change},
            {TEXT("readonly"), readonly},
            {TEXT("settle"), managed && node->handlers.len},
            {TEXT("unread"), f.bound && !f.text && !f.reader},
            {TEXT("writer"), f.bound && turns},
        };
        struct slice_list selected = {};
        for (size_t i = 0; i < sizeof choices / sizeof choices[0]; i++) {
            if (choices[i].selected) {
                PUSH(&selected, choices[i].part);
                slice_set_add(&all, choices[i].part);
            }
        }
        if (selected.count) {
            struct json parts = json_texts(selected);
            PUSH(&controls, JSON_LIST(json_u64(*site), parts));
            PUSH(&sources, source(context, map, *site, f.tag, parts));
        }
    }
    struct slice_list names = {};
    EACH (part, all)
        PUSH(&names, *part);
    json_set(&report, TEXT("controls"), json_array(controls));
    json_set(&report, TEXT("union"), json_texts(names));
    if (sources.count)
        json_set(&report, TEXT("control_sources"), json_array(sources));
    if (names.count || json_get(&report, TEXT("early_input")))
        json_set(&build->control_needs, file, report);
}

void web_readonly_notes(const struct web_projection *context, const struct source_map *map, struct web_build *build) {
    EACH (site, build->readonly_sites) {
        struct json range = {};
        if (map && map->sources && map->sites && *site < map->sites->nodes.count) {
            const struct node_site *node = &map->sites->nodes.at[*site];
            range = web_source_range(map, context->directory, node->span, node->end);
        }
        web_warning(&build->findings, TEXT("web.control-readonly"),
                    TEXT("This bound text field defaults to readonly. To allow edits, add a reader or set readonly=false."),
                    TEXT(""), range);
    }
}
