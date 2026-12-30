// contract/lower/src/strings.rs
#include "lower.h"

static bool strings_default_catalog_only(const struct strings_strings *strings);
static struct slice_list lower_lowerer_table_names(struct lower_lowerer *self);

// strings.rs:10-12
static bool strings_default_catalog_only(const struct strings_strings *strings) {
    return slice_is(strings->base, "en") && strings->tables.count == 1;
}

static struct slice_option strings_no_value(void *context, struct slice name) {
    (void)context;
    (void)name;
    return (struct slice_option){};
}

// strings.rs:16-90
// A runtime `t` takes the locale slot, key and placeholder name/value pairs.
bool lower_lowerer_text_call(struct lower_lowerer *self, struct asm_ *asm_, struct expr_list args,
                             struct syntax_span span, const struct types_scope *scope, uint16_t *locals,
                             struct types_ty *out, struct lower_error *error) {
    const struct types *types = self->types;
    if (!args.count || args.at[0].kind != EXPR_STR || !types->shapes.strings)
        return error_err(TEXT("lower-strings"), TEXT("`t` needs its key and the app's tables"), span, error);
    const struct slice key = args.at[0].str.text;
    const struct strings_strings *strings = types->shapes.strings;
    if (args.count == 1 && strings_default_catalog_only(strings)) {
        // The checker matched every placeholder. Only message escapes remain.
        struct slice_slice_map table = strings_strings_base_table(strings);
        struct slice_option text =
            strings_fill(*slice_slice_map_get(table, key), strings_no_value, nullptr, MAX_STRING);
        if (!text.some)
            return error_err(TEXT("lower-strings"),
                             format("shorten `{}` in strings/en.json to at most {} bytes", key, MAX_STRING),
                             span, error);
        asm__str(asm_, plan_builder_str(&self->b, text.value));
        *out = (struct types_ty){TYPES_TY_STRING};
        return true;
    }
    uint32_t slot;
    TRY(lower_lowerer_locale_slot(self, &slot, error));
    slice_set_add(&self->texts_used, key);
    uint16_t outer = *locals;
    struct plurals_choice_option choice = plurals_choice(strings, key);
    struct u16_bool_pair_list bound = {};
    if (choice.some) {
        struct plurals_selector_u16_bool_pair_list_pair selected;
        TRY(lower_lowerer_selector(self, asm_, args, &choice.value, span, scope, locals, &selected, error));
        bound = selected.second;
        asm__load_slot(asm_, slot);
        plurals_choice_emit(&choice.value, key, slot, &selected.first, asm_, &self->b);
    } else {
        asm__load_slot(asm_, slot);
        asm__str(asm_, plan_builder_str(&self->b, key));
    }
    for (uint32_t index = 0; index + 1 < args.count; index++) {
        const struct expr *arg = &args.at[index + 1];
        if (arg->kind != EXPR_NAMED_ARG)
            return error_err(TEXT("lower-strings"), TEXT("a placeholder is filled by name"), expr_span(arg),
                             error);
        asm__str(asm_, plan_builder_str(&self->b, arg->named_arg.name));
        bool text;
        if (index < bound.count) {
            asm__load_local(asm_, bound.at[index].first);
            text = bound.at[index].second;
        } else {
            struct types_ty value_ty;
            TRY(expr_compile(self, asm_, arg->named_arg.value, scope, locals, &value_ty, error));
            text = types_ty_is_string(&value_ty);
        }
        if (!text)
            asm__call(asm_, STDLIB_TO_STRING);
    }
    uint32_t members;
    TRY(expr_members(2 * (args.count - 1), span, &members, error));
    asm__list(asm_, members);
    asm__call(asm_, STDLIB_T);
    while (*locals > outer) {
        asm__drop_local(asm_);
        (*locals)--;
    }
    if (self->sites && self->sites->translations.some)
        syntax_span_set_add(&self->sites->translations.value, span);
    *out = (struct types_ty){TYPES_TY_STRING};
    return true;
}

