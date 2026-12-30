// engine/core-plan/src/inspection/resources.rs
#include "../core-plan.h"

// Reports a refused resource at its site, and counts it.
static void resource_missing(void (*site)(void *context, struct admission_site, struct slice),
                             void *site_context, void (*record)(void *context, struct slice, size_t),
                             void *record_context, uint32_t res_id, struct slice key) {
    site(site_context, (struct admission_site){ADMISSION_SITE_RESOURCE, .resource = res_id}, key);
    record(record_context, key, 1);
}

static bool resource_members_linked(const struct plan *p, const struct resources_row *r,
                                    const struct source_links *data) {
    if (!data)
        return false;
    switch (data->members) {
    case LINK_MEMBERS_NONE:
        return false;
    case LINK_MEMBERS_HTTP:
        return plan_fetch_named(p, plan_str(p, r->source)) != nullptr;
    case LINK_MEMBERS_CALLS:
        return true;
    }
    UNREACHABLE("link members");
}

static bool visit_inputs_has(const struct visit_inputs_row_list *list, uint32_t resource) {
    size_t low = 0, high = list->count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        uint32_t at = list->at[mid].resource;
        if (at == resource)
            return true;
        if (at < resource)
            low = mid + 1;
        else
            high = mid;
    }
    return false;
}

#if !EXACT_CORE_PRODUCT
// The data unit holds one sample of a stream or a polled source, not one for each member.
static bool resource_repeated_stream(const struct plan *p, const struct resources_row *r) {
    EACH (m, p->modules) {
        if (m->live && !m->send && p->sources.at[m->source].name.value == r->source.value
            && (slice_starts(plan_str(p, m->package), TEXT("local/"))
                || slice_contains(plan_str(p, m->substitute), TEXT("\"poll\"")))) {
            return true;
        }
    }
    return false;
}
#endif

// resources.rs:3-113
void resources_inspect(const struct plan *p, const struct core_plan_links *links, enum admission_host host,
                       void (*site)(void *context, struct admission_site, struct slice), void *site_context,
                       void (*record)(void *context, struct slice, size_t), void *record_context) {
    const struct source_links *data = links->data;
    if (!links->fetches.some && p->fetches.count)
        record(record_context, TEXT("fetches.unlinked"), 1);
    EACH (fetch, p->fetches) {
        const struct sources_row *source =
            fetch->source < p->sources.count ? &p->sources.at[fetch->source] : nullptr;
        if (!source || source->params.len != fetch->params.len)
            record(record_context, TEXT("fetches.signature"), 1);
    }
    size_t oversized = 0;
    auto viewport = data ? data->viewport : nullptr;
    auto terminal_surface = data ? data->terminal_surface : nullptr;
    auto projector = data ? data->host_facts : nullptr;
    // A reply must fit the declared resource type. Until it arrives, the
    // engine must be able to construct a stand-in of that type.
    for (uint32_t index = 0; index < p->resources.count; index++) {
        const struct resources_row *r = &p->resources.at[index];
        uint32_t res_id = index;
        const struct sources_row *signature = nullptr;
        EACH (s, p->sources) {
            if (s->name.value == r->source.value) {
                signature = s;
                break;
            }
        }
        struct slice src = plan_str(p, r->source);
        if (r->each.len != 0 && !resource_members_linked(p, r, data))
            resource_missing(site, site_context, record, record_context, res_id,
                             TEXT("resources.members-unlinked"));
        if (!(data && data->visit_inputs) && visit_inputs_has(&p->visit_inputs, res_id))
            resource_missing(site, site_context, record, record_context, res_id,
                             TEXT("resources.visit-inputs-unlinked"));
        bool page = plan_pagination(p, res_id) != nullptr;
#if !EXACT_CORE_PRODUCT
        if ((r->each.len != 0 || page) && resource_repeated_stream(p, r))
            resource_missing(site, site_context, record, record_context, res_id,
                             TEXT("resources.repeated-stream"));
#endif
        if (page && plan_fetch_named(p, src) && links->fetches.some && !links->fetches.value.page)
            resource_missing(site, site_context, record, record_context, res_id,
                             TEXT("fetches.page-unlinked"));
        // A page or a family member settles one element of the aggregate.
        struct u32_option answer =
            (r->each.len == 0 && !page) ? (struct u32_option){true, r->ty} : plan_type(p, r->ty)->elem;
        auto viewport_read = slice_is(src, "exactViewport") ? viewport : nullptr;
        bool sampled_surface = terminal_surface != nullptr && slice_is(src, "exactSurface");
        auto project = (!sampled_surface && host_facts_is_host_resource(src)) ? projector : nullptr;
        bool geometry = slice_in(src, "exactGeometry", "exactNativeChain");
        if (geometry && !geometry_checked(p, r, data ? data->geometry : nullptr).some)
            resource_missing(site, site_context, record, record_context, res_id,
                             TEXT("resources.geometry-fields"));
        bool sampled = geometry || viewport_read != nullptr || sampled_surface || project != nullptr;
        if (viewport_read) {
            struct core_data_viewport_sample sample = core_data_viewport_sample_default();
            if (r->args.len != 0 || r->each.len != 0 || !viewport_read(p, r->ty, &sample).some)
                resource_missing(site, site_context, record, record_context, res_id,
                                 TEXT("resources.viewport-fields"));
        }
        if (sampled_surface && !terminal_surface_fields_ok(p, r, terminal_surface))
            resource_missing(site, site_context, record, record_context, res_id,
                             TEXT("resources.terminal-surface-fields"));
        if (project) {
            struct host_facts facts = host_facts_default();
            facts.delivery.production =
                (host == ADMISSION_HOST_UI_KIT) ? (struct bool_option){true, true} : (struct bool_option){};
            if (!project(p, r, &facts).some)
                resource_missing(site, site_context, record, record_context, res_id,
                                 TEXT("resources.host-fact-fields"));
        }
        // A host reader takes the arguments that its own check above admits.
        if (signature
            && ((!sampled && !(answer.some && core_data_answers(p, signature->ty, answer.value)))
                || (!geometry && signature->params.len != r->args.len)))
            resource_missing(site, site_context, record, record_context, res_id, TEXT("resources.signature"));
        oversized += core_data_stand_in_fits(p, r->ty) ? 0 : 1;
    }
    EACH (m, p->mutations) {
        if (plan_slot(p, m->slot)->owner.some && !(data && data->mutation_owners))
            record(record_context, TEXT("mutations.owner-unlinked"), 1);
        oversized += core_data_stand_in_fits(p, m->ty) ? 0 : 1;
    }
    record(record_context, TEXT("resources.stand-in"), oversized);
}

