// The regular expressions of the regex crate (1.13.2) for the patterns of the manifest schema.
// A pattern is translated as the compiler's pattern_regex does: `\uXXXX` escapes become `\u{...}`,
// the end anchor `(?![\s\S])` becomes `\z`, and leading negative lookaheads become separate
// expressions that must not match. Each expression is parsed into a tree, compiled to a program of
// states, and run over the characters with a set of states: no backtracking, so the time is the
// program size times the text length.
#include "outside.h"

// The Unicode ranges of \d, \s and \w, sorted, in regex-tables.c.
extern const uint32_t regex_digit_count, regex_space_count, regex_word_count;
extern const uint32_t regex_digit[][2], regex_space[][2], regex_word[][2];

#define RE_NONE UINT32_MAX
#define RE_LAST_CODE 0x10FFFFu
// The regex crate refuses a pattern whose syntax tree is nested deeper than 250, counting each group,
// repetition, alternation, concatenation and bracketed class as one level.
#define RE_NEST_LIMIT 250
// The regex crate refuses a program above 10 MiB. Its largest literal repetition is a{327673}, so this
// count (with the final match) reproduces that limit for literals; other shapes cost differently.
#define RE_MAX_INSTRUCTIONS 327674u

// ---- sets of characters ----------------------------------------------------------------------------

struct re_range {
    uint32_t first, last;
};
LIST(re_ranges, struct re_range);

static int range_order(const void *a, const void *b) {
    const struct re_range *x = a, *y = b;
    return x->first < y->first ? -1 : x->first > y->first;
}

// Sorts and merges, so that the ranges are in order and do not touch.
static void normalize(struct re_ranges *set) {
    if (set->count == 0) return;
    sort(set->at, set->count, sizeof *set->at, range_order);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < set->count; i++) {
        struct re_range next = set->at[i];
        if (kept && next.first <= set->at[kept - 1].last + 1) {
            if (next.last > set->at[kept - 1].last) set->at[kept - 1].last = next.last;
        } else {
            set->at[kept++] = next;
        }
    }
    set->count = kept;
}

static void add_range(struct re_ranges *set, uint32_t first, uint32_t last) {
    PUSH(set, ((struct re_range){first, last}));
}

static void add_set(struct re_ranges *set, struct re_ranges other) {
    EXTEND(set, other);
}

static void add_table(struct re_ranges *set, const uint32_t (*table)[2], uint32_t count) {
    for (uint32_t i = 0; i < count; i++)
        add_range(set, table[i][0], table[i][1]);
}

// The code points of a normalized set that are not in it, up to the last Unicode code point.
static struct re_ranges complement(struct re_ranges set) {
    struct re_ranges out = {};
    uint32_t next = 0;
    for (uint32_t i = 0; i < set.count; i++) {
        if (set.at[i].first > next) add_range(&out, next, set.at[i].first - 1);
        next = set.at[i].last + 1;
    }
    if (next <= RE_LAST_CODE) add_range(&out, next, RE_LAST_CODE);
    return out;
}

static bool set_contains(const struct re_ranges *set, uint32_t code) {
    uint32_t low = 0, high = set->count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (code < set->at[middle].first)
            high = middle;
        else if (code > set->at[middle].last)
            low = middle + 1;
        else
            return true;
    }
    return false;
}

static bool in_table(const uint32_t (*table)[2], uint32_t count, uint32_t code) {
    uint32_t low = 0, high = count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (code < table[middle][0])
            high = middle;
        else if (code > table[middle][1])
            low = middle + 1;
        else
            return true;
    }
    return false;
}

static struct re_ranges table_ranges(const uint32_t (*table)[2], uint32_t count, bool negated) {
    struct re_ranges set = {};
    add_table(&set, table, count);
    normalize(&set);
    return negated ? complement(set) : set;
}

// The set of a class escape (\d, \D, \s, \S, \w, \W), or false for another letter.
static bool named_set(uint32_t letter, struct re_ranges *set) {
    switch (letter) {
    case 'd':
    case 'D': *set = table_ranges(regex_digit, regex_digit_count, letter == 'D'); return true;
    case 's':
    case 'S': *set = table_ranges(regex_space, regex_space_count, letter == 'S'); return true;
    case 'w':
    case 'W': *set = table_ranges(regex_word, regex_word_count, letter == 'W'); return true;
    default: return false;
    }
}

