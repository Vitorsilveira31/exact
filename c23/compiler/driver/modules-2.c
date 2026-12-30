// contract/cli/src/modules.rs
#include "driver.h"

static struct syntax_span_slice_pair_option modules_schema_bound(const struct expr *value,
                                                                 const struct json *wire,
                                                                 const struct json *shapes);
static struct slice_option modules_schema_text_bound(size_t bytes, const struct json *wire);

// The substitute of `m` as JSON; null when it does not parse.
static struct json modules_substitute(const struct module_decl *m) {
    struct json sub = {};
    struct slice parse_error;
    if (!json_parse(m->substitute, &sub, &parse_error))
        return (struct json){};
    return sub;
}

// Whether the JSON array `list` holds the text `name`.
static bool modules_names_has(const struct json *list, struct slice name) {
    struct json_list *items = json_is_array(list);
    if (!items)
        return false;
    EACH (item, *items) {
        struct slice text;
        if (json_is_text(item, &text) && slice_equal(text, name))
            return true;
    }
    return false;
}

// serde's `as_f64`: any number.
static bool modules_as_f64(const struct json *x, double *out) {
    uint64_t whole;
    int64_t negative;
    if (json_is_f64(x, out))
        return true;
    if (json_is_u64(x, &whole)) {
        *out = (double)whole;
        return true;
    }
    if (json_is_i64(x, &negative)) {
        *out = (double)negative;
        return true;
    }
    return false;
}

// serde's `as_i64`: a whole number that fits.
static bool modules_as_i64(const struct json *x, int64_t *out) {
    uint64_t whole;
    if (json_is_i64(x, out))
        return true;
    if (!json_is_u64(x, &whole) || whole > INT64_MAX)
        return false;
    *out = (int64_t)whole;
    return true;
}

// Rust's `partial_cmp` of `n` with a limit of the wire: -1, 0 or 1; 2 when the limit is absent or
// not a number of the kind compared.
static int modules_compare_limit(bool integer, double n, const struct json *limit) {
    if (integer) {
        int64_t whole;
        if (!modules_as_i64(limit, &whole))
            return 2;
        int64_t a = (int64_t)n;
        return a < whole ? -1 : a > whole;
    }
    double d;
    if (!modules_as_f64(limit, &d))
        return 2;
    return n < d ? -1 : n > d;
}

static struct slice modules_option_names(const struct module_decl *m) {
    struct slice_list names = {};
    EACH (f, m->options)
        PUSH(&names, f->name);
    return modules_list(names);
}

static struct slice modules_platform_names(const struct module_decl *m) {
    struct slice_list names = {};
    EACH (w, m->words)
        PUSH(&names, w->platform);
    return modules_list(names);
}

static struct slice modules_word_names(const struct platform_words *w) {
    struct slice_list names = {};
    EACH (f, w->words)
        PUSH(&names, f->name);
    return modules_list(names);
}

static const struct ast_field *modules_find_option(const struct module_decl *m, struct slice name) {
    EACH (f, m->options)
        if (slice_equal(f->name, name))
            return f;
    return nullptr;
}

static const struct platform_words *modules_find_platform(const struct module_decl *m,
                                                          struct slice platform) {
    EACH (w, m->words)
        if (slice_equal(w->platform, platform))
            return w;
    return nullptr;
}

static const struct ast_field *modules_find_word(const struct platform_words *w, struct slice word) {
    EACH (f, w->words)
        if (slice_equal(f->name, word))
            return f;
    return nullptr;
}

// Whether a list of `name = value` pairs holds `name`.
static bool modules_pair_has(const struct slice_expr_pair_list *list, struct slice name) {
    EACH (pair, *list)
        if (slice_equal(pair->first, name))
            return true;
    return false;
}

// The value given for `f`, taken out of `given`: `some(value)` when `wrap`, and `none` without one.
static struct expr modules_take(struct slice_expr_pair_list *given, const struct ast_field *f, bool wrap,
                                struct syntax_span span) {
    for (uint32_t i = 0; i < given->count; i++) {
        if (!slice_equal(given->at[i].first, f->name))
            continue;
        struct expr value = given->at[i].second;
        REMOVE(given, i, 1);
        if (!wrap)
            return value;
        return (struct expr){EXPR_SOME, .some = {BOX(value), expr_span(&value)}};
    }
    return (struct expr){EXPR_NONE, .none = span};
}

