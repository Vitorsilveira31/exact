// contract/lower/src/plurals.rs
#include "lower.h"

static const struct slice_slice_pair RULES_1[] = {{TEXT("one"), TEXT("n < 1 or n = 1")}};
static const struct slice_slice_pair RULES_2[] = {{TEXT("one"), TEXT("n < 2")}};
static const struct slice_slice_pair RULES_3[] = {
    {TEXT("one"), TEXT("n = 0,1 or n < 1 and t = 0.1,0.01,0.001")}};
static const struct slice_slice_pair RULES_4[] = {{TEXT("one"), TEXT("n = 0,1")}};
static const struct slice_slice_pair RULES_5[] = {{TEXT("one"), TEXT("n = 0,1 or n = 11..99")}};
static const struct slice_slice_pair RULES_6[] = {{TEXT("one"), TEXT("n = 1 or n < 2 and n % 1 != 0")}};
static const struct slice_slice_pair RULES_7[] = {{TEXT("one"), TEXT("t = 1 and t != 11")}};
static const struct slice_slice_pair RULES_8[] = {{TEXT("one"), TEXT("t != 4,6,9")}};
static const struct slice_slice_pair RULES_9[] = {
    {TEXT("zero"), TEXT("n % 10 = 0 or n % 100 = 11..19 or t = .11,.12,.13,.14,.15,.16,.17,.18,.19")},
    {TEXT("one"), TEXT("n % 10 = 1 and n % 100 != 11 or n % 1 != 0 and t = 1 and t != .11")},
};
static const struct slice_slice_pair RULES_10[] = {{TEXT("zero"), TEXT("n = 0")},
                                                   {TEXT("one"), TEXT("n < 2 and n != 0")}};
static const struct slice_slice_pair RULES_11[] = {{TEXT("zero"), TEXT("n = 0")},
                                                   {TEXT("one"), TEXT("n = 1")}};
static const struct slice_slice_pair RULES_12[] = {{TEXT("one"), TEXT("n = 1 or n < 1 and n != 0")},
                                                   {TEXT("two"), TEXT("n = 2")}};
static const struct slice_slice_pair RULES_13[] = {{TEXT("one"), TEXT("n = 1")},
                                                   {TEXT("two"), TEXT("n = 2")}};
static const struct slice_slice_pair RULES_14[] = {{TEXT("one"), TEXT("n < 1 or n = 1")},
                                                   {TEXT("few"), TEXT("n = 2..10")}};
static const struct slice_slice_pair RULES_15[] = {
    {TEXT("one"), TEXT("n = 1")},
    {TEXT("few"), TEXT("n = 0 or n % 1 != 0 or n != 1 and n % 100 = 1..19")},
};
static const struct slice_slice_pair RULES_16[] = {
    {TEXT("one"), TEXT("t = 1 and t != 11")},
    {TEXT("few"), TEXT("t = 2,3,4 and t != 12,13,14")},
};
static const struct slice_slice_pair RULES_17[] = {{TEXT("one"), TEXT("n < 2")},
                                                   {TEXT("many"), TEXT("n != 0 and n % 1000000 = 0")}};
static const struct slice_slice_pair RULES_18[] = {{TEXT("one"), TEXT("n = 1")},
                                                   {TEXT("many"), TEXT("n != 0 and n % 1000000 = 0")}};