// strings.rs:92-133
// Bind the arguments up to the one that chooses the text, in source order, and the absolute
// value of that one for a plural. The list has each local and whether it is a string.
bool lower_lowerer_selector(struct lower_lowerer *self, struct asm_ *asm_, struct expr_list args,
                            const struct plurals_choice *choice, struct syntax_span span,
                            const struct types_scope *scope, uint16_t *locals,
                            struct plurals_selector_u16_bool_pair_list_pair *out, struct lower_error *error) {
    bool found = false;
    uint32_t last = 0;
    for (uint32_t i = 1; i < args.count && !found; i++) {
        found = args.at[i].kind == EXPR_NAMED_ARG && slice_equal(args.at[i].named_arg.name, choice->selector);
        last = i - 1;
    }
    if (!found)
        return error_err(TEXT("lower-strings"), TEXT("give `t` the value it chooses by"), span, error);
    struct u16_bool_pair_list bound = {};
    for (uint32_t i = 1; i <= last + 1; i++) {
        const struct expr *arg = &args.at[i];
        if (arg->kind != EXPR_NAMED_ARG)
            return error_err(TEXT("lower-strings"), TEXT("a placeholder is filled by name"), expr_span(arg),
                             error);
        struct types_ty value_ty;
        TRY(expr_compile(self, asm_, arg->named_arg.value, scope, locals, &value_ty, error));
        bool text = types_ty_is_string(&value_ty);
        asm__bind_local(asm_);
        uint16_t local;
        TRY(error_next_local(locals, span, &local, error));
        PUSH(&bound, {local, text});
    }
    uint16_t value = bound.at[last].first;
    bool text = bound.at[last].second;
    struct u16_option size = {};
    if (choice->plural) {
        struct label positive = asm__label(asm_);
        struct label end = asm__label(asm_);
        asm__load_local(asm_, value);
        asm__number(asm_, 0.0);
        asm__simple(asm_, OPCODE_LT);
        asm__jump_if_false(asm_, positive);
        asm__load_local(asm_, value);
        asm__simple(asm_, OPCODE_NEG);
        asm__jump(asm_, end);
        asm__place(asm_, positive);
        asm__load_local(asm_, value);
        asm__place(asm_, end);
        asm__bind_local(asm_);
        uint16_t absolute;
        TRY(error_next_local(locals, span, &absolute, error));
        size = (struct u16_option){true, absolute};
    }
    out->first = (struct plurals_selector){value, size, text};
    out->second = bound;
    return true;
}

// strings.rs:135-145
bool lower_lowerer_locale_slot(struct lower_lowerer *self, uint32_t *out, struct lower_error *error) {
    if (self->locale.some) {
        *out = self->locale.value;
        return true;
    }
    struct types_ty ty_string = {.kind = TYPES_TY_STRING};
    uint32_t ty;
    TRY(lower_lowerer_ty_id(self, &ty_string, &ty, error));
    struct slice base = self->types->shapes.strings->base;
    struct plan_value value = plan_value_str(base);
    struct plan_code init = plan_builder_constant(&self->b, &value);
    uint32_t slot = plan_builder_slot(&self->b, TEXT("#locale"), ty, init);
    self->locale = (struct u32_option){true, slot};
    *out = slot;
    return true;
}

// strings.rs:148-156
// The tables' names, base first and the rest in name order.
static struct slice_list lower_lowerer_table_names(struct lower_lowerer *self) {
    struct slice_list names = {};
    const struct strings_strings *strings = self->types->shapes.strings;
    if (!strings)
        return names;
    PUSH(&names, strings->base);
    EACH (table, strings->tables)
        if (!slice_equal(table->key, strings->base))
            PUSH(&names, table->key);
    return names;
}

