// engine/core-engine/src/app.rs
#include "app-shared.h"

// app.rs:23-28
struct window_waker *window_waker_new(void (*wake)(void *context), void *context) {
    struct window_waker waker = {.closed = false, .wake = wake, .wake_context = context};
    return BOX(waker);
}

// app.rs:91-93
uint8_t exact_app_app_scheme(struct exact_app *self) {
    return __atomic_load_n(&self->app_scheme, __ATOMIC_ACQUIRE);
}

// app.rs:130-132
struct plan *exact_app_plan(struct exact_app *self) {
    return self->input.plan;
}

// app.rs:135-137
struct plan_input exact_app_plan_input(struct exact_app *self) {
    return plan_input_clone(&self->input);
}

// app.rs:151-167
// Register a window session with its initial canonical `target_id` and wake callback.
static struct window_waker *exact_app_register_window(struct exact_app *self, uint64_t session_id,
                                                      struct slice_option target_id,
                                                      void (*wake)(void *context), void *context) {
    struct window_waker *waker = window_waker_new(wake, context);
    struct mutex *lock = session_app_for(self)->windows_lock;
    mutex_lock(lock);
    struct window_registration old = {};
    if (u64_window_registration_map_remove(&self->windows, session_id, &old))
        window_waker_close(old.waker);
    struct window_registration registration = {target_id, waker};
    u64_window_registration_map_put(&self->windows, session_id, registration);
    mutex_unlock(lock);
    return waker;
}

// app.rs:186-191
struct u64_option exact_app_own_find_window_by_target(struct exact_app *self, struct slice target_id) {
    struct u64_option found = {};
    struct mutex *lock = session_app_for(self)->windows_lock;
    mutex_lock(lock);
    EACH (entry, self->windows) {
        const struct window_registration *reg = &entry->value;
        if (!window_waker_is_closed(reg->waker) && reg->target_id.some
            && slice_equal(reg->target_id.value, target_id)) {
            found = (struct u64_option){true, entry->key};
            break;
        }
    }
    mutex_unlock(lock);
    return found;
}

// A live candidate window with its reservation: whether it opens the URL, or none when it names no start.
struct inbound_reserved {
    uint64_t id;
    struct bool_option reserved;
};

LIST(inbound_reserved_list, struct inbound_reserved);

// app.rs:196-233
bool exact_app_inbound_window(struct exact_app *self, struct slice url,
                              struct u64_slice_option_pair_list candidates, struct u64_option *out,
                              struct slice *error) {
    struct core_route_routes routes = {};
    if (!core_route_routes_new(self->input.plan, &routes, error))
        return false;
    struct window_policy_slice_option_pair target = {};
    if (!core_route_routes_window_target(&routes, url, &target, error))
        return false;
    if (target.first == WINDOW_POLICY_NEW) {
        *out = (struct u64_option){};
        return true;
    }
    bool current = target.first == WINDOW_POLICY_CURRENT;
    // Resolve the reservations before the windows are read: the candidates are checked in order.
    struct inbound_reserved_list ordered = {};
    EACH (candidate, candidates) {
        struct bool_option reserved = {};
        if (candidate->second.some) {
            bool matches = current;
            if (!matches) {
                struct slice_option key = {};
                struct slice refusal = {};
                matches =
                    core_route_routes_entity_key(&routes, candidate->second.value, (struct bool_option){},
                                                 (struct slice_option){}, &key, &refusal)
                    && slice_option_equal(key, target.second);
            }
            reserved = (struct bool_option){true, matches};
        }
        struct inbound_reserved entry = {candidate->first, reserved};
        PUSH(&ordered, entry);
    }
    *out = (struct u64_option){};
    struct mutex *lock = session_app_for(self)->windows_lock;
    mutex_lock(lock);
    EACH (candidate, ordered) {
        struct window_registration *registered =
            u64_window_registration_map_get(self->windows, candidate->id);
        if (registered && window_waker_is_closed(registered->waker))
            continue;
        bool matches;
        if (candidate->reserved.some)
            matches = candidate->reserved.value;
        else
            matches = registered && (current || slice_option_equal(registered->target_id, target.second));
        if (matches) {
            *out = (struct u64_option){true, candidate->id};
            break;
        }
    }
    mutex_unlock(lock);
    return true;
}

