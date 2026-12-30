// The functions of names: localized texts (`t`), keyboard shortcut labels and locale tags.
#include "calls.h"
#include "../compiler/base/base.h"
#include "../compiler/stdlib/stdlib.h"

// A placeholder's name and text of one argument of `t`.
struct named_text {
    struct slice name, text;
};

// One piece of a message: literal text, or a placeholder with its name. A placeholder's
// `text` is its spelling, which stays when no value fills it.
struct message_piece {
    struct slice text, name;
    bool named;
};

static bool is_message_special(char c) {
    return c == '{' || c == '}' || c == '\\' || c == '\0';
}

static bool is_message_escapable(char c) {
    return c == '{' || c == '}' || c == '\\';
}

// A name is a letter or an underscore, then letters, digits, underscores and hyphens.
static bool message_is_name(struct slice name) {
    if (!name.length || !(is_ascii_letter((uint8_t)name.at[0]) || name.at[0] == '_')) return false;
    for (uint32_t i = 0; i < name.length; i++) {
        uint8_t c = (uint8_t)name.at[i];
        if (!(is_ascii_alphanumeric(c) || c == '_' || c == '-')) return false;
    }
    return true;
}

// The next piece of a message, which moves `*rest` past it. False on a syntax that the
// message grammar refuses, which also refuses the whole text.
static bool message_next_piece(struct slice *rest, struct message_piece *out) {
    uint32_t end = 0;
    while (end < rest->length && !is_message_special(rest->at[end]))
        end++;
    if (end > 0) {
        *out = (struct message_piece){.text = {rest->at, end}};
        *rest = slice_from(*rest, end);
        return true;
    }
    if (rest->at[0] == '\\') {
        if (rest->length < 2 || !is_message_escapable(rest->at[1])) return false;
        *out = (struct message_piece){.text = {rest->at + 1, 1}};
        *rest = slice_from(*rest, 2);
        return true;
    }
    if (rest->at[0] != '{' || (rest->length > 1 && rest->at[1] == '{')) return false;
    uint32_t close = slice_find(*rest, TEXT("}"), 0);
    if (close == NONE) return false;
    struct slice expression = slice_trim((struct slice){.at = rest->at + 1, .length = close - 1});
    if (expression.length && (expression.at[0] == '#' || expression.at[0] == '/')) return false;
    if (slice_find(expression, TEXT(":"), 0) != NONE || slice_find(expression, TEXT(","), 0) != NONE
        || slice_find(expression, TEXT("@"), 0) != NONE)
        return false;
    struct slice name = expression;
    if (name.length && name.at[0] == '$') {
        name.at++;
        name.length--;
    }
    if (!message_is_name(name)) return false;
    *out = (struct message_piece){
        .text = {rest->at, close + 1},
        .name = name,
        .named = true,
    };
    *rest = slice_from(*rest, close + 1);
    return true;
}

static int message_compare_names(const void *a, const void *b) {
    const struct named_text *x = a, *y = b;
    return slice_compare(x->name, y->name);
}

// The value of the placeholder `name`, or null. The entries are sorted by name.
static const struct named_text *message_find(const struct named_text *entries, uint32_t count,
                                             struct slice name) {
    uint32_t low = 0, high = count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        int order = slice_compare(entries[middle].name, name);
        if (order == 0) return &entries[middle];
        if (order < 0)
            low = middle + 1;
        else
            high = middle;
    }
    return nullptr;
}

// Writes the message filled with `entries` to `out`. With no `out` it only adds the length of
// the result to `*length`. False when the message is malformed.
static bool message_fill(struct slice text, const struct named_text *entries, uint32_t count,
                         struct builder *out, uint64_t *length) {
    struct slice rest = text;
    while (rest.length) {
        struct message_piece piece;
        if (!message_next_piece(&rest, &piece)) return false;
        struct slice shown = piece.text;
        if (piece.named) {
            const struct named_text *found = message_find(entries, count, piece.name);
            if (found) shown = found->text;
        }
        if (out) {
            put(out, shown);
        } else {
            *length += shown.length;
        }
    }
    return true;
}

// The text of `key` in the table at `row`, found by binary search over the keys.
static bool plan_table_text(const struct plan *p, uint32_t row, struct slice key, struct slice *out) {
    struct range texts = locales_texts(p, row);
    uint32_t low = 0, high = texts.count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        uint32_t text = texts.start + middle;
        int order = slice_compare(plan_string(p, texts_key(p, text)), key);
        if (order == 0) {
            *out = plan_string(p, texts_text(p, text));
            return true;
        }
        if (order < 0)
            low = middle + 1;
        else
            high = middle;
    }
    return false;
}

// The text of `key` in the table named `locale`, or in the first table when that one lacks it.
static bool plan_localized(const struct plan *p, struct slice locale, struct slice key, struct slice *out) {
    if (!p->count[TABLE_LOCALES]) return false;
    for (uint32_t row = 0; row < p->count[TABLE_LOCALES]; row++) {
        if (slice_equal(plan_string(p, locales_name(p, row)), locale))
            return plan_table_text(p, row, key, out) || plan_table_text(p, 0, key, out);
    }
    return plan_table_text(p, 0, key, out);
}

// Fills the text named by the first argument with the name and value pairs of the list.
bool call_t(struct call *c, struct value *out) {
    struct slice locale, key;
    const struct value *pairs;
    if (!text_argument(c, 0, &locale) || !text_argument(c, 1, &key) || !list_argument(c, 2, &pairs))
        return false;
    struct slice text;
    if (!plan_localized(c->plan, locale, key, &text)) return refuse_call(c, TRAP_TYPE_MISMATCH);
    uint32_t count = count_of(pairs);
    if (count % 2) return refuse_call(c, TRAP_TYPE_MISMATCH);
    uint32_t pair_count = count / 2;
    struct named_text *entries = allocate(pair_count * sizeof *entries);
    for (uint32_t i = 0; i < pair_count; i++) {
        const struct value *name = item_of(pairs, 2 * i), *value = item_of(pairs, 2 * i + 1);
        if (name->kind != STRING || value->kind != STRING) return refuse_call(c, TRAP_TYPE_MISMATCH);
        entries[i] = (struct named_text){text_of(name), text_of(value)};
    }
    if (pair_count) sort(entries, pair_count, sizeof *entries, message_compare_names);
    for (uint32_t i = 1; i < pair_count; i++) {
        if (slice_equal(entries[i - 1].name, entries[i].name)) return refuse_call(c, TRAP_TYPE_MISMATCH);
    }
    uint64_t length = 0;
    if (!message_fill(text, entries, pair_count, nullptr, &length) || length > MAX_TEXT)
        return refuse_call(c, TRAP_STRING_TOO_LONG);
    struct builder b = {};
    message_fill(text, entries, pair_count, &b, &length);
    return give_text(c, built(&b), out);
}

bool call_format_shortcut(struct call *c, struct value *out) {
    struct slice chord, platform;
    if (!text_argument(c, 0, &chord) || !text_argument(c, 1, &platform)) return false;
    return give_text(c, shortcut_label(chord, platform), out);
}

bool call_canonical_locale(struct call *c, struct value *out) {
    struct slice tag;
    if (!text_argument(c, 0, &tag)) return false;
    struct slice_option canonical = locale_canonical(tag);
    return give_text(c, canonical.some ? canonical.value : TEXT(""), out);
}
