// Copies, equality and order of the types of filesystem.h.
#include "filesystem.h"

struct directory directory_clone(const struct directory *x) {
    return *x;
}
bool directory_equal(const struct directory *a, const struct directory *b) {
    return a->value == b->value;
}
int directory_compare(const struct directory *a, const struct directory *b) {
    return (a->value > b->value) - (a->value < b->value);
}
