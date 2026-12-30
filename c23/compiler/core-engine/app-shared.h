#ifndef EXACT_CORE_ENGINE_APP_SHARED_H
#define EXACT_CORE_ENGINE_APP_SHARED_H
#include "core-engine.h"
#include "../base/thread.h"

// A window shares only the first member. Every app is allocated by session_app_new,
// so its locks outlive the host handle and stay with the app until its last window closes.
struct session_app {
    struct exact_app app;
    struct mutex *admission_lock;
    struct mutex *windows_lock;
    struct mutex *fence_lock;
#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
    struct mutex *saves_lock;
#endif
};

struct session_app *session_app_new(struct plan_input input);

static inline struct session_app *session_app_for(struct exact_app *app) {
    return (struct session_app *)app;
}

static inline uint64_t session_app_resets(const struct exact_app *app) {
    return __atomic_load_n(&app->resets, __ATOMIC_ACQUIRE);
}

static inline uint64_t app_window_session(const struct core_engine_core_engine *engine) {
#if EXACT_NATIVE
    return producer_session(&engine->view.scene);
#else
    return engine->view.scene.session;
#endif
}

#endif