static const struct slice_slice_pair RULES_19[] = {
    {TEXT("one"), TEXT("n = 1,11")},
    {TEXT("two"), TEXT("n = 2,12")},
    {TEXT("few"), TEXT("n = 3..10,13..19")},
};
static const struct slice_slice_pair RULES_20[] = {
    {TEXT("one"), TEXT("n % 100 = 1")},
    {TEXT("two"), TEXT("n % 100 = 2")},
    {TEXT("few"), TEXT("n % 100 = 3..4 or n % 1 != 0")},
};
static const struct slice_slice_pair RULES_21[] = {
    {TEXT("one"), TEXT("n % 100 = 1 or t = 01,.1")},
    {TEXT("two"), TEXT("n % 100 = 2 or t = 02,.2")},
    {TEXT("few"), TEXT("n % 100 = 3..4 or t = 03,04,.3,.4")},
};
static const struct slice_slice_pair RULES_22[] = {
    {TEXT("one"), TEXT("n = 1")},
    {TEXT("few"), TEXT("n = 2..4")},
    {TEXT("many"), TEXT("n % 1 != 0")},
};
static const struct slice_slice_pair RULES_23[] = {
    {TEXT("one"), TEXT("n = 1")},
    {TEXT("few"), TEXT("n % 10 = 2..4 and n % 100 != 12..14")},
    {TEXT("many"), TEXT("n != 1 and n % 10 = 0..1 or n % 10 = 5..9 or n % 100 = 12..14")},
};
static const struct slice_slice_pair RULES_24[] = {
    {TEXT("one"), TEXT("n % 10 = 1 and n % 100 != 11")},
    {TEXT("few"), TEXT("n % 10 = 2..4 and n % 100 != 12..14")},
    {TEXT("many"), TEXT("n % 10 = 0 or n % 10 = 5..9 or n % 100 = 11..14")},
};
static const struct slice_slice_pair RULES_25[] = {
    {TEXT("one"), TEXT("n % 10 = 1 and n % 100 != 11..19")},
    {TEXT("few"), TEXT("n % 10 = 2..9 and n % 100 != 11..19")},
    {TEXT("many"), TEXT("n % 1 != 0")},
};
static const struct slice_slice_pair RULES_26[] = {
    {TEXT("one"), TEXT("n % 10 = 1 and n % 100 != 11,71,91")},
    {TEXT("two"), TEXT("n % 10 = 2 and n % 100 != 12,72,92")},
    {TEXT("few"), TEXT("n % 10 = 3..4,9 and n % 100 != 10..19,70..79,90..99")},
    {TEXT("many"), TEXT("n != 0 and n % 1000000 = 0")},
};
static const struct slice_slice_pair RULES_27[] = {
    {TEXT("one"), TEXT("n = 1")},
    {TEXT("two"), TEXT("n = 2")},
    {TEXT("few"), TEXT("n = 0 or n % 100 = 3..10")},
    {TEXT("many"), TEXT("n % 100 = 11..19")},
};
static const struct slice_slice_pair RULES_28[] = {
    {TEXT("one"), TEXT("n = 1")},
    {TEXT("two"), TEXT("n = 2")},
    {TEXT("few"), TEXT("n = 3..6")},
    {TEXT("many"), TEXT("n = 7..10")},
};
static const struct slice_slice_pair RULES_29[] = {
    {TEXT("one"), TEXT("n % 10 = 1")},
    {TEXT("two"), TEXT("n % 10 = 2")},
    {TEXT("few"), TEXT("n % 20 = 0")},
    {TEXT("many"), TEXT("n % 1 != 0")},
};
static const struct slice_slice_pair RULES_30[] = {
    {TEXT("zero"), TEXT("n = 0")},
    {TEXT("one"), TEXT("n = 1")},
    {TEXT("two"), TEXT("n % 100 = 2,22,42,62,82 or n % 1000 = 0 and n % 100000 = "
                       "1000..20000,40000,60000,80000 or n % 1000000 = 100000")},
    {TEXT("few"), TEXT("n % 100 = 3,23,43,63,83")},
    {TEXT("many"), TEXT("n != 1 and n % 100 = 1,21,41,61,81")},
};
static const struct slice_slice_pair RULES_31[] = {
    {TEXT("zero"), TEXT("n = 0")},
    {TEXT("one"), TEXT("n = 1")},
    {TEXT("two"), TEXT("n = 2")},
    {TEXT("few"), TEXT("n % 100 = 3..10")},
    {TEXT("many"), TEXT("n % 100 = 11..99")},
};
static const struct slice_slice_pair RULES_32[] = {
    {TEXT("zero"), TEXT("n = 0")}, {TEXT("one"), TEXT("n = 1")},  {TEXT("two"), TEXT("n = 2")},
    {TEXT("few"), TEXT("n = 3")},  {TEXT("many"), TEXT("n = 6")},
};
static const struct slice_slice_slice_pair_list_pair RULES_33[] = {
    {TEXT("bm bo dz hnj id ig ii in ja jbo jv jw kde kea km ko lkt lo ms my nqo osa sah ses sg su th to tpi "
          "vi wo yo yue zh"),
     {}},
    {TEXT("am as bn doi fa gu hi kn kok pcm zu"), {(void *)RULES_1, 1, 0}},
    {TEXT("ff hy kab"), {(void *)RULES_2, 1, 0}},
    {TEXT("si"), {(void *)RULES_3, 1, 0}},
    {TEXT("ak bho csw guw ln mg nso pa ti wa"), {(void *)RULES_4, 1, 0}},
    {TEXT("tzm"), {(void *)RULES_5, 1, 0}},
    {TEXT("da"), {(void *)RULES_6, 1, 0}},
    {TEXT("is mk"), {(void *)RULES_7, 1, 0}},
    {TEXT("ceb fil tl"), {(void *)RULES_8, 1, 0}},
    {TEXT("lv prg"), {(void *)RULES_9, 2, 0}},
    {TEXT("lag"), {(void *)RULES_10, 2, 0}},
    {TEXT("blo cv ksh"), {(void *)RULES_11, 2, 0}},
    {TEXT("he iw"), {(void *)RULES_12, 2, 0}},
    {TEXT("iu naq sat se sma smi smj smn sms"), {(void *)RULES_13, 2, 0}},
    {TEXT("shi"), {(void *)RULES_14, 2, 0}},
    {TEXT("mo ro"), {(void *)RULES_15, 2, 0}},
    {TEXT("bs hr sh sr"), {(void *)RULES_16, 2, 0}},
    {TEXT("fr pt"), {(void *)RULES_17, 2, 0}},
    {TEXT("ca es it lld pt-pt scn vec"), {(void *)RULES_18, 2, 0}},
    {TEXT("gd"), {(void *)RULES_19, 3, 0}},
    {TEXT("sl"), {(void *)RULES_20, 3, 0}},
    {TEXT("dsb hsb"), {(void *)RULES_21, 3, 0}},
    {TEXT("cs sk"), {(void *)RULES_22, 3, 0}},
    {TEXT("pl"), {(void *)RULES_23, 3, 0}},
    {TEXT("be ru uk"), {(void *)RULES_24, 3, 0}},
    {TEXT("lt"), {(void *)RULES_25, 3, 0}},
    {TEXT("br"), {(void *)RULES_26, 4, 0}},
    {TEXT("mt"), {(void *)RULES_27, 4, 0}},
    {TEXT("ga"), {(void *)RULES_28, 4, 0}},
    {TEXT("gv"), {(void *)RULES_29, 4, 0}},
    {TEXT("kw"), {(void *)RULES_30, 5, 0}},
    {TEXT("ar ars"), {(void *)RULES_31, 5, 0}},
    {TEXT("cy"), {(void *)RULES_32, 5, 0}},
};
const struct slice_slice_slice_pair_list_pair_list RULES = {(void *)RULES_33, 33, 0};

