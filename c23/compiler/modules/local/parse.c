// modules/schema/src/local/parse.rs
#include "../modules.h"

static bool parse_stream_mode(struct slice s, struct stream_contract *out, struct slice *error);
static bool parse_view_member(struct view_decl *view, struct slice text, struct slice_json_map *defaults,
                              struct slice *out, struct slice *error);

// The text before and after the last whitespace character, as `rsplit_once(char::is_whitespace)`.
static bool last_whitespace_split(struct slice a, struct slice *before, struct slice *after) {
    bool found = false;
    uint32_t start = 0, end = 0;
    for (uint32_t i = 0; i < a.length;) {
        uint32_t at = i, code = next_code_point(a, &i);
        if (is_whitespace(code)) {
            found = true;
            start = at;
            end = i;
        }
    }
    if (found) {
        *before = slice_to(a, start);
        *after = slice_from(a, end);
    }
    return found;
}

// The message of an error on line `i` (zero-based), numbered from one.
static struct slice line_error(uint32_t i, struct slice message) {
    return format("line {}: {}", i + 1, message);
}

// parse.rs:6-43
bool parse_ty(const struct type_expr *expr, struct type_ref *out, struct slice *error) {
    switch (expr->kind) {
    case TYPE_EXPR_NAMED: {
        struct slice name = expr->named.name;
        if (slice_in(name, "bool", "boolean"))
            *out = (struct type_ref){.kind = TYPE_REF_BOOL};
        else if (slice_is(name, "string"))
            *out = (struct type_ref){.kind = TYPE_REF_STRING};
        else if (slice_is(name, "bytes"))
            *out = (struct type_ref){.kind = TYPE_REF_BYTES};
        else if (slice_is(name, "number"))
            *out = (struct type_ref){.kind = TYPE_REF_FLOAT};
        else if (slice_is(name, "int"))
            *out = (struct type_ref){.kind = TYPE_REF_INT};
        else
            *out = (struct type_ref){.kind = TYPE_REF_NAMED, .named = {.name = name}};
        return true;
    }
    case TYPE_EXPR_ID:
        if (expr->id.carrier == ID_CARRIER_NUMBER) {
            *error = format("local modules require string IDs. Use `Id<{}>`", expr->id.entity);
            return false;
        }
        *out = (struct type_ref){.kind = TYPE_REF_ID, .id = {.entity = expr->id.entity}};
        return true;
    case TYPE_EXPR_OPTION: {
        struct type_ref item;
        if (!parse_ty(expr->option.item, &item, error))
            return false;
        *out = (struct type_ref){.kind = TYPE_REF_OPTION, .option = {.inner = BOX(item)}};
        return true;
    }
    case TYPE_EXPR_LIST: {
        struct type_ref item;
        if (!parse_ty(expr->list.item, &item, error))
            return false;
        *out = (struct type_ref){.kind = TYPE_REF_LIST, .list = {.item = BOX(item)}};
        return true;
    }
    case TYPE_EXPR_BOUNDED_LIST: {
        struct type_ref item;
        if (!parse_ty(expr->bounded_list.item, &item, error))
            return false;
        struct u32_option max_len = {true, expr->bounded_list.maximum};
        *out = (struct type_ref){.kind = TYPE_REF_LIST, .list = {.item = BOX(item), .max_len = max_len}};
        return true;
    }
    default:
        *error = TEXT("expected a scalar, named record, list or option");
        return false;
    }
}

// parse.rs:45-52
bool parse_field(const struct ast_field *f, struct field_decl *out, struct slice *error) {
    struct type_ref ty;
    if (!parse_ty(&f->ty, &ty, error))
        return false;
    *out = (struct field_decl){.name = f->name, .ty = ty};
    return true;
}

