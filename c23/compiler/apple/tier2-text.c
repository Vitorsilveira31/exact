// apple/src/tier2_text.rs
#include "../base/flags.h"
#if APPLE_SESSION_TIER2_TEXT && EXACT_TIER2_TEXT
#include "tier2-text.h"

static bool attach(void *context, struct layout_driver *driver, struct layout_driver **out,
                   struct slice *error) {
    struct u16_option breaks = {EXACT_IOS, HYPHENS_AUTO};
    return inline_attach_shaper_with_label_breaks(driver, context, breaks, out, error);
}

#if EXACT_CORE_PRODUCT && !EXACT_APPLE_WORLD
static struct closure_8 attachment(void *context) {
    return (struct closure_8){attach, context};
}
#else
static struct layout_driver *factory(void *context) {
    struct layout_driver *driver = nullptr;
    struct slice error = {};
    if (!attach(context, drivers_driver_all_tier2(), &driver, &error))
        panic(error);
    return driver;
}
#endif

void tier2_text_install(struct core_engine_core_engine *engine, const struct plan *plan) {
    struct ct_fonts *fonts = tier2_fonts_create(plan);
    struct shaper *shaper = tier2_shaper_create(fonts);
    struct any handle = {.at = BOX((struct tier2_host_state){.shaper = shaper})};
#if EXACT_CORE_PRODUCT && !EXACT_APPLE_WORLD
    core_engine_core_engine_set_tier2_shaper_attach(engine, attachment, shaper, handle);
#else
    core_engine_core_engine_set_tier2_layout_factory(engine, factory, shaper, handle);
#endif
}

struct tier2_host_state *tier2_text_session_state(void *raw) {
    struct session_state_core_engine_core_engine *session = raw;
    if (!session || !session->engine.some)
        return nullptr;
    struct core_engine_core_engine *engine = &session->engine.value.engine;
    if (!engine->host.tier2_driver.some)
        return nullptr;
    const struct tier2_driver_hook *hook = &engine->host.tier2_driver.value;
#if EXACT_CORE_PRODUCT && !EXACT_APPLE_WORLD
    if (hook->kind != TIER2_DRIVER_HOOK_ATTACH || hook->attach != attachment)
        return nullptr;
#else
    if (hook->kind != TIER2_DRIVER_HOOK_OVERRIDE || hook->override != factory)
        return nullptr;
#endif
    return core_engine_core_engine_tier2_host_handle(engine).at;
}

const void *exact_session_font_ref(void *raw, uint32_t face, uint32_t size_bits) {
    HOST_CALL;
    struct tier2_host_state *state = tier2_text_session_state(raw);
    if (!state)
        return nullptr;
    struct shaper *shaper = state->shaper;
    return tier2_font(shaper->self, (struct font_instance){face, size_bits});
}

uint64_t exact_session_tier2_invalidate_env(void *raw) {
    HOST_CALL;
    struct tier2_host_state *state = tier2_text_session_state(raw);
    if (!state)
        return 0;
    struct shaper *shaper = state->shaper;
    tier2_fonts_reset(shaper->self);
    struct session_state_core_engine_core_engine *session = raw;
    core_engine_core_engine_set_layout_env_revision(&session->engine.value.engine, ++state->env_revision);
    return state->env_revision;
}
#endif
