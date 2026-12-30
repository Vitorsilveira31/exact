// engine/core-engine/src/development/mod.rs
#include "development-design.h"

#if EXACT_ENGINE_DEVELOPMENT
#include "../core-plan/admit.h"
#include "../core-plan/design.h"
#include "../driver/forma-params.h"

bool dev_replace_design_plan(struct core_engine_core_engine *self, struct u8_list bytes, struct slice *error) {
    struct plan *plan = NEW(struct plan);
    struct plan_error failure;
    if (!plan_decode(bytes, plan, &failure)) {
        *error = plan_error_text(&failure);
        return false;
    }
    struct boot_admitted admitted;
    struct core_plan_links links = *boot_admitted_links(&self->admitted);
    TRY(boot_admitted_new(nullptr, (struct plan_input){.plan = plan}, links, &admitted, error));
    struct publication_sites sites;
    TRY(publication_sites_new(SHARE(plan), boot_admitted_used(&admitted), links, &sites, error));
    sites.back_guards = self->view.sites.back_guards;
#if EXACT_NATIVE
    if (core_engine_core_engine_authored_test(self))
        sites.dialogs = false;
#endif
    sites.drawn_bars = self->view.sites.drawn_bars;
#if EXACT_CANVAS_IMAGES
    sites.portable_symbols = self->view.sites.portable_symbols;
#endif
    if (!self->session.some) {
        *error = TEXT("open the app before editing");
        return false;
    }
    // The running session can retain different string indices from the compiler's publication.
    TRY(state_session_replace_design_plan(true, UINT32_MAX, &self->session.value, SHARE(plan), links,
                                          self->view.sites.roots, error));
    sites.roots = TAKE(&self->view.sites.roots);
    self->plan = SHARE(plan);
    self->admitted = admitted;
    self->view.sites = sites;
    self->view.last = (struct helpers_projection_option){};
    host_publication_changed(&self->view.status, true);
    return true;
}

static bool publish_design(void *context, struct plan plan, struct source_map map, struct slice *error) {
    struct core_engine_core_engine *self = context;
    struct u8_list bytes = plan_encode(&plan);
    struct locations *locations = NEW(struct locations);
    TRY(dev_locations_read(&map, bytes, locations, error));
    TRY(dev_replace_design_plan(self, bytes, error));
    if (self->inspect.dev)
        self->inspect.dev->locations = locations;
    return true;
}

static bool hostless(const struct dev_state *dev) {
    return dev && dev->map && dev->map->sources && dev->map->sources->hostless;
}

bool dev_replay_design_token(struct core_engine_core_engine *self, struct compile_session *session,
                             struct slice name, struct slice value, struct slice_list *out, enum verdict *error) {
    const struct dev_state *dev = self->inspect.dev;
    if (dev && dev->locations) {
        struct slice entry = path_join(dev->directory, TEXT("app.contract"));
        bool verification = !dev->locations->uses.some;
        struct slice_option target = hostless(dev) ? (struct slice_option){} : plan_page_platform(self->plan);
        struct slice refusal;
        if (compile_session_edit_design_token_for_target(session, entry, name, value, target, verification,
                                                         publish_design, self, out, &refusal))
            return true;
    }
    *error = VERDICT_APP_REFUSED;
    return false;
}

bool dev_edit_design_token(struct core_engine_core_engine *self, struct slice name, struct slice value,
                           struct answered *out, enum verdict *error) {
    struct compile_session session = hostless(self->inspect.dev) ? compile_session_for_target((struct slice_option){})
                                                               : (struct compile_session){};
    struct slice_list lines;
    TRY(dev_replay_design_token(self, &session, name, value, &lines, error));
    *out = (struct answered){ANSWERED_TEXTS, .texts = lines};
    return true;
}
#endif
