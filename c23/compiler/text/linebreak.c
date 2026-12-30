// text/engine/src/linebreak.rs
#include "text.h"

static const enum line_break_class ASCII_LINE_BREAK_1[] = {
    LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM,
    LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_BA,
    LINE_BREAK_CLASS_LF, LINE_BREAK_CLASS_BK, LINE_BREAK_CLASS_BK, LINE_BREAK_CLASS_CR, LINE_BREAK_CLASS_CM,
    LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM,
    LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM,
    LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM,
    LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_CM, LINE_BREAK_CLASS_SP, LINE_BREAK_CLASS_EX, LINE_BREAK_CLASS_QU,
    LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_PR, LINE_BREAK_CLASS_PO, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_QU,
    LINE_BREAK_CLASS_OP, LINE_BREAK_CLASS_CP, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_PR, LINE_BREAK_CLASS_IS,
    LINE_BREAK_CLASS_HY, LINE_BREAK_CLASS_IS, LINE_BREAK_CLASS_SY, LINE_BREAK_CLASS_NU, LINE_BREAK_CLASS_NU,
    LINE_BREAK_CLASS_NU, LINE_BREAK_CLASS_NU, LINE_BREAK_CLASS_NU, LINE_BREAK_CLASS_NU, LINE_BREAK_CLASS_NU,
    LINE_BREAK_CLASS_NU, LINE_BREAK_CLASS_NU, LINE_BREAK_CLASS_NU, LINE_BREAK_CLASS_IS, LINE_BREAK_CLASS_IS,
    LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_EX, LINE_BREAK_CLASS_AL,
    LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL,
    LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL,
    LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL,
    LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL,
    LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL,
    LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_OP, LINE_BREAK_CLASS_PR, LINE_BREAK_CLASS_CP, LINE_BREAK_CLASS_AL,
    LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL,
    LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL,
    LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL,
    LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL,
    LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL,
    LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_OP, LINE_BREAK_CLASS_BA,
    LINE_BREAK_CLASS_CL, LINE_BREAK_CLASS_AL, LINE_BREAK_CLASS_CM,
};
const struct line_break_class_list ASCII_LINE_BREAK = {(void *)ASCII_LINE_BREAK_1, 128, 0};
static const struct size_token_pair EMPTY_TOK = {0,
                                                 {.class = LINE_BREAK_CLASS_AL, .ch = 'A', .zwj_end = false}};

static bool token_east(struct token self);
static bool token_initial_quote(struct token self);
static bool token_final_quote(struct token self);
static bool token_aksara(struct token self);
static struct size_token_pair_option linebreak_push_token(struct size_token_pair *out_last, size_t offset,
                                                          uint32_t ch, bool (*strict)(void *context, size_t),
                                                          void *context);

// linebreak.rs:29-31
static bool token_east(struct token self) {
    if (self.ch < 0x80)
        return false;
    enum east_asian_width width = text_tables_east_asian_width(self.ch);
    return width == EAST_ASIAN_WIDTH_W || width == EAST_ASIAN_WIDTH_F || width == EAST_ASIAN_WIDTH_H;
}

// The Pi and Pf characters that open a quotation, from the list at linebreak.rs:36.
static const uint32_t INITIAL_QUOTES[] = {0xAB,   0x2018, 0x201B, 0x201C, 0x201F, 0x2039,
                                          0x2E02, 0x2E04, 0x2E09, 0x2E0C, 0x2E1C, 0x2E20};

// linebreak.rs:33-37
static bool token_initial_quote(struct token self) {
    if (self.ch < 0x80 || !text_tables_is_pi_or_pf(self.ch))
        return false;
    for (uint32_t i = 0; i < sizeof INITIAL_QUOTES / sizeof INITIAL_QUOTES[0]; i++)
        if (INITIAL_QUOTES[i] == self.ch)
            return true;
    return false;
}

