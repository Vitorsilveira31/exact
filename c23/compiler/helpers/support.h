// Copies, equality and order of the types of helpers.h, which includes this.
struct drags_refusal drags_refusal_clone(const struct drags_refusal *x);
bool drags_refusal_equal(const struct drags_refusal *a, const struct drags_refusal *b);
int drags_refusal_compare(const struct drags_refusal *a, const struct drags_refusal *b);
struct uses_uses uses_uses_clone(struct uses_uses x);
bool uses_uses_equal(struct uses_uses a, struct uses_uses b);
int uses_uses_compare(struct uses_uses a, struct uses_uses b);
struct drags_refusal_list drags_refusal_list_clone(struct drags_refusal_list x);
bool drags_refusal_list_equal(struct drags_refusal_list a, struct drags_refusal_list b);
int drags_refusal_list_compare(struct drags_refusal_list a, struct drags_refusal_list b);
struct capability_x37 capability_x37_clone(const struct capability_x37 *x);
bool capability_x37_equal(const struct capability_x37 *a, const struct capability_x37 *b);
int capability_x37_compare(const struct capability_x37 *a, const struct capability_x37 *b);
struct capability_list capability_list_clone(struct capability_list x);
bool capability_list_equal(struct capability_list a, struct capability_list b);
int capability_list_compare(struct capability_list a, struct capability_list b);
