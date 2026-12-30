#ifndef COMPILER_WEB_VECTOR_H
#define COMPILER_WEB_VECTOR_H
#include "../schema/schema.h"

bool web_filter_tag(struct slice_option primitive, struct slice *tag, struct slice *error);
struct slice web_vector_attribute(struct slice tag, enum generated_prop_id id);
#endif
