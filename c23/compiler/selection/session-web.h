// session/web/src/{lib,build}.rs: the web host carrier over the browser helper
#ifndef EXACT_SELECTION_SESSION_WEB_H
#define EXACT_SELECTION_SESSION_WEB_H
#include "session-hosts.h"

struct session_web;

bool session_web_launch(struct session_host *host, struct slice app, struct slice dir,
                        struct slice session_id, struct slice *error);
bool session_web_exchange(struct session_host *host, const struct json *record,
                          struct json *answer, enum session_host_disposition *disposition,
                          struct slice *error);
bool session_web_build(struct session_host *host, struct json *build_record);
bool session_web_select(struct session_host *host, const struct json *select_node,
                        struct json *answer, struct slice *error);
bool session_web_position(struct session_host *host, bool selection, struct json *reopened,
                          struct slice *error);
struct slice session_web_source_revision(struct session_host *host);
struct slice session_web_design_revision(struct session_host *host);
bool session_web_begin_replay(struct session_host *host, struct slice *error);
bool session_web_finish_replay(struct session_host *host, bool accept, struct slice *error);
void session_web_close(struct session_host *host);
struct slice session_host_revision_of(struct slice design, struct slice source);
struct slice session_web_design_file(struct session_host *host);
struct slice session_web_design_text(struct session_host *host);
struct slice session_web_source_text(struct session_host *host);

struct web_edit_result {
    bool edited;
    struct json answer;
    struct json diff;
    struct slice design;
};
bool session_web_edit_token(struct session_host *host, const struct json *record,
                            struct web_edit_result *out, struct slice *error);
bool session_web_undo_token(struct session_host *host, const struct json *record,
                            struct slice before_design, struct web_edit_result *out,
                            struct slice *error);
bool session_web_apply_edit(struct session_host *host, const struct json *record,
                            struct slice file, struct slice new_text,
                            struct web_edit_result *out, struct slice *error);
bool session_web_style_edit(struct session_host *host, struct json record, struct slice file,
                            struct slice after_text, struct web_edit_result *out,
                            struct slice *error);
bool session_web_undo_file(struct session_host *host, const struct json *record, struct slice file,
                           struct slice before_text, struct web_edit_result *out,
                           struct slice *error);

#endif
