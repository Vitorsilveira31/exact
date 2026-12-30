// text/engine/src/linebreak/css.rs
#include "../text.h"

static struct bool_option css_line_break_override(struct css_line_break_config config, uint32_t before,
                                                  uint32_t after, enum line_break_class a,
                                                  enum line_break_class b,
                                                  bool (*word)(void *context, enum line_break_class),
                                                  void *context);

// The bytes of a character in UTF-8.
static size_t css_utf8_len(uint32_t ch) {
    return ch < 0x80 ? 1 : ch < 0x800 ? 2 : ch < 0x10000 ? 3 : 4;
}

// Whether `byte` is one of the sorted `words`.
static bool css_words_has(struct size_list words, size_t byte) {
    size_t lo = 0, hi = words.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (words.at[mid] == byte)
            return true;
        if (words.at[mid] < byte)
            lo = mid + 1;
        else
            hi = mid;
    }
    return false;
}

// The state that the closures of `breaks_in_flow` share.
struct css_flow_config {
    const struct items_flow *source;
    const struct break_input *projected;
    const struct items_flow *flow;
    struct style_text_style_list styles;
    struct css_line_break_config_option single;
};

// css.rs:449-451
static struct css_line_break_config css_flow_config_at(void *context, size_t byte) {
    const struct css_flow_config *c = context;
    if (c->single.some)
        return c->single.value;
    return css_line_break_config_at(c->flow, items_flow_index(c->flow, byte), c->styles);
}

// css.rs:452-495
static struct break_kind_option css_flow_before_space(void *context, size_t byte, uint32_t before,
                                                      struct css_line_break_config left) {
    const struct css_flow_config *c = context;
    const struct items_flow *source = c->source, *flow = c->flow;
    bool prior_space = before == ' ' || before == '\t';
    if ((source->edges.count == 0 && before != 0xFFFC) || shape_paragraph_as_str(&flow->text).at[byte] != ' '
        || (prior_space && left.white_space == STYLE_WHITE_SPACE_BREAK_SPACES)
        || (left.line_break == LINE_BREAK_ANYWHERE && whitespace_wraps(left.white_space)))
        return (struct break_kind_option){};
    struct css_line_break_config right = css_flow_config_at(context, byte);
    size_t i = items_flow_index(flow, byte);
    size_t original = c->projected ? c->projected->original.at[i] : byte;
    struct items_cell previous = source->cells.at[items_flow_index(source, original) - 1];
    struct size_option place = {items_cell_is_place(previous), items_cell_byte(previous)};
    bool from_pre_wrap = left.white_space == STYLE_WHITE_SPACE_PRE_WRAP && !place.some;
    switch (right.white_space) {
    case STYLE_WHITE_SPACE_NORMAL:
    case STYLE_WHITE_SPACE_PRE_LINE:
        if (prior_space && from_pre_wrap)
            return (struct break_kind_option){i + 1 < flow->cells.count, BREAK_KIND_SOFT};
        return (struct break_kind_option){};
    case STYLE_WHITE_SPACE_BREAK_SPACES:
        if (items_cell_is_atomic(previous) && !place.some && whitespace_wraps(left.white_space))
            return (struct break_kind_option){true, BREAK_KIND_SOFT};
        if (!prior_space)
            return (struct break_kind_option){css_line_break_config_emergency(right), BREAK_KIND_EMERGENCY};
        break;
    case STYLE_WHITE_SPACE_PRE:
        break;
    case STYLE_WHITE_SPACE_NOWRAP:
        if (!from_pre_wrap)
            return (struct break_kind_option){};
        break;
    default:
        return (struct break_kind_option){};
    }
    // A closing edge before the place can also break after it.
    size_t from = c->projected ? c->projected->original.at[i - 1] + css_utf8_len(before) : byte;
    struct size_option closing = items_flow_closing_style(source, from, place.some ? place.value : original);
    if (closing.some && whitespace_wraps(whitespace_wrapping_mode(&c->styles.at[closing.value])))
        return (struct break_kind_option){true, BREAK_KIND_SOFT};
    if (prior_space && place.some)
        return (struct break_kind_option){};
    bool emergency =
        (prior_space && whitespace_wraps(left.white_space)) || css_line_break_config_emergency(left);
    return (struct break_kind_option){emergency, BREAK_KIND_EMERGENCY};
}

