// text/engine/src/bidi.rs
#include "text.h"

LIST(bidi_status_list, struct bidi_status);

// bidi-2.c defines these; the headers do not declare them.
uint8_t bidi_implicit_inc(uint8_t level, enum bidi_class c);
enum bidi_class bidi_char_bidi_class(uint32_t ch);
bool bidi_is_pure_ltr_class(enum bidi_class c);

static void bidi_step_bracket_scalar(struct scalar_x63 *stack, size_t *len, bool *overflow, uint32_t paired,
                                     uint32_t close, enum bidi_bracket_type kind);
static void bidi_step_bracket_u8(struct u8_x63 *stack, size_t *len, bool *overflow, uint8_t paired,
                                 uint8_t close, enum bidi_bracket_type kind);
static void bidi_step_char_bracket(struct scalar_x63 *stack, size_t *len, bool *overflow, uint32_t ch);
static struct bidi_paragraph bidi_resolve_pure_ltr_ascii_steps(struct u8_list bytes,
                                                               struct bidi_class_list original,
                                                               size_t capacity, struct work_work *work);
static void bidi_collect_flat_checkpoints(struct scalar_list chars, struct bidi_paragraph *p, size_t capacity,
                                          struct work_work *work);

// bidi.rs:452-764
struct bidi_paragraph bidi_resolve_steps(struct slice text, struct u8_option requested,
                                         const struct checkpoint *seed, bool want_checkpoints,
                                         bool compact_pure_ltr, struct work_work *work) {
    struct bidi_class_option restart = {};
    if (seed) {
        requested = (struct u8_option){true, seed->base};
        restart = (struct bidi_class_option){true, seed->strong};
    }
    bool pure_ltr = !(requested.some && requested.value == 1)
                    && !(restart.some && (restart.value == BIDI_CLASS_R || restart.value == BIDI_CLASS_AL));
    bool emit_checkpoints = want_checkpoints && requested.some;
    bool ascii = work_is_ascii(text, work);
    struct u8_list bytes = {(uint8_t *)text.at, text.length, text.length};
    if (compact_pure_ltr && !emit_checkpoints && pure_ltr) {
        bool compact = true;
        if (ascii) {
            for (uint32_t i = 0; compact && i < text.length; i++)
                compact = bidi_is_non_bn_ascii(bytes.at[i]);
        } else {
            for (uint32_t i = 0; compact && i < text.length;) {
                uint32_t ch = next_code_point(text, &i);
                compact = bidi_is_pure_ltr_class(bidi_char_bidi_class(ch));
            }
        }
        if (compact)
            return bidi_paragraph_empty(0);
    }
    struct bidi_class_list original = {};
    struct scalar_list chars = {};
    bool has_explicit = false;
    struct bidi_class_option first_strong = {};
    size_t strong_count = 0;
    if (ascii) {
        for (uint32_t i = 0; i < text.length; i++) {
            enum bidi_class c = bidi_char_bidi_class(bytes.at[i]);
            if (c == BIDI_CLASS_BN) {
                pure_ltr = false;
                has_explicit = true;
            } else if (c == BIDI_CLASS_L) {
                first_strong = (struct bidi_class_option){true, BIDI_CLASS_L};
                strong_count++;
            }
            PUSH(&original, c);
        }
        if (pure_ltr) {
            size_t capacity = emit_checkpoints ? strong_count : 0;
            return bidi_resolve_pure_ltr_ascii_steps(bytes, original, capacity, work);
        }
        struct scalar_list iter = {};
        for (uint32_t i = 0; i < text.length; i++)
            PUSH(&iter, bytes.at[i]);
        chars = work_collect_scalar(work, iter);
    } else {
        for (uint32_t i = 0; i < text.length;) {
            uint32_t ch = next_code_point(text, &i);
            enum bidi_class c = bidi_char_bidi_class(ch);
            pure_ltr = pure_ltr && bidi_is_pure_ltr_class(c);
            if (c == BIDI_CLASS_RLE || c == BIDI_CLASS_RLO || c == BIDI_CLASS_RLI || c == BIDI_CLASS_LRE
                || c == BIDI_CLASS_LRO || c == BIDI_CLASS_LRI || c == BIDI_CLASS_FSI || c == BIDI_CLASS_PDF
                || c == BIDI_CLASS_PDI || c == BIDI_CLASS_BN) {
                has_explicit = true;
            } else if (c == BIDI_CLASS_L || c == BIDI_CLASS_R || c == BIDI_CLASS_AL) {
                if (!first_strong.some)
                    first_strong = (struct bidi_class_option){true, c};
                strong_count++;
            }
            PUSH(&chars, ch);
            PUSH(&original, c);
        }
    }
    size_t n = chars.count;
    if (!has_explicit) {
        bool rtl_first =
            first_strong.some && (first_strong.value == BIDI_CLASS_R || first_strong.value == BIDI_CLASS_AL);
        uint8_t base = requested.some ? requested.value : rtl_first;
        if (base > 1)
            panic(TEXT("assertion failed: base <= 1"));
        struct bidi_class_list classes = {};
        struct u8_option_list levels = {};
        if (pure_ltr) {
            classes = work_filled_bidi_class(work, BIDI_CLASS_L, n);
            levels = work_filled_u8_option(work, (struct u8_option){true, 0}, n);
        } else {
            struct bidi_class_list types = work_copied_bidi_class(work, original);
            enum bidi_class dir = bidi_direction(base);
            sequence_resolve_in_place(
                &types, (struct size_list_option){}, original, chars, base,
                (struct bidi_class_bidi_class_pair){dir, restart.some ? restart.value : dir}, work);
            struct u8_option_list implicit_levels = {};
            EACH (c, types)
                PUSH(&implicit_levels, ((struct u8_option){true, base + bidi_implicit_inc(base, *c)}));
            levels = work_collect_u8_option(work, implicit_levels);
            classes = types;
        }
        struct bidi_paragraph paragraph = {
            .base = base, .levels = levels, .classes = classes, .original = original};
        if (emit_checkpoints && strong_count > 0)
            bidi_collect_flat_checkpoints(chars, &paragraph, strong_count, work);
        return paragraph;
    }
    struct bidi_class_list types = work_copied_bidi_class(work, original);
    struct size_option_list mate = work_filled_size_option(work, (struct size_option){}, n);
    struct size_list inner = {};
    struct bidi_class_option_list fsi = work_filled_bidi_class_option(work, (struct bidi_class_option){}, n);
    struct bidi_class_option first = {};
    for (size_t i = 0; i < n; i++) {
        enum bidi_class c = original.at[i];
        if (bidi_isolate(c)) {
            PUSH(&inner, i);
        } else if (c == BIDI_CLASS_PDI) {
            size_t *j = POP(&inner);
            if (j)
                mate.at[*j] = (struct size_option){true, i};
        } else if (c == BIDI_CLASS_L || c == BIDI_CLASS_R || c == BIDI_CLASS_AL) {
            size_t *open = LAST(inner);
            struct bidi_class_option *slot = open ? &fsi.at[*open] : &first;
            if (!slot->some)
                *slot = (struct bidi_class_option){true, c};
        }
    }
    uint8_t base = requested.some
                       ? requested.value
                       : (first.some && (first.value == BIDI_CLASS_R || first.value == BIDI_CLASS_AL));
    if (base > 1)
        panic(TEXT("assertion failed: base <= 1"));
    struct u8_list levels = work_filled_u8(work, base, n);
    struct bidi_status_list stack = {};
    PUSH(&stack, ((struct bidi_status){.level = base}));
    size_t overflow_iso = 0, overflow_embed = 0, valid_iso = 0;
    struct size_size_pair_list pairs = {};
    struct scalar_x63 brackets = {};
    size_t blen = 0;
    bool bracket_overflow = false;
    size_t byte = 0;
    for (size_t i = 0; i < n; i++) {
        enum bidi_class c = original.at[i];
        struct bidi_status top = *LAST(stack);
        levels.at[i] = top.level;
        switch (c) {
        case BIDI_CLASS_RLE:
        case BIDI_CLASS_RLO:
        case BIDI_CLASS_RLI:
        case BIDI_CLASS_LRE:
        case BIDI_CLASS_LRO:
        case BIDI_CLASS_LRI:
        case BIDI_CLASS_FSI: {
            bool iso = bidi_isolate(c);
            if (iso)
                types.at[i] = top.override_dir.some ? top.override_dir.value : c;
            bool rtl = c == BIDI_CLASS_RLE || c == BIDI_CLASS_RLO || c == BIDI_CLASS_RLI
                       || (c == BIDI_CLASS_FSI && fsi.at[i].some
                           && (fsi.at[i].value == BIDI_CLASS_R || fsi.at[i].value == BIDI_CLASS_AL));
            uint8_t next = rtl ? (uint8_t)((top.level + 1) | 1) : (uint8_t)((top.level + 2) & ~1);
            if (next <= 125 && overflow_iso == 0 && overflow_embed == 0) {
                struct bidi_class_option dir = {};
                if (c == BIDI_CLASS_RLO)
                    dir = (struct bidi_class_option){true, BIDI_CLASS_R};
                else if (c == BIDI_CLASS_LRO)
                    dir = (struct bidi_class_option){true, BIDI_CLASS_L};
                PUSH(&stack, ((struct bidi_status){.level = next, .override_dir = dir, .isolate = iso}));
                if (iso)
                    valid_iso++;
            } else if (iso) {
                overflow_iso++;
            } else if (overflow_iso == 0) {
                overflow_embed++;
            }
            break;
        }
        case BIDI_CLASS_PDI:
            if (overflow_iso > 0) {
                overflow_iso--;
            } else if (valid_iso > 0) {
                overflow_embed = 0;
                while (!POP(&stack)->isolate) {
                }
                valid_iso--;
            }
            top = *LAST(stack);
            levels.at[i] = top.level;
            types.at[i] = top.override_dir.some ? top.override_dir.value : c;
            break;
        case BIDI_CLASS_PDF:
            if (overflow_iso == 0) {
                if (overflow_embed > 0)
                    overflow_embed--;
                else if (stack.count > 1 && !top.isolate)
                    (void)POP(&stack);
            }
            break;
        case BIDI_CLASS_B:
            levels.at[i] = base;
            break;
        case BIDI_CLASS_BN:
            break;
        default:
            types.at[i] = top.override_dir.some ? top.override_dir.value : c;
            break;
        }
        if (emit_checkpoints) {
            byte += character_length(chars.at[i]);
            if (!bracket_overflow && stack.count == 1 && overflow_iso == 0 && overflow_embed == 0) {
                bidi_step_char_bracket(&brackets, &blen, &bracket_overflow, chars.at[i]);
                if (!bracket_overflow && blen == 0
                    && (c == BIDI_CLASS_L || c == BIDI_CLASS_R || c == BIDI_CLASS_AL))
                    PUSH(&pairs, ((struct size_size_pair){i, byte}));
            }
        }
    }
    struct size_list active = {};
    for (size_t i = 0; i < n; i++) {
        if (!bidi_removed(original.at[i]))
            PUSH(&active, i);
    }
    struct size_range_list runs = {};
    struct size_list run_at = work_filled_size(work, 0, n);
    for (size_t j = 0; j < active.count; j++) {
        size_t i = active.at[j];
        if (j == 0 || levels.at[i] != levels.at[active.at[j - 1]])
            PUSH(&runs, ((struct size_range){j, j + 1}));
        else
            LAST(runs)->end = j + 1;
        run_at.at[i] = runs.count - 1;
    }
    struct bool_list visited = work_filled_bool(work, false, runs.count);
    struct u8_list implicit = work_copied_u8(work, levels);
    struct size_list seq = {};
    for (size_t k = 0; k < runs.count; k++) {
        if (visited.at[k])
            continue;
        seq.count = 0;
        size_t run = k;
        size_t start = runs.at[k].start;
        size_t initial = active.at[start];
        uint8_t prev = start == 0 ? base : levels.at[active.at[start - 1]];
        uint8_t sos_level = levels.at[initial] > prev ? levels.at[initial] : prev;
        enum bidi_class sos = bidi_direction(sos_level);
        size_t end;
        for (;;) {
            visited.at[run] = true;
            struct size_range r = runs.at[run];
            work_extend_size(work, &seq, SUBLIST(active, r.start, r.end));
            size_t closer = active.at[r.end - 1];
            if (mate.at[closer].some) {
                size_t j = run_at.at[mate.at[closer].value];
                if (!visited.at[j]) {
                    run = j;
                    continue;
                }
            }
            end = r.end;
            break;
        }
        size_t last = *LAST(seq);
        bool after_run = end < active.count && !bidi_isolate(original.at[last]);
        uint8_t after = after_run ? levels.at[active.at[end]] : base;
        uint8_t eos_level = levels.at[last] > after ? levels.at[last] : after;
        enum bidi_class eos = bidi_direction(eos_level);
        enum bidi_class strong =
            (start == 0 && levels.at[initial] == base && restart.some) ? restart.value : sos;
        struct bidi_class_list seq_types = {};
        EACH (i, seq)
            PUSH(&seq_types, types.at[*i]);
        struct bidi_class_list classes = work_collect_bidi_class(work, seq_types);
        sequence_resolve_in_place(&classes, (struct size_list_option){true, seq}, original, chars,
                                  levels.at[initial], (struct bidi_class_bidi_class_pair){eos, strong}, work);
        for (size_t q = 0; q < seq.count; q++) {
            size_t i = seq.at[q];
            types.at[i] = classes.at[q];
            implicit.at[i] += bidi_implicit_inc(levels.at[i], classes.at[q]);
        }
    }
    struct checkpoint_list mapped = {};
    EACH (pair, pairs)
        PUSH(&mapped, checkpoint_new(pair->second, base, original.at[pair->first], implicit.at[pair->first],
                                     types.at[pair->first]));
    struct checkpoint_list checkpoints = work_collect_checkpoint(work, mapped);
    struct u8_option_list output_levels = {};
    for (size_t i = 0; i < n; i++) {
        struct u8_option v = {};
        if (!bidi_removed(original.at[i]))
            v = (struct u8_option){true, implicit.at[i]};
        PUSH(&output_levels, v);
    }
    return (struct bidi_paragraph){
        .base = base,
        .levels = work_collect_u8_option(work, output_levels),
        .classes = types,
        .original = original,
        .checkpoints = checkpoints,
    };
}

