// contract/types/src/strings.rs
#include "types.h"

static const struct slice SET_LOCALE_USAGE =
    TEXT("`setLocale(tag)` takes the BCP 47 tag of the language the app's strings read, `setLocale(\"de\")`, "
         "or `setLocale(\"\")` for the host's locale");

// strings.rs:19-21
struct slice_slice_map strings_strings_base_table(const struct strings_strings *self) {
    return *slice_slice_slice_map_map_get(self->tables, self->base);
}

// strings.rs:25-32
bool strings_is_text_call(struct slice name, struct syntax_span span, const struct types_scope *scope,
                          const struct types_shapes *shapes) {
    if (!slice_is(name, "t") || slice_types_ty_list_types_ty_pair_map_has(shapes->fns, name))
        return false;
    struct ref_types_ty_ref_pair_option binding = types_scope_call_binding(scope, name, span, shapes);
    return !(binding.some
             && (binding.value.first.kind == REF_ACTION || binding.value.first.kind == REF_PROP));
}

// strings.rs:38-68
bool strings_set_locale_args(struct expr_list args, const struct types_scope *scope,
                             const struct types_shapes *shapes, struct syntax_span span,
                             struct type_error *error) {
    if (args.count != 1)
        return sink_err(TEXT("type-set-locale"), SET_LOCALE_USAGE, span, error);
    const struct expr *arg = &args.at[0];
    struct types_ty ty = {};
    TRY(inference_infer(arg, scope, shapes, &ty, error));
    if (!types_ty_is_string(&ty))
        return sink_err(TEXT("type-set-locale"), SET_LOCALE_USAGE, expr_span(arg), error);
    if (arg->kind == EXPR_STR && !strings_valid_preference(arg->str.text))
        return sink_err(TEXT("type-set-locale"),
                        format("\"{}\" is not a BCP 47 tag; {}", arg->str.text, SET_LOCALE_USAGE),
                        arg->str.span, error);
    if (!shapes->strings)
        return sink_err(TEXT("type-strings-missing"),
                        TEXT("`setLocale` chooses which of the app's strings tables, `strings/<locale>.json` "
                             "beside `app.contract`, its `t(…)` texts read; there are none"),
                        span, error);
    return true;
}

static bool strings_has_plural_arm(struct arm_key_slice_pair_list arms) {
    EACH (arm, arms)
        if (arm->first.kind == ARM_KEY_TEXT && slice_list_has(PLURAL_CATEGORIES, arm->first.text))
            return true;
    return false;
}

// strings.rs:72-177
bool strings_check_call(struct expr_list args, struct syntax_span span, const struct types_scope *scope,
                        const struct types_shapes *shapes, struct types_ty *out, struct type_error *error) {
    if (!args.count || args.at[0].kind != EXPR_STR)
        return sink_err(
            TEXT("type-strings-key"),
            TEXT("`t` takes its key first, as a string literal the compiler can check: `t(\"greeting\")`"),
            args.count ? expr_span(&args.at[0]) : span, error);
    struct slice key = args.at[0].str.text;
    struct syntax_span key_span = args.at[0].str.span;
    struct slice_syntax_span_bool_pair_map given = {};
    for (uint32_t i = 1; i < args.count; i++) {
        const struct expr *arg = &args.at[i];
        if (arg->kind != EXPR_NAMED_ARG)
            return sink_err(TEXT("type-strings-argument"),
                            TEXT("a placeholder is filled by name: `t(\"key\", name=value)`"), expr_span(arg),
                            error);
        struct slice name = arg->named_arg.name;
        const struct expr *value = arg->named_arg.value;
        struct types_ty t = {};
        TRY(inference_infer(value, scope, shapes, &t, error));
        bool fresh;
        struct syntax_span_bool_pair *slot = slice_syntax_span_bool_pair_map_entry(&given, name, &fresh);
        if (!fresh)
            return sink_err(TEXT("type-strings-argument"), format("`{}` is given twice", name),
                            arg->named_arg.span, error);
        *slot = (struct syntax_span_bool_pair){arg->named_arg.span, t.kind == TYPES_TY_NUMBER};
        if (!types_ty_is_string(&t) && t.kind != TYPES_TY_NUMBER && t.kind != TYPES_TY_BOOL)
            return sink_err_for_type(
                &t, TEXT("type-strings-argument"),
                format("`{}` fills in text, so it is a number, string, or bool, not `{}`", name,
                       types_ty_text(&t)),
                expr_span(value), error);
    }
    if (!shapes->strings)
        return sink_err(TEXT("type-strings-missing"),
                        TEXT("`t` reads the app's strings tables, `strings/<locale>.json` beside "
                             "`app.contract`; there are none"),
                        span, error);
    const struct strings_strings *strings = shapes->strings;
    struct slice base = strings->base;
    struct slice_slice_map base_table = strings_strings_base_table(strings);
    struct slice *text = slice_slice_map_get(base_table, key);
    if (!text) {
        struct slice hint = TEXT("");
        if (!scope->probing) {
            struct slice_list keys = {};
            EACH (entry, base_table)
                PUSH(&keys, entry->key);
            struct slice_option guess = spelling_suggestion(key, keys);
            if (guess.some)
                hint = format("; did you mean \"{}\"?", guess.value);
        }
        return sink_err(TEXT("type-strings-unknown-key"),
                        format("strings/{}.json has no key \"{}\"{}", base, key, hint), key_span, error);
    }
    // The loader refused every message that does not compile.
    struct i18n_message message = {};
    struct slice compile_error = {};
    struct slice_list wanted = {};
    if (i18n_compile_message(*text, &message, &compile_error))
        wanted = i18n_message_placeholders(&message);
    EACH (name, wanted)
        if (!slice_syntax_span_bool_pair_map_has(given, *name))
            return sink_err(
                TEXT("type-strings-placeholder"),
                format("\"{}\" has `{{{}}}` in strings/{}.json: give it, `{}=…`", key, *name, base, *name),
                span, error);
    EACH (entry, given)
        if (!slice_list_has(wanted, entry->key))
            return sink_err(TEXT("type-strings-argument"),
                            format("\"{}\" has no `{{{}}}` in strings/{}.json", key, entry->key, base),
                            entry->value.first, error);
    EACH (locale, strings->tables) {
        struct slice *candidate = slice_slice_map_get(locale->value, key);
        if (!candidate)
            continue;
        struct i18n_message chosen = {};
        struct slice ignored = {};
        if (!i18n_compile_message(*candidate, &chosen, &ignored) || chosen.kind != I18N_MESSAGE_MATCH)
            continue;
        struct slice selector = chosen.match.selector;
        struct syntax_span_bool_pair *given_selector = slice_syntax_span_bool_pair_map_get(given, selector);
        if (!given_selector)
            continue;
        bool number = chosen.match.number;
        bool is_number = given_selector->second;
        struct slice says = {};
        if (number && !is_number)
            says = format("by the number `{}`: give it a number", selector);
        else if (!number && is_number && strings_has_plural_arm(chosen.match.arms))
            says = format("by the text of `{}`, which is never a plural category: begin the message with "
                          "`.input {{${} :number}}`",
                          selector, selector);
        else
            continue;
        return sink_err(TEXT("type-strings-argument"),
                        format("strings/{}.json chooses \"{}\" {}", locale->key, key, says),
                        given_selector->first, error);
    }
    *out = (struct types_ty){.kind = TYPES_TY_STRING};
    return true;
}
