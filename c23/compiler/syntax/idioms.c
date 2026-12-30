// contract/syntax/src/idioms.rs
#include "syntax.h"

static const struct slice IDIOMS_METHODS_1[] = {
    TEXT("isEmpty"), TEXT("toString"),    TEXT("includes"),    TEXT("startsWith"), TEXT("endsWith"),
    TEXT("trim"),    TEXT("toLowerCase"), TEXT("toUpperCase"), TEXT("normalize"),  TEXT("slice"),
    TEXT("concat"),  TEXT("indexOf"),     TEXT("split"),       TEXT("replaceAll"), TEXT("at"),
    TEXT("map"),     TEXT("filter"),      TEXT("join"),        TEXT("toFixed"),    TEXT("flat"),
};
const struct slice_list IDIOMS_METHODS = {(void *)IDIOMS_METHODS_1, 20, 0};

static struct slice_option idioms_nearest_method(struct slice name);

// idioms.rs:39-41
bool idioms_is_method(struct slice name) {
    return slice_list_has(IDIOMS_METHODS, name);
}

// idioms.rs:45-59
struct slice idioms_method_form(struct slice name, struct expr_list args) {
    struct slice recv = (args.count && args.at[0].kind == EXPR_IDENT) ? args.at[0].ident.name : TEXT("x");
    if (slice_is(name, "length"))
        return format("write `{}.length`: a list's or text's length is its `.length`, as on the web", recv);
    struct slice rest = args.count > 1 ? TEXT("…") : (struct slice){};
    return format("write `{}.{}({})`: `{}` is called on its value, as the web's method is", recv, name, rest,
                  name);
}

// idioms.rs:63-69
struct slice idioms_argument(struct slice name, size_t i) {
    bool method = idioms_is_method(name) || slice_is(name, "length");
    if (method && i == 0)
        return format("the value before `.{}`", name);
    if (method)
        return format("argument {} of `.{}(…)`", i, name);
    return format("argument {} of `{}`", i + 1, name);
}

// idioms.rs:73-95
struct slice idioms_method_fix(struct slice name) {
    if (idioms_is_method(name))
        return format("call it: `.{}(…)`", name);
    if (slice_is(name, "replace"))
        return TEXT("write `s.replaceAll(find, with)`: the web's `replaceAll` with a string `find`; "
                    "Contract has no regular expressions");
    // `Date.now()`, `performance.now()`.
    if (slice_is(name, "now"))
        return NOW_REFUSED;
    // @ref LLP 1116.016 §5 — Exact's function, as `sum` is.
    if (slice_is(name, "sortBy"))
        return TEXT("write `sortBy(xs, x => key)`: Exact's own function, not a method of the list "
                    "(a method is TypeScript's, and TypeScript has no `sortBy`)");
    if (slice_is(name, "firstGraphemes"))
        return TEXT("write `firstGraphemes(text, n)`: Exact's own function, not a method of the text");
    if (slice_in(name, "foldAccents", "graphemes", "isIdeographic"))
        return format("write `{}(text)`: Exact's own function, not a method of the text", name);
    struct slice_option why = idioms_refusal(name);
    if (why.some)
        return why.value;
    struct slice_option near = idioms_nearest_method(name);
    if (near.some)
        return format("did you mean `.{}(…)`?", near.value);
    return format("`.` reads a record's field, and `{}` is not one of the methods Contract has "
                  "(`contract vocab {}` says what is)",
                  name, name);
}

// idioms.rs:98-105
struct slice_option idioms_method_replacement(struct slice name) {
    if (slice_is(name, "contains"))
        return (struct slice_option){true, TEXT("includes")};
    if (slice_is(name, "replace"))
        return (struct slice_option){true, TEXT("replaceAll")};
    if (slice_is(name, "substring"))
        return (struct slice_option){true, TEXT("slice")};
    return (struct slice_option){};
}

