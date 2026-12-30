// engine/core-engine/src/app.rs
#include "app-shared.h"

#include "../base/host.h"

static void release_app_lock(void *lock) {
    mutex_free(lock);
}

static struct mutex *app_lock_new(struct session_app *app) {
    struct mutex *lock = mutex_new();
    owns(app, release_app_lock, lock);
    return lock;
}

// app.rs:75-88
struct session_app *session_app_new(struct plan_input input) {
    struct session_app *app = NEW(struct session_app);
    app->app.input = input;
    app->app.fence.url = TEXT("/");
    app->admission_lock = app_lock_new(app);
    app->windows_lock = app_lock_new(app);
    app->fence_lock = app_lock_new(app);
#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
    app->saves_lock = app_lock_new(app);
#endif
    return app;
}

LIST(window_waker_ptr_list, struct window_waker *);

// app.rs:30-32
void window_waker_close(const struct window_waker *self) {
    __atomic_store_n(&((struct window_waker *)self)->closed, true, __ATOMIC_RELEASE);
}

// app.rs:34-36
bool window_waker_is_closed(const struct window_waker *self) {
    return __atomic_load_n(&self->closed, __ATOMIC_ACQUIRE);
}

// app.rs:38-42
void window_waker_wake(const struct window_waker *self) {
    if (!window_waker_is_closed(self))
        self->wake(self->wake_context);
}

// app.rs:97-100
void exact_app_set_app_scheme(struct exact_app *self, uint64_t origin_session, uint8_t scheme) {
    __atomic_store_n(&self->app_scheme, scheme, __ATOMIC_RELEASE);
    exact_app_wake_siblings(self, origin_session);
}

// app.rs:115-127
void exact_app_wake_siblings(struct exact_app *self, uint64_t origin_session) {
    // The wakes run after the list is complete: a wake may change the windows.
    struct window_waker_ptr_list siblings = {};
    struct mutex *lock = session_app_for(self)->windows_lock;
    mutex_lock(lock);
    EACH (entry, self->windows) {
        if (entry->key != origin_session && !window_waker_is_closed(entry->value.waker))
            PUSH(&siblings, entry->value.waker);
    }
    mutex_unlock(lock);
    EACH (waker, siblings)
        window_waker_wake(*waker);
}

// app.rs:140-142
uint64_t exact_app_own_auth_epoch(struct exact_app *self) {
    return __atomic_load_n(&self->auth_epoch, __ATOMIC_ACQUIRE);
}

// app.rs:145-148
struct u64_slice_pair exact_app_fence_snapshot(struct exact_app *self) {
    struct mutex *lock = session_app_for(self)->fence_lock;
    mutex_lock(lock);
    struct u64_slice_pair snapshot = {self->fence.epoch, self->fence.url};
    mutex_unlock(lock);
    return snapshot;
}

// app.rs:170-175
void exact_app_update_window_target(struct exact_app *self, uint64_t session_id,
                                    struct slice_option target_id) {
    struct mutex *lock = session_app_for(self)->windows_lock;
    mutex_lock(lock);
    struct window_registration *reg = u64_window_registration_map_get(self->windows, session_id);
    if (reg)
        reg->target_id = target_id;
    mutex_unlock(lock);
}

// app.rs:178-183
// Unregister a window session and mark its waker closed before teardown.
void exact_app_unregister_window(struct exact_app *self, uint64_t session_id) {
    struct mutex *lock = session_app_for(self)->windows_lock;
    mutex_lock(lock);
    struct window_registration old = {};
    if (u64_window_registration_map_remove(&self->windows, session_id, &old))
        window_waker_close(old.waker);
    mutex_unlock(lock);
}

// app.rs:245-256
uint64_t exact_app_broadcast_fence(struct exact_app *self, uint64_t origin_session, struct slice url) {
    struct mutex *lock = session_app_for(self)->fence_lock;
    mutex_lock(lock);
    if (self->fence.epoch < UINT64_MAX)
        self->fence.epoch++;
    self->fence.url = url;
    uint64_t next_epoch = self->fence.epoch;
    // Publish inside the lock so a slower writer cannot publish an earlier epoch.
    __atomic_store_n(&self->auth_epoch, next_epoch, __ATOMIC_RELEASE);
    mutex_unlock(lock);
    exact_app_wake_siblings(self, origin_session);
    return next_epoch;
}

// FNV-1a over the bytes that the route table digest mixes.
static void route_digest_bytes(uint64_t *h, const uint8_t *bytes, size_t count) {
    for (size_t i = 0; i < count; i++) {
        *h ^= bytes[i];
        *h *= 0x100000001b3ULL;
    }
}

static void route_digest_u32(uint64_t *h, uint32_t value) {
    uint8_t bytes[4] = {(uint8_t)value, (uint8_t)(value >> 8), (uint8_t)(value >> 16),
                        (uint8_t)(value >> 24)};
    route_digest_bytes(h, bytes, 4);
}

static void route_digest_text(uint64_t *h, struct slice text) {
    route_digest_bytes(h, (const uint8_t *)text.at, text.length);
}