// css.rs:499-509
static struct css_line_break_config_option css_flow_around(void *context, size_t byte) {
    const struct css_flow_config *c = context;
    size_t at = c->projected ? c->projected->original.at[items_flow_index(c->flow, byte)] : byte;
    struct css_line_break_config next = css_flow_config_at(context, byte);
    if (!whitespace_wraps(next.white_space))
        return (struct css_line_break_config_option){};
    struct items_item_ref_list edges = items_flow_edges_at(c->source, at);
    bool ends = false;
    EACH (edge, edges) {
        ends = (*edge)->kind.kind == ITEMS_ITEM_KIND_INLINE_BOX_END;
        if (ends)
            break;
    }
    if (!ends)
        return (struct css_line_break_config_option){};
    bool closes = items_flow_closing_style(c->source, at, at).some;
    if (closes)
        return (struct css_line_break_config_option){true, next};
    return (struct css_line_break_config_option){
        true, css_line_break_config_from_style_text_style_ref(&c->styles.at[0])};
}

// css.rs:408-513
struct segmentation_list css_breaks_in_flow(struct items_flow_ref_break_input_ref_pair __arg0,
                                            struct style_text_style_list styles, struct shaper *shaper,
                                            const struct grapheme_bounds *clusters, struct break_state state,
                                            struct work_work *work,
                                            void (*emit)(void *context, struct css_break), void *context) {
    const struct items_flow *source = __arg0.first;
    const struct break_input *projected = __arg0.second;
    const struct items_flow *flow = projected ? &projected->visible : source;
    struct segmentation_list recorded = {};
    struct size_list words = {};
    size_t start = 0;
    if (!items_flow_is_ascii(flow)) {
        while (start < flow->cells.count) {
            struct lang lang = styles.at[items_flow_style(flow, start)].lang;
            size_t end = start;
            bool sa = false;
            while (end < flow->cells.count && lang_equal(styles.at[items_flow_style(flow, end)].lang, lang)) {
                uint32_t ch = items_cell_ch(flow->cells.at[end]);
                if (ch >= 0x80)
                    sa |= text_tables_line_break_class(ch) == LINE_BREAK_CLASS_SA;
                end++;
            }
            size_t byte = items_flow_byte(flow, start);
            struct segmentation_option ok_seg = {};
            if (sa)
                ok_seg = shaper->word_boundaries(
                    shaper->self,
                    slice_range(shape_paragraph_as_str(&flow->text), byte, items_flow_byte(flow, end)), lang);
            if (ok_seg.some) {
                struct segmentation seg = ok_seg.value;
                EACH (b, seg.boundaries) {
                    *b += byte;
                }
                EXTEND(&words, seg.boundaries);
                PUSH(&recorded, seg);
            }
            start = end;
        }
    }
    struct css_flow_config config = {source, projected, flow, styles, {}};
    if (styles.count == 1)
        config.single = (struct css_line_break_config_option){
            true, css_line_break_config_from_style_text_style_ref(&styles.at[0])};
    struct line_break_rules_line_break_before_space_line_break_around_triple opts = {
        {css_flow_config_at, &config},
        {css_flow_before_space, &config},
        {css_flow_around, &config},
    };
    css_tailored_from(shape_paragraph_as_str(&flow->text), opts, clusters, words, state, work, emit, context);
    return recorded;
}

// The state that the closures of `tailored_from` share.
struct css_tailored {
    struct slice text;
    struct line_break_rules_line_break_before_space_line_break_around_triple fns;
    struct size_list words;
    void (*emit)(void *context, struct css_break);
    void *emit_context;
};

