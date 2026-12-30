#ifndef COMPILER_WEB_PAGE_DATA_H
#define COMPILER_WEB_PAGE_DATA_H
#include "projection.h"

// Select the resources and writes reached by the current document's view.
bool web_page_data(struct web_projection *context, struct slice *error);
#endif
