// Copies, equality and order of the types of core-http.h.
#include "core-http.h"

struct core_http_json_json_u8_list core_http_json_json_u8_list_clone(const struct core_http_json_json_u8_list *x) {
    struct core_http_json_json_u8_list copy = *x;
    copy.input = u8_list_list_clone(copy.input);
    return copy;
}
bool core_http_json_json_u8_list_equal(const struct core_http_json_json_u8_list *a, const struct core_http_json_json_u8_list *b) {
    return u8_list_list_equal(a->input, b->input) && a->token_limit == b->token_limit;
}
int core_http_json_json_u8_list_compare(const struct core_http_json_json_u8_list *a, const struct core_http_json_json_u8_list *b) {
    int order = u8_list_list_compare(a->input, b->input);
    return order ? order : (a->token_limit > b->token_limit) - (a->token_limit < b->token_limit);
}