// parse.rs:54-74
bool parse_fields(struct slice text, struct field_decl_list *out, struct slice *error) {
    if (slice_trim(text).length == 0) {
        *out = (struct field_decl_list){};
        return true;
    }
    struct slice src = format("type Arguments = {{ {} }}\n", text);
    struct ast_file parsed;
    struct syntax_error parse_error;
    if (!parser_parse(src, &parsed, &parse_error)) {
        *error = parse_error.message;
        return false;
    }
    if (parsed.shapes.count != 1) {
        *error = TEXT("expected a field list");
        return false;
    }
    struct ast_shape_decl *shape = &parsed.shapes.at[0];
    struct slice_set names = {};
    struct field_decl_list fields = {};
    EACH (f, shape->fields) {
        if (!slice_set_add(&names, f->name)) {
            *error = format("duplicate argument {}", f->name);
            return false;
        }
        struct field_decl decl;
        if (!parse_field(f, &decl, error))
            return false;
        PUSH(&fields, decl);
    }
    *out = fields;
    return true;
}

// parse.rs:76-82
bool parse_single(struct slice text, struct field_decl *out, struct slice *error) {
    struct field_decl_list list;
    if (!parse_fields(text, &list, error))
        return false;
    if (list.count != 1) {
        *error = TEXT("expected one field");
        return false;
    }
    *out = list.at[0];
    return true;
}

// parse.rs:84-90
bool parse_result(struct slice text, struct type_ref *out, struct slice *error) {
    if (slice_is(text, "unit")) {
        *out = modules_unit();
        return true;
    }
    struct field_decl field;
    if (!parse_single(format("result: {}", text), &field, error))
        return false;
    *out = field.ty;
    return true;
}

// parse.rs:92-101
bool parse_signature(struct slice text, struct slice_field_decl_list_slice_triple *out, struct slice *error) {
    struct slice name, rest, args, end;
    if (!slice_split_once(text, TEXT("("), &name, &rest)) {
        *error = TEXT("expected name(arguments)");
        return false;
    }
    if (!slice_split_once(rest, TEXT(")"), &args, &end)) {
        *error = TEXT("missing closing parenthesis");
        return false;
    }
    if (!modules_is_ident(name)) {
        *error = format(
            "invalid name {:?}. Use an identifier starting with an ASCII letter, such as `readItem`", name);
        return false;
    }
    struct field_decl_list fields;
    if (!parse_fields(args, &fields, error))
        return false;
    *out = (struct slice_field_decl_list_slice_triple){name, fields, slice_trim(end)};
    return true;
}

// parse.rs:103-121
static bool parse_stream_mode(struct slice s, struct stream_contract *out, struct slice *error) {
    if (slice_is(s, "latest-value")) {
        *out =
            (struct stream_contract){.kind = STREAM_CONTRACT_LATEST_VALUE, .latest_value = {.window_ms = 16}};
        return true;
    }
    struct slice rest, mode, cap;
    if (!slice_strip_suffix(s, TEXT(")"), &rest) || !slice_split_once(rest, TEXT("("), &mode, &cap)) {
        *error = TEXT("a stream needs latest-value, lossless(n) or loss-tolerant(n)");
        return false;
    }
    uint32_t capacity;
    if (!slice_u32(cap, &capacity) || capacity == 0) {
        *error = TEXT("a stream needs positive capacity");
        return false;
    }
    if (slice_is(mode, "lossless")) {
        *out = (struct stream_contract){.kind = STREAM_CONTRACT_LOSSLESS, .lossless = {.capacity = capacity}};
        return true;
    }
    if (slice_is(mode, "loss-tolerant")) {
        *out = (struct stream_contract){.kind = STREAM_CONTRACT_LOSS_TOLERANT,
                                        .loss_tolerant = {.capacity = capacity}};
        return true;
    }
    *error = TEXT("unknown stream policy");
    return false;
}