static const struct slice_slice_pair DEFAULT_RULES[] = {{TEXT("one"), TEXT("n = 1")}};

LIST(plurals_labels, struct label);

// plurals.rs:213-223
struct slice_slice_pair_list plurals_rules(struct slice locale) {
    struct slice tag = slice_ascii_lower(locale);
    struct slice language = slice_split(tag, TEXT("-")).at[0];
    struct slice names[] = {tag, language};
    for (uint32_t i = 0; i < 2; i++) {
        EACH (row, RULES)
            if (slice_list_has(slice_split(row->first, TEXT(" ")), names[i]))
                return row->second;
    }
    return (struct slice_slice_pair_list){(void *)DEFAULT_RULES, 1, 0};
}

static struct slice_option arms_text(struct arm_key_slice_pair_list arms, struct arm_key at) {
    EACH (pair, arms)
        if (arm_key_equal(pair->first, at))
            return (struct slice_option){true, pair->second};
    return (struct slice_option){};
}

// Adds an arm: the test leads to `text`, and the arm's key is the entry's key with the arm's name.
static void arms_add(struct arms *out, struct slice key, struct plurals_test test, struct slice name,
                     struct slice text) {
    struct slice full = format("{}\x1f{}", key, name);
    PUSH(&out->tests, {test, full});
    PUSH(&out->texts, {full, text});
}