// The first refusal of `option`'s value: its type, its bounds, its literal form, then its handler.
static struct compile_error_option modules_option_refusal(const struct module_decl *m, struct slice name,
                                                          struct slice option, const struct expr *value,
                                                          struct slice_list surfaces) {
    struct compile_error_option refusal = {};
    const struct ast_field *field = modules_find_option(m, option);
    if (field)
        refusal = modules_member(name, &field->ty, value);
    if (!refusal.some)
        refusal = modules_bounded(m, option, value, surfaces);
    if (!refusal.some)
        refusal = modules_literal(m, option, value);
    if (!refusal.some)
        refusal = modules_handler(m, option, value);
    return refusal;
}

// One platform's words as a call writes them, in the order of the call.
struct modules_word_given {
    struct slice platform;
    struct slice_expr_pair_list given;
};

// modules.rs:350-538
bool modules_call(const struct module_decl *m, struct expr_list args, struct syntax_span span,
                  const struct known *known, struct expr_list *out, struct compile_error_list *error) {
    LIST(word_list, struct modules_word_given);
    struct compile_error_list errors = {};
    struct slice_expr_pair_list options = {};
    struct word_list words = {};
    EACH (arg, args) {
        if (arg->kind != EXPR_NAMED_ARG) {
            PUSH(&errors,
                 modules_error(TEXT("contract-module-positional"),
                               format("`{}` takes keyword arguments only, `name=value`; its options are {}",
                                      m->declared, modules_option_names(m)),
                               expr_span(arg)));
            continue;
        }
        struct slice name = arg->named_arg.name;
        struct expr *value = arg->named_arg.value;
        struct syntax_span at = arg->named_arg.span;
        struct slice_list parts = slice_split(name, TEXT("."));
        if (parts.count == 1) {
            struct slice option = parts.at[0];
            const struct ast_field *field = modules_find_option(m, option);
            if (!field) {
                bool platform = modules_find_platform(m, option) != nullptr;
                PUSH(&errors,
                     modules_error(
                         TEXT("contract-module-argument"),
                         platform
                             ? format("a platform's words are written one by one, `{}.word=value`", option)
                             : format("`{}` has no option `{}`; its options are {}", m->declared, option,
                                      modules_option_names(m)),
                         at));
            } else if (modules_pair_has(&options, option)) {
                PUSH(&errors, modules_twice(name, at));
            } else {
                struct compile_error_option refusal =
                    modules_option_refusal(m, name, option, value, known->surfaces);
                if (refusal.some) {
                    PUSH(&errors, refusal.value);
                } else {
                    struct slice_expr_pair pair = {option, *value};
                    PUSH(&options, pair);
                }
            }
        } else if (parts.count == 2) {
            struct slice platform = parts.at[0];
            struct slice word = parts.at[1];
            const struct platform_words *w = modules_find_platform(m, platform);
            if (!w) {
                PUSH(&errors,
                     modules_error(TEXT("contract-module-argument"),
                                   format("no implementation of `{}` declares words for `{}` on `{}`; the "
                                          "platforms with words are {}",
                                          m->package, m->declared, platform, modules_platform_names(m)),
                                   at));
                continue;
            }
            if (!modules_find_word(w, word)) {
                PUSH(&errors, modules_error(TEXT("contract-module-argument"),
                                            format("`{}` declares no word `{}` for `{}`; its words are {}",
                                                   w->package, word, m->declared, modules_word_names(w)),
                                            at));
                continue;
            }
            struct modules_word_given *given = nullptr;
            EACH (g, words)
                if (slice_equal(g->platform, platform)) {
                    given = g;
                    break;
                }
            if (!given) {
                struct modules_word_given fresh = {platform, {}};
                PUSH(&words, fresh);
                given = LAST(words);
            }
            const struct ast_field *declared = modules_find_word(w, word);
            if (modules_pair_has(&given->given, word)) {
                PUSH(&errors, modules_twice(name, at));
            } else {
                struct compile_error_option refusal = modules_member(name, &declared->ty, value);
                if (refusal.some) {
                    PUSH(&errors, refusal.value);
                } else {
                    struct slice_expr_pair pair = {word, *value};
                    PUSH(&given->given, pair);
                }
            }
        } else {
            PUSH(&errors,
                 modules_error(TEXT("contract-module-argument"),
                               format("`{}` is one option or one platform's word, `platform.word`", name),
                               at));
        }
    }
    EACH (f, m->options) {
        bool optional = f->ty.kind == TYPE_EXPR_OPTION;
        if (!optional && !modules_pair_has(&options, f->name))
            PUSH(&errors, modules_error(TEXT("contract-module-argument"),
                                        format("`{}` needs `{}=…`", m->declared, f->name), span));
    }
    // A shape named by its literal goes as its schema (LLP 1133.016 D15 item 4).
    struct json sub = modules_substitute(m);
    struct json shape_names = json_member(&sub, TEXT("shapeNames"));
    struct slice_list paths = {};
    struct json_list *names = json_is_array(&shape_names);
    if (names) {
        EACH (p, *names) {
            struct slice text;
            if (json_is_text(p, &text))
                PUSH(&paths, text);
        }
    }
    shape_schema_rewrite(m->declared, paths, &options, known->shapes, known->field_defaults, &errors);
    if (errors.count) {
        *error = errors;
        return false;
    }
    if (modules_takes_nothing(m)) {
        *out = (struct expr_list){};
        return true;
    }
    struct expr_list fields = {};
    EACH (f, m->options) {
        bool optional = f->ty.kind == TYPE_EXPR_OPTION;
        struct expr taken = modules_take(&options, f, optional, span);
        struct expr named = {EXPR_NAMED_ARG, .named_arg = {f->name, BOX(taken), span}};
        PUSH(&fields, named);
    }
    EACH (w, m->words) {
        struct expr value = {EXPR_NONE, .none = span};
        struct modules_word_given *given = nullptr;
        EACH (g, words)
            if (slice_equal(g->platform, w->platform)) {
                given = g;
                break;
            }
        if (given) {
            struct expr_list record = {};
            EACH (f, w->words) {
                struct expr taken = modules_take(&given->given, f, true, span);
                struct expr named = {EXPR_NAMED_ARG, .named_arg = {f->name, BOX(taken), span}};
                PUSH(&record, named);
            }
            struct expr call = {EXPR_CALL, .call = {modules_words_record(m, w->platform), record, span}};
            value = (struct expr){EXPR_SOME, .some = {BOX(call), span}};
        }
        struct expr named = {EXPR_NAMED_ARG, .named_arg = {w->platform, BOX(value), span}};
        PUSH(&fields, named);
    }
    if (slice_set_has(known->text_only, m->name)) {
        struct expr input = {EXPR_CALL, .call = {modules_clipboard_input(m), fields, span}};
        struct expr text = {EXPR_MEMBER, .member = {BOX(input), TEXT("text"), span}};
        struct expr named = {EXPR_NAMED_ARG, .named_arg = {TEXT("text"), BOX(text), span}};
        fields = (struct expr_list){};
        PUSH(&fields, named);
    }
    struct expr call = {EXPR_CALL, .call = {modules_options_record(m), fields, span}};
    struct expr_list result = {};
    PUSH(&result, call);
    *out = result;
    return true;
}

