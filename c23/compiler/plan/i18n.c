// plan/src/i18n.rs
#include "plan.h"

static const struct slice PLURAL_CATEGORIES_1[] = {TEXT("zero"), TEXT("one"),  TEXT("two"),
                                                   TEXT("few"),  TEXT("many"), TEXT("other")};
const struct slice_list PLURAL_CATEGORIES = {(void *)PLURAL_CATEGORIES_1, 6, 0};

static void i18n_message_add_placeholders(const struct i18n_message *self, struct slice_list *names);

// The first word of `text`, or "nothing" when there is none, as the messages name it.
static struct slice i18n_word(struct slice text) {
    struct slice_list words = slice_split_whitespace(text);
    return words.count ? words.at[0] : TEXT("nothing");
}

// The offset of the first white space in `text`, or its length when there is none.
static uint32_t i18n_space_at(struct slice text) {
    uint32_t i = 0;
    while (i < text.length) {
        uint32_t at = i;
        if (is_whitespace(next_code_point(text, &i)))
            return at;
    }
    return text.length;
}

// Whether an arm key holds a white space or one of `{}|$`.
static bool i18n_bad_key(struct slice name) {
    uint32_t i = 0;
    while (i < name.length) {
        uint32_t c = next_code_point(name, &i);
        if (is_whitespace(c) || c == '{' || c == '}' || c == '|' || c == '$')
            return true;
    }
    return false;
}

static bool i18n_same_key(struct arm_key a, struct arm_key b) {
    if (a.kind != b.kind)
        return false;
    switch (a.kind) {
    case ARM_KEY_NUMBER:
        return a.number == b.number;
    case ARM_KEY_CATEGORY:
        return slice_equal(a.category, b.category);
    case ARM_KEY_TEXT:
        return slice_equal(a.text, b.text);
    case ARM_KEY_ANY:
        return true;
    }
    UNREACHABLE("an arm key has no kind");
}

// i18n.rs:51-132
bool i18n_compile_message(struct slice text, struct i18n_message *out, struct slice *error) {
    struct slice rest = slice_trim(text);
    if (!slice_starts(rest, TEXT("."))) {
        if (!strings_validate_message(text, error))
            return false;
        *out = (struct i18n_message){.kind = I18N_MESSAGE_SIMPLE, .simple = text};
        return true;
    }
    bool has_input = false;
    struct slice input = {};
    struct slice declaration;
    if (slice_strip_prefix(rest, TEXT(".input"), &declaration)) {
        struct slice braced, inner, after, name_text, name;
        if (!slice_strip_prefix(slice_trim_start(declaration), TEXT("{"), &braced)
            || !slice_split_once(braced, TEXT("}"), &inner, &after)) {
            *error = TEXT("write `.input {$name :number}`");
            return false;
        }
        if (!slice_strip_suffix(slice_trim(inner), TEXT(":number"), &name_text)
            || !slice_strip_prefix(slice_trim_end(name_text), TEXT("$"), &name) || !strings_is_name(name)) {
            *error = format("write `.input {{$name :number}}`, not `{{{}}}`", inner);
            return false;
        }
        input = name;
        has_input = true;
        rest = slice_trim_start(after);
    }
    struct slice matched;
    if (!slice_strip_prefix(rest, TEXT(".match"), &matched)) {
        *error = format("expected `.match $name`, found `{}`", i18n_word(rest));
        return false;
    }
    struct slice selected = slice_trim_start(matched);
    uint32_t end = i18n_space_at(selected);
    struct slice selector;
    if (!slice_strip_prefix(slice_to(selected, end), TEXT("$"), &selector) || !strings_is_name(selector)) {
        *error = format("`.match` needs one `$name`, found `{}`", i18n_word(selected));
        return false;
    }
    if (has_input && !slice_equal(input, selector)) {
        *error = format("`.input` declares `${}` and `.match` reads `${}`", input, selector);
        return false;
    }
    rest = slice_from(selected, end);
    struct arm_key_slice_pair_list arms = {};
    while (slice_trim_start(rest).length) {
        struct slice name_text, after_text;
        if (!slice_split_once(rest, TEXT("{{"), &name_text, &after_text)) {
            *error = format("write the text of `{}` as `{{{{…}}}}`", i18n_word(rest));
            return false;
        }
        struct slice name = slice_trim(name_text);
        struct size_option close = i18n_closing(after_text);
        if (!close.some) {
            *error = format("the text of `{}` has no `}}}}`", name);
            return false;
        }
        struct slice arm_text = slice_to(after_text, (uint32_t)close.value);
        rest = slice_from(after_text, (uint32_t)close.value + 2);
        struct arm_key key;
        if (slice_is(name, "*")) {
            key = (struct arm_key){.kind = ARM_KEY_ANY};
        } else if (!name.length || i18n_bad_key(name)) {
            *error = format("`{}` is not one arm; write `<key> {{{{…}}}}`", name);
            return false;
        } else if (!has_input) {
            key = (struct arm_key){.kind = ARM_KEY_TEXT, .text = name};
        } else if (slice_list_has(PLURAL_CATEGORIES, name)) {
            key = (struct arm_key){.kind = ARM_KEY_CATEGORY, .category = name};
        } else {
            int64_t number;
            if (!slice_i64(name, &number)) {
                *error = format("`{}` is not a plural category ({}), a whole number or `*`", name,
                                slice_join(PLURAL_CATEGORIES, TEXT(", ")));
                return false;
            }
            key = (struct arm_key){.kind = ARM_KEY_NUMBER, .number = number};
        }
        bool seen = false;
        EACH (arm, arms)
            seen |= i18n_same_key(arm->first, key);
        if (seen) {
            *error = format("`{}` has two texts", name);
            return false;
        }
        if (!strings_validate_message(arm_text, error))
            return false;
        PUSH(&arms, {key, arm_text});
    }
    bool has_any = false;
    EACH (arm, arms)
        has_any |= arm->first.kind == ARM_KEY_ANY;
    if (!has_any) {
        *error = TEXT("`.match` needs an arm `* {{…}}` for every other value");
        return false;
    }
    *out = (struct i18n_message){.kind = I18N_MESSAGE_MATCH, .match = {selector, has_input, arms}};
    return true;
}

// Where the `}}` that ends an arm's text is, past escapes and placeholders, or none.
// i18n.rs:135-145
struct size_option i18n_closing(struct slice text) {
    uint32_t at = 0;
    while (at < text.length) {
        char byte = text.at[at];
        if (byte == '\\') {
            at += 2;
        } else if (byte == '{') {
            uint32_t close = slice_find(text, TEXT("}"), at);
            if (close == NONE)
                break;
            at = close + 1;
        } else if (byte == '}' && slice_starts(slice_from(text, at), TEXT("}}"))) {
            return (struct size_option){true, at};
        } else {
            at++;
        }
    }
    return (struct size_option){};
}

// i18n.rs:150-154
struct slice_list i18n_message_placeholders(const struct i18n_message *self) {
    struct slice_list names = {};
    i18n_message_add_placeholders(self, &names);
    return names;
}

// i18n.rs:156-164
static void i18n_message_add_placeholders(const struct i18n_message *self, struct slice_list *names) {
    if (self->kind == I18N_MESSAGE_SIMPLE) {
        EXTEND(names, strings_placeholders(self->simple));
        return;
    }
    PUSH(names, self->match.selector);
    EACH (arm, self->match.arms)
        EXTEND(names, strings_placeholders(arm->second));
}