// plurals.rs:242-283
struct arms plurals_arms(struct slice key, struct slice locale, struct slice text) {
    struct arms out = {};
    // The loader refused every message that does not compile.
    struct i18n_message message = {};
    struct slice error = {};
    if (!i18n_compile_message(text, &message, &error) || message.kind != I18N_MESSAGE_MATCH) {
        PUSH(&out.texts, {key, text});
        return out;
    }
    EACH (pair, message.match.arms) {
        switch (pair->first.kind) {
        case ARM_KEY_NUMBER:
            arms_add(&out, key, (struct plurals_test){PLURALS_TEST_NUMBER, .number = pair->first.number},
                     format("{}", pair->first.number), pair->second);
            break;
        case ARM_KEY_TEXT:
            arms_add(&out, key, (struct plurals_test){PLURALS_TEST_TEXT, .text = pair->first.text},
                     pair->first.text, pair->second);
            break;
        case ARM_KEY_CATEGORY:
        case ARM_KEY_ANY:
            break;
        }
    }
    struct slice_list missing = {};
    EACH (category, plurals_rules(locale)) {
        struct slice_option found = arms_text(
            message.match.arms, (struct arm_key){.kind = ARM_KEY_CATEGORY, .category = category->first});
        if (found.some)
            arms_add(&out, key, (struct plurals_test){PLURALS_TEST_CATEGORY, .category = category->second},
                     category->first, found.value);
        else
            PUSH(&missing, category->second);
    }
    struct slice_option rest = arms_text(message.match.arms, (struct arm_key){.kind = ARM_KEY_ANY});
    struct slice_option other =
        arms_text(message.match.arms, (struct arm_key){.kind = ARM_KEY_CATEGORY, .category = TEXT("other")});
    if (other.some && !missing.count)
        rest = other;
    else if (other.some)
        arms_add(&out, key, (struct plurals_test){PLURALS_TEST_OTHER, .other = missing}, TEXT("other"),
                 other.value);
    PUSH(&out.texts, {key, rest.value});
    return out;
}

// The order of the tests, as Rust derives it: by variant, then by payload.
static int choice_test_order(struct plurals_test a, struct plurals_test b) {
    if (a.kind != b.kind)
        return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case PLURALS_TEST_NUMBER:
        return (a.number > b.number) - (a.number < b.number);
    case PLURALS_TEST_TEXT:
        return slice_compare(a.text, b.text);
    case PLURALS_TEST_CATEGORY:
        return slice_compare(a.category, b.category);
    case PLURALS_TEST_OTHER:
        for (uint32_t i = 0; i < a.other.count && i < b.other.count; i++) {
            int order = slice_compare(a.other.at[i], b.other.at[i]);
            if (order)
                return order;
        }
        return (a.other.count > b.other.count) - (a.other.count < b.other.count);
    }
    UNREACHABLE("a plural test");
}

// The order of a group's tests: lexicographic, a prefix first, each test then its text.
static int choice_tests_order(struct plurals_test_slice_pair_list a, struct plurals_test_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = choice_test_order(a.at[i].first, b.at[i].first);
        if (!order)
            order = slice_compare(a.at[i].second, b.at[i].second);
        if (order)
            return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}