// A literal outside what the declaration admits for `option` (LLP 1133.013
// D12 items 2 and 3): a number past its `min` or `max`, or a surface no canvas
// of the file places. A computed one is the runtime's to clamp or refuse.
// modules.rs:544-617
struct compile_error_option modules_bounded(const struct module_decl *m, struct slice option,
                                            const struct expr *value, struct slice_list surfaces) {
    struct json sub = modules_substitute(m);
    if (slice_starts(m->request, TEXT("schema:"))) {
        struct json schema_wire = json_member(&sub, TEXT("schemaWire"));
        struct json option_wire = json_member(&schema_wire, option);
        struct json wire = json_member(&option_wire, TEXT("wire"));
        struct json shapes = json_member(&sub, TEXT("schemaShapes"));
        struct syntax_span_slice_pair_option found = modules_schema_bound(value, &wire, &shapes);
        if (found.some)
            return (struct compile_error_option){
                true, modules_error(TEXT("contract-module-bound"),
                                    format("`{}`'s `{}` requires {}; change the literal to meet it",
                                           m->declared, option, found.value.second),
                                    found.value.first)};
    }
    if (value->kind == EXPR_NUMBER) {
        struct json bounds = json_member(&sub, TEXT("bounds"));
        struct json bound = json_member(&bounds, option);
        struct json min_json = json_member(&bound, TEXT("min"));
        struct json max_json = json_member(&bound, TEXT("max"));
        double min = 0, max = 0;
        bool has_min = modules_as_f64(&min_json, &min);
        bool has_max = modules_as_f64(&max_json, &max);
        double n = value->number.value;
        if (!((has_min && n < min) || (has_max && n > max)))
            return (struct compile_error_option){};
        struct slice range = TEXT("");
        if (has_min && has_max)
            range = format("from {} to {}", min, max);
        else if (has_min)
            range = format("at least {}", min);
        else if (has_max)
            range = format("at most {}", max);
        return (struct compile_error_option){
            true, modules_error(TEXT("contract-module-bound"),
                                format("`{}`'s `{}` is {}, given {}", m->declared, option, range, n),
                                value->number.span)};
    }
    if (value->kind == EXPR_STR) {
        struct json color_options = json_member(&sub, TEXT("colorOptions"));
        if (modules_names_has(&color_options, option)) {
            if (color_parse(value->str.text).some)
                return (struct compile_error_option){};
            return (struct compile_error_option){
                true, modules_error(TEXT("contract-module-color"),
                                    format("`{}`'s `{}` is a CSS colour, given {:?}", m->declared, option,
                                           value->str.text),
                                    value->str.span)};
        }
        struct json surface_options = json_member(&sub, TEXT("surfaceOptions"));
        bool surface = modules_names_has(&surface_options, option);
        if (surface && !slice_list_has(surfaces, value->str.text))
            return (struct compile_error_option){
                true, modules_error(TEXT("contract-module-surface"),
                                    format("`{}`'s `{}` names a canvas's surface; no canvas here places "
                                           "`{}`, and the file's are {}",
                                           m->declared, option, value->str.text, modules_list(surfaces)),
                                    value->str.span)};
    }
    return (struct compile_error_option){};
}