// linebreak.rs:39-41
static bool token_final_quote(struct token self) {
    return self.ch >= 0x80 && text_tables_is_pi_or_pf(self.ch) && !token_initial_quote(self);
}

// linebreak.rs:43-45
static bool token_aksara(struct token self) {
    return self.class == LINE_BREAK_CLASS_AK || self.class == LINE_BREAK_CLASS_AS || self.ch == 0x25CC;
}

// linebreak.rs:47-49
bool linebreak_mandatory(enum line_break_class c) {
    return c == LINE_BREAK_CLASS_BK || c == LINE_BREAK_CLASS_CR || c == LINE_BREAK_CLASS_LF
           || c == LINE_BREAK_CLASS_NL;
}

// linebreak.rs:50-55
enum line_break_class linebreak_raw_class(uint32_t ch) {
    if (ch < ASCII_LINE_BREAK.count)
        return ASCII_LINE_BREAK.at[ch];
    return text_tables_line_break_class(ch);
}

// linebreak.rs:56-88
static struct size_token_pair_option linebreak_push_token(struct size_token_pair *out_last, size_t offset,
                                                          uint32_t ch, bool (*strict)(void *context, size_t),
                                                          void *context) {
    enum line_break_class raw = linebreak_raw_class(ch);
    enum line_break_class class = raw;
    switch (raw) {
    case LINE_BREAK_CLASS_AI:
    case LINE_BREAK_CLASS_SG:
    case LINE_BREAK_CLASS_XX:
        class = LINE_BREAK_CLASS_AL;
        break;
    case LINE_BREAK_CLASS_SA:
        class = text_tables_is_mn_or_mc(ch) ? LINE_BREAK_CLASS_CM : LINE_BREAK_CLASS_AL;
        break;
    case LINE_BREAK_CLASS_CJ:
        class = strict(context, offset) ? LINE_BREAK_CLASS_NS : LINE_BREAK_CLASS_ID;
        break;
    default:
        break;
    }
    if (class == LINE_BREAK_CLASS_CM || class == LINE_BREAK_CLASS_ZWJ) {
        if (out_last && !linebreak_mandatory(out_last->second.class)
            && out_last->second.class != LINE_BREAK_CLASS_SP
            && out_last->second.class != LINE_BREAK_CLASS_ZW) {
            out_last->second.zwj_end = raw == LINE_BREAK_CLASS_ZWJ;
            return (struct size_token_pair_option){};
        }
        ch = 'A';
    }
    bool combining = class == LINE_BREAK_CLASS_CM || class == LINE_BREAK_CLASS_ZWJ;
    return (struct size_token_pair_option){
        true,
        {offset,
         {.class = combining ? LINE_BREAK_CLASS_AL : class,
          .ch = ch,
          .zwj_end = raw == LINE_BREAK_CLASS_ZWJ}},
    };
}

// linebreak.rs:108-116
struct token_stream_callback token_stream_callback_new(struct slice text,
                                                       bool (*strict)(void *context, size_t), void *context) {
    return (struct token_stream_callback){
        .chars = text,
        .strict = strict,
        .strict_context = context,
        .buf = {.at = {EMPTY_TOK, EMPTY_TOK, EMPTY_TOK, EMPTY_TOK}},
    };
}

// The stream uses head as a UTF-8 byte cursor. The four lookahead tokens stay in source order.
// linebreak.rs:118-120
struct size_token_pair_option token_stream_callback_get(const struct token_stream_callback *self,
                                                        size_t off) {
    if (off >= self->len)
        return (struct size_token_pair_option){};
    return (struct size_token_pair_option){true, self->buf.at[off]};
}

// linebreak.rs:122-126
struct size_token_pair token_stream_callback_pop(struct token_stream_callback *self) {
    struct size_token_pair item = self->buf.at[0];
    self->len -= 1;
    memmove(self->buf.at, self->buf.at + 1, self->len * sizeof item);
    return item;
}