// idioms.rs:109-128
struct slice idioms_optional_call_fix(struct slice name) {
    struct slice value;
    if (slice_is(name, "length"))
        value = TEXT("some(v.length)");
    // These give an option already.
    else if (slice_in(name, "at", "find"))
        value = format("v.{}(…)", name);
    else if (slice_in(name, "some", "every", "prepend", "append", "toggle"))
        value = format("some(v.{}(…))", name);
    else if (idioms_is_method(name))
        value = format("some(v.{}(…))", name);
    else if (slice_in(name, "isSome", "isNone"))
        return format(": `{}` asks the option, so write `x.{}()`", name, name);
    else if (slice_is(name, "sortBy"))
        value = TEXT("some(sortBy(v, …))");
    else {
        struct slice_option method = idioms_method_replacement(name);
        if (!method.some) {
            struct slice_option why = idioms_refusal(name);
            if (!why.some)
                return (struct slice){};
            return format(": unwrap the option with `match` first. {}", why.value);
        }
        value = format("some(v.{}(…))", method.value);
    }
    return format(": write `match x {{ case some(v) => {}, case none => none }}`", value);
}

// idioms.rs:131-157
// The method a misspelling means: one edit away (or a swapped pair), ignoring case.
static struct slice_option idioms_nearest_method(struct slice name) {
    struct slice lowered_name = slice_lower(name);
    struct u32_list a = {};
    for (uint32_t i = 0; i < lowered_name.length;) {
        uint32_t c = next_code_point(lowered_name, &i);
        PUSH(&a, c);
    }
    for (uint32_t k = 0; k < IDIOMS_METHODS.count; k++) {
        struct slice m = IDIOMS_METHODS.at[k];
        struct slice lowered_m = slice_lower(m);
        struct u32_list b = {};
        for (uint32_t i = 0; i < lowered_m.length;) {
            uint32_t c = next_code_point(lowered_m, &i);
            PUSH(&b, c);
        }
        const struct u32_list *shorter = a.count <= b.count ? &a : &b;
        const struct u32_list *longer = a.count <= b.count ? &b : &a;
        uint32_t extra = longer->count - shorter->count;
        bool near = false;
        if (extra == 0) {
            uint32_t differences = 0, first = 0, second = 0;
            for (uint32_t i = 0; i < a.count; i++) {
                if (a.at[i] == b.at[i])
                    continue;
                if (differences == 0)
                    first = i;
                else if (differences == 1)
                    second = i;
                differences++;
            }
            near = differences == 1
                   || (differences == 2 && second == first + 1 && a.at[first] == b.at[second]
                       && a.at[second] == b.at[first]);
        } else if (extra == 1) {
            for (uint32_t skip = 0; skip < longer->count && !near; skip++) {
                near = true;
                for (uint32_t j = 0; j < shorter->count && near; j++)
                    near = shorter->at[j] == longer->at[j < skip ? j : j + 1];
            }
        }
        if (near)
            return (struct slice_option){true, m};
    }
    return (struct slice_option){};
}

