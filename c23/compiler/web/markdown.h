#ifndef COMPILER_WEB_MARKDOWN_H
#define COMPILER_WEB_MARKDOWN_H
#include "projection.h"

struct web_markdown_row {
    uint32_t site, region;
    struct slice resource;
    bool extended;
};
LIST(web_markdown_rows, struct web_markdown_row);

bool web_markdown_inspect(struct web_projection *context, struct web_markdown_rows *rows,
                          struct json_list *findings, struct slice *error);
bool web_markdown_answers(struct web_projection *context, struct web_markdown_rows rows,
                          struct json_list *findings, struct slice *error);
bool web_atom_declarations(struct web_projection *context, uint32_t site, struct slice kinds,
                           struct slice *error);
bool web_markdown(struct web_projection *context, uint32_t site, struct slice source, struct slice kinds,
                  struct slice faces, struct slice *error);
void web_markdown_css(struct builder *out, const struct web_page *page);
void web_markdown_atoms_css(struct builder *out, const struct web_page *page);
bool web_markdown_aligned(const struct plan *plan, uint32_t site);
bool web_markdown_preview(const struct plan *plan, uint32_t site);
struct slice web_markdown_ink(const struct plan *plan);
bool web_reader_option(const struct web_projection *context, bool *enabled, struct slice *error);
bool web_reader_site(struct web_projection *context, uint32_t site, struct slice *error);
bool web_atom_binding(struct web_projection *context, uint32_t site, uint32_t node, struct slice guard,
                      struct builder *values, struct builder *updates,
                      bool (*depends)(struct web_projection *, struct plan_code, bool), bool *active,
                      struct slice *error);
bool web_reader_runtime(struct web_projection *context, struct builder *script, struct slice *error);
#endif