static uint32_t simple_escape(uint32_t letter) {
    switch (letter) {
    case 'a': return 0x07;
    case 'f': return 0x0C;
    case 'n': return 0x0A;
    case 'r': return 0x0D;
    case 't': return 0x09;
    case 'v': return 0x0B;
    default: return RE_NONE;
    }
}

// ---- the syntax tree ---------------------------------------------------------------------------

enum re_assertion : uint8_t { RE_START, RE_END, RE_WORD, RE_NOT_WORD };
enum re_kind : uint8_t {
    RE_NODE_SET,
    RE_NODE_EMPTY,
    RE_NODE_CAT,
    RE_NODE_ALT,
    RE_NODE_REPEAT,
    RE_NODE_ASSERT
};
struct re_node {
    enum re_kind kind;
    enum re_assertion assertion;
    struct re_ranges set;
    uint32_t child;       // of a repetition
    uint32_t min, max;    // of a repetition; RE_NONE when unbounded
    struct u32_list kids; // of a concatenation or an alternation
    uint32_t depth;       // the nesting of the subtree, with the groups around it
};
LIST(re_nodes, struct re_node);

struct re_parser {
    const uint32_t *code;
    uint32_t count, at;
    uint32_t open_groups;
    struct re_nodes nodes;
    struct slice *error;
};

static bool fail(struct re_parser *p, struct slice message) {
    *p->error = message;
    return false;
}

static bool at_end(const struct re_parser *p) {
    return p->at >= p->count;
}

static uint32_t peek(const struct re_parser *p) {
    return at_end(p) ? RE_NONE : p->code[p->at];
}

static uint32_t peek_at(const struct re_parser *p, uint32_t offset) {
    return p->at + offset < p->count ? p->code[p->at + offset] : RE_NONE;
}

static uint32_t add_node(struct re_parser *p, struct re_node node) {
    PUSH(&p->nodes, node);
    return p->nodes.count - 1;
}

static uint32_t set_node(struct re_parser *p, struct re_ranges set) {
    return add_node(p, (struct re_node){.kind = RE_NODE_SET, .set = set});
}

static uint32_t char_node(struct re_parser *p, uint32_t code) {
    struct re_ranges set = {};
    add_range(&set, code, code);
    return set_node(p, set);
}

// A node with children: one level deeper than its deepest child.
static uint32_t add_parent(struct re_parser *p, struct re_node node) {
    uint32_t deepest = 0;
    if (node.kind == RE_NODE_REPEAT) deepest = p->nodes.at[node.child].depth;
    for (uint32_t i = 0; i < node.kids.count; i++)
        if (p->nodes.at[node.kids.at[i]].depth > deepest) deepest = p->nodes.at[node.kids.at[i]].depth;
    node.depth = deepest + 1;
    return add_node(p, node);
}

static uint32_t assert_node(struct re_parser *p, enum re_assertion kind) {
    return add_node(p, (struct re_node){.kind = RE_NODE_ASSERT, .assertion = kind});
}

// ---- parsing -------------------------------------------------------------------------------------

enum re_escape_kind : uint8_t { ESCAPE_CHAR, ESCAPE_SET, ESCAPE_ASSERT };
struct re_escape {
    enum re_escape_kind kind;
    enum re_assertion assertion;
    uint32_t code;
    struct re_ranges set;
};

// `digits` hexadecimal digits, or any number between braces (at most six).
static bool hex_code(struct re_parser *p, uint32_t digits, uint32_t *out) {
    bool braced = peek(p) == '{';
    if (braced) p->at++;
    uint64_t value = 0;
    uint32_t used = 0;
    while (!at_end(p) && (braced || used < digits)) {
        int digit = hex_digit(p->code[p->at]);
        if (digit < 0) break;
        // Past the last code point the value only has to stay above it, so it does not overflow.
        if (value <= RE_LAST_CODE) value = value * 16 + (uint64_t)digit;
        used++;
        p->at++;
    }
    if (braced) {
        if (peek(p) != '}') return fail(p, TEXT("an unclosed hexadecimal escape"));
        p->at++;
    } else if (used != digits) {
        return fail(p, TEXT("a hexadecimal escape needs more digits"));
    }
    if (used == 0 || value > RE_LAST_CODE || (value >= 0xD800 && value <= 0xDFFF))
        return fail(p, TEXT("a hexadecimal escape is not a character"));
    *out = (uint32_t)value;
    return true;
}