// idioms.rs:161-242
struct slice_option idioms_refusal(struct slice name) {
    // `findIndex` is a composition over `.map` and `.indexOf`; `.find`, `.some`,
    // and `.every` are first-class list methods (`LLP 1218.000` D2).
    if (slice_is(name, "findIndex"))
        return (struct slice_option){true,
                                     TEXT("`findIndex` is refused: write `xs.map(x => …).indexOf(true)`, "
                                          "`-1` for none, or compute it in the data source and hand the view "
                                          "the result")};
    // @ref LLP 1116.016 §5 — a comparator's result is left to each
    // engine when it is inconsistent; one key, stable, is the same everywhere.
    if (slice_in(name, "sort", "toSorted"))
        return (struct slice_option){
            true,
            format("`{}` is refused: a list is never changed in place, and a comparator is not Contract's; "
                   "write "
                   "`sortBy(xs, x => x.name)`, a stable sort by one number or string key (`sortBy(xs, x => "
                   "x.count, "
                   "\"desc\")` for descending, equal keys keeping their order, so a second key is an earlier "
                   "`sortBy`). A locale's collation, a stored or canonical order, and rows the view has not "
                   "loaded "
                   "are still the data module's: order the list in the data source and name the order where "
                   "the view "
                   "reads it (`resource tasks = loadTasksByDueDate()`)",
                   name)};
    // LLP 1116.016 §7: view-only authors need the descending or reversed list form
    // named explicitly, since sorting only in the data source does not cover views
    // that present a list last to first.
    if (slice_in(name, "reverse", "toReversed"))
        return (struct slice_option){
            true,
            format(
                "`{}` is refused: a list the view holds reads last to first as `sortBy(xs, (x, i) => i, "
                "\"desc\")`, a step an item; a stored order is the data module's: order the list in the data "
                "source and name the order where the view reads it (`resource tasks = loadTasksByDueDate()`)",
                name)};
    if (slice_in(name, "reduce", "reduceRight"))
        return (struct slice_option){true, format("`{}` is refused: a total is `sum(xs)`, or `sum(xs.map(x "
                                                  "=> …))` over a field; compute any other "
                                                  "fold in the data source and hand the view the result",
                                                  name)};
    // `flat` joined the roster at depth 1 (2026-10-17); `flatMap` is it
    // after `map` when the callback returns a list, and `map` alone when
    // it returns one value, which `flatMap` keeps as it is.
    if (slice_is(name, "flatMap"))
        return (struct slice_option){
            true, TEXT("`flatMap` is refused: when the callback returns a list, write `xs.map(x => "
                       "…).flat()`, which "
                       "joins them; when it returns one value, `xs.map(x => …)` is the same list")};
    if (slice_in(name, "findLast", "forEach"))
        return (struct slice_option){
            true,
            format("`{}` is refused (lists have `map`, `filter`, `join`, `concat`, `slice`, `includes` and "
                   "`indexOf`); compute it in the data source and hand the view the result, as the crypto "
                   "port keeps "
                   "`lo` and `hi` beside its series",
                   name)};
    // @ref LLP 1088 D7.4 — the web's string and list spellings an agent
    // reaches for first, each with what to write today.
    if (slice_in(name, "push", "append", "unshift"))
        return (struct slice_option){
            true, format("a list is a value in Contract, not changed in place: `{}` is `concat`, as in "
                         "`xs = xs.concat([x])`; a router's is `push(nav, location)`",
                         name)};
    // @ref LLP 1116.016 D5 — each edit means what the refused form did, or says what differs.
    if (slice_is(name, "localeCompare"))
        return (struct slice_option){
            true,
            TEXT("Contract has no locale order (it would differ by device): `a < b` compares by UTF-16 code "
                 "unit, as TypeScript's `<` does; an order for people to read is the data source's")};
    if (slice_in(name, "floor", "ceil", "round", "sin", "cos", "sqrt", "cbrt", "exp", "log"))
        return (struct slice_option){
            true, format("write `{}(n)`: `Math.{}(n)`, written as a function", name, name)};
    // @ref LLP 1027.000 D1 — a draw is a pure function of a seed passed in.
    if (slice_is(name, "random"))
        return (struct slice_option){
            true,
            TEXT(
                "Contract has no ambient randomness: a draw comes from a seed passed to a pure function. For "
                "rolls in an expression, copy `roll(seed, k, n)` from docs/recipes/random-rolls.md: "
                "`1 + roll(time.seed, rolls, 6)` is a die, with `time` an `exactTime()` resource and `rolls` "
                "a "
                "counter in state; a deal or a shuffle is the data module's "
                "(docs/recipes/random-and-shuffle.md)")};
    if (slice_is(name, "String"))
        return (struct slice_option){true, TEXT("write `x.toString()`, or a template, `` `${x}` ``")};
    if (slice_in(name, "useState", "useMemo"))
        return (struct slice_option){true, format("Contract has no `{}`. Use `state` for values an `action` "
                                                  "updates and `derive` for computed values",
                                                  name)};
    if (slice_in(name, "useEffect", "watch", "effect", "onChange"))
        return (struct slice_option){
            true, format("Contract has no `{}`. For a side effect, write `task observe key=page:` and indent "
                         "`change(reveal)` below it. `reveal` runs on activation and when `page` changes, "
                         "without a delay. "
                         "Pending changes coalesce into one run that reads the latest value. Use `derive` "
                         "for computed "
                         "values",
                         name)};
    if (slice_in(name, "substring", "substr"))
        return (struct slice_option){
            true,
            format("`{}` is not in Contract: write `s.slice(start, end)`, the web's `String.prototype.slice`",
                   name)};
    if (slice_in(name, "prefix", "take"))
        return (struct slice_option){
            true,
            TEXT(
                "write `firstGraphemes(text, n)` for the first n characters of a text as people see them, or "
                "`xs.slice(0, n)` for the first n items of a list")};
    if (slice_is(name, "charAt"))
        return (struct slice_option){
            true,
            TEXT("write `firstGraphemes(text, 1)` for the first character of a text as people see it, or "
                 "`text.slice(i, i + 1)` for the UTF-16 code unit at an `i` of 0 or more")};
    if (slice_in(name, "padStart", "padEnd"))
        return (struct slice_option){true, format("`{}` is not in Contract: pad in the data module, or align "
                                                  "with CSS (`text-align`, a fixed `width`)",
                                                  name)};
    if (slice_is(name, "atan2"))
        return (struct slice_option){true, TEXT("write `atan2(y, x)` for the angle in radians")};
    if (slice_is(name, "pow"))
        return (struct slice_option){true, TEXT("write `pow(x, y)` to raise x to the power y")};
    if (slice_is(name, "abs"))
        return (struct slice_option){true, TEXT("write `max(x, -x)` for the magnitude of x")};
    // LLP 1116.018: repairs changed what an unreadable field shows
    // without saying so; the message names where the two differ.
    if (slice_in(name, "Number", "parseInt", "parseFloat")) {
        struct slice differs;
        if (slice_is(name, "Number"))
            differs = TEXT("`Number` reads `\"\"` as 0");
        else if (slice_is(name, "parseInt"))
            differs = TEXT("`parseInt` reads `\"12.5\"` and `\"12px\"` as 12");
        else
            differs = TEXT("`parseFloat` reads `\"12px\"` as 12 and `\"\"` as `NaN`");
        return (struct slice_option){
            true,
            format(
                "write `parseNumber(s)` for `{}`: `some(n)` for a decimal number in the text (`\" 12.5 \"`, "
                "`\"-3\"`, `\"1e3\"`), `none` for anything else (`\"\"`, `\"12px\"`, hex), so `match "
                "parseNumber(s) "
                "{{ case some(n) => n, case none => 0 }}` says what an unreadable field counts as; {}",
                name, differs)};
    }
    if (slice_in(name, "len", "count", "size"))
        return (struct slice_option){
            true, format("`{}` is not in Contract: write `x.length`, of text or of a list", name)};
    if (slice_in(name, "min", "max"))
        return (struct slice_option){
            true, format("write `{}(a, b)` for two numbers; `Math.{}(...xs)` over a list is refused: compute "
                         "it in the data "
                         "source, as the crypto port keeps `lo` and `hi` beside its series",
                         name, name)};
    // The roster's substring search under the web's name since
    // 2026-09-28; a hint, not a second spelling: `contains` does not compile.
    if (slice_is(name, "contains"))
        return (struct slice_option){
            true,
            TEXT("write `s.includes(t)`, or `xs.includes(x)` for a list: the web's "
                 "`String.prototype.includes` "
                 "and `Array.prototype.includes`; `s.startsWith(t)` and `s.endsWith(t)` are the web's too")};
    if (slice_is(name, "toLocaleString"))
        return (struct slice_option){
            true,
            TEXT(
                "`toLocaleString` is not in Contract: `formatNumber(n, \"decimal\")` is "
                "`Intl.NumberFormat(\"en-US\")`'s grouped number (`1,234.5`), `formatNumber(n, \"currency\", "
                "\"USD\")` its money (`$1,481.47`) and `formatNumber(n, \"percent\")` its percent (`26%`); "
                "`formatDate` prints a date")};
    if (slice_in(name, "toPrecision", "toExponential"))
        return (struct slice_option){
            true, format("`{}` is not in Contract: `x.toFixed(digits)` is the web's fixed-decimal format "
                         "(`(2.5).toFixed(1)` "
                         "is `\"2.5\"`), `formatDecimal(cents, 2)` prints a count of cents exactly, and "
                         "`formatNumber(n, \"compact\")` prints a count as `1.2K`",
                         name)};
    return (struct slice_option){};
}
