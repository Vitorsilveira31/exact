// Internal surface shared by session-hosts.c, session-host-journal.c and session-host-waits.c
#ifndef EXACT_SELECTION_SESSION_HOST_INTERNAL_H
#define EXACT_SELECTION_SESSION_HOST_INTERNAL_H
#include "session-hosts.h"

bool name_is_carrier(struct slice base);
struct slice carrier_of(struct slice name);
struct session_host *find_host(struct session_hosts *hosts, struct slice name);
bool same_capability(const struct json *a, const struct json *b);
const struct json *answer_ok(const struct json *answer);
bool sent_admits(const struct session_sent *sent, const struct json *ok);
struct json json_record_name(struct slice name);
struct slice checkpoint_of_host(struct session_hosts *hosts, struct slice name);
void debug_json_string(struct builder *out, const struct json *value);
struct slice record_name(struct json record);
struct slice record_debug(const struct json *record);
struct slice debug_vec_ints(const struct json *values);
struct slice debug_texts(const struct json *values);
bool hosts_get(struct session_hosts *hosts, struct slice name, struct session_host **out,
               struct session_refused *refused);
bool host_reached(struct session_hosts *hosts, struct session_host *host,
                  struct session_reached *out, struct slice *error);
struct json send_simple(struct session_hosts *hosts, struct session_host *host,
                        const struct json *record);
const struct json *answer_err(const struct json *answer);
bool capability_ticket(const struct json *cap, uint64_t *ticket);
bool hosts_reopen(struct session_hosts *hosts, struct slice name, struct slice id,
                  struct json *answer, struct session_refused *refused, struct slice *checkpoint);
void remember_work(struct session_host *host, const struct json *work);
uint64_t publish_sent(struct session_host *host, struct session_sent sent, uint32_t reached);
bool hosts_selection(struct session_hosts *hosts, struct slice host, const struct json *query,
                     struct json *answer, struct session_refused *refused);
bool hosts_edit_token(struct session_hosts *hosts, struct slice host, const struct json *record,
                      struct json *answer, struct session_refused *refused);
bool hosts_undo(struct session_hosts *hosts, struct slice host, struct slice expect,
                struct json *answer, struct session_refused *refused);
bool hosts_edit_style(struct session_hosts *hosts, struct slice host, struct slice test_id,
                      struct slice property, struct slice value, bool remove,
                      struct json *answer, struct session_refused *refused);

#endif
