// Copies, equality and order of the types of filesystem.h, which includes this.
struct directory directory_clone(const struct directory *x);
bool directory_equal(const struct directory *a, const struct directory *b);
int directory_compare(const struct directory *a, const struct directory *b);