// After the backslash. In a class an assertion is refused.
static bool parse_escape(struct re_parser *p, bool in_class, struct re_escape *out) {
    if (at_end(p)) return fail(p, TEXT("a pattern ends with a backslash"));
    uint32_t letter = p->code[p->at++];
    *out = (struct re_escape){.kind = ESCAPE_CHAR, .code = letter};
    if (named_set(letter, &out->set)) {
        out->kind = ESCAPE_SET;
        return true;
    }
    if (letter == 'A' || letter == 'z' || letter == 'b' || letter == 'B') {
        if (in_class) return fail(p, TEXT("an assertion cannot be in a class"));
        out->kind = ESCAPE_ASSERT;
        out->assertion = letter == 'A'   ? RE_START
                         : letter == 'z' ? RE_END
                         : letter == 'b' ? RE_WORD
                                         : RE_NOT_WORD;
        return true;
    }
    if (letter == 'x' || letter == 'u' || letter == 'U')
        return hex_code(p, letter == 'x' ? 2 : letter == 'u' ? 4 : 8, &out->code);
    uint32_t simple = simple_escape(letter);
    if (simple != RE_NONE) {
        out->code = simple;
        return true;
    }
    if (letter < 0x80 && !is_ascii_alphanumeric(letter) && letter != '<' && letter != '>') return true;
    return fail(p, TEXT("an unsupported escape"));
}

static bool parse_class_item(struct re_parser *p, struct re_escape *out) {
    uint32_t code = p->code[p->at++];
    if (code != '\\') {
        *out = (struct re_escape){.kind = ESCAPE_CHAR, .code = code};
        return true;
    }
    return parse_escape(p, true, out);
}

// The class set operations `&&`, `~~` and `--` are not supported: they would read as literals.
static bool at_set_operator(const struct re_parser *p) {
    uint32_t first = peek(p);
    return (first == '&' || first == '~' || first == '-') && peek_at(p, 1) == first;
}

static bool parse_class(struct re_parser *p, uint32_t *node) {
    bool negated = peek(p) == '^';
    if (negated) p->at++;
    struct re_ranges set = {};
    // As in the regex crate, leading dashes are literals, and a `]` that comes first is a literal that
    // starts no range.
    bool leading_dash = false;
    while (peek(p) == '-') {
        add_range(&set, '-', '-');
        p->at++;
        leading_dash = true;
    }
    if (!leading_dash && peek(p) == ']') {
        add_range(&set, ']', ']');
        p->at++;
    }
    for (;;) {
        if (at_end(p)) return fail(p, TEXT("an unclosed character class"));
        if (peek(p) == ']') {
            p->at++;
            break;
        }
        if (peek(p) == '[') return fail(p, TEXT("a nested class is not supported"));
        if (at_set_operator(p)) return fail(p, TEXT("a class set operation is not supported"));
        struct re_escape item;
        if (!parse_class_item(p, &item)) return false;
        if (at_set_operator(p)) return fail(p, TEXT("a class set operation is not supported"));
        bool dash_follows = peek(p) == '-' && peek_at(p, 1) != ']' && peek_at(p, 1) != RE_NONE;
        if (item.kind == ESCAPE_SET) {
            if (dash_follows) return fail(p, TEXT("a class escape cannot start a range"));
            add_set(&set, item.set);
            continue;
        }
        uint32_t last = item.code;
        if (dash_follows) {
            p->at++;
            struct re_escape end;
            if (!parse_class_item(p, &end)) return false;
            if (end.kind != ESCAPE_CHAR) return fail(p, TEXT("a class escape cannot end a range"));
            if (end.code < item.code) return fail(p, TEXT("a class range is reversed"));
            last = end.code;
        }
        add_range(&set, item.code, last);
    }
    normalize(&set);
    if (negated) set = complement(set);
    *node = set_node(p, set);
    p->nodes.at[*node].depth = 1;
    return true;
}