// The word classes of css.rs:569.
static bool css_word([[maybe_unused]] void *context, enum line_break_class c) {
    return c == LINE_BREAK_CLASS_AL || c == LINE_BREAK_CLASS_AI || c == LINE_BREAK_CLASS_HL
           || c == LINE_BREAK_CLASS_NU || c == LINE_BREAK_CLASS_ID || c == LINE_BREAK_CLASS_CJ
           || c == LINE_BREAK_CLASS_JL || c == LINE_BREAK_CLASS_JV || c == LINE_BREAK_CLASS_JT
           || c == LINE_BREAK_CLASS_H2 || c == LINE_BREAK_CLASS_H3 || c == LINE_BREAK_CLASS_SA;
}

// The token of the ASCII byte at `index`, when the text has one there.
static struct token_option css_ascii_token_at(struct slice text, size_t index) {
    if (index >= text.length)
        return (struct token_option){};
    return (struct token_option){true, linebreak_ascii_token((uint8_t)text.at[index])};
}

// css.rs:629-631
static bool css_can_skip(struct css_line_break_config c) {
    return c.line_break != LINE_BREAK_ANYWHERE && c.word_break != WORD_BREAK_BREAK_ALL
           && !css_line_break_config_emergency(c);
}

// css.rs:658-660 (the `Strict | Normal` test of the token stream)
static bool css_tailored_strict(void *context, size_t byte) {
    const struct css_tailored *t = context;
    enum line_break line_break = t->fns.first.call(t->fns.first.context, byte).line_break;
    return line_break == LINE_BREAK_STRICT || line_break == LINE_BREAK_NORMAL;
}

// css.rs:570-609: whether the rules allow a soft break at `byte`, between `before` and `after`.
static bool css_tailored_soft(struct css_tailored *t, size_t byte, uint32_t before, uint32_t after,
                              enum line_break_class a, enum line_break_class b,
                              struct css_line_break_config config, struct break_state state,
                              const struct token_option next[3], bool ascii) {
    struct token_option right = next[0];
    if (linebreak_mandatory(b))
        return false;
    if (config.line_break == LINE_BREAK_ANYWHERE
        || (config.white_space == STYLE_WHITE_SPACE_BREAK_SPACES && (before == ' ' || before == '\t')))
        return true;
    if (after == ' ' || after == '\t' || (before == 0xAD && after == 0xAD))
        return false;
    if (before == ' ' || before == '\t' || before == 0xAD)
        return true;
    if (a == LINE_BREAK_CLASS_SA && b == LINE_BREAK_CLASS_SA && config.word_break != WORD_BREAK_BREAK_ALL)
        return css_words_has(t->words, byte);
    if (config.word_break == WORD_BREAK_KEEP_ALL || config.word_break == WORD_BREAK_BREAK_ALL) {
        if (!state.last.some)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        if (css_word(NULL, state.last.value.class) && css_word(NULL, b))
            return config.word_break == WORD_BREAK_BREAK_ALL;
    }
    if ((state.last.some
         && (state.last.value.class == LINE_BREAK_CLASS_HY || state.last.value.class == LINE_BREAK_CLASS_HH))
        && state.before.some && state.before.value.ch == '\t' && right.some
        && (right.value.class == LINE_BREAK_CLASS_AL || right.value.class == LINE_BREAK_CLASS_HL))
        return false;
    if (!ascii) {
        struct bool_option allow = css_line_break_override(config, before, after, a, b, css_word, NULL);
        if (allow.some)
            return allow.value;
    }
    if ((before == '/' && is_ascii_alphanumeric(after)) || (is_ascii_punctuation(before) && after == '>')
        || (is_ascii_alphanumeric(before) && is_ascii_alphanumeric(after)))
        return false;
    if (before == '-' && is_ascii_digit(after))
        return byte >= 2 && is_ascii_alphanumeric((uint8_t)t->text.at[byte - 2]);
    if (ascii)
        return right.some
               && break_state_allows(state, right.value, css_ascii_token_at(t->text, byte + 1),
                                     css_ascii_token_at(t->text, byte + 2));
    return right.some && break_state_allows(state, right.value, next[1], next[2]);
}