// Groups with fewer locales come first; within a count, the order of their tests.
static int choice_group_order(void *context, const void *a, const void *b) {
    (void)context;
    const struct plurals_test_slice_pair_list_slice_list_pair *x = a;
    const struct plurals_test_slice_pair_list_slice_list_pair *y = b;
    if (x->second.count != y->second.count)
        return x->second.count < y->second.count ? -1 : 1;
    return choice_tests_order(x->first, y->first);
}

static void choice_add_group(struct plurals_test_slice_pair_list_slice_list_pair_list *groups,
                             struct plurals_test_slice_pair_list tests, struct slice locale) {
    EACH (group, *groups)
        if (choice_tests_order(group->first, tests) == 0) {
            PUSH(&group->second, locale);
            return;
        }
    struct plurals_test_slice_pair_list_slice_list_pair fresh = {tests, {}};
    PUSH(&fresh.second, locale);
    PUSH(groups, fresh);
}

// plurals.rs:301-327
struct plurals_choice_option plurals_choice(const struct strings_strings *strings, struct slice key) {
    struct slice_slice_map base_table = strings_strings_base_table(strings);
    struct slice *base_text = slice_slice_map_get(base_table, key);
    if (!base_text)
        UNREACHABLE("a key of the base table");
    struct slice_option selector = {};
    struct plurals_test_slice_pair_list_slice_list_pair_list groups = {};
    EACH (table, strings->tables) {
        // A table without the key shows the base's text, chosen as the base chooses it.
        struct slice *found = slice_slice_map_get(table->value, key);
        struct slice locale_of_text = found ? table->key : strings->base;
        struct slice text = found ? *found : *base_text;
        struct i18n_message message = {};
        struct slice error = {};
        if (i18n_compile_message(text, &message, &error) && message.kind == I18N_MESSAGE_MATCH)
            selector = (struct slice_option){true, message.match.selector};
        choice_add_group(&groups, plurals_arms(key, locale_of_text, text).tests, table->key);
    }
    SORT_WITH(&groups, choice_group_order, nullptr);
    bool any_test = false;
    bool plural = false;
    EACH (group, groups) {
        EACH (test, group->first) {
            any_test = true;
            plural |= test->first.kind == PLURALS_TEST_CATEGORY || test->first.kind == PLURALS_TEST_OTHER;
        }
    }
    if (!any_test || !selector.some)
        return (struct plurals_choice_option){};
    return (struct plurals_choice_option){true, {selector.value, plural, groups}};
}

struct plurals_choice_locale {
    uint32_t locale;
    struct plan_builder *b;
};

static void choice_locale_eq(void *context, struct asm_ *asm_, struct slice name) {
    struct plurals_choice_locale *c = context;
    asm__simple(asm__str(asm__load_slot(asm_, c->locale), plan_builder_str(c->b, name)), OPCODE_EQ);
}

// plurals.rs:331-355
void plurals_choice_emit(const struct plurals_choice *self, struct slice key, uint32_t locale,
                         const struct plurals_selector *at, struct asm_ *asm_, struct plan_builder *b) {
    struct plurals_test_slice_pair_list_slice_list_pair *common = LAST(self->groups);
    if (!common)
        UNREACHABLE("a table");
    struct plurals_labels ends = {};
    for (uint32_t i = 0; i + 1 < self->groups.count; i++) {
        const struct plurals_test_slice_pair_list_slice_list_pair *group = &self->groups.at[i];
        struct plurals_choice_locale test = {locale, b};
        plurals_fold_slice(asm_, group->second, true, choice_locale_eq, &test);
        struct label next = asm__label(asm_);
        struct label end = asm__label(asm_);
        asm__jump_if_false(asm_, next);
        plurals_arm(key, group->first, at, asm_, b);
        asm__place(asm__jump(asm_, end), next);
        PUSH(&ends, end);
    }
    plurals_arm(key, common->first, at, asm_, b);
    EACH (end, ends)
        asm__place(asm_, *end);
}

struct plurals_arm_rules {
    struct plan_builder *b;
    const struct plurals_selector *at;
};