// modules.rs:619-686
static struct syntax_span_slice_pair_option modules_schema_bound(const struct expr *value,
                                                                 const struct json *wire,
                                                                 const struct json *shapes) {
    struct json kind_json = json_member(wire, TEXT("kind"));
    struct slice kind;
    if (!json_is_text(&kind_json, &kind))
        return (struct syntax_span_slice_pair_option){};
    if (value->kind == EXPR_SOME)
        value = value->some.value;
    if (slice_equal(kind, TEXT("option"))) {
        struct json inner = json_member(wire, TEXT("inner"));
        return modules_schema_bound(value, &inner, shapes);
    }
    struct slice rule = {};
    if (value->kind == EXPR_UNARY) {
        if (value->unary.op != UN_OP_NEG || value->unary.operand->kind != EXPR_NUMBER)
            return (struct syntax_span_slice_pair_option){};
        struct expr negated = {EXPR_NUMBER,
                               .number = {-value->unary.operand->number.value, value->unary.span}};
        return modules_schema_bound(&negated, wire, shapes);
    }
    if (value->kind == EXPR_NUMBER) {
        double n = value->number.value;
        bool integer = slice_equal(kind, TEXT("int"));
        if (integer && (n != trunc(n) || n < -9223372036854775808.0 || n >= 9223372036854775808.0))
            return (struct syntax_span_slice_pair_option){true, {expr_span(value), TEXT("a signed integer")}};
        struct json min_json = json_member(wire, TEXT("min"));
        struct json max_json = json_member(wire, TEXT("max"));
        if (modules_compare_limit(integer, n, &min_json) == -1)
            rule = format("a number at least {}", json_print(min_json));
        else if (modules_compare_limit(integer, n, &max_json) == 1)
            rule = format("a number at most {}", json_print(max_json));
        else
            return (struct syntax_span_slice_pair_option){};
    } else if (value->kind == EXPR_STR) {
        struct slice_option text_rule = modules_schema_text_bound(value->str.text.length, wire);
        if (!text_rule.some)
            return (struct syntax_span_slice_pair_option){};
        rule = text_rule.value;
    } else if (value->kind == EXPR_TEMPLATE) {
        if (value->template.parts.count != 1 || value->template.parts.at[0].kind != TEMPLATE_PART_TEXT)
            return (struct syntax_span_slice_pair_option){};
        struct slice_option text_rule =
            modules_schema_text_bound(value->template.parts.at[0].text.length, wire);
        if (!text_rule.some)
            return (struct syntax_span_slice_pair_option){};
        rule = text_rule.value;
    } else if (value->kind == EXPR_LIST && slice_equal(kind, TEXT("list"))) {
        struct json max_len = json_member(wire, TEXT("max_len"));
        uint64_t max;
        if (json_is_u64(&max_len, &max) && value->list.items.count > max)
            return (struct syntax_span_slice_pair_option){
                true, {expr_span(value), format("at most {} items", max)}};
        struct json item_wire = json_member(wire, TEXT("item"));
        EACH (item, value->list.items) {
            struct syntax_span_slice_pair_option found = modules_schema_bound(item, &item_wire, shapes);
            if (found.some)
                return found;
        }
        return (struct syntax_span_slice_pair_option){};
    } else if (value->kind == EXPR_CALL && slice_equal(kind, TEXT("named"))) {
        struct json name_json = json_member(wire, TEXT("name"));
        struct slice shape_name;
        if (!json_is_text(&name_json, &shape_name))
            return (struct syntax_span_slice_pair_option){};
        struct json fields = json_member(shapes, shape_name);
        EACH (arg, value->call.args) {
            if (arg->kind != EXPR_NAMED_ARG)
                continue;
            struct json field = json_member(&fields, arg->named_arg.name);
            struct json field_wire = json_member(&field, TEXT("wire"));
            struct syntax_span_slice_pair_option found =
                modules_schema_bound(arg->named_arg.value, &field_wire, shapes);
            if (found.some)
                return found;
        }
        return (struct syntax_span_slice_pair_option){};
    } else {
        return (struct syntax_span_slice_pair_option){};
    }
    return (struct syntax_span_slice_pair_option){true, {expr_span(value), rule}};
}

