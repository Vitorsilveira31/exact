// cli/src/static_web.rs
#ifndef COMPILER_WEB_CLI_H
#define COMPILER_WEB_CLI_H
#include "publish.h"

int web_cli(int argc, char **argv);
int web_check_site(struct slice entry, struct compile_session *session, struct json_list *findings);
int web_cli_site(struct slice contract, struct slice directory, bool record, bool report, bool game,
                 bool development);
#endif