static void arm_rule_holds(void *context, struct asm_ *asm_, struct slice rule) {
    const struct plurals_arm_rules *r = context;
    plurals_holds(asm_, r->b, rule, r->at);
}

// The tests of one arm, each with its text: the first that holds chooses it.
// plurals.rs:358-391
void plurals_arm(struct slice key, struct plurals_test_slice_pair_list tests,
                 const struct plurals_selector *at, struct asm_ *asm_, struct plan_builder *b) {
    struct plurals_labels ends = {};
    EACH (test, tests) {
        switch (test->first.kind) {
        case PLURALS_TEST_NUMBER:
            asm__simple(asm__number(asm__load_local(asm_, at->value), (double)test->first.number), OPCODE_EQ);
            break;
        case PLURALS_TEST_TEXT:
            asm__load_local(asm_, at->value);
            if (!at->text)
                asm__call(asm_, STDLIB_TO_STRING);
            asm__simple(asm__str(asm_, plan_builder_str(b, test->first.text)), OPCODE_EQ);
            break;
        case PLURALS_TEST_CATEGORY:
            plurals_holds(asm_, b, test->first.category, at);
            break;
        case PLURALS_TEST_OTHER: {
            struct plurals_arm_rules rules = {b, at};
            plurals_fold_slice(asm_, test->first.other, true, arm_rule_holds, &rules);
            asm__simple(asm_, OPCODE_NOT);
            break;
        }
        }
        struct label next = asm__label(asm_);
        struct label end = asm__label(asm_);
        asm__jump_if_false(asm_, next);
        asm__str(asm_, plan_builder_str(b, test->second));
        asm__place(asm__jump(asm_, end), next);
        PUSH(&ends, end);
    }
    asm__str(asm_, plan_builder_str(b, key));
    EACH (end, ends)
        asm__place(asm_, *end);
}

// plurals.rs:394-412
static void fold_opcode_from(struct asm_ *asm_, const enum opcode *tests, uint32_t count, bool any,
                             void (*emit)(void *context, struct asm_ *, enum opcode), void *context) {
    if (!count)
        return;
    emit(context, asm_, tests[0]);
    if (count == 1)
        return;
    struct label other = asm__label(asm_);
    struct label end = asm__label(asm_);
    asm__jump_if_false(asm_, other);
    if (any) {
        asm__place(asm__jump(asm__bool(asm_, true), end), other);
        fold_opcode_from(asm_, tests + 1, count - 1, any, emit, context);
    } else {
        fold_opcode_from(asm_, tests + 1, count - 1, any, emit, context);
        asm__bool(asm__place(asm__jump(asm_, end), other), false);
    }
    asm__place(asm_, end);
}

// plurals.rs:394-412
void plurals_fold_opcode(struct asm_ *asm_, struct opcode_list tests, bool any,
                         void (*emit)(void *context, struct asm_ *, enum opcode), void *context) {
    fold_opcode_from(asm_, tests.at, tests.count, any, emit, context);
}

static void fold_slice_from(struct asm_ *asm_, const struct slice *tests, uint32_t count, bool any,
                            void (*emit)(void *context, struct asm_ *, struct slice), void *context) {
    if (!count)
        return;
    emit(context, asm_, tests[0]);
    if (count == 1)
        return;
    struct label other = asm__label(asm_);
    struct label end = asm__label(asm_);
    asm__jump_if_false(asm_, other);
    if (any) {
        asm__place(asm__jump(asm__bool(asm_, true), end), other);
        fold_slice_from(asm_, tests + 1, count - 1, any, emit, context);
    } else {
        fold_slice_from(asm_, tests + 1, count - 1, any, emit, context);
        asm__bool(asm__place(asm__jump(asm_, end), other), false);
    }
    asm__place(asm_, end);
}

// plurals.rs:394-412
void plurals_fold_slice(struct asm_ *asm_, struct slice_list tests, bool any,
                        void (*emit)(void *context, struct asm_ *, struct slice), void *context) {
    fold_slice_from(asm_, tests.at, tests.count, any, emit, context);
}

