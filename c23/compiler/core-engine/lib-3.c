// engine/core-engine/src/lib.rs
#include "controls.h"

#if EXACT_NATIVE
// lib.rs:659-669
// A widget can publish its natural size, and with it the first baseline of its text from its top,
// only for its accepted mount. A size without a baseline clears the last one. Hosts must also
// check their instance token before forwarding a callback.
enum verdict core_engine_core_engine_set_native_intrinsic(struct core_engine_core_engine *self,
                                                          struct scene_target target,
                                                          struct f32_f32_pair size,
                                                          struct f32_option baseline) {
    if (host_publication_in_flight(&self->view.status))
        return VERDICT_DROPPED;
    return core_engine_core_engine_apply_native_size(self, target, (struct f32_f32_pair_option){true, size},
                                                     baseline);
}
#endif

// lib.rs:710-712
void core_engine_core_engine_set_rooted(struct core_engine_core_engine *self, bool rooted) {
    self->window.rooted = rooted;
}

// lib.rs:722-725
bool core_engine_core_engine_select_back_guards(struct core_engine_core_engine *self, struct slice *error) {
    (void)error;
    self->view.sites.back_guards = true;
    return true;
}

// lib.rs:729-738
void core_engine_core_engine_set_portable_symbols(struct core_engine_core_engine *self, bool enabled) {
#if EXACT_CANVAS_IMAGES
    self->view.sites.portable_symbols = enabled;
#else
    (void)self;
    (void)enabled;
#endif
}

// lib.rs:753-796
bool core_engine_core_engine_open_kept_scoped(struct core_engine_core_engine *self, struct slice url,
                                              struct u8_list bytes, struct slice_option account,
                                              struct slice *out, struct model_refusal *error) {
    if (self->session.some) {
        *error = (struct model_refusal){REASON_TABLE, TEXT("session is already open"), TEXT("call open")};
        return false;
    }
    if ((account.some && slice_is(account.value, "")) || (!account.some && !bytes.count)
        || !kept_has_kept_declared(self->plan))
        return core_engine_core_engine_open_with_seed(self, url, nullptr, out, error);
    // A refused first frame retries without stored answers. An account still
    // needs its own empty image for subsequent writes.
    struct kept_image_option image = kept_image_decode_for_account(self->plan, bytes, account);
    struct slice canonical = {};
    struct model_refusal refused = {};
    bool seeded =
        image.some && core_engine_core_engine_open_with_seed(self, url, &image.value, &canonical, &refused);
    if (!seeded) {
        if (!core_engine_core_engine_open_with_seed(self, url, nullptr, &canonical, error))
            return false;
        image = account.some ? (struct kept_image_option){true, kept_image_for_account(account.value)}
                             : (struct kept_image_option){};
    }
    // Retain unchanged resources without marking the image dirty at open.
    if (image.some)
        self->kept = BOX((struct kept_store){.image = image.value});
    *out = canonical;
    return true;
}

#if CORE_ENGINE_NAMES_ISSUERS
// lib.rs:1326-1328
struct slice_option core_engine_core_engine_take_measure_error(struct core_engine_core_engine *self) {
    return TAKE(&self->log.measure_error);
}
#endif

#if CORE_ENGINE_NAMES_ISSUERS || EXACT_ANDROID_DIAGNOSTICS
// lib.rs:1371-1379
struct slice_option core_engine_core_engine_next_limit(struct core_engine_core_engine *self) {
    EACH (entry, self->log.refused) {
        const struct refusal_reason *reason = &entry->second;
        if (reason->kind != REFUSAL_REASON_ACTION)
            continue;
        struct slice why = action_refusal_message(&reason->action, self->plan);
        if (slice_contains(why, TEXT("IterationLimit")) && slice_set_add(&self->log.limits, why))
            return (struct slice_option){true, why};
    }
    return (struct slice_option){};
}
#endif