// css.rs:541-628: emits the break at `byte` when the rules allow one there.
static void css_tailored_emit_at(struct css_tailored *t, size_t byte, uint32_t before,
                                 enum line_break_class a, struct break_state state,
                                 const struct token_option next[3], bool ascii) {
    struct css_line_break_config config =
        t->fns.first.call(t->fns.first.context, byte - css_utf8_len(before));
    struct token_option right = next[0];
    enum break_kind kind = BREAK_KIND_SOFT;
    if (linebreak_mandatory(a)) {
        kind = BREAK_KIND_FORCED;
    } else if (byte == t->text.length) {
        kind = BREAK_KIND_END;
    } else {
        struct break_kind_option before_kind =
            t->fns.second.call(t->fns.second.context, byte, before, config);
        if (before_kind.some) {
            kind = before_kind.value;
        } else {
            if (!whitespace_wraps(config.white_space)) {
                struct css_line_break_config_option around = t->fns.third.call(t->fns.third.context, byte);
                if (!(around.some && whitespace_wraps(around.value.white_space)
                      && !(before == ' ' || before == '\t')))
                    return;
                config = around.value;
            }
            uint32_t after;
            enum line_break_class b;
            if (ascii) {
                uint8_t nb = (uint8_t)t->text.at[byte];
                after = nb;
                b = ASCII_LINE_BREAK.at[nb];
            } else {
                uint32_t offset = 0;
                after = next_code_point(slice_range(t->text, byte, t->text.length), &offset);
                b = linebreak_raw_class(after);
            }
            if (css_tailored_soft(t, byte, before, after, a, b, config, state, next, ascii))
                kind = BREAK_KIND_SOFT;
            else if (css_line_break_config_emergency(config) && !linebreak_mandatory(b))
                kind = BREAK_KIND_EMERGENCY;
            else
                return;
        }
    }
    struct break_state after_lookahead = state;
    if (right.some)
        break_state_push(&after_lookahead, right.value);
    t->emit(t->emit_context, (struct css_break){byte, kind, after_lookahead, state});
}

// css.rs:528-677
void css_tailored_from(struct slice text,
                       struct line_break_rules_line_break_before_space_line_break_around_triple __arg1,
                       const struct grapheme_bounds *clusters, struct size_list words,
                       struct break_state state, struct work_work *work,
                       void (*emit)(void *context, struct css_break), void *context) {
    struct css_tailored t = {text, __arg1, words, emit, context};
    if (clusters->kind == GRAPHEME_BOUNDS_EVERY_BYTE && clusters->every_byte == text.length
        && linebreak_is_plain_ascii_tokens((struct u8_list){(uint8_t *)text.at, text.length, text.length},
                                           work)) {
        size_t byte = 1;
        while (byte <= text.length) {
            size_t chunk_end = byte + 255 < text.length ? byte + 255 : text.length;
            while (byte <= chunk_end) {
                uint8_t prev_b = (uint8_t)text.at[byte - 1];
                struct token prev = linebreak_ascii_token(prev_b);
                break_state_push_kind(&state, prev);
                bool skip =
                    byte < text.length && is_ascii_alphanumeric(prev_b)
                    && is_ascii_alphanumeric((uint8_t)text.at[byte])
                    && css_can_skip(__arg1.first.call(__arg1.first.context, byte - 1))
                    && (whitespace_wraps(__arg1.first.call(__arg1.first.context, byte - 1).white_space)
                        || !__arg1.third.call(__arg1.third.context, byte).some
                        || css_can_skip(__arg1.third.call(__arg1.third.context, byte).value));
                if (!skip) {
                    struct token_option next[3] = {css_ascii_token_at(text, byte)};
                    css_tailored_emit_at(&t, byte, prev.ch, prev.class, state, next, true);
                }
                byte++;
            }
        }
        return;
    }
    struct token_stream_callback stream = token_stream_callback_new(text, css_tailored_strict, &t);
    token_stream_callback_fill(&stream, work);
    struct size_list bounds = grapheme_bounds_iter(clusters);
    for (uint32_t k = 1; k < bounds.count; k++) {
        size_t byte = bounds.at[k];
        for (struct size_token_pair_option front = token_stream_callback_get(&stream, 0);
             front.some && front.value.first < byte; front = token_stream_callback_get(&stream, 0)) {
            break_state_push(&state, token_stream_callback_pop(&stream).second);
            token_stream_callback_fill(&stream, work);
        }
        uint32_t before = slice_last(slice_to(text, byte));
        struct token_option next[3] = {};
        struct size_token_pair_option first = token_stream_callback_get(&stream, 0);
        if (first.some && first.value.first == byte)
            next[0] = (struct token_option){true, first.value.second};
        struct size_token_pair_option second = token_stream_callback_get(&stream, 1);
        if (second.some)
            next[1] = (struct token_option){true, second.value.second};
        struct size_token_pair_option third = token_stream_callback_get(&stream, 2);
        if (third.some)
            next[2] = (struct token_option){true, third.value.second};
        css_tailored_emit_at(&t, byte, before, linebreak_raw_class(before), state, next, false);
    }
}