struct plurals_holds_args {
    struct plan_builder *b;
    uint16_t size;
};

static void holds_relation(void *context, struct asm_ *asm_, struct slice test) {
    const struct plurals_holds_args *h = context;
    plurals_relation(asm_, h->b, test, h->size);
}

static void holds_all(void *context, struct asm_ *asm_, struct slice all) {
    plurals_fold_slice(asm_, slice_split(all, TEXT(" and ")), false, holds_relation, context);
}

// plurals.rs:414-423
void plurals_holds(struct asm_ *asm_, struct plan_builder *b, struct slice rule,
                   const struct plurals_selector *at) {
    if (!at->size.some)
        UNREACHABLE("a plural reads the absolute value");
    struct plurals_holds_args h = {b, at->size.value};
    plurals_fold_slice(asm_, slice_split(rule, TEXT(" or ")), true, holds_all, &h);
}

// A number of a plural rule: the rules are written with numbers only.
static double rule_number(struct slice text) {
    double n = 0;
    if (!slice_f64(text, &n))
        UNREACHABLE("a number in a plural rule");
    return n;
}

// The side of a relation that the rule tests: the local, or its remainder by `modulus`.
struct plurals_relation_args {
    struct plan_builder *b;
    uint16_t size;
    bool t;
    bool modulo;
    double modulus;
};

static void relation_value(struct asm_ *asm_, const struct plurals_relation_args *r) {
    asm__load_local(asm_, r->size);
    if (r->modulo)
        asm__simple(asm__number(asm_, r->modulus), OPCODE_REM);
}

struct plurals_range_args {
    const struct plurals_relation_args *r;
    double low;
    double high;
};

static void range_test(void *context, struct asm_ *asm_, enum opcode op) {
    const struct plurals_range_args *g = context;
    relation_value(asm_, g->r);
    double n = op == OPCODE_GE ? g->low : op == OPCODE_LE ? g->high : 1.0;
    asm__simple(asm__number(asm_, n), op);
    if (op == OPCODE_REM)
        asm__simple(asm__number(asm_, 0.0), OPCODE_EQ);
}

static void relation_one(void *context, struct asm_ *asm_, struct slice one) {
    const struct plurals_relation_args *r = context;
    struct slice low = {};
    struct slice high = {};
    if (r->t) {
        asm__call(asm__load_local(asm_, r->size), STDLIB_TO_STRING);
        asm__call(asm__str(asm_, plan_builder_str(r->b, one)), STDLIB_ENDS_WITH);
    } else if (slice_split_once(one, TEXT(".."), &low, &high)) {
        struct plurals_range_args range = {r, rule_number(low), rule_number(high)};
        plurals_fold_opcode(asm_, LIST_OF(struct opcode_list, OPCODE_GE, OPCODE_LE, OPCODE_REM), false,
                            range_test, &range);
    } else {
        relation_value(asm_, r);
        asm__simple(asm__number(asm_, rule_number(one)), OPCODE_EQ);
    }
}

// plurals.rs:425-475
void plurals_relation(struct asm_ *asm_, struct plan_builder *b, struct slice test, uint16_t size) {
    struct slice_list words = slice_split(test, TEXT(" "));
    struct slice_list left = {words.at, words.count - 2, 0};
    struct slice op = words.at[words.count - 2];
    struct slice right = words.at[words.count - 1];
    struct plurals_relation_args r = {b, size, left.count == 1 && slice_is(left.at[0], "t"), false, 0};
    if (left.count == 3 && slice_is(left.at[1], "%")) {
        r.modulo = true;
        r.modulus = rule_number(left.at[2]);
    }
    if (slice_is(op, "<")) {
        relation_value(asm_, &r);
        asm__simple(asm__number(asm_, rule_number(right)), OPCODE_LT);
        return;
    }
    plurals_fold_slice(asm_, slice_split(right, TEXT(",")), true, relation_one, &r);
    if (slice_is(op, "!="))
        asm__simple(asm_, OPCODE_NOT);
}