// app.rs:270-308
uint64_t nav_snapshot_route_table_digest(const struct plan *plan) {
    uint64_t h = 0xcbf29ce484222325ULL;
    route_digest_u32(&h, plan->routes.count);
    EACH (r, plan->routes) {
        route_digest_text(&h, plan_str(plan, r->name));
        uint8_t separator = 0xff;
        route_digest_bytes(&h, &separator, 1);
        route_digest_text(&h, plan_str(plan, r->pattern));
        uint8_t flags[4] = {0xff, r->tab, r->notfound, (uint8_t)r->presentation};
        route_digest_bytes(&h, flags, 4);
        route_digest_u32(&h, r->parent.some ? r->parent.value : UINT32_MAX);
    }
    route_digest_u32(&h, plan->route_splits.count);
    EACH (s, plan->route_splits) {
        route_digest_u32(&h, s->route);
        route_digest_u32(&h, s->width);
        route_digest_u32(&h, s->min_width);
        route_digest_u32(&h, s->min_pane);
        route_digest_u32(&h, s->max_pane);
    }
    route_digest_u32(&h, plan->route_windows.count);
    EACH (w, plan->route_windows) {
        route_digest_u32(&h, w->route);
        route_digest_u32(&h, w->policy);
    }
    route_digest_u32(&h, plan->route_guards.count);
    EACH (g, plan->route_guards) {
        route_digest_u32(&h, g->route);
        route_digest_u32(&h, g->redirect_to);
        route_digest_text(&h, plan_str(plan, g->resources));
        route_digest_text(&h, plan_str(plan, g->pending_component));
        route_digest_u32(&h, g->hold_slot.some ? g->hold_slot.value : UINT32_MAX);
    }
    return h;
}

static void nav_put_raw(struct u8_list *out, struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        PUSH(out, (uint8_t)text.at[i]);
}

static void nav_put_le(struct u8_list *out, uint64_t value, uint32_t bytes) {
    for (uint32_t i = 0; i < bytes; i++)
        PUSH(out, (uint8_t)(value >> (8 * i)));
}

static void nav_put_str(struct u8_list *out, struct slice text) {
    nav_put_le(out, text.length, 4);
    nav_put_raw(out, text);
}

// app.rs:310-340
bool nav_snapshot_encode(const struct nav_snapshot *self, struct u8_list *out, struct slice *error) {
    (void)error;
    *out = (struct u8_list){};
    nav_put_raw(out, TEXT("EXNV"));
    nav_put_le(out, self->schema_version, 4);
    nav_put_le(out, self->plan_route_digest, 8);
    nav_put_le(out, self->auth_epoch, 8);
    nav_put_str(out, self->router.tab);
    nav_put_le(out, self->router.next, 8);
    nav_put_le(out, self->router.tabs.count, 4);
    EACH (tab, self->router.tabs) {
        nav_put_str(out, tab->name);
        nav_put_le(out, tab->stack.count, 4);
        EACH (entry, tab->stack) {
            nav_put_le(out, entry->id, 8);
            nav_put_str(out, entry->name);
            nav_put_str(out, entry->url);
            nav_put_str(out, entry->tab);
            nav_put_str(out, entry->fragment);
            nav_put_le(out, entry->params.value.count, 4);
            EACH (param, entry->params.value) {
                nav_put_str(out, param->first);
                nav_put_str(out, param->second);
            }
        }
    }
    return true;
}

// Reads `n` bytes at `*pos` and moves past them.
static bool nav_take(struct u8_list bytes, size_t *pos, size_t n, const uint8_t **out, struct slice *error) {
    if (n > SIZE_MAX - *pos) {
        *error = TEXT("nav snapshot overflow");
        return false;
    }
    size_t end = *pos + n;
    if (end > bytes.count) {
        *error = TEXT("truncated nav snapshot");
        return false;
    }
    *out = bytes.at + *pos;
    *pos = end;
    return true;
}

static bool nav_take_le(struct u8_list bytes, size_t *pos, uint32_t width, uint64_t *out,
                        struct slice *error) {
    const uint8_t *b;
    if (!nav_take(bytes, pos, width, &b, error))
        return false;
    *out = 0;
    for (uint32_t i = 0; i < width; i++)
        *out |= (uint64_t)b[i] << (8 * i);
    return true;
}

static bool nav_take_str(struct u8_list bytes, size_t *pos, struct slice *out, struct slice *error) {
    uint64_t len;
    if (!nav_take_le(bytes, pos, 4, &len, error))
        return false;
    const uint8_t *b;
    if (!nav_take(bytes, pos, len, &b, error))
        return false;
    struct slice text = {(const char *)b, (uint32_t)len};
    if (!text_is_utf8(text)) {
        *error = TEXT("invalid utf-8 in nav snapshot");
        return false;
    }
    *out = text;
    return true;
}