// css.rs:679-712
static struct bool_option css_line_break_override(struct css_line_break_config config, uint32_t before,
                                                  uint32_t after, enum line_break_class a,
                                                  enum line_break_class b,
                                                  bool (*word)(void *context, enum line_break_class),
                                                  void *context) {
    if (config.line_break == LINE_BREAK_AUTO)
        return (struct bool_option){};
    bool cjk = before >= 0x80
               && (text_tables_script(before) == GEN_SCRIPT_SCRIPT_HAN
                   || text_tables_script(before) == GEN_SCRIPT_SCRIPT_HIRAGANA
                   || text_tables_script(before) == GEN_SCRIPT_SCRIPT_KATAKANA);
    bool loose = config.line_break == LINE_BREAK_LOOSE;
    switch (after) {
    case 0x301C: // 〜
    case 0x30A0: // ゠
        return (struct bool_option){true, cjk && config.line_break != LINE_BREAK_STRICT};
    case 0x2010: // ‐
    case 0x2013: // –
        return (struct bool_option){
            true, loose
                      && (a == LINE_BREAK_CLASS_ID
                          || (config.word_break == WORD_BREAK_BREAK_ALL && word(context, a)))};
    case 0x3005: // 々
    case 0x303B: // 〻
    case 0x309D: // ゝ
    case 0x309E: // ゞ
    case 0x30FD: // ヽ
    case 0x30FE: // ヾ
        return (struct bool_option){true, loose};
    case 0x30FB: // ・
    case 0xFF1A: // ：
    case 0xFF1B: // ；
    case 0xFF65: // ･
    case 0x203C: // ‼
    case 0x2047: // ⁇
    case 0x2048: // ⁈
    case 0x2049: // ⁉
    case 0xFF01: // ！
    case 0xFF1F: // ？
        return (struct bool_option){true, loose && cjk};
    default:
        break;
    }
    if (a == LINE_BREAK_CLASS_IN && b == LINE_BREAK_CLASS_IN)
        return (struct bool_option){true, loose};
    if (b == LINE_BREAK_CLASS_PO && after >= 0x80) {
        enum east_asian_width width = text_tables_east_asian_width(after);
        if (width == EAST_ASIAN_WIDTH_A || width == EAST_ASIAN_WIDTH_W || width == EAST_ASIAN_WIDTH_F)
            return (struct bool_option){true, loose && cjk};
    }
    return (struct bool_option){};
}