// Unicode white space, which the regex crate skips around a count of a repetition.
static void skip_space(struct re_parser *p) {
    while (!at_end(p) && in_table(regex_space, regex_space_count, p->code[p->at]))
        p->at++;
}

// A count of a repetition: digits, with white space allowed before and after them.
static bool read_number(struct re_parser *p, uint32_t *out) {
    skip_space(p);
    uint64_t value = 0;
    uint32_t digits = 0;
    while (peek(p) >= '0' && peek(p) <= '9') {
        value = value * 10 + (peek(p) - '0');
        if (value > RE_NONE - 1) return false;
        digits++;
        p->at++;
    }
    skip_space(p);
    *out = (uint32_t)value;
    return digits > 0;
}

// `{m}`, `{m,}` or `{m,n}`, at the opening brace. The space after a comma is not skipped before `}`.
static bool parse_bounds(struct re_parser *p, uint32_t *min, uint32_t *max) {
    p->at++;
    if (!read_number(p, min)) return fail(p, TEXT("a repetition count is not a number"));
    if (peek(p) == '}') {
        p->at++;
        *max = *min;
        return true;
    }
    if (peek(p) != ',') return fail(p, TEXT("an unclosed repetition"));
    p->at++;
    if (peek(p) == '}') {
        p->at++;
        *max = RE_NONE;
        return true;
    }
    if (!read_number(p, max)) return fail(p, TEXT("a repetition count is not a number"));
    if (peek(p) != '}') return fail(p, TEXT("an unclosed repetition"));
    p->at++;
    if (*min > *max) return fail(p, TEXT("a repetition has its bounds reversed"));
    return true;
}

static bool is_quantifier(uint32_t code) {
    return code == '*' || code == '+' || code == '?' || code == '{';
}

static bool parse_alternation(struct re_parser *p, uint32_t *node);

static bool parse_group(struct re_parser *p, uint32_t *node) {
    if (peek(p) == '?') {
        if (peek_at(p, 1) != ':') return fail(p, TEXT("a group flag is not supported"));
        p->at += 2;
    }
    if (++p->open_groups > RE_NEST_LIMIT) return fail(p, TEXT("the groups are nested too deeply"));
    if (!parse_alternation(p, node)) return false;
    if (peek(p) != ')') return fail(p, TEXT("an unclosed group"));
    p->at++;
    p->open_groups--;
    p->nodes.at[*node].depth++;
    return true;
}

static bool parse_atom(struct re_parser *p, uint32_t *node) {
    uint32_t code = p->code[p->at++];
    switch (code) {
    case '(': return parse_group(p, node);
    case '[': return parse_class(p, node);
    case '.': {
        struct re_ranges set = {};
        add_range(&set, '\n', '\n');
        *node = set_node(p, complement(set));
        return true;
    }
    case '^': *node = assert_node(p, RE_START); return true;
    case '$': *node = assert_node(p, RE_END); return true;
    case '\\': {
        struct re_escape escape;
        if (!parse_escape(p, false, &escape)) return false;
        if (escape.kind == ESCAPE_SET)
            *node = set_node(p, escape.set);
        else if (escape.kind == ESCAPE_ASSERT)
            *node = assert_node(p, escape.assertion);
        else
            *node = char_node(p, escape.code);
        return true;
    }
    case '*':
    case '+':
    case '?':
    case '{': return fail(p, TEXT("a repetition has nothing to repeat"));
    default: *node = char_node(p, code); return true;
    }
}

// An atom with its repetitions: each one repeats what comes before it, as `a**` does.
static bool parse_quantified(struct re_parser *p, uint32_t *node) {
    if (!parse_atom(p, node)) return false;
    while (is_quantifier(peek(p))) {
        uint32_t min = 0, max = RE_NONE;
        switch (peek(p)) {
        case '*': p->at++; break;
        case '+':
            p->at++;
            min = 1;
            break;
        case '?':
            p->at++;
            max = 1;
            break;
        default:
            if (!parse_bounds(p, &min, &max)) return false;
            break;
        }
        if (peek(p) == '?') p->at++;
        *node =
            add_parent(p, (struct re_node){.kind = RE_NODE_REPEAT, .child = *node, .min = min, .max = max});
    }
    return true;
}

