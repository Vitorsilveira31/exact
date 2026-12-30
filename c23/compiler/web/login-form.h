// web/src/control/submit.rs
#ifndef COMPILER_WEB_LOGIN_FORM_H
#define COMPILER_WEB_LOGIN_FORM_H
#include "projection.h"

struct slice web_login_field(struct web_projection *context, uint32_t site, bool area, bool submit);
void web_login_guard(struct builder *out, bool embed);
#endif
