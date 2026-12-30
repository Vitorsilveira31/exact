// layout/api/src/job/registry.rs
#include "../layout.h"

// registry.rs:29-35
struct solver_registry solver_registry_with_configured_factory(
    struct solver_registry self,
    struct solver_frame_mut_layout_refusal_result_option (*factory)(void *context,
                                                                    const struct job_question *),
    void *context) {
    self.configured = factory;
    self.configured_context = context;
    return self;
}