static bool parse_sequence(struct re_parser *p, uint32_t *node) {
    struct u32_list kids = {};
    while (!at_end(p) && peek(p) != '|' && peek(p) != ')') {
        uint32_t item;
        if (!parse_quantified(p, &item)) return false;
        PUSH(&kids, item);
    }
    if (kids.count == 0)
        *node = add_node(p, (struct re_node){.kind = RE_NODE_EMPTY});
    else if (kids.count == 1)
        *node = kids.at[0];
    else
        *node = add_parent(p, (struct re_node){.kind = RE_NODE_CAT, .kids = kids});
    return true;
}

static bool parse_alternation(struct re_parser *p, uint32_t *node) {
    struct u32_list alts = {};
    uint32_t item;
    if (!parse_sequence(p, &item)) return false;
    PUSH(&alts, item);
    while (peek(p) == '|') {
        p->at++;
        if (!parse_sequence(p, &item)) return false;
        PUSH(&alts, item);
    }
    if (alts.count == 1)
        *node = alts.at[0];
    else
        *node = add_parent(p, (struct re_node){.kind = RE_NODE_ALT, .kids = alts});
    return true;
}

// ---- programs ----------------------------------------------------------------------------------

enum re_op : uint8_t { OP_SET, OP_SPLIT, OP_JUMP, OP_ASSERT, OP_MATCH };
struct re_inst {
    enum re_op op;
    enum re_assertion assertion;
    struct re_ranges set;
    uint32_t x, y; // jump targets of a split (x first) and a jump
};
LIST(re_insts, struct re_inst);
struct re_program {
    struct re_insts code;
};
LIST(re_programs, struct re_program);

struct regex {
    struct re_program positive;
    struct re_programs forbidden;
};

struct re_compiler {
    const struct re_nodes *nodes;
    struct re_insts code;
    bool too_large;
};

static uint32_t emit(struct re_compiler *c, struct re_inst inst) {
    PUSH(&c->code, inst);
    if (c->code.count > RE_MAX_INSTRUCTIONS) c->too_large = true;
    return c->code.count - 1;
}

static uint32_t here(const struct re_compiler *c) {
    return c->code.count;
}

static void compile_node(struct re_compiler *c, uint32_t index);

static void compile_alternation(struct re_compiler *c, const struct re_node *node) {
    struct u32_list exits = {};
    for (uint32_t i = 0; i < node->kids.count; i++) {
        bool last = i + 1 == node->kids.count;
        uint32_t split = 0;
        if (!last) split = emit(c, (struct re_inst){.op = OP_SPLIT, .x = here(c) + 1});
        compile_node(c, node->kids.at[i]);
        if (!last) {
            PUSH(&exits, emit(c, (struct re_inst){.op = OP_JUMP}));
            c->code.at[split].y = here(c);
        }
    }
    for (uint32_t i = 0; i < exits.count; i++)
        c->code.at[exits.at[i]].x = here(c);
}

static void compile_repeat(struct re_compiler *c, const struct re_node *node) {
    for (uint32_t i = 0; i < node->min && !c->too_large; i++)
        compile_node(c, node->child);
    if (c->too_large) return;
    if (node->max == RE_NONE) {
        uint32_t loop = here(c);
        uint32_t split = emit(c, (struct re_inst){.op = OP_SPLIT, .x = loop + 1});
        compile_node(c, node->child);
        emit(c, (struct re_inst){.op = OP_JUMP, .x = loop});
        c->code.at[split].y = here(c);
        return;
    }
    struct u32_list splits = {};
    for (uint32_t i = node->min; i < node->max && !c->too_large; i++) {
        PUSH(&splits, emit(c, (struct re_inst){.op = OP_SPLIT, .x = here(c) + 1}));
        compile_node(c, node->child);
    }
    for (uint32_t i = 0; i < splits.count; i++)
        c->code.at[splits.at[i]].y = here(c);
}

static void compile_node(struct re_compiler *c, uint32_t index) {
    if (c->too_large) return;
    const struct re_node *node = &c->nodes->at[index];
    switch (node->kind) {
    case RE_NODE_SET: emit(c, (struct re_inst){.op = OP_SET, .set = node->set}); break;
    case RE_NODE_EMPTY: break;
    case RE_NODE_ASSERT: emit(c, (struct re_inst){.op = OP_ASSERT, .assertion = node->assertion}); break;
    case RE_NODE_CAT:
        for (uint32_t i = 0; i < node->kids.count; i++)
            compile_node(c, node->kids.at[i]);
        break;
    case RE_NODE_ALT: compile_alternation(c, node); break;
    case RE_NODE_REPEAT: compile_repeat(c, node); break;
    }
}

