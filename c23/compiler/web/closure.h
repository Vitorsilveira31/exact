#ifndef EXACT_WEB_CLOSURE_H
#define EXACT_WEB_CLOSURE_H
#include "projection.h"

void web_closure_begin(struct web_projection *context);
void web_closure_site(struct web_projection *context, uint32_t site);
void web_closure_prop(struct web_projection *context, uint32_t site, enum generated_prop_id id);
void web_closure_style(struct web_projection *context, uint32_t site, enum generated_style_id id);
void web_closure_writer(struct web_projection *context, const struct bindings_row *binding);
void web_closure_script(struct web_projection *context);
void web_closure_page(struct web_projection *context);
void web_closure_finish(struct web_projection *context);
#endif