// bidi.rs:765-771
uint32_t bidi_canonical(uint32_t c) {
    if (c == 0x2329)
        return 0x3008;
    if (c == 0x232a)
        return 0x3009;
    return c;
}

// bidi.rs:773-793
static void bidi_step_bracket_scalar(struct scalar_x63 *stack, size_t *len, bool *overflow, uint32_t paired,
                                     uint32_t close, enum bidi_bracket_type kind) {
    switch (kind) {
    case BIDI_BRACKET_TYPE_OPEN:
        if (*len == 63) {
            *overflow = true;
        } else {
            stack->at[*len] = paired;
            (*len)++;
        }
        break;
    case BIDI_BRACKET_TYPE_CLOSE:
        for (size_t j = *len; j > 0; j--) {
            if (stack->at[j - 1] == close) {
                *len = j - 1;
                break;
            }
        }
        break;
    }
}

// bidi.rs:773-793
static void bidi_step_bracket_u8(struct u8_x63 *stack, size_t *len, bool *overflow, uint8_t paired,
                                 uint8_t close, enum bidi_bracket_type kind) {
    switch (kind) {
    case BIDI_BRACKET_TYPE_OPEN:
        if (*len == 63) {
            *overflow = true;
        } else {
            stack->at[*len] = paired;
            (*len)++;
        }
        break;
    case BIDI_BRACKET_TYPE_CLOSE:
        for (size_t j = *len; j > 0; j--) {
            if (stack->at[j - 1] == close) {
                *len = j - 1;
                break;
            }
        }
        break;
    }
}