// linebreak.rs:128-138
bool token_stream_callback_step(struct token_stream_callback *self) {
    if (self->head == self->chars.length)
        return false;
    uint32_t next = (uint32_t)self->head;
    uint32_t ch = next_code_point(self->chars, &next);
    struct size_token_pair *last = self->len ? &self->buf.at[self->len - 1] : nullptr;
    struct size_token_pair_option token =
        linebreak_push_token(last, self->head, ch, self->strict, self->strict_context);
    self->head = next;
    if (token.some)
        self->buf.at[self->len++] = token.value;
    return true;
}

// linebreak.rs:139-143
void token_stream_callback_fill(struct token_stream_callback *self, struct work_work *work) {
    while (self->len < 4 && token_stream_callback_step(self)) {
        if (work && work_work_due(work))
            work_checkpoint();
    }
}

// linebreak.rs:156-162
struct token linebreak_ascii_token(uint8_t b) {
    return (struct token){.class = ASCII_LINE_BREAK.at[b], .ch = b, .zwj_end = false};
}

// linebreak.rs:165-176
bool linebreak_is_plain_ascii_tokens(struct u8_list bytes, struct work_work *work) {
    (void)work;
    for (uint32_t i = 0; i < bytes.count; i++) {
        uint8_t b = bytes.at[i];
        if ((b < 0x20 && !(b >= 9 && b <= 13)) || b == 0x7f)
            return false;
    }
    return true;
}

// Membership helpers over the classes of the rules below.
static bool opt_is(struct line_break_class_option o, enum line_break_class c) {
    return o.some && o.value == c;
}

static bool is_al_hl(enum line_break_class c) {
    return c == LINE_BREAK_CLASS_AL || c == LINE_BREAK_CLASS_HL;
}

static bool is_al_hl_nu(enum line_break_class c) {
    return is_al_hl(c) || c == LINE_BREAK_CLASS_NU;
}

static bool is_pr_po(enum line_break_class c) {
    return c == LINE_BREAK_CLASS_PR || c == LINE_BREAK_CLASS_PO;
}

static bool is_id_eb_em(enum line_break_class c) {
    return c == LINE_BREAK_CLASS_ID || c == LINE_BREAK_CLASS_EB || c == LINE_BREAK_CLASS_EM;
}

static bool is_jamo(enum line_break_class c) {
    return c == LINE_BREAK_CLASS_JL || c == LINE_BREAK_CLASS_JV || c == LINE_BREAK_CLASS_JT
           || c == LINE_BREAK_CLASS_H2 || c == LINE_BREAK_CLASS_H3;
}

// The classes after a final quotation mark that keep a break closed (LB19).
static bool is_quote_follower(enum line_break_class c) {
    return c == LINE_BREAK_CLASS_SP || c == LINE_BREAK_CLASS_GL || c == LINE_BREAK_CLASS_WJ
           || c == LINE_BREAK_CLASS_CL || c == LINE_BREAK_CLASS_QU || c == LINE_BREAK_CLASS_CP
           || c == LINE_BREAK_CLASS_EX || c == LINE_BREAK_CLASS_IS || c == LINE_BREAK_CLASS_SY
           || c == LINE_BREAK_CLASS_ZW;
}

// linebreak.rs:180-195
// The `ASCII` flag of the Rust is false in every build, so its `!ASCII` tests are true.
void break_state_push_kind(struct break_state *self, struct token t) {
    enum line_break_class c = t.class;
    if (c != LINE_BREAK_CLASS_SP) {
        bool after_prefix_gap =
            !self->last.some || linebreak_mandatory(self->last.value.class)
            || self->last.value.class == LINE_BREAK_CLASS_OP || self->last.value.class == LINE_BREAK_CLASS_QU
            || self->last.value.class == LINE_BREAK_CLASS_GL || self->last.value.class == LINE_BREAK_CLASS_SP
            || self->last.value.class == LINE_BREAK_CLASS_ZW;
        self->initial_quote_after_prefix = token_initial_quote(t) && after_prefix_gap;
        self->non_space = (struct line_break_class_option){true, c};
    }
    self->numeric_close = (c == LINE_BREAK_CLASS_CL || c == LINE_BREAK_CLASS_CP) && self->numeric;
    self->numeric =
        c == LINE_BREAK_CLASS_NU || (self->numeric && (c == LINE_BREAK_CLASS_SY || c == LINE_BREAK_CLASS_IS));
    self->ri_odd = c == LINE_BREAK_CLASS_RI && !self->ri_odd;
    self->before = self->last;
    self->last = (struct token_option){true, t};
}