static const char *const SEND_PREFIXES[] = {"send", "completion"};

// What one `Send` instruction asks of the linked data unit.
// resources.rs:116-163
void resources_send(const struct plan *p, struct core_plan_links links, const struct sources *sources,
                    const struct bytecode_instruction *i, size_t count,
                    void (*site)(void *context, struct admission_site, struct slice), void *site_context,
                    void (*record)(void *context, struct slice, size_t), void *record_context) {
    if (!sources) {
        record(record_context, TEXT("resources.unlinked"), count);
        return;
    }
    struct str_id name = {(uint32_t)i->args.at[1]};
    if (i->args.at[0] >= 1ull << 24 || name.value >= 1u << 24)
        record(record_context, TEXT("send.operand-range"), count);
    struct slice kind = sources_kind(sources, plan_str(p, name));
    const struct mutations_row *mutation =
        i->args.at[0] < p->mutations.count ? &p->mutations.at[i->args.at[0]] : nullptr;
    if (slice_in(kind, "sources", "fetches")) {
        const struct sources_row *signature = nullptr;
        EACH (s, p->sources) {
            if (s->name.value == name.value) {
                signature = s;
                break;
            }
        }
        if (!signature || (uint64_t)signature->params.len != i->args.at[2] || !mutation
            || mutation->ty != signature->ty)
            record(record_context, TEXT("send.signature"), count);
    }
    bool scheduled =
        plan_failure_action(p, i->args.at[0]).some
        || (mutation && (mutation->then.some || mutation->mode == GENERATED_MUTATION_MODE_QUEUE));
    record(record_context, TEXT("send.scheduled"), scheduled ? count : 0);
    if (!links.data || !links.data->sends) {
        record(record_context, TEXT("send.unlinked"), count);
    } else if (slice_is(kind, "sources") && !links.data->calls) {
        record(record_context, TEXT("send.call-unlinked"), count);
    } else if (scheduled && !links.data->schedule) {
        record(record_context, TEXT("send.schedule-unlinked"), count);
    }
    for (size_t k = 0; k < sizeof SEND_PREFIXES / sizeof *SEND_PREFIXES; k++) {
        struct slice key = format("{}.{}", SEND_PREFIXES[k], kind);
        if (slice_in(kind, "modules", "modules.live")) {
            for (size_t n = 0; n < count; n++)
                site(site_context, (struct admission_site){ADMISSION_SITE_SEND, .send = name}, key);
        }
        record(record_context, key, count);
    }
}

static const char *const RESOURCE_PREFIXES[] = {"resource", "completion"};

// The resources and completions of each kind of source.
// resources.rs:166-191
void resources_completions(const struct plan *p, const struct sources *sources, bool controls,
                           void (*site)(void *context, struct admission_site, struct slice),
                           void *site_context, void (*record)(void *context, struct slice, size_t),
                           void *record_context) {
    for (uint32_t index = 0; index < p->resources.count; index++) {
        const struct resources_row *r = &p->resources.at[index];
        struct admission_site at = {ADMISSION_SITE_RESOURCE, .resource = index};
        struct slice kind = sources_kind(sources, plan_str(p, r->source));
        for (size_t k = 0; k < sizeof RESOURCE_PREFIXES / sizeof *RESOURCE_PREFIXES; k++) {
            struct slice key = format("{}.{}", RESOURCE_PREFIXES[k], kind);
            if (slice_in(kind, "modules", "modules.live"))
                site(site_context, at, key);
            record(record_context, key, 1);
        }
        if (visible_reads(p, r)) {
            site(site_context, at, VISIBLE_KEYS);
            record(record_context, VISIBLE_KEYS, 1);
        }
        if (slice_is(plan_str(p, plan_type(p, r->ty)->name), "Entry") && !controls)
            record(record_context, TEXT("resources.entry"), 1);
    }
}
