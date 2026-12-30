// engine/core-plan/src/admission_support.rs
#include "core-plan.h"

// admission_support.rs:5-13
struct slice admission_support_boot_refused(struct core_verdict e) {
    if (e.kind == CORE_VERDICT_REFUSED && e.refused.kind == REFUSAL_CAUSE_FAULT
        && e.refused.fault.kind == CORE_FAULT_LAYOUT_REFUSED)
        return layout_refusal_key_key(e.refused.fault.layout_refused);
    struct builder b = {};
    put(&b, TEXT("core boot refused: "));
    core_verdict_debug(&b, e);
    return built(&b);
}

// admission_support.rs:16-18
bool admission_support_needs_data(const struct plan *plan) {
    return plan->resources.count || plan->fetches.count;
}

// admission_support.rs:21-30
bool admission_support_uses_data(const struct plan *plan, struct slice_size_map used) {
    if (admission_support_needs_data(plan) || slice_size_map_has(used, TEXT("opcode.Send")))
        return true;
    EACH (row, plan->views)
        if (slice_starts(plan_str(plan, row->package), TEXT("local/")))
            return true;
    return false;
}

// admission_support.rs:33-39
bool admission_support_needs_failure_records(const struct plan *plan, struct slice_size_map used) {
    return plan_handles_failures(plan) || plan_reads_local_failure(plan)
           || slice_size_map_has(used, TEXT("opcode.FailureMutation"))
           || slice_size_map_has(used, TEXT("opcode.FailureResource"))
           || slice_size_map_has(used, TEXT("opcode.FailureMoreResource"));
}

// admission_support.rs:42-53
bool admission_support_require_supported(const struct vm_admission *admission, struct slice *error) {
    struct slice reason = {};
    if (vm_admission_require_supported(admission, &reason))
        return true;
    struct builder b = {};
    put(&b, reason);
    lists_repair(admission->missing, &b);
    *error = built(&b);
    return false;
}

struct inspect_selected {
    const struct plan *p;
    struct support_lower_option (*lookup)(void *context, struct slice);
    void *lookup_context;
    enum admission_host host;
    struct code_scan *scan;
    const struct core_plan_links *links;
    void (*site)(void *context, struct admission_site, struct slice);
    void *site_context;
};

// The rows of a selected plan, then the checks that follow them.
static bool inspect_selected_rows(void *context, struct vm_admission *out, struct slice *error) {
    struct inspect_selected *c = context;
    const struct plan *p = c->p;
    struct vm_admission admission = {};
    if (!inspection_inspect_rows(p, c->lookup, c->lookup_context, c->host, c->scan, *c->links, c->site,
                                 c->site_context, &admission, error))
        return false;
#if LIVE_OPTIONS
    regions_check_options(p, c->host, &admission, c->site, c->site_context);
#endif
    if (c->links->decoder.kinds.some)
        kinds_refuse_others(p, c->links->decoder.kinds.value, &admission);
#if !EXACT_CORE_PRODUCT
    core_plan_links_drop_inert(c->links, &admission);
#endif
    *out = admission;
    return true;
}

// admission_support.rs:55-85
bool admission_support_inspect_selected(struct plan_view input,
                                        struct support_lower_option (*lookup)(void *context, struct slice),
                                        void *lookup_context, enum admission_host host,
                                        struct code_scan *scan, struct core_plan_links links,
                                        void (*site)(void *context, struct admission_site, struct slice),
                                        void *site_context, struct vm_admission *out, struct slice *error) {
    const struct plan *p = nullptr;
    struct plan_error decode_error = {};
    if (!tables_validator(links.decoder.tables, input, core_plan_links_admits_pages(&links), &p,
                          &decode_error)) {
        struct builder b = {};
        put(&b, TEXT("invalid format-7 plan: "));
        plan_error_put(&b, &decode_error);
        *error = built(&b);
        return false;
    }
#if EXACT_CORE_PRODUCT
    if (!plan_check_page_target(p, HOST_PLATFORM, error))
        return false;
#endif
    if (p->kernel_schema_digest != KERNEL_DIGEST) {
        *error = TEXT("kernel schema digest differs; recompile the plan");
        return false;
    }
    struct inspect_selected context = {p, lookup, lookup_context, host, scan, &links, site, site_context};
    return theme_in_batch_vm_admission_slice_result(&links, p, inspect_selected_rows, &context, out, error);
}

struct check_derives_sink {
    void (*record)(void *context, struct slice, size_t);
    void *context;
};

static void check_derives_computed(void *context, struct bytecode_instruction i) {
    struct check_derives_sink *sink = context;
    if (i.op == OPCODE_LOAD_ITEM || i.op == OPCODE_LOAD_INDEX || i.op == OPCODE_LOAD_BOUND)
        sink->record(sink->context, TEXT("derives.computed-or-scoped"), 1);
}

// admission_support.rs:109-131
void admission_support_check_derives(const struct plan *p, struct code_scan *scan,
                                     struct u8_list (*code_at)(void *context, struct plan_code),
                                     void *code_at_context,
                                     void (*record)(void *context, struct slice, size_t),
                                     void *record_context) {
    struct check_derives_sink sink = {record, record_context};
    EACH (row, p->derives) {
        struct u8_list body = code_at(code_at_context, row->body);
        struct u32_option alias = bytecode_direct(body, OPCODE_LOAD_SLOT);
        if (row->unsettled && !row->owner.some) {
            code_scan_walk(scan, body, check_derives_computed, &sink);
        } else if (!row->unsettled && alias.some && plan_slot(p, alias.value)->ty != row->ty) {
            record(record_context, TEXT("derives.alias-type"), 1);
        }
    }
}
