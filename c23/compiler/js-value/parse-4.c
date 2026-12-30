// js/value/src/parse.rs
#include "js-value.h"

// parse.rs:89-94
bool js_value_parse_parse(struct u8_list bytes, struct js_value_json_json *out,
                          struct js_value_parse_error *error) {
    struct parse_parser parser = parse_parser_new(bytes);
    struct js_value_json_json value = {};
    TRY(parse_parser_value_parse_tree(&parser, (struct parse_tree){}, &value, error));
    TRY(parse_parser_end(&parser, error));
    *out = value;
    return true;
}
