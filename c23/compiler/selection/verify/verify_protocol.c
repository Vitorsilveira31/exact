// session/verify/src/lib.rs:477-534; modules/doubles/src/lib.rs:894-959.
#include "verify_protocol.h"

static void verify_protocol_unique(struct slice_list *items, struct slice value) {
    if (!value.length)
        return;
    EACH (item, *items)
        if (slice_equal(*item, value))
            return;
    PUSH(items, value);
}

static struct slice verify_protocol_package(struct slice id) {
    struct slice exact;
    if (slice_strip_prefix(id, TEXT("local/"), &exact)
        && slice_starts(exact, TEXT("@exact/")))
        return exact;
    return id;
}

static bool verify_protocol_has(const struct slice_list *items, struct slice value) {
    EACH (item, *items)
        if (slice_equal(*item, value))
            return true;
    return false;
}

struct slice_list verify_protocol_reached_packages(const struct plan *plan,
                                                   const struct ast_file *file,
                                                   struct slice_list *world_lines) {
    struct slice_list reached = {}, declared = {};
    EACH (module, plan->modules)
        verify_protocol_unique(&reached, verify_protocol_package(plan_str(plan, module->package)));
    EACH (view, plan->views)
        verify_protocol_unique(&reached, verify_protocol_package(plan_str(plan, view->package)));
    EACH (event, plan->module_events)
        verify_protocol_unique(&reached, verify_protocol_package(plan_str(plan, event->package)));

    EACH (module, file->modules) {
        struct slice id = verify_protocol_package(module->package);
        if (module->kind == MODULE_DECL_MODULE_KIND_SURFACE) {
            struct slice prefix = format("{}:", id);
            EACH (surface, plan->surfaces)
                if (slice_starts(plan_str(plan, surface->name), prefix))
                    verify_protocol_unique(&reached, id);
        } else {
            verify_protocol_unique(&declared, id);
        }
    }
    EACH (id, declared)
        if (!verify_protocol_has(&reached, *id))
            PUSH(world_lines,
                 format("interface `{}` declares names but has no native operation in the plan",
                        *id));
    return reached;
}

static const struct verify_protocol_model *verify_protocol_find(
    const verify_protocol_model_list *modeled, struct slice package_id) {
    for (size_t i = 0; i < modeled->count; i++)
        if (slice_equal(modeled->at[i].package_id, package_id))
            return &modeled->at[i];
    return NULL;
}

struct verify_protocol_coverage verify_protocol_evaluate(
    const struct slice_list *reached_packages, const verify_protocol_model_list *modeled) {
    struct verify_protocol_coverage coverage = {.coverage_complete = true};
    EACH (package_id, *reached_packages) {
        const struct verify_protocol_model *model = verify_protocol_find(modeled, *package_id);
        if (!model) {
            PUSH(&coverage.unmodeled_packages, *package_id);
            coverage.coverage_complete = false;
            continue;
        }
        struct slice binding = TEXT("double");
        if (model->binding == VERIFY_PROTOCOL_FIXTURE)
            binding = TEXT("fixture");
        else if (model->binding == VERIFY_PROTOCOL_REAL)
            binding = TEXT("real");
        PUSH(&coverage.assumptions,
             format("verified assuming protocol {}@{} ({})", model->package_id, model->version,
                    binding));
    }
    return coverage;
}

struct slice_list verify_protocol_receipt_lines(const struct verify_protocol_coverage *coverage) {
    struct slice_list lines = {};
    EACH (line, coverage->assumptions)
        PUSH(&lines, *line);
    EACH (package_id, coverage->unmodeled_packages)
        PUSH(&lines, format("not modeled: native module `{}`; no claim here covers what it answers",
                            *package_id));
    return lines;
}

struct json verify_protocol_claim(const struct verify_protocol_coverage *coverage) {
    if (coverage->coverage_complete)
        return (struct json){.kind = JSON_NULL};
    struct slice names = slice_join(coverage->unmodeled_packages, TEXT(", "));
    struct json claim = json_object();
    json_set(&claim, TEXT("assumes"), json_texts((struct slice_list){}));
    json_set(&claim, TEXT("detail"),
             json_text(TEXT("nothing here covers these modules. Tests in app.test.contract cover "
                            "the replies to their calls with `answer call`")));
    json_set(&claim, TEXT("fact"), json_text(TEXT("protocol-coverage")));
    json_set(&claim, TEXT("reason"),
             json_text(format("the walk has no model of these native modules, and an app cannot "
                              "supply one: {}", names)));
    json_set(&claim, TEXT("verdict"), json_text(TEXT("not-proven")));
    return claim;
}
