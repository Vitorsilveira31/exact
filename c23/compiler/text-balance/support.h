// Copies, equality and order of the types of text-balance.h, which includes this.
struct text_balance_balance text_balance_balance_clone(const struct text_balance_balance *x);
bool text_balance_balance_equal(const struct text_balance_balance *a, const struct text_balance_balance *b);
int text_balance_balance_compare(const struct text_balance_balance *a, const struct text_balance_balance *b);
struct balance_search text_balance_balance_as_balance_search(const struct text_balance_balance *self);