// bidi.rs:795-799
static void bidi_step_char_bracket(struct scalar_x63 *stack, size_t *len, bool *overflow, uint32_t ch) {
    struct scalar_bidi_bracket_type_pair_option pair = bidi_char_bidi_bracket(ch);
    if (pair.some)
        bidi_step_bracket_scalar(stack, len, overflow, bidi_canonical(pair.value.first), bidi_canonical(ch),
                                 pair.value.second);
}

// bidi.rs:802-838
// Fast path for pure-ASCII LTR paragraphs without allocating `Vec<char>`.
static struct bidi_paragraph bidi_resolve_pure_ltr_ascii_steps(struct u8_list bytes,
                                                               struct bidi_class_list original,
                                                               size_t capacity, struct work_work *work) {
    size_t n = bytes.count;
    struct checkpoint_list checkpoints = {};
    if (capacity != 0) {
        struct u8_x63 brackets = {};
        size_t blen = 0;
        bool overflow = false;
        for (size_t i = 0; i < n; i++) {
            if (overflow)
                continue;
            uint8_t b = bytes.at[i];
            if (is_ascii_letter(b)) {
                if (blen == 0)
                    PUSH(&checkpoints, checkpoint_new(i + 1, 0, BIDI_CLASS_L, 0, BIDI_CLASS_L));
            } else {
                struct u8_bidi_bracket_type_pair_option pair = bidi_ascii_bidi_bracket(b);
                if (pair.some)
                    bidi_step_bracket_u8(&brackets, &blen, &overflow, pair.value.first, b, pair.value.second);
            }
        }
    }
    struct u8_option_list levels = work_filled_u8_option(work, (struct u8_option){true, 0}, n);
    struct bidi_class_list classes = work_filled_bidi_class(work, BIDI_CLASS_L, n);
    return (struct bidi_paragraph){
        .base = 0,
        .levels = levels,
        .classes = classes,
        .original = original,
        .checkpoints = checkpoints,
    };
}

// bidi.rs:840-863
static void bidi_collect_flat_checkpoints(struct scalar_list chars, struct bidi_paragraph *p, size_t capacity,
                                          struct work_work *work) {
    (void)capacity;
    (void)work;
    struct scalar_x63 brackets = {};
    size_t blen = 0;
    bool overflow = false;
    size_t byte = 0;
    for (size_t i = 0; i < p->original.count; i++) {
        enum bidi_class c = p->original.at[i];
        byte += character_length(chars.at[i]);
        if (!overflow) {
            if (c == BIDI_CLASS_ON)
                bidi_step_char_bracket(&brackets, &blen, &overflow, chars.at[i]);
            if (!overflow && blen == 0 && (c == BIDI_CLASS_L || c == BIDI_CLASS_R || c == BIDI_CLASS_AL)) {
                uint8_t lv = p->levels.at[i].some ? p->levels.at[i].value : p->base;
                PUSH(&p->checkpoints, checkpoint_new(byte, p->base, c, lv, p->classes.at[i]));
            }
        }
    }
}