// linebreak.rs:197-199
void break_state_push(struct break_state *self, struct token t) {
    break_state_push_kind(self, t);
}

// linebreak.rs:201-298
bool break_state_allows(struct break_state self, struct token right, struct token_option next,
                        struct token_option after_next) {
    if (!self.last.some)
        return false;
    struct token left = self.last.value;
    enum line_break_class a = left.class, b = right.class;
    struct line_break_class_option prev =
        self.before.some ? (struct line_break_class_option){true, self.before.value.class}
                         : (struct line_break_class_option){};
    struct line_break_class_option n = next.some ? (struct line_break_class_option){true, next.value.class}
                                                 : (struct line_break_class_option){};
    if (a == LINE_BREAK_CLASS_CR && b == LINE_BREAK_CLASS_LF)
        return false;
    if (linebreak_mandatory(a))
        return true;
    if (linebreak_mandatory(b) || b == LINE_BREAK_CLASS_SP || b == LINE_BREAK_CLASS_ZW)
        return false;
    if (opt_is(self.non_space, LINE_BREAK_CLASS_ZW))
        return true;
    if (left.zwj_end || a == LINE_BREAK_CLASS_WJ || b == LINE_BREAK_CLASS_WJ || a == LINE_BREAK_CLASS_GL
        || (b == LINE_BREAK_CLASS_GL && a != LINE_BREAK_CLASS_SP && a != LINE_BREAK_CLASS_HY
            && a != LINE_BREAK_CLASS_HH)
        || b == LINE_BREAK_CLASS_CL || b == LINE_BREAK_CLASS_CP || b == LINE_BREAK_CLASS_EX
        || b == LINE_BREAK_CLASS_SY || opt_is(self.non_space, LINE_BREAK_CLASS_OP)
        || self.initial_quote_after_prefix
        || (b == LINE_BREAK_CLASS_QU && token_final_quote(right)
            && (!n.some || linebreak_mandatory(n.value) || is_quote_follower(n.value))))
        return false;
    if (a == LINE_BREAK_CLASS_SP && b == LINE_BREAK_CLASS_IS && opt_is(n, LINE_BREAK_CLASS_NU))
        return true;
    if (b == LINE_BREAK_CLASS_IS
        || ((opt_is(self.non_space, LINE_BREAK_CLASS_CL) || opt_is(self.non_space, LINE_BREAK_CLASS_CP))
            && b == LINE_BREAK_CLASS_NS)
        || (opt_is(self.non_space, LINE_BREAK_CLASS_B2) && b == LINE_BREAK_CLASS_B2))
        return false;
    if (a == LINE_BREAK_CLASS_SP)
        return true;
    if ((b == LINE_BREAK_CLASS_QU
         && (!token_initial_quote(right) || !token_east(left) || !(next.some && token_east(next.value))))
        || (a == LINE_BREAK_CLASS_QU
            && (!token_final_quote(left) || !token_east(right)
                || !(self.before.some && token_east(self.before.value)))))
        return false;
    if (a == LINE_BREAK_CLASS_CB || b == LINE_BREAK_CLASS_CB)
        return true;
    if (((a == LINE_BREAK_CLASS_HY || a == LINE_BREAK_CLASS_HH)
         && (b == LINE_BREAK_CLASS_AL || b == LINE_BREAK_CLASS_HL)
         && (!prev.some || linebreak_mandatory(prev.value) || prev.value == LINE_BREAK_CLASS_SP
             || prev.value == LINE_BREAK_CLASS_ZW || prev.value == LINE_BREAK_CLASS_CB
             || prev.value == LINE_BREAK_CLASS_GL))
        || b == LINE_BREAK_CLASS_BA || b == LINE_BREAK_CLASS_HH || b == LINE_BREAK_CLASS_HY
        || b == LINE_BREAK_CLASS_NS || b == LINE_BREAK_CLASS_IN || a == LINE_BREAK_CLASS_BB
        || (opt_is(prev, LINE_BREAK_CLASS_HL) && (a == LINE_BREAK_CLASS_HY || a == LINE_BREAK_CLASS_HH)
            && b != LINE_BREAK_CLASS_HL)
        || (a == LINE_BREAK_CLASS_SY && b == LINE_BREAK_CLASS_HL))
        return false;
    if ((is_al_hl(a) && is_al_hl_nu(b)) || (a == LINE_BREAK_CLASS_NU && is_al_hl(b))
        || (a == LINE_BREAK_CLASS_PR && is_id_eb_em(b)) || (is_id_eb_em(a) && b == LINE_BREAK_CLASS_PO)
        || (is_pr_po(a) && is_al_hl(b)) || (is_al_hl(a) && is_pr_po(b))
        || (a == LINE_BREAK_CLASS_JL
            && (b == LINE_BREAK_CLASS_JL || b == LINE_BREAK_CLASS_JV || b == LINE_BREAK_CLASS_H2
                || b == LINE_BREAK_CLASS_H3))
        || ((a == LINE_BREAK_CLASS_JV || a == LINE_BREAK_CLASS_H2)
            && (b == LINE_BREAK_CLASS_JV || b == LINE_BREAK_CLASS_JT))
        || ((a == LINE_BREAK_CLASS_JT || a == LINE_BREAK_CLASS_H3) && b == LINE_BREAK_CLASS_JT)
        || (is_jamo(a) && b == LINE_BREAK_CLASS_PO) || (a == LINE_BREAK_CLASS_PR && is_jamo(b))
        || (a == LINE_BREAK_CLASS_IS && is_al_hl(b)) || ((self.numeric || self.numeric_close) && is_pr_po(b))
        || (self.numeric && b == LINE_BREAK_CLASS_NU)
        || ((a == LINE_BREAK_CLASS_HY || a == LINE_BREAK_CLASS_IS || is_pr_po(a)) && b == LINE_BREAK_CLASS_NU)
        || (is_pr_po(a) && b == LINE_BREAK_CLASS_OP
            && (opt_is(n, LINE_BREAK_CLASS_NU)
                || (opt_is(n, LINE_BREAK_CLASS_IS) && after_next.some
                    && after_next.value.class == LINE_BREAK_CLASS_NU))))
        return false;
    if ((a == LINE_BREAK_CLASS_AP && token_aksara(right))
        || (token_aksara(left) && (b == LINE_BREAK_CLASS_VF || b == LINE_BREAK_CLASS_VI))
        || (a == LINE_BREAK_CLASS_VI && self.before.some && token_aksara(self.before.value)
            && (b == LINE_BREAK_CLASS_AK || right.ch == 0x25CC))
        || (token_aksara(left) && token_aksara(right) && opt_is(n, LINE_BREAK_CLASS_VF))
        || (is_al_hl_nu(a) && b == LINE_BREAK_CLASS_OP && !token_east(right))
        || (a == LINE_BREAK_CLASS_CP && !token_east(left) && is_al_hl_nu(b))
        || (self.ri_odd && b == LINE_BREAK_CLASS_RI))
        return false;
    return !(
        b == LINE_BREAK_CLASS_EM
        && (a == LINE_BREAK_CLASS_EB
            || (text_tables_is_unassigned_cn(left.ch) && text_tables_is_extended_pictographic(left.ch))));
}