// modules.rs:688-691
static struct slice_option modules_schema_text_bound(size_t bytes, const struct json *wire) {
    struct json max_json = json_member(wire, TEXT("max_bytes"));
    uint64_t max;
    if (!json_is_u64(&max_json, &max) || (uint64_t)bytes <= max)
        return (struct slice_option){};
    return (struct slice_option){true, format("at most {} UTF-8 bytes", max)};
}

// modules.rs:698-717
struct compile_error_option modules_literal(const struct module_decl *m, struct slice option,
                                            const struct expr *value) {
    struct json sub = modules_substitute(m);
    struct json literal_list = json_member(&sub, TEXT("literal"));
    if (!modules_names_has(&literal_list, option))
        return (struct compile_error_option){};
    if (modules_written_out(value).some)
        return (struct compile_error_option){};
    struct json declares_json = json_member(&sub, TEXT("declares"));
    struct json declared = json_member(&declares_json, option);
    struct slice unused;
    bool declares = json_is_text(&declared, &unused);
    struct slice why = declares ? format("`{}`'s `{}` is written out, a list of records of literals: the "
                                         "app's declarations are read from it at build",
                                         m->declared, option)
                                : format("`{}`'s `{}` is written out, a list of literals: the permissions it "
                                         "asks are derived from it at bake",
                                         m->declared, option);
    return (struct compile_error_option){
        true, modules_error(TEXT("contract-module-literal"), why, expr_span(value))};
}