// strings.rs:160-180
// Pass the page's language: the strings table on show, with the manifest's `lang` in the
// base table's place, as the web writes it on the document.
bool lower_lowerer_push_page_language(struct lower_lowerer *self, struct asm_ *asm_,
                                      struct lower_error *error) {
    struct slice_list names = lower_lowerer_table_names(self);
    struct slice base = names.count ? names.at[0] : TEXT("en");
    struct slice_option declared = self->cx.page_language;
    struct str_id own = plan_builder_str(&self->b, declared.some ? declared.value : base);
    if (names.count < 2) {
        asm__str(asm_, own);
        return true;
    }
    uint32_t slot;
    TRY(lower_lowerer_locale_slot(self, &slot, error));
    if (!declared.some || slice_equal(declared.value, base)) {
        asm__load_slot(asm_, slot);
        return true;
    }
    struct label other = asm__label(asm_);
    struct label end = asm__label(asm_);
    asm__load_slot(asm_, slot);
    asm__str(asm_, plan_builder_str(&self->b, base));
    asm__simple(asm_, OPCODE_EQ);
    asm__jump_if_false(asm_, other);
    asm__str(asm_, own);
    asm__jump(asm_, end);
    asm__place(asm_, other);
    asm__load_slot(asm_, slot);
    asm__place(asm_, end);
    return true;
}

// strings.rs:184-200
// Pass a format slot when a table differs from en-US, or the empty
// string for default formatting (LLP 1054.000.003 D6).
bool lower_lowerer_push_format_locale(struct lower_lowerer *self, struct asm_ *asm_,
                                      struct lower_error *error) {
    if (!self->format.some) {
        struct slice_list names = lower_lowerer_table_names(self);
        self->format = (struct u32_option_option){true, {}};
        if (formats_records(names).some) {
            struct types_ty ty_string = {.kind = TYPES_TY_STRING};
            uint32_t ty;
            TRY(lower_lowerer_ty_id(self, &ty_string, &ty, error));
            struct plan_value value = plan_value_str(names.at[0]);
            struct plan_code init = plan_builder_constant(&self->b, &value);
            uint32_t slot = plan_builder_slot(&self->b, TEXT("#format"), ty, init);
            self->format = (struct u32_option_option){true, {true, slot}};
        }
    }
    if (self->format.some && self->format.value.some)
        asm__load_slot(asm_, self->format.value.value);
    else
        asm__str(asm_, plan_builder_str(&self->b, TEXT("")));
    return true;
}

// strings.rs:203-255
// Keep data-only tables for locale selection, direction and exactTime.
bool lower_lowerer_bake_texts(struct lower_lowerer *self, struct lower_error *error) {
    if (self->format_fields.styles != 0)
        plan_builder_date_styles(&self->b, self->format_fields.styles);
    const struct strings_strings *strings = self->types->shapes.strings;
    if (!strings)
        return true;
    if (strings_default_catalog_only(strings) && !self->locale.some && !self->format.some
        && !self->sets_locale) {
        const struct plan *plan = plan_builder_plan(&self->b);
        bool projects_locale = false;
        EACH (row, plan->resources)
            projects_locale = projects_locale
                              || (slice_equal(plan_str(plan, row->source), TEXT("exactTime"))
                                  && plan_field_index(plan, row->ty, TEXT("resolvedLocale")).some);
        if (!projects_locale)
            return true;
    }
    struct slice_list names = lower_lowerer_table_names(self);
    uint32_t slot;
    TRY(lower_lowerer_locale_slot(self, &slot, error));
    struct u32_option formats = self->format.some ? self->format.value : (struct u32_option){};
    struct slice_list_option records = {};
    if (formats.some)
        records = formats_records_for(names, self->format_fields);
    for (uint32_t i = 0; i < names.count; i++) {
        struct slice locale = names.at[i];
        const struct slice_slice_map *table = slice_slice_slice_map_map_get(strings->tables, locale);
        struct slice_slice_pair_list texts = {};
        EACH (key, self->texts_used) {
            struct slice *text = slice_slice_map_get(*table, *key);
            if (!text)
                continue;
            struct arms arms = plurals_arms(*key, locale, *text);
            EACH (pair, arms.texts)
                PUSH(&texts, *pair);
        }
        SORT(&texts, slice_slice_pair_order);
        bool rtl = locale_is_right_to_left(locale);
        struct slice records_text = records.some ? records.value.at[i] : TEXT("");
        plan_builder_locale(&self->b, locale, rtl, records_text, texts);
    }
    plan_builder_set_locale(&self->b, slot);
    if (formats.some)
        plan_builder_set_format(&self->b, formats.value);
    return true;
}
