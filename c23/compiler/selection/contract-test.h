#ifndef EXACT_SELECTION_CONTRACT_TEST_H
#define EXACT_SELECTION_CONTRACT_TEST_H
#include "../core-engine/core-engine.h"
#include "../core-engine/data/events.h"
#include "../syntax/syntax.h"

struct compiled_collection;

struct contract_test_held_emit {
    struct slice name;
    struct api_event event;
    bool active;
};
LIST(contract_test_held_emits, struct contract_test_held_emit);

struct test_send_reply {
    struct api_work_data_capability work;
    struct api_reply reply;
    struct slice failure;
    uint64_t actor_epoch;
    bool actor, arranged, injected;
};
LIST(test_send_replies, struct test_send_reply);

struct contract_test {
    struct test_collection *collection;
    struct core_engine_core_engine *engine;
    const struct plan *plan;
    const struct source_map *map;
    double now;
    struct contract_test_fetch *fetch;
    struct contract_test_streams *streams;
    struct contract_test_layouts *layouts;
    struct contract_test_viewport *viewport;
    struct test_record *record;
    struct test_calls *calls;
    struct script_module *script;
    struct slice failed_script_target, failed_script_message;
    struct contract_test_held_emits held_emits;
    struct slice_set deferred_sends;
    struct test_send_replies held_sends;
    struct slice_list pending_failures;
    struct slice_set refused_sends;
    uint32_t failure_turn;
    struct contract_test_result *result;
    const struct syntax_span *active;
    bool report;
    bool before_data;
    bool burst;
    bool unknown;
};

struct contract_test_result {
    struct syntax_span_slice_pair_list failures, assertions;
    struct slice_list inputs, unusable, handler_actions;
    struct bool_list skipped_actions;
    struct json_list injected;
    struct json held_sends;
    struct api_work_data_capability *injected_work;
    uint32_t carrier_asks;
    struct slice checkpoint;
    bool report;
    bool withhold_http;
    struct slice unknown;
};

struct root_settings *contract_test_settings(void);
bool contract_test_advance(struct contract_test *t, double by, struct slice *error);
bool contract_test_send_reply(struct contract_test *t, struct test_send_reply answer, bool releasing,
                              struct slice *error);
bool contract_test_stored(struct root_settings *settings, const struct plan *plan,
                          const struct test_steps_step *step, struct slice *error);
void contract_test_fetch_reload(struct contract_test *t);
void contract_test_stream_reload(struct contract_test *t);
bool contract_test_viewport_launch(struct contract_test *t, struct test_steps_step_list launch, struct slice *error);
bool contract_test_preference_step(struct contract_test *t, const struct test_steps_step *step, struct slice *error);
bool contract_test_viewport_step(struct contract_test *t, const struct test_steps_step *step, struct slice *error);
bool contract_test_layout_prepare(struct contract_test *t, struct core_plan_links *links,
                                  struct unlaid_list *unlaid, struct slice *error);
bool session_model_admit(const struct plan *plan, const struct source_map *map,
                         struct core_plan_links links, struct slice *reason, struct slice *error);
struct slice contract_test_host_requirement(const struct test_decl *test, struct syntax_span *span);
bool contract_test_verify_load(struct slice app, const struct plan *plan, const struct source_map *map,
                               struct ast_file *out, struct slice *streams, bool *present,
                               struct slice *error);
bool contract_test_run(struct plan *plan, struct source_map *map, const struct compiled_collection *source,
                       struct slice streams, const struct ast_file *file,
                       const struct test_decl *test, struct contract_test_result *result,
                       struct syntax_span *span, struct slice *error);
int contract_test_cli(int argc, char **argv);
struct scene_metrics contract_test_measure(void *, const struct text_measure_request *request);
bool contract_test_layout(struct contract_test *t, const struct test_steps_step *step, struct slice *error);
bool contract_test_state(struct contract_test *t, const struct test_steps_step *step, struct slice *error);
bool contract_test_until(struct contract_test *t, struct slice arg, struct slice *error);
bool contract_test_data_turn(struct contract_test *t, struct slice *error);
bool contract_test_tree(struct contract_test *t, const struct test_steps_step *step, struct slice *error);
bool contract_test_drag(struct contract_test *t, const struct test_steps_step *step, struct slice *error);
bool contract_test_fetch_step(struct contract_test *t, const struct test_steps_step *step, struct slice *error);
bool contract_test_fetch_pump(struct contract_test *t, struct api_work_data_capability_list work,
                              bool *changed, struct slice *error);
void contract_test_script_fetch(struct contract_test *t, struct api_work_data_capability work,
                                uint64_t actor_request, struct api_reply *reply,
                                bool *matched, bool *held);
bool contract_test_script_release(struct contract_test *t, const struct data_capability *cap,
                                  const struct api_reply *reply, struct slice *error);
void contract_test_fetch_stream(struct contract_test *t, struct api_work_data_capability request);
void contract_test_fetch_input(struct contract_test *t);
bool contract_test_fetch_finish(struct contract_test *t, struct slice *error);
#endif