// app.rs:342-419
bool nav_snapshot_decode(struct u8_list bytes, struct nav_snapshot *out, struct slice *error) {
    if (bytes.count < 4 || !slice_equal((struct slice){(const char *)bytes.at, 4}, TEXT("EXNV"))) {
        *error = TEXT("invalid nav snapshot magic");
        return false;
    }
    size_t pos = 4;
    uint64_t schema_version, plan_route_digest, auth_epoch, next, tab_count, stack_len, param_len;
    struct slice tab;
    TRY(nav_take_le(bytes, &pos, 4, &schema_version, error));
    TRY(nav_take_le(bytes, &pos, 8, &plan_route_digest, error));
    TRY(nav_take_le(bytes, &pos, 8, &auth_epoch, error));
    TRY(nav_take_str(bytes, &pos, &tab, error));
    TRY(nav_take_le(bytes, &pos, 8, &next, error));
    TRY(nav_take_le(bytes, &pos, 4, &tab_count, error));
    struct tab_list tabs = {};
    for (uint64_t t = 0; t < tab_count; t++) {
        struct slice name;
        TRY(nav_take_str(bytes, &pos, &name, error));
        TRY(nav_take_le(bytes, &pos, 4, &stack_len, error));
        struct route_entry_list stack = {};
        for (uint64_t e = 0; e < stack_len; e++) {
            struct route_entry entry = {};
            TRY(nav_take_le(bytes, &pos, 8, &entry.id, error));
            TRY(nav_take_str(bytes, &pos, &entry.name, error));
            TRY(nav_take_str(bytes, &pos, &entry.url, error));
            TRY(nav_take_str(bytes, &pos, &entry.tab, error));
            TRY(nav_take_str(bytes, &pos, &entry.fragment, error));
            TRY(nav_take_le(bytes, &pos, 4, &param_len, error));
            for (uint64_t p = 0; p < param_len; p++) {
                struct slice key, value;
                TRY(nav_take_str(bytes, &pos, &key, error));
                TRY(nav_take_str(bytes, &pos, &value, error));
                route_params_insert(&entry.params, key, value);
            }
            PUSH(&stack, entry);
        }
        PUSH(&tabs, ((struct tab){name, stack}));
    }
    if (pos != bytes.count) {
        *error = TEXT("trailing bytes in nav snapshot");
        return false;
    }
    *out = (struct nav_snapshot){
        .schema_version = (uint32_t)schema_version,
        .plan_route_digest = plan_route_digest,
        .auth_epoch = auth_epoch,
        .router = {tab, tabs, next},
    };
    return true;
}

// app.rs:425-429
void core_engine_core_engine_drop(struct core_engine_core_engine *self) {
    struct exact_app *app = TAKE(&self->window.app);
    if (app)
        exact_app_unregister_window(app, app_window_session(self));
}

struct modal_bounds {
    uint32_t modal_group;
    struct f32_f32_pair_option bounds;
};

static bool modal_bounds_report(void *context, struct state_session *session, bool *out,
                                struct core_verdict *error) {
    const struct modal_bounds *m = context;
    return state_session_set_modal_container_bounds(session, m->modal_group, m->bounds, out, error);
}

// app.rs:439-466
enum verdict core_engine_core_engine_set_modal_container_bounds(struct core_engine_core_engine *self,
                                                                uint32_t modal_group, float width,
                                                                float height) {
    if (modal_group == 0)
        return VERDICT_IDLE;
    // Both zero clears the override.
    struct f32_f32_pair_option bounds = {};
    if (width != 0.0f || height != 0.0f) {
        if (!isfinite(width) || !isfinite(height) || width <= 0.0f || height <= 0.0f)
            return VERDICT_APP_REFUSED;
        struct constraints_option c = constraints_from_points(width, height);
        if (!c.some)
            return VERDICT_APP_REFUSED;
        if (c.value.width <= 0 || c.value.height <= 0)
            return VERDICT_APP_REFUSED;
        bounds = (struct f32_f32_pair_option){true, {width, height}};
    }
    // Order modal resizes behind earlier posted input (e.g. a queued dismiss) just like
    // `resize_with_sample` (`LLP 1172.005` synchronous-order invariant).
    core_engine_core_engine_drain(self);
    struct modal_bounds m = {modal_group, bounds};
    return core_engine_core_engine_layout_report(self, modal_bounds_report, &m);
}

// app.rs:468-494
enum verdict core_engine_core_engine_layout_report(struct core_engine_core_engine *self,
                                                   bool (*report)(void *context, struct state_session *,
                                                                  bool *out, struct core_verdict *error),
                                                   void *context) {
    if (!self->session.some)
        return VERDICT_IDLE;
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    uint64_t epoch = reader_projection_epoch(&reader);
    bool changed;
    struct core_verdict error;
    if (!report(context, session, &changed, &error)) {
        core_engine_core_engine_explain_measure(self, (struct action_fault_u32_event_error_trap){
                                                          .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE,
                                                          .core = error,
                                                      });
        return VERDICT_COMMIT_REFUSED;
    }
    if (!changed)
        return VERDICT_IDLE;
    reader = state_session_reader(session);
    if (epoch == reader_projection_epoch(&reader))
        return VERDICT_IDLE;
    host_publication_changed(&self->view.status, false);
    return VERDICT_ACCEPTED;
}
