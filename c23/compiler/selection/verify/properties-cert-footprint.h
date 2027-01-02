// contract/analyze/src/footprint.rs; caller-provided graph is immutable and session-owned.
#ifndef EXACT_VERIFY_PROPERTIES_CERT_FOOTPRINT_H
#define EXACT_VERIFY_PROPERTIES_CERT_FOOTPRINT_H
#include "properties-cert.h"
#include "../../syntax/syntax.h"
enum property_footprint_op_kind : uint8_t { PROPERTY_FP_WRITE, PROPERTY_FP_CALL, PROPERTY_FP_SEND };
struct property_footprint_op { enum property_footprint_op_kind kind; struct slice target; };
LIST(property_footprint_op_list, struct property_footprint_op);
struct property_footprint_action { struct slice name; struct property_footprint_op_list operations; };
LIST(property_footprint_action_list, struct property_footprint_action);
struct property_footprint_input {
    struct property_footprint_action_list actions;
    struct slice_list clock_roots;
    bool action_graph_complete, clock_graph_complete;
};
struct property_footprint_write { struct slice slot; struct slice_list call_chain; };
LIST(property_footprint_write_list, struct property_footprint_write);
struct property_frame_result { bool checked; struct property_footprint_write_list writes; struct slice reason; struct slice offending_slot; uint64_t visited; };
struct property_effect_footprint {
    struct slice_list owned_slots, read_shared, write_shared, sources, mutations;
    struct slice_list nav_verbs, capabilities;
    bool touches_focus, touches_layout_visible, arms_timer, reads_clock, uses_shared_queue;
};
struct property_component_footprint {
    struct slice name;
    struct property_effect_footprint effects;
};
LIST(property_component_footprint_list, struct property_component_footprint);
struct property_action_footprint {
    struct slice name;
    struct property_footprint_write_list writes;
    struct slice_list capabilities, nav_verbs, unresolved;
    uint64_t visited;
};
LIST(property_action_footprint_list, struct property_action_footprint);
struct property_program_footprints {
    struct property_component_footprint_list components;
    struct property_effect_footprint root;
    struct property_action_footprint_list actions;
    struct property_action_footprint clock;
};
enum property_locality_kind : uint8_t { PROPERTY_LOCALITY_COMPONENT, PROPERTY_LOCALITY_WHOLE_PROGRAM };
struct property_locality {
    enum property_locality_kind kind;
    struct slice component, reason;
};
struct property_only_writes_result {
    bool checked;
    struct slice reason, offending_slot;
    struct slice_list writes;
    uint64_t visited;
};
bool properties_cert_compute_footprints(const struct ast_file *, const struct expanded *,
                                        struct property_program_footprints *);
void properties_cert_expr_read_slots(const struct ast_component *, const struct expr *,
                                     struct slice_list *);
struct property_locality properties_cert_check_locality(
    const struct property_program_footprints *, struct slice_list read_slots);
struct property_only_writes_result properties_cert_check_only_writes(
    const struct property_program_footprints *, struct property_kind, struct slice action,
    struct slice_list allowed);
bool properties_cert_frame_ast_certificate(
    const struct ast_file *, const struct expanded *, struct property_kind, struct slice action,
    struct slice_list allowed, struct slice obligation, struct slice ir_digest,
    struct slice claim_digest, uint64_t step_limit, struct property_certificate *,
    struct property_cert_validated *, struct slice *error);
bool properties_cert_frame(const struct property_footprint_input *, struct property_kind,
                           struct slice action, struct slice_list allowed,
                           struct property_frame_result *);
bool properties_cert_frame_certificate(
    const struct property_footprint_input *, struct property_kind, struct slice action,
    struct slice_list allowed, struct slice obligation, struct slice ir_digest,
    struct slice claim_digest, uint64_t step_limit, struct property_certificate *,
    struct property_cert_validated *, struct slice *error);
#endif
