// session/verify/src/symmetry.rs (LLP 1196 D2a).
#ifndef EXACT_SELECTION_VERIFY_SYMMETRY_H
#define EXACT_SELECTION_VERIFY_SYMMETRY_H
#include "../../base/common.h"
#include "../../plan/plan.h"
#include "../../syntax/syntax.h"
#include "../../driver/driver.h"

struct verify_symmetry_scan {
    struct slice *entities;
    uint32_t entity_count;
    uint32_t parse_id_hits;
    uint32_t literal_route_id_hits;
    uint32_t format_id_hits;
    uint32_t raw_url_hits;
    bool world_equivariant;
    bool reaches_store_collection;
    struct slice refusal;
};
struct verify_symmetry_report {
    struct slice *entities;
    uint32_t entity_count;
    struct slice_list disabled_reasons;
};

struct verify_symmetry_report verify_symmetry_report_make(const struct verify_symmetry_scan *scan);
bool verify_symmetry_report_eligible(const struct verify_symmetry_report *report);
struct verify_symmetry_report verify_symmetry_analyze_file(const struct ast_file *file,
                                                           bool world_equivariant,
                                                           bool reaches_store_collection);
bool verify_symmetry_analyze_source(struct slice path, struct slice source,
                                    struct slice app_root, bool world_equivariant,
                                    bool reaches_store_collection,
                                    struct verify_symmetry_report *out,
                                    struct compile_error_list *error);

enum verify_orbit_kind : uint8_t {
    VERIFY_ORBIT_ID,
    VERIFY_ORBIT_PLAIN,
    VERIFY_ORBIT_NONE,
    VERIFY_ORBIT_SOME,
    VERIFY_ORBIT_LIST,
    VERIFY_ORBIT_RECORD,
};

struct verify_orbit_value {
    enum verify_orbit_kind kind;
    struct slice entity;
    struct slice spelling;
    struct plan_value plain;
    struct verify_orbit_value *inner;
    struct verify_orbit_value_list *items;
};

struct verify_orbit_value_list {
    struct verify_orbit_value *at;
    uint32_t count;
};

struct verify_orbit_named_value {
    struct slice name;
    struct verify_orbit_value value;
};
struct verify_orbit_named_value_list {
    struct verify_orbit_named_value *at;
    uint32_t count;
};
struct verify_orbit_group {
    struct slice name;
    struct verify_orbit_value_list args;
};
struct verify_orbit_group_list {
    struct verify_orbit_group *at;
    uint32_t count;
};
struct verify_orbit_state {
    struct verify_orbit_value_list slots;
    struct verify_orbit_named_value_list url_params;
    struct verify_orbit_group_list requests;
    struct verify_orbit_group_list world_events;
};
struct verify_orbit_entity_count {
    struct slice entity;
    uint32_t distinct;
};
struct verify_orbit_representative {
    struct slice bytes;
    struct u8_x32 digest;
    struct verify_orbit_entity_count *entities;
    uint32_t entity_count;
    uint32_t stored_ids;
};

bool verify_orbit_encode(const struct verify_orbit_state *state,
                         struct verify_orbit_representative *out,
                         struct slice *error);
struct slice verify_orbit_receipt_scope(const struct verify_orbit_representative *representative);
#endif
