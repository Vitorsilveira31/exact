// engine/core-data/src/link.rs
#include "profiles.h"

typedef typeof(&link_lower) data_link;
#define LINK_PARAMETERS \
    const struct plan *plan, \
    bool (*lower)(struct u8_list, struct core_eval_step_list *, struct slice *), \
    struct fetch_link_option fetch, struct size_list failure_readers, struct size_list dependent_joins, \
    struct viewport_reader_core_data_viewport_sample_pair_option viewport, \
    struct plan_value_option (*terminal_surface)(const struct plan *, uint32_t, \
                                                const struct core_data_terminal_surface_sample *), \
    struct plan_value_option (*host_facts)(const struct plan *, const struct resources_row *, \
                                          const struct host_facts *), \
    struct book **out, struct slice *error
#define LINK_ARGUMENTS \
    plan, lower, fetch, failure_readers, dependent_joins, viewport, terminal_surface, host_facts, out, error

// The generated data link is a function pointer without a context. Each callback carries its
// selection into the same constructor, including when another product opens at the same time.
#define LINK_PROFILE(name, pages, failures, owners, sends, calls, members) \
    bool name(LINK_PARAMETERS) { \
        return link_selected_link(pages, failures, owners, sends, calls, members, LINK_ARGUMENTS); \
    }

// link.rs:16-22. These functions also initialize the static SourceLinks in core-plan.
LINK_PROFILE(link_reads, false, false, false, false, false, LINK_MEMBERS_NONE)
LINK_PROFILE(link_http_sends, false, false, false, true, false, LINK_MEMBERS_NONE)
LINK_PROFILE(link_sources, false, false, false, true, true, LINK_MEMBERS_NONE)
LINK_PROFILE(link_lower, true, true, true, true, true, LINK_MEMBERS_CALLS)

data_link const LINK_READS = link_reads;
data_link const LINK_SOURCES = link_sources;
data_link const LINK_DYNAMIC = link_lower;

// link.rs:97
static bool link_stream(bool calls, const struct plan *plan, const struct modules_row *m) {
    return calls && slice_starts(plan_str(plan, m->package), TEXT("local/"));
}