// The characters of the text, one code point each.
static const uint32_t *code_points(struct slice text, uint32_t *count) {
    uint32_t *codes = allocate((text.length + 1) * sizeof *codes);
    uint32_t offset = 0, n = 0;
    while (offset < text.length)
        codes[n++] = next_code_point(text, &offset);
    *count = n;
    return codes;
}

static bool compile_pattern(struct slice text, struct re_program *out, struct slice *error) {
    uint32_t count = 0;
    const uint32_t *codes = code_points(text, &count);
    struct re_parser p = {.code = codes, .count = count, .error = error};
    uint32_t root = 0;
    if (!parse_alternation(&p, &root)) return false;
    if (!at_end(&p)) return fail(&p, TEXT("a closing parenthesis has no group"));
    if (p.nodes.at[root].depth > RE_NEST_LIMIT) return fail(&p, TEXT("the groups are nested too deeply"));
    struct re_compiler c = {.nodes = &p.nodes};
    compile_node(&c, root);
    emit(&c, (struct re_inst){.op = OP_MATCH});
    if (c.too_large) return fail(&p, TEXT("the compiled pattern is too large"));
    out->code = c.code;
    return true;
}

// ---- matching: a set of states per character, closed under the empty transitions ------------------

struct re_run {
    const struct re_inst *code;
    const uint32_t *text;
    uint32_t count, at, generation;
    uint32_t *mark, *stack, stack_count, *closed, closed_count;
};

static bool assertion_holds(const struct re_run *run, enum re_assertion assertion) {
    switch (assertion) {
    case RE_START: return run->at == 0;
    case RE_END: return run->at == run->count;
    case RE_WORD:
    case RE_NOT_WORD: {
        bool before = run->at > 0 && in_table(regex_word, regex_word_count, run->text[run->at - 1]);
        bool after = run->at < run->count && in_table(regex_word, regex_word_count, run->text[run->at]);
        return (before != after) == (assertion == RE_WORD);
    }
    }
    return false;
}

static void push_state(struct re_run *run, uint32_t pc) {
    if (run->mark[pc] == run->generation) return;
    run->mark[pc] = run->generation;
    run->stack[run->stack_count++] = pc;
}

static void close_state(struct re_run *run, uint32_t start) {
    push_state(run, start);
    while (run->stack_count) {
        uint32_t pc = run->stack[--run->stack_count];
        const struct re_inst *inst = &run->code[pc];
        switch (inst->op) {
        case OP_SPLIT:
            push_state(run, inst->y);
            push_state(run, inst->x);
            break;
        case OP_JUMP: push_state(run, inst->x); break;
        case OP_ASSERT:
            if (assertion_holds(run, inst->assertion)) push_state(run, pc + 1);
            break;
        case OP_SET:
        case OP_MATCH: run->closed[run->closed_count++] = pc; break;
        }
    }
}

// Whether the program matches anywhere in the text.
static bool program_matches(const struct re_program *program, const uint32_t *text, uint32_t count) {
    uint32_t size = program->code.count;
    struct re_run run = {
        .code = program->code.at,
        .text = text,
        .count = count,
        .mark = allocate(size * sizeof(uint32_t)),
        .stack = allocate(size * sizeof(uint32_t)),
        .closed = allocate(size * sizeof(uint32_t)),
    };
    uint32_t *pending = allocate(size * sizeof(uint32_t));
    uint32_t *next = allocate(size * sizeof(uint32_t));
    uint32_t pending_count = 0;
    for (run.at = 0; run.at <= count; run.at++) {
        run.generation++;
        run.closed_count = 0;
        for (uint32_t i = 0; i < pending_count; i++)
            close_state(&run, pending[i]);
        close_state(&run, 0);
        for (uint32_t i = 0; i < run.closed_count; i++)
            if (run.code[run.closed[i]].op == OP_MATCH) return true;
        if (run.at == count) break;
        uint32_t next_count = 0;
        for (uint32_t i = 0; i < run.closed_count; i++) {
            uint32_t pc = run.closed[i];
            if (run.code[pc].op == OP_SET && set_contains(&run.code[pc].set, text[run.at]))
                next[next_count++] = pc + 1;
        }
        SWAP(&pending, &next);
        pending_count = next_count;
    }
    return false;
}