// app.rs:508-533
void core_engine_core_engine_set_fold_geometry(struct core_engine_core_engine *self, bool dual_screen,
                                               uint32_t hinge_x, uint32_t hinge_w) {
    struct viewport_sample next = core_engine_core_engine_viewport_sample(self);
    struct env_viewport_fold fold = env_viewport_fold_continuous();
    if (dual_screen) {
        float x = (float)hinge_x;
        float width = (float)hinge_w;
        float left, right;
        if (hinge_w > 0 && hinge_x > 0 && x + width < next.width) {
            fold.separating = true;
            fold.hinge_x = x;
            fold.hinge_w = width;
            left = x;
            right = x + width;
        } else {
            // Without a usable hinge, split stays open with authored column widths.
            float half = fmaxf(next.width * 0.5f, 0.0f);
            left = half;
            right = half;
        }
        fold.posture = 1;
        fold.cols = 2;
        fold.segment_count = 2;
        fold.segments.at[0] = segment_rect_new(0.0f, 0.0f, left, next.height);
        fold.segments.at[1] = segment_rect_new(right, 0.0f, next.width - right, next.height);
    }
    next.fold = fold;
    core_engine_core_engine_resize_with_sample(self, next);
}

#if EXACT_HOST_APPKIT || !EXACT_CORE_PRODUCT
// app.rs:655-661
void core_engine_core_engine_set_window_name(struct core_engine_core_engine *self, struct slice name) {
    if (!self->host.facts)
        self->host.facts = BOX(host_facts_default());
    self->host.facts->window_name = (struct slice_option){true, name};
}
#endif

// app.rs:664-683
void core_engine_core_engine_attach_app(struct core_engine_core_engine *self, struct exact_app *app,
                                        bool is_primary, void (*wake)(void *context), void *context) {
    struct exact_app *prev = TAKE(&self->window.app);
    if (prev)
        exact_app_unregister_window(prev, app_window_session(self));
#if EXACT_NATIVE
    core_engine_core_engine_select_declared_back_guards(self);
#endif
    self->window.seen_auth_epoch = exact_app_own_auth_epoch(app);
    self->window.seen_resets = session_app_resets(app);
    self->window.is_primary = is_primary;
    struct slice_option target = core_engine_core_engine_target_content_identifier(self);
    exact_app_register_window(app, app_window_session(self), target, wake, context);
#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
    core_engine_core_engine_share_root_settings(self, app);
#endif
    self->window.app = app;
}

// app.rs:686-689
struct window_intent_list core_engine_core_engine_take_window_intents(struct core_engine_core_engine *self) {
    core_engine_core_engine_sync_auth_fence(self);
    return TAKE(&self->window.intents);
}

#if EXACT_ANDROID_OPEN_URL
// app.rs:720-722
struct slice_list *core_engine_core_engine_android_launches(struct core_engine_core_engine *self) {
    return &self->window.android_launches;
}
#endif

// app.rs:764-772
bool core_engine_core_engine_take_adopted_settings(struct core_engine_core_engine *self) {
#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
    if (self->shared_settings)
        return __atomic_exchange_n(&self->shared_settings->adopted, false, __ATOMIC_RELAXED);
#else
    (void)self;
#endif
    return false;
}

// app.rs:844-846
uint64_t core_engine_core_engine_seen_auth_epoch(struct core_engine_core_engine *self) {
    return self->window.seen_auth_epoch;
}

#if EXACT_DATA_ACTOR || !EXACT_CORE_PRODUCT
// app.rs:850-852
uint64_t core_engine_core_engine_navigation_epoch(struct core_engine_core_engine *self) {
    return self->window.navigation_epoch
           + (self->window.app ? exact_app_own_auth_epoch(self->window.app) : 0);
}
#endif