// parse.rs:123-203
static bool parse_view_member(struct view_decl *view, struct slice text, struct slice_json_map *defaults,
                              struct slice *out, struct slice *error) {
    struct slice kind, raw;
    if (!slice_split_once(text, TEXT(" "), &kind, &raw)) {
        *error = TEXT("expected prop, event or command");
        return false;
    }
    if (slice_is(kind, "prop")) {
        struct slice field = raw, literal = {};
        bool has_default = slice_split_once(raw, TEXT("="), &field, &literal);
        struct field_decl prop;
        if (!parse_single(slice_trim(field), &prop, error))
            return false;
        if (has_default) {
            struct json value;
            struct slice json_error;
            if (!json_parse(slice_trim(literal), &value, &json_error)) {
                *error = format("invalid default: {}", json_error);
                return false;
            }
            int64_t whole;
            double number;
            bool valid;
            switch (prop.ty.kind) {
            case TYPE_REF_STRING:
            case TYPE_REF_ID:
                valid = value.kind == JSON_STRING;
                break;
            case TYPE_REF_INT:
                valid = json_is_i64(&value, &whole);
                break;
            case TYPE_REF_FLOAT:
                valid = json_is_f64(&value, &number);
                break;
            case TYPE_REF_BOOL:
                valid = value.kind == JSON_BOOL;
                break;
            case TYPE_REF_OPTION:
                valid = value.kind == JSON_NULL;
                break;
            default:
                valid = false;
                break;
            }
            if (!valid) {
                *error = format("default has wrong type for {}", prop.name);
                return false;
            }
            slice_json_map_put(defaults, prop.name, value);
            prop.optional = true;
        }
        struct slice n = prop.name;
        PUSH(&view->props, prop);
        *out = n;
        return true;
    }
    if (slice_is(kind, "event")) {
        struct slice_field_decl_list_slice_triple sig;
        if (!parse_signature(raw, &sig, error))
            return false;
        if (sig.second.count > 1 || sig.third.length) {
            *error = TEXT("an event takes zero or one payload");
            return false;
        }
        struct field_decl *arg = POP(&sig.second);
        struct type_ref payload = arg ? arg->ty : modules_unit();
        PUSH(&view->events, ((struct view_event_decl){.name = sig.first, .payload = payload}));
        *out = sig.first;
        return true;
    }
    if (slice_is(kind, "command")) {
        struct slice_field_decl_list_slice_triple sig;
        if (!parse_signature(raw, &sig, error))
            return false;
        struct type_ref result = modules_unit();
        struct slice end = sig.third;
        struct slice answer;
        if (slice_strip_prefix(end, TEXT("->"), &answer)) {
            struct slice before, after;
            bool split = last_whitespace_split(slice_trim(answer), &before, &after);
            if (split && slice_is(after, "once") && !slice_is(slice_trim(before), "unit")) {
                if (!parse_result(slice_trim(before), &result, error))
                    return false;
                end = TEXT("once");
            } else if (split && slice_is(slice_trim(before), "unit")) {
                *error = format("omit `-> unit`: command {}(…) once", sig.first);
                return false;
            } else {
                *error =
                    format("a command that answers runs once. Write `command {}(…) -> Type once`", sig.first);
                return false;
            }
        }
        enum view_replay_policy replay;
        if (slice_is(end, "once"))
            replay = VIEW_REPLAY_POLICY_ONCE;
        else if (slice_is(end, "replay-safe"))
            replay = VIEW_REPLAY_POLICY_REPLAY_SAFE;
        else if (slice_is(end, "coalesce-latest"))
            replay = VIEW_REPLAY_POLICY_COALESCE_LATEST;
        else {
            *error = TEXT("expected once, replay-safe or coalesce-latest");
            return false;
        }
        PUSH(&view->commands,
             ((struct view_command_decl){
                 .name = sig.first, .args = sig.second, .result = result, .replay = replay}));
        *out = sig.first;
        return true;
    }
    *error = format("unknown view member {}", kind);
    return false;
}

