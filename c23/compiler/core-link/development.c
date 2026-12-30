// engine/core-link/src/development.rs
#include "core-link.h"

// development.rs:9-13
// DYNAMIC_SOURCES with_viewport, with_geometry, with_host_facts and with_page, worked out by hand:
// page is set last, so host_facts is project_with_page; the lower of DYNAMIC_SOURCES is LINK_DYNAMIC.
const struct source_links DATA = {
    .geometry = geometry_project,
    .viewport = viewport_project,
    .host_facts = host_facts_project_with_page,
    .page = true,
    .members = LINK_MEMBERS_CALLS,
    .visit_inputs = visits_frame,
    .paginated = true,
    .failures = true,
    .mutation_owners = true,
    .lower = link_lower,
    .sends = true,
    .calls = true,
    .schedule = true,
};

// development.rs:48-53
struct theme_link development_dynamic_theme(struct theme_link theme) {
    theme.batch = theme_batch_run;
    return theme;
}

// development.rs:55-63
struct core_plan_links development_dynamic_window(enum metrics_column column, bool images) {
    struct core_plan_links links = images ? links_dynamic_images(column) : links_dynamic(column);
    return development_split_readers(links, false);
}

// development.rs:101-108
struct core_plan_links development_split_readers(struct core_plan_links links, bool accounts) {
    if (accounts) {
        struct source_links with_accounts = source_links_with_accounts(&DATA);
        links.data = BOX(source_links_with_split_reads(&with_accounts));
    } else {
        links.data = BOX(source_links_with_split_reads(&DATA));
    }
    return links;
}
