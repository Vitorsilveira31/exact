// The `{:?}` text of types of motion.h, which includes this.
void easing_error_debug(struct builder *b, enum easing_error x);
void spring_error_debug(struct builder *b, struct spring_error x);
void transition_error_debug(struct builder *b, struct transition_error x);
void engine_error_debug(struct builder *b, const struct engine_error *x);