// parse.rs:205-302
bool parse_member(struct module_schema *schema, struct slice line, struct slice_option *out,
                  struct slice *error) {
    struct slice kind, text;
    if (!slice_split_once(line, TEXT(" "), &kind, &text)) {
        *error = TEXT("expected a module member with a name");
        return false;
    }
    struct slice name = {};
    if (slice_in(kind, "async", "present", "read")) {
        struct slice_field_decl_list_slice_triple sig;
        if (!parse_signature(text, &sig, error))
            return false;
        struct slice ret;
        if (!slice_strip_prefix(sig.third, TEXT("->"), &ret)) {
            *error = TEXT("expected -> and a result type");
            return false;
        }
        struct type_ref result;
        if (!parse_result(slice_trim(ret), &result, error))
            return false;
        bool main = slice_is(kind, "present");
        struct operation_decl op = operation_decl_reading(sig.first, TEXT("core"), sig.second, result);
        op.affinity = main ? EXECUTION_AFFINITY_MAIN : EXECUTION_AFFINITY_POOL;
        op.requires_foreground = main;
        op.read_only = slice_is(kind, "read");
        op.requires_user_activation = main;
        PUSH(&schema->operations, op);
        name = sig.first;
    } else if (slice_is(kind, "stream")) {
        struct slice decl, mode;
        if (!slice_rsplit_once(text, TEXT(" "), &decl, &mode)) {
            *error = TEXT("stream needs a delivery policy");
            return false;
        }
        struct field_decl field;
        struct field_decl_list args = {};
        if (slice_contains(decl, TEXT("("))) {
            struct slice_field_decl_list_slice_triple sig;
            if (!parse_signature(decl, &sig, error))
                return false;
            struct slice item;
            if (!slice_strip_prefix(sig.third, TEXT(":"), &item)) {
                *error = TEXT("expected : and a stream item type");
                return false;
            }
            if (sig.second.count == 0) {
                *error = format("omit () for a parameterless stream: stream {}:{} {}", sig.first, item, mode);
                return false;
            }
            if (!parse_single(format("{}:{}", sig.first, item), &field, error))
                return false;
            args = sig.second;
        } else if (!parse_single(decl, &field, error)) {
            return false;
        }
        struct stream_contract contract;
        if (!parse_stream_mode(mode, &contract, error))
            return false;
        PUSH(&schema->streams, ((struct stream_decl){
                                   .name = field.name,
                                   .slice = TEXT("core"),
                                   .args = args,
                                   .item = field.ty,
                                   .contract = contract,
                               }));
        *out = (struct slice_option){true, field.name};
        return true;
    } else if (slice_is(kind, "value")) {
        struct field_decl f;
        if (!parse_single(text, &f, error))
            return false;
        PUSH(&schema->published_values,
             ((struct published_value_decl){.name = f.name, .slice = TEXT("core"), .ty = f.ty}));
        *out = (struct slice_option){true, f.name};
        return true;
    } else if (slice_is(kind, "view")) {
        struct slice tag;
        if (!slice_strip_suffix(text, TEXT(":"), &tag)) {
            *error = TEXT("expected view tag-name:");
            return false;
        }
        if (!modules_is_slug(tag) || !slice_contains(tag, TEXT("-"))) {
            *error = TEXT("view tags must be hyphenated slugs");
            return false;
        }
        PUSH(&schema->views, ((struct view_decl){.name = tag, .slice = TEXT("core")}));
        name = tag;
    } else if (slice_is(kind, "requires")) {
        if (slice_equal(text, APPLE_PUSH)) {
            *error = NO_PUSH;
            return false;
        }
        bool pieces_ok = true;
        EACH (piece, slice_split(text, TEXT("."))) {
            if (!modules_is_slug(*piece) && !modules_is_ident(*piece)) {
                pieces_ok = false;
                break;
            }
        }
        if (!install_group_id(text).some && (text.length == 0 || !pieces_ok)) {
            *error = TEXT("expected a capability name");
            return false;
        }
        PUSH(&schema->slices.at[0].grants,
             ((struct grant_spec){.kind = GRANT_SPEC_CAPABILITY, .capability = {.name = text}}));
        *out = (struct slice_option){};
        return true;
    } else {
        *error = format("unknown module member {}", kind);
        return false;
    }
    *out = (struct slice_option){true, name};
    return true;
}

