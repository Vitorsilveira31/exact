// session/api/src/lib.rs and engine/api/src/lib.rs wire records
#ifndef EXACT_SELECTION_SESSION_WIRE_H
#define EXACT_SELECTION_SESSION_WIRE_H
#include "../core-engine/core-engine.h"

// One released unit of work, as the session keeps it (Work<CapabilityInfo>).
struct session_seen {
    struct capability_info capability;
    struct slice target;
    struct slice method;
    struct slice url;
    struct slice_slice_pair_list headers;
    struct u8_list body;
    bool forced;
    bool cacheable;
};
LIST(session_seen_list, struct session_seen);

struct slice_list_option session_json_texts_option(const struct json *value);

struct json session_json_capability(struct capability_info info);
bool session_json_capability_read(const struct json *value, struct capability_info *out,
                                  struct slice *error);
const char *session_verdict_name(enum verdict verdict);
struct json session_json_verdict(enum verdict verdict);
bool session_verdict_read(struct slice name, enum verdict *out);
struct json session_json_work(struct session_seen seen);
struct json session_json_bytes(struct u8_list bytes);
struct json session_json_measure(struct slice text);
bool session_json_event_read(const struct json *value, struct api_event *out, struct slice *error);
struct json session_json_event(const struct api_event *event);
bool session_json_question_read(const struct json *value, struct api_question *out, struct slice *error);
struct json session_json_answered(const struct answered *answer);
bool session_json_reply_read(const struct json *value, struct api_reply *out, struct slice *error);
struct json session_json_reply(const struct api_reply *reply);
bool session_json_acknowledgement_read(const struct json *value, struct acknowledgement *out,
                                       struct slice *error);
struct json session_json_acknowledgement(struct acknowledgement ack);
bool session_json_viewport_read(const struct json *value, struct api_viewport *out, struct slice *error);
struct json session_json_turns(struct api_turn_list turns);
struct json session_json_turn(const struct api_turn *turn);
struct json session_json_cause(const struct api_cause *cause);
struct json session_json_commit(enum verdict verdict, struct slice refusal);
struct json session_json_site(const struct api_site *site);
struct json session_json_selection_unselected(void);
#endif