// Whether a call of `file` searches for the local network's nearby services.
static bool modules_searches(const struct ast_file *file, struct slice source) {
    EACH (m, file->modules)
        if (slice_equal(m->name, source) && slice_equal(m->package, LOCAL_NETWORK_PACKAGE_ID)
            && slice_equal(m->declared, NEARBY))
            return true;
    return false;
}

// modules.rs:721-768
bool modules_service_types(const struct ast_file *file, const struct json *manifest,
                           struct compile_error_list *error) {
    struct compile_error_list errors = {};
    EACH (c, file->components) {
        EACH (resource, c->resources) {
            if (!resource->args.count || resource->args.at[0].kind != EXPR_CALL)
                continue;
            if (!modules_searches(file, resource->source))
                continue;
            struct expr_list options = resource->args.at[0].call.args;
            EACH (option, options) {
                if (option->kind != EXPR_NAMED_ARG)
                    continue;
                const struct expr *value = option->named_arg.value;
                if (value->kind == EXPR_STR && local_is_service_type(value->str.text)) {
                    struct slice ty = value->str.text;
                    if (manifest && !slice_list_has(local_service_types(manifest), ty))
                        PUSH(&errors, modules_error(TEXT("manifest-grant-missing"),
                                                    format("Add `{} {}` to `grants` in app.json.",
                                                           LOCAL_NETWORK_GRANT, ty),
                                                    value->str.span));
                } else {
                    PUSH(&errors,
                         modules_error(TEXT("contract-module-literal"),
                                       TEXT("Write the service type as text, as in `type=\"_example._tcp\"`. "
                                            "The protocol is `_tcp` or `_udp`."),
                                       expr_span(value)));
                }
            }
        }
    }
    if (!errors.count)
        return true;
    *error = errors;
    return false;
}

// The grant check of the programs of one file: what it grants, and the errors so far.
struct program_check {
    const struct ast_file *file;
    struct slice_list granted;
    struct compile_error_list errors;
};

// Checks one call, or one resource, whose source is `name`, against the granted programs.
static void program_check_call(void *context, struct slice name, struct expr_list args) {
    struct program_check *check = context;
    if (!args.count || args.at[0].kind != EXPR_CALL)
        return;
    struct expr_list options = args.at[0].call.args;
    bool starts = false;
    EACH (m, check->file->modules)
        if (slice_equal(m->name, name) && slice_equal(m->package, PROCESS)) {
            starts = true;
            break;
        }
    if (!starts)
        return;
    bool found = false;
    struct slice program = {};
    struct syntax_span program_at = {};
    EACH (option, options)
        if (option->kind == EXPR_NAMED_ARG && slice_equal(option->named_arg.name, PROGRAM)
            && option->named_arg.value->kind == EXPR_STR) {
            program = option->named_arg.value->str.text;
            program_at = option->named_arg.value->str.span;
            found = true;
            break;
        }
    if (!found || slice_list_has(check->granted, program))
        return;
    PUSH(&check->errors, modules_error(TEXT("manifest-grant-missing"),
                                       format("Add `{}` to `{} {}` in grants of app.json.", program,
                                              PROCESS_RUN, slice_join(check->granted, TEXT(" "))),
                                       program_at));
}

// modules.rs:772-825
bool modules_programs(const struct ast_file *file, const struct json *manifest, struct slice_option target,
                      struct compile_error_list *error) {
    if (!manifest)
        return true;
    struct slice_list hosts = preflight_selected_targets(manifest, target);
    struct slice_list granted = local_programs(manifest);
    // The check of the package reports a missing grant and hosts that run no program.
    if (!granted.count || !(!hosts.count || slice_list_has(hosts, TEXT("linux"))))
        return true;
    struct program_check check = {file, granted, {}};
    modules_calls(file, program_check_call, &check);
    EACH (c, file->components) {
        EACH (resource, c->resources)
            program_check_call(&check, resource->source, resource->args);
    }
    if (!check.errors.count)
        return true;
    *error = check.errors;
    return false;
}