// parse.rs:304-402
bool parse_read(struct slice text, struct slice id, struct local_interface_use_decl_list_pair *out,
                struct slice *error) {
    struct slice_list lines = slice_lines(text);
    bool found = false;
    uint32_t start = 0;
    for (uint32_t i = 0; i < lines.count; i++) {
        if (slice_equal(slice_trim_end(lines.at[i]), TEXT("module:"))) {
            found = true;
            start = i;
            break;
        }
    }
    if (!found) {
        *error = TEXT("expected a module: block");
        return false;
    }
    struct slice prefix = format("{}\n", slice_join(SUBLIST(lines, 0, start), TEXT("\n")));
    for (uint32_t i = 0; i < start; i++) {
        struct slice line = lines.at[i];
        if (!(line.length == 0 || slice_starts(line, TEXT(" ")) || slice_starts(line, TEXT("}"))
              || slice_starts(line, TEXT("type ")) || slice_starts(line, TEXT("use "))
              || slice_starts(line, TEXT("//")))) {
            *error = format("line {}: expected a type or use declaration", i + 1);
            return false;
        }
    }
    struct ast_file header;
    struct syntax_error header_error;
    if (!parser_parse(prefix, &header, &header_error)) {
        *error = format("line {}: {}", header_error.span.line, header_error.message);
        return false;
    }
    struct module_schema schema = {
        .package_id = id,
        .kind = MODULES_MODULE_KIND_APP_LOCAL,
        .version = TEXT("1"),
    };
    PUSH(&schema.slices,
         ((struct slice_decl){
             .name = TEXT("core"),
             .link_unit = format("local_{}", slice_replace(slice_from(id, 6), TEXT("-"), TEXT("_"))),
         }));
    PUSH(&schema.providers, ((struct provider_decl){.name = TEXT("default")}));
    EACH (s, header.shapes) {
        struct field_decl_list fields = {};
        EACH (f, s->fields) {
            struct field_decl decl;
            if (!parse_field(f, &decl, error))
                return false;
            PUSH(&fields, decl);
        }
        PUSH(&schema.shapes, ((struct modules_shape_decl){.name = s->name, .fields = fields}));
    }
    struct slice_slice_json_map_map defaults = {};
    struct u32_option push_line = {};
    struct slice_set names = {};
    bool in_view = false;
    uint32_t next = start + 1;
    while (next < lines.count) {
        uint32_t i = next;
        struct slice line = slice_trim_end(lines.at[next++]);
        if (line.length == 0 || slice_starts(slice_trim_start(line), TEXT("//")))
            continue;
        // A prop has no argument list, and its default can hold a parenthesis.
        bool listed = !slice_starts(slice_trim_start(line), TEXT("prop "));
        while (listed && slice_count(line, TEXT("(")) > slice_count(line, TEXT(")"))) {
            if (next >= lines.count)
                break;
            struct slice continued = lines.at[next++];
            if (!slice_starts(slice_trim_start(continued), TEXT("//")))
                line = format("{} {}", line, slice_trim(continued));
        }
        uint32_t indent = line.length - slice_trim_start(line).length;
        struct slice_list words = slice_split_whitespace(line);
        if (words.count >= 2 && (slice_is(words.at[0], "type") || slice_is(words.at[0], "use"))) {
            *error = line_error(i, format("write `{} {}` above `module:`, at the start of its line",
                                          words.at[0], words.at[1]));
            return false;
        }
        struct slice member_error;
        if (indent == 4 && in_view) {
            struct view_decl *v = LAST(schema.views);
            struct slice_json_map *map = slice_slice_json_map_map_entry(&defaults, v->name, nullptr);
            struct slice view_member;
            if (!parse_view_member(v, slice_trim_start(line), map, &view_member, &member_error)) {
                *error = line_error(i, member_error);
                return false;
            }
            if (!slice_set_add(&names, format("{}.{}", v->name, view_member))) {
                *error = line_error(i, format("duplicate view member {}", view_member));
                return false;
            }
        } else if (indent == 2) {
            struct slice text_line = slice_trim_start(line);
            in_view = slice_starts(text_line, TEXT("view "));
            if (slice_equal(text_line, PUSH_REQUIREMENT))
                push_line = (struct u32_option){true, i + 1};
            struct slice_option exported;
            if (!parse_member(&schema, text_line, &exported, &member_error)) {
                *error = line_error(i, member_error);
                return false;
            }
            if (exported.some && !slice_set_add(&names, exported.value)) {
                *error = line_error(i, format("duplicate export {}", exported.value));
                return false;
            }
        } else {
            *error = line_error(i, TEXT("incorrect module indentation"));
            return false;
        }
    }
    if (names.count == 0) {
        *error = TEXT("module has no exports");
        return false;
    }
    struct local_interface iface = {.schema = schema, .defaults = defaults, .push_line = push_line};
    *out = (struct local_interface_use_decl_list_pair){iface, header.uses};
    return true;
}