// ---- translation, as the compiler's pattern_regex -----------------------------------------------

static uint32_t byte_run_length(uint8_t lead) {
    return lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
}

// `u` and four hexadecimal digits at the start of the text.
static bool unicode_escape(struct slice escape) {
    if (escape.length < 5 || escape.at[0] != 'u') return false;
    for (uint32_t i = 1; i <= 4; i++)
        if (hex_digit((uint8_t)escape.at[i]) < 0) return false;
    return true;
}

static struct slice translate(struct slice pattern) {
    struct builder text = {};
    struct slice rest = pattern;
    for (;;) {
        uint32_t at = 0;
        while (at < rest.length && rest.at[at] != '\\')
            at++;
        if (at == rest.length) break;
        put(&text, slice_to(rest, at + 1));
        struct slice escape = slice_range(rest, at + 1, rest.length);
        if (unicode_escape(escape)) {
            put_text(&text, "u{");
            put(&text, slice_range(escape, 1, 5));
            put_byte(&text, '}');
            rest = slice_range(escape, 5, escape.length);
        } else if (escape.length == 0) {
            rest = escape;
            break;
        } else {
            uint32_t size = byte_run_length((uint8_t)escape.at[0]);
            put(&text, slice_to(escape, size));
            rest = slice_range(escape, size, escape.length);
        }
    }
    put(&text, rest);
    return slice_replace(built(&text), TEXT("(?![\\s\\S])"), TEXT("\\z"));
}

// The negative lookahead at the start of the text, with the text it covers and the text after it.
static bool split_negative_lookahead(struct slice rest, struct slice *inner, struct slice *tail) {
    if (!slice_strip_prefix(rest, TEXT("(?!"), &rest)) return false;
    uint32_t depth = 1;
    bool escaped = false, in_class = false;
    for (uint32_t i = 0; i < rest.length; i++) {
        uint8_t byte = (uint8_t)rest.at[i];
        if (escaped) {
            escaped = false;
        } else if (byte == '\\') {
            escaped = true;
        } else if (in_class) {
            if (byte == ']') in_class = false;
        } else if (byte == '[') {
            in_class = true;
        } else if (byte == '(') {
            depth++;
        } else if (byte == ')' && --depth == 0) {
            *inner = slice_to(rest, i);
            *tail = slice_range(rest, i + 1, rest.length);
            return true;
        }
    }
    return false;
}

static struct slice concat(struct slice a, struct slice b, struct slice c) {
    struct builder text = {};
    put(&text, a);
    put(&text, b);
    put(&text, c);
    return built(&text);
}

bool regex_new(struct slice pattern, struct regex **out, struct slice *error) {
    struct slice translated = translate(pattern);
    struct regex *r = NEW(struct regex);
    if (translated.length && translated.at[0] == '^') {
        struct slice anchored = slice_range(translated, 1, translated.length);
        struct slice inner = {}, tail = {};
        while (split_negative_lookahead(anchored, &inner, &tail)) {
            struct re_program program = {};
            if (!compile_pattern(concat(TEXT("^(?:"), inner, TEXT(")")), &program, error)) return false;
            PUSH(&r->forbidden, program);
            anchored = tail;
        }
        if (r->forbidden.count) {
            if (!compile_pattern(concat(TEXT("^"), anchored, (struct slice){}), &r->positive, error))
                return false;
            *out = r;
            return true;
        }
    }
    if (!compile_pattern(translated, &r->positive, error)) return false;
    *out = r;
    return true;
}

bool regex_is_match(const struct regex *r, struct slice text) {
    uint32_t count = 0;
    const uint32_t *codes = code_points(text, &count);
    if (!program_matches(&r->positive, codes, count)) return false;
    for (uint32_t i = 0; i < r->forbidden.count; i++)
        if (program_matches(&r->forbidden.at[i], codes, count)) return false;
    return true;
}
