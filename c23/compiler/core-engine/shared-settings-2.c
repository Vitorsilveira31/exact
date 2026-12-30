// engine/core-engine/src/shared_settings.rs
#include "app-shared.h"

#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
// shared_settings.rs:35-37
struct plan_value_option shared_settings_shared_load(struct shared_settings_shared *self,
                                                     const struct plan *plan, uint32_t id) {
    return self->store->load(self->store->self, plan, id);
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
// shared_settings.rs:40-53
void shared_settings_shared_save(struct shared_settings_shared *self, const struct plan *plan, uint32_t id,
                                 const struct plan_value *value) {
    struct mutex *lock = session_app_for(self->app)->saves_lock;
    mutex_lock(lock);
    EACH (slot, self->adopting) {
        if (*slot == id) {
            mutex_unlock(lock);
            return;
        }
    }
    struct saves *saves = &self->app->saves;
    self->store->save(self->store->self, plan, id, value);
    uint64_t epoch = __atomic_load_n(&saves->epoch, __ATOMIC_RELAXED) + 1;
    struct u64_u64_pair entry = {epoch, self->session};
    u32_u64_u64_pair_map_put(&saves->last, id, entry);
    __atomic_store_n(&saves->epoch, epoch, __ATOMIC_RELEASE);
    mutex_unlock(lock);
    exact_app_wake_siblings(self->app, self->session);
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
// shared_settings.rs:69-87
void core_engine_core_engine_share_root_settings(struct core_engine_core_engine *self,
                                                 struct exact_app *app) {
    struct shared_settings_shared *previous = TAKE(&self->shared_settings);
    struct root_settings *store = previous ? previous->store : boot_admitted_root_settings(&self->admitted);
    if (!store)
        return;
    struct shared_settings_shared shared = {
        .store = store,
        .app = app,
        .session = app_window_session(self),
        .seen = __atomic_load_n(&app->saves.epoch, __ATOMIC_ACQUIRE),
        .adopting = {},
        .adopted = false,
    };
    struct shared_settings_shared *handle = BOX(shared);
    struct root_settings *root = BOX(shared_settings_shared_as_root_settings(handle));
    boot_admitted_set_root_settings(&self->admitted, root);
    self->shared_settings = handle;
}
#endif