static bool link_err(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

// Membership in a sorted list, as the binary search of the Rust.
static bool link_has_index(struct size_list list, size_t index) {
    EACH (x, list)
        if (*x == index)
            return true;
    return false;
}

static bool link_visits_input(const struct plan *plan, size_t index) {
    EACH (v, plan->visit_inputs)
        if (v->resource == index)
            return true;
    return false;
}

// link.rs:227
static bool link_body(const struct plan *plan,
                      bool (*lower)(struct u8_list, struct core_eval_step_list *out, struct slice *error),
                      uint32_t i, struct core_eval_step_list *out, struct slice *error) {
    return lower(plan_code_at(plan, plan_arg(plan, i)->expr), out, error);
}

// book.rs:296-346. Only the selected projectors are visible through the borrowed resource rows.
static struct resource_rows plain_rows(void *self) {
    struct data *data = self;
    return (struct resource_rows){.rows = data->resources, .since = data->since};
}

static struct resource_rows owner_rows(void *self) {
    struct resource_rows rows = data_resources(self);
    rows.project = nullptr;
    return rows;
}

static struct resource_rows paginated_rows(void *self) {
    struct resource_rows rows = plain_rows(self);
    rows.project = projection_read;
    return rows;
}

static size_t plain_cell(void *self, size_t index, enum resource_part part) {
    struct data *data = self;
    return data->local_slots + index * 4 + part;
}

// book.rs:628-674, 914-919, 1038-1040. A read-only book has no mutation rows to index.
static void read_only_follow(void *, size_t, bool, double) {}

static bool read_only_defer(void *, size_t, bool) {
    return false;
}

static size_t read_only_waiting(void *, size_t) {
    return 0;
}

static bool no_call_write(void *, size_t, struct builder *) {
    return false;
}

static bool read_only_mutations(void *, const struct plan *, const struct instances_context_plan_value *,
    struct size_slice_pair_list *, struct send_list, struct u32_plan_value_pair_list *, struct size_option,
    struct core_data_capability_plan_value_core_data_failure_result_pair_option,
    struct mutation_effects_option *out, struct core_fault *) {
    *out = (struct mutation_effects_option){};
    return true;
}

// mutations.rs:609-613. A send without a fetch requires a linked host call.
static bool http_mutations(void *self, const struct plan *plan, const struct instances_context_plan_value *context,
    struct size_slice_pair_list *observing, struct send_list sends, struct u32_plan_value_pair_list *writes,
    struct size_option head, struct core_data_capability_plan_value_core_data_failure_result_pair_option landed,
    struct mutation_effects_option *out, struct core_fault *error) {
    struct data *data = self;
    EACH (send, sends) {
        if (!u32_size_map_has(data->fetch_by_source, send->source.value)) {
            *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
            return false;
        }
    }
    return data_book_mutations(data, plan, context, observing, sends, writes, head, landed, out, error);
}

// link.rs:39-330
bool link_selected_link(bool paginated, size_t failures, size_t owners, bool sends, bool calls,
                        enum link_members members, LINK_PARAMETERS) {
    calls = sends && calls;
    if (!paginated && plan->resource_pages.count)
        return link_err(error, TEXT("link paginated resources"));
    struct u32_size_map fetch_by_source = {};
    EACH (row, plan->fetches)
        u32_size_map_put(&fetch_by_source, plan->sources.at[row->source].name.value,
                         (size_t)(row - plan->fetches.at));
    struct u32_size_map source_by_name = {};
    EACH_BACK (s, plan->sources)
        u32_size_map_put(&source_by_name, s->name.value, (size_t)(s - plan->sources.at));
    struct u32_size_map live_by_source = {};
    EACH_BACK (m, plan->modules)
        if (m->live && !m->send
            && (link_stream(calls, plan, m) || slice_contains(plan_str(plan, m->substitute), TEXT("\"poll\""))))
            u32_size_map_put(&live_by_source, plan->sources.at[m->source].name.value,
                             (size_t)(m - plan->modules.at));
    size_t page_count = 0;
    struct size_size_projection_view_map_map page_views = {};
    if (plan->resource_pages.count)
        page_views = projection_group_views(plan);
    struct u32_u64_pair_option_list fit_cache = {};
    struct u32_bool_pair_list fit_stack = {};
    for (uint32_t i = 0; i < plan->types.count; i++)
        PUSH(&fit_cache, (struct u32_u64_pair_option){});
    struct plan_value_option_list zero_cache = {};
    for (uint32_t i = 0; i < plan->types.count; i++)
        PUSH(&zero_cache, (struct plan_value_option){});
    struct core_data_samples_core_data_viewport_sample_callback *viewport_samples = nullptr;
    struct core_data_samples_core_data_terminal_surface_sample_callback *terminal_samples = nullptr;
    struct core_data_samples_host_facts_callback *host_samples = nullptr;
    struct polls_samples *poll_samples = nullptr;
    struct resource_list resources = {};
    for (size_t index = 0; index < plan->resources.count; index++) {
        const struct resources_row *row = &plan->resources.at[index];
        struct slice name = plan_str(plan, row->name);
        struct slice source = plan_str(plan, row->source);
        size_t *found = u32_size_map_get(source_by_name, row->source.value);
        if (!found)
            return link_err(error, format("declare the source signature for {}", source));
        const struct sources_row *signature = &plan->sources.at[*found];
        // A reply settles the resource's own type, which the plan must declare alike.
        struct plan_code_plan_code_pair_option each = {};
        if (members != LINK_MEMBERS_NONE)
            each = plan_resource_each(plan, row);
        else if (row->each.len)
            return link_err(error, TEXT("link resource members"));
        const struct resource_pages_row *pages = paginated ? plan_pagination(plan, (uint32_t)index) : nullptr;
        uint32_t ty = row->ty;
        if (each.some || pages) {
            const struct types_row *elem_row = plan_type(plan, row->ty);
            if (!elem_row->elem.some)
                return link_err(error, TEXT("declare a member list"));
            ty = elem_row->elem.value;
        }
        bool sampled_viewport = slice_is(source, "exactViewport");
        bool sampled_surface = slice_is(source, "exactSurface") && terminal_surface;
        bool sampled_host = !sampled_surface && host_facts && host_facts_is_host_resource(source);
        const struct modules_row *live = nullptr;
        if (!sampled_viewport && !sampled_surface && !sampled_host) {
            size_t *module = u32_size_map_get(live_by_source, row->source.value);
            if (module)
                live = &plan->modules.at[*module];
        }
        bool streamed = live && link_stream(calls, plan, live);
        bool sampled = slice_in(source, "exactGeometry", "exactNativeChain") || sampled_viewport
                       || sampled_surface || sampled_host || (live && !streamed);
        if (sampled && pages)
            return link_err(error, format("declare {} over a request source", name));
        struct sample_kind kind = {};
        if (sampled_viewport) {
            if (!viewport.some)
                return link_err(error, TEXT("link viewport sampling"));
            struct viewport_reader project = viewport.value.first;
            struct core_data_viewport_sample sample = viewport.value.second;
            if (row->args.len != 0 || each.some || !project.call(plan, ty, &sample).some)
                return link_err(error, format("declare the viewport fields observed by {}", name));
            core_data_samples_core_data_viewport_sample_callback_register(&viewport_samples, index, sample,
                                                                          project.call);
            kind.kind = SAMPLE_KIND_VIEWPORT;
        } else if (sampled_surface) {
            if (!terminal_surface)
                return link_err(error, TEXT("link terminal surface sampling"));
            struct core_data_terminal_surface_sample sample = core_data_terminal_surface_sample_default();
            if (row->args.len != 1 || each.some || !terminal_surface(plan, ty, &sample).some)
                return link_err(error, format("declare the terminal surface fields observed by {}", name));
            core_data_samples_core_data_terminal_surface_sample_callback_register(&terminal_samples, index,
                                                                                  sample, terminal_surface);
            kind.kind = SAMPLE_KIND_TERMINAL_SURFACE;
        } else if (sampled_host) {
            if (!host_facts)
                return link_err(error, TEXT("link host facts sampling"));
            struct host_facts facts = host_facts_default();
            if (each.some || !host_facts(plan, row, &facts).some)
                return link_err(error, format("declare the host fact fields observed by {}", name));
            core_data_samples_host_facts_callback_register(&host_samples, index, facts, host_facts);
            kind.kind = SAMPLE_KIND_HOST_FACT;
        } else if (streamed) {
            if (each.some || pages)
                return link_err(error, format("declare {} over a stream without `pages` or `for`", name));
            kind.kind = SAMPLE_KIND_STREAM;
        } else if (live) {
            if (each.some)
                return link_err(error, format("declare a scalar polled resource for {}", name));
            struct polls_entry_option entry =
                polls_from_module(plan, index, ty, plan_str(plan, live->substitute));
            if (!entry.some)
                return link_err(error, format("declare a polled live substitute for {}", name));
            if (!poll_samples)
                poll_samples = BOX((struct polls_samples){});
            PUSH(&poll_samples->entries, entry.value);
            kind.kind = SAMPLE_KIND_POLL;
            kind.poll = poll_samples->entries.count - 1;
        } else if (slice_is(source, "exactAccount")) {
            kind.kind = SAMPLE_KIND_ACCOUNT;
        }
        if ((!sampled && !core_data_answers(plan, signature->ty, ty))
            || signature->params.len != row->args.len)
            return link_err(error, format("declare {} with its source's signature", name));
        if (!core_data_stand_in_fits_cached(plan, ty, &fit_cache, &fit_stack))
            return link_err(error, format("bound the depth and size of {}'s type", name));
        struct plan_value_option placeholder = {};
        if (row->placeholder_value.len) {
            struct plan_error ignored = {};
            if (plan_value_from_bytes(plan_bytes(plan, row->placeholder_value), &placeholder.value, &ignored))
                placeholder.some = plan_value_conforms(&placeholder.value, plan, row->ty);
        } else {
            struct plan_value_option *slot = &zero_cache.at[row->ty];
            if (!slot->some) {
                *slot = core_data_zero(plan, row->ty);
                if (slot->some && !plan_value_conforms(&slot->value, plan, row->ty))
                    *slot = (struct plan_value_option){};
            }
            placeholder = plan_value_option_clone(*slot);
        }
        if (!placeholder.some)
            return link_err(error, format("declare a stand-in of the resource's type for {}", name));
        struct core_data_baked_option baked = {};
        if (!sampled && row->initial.len && row->initial_args.len) {
            struct plan_value items = {};
            struct plan_error ignored = {};
            if (plan_value_from_bytes(plan_bytes(plan, row->initial_args), &items, &ignored)
                && items.kind == PLAN_VALUE_LIST && items.list.count == row->args.len) {
                baked.some = true;
                baked.value = (struct core_data_baked){items.list, row->initial, false};
            }
        }
        struct core_eval_step_list_list args = {};
        for (uint32_t i = row->args.start; i < row->args.start + row->args.len; i++) {
            struct core_eval_step_list steps = {};
            if (!link_body(plan, lower, i, &steps, error))
                return false;
            PUSH(&args, steps);
        }
        struct core_eval_step_list_option gate = {};
        struct core_eval_step_list_option mount = {};
        if (row->gate.len) {
            gate.some = true;
            if (!link_body(plan, lower, row->gate.start, &gate.value, error))
                return false;
        }
        if (row->gate.len >= 2) {
            mount.some = true;
            if (!link_body(plan, lower, row->gate.start + 1, &mount.value, error))
                return false;
        }
        struct any family = {};
        if (pages) {
            struct size_projection_view_map views = {};
            size_size_projection_view_map_map_remove(&page_views, index, &views);
            struct core_data_pages_pages state = {};
            if (!core_data_pages_pages_new(plan, pages, lower, page_count, views, &state, error))
                return false;
            page_count++;
            family = (struct any){BOX(state), ANY_CORE_DATA_PAGES_PAGES};
        } else if (each.some) {
            struct plan_value_option initial = zero_cache.at[ty].some
                                                   ? plan_value_option_clone(zero_cache.at[ty])
                                                   : core_data_zero(plan, ty);
            if (!initial.some)
                return link_err(error, TEXT("bound the member stand-in"));
            struct family member = {.live = members_live_default()};
            member.dependent_join = link_has_index(dependent_joins, index);
            member.visit_inputs = link_visits_input(plan, index);
            if (!lower(plan_code_at(plan, each.value.first), &member.list, error))
                return false;
            if (!lower(plan_code_at(plan, each.value.second), &member.key, error))
                return false;
            member.initial = initial.value;
            family = (struct any){BOX(member), ANY_FAMILY};
        }
        struct fetches_row_fetch_link_pair_option fetch_row = {};
        size_t *fetch_index = u32_size_map_get(fetch_by_source, row->source.value);
        if (fetch_index) {
            if (!fetch.some)
                return link_err(error, TEXT("link the declared HTTP sources"));
            fetch_row.some = true;
            fetch_row.value.first = plan->fetches.at[*fetch_index];
            fetch_row.value.second = fetch.value;
        }
        struct resource res = {
            .name = name,
            .source = source,
            .ty = ty,
            .context = row->context,
            .placeholder = plan_page_default(plan, row, placeholder.value, false),
            .baked = baked,
            .args = args,
            .gate = gate,
            .mount = mount,
            .family = family,
            .binding = 0,
            .sample = kind,
            .fetch = fetch_row,
        };
        PUSH(&resources, res);
    }
    struct u32_size_map mutation_by_slot = {};
    struct mutation_list mutations = {};
    uint32_t observed = 0;
    bool deadlines = sends && failures && plan->mutation_failures.count;
    if (sends) {
        EACH (m, plan->mutations) {
            u32_size_map_put(&mutation_by_slot, m->slot, mutations.count);
            PUSH(&mutations, mutation_default());
            deadlines |= m->mode == GENERATED_MUTATION_MODE_QUEUE || m->then.some;
            if (owners && plan_slot(plan, m->slot)->owner.some)
                observed++;
        }
    }
    struct size_list refresh_writers = {};
    for (uint32_t i = 0; i < plan->resources.count; i++)
        PUSH(&refresh_writers, 0);
    struct feeds feeds = {};
    for (size_t index = 0; index < plan->resources.count; index++) {
        const struct resources_row *row = &plan->resources.at[index];
        size_t source = *u32_size_map_get(source_by_name, row->source.value);
        if (plan_is_live(plan, (uint32_t)source) && row->each.len == 0)
            feeds_register(&feeds, index);
    }
    struct data data = data_default();
    if (observed) {
        struct size_slice_pair_list *entries = &data.observers.first.at[0];
        list_grow((void **)&entries->at, &entries->room, 0, observed, sizeof *entries->at);
    }
    data.resources = resources;
    data.viewport = viewport_samples;
    data.terminal_surface = terminal_samples;
    data.host_facts = host_samples;
    data.polls = poll_samples;
    data.feeds = feeds;
    data.limits = (struct timeouts_limits){};
    data.local_slots = plan->slots.count;
    data.failure_readers = failure_readers;
    data.mutation_by_slot = mutation_by_slot;
    data.next = 1;
    data.mutations = mutations;
    if (deadlines)
        data.due = due_deadlines_new(mutations.count);
    data.refresh_writers = refresh_writers;
    data.fetch_by_source = fetch_by_source;
    data.fetch_link = fetch;
    struct book book = data_as_book(BOX(data));
    if (!paginated) {
        book.resources = owners ? owner_rows : plain_rows;
        book.cell = plain_cell;
    } else if (!owners)
        book.resources = paginated_rows;
    if (members != LINK_MEMBERS_CALLS)
        book.member_call_write = no_call_write;
    if (!sends) {
        book.set_follow = read_only_follow;
        book.defer = read_only_defer;
        book.waiting = read_only_waiting;
        book.mutations = read_only_mutations;
    } else if (!calls)
        book.mutations = http_mutations;
    *out = BOX(book);
    return true;
}
