// motion/src/gesture/host.rs
#include "../motion.h"

// host.rs:9-30
bool host_observe_style(struct engine *engine, uint64_t node, enum property_property property,
                        struct motion_property_value value, double time_s) {
    struct engine_error error = {};
    if (!engine_advance(engine, fmax(time_s, engine_now(engine)), &error))
        return false;
    struct change change = {node, property, value, {}};
    if (!engine_observe(engine, change, &error))
        return false;
    engine_frame(engine);
    return true;
}

// host.rs:35-63
bool gesture_runtime_register_host(struct gesture_runtime *self, struct engine *engine, uint64_t node,
                                   struct slice dsl, struct program_id_list_gesture_dsl_pair *out,
                                   struct gesture_error *error) {
    double now = engine_now(engine);
    enum property_property properties[] = {PROPERTY_PROPERTY_TRANSLATE, PROPERTY_PROPERTY_SCALE,
                                           PROPERTY_PROPERTY_ROTATE, PROPERTY_PROPERTY_OPACITY};
    for (size_t i = 0; i < sizeof properties / sizeof properties[0]; i++) {
        enum property_property property = properties[i];
        if (!engine_value(engine, node, property).some) {
            struct motion_property_value_option identity = property_property_identity(property);
            if (identity.some)
                host_observe_style(engine, node, property, identity.value, now);
        }
    }
    struct platform_feel_option feel = gesture_runtime_platform_feel(self);
    if (feel.some) {
        struct transition_list list = {};
        struct transition spring =
            transition_new((struct transition_property){TRANSITION_PROPERTY_ALL}, 0.0,
                           (struct timing_function){TIMING_FUNCTION_SPRING, .spring = feel.value.spring});
        PUSH(&list, spring);
        struct engine_error ignored = {};
        engine_set_transitions(engine, node, (struct transitions){list}, &ignored);
    }
    return gesture_runtime_register_dsl_with_clauses(self, node, dsl, out, error);
}
