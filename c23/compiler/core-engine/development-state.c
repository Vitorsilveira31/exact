// engine/core-engine/src/development/mod.rs
#include "development-state.h"

#if EXACT_ENGINE_DEVELOPMENT
#include "development-scroll.h"
#include "development-views.h"

struct dev_state dev_state_new(struct locations *locations, struct api_viewport viewport) {
    return (struct dev_state){
        .locations = locations,
        .directory = TEXT("."),
        .declarations = BOX(((struct map_declaration_slice_pair_development_place_map){})),
        .viewport = viewport,
    };
}

struct api_viewport dev_current_viewport(const struct core_engine_core_engine *self) {
    if (self->inspect.dev)
        return self->inspect.dev->viewport;
    return (struct api_viewport){self->window.viewport.width / 64.0f,
                                 self->window.viewport.height / 64.0f, 17.0f};
}

void dev_state_opened(struct dev_state *dev) {
    dev->focused.some = false;
    if (dev->autofocus)
        *dev->autofocus = (struct autofocus){};
    dev->tracks_context = false;
    dev->open_menu.some = false;
    dev->open_panels.count = 0;
    if (dev->offline_images)
        *dev->offline_images = (struct offline_images_images){};
    if (dev->sizes)
        *dev->sizes = (struct viewport_sizes){};
    if (dev->scroll_requests.some)
        dev->scroll_requests.value.count = 0;
}

bool dev_install_state(struct core_engine_core_engine *self, const struct dev_state *app, bool authored,
                       struct unlaid_list unlaid, struct slice *error) {
    struct dev_state dev = dev_state_clone(app);
    dev.authored = authored;
    dev.unlaid = unlaid;
    if (authored) {
        const struct plan *plan = self->plan;
        struct slice_views_view_map views = {};
        TRY(dev_load_views(dev.map, plan, &views, error));
        if (views.count)
            dev.views = BOX(views);
        if (slice_size_map_has(boot_admitted_used(&self->admitted), TEXT("prop.autofocus")))
            dev.autofocus = BOX(((struct autofocus){}));
        if (plan->mutations.count) {
            if (!self->admitted.development)
                self->admitted.development = BOX(((struct development_launch){}));
            self->admitted.development->watch_sends = true;
        }
        dev.scroll_requests.some = dev_scroll_bound(plan);
#if EXACT_NATIVE
        core_engine_core_engine_select_declared_back_guards(self);
        self->view.sites.dialogs = false;
#endif
        EACH (handler, plan->handlers) {
            if (handler->event == EVENT_KIND_RESIZE) {
                dev.sizes = BOX(((struct viewport_sizes){}));
                break;
            }
        }
    }
    self->inspect.dev = BOX(dev);
    return true;
}
#endif
