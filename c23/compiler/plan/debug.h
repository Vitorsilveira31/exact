// The `{:?}` text of types of plan.h, which includes this.
void event_kind_debug(struct builder *b, enum event_kind x);
void region_kind_debug(struct builder *b, enum region_kind x);
void code_error_debug(struct builder *b, const struct code_error *x);
void plan_error_debug(struct builder *b, const struct plan_error *x);
void collection_refusal_debug(struct builder *b, const struct collection_refusal *x);
void collection_error_debug(struct builder *b, const struct collection_error *x);
