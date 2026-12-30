// text/engine/src/itemize.rs
#include "text.h"

static struct size_size_pair_option open_closed_by(struct open *self, uint32_t closing);
static struct gen_script_script_option script_set_apply_one(struct script_set *self,
                                                            enum gen_script_script s);
static struct gen_script_script_option script_set_apply_extensions(struct script_set *self,
                                                                   struct gen_script_script_list exts);

// itemize.rs:39-41
struct size_option itemization_context(const struct itemization *self, size_t cell) {
    if (cell >= self->contexts.count)
        return (struct size_option){};
    return self->contexts.at[cell];
}

// itemize.rs:63-65
double inline_edge_advance(struct inline_edge self) {
    return layout_unit_to_f64(self.decoration) + layout_unit_to_f64(self.margin);
}

// itemize.rs:75-77
bool itemize_specific(enum gen_script_script s) {
    return s != GEN_SCRIPT_SCRIPT_COMMON && s != GEN_SCRIPT_SCRIPT_INHERITED
           && s != GEN_SCRIPT_SCRIPT_UNKNOWN;
}

// itemize.rs:90-93
void open_push(struct open *self, uint32_t closing, size_t cell) {
    bool fresh;
    size_t *place = scalar_size_map_entry(&self->innermost, closing, &fresh);
    struct size_option below = fresh ? (struct size_option){} : (struct size_option){true, *place};
    *place = work_parts_scalar_size_size_option_triple_len(&self->stack);
    work_parts_scalar_size_size_option_triple_push(
        &self->stack, (struct scalar_size_size_option_triple){closing, cell, below});
}

// itemize.rs:95-98
// The place and the cell of the innermost open bracket that `closing` closes.
static struct size_size_pair_option open_closed_by(struct open *self, uint32_t closing) {
    size_t *at = scalar_size_map_get(self->innermost, closing);
    if (!at)
        return (struct size_size_pair_option){};
    size_t cell = work_parts_scalar_size_size_option_triple_get_mut(&self->stack, *at)->second;
    return (struct size_size_pair_option){true, {*at, cell}};
}

// itemize.rs:100-108
void open_pop(struct open *self) {
    struct scalar_size_size_option_triple_option top =
        work_parts_scalar_size_size_option_triple_pop(&self->stack);
    if (!top.some)
        return;
    if (top.value.third.some)
        scalar_size_map_put(&self->innermost, top.value.first, top.value.third.value);
    else
        scalar_size_map_remove(&self->innermost, top.value.first, nullptr);
}

// itemize.rs:118-124
struct gen_script_script_option script_set_first(const struct script_set *self) {
    if (self->kind == SCRIPT_SET_ONE)
        return (struct gen_script_script_option){true, self->one};
    if (self->kind == SCRIPT_SET_MANY && self->many.count)
        return (struct gen_script_script_option){true, self->many.at[0]};
    return (struct gen_script_script_option){};
}

static bool script_list_has(struct gen_script_script_list list, enum gen_script_script s) {
    EACH (x, list)
        if (*x == s)
            return true;
    return false;
}

// itemize.rs:127-135
static struct gen_script_script_option script_set_apply_one(struct script_set *self,
                                                            enum gen_script_script s) {
    struct gen_script_script_option previous = {};
    if (self->kind == SCRIPT_SET_ONE && self->one != s)
        previous = (struct gen_script_script_option){true, self->one};
    else if (self->kind == SCRIPT_SET_MANY && !script_list_has(self->many, s))
        previous = (struct gen_script_script_option){true, self->many.at[0]};
    *self = (struct script_set){.kind = SCRIPT_SET_ONE, .one = s};
    return previous;
}

// itemize.rs:137-160
static struct gen_script_script_option script_set_apply_extensions(struct script_set *self,
                                                                   struct gen_script_script_list exts) {
    struct gen_script_script_list specific_exts = {};
    EACH (s, exts)
        if (itemize_specific(*s))
            PUSH(&specific_exts, *s);
    if (!specific_exts.count)
        return (struct gen_script_script_option){};
    if (specific_exts.count == 1)
        return script_set_apply_one(self, specific_exts.at[0]);
    struct gen_script_script_option previous = script_set_first(self);
    if (self->kind == SCRIPT_SET_ONE && script_list_has(exts, self->one))
        return (struct gen_script_script_option){};
    if (self->kind == SCRIPT_SET_MANY) {
        RETAIN(s, &self->many, script_list_has(exts, *s));
        if (self->many.count == 1) {
            *self = (struct script_set){.kind = SCRIPT_SET_ONE, .one = self->many.at[0]};
            return (struct gen_script_script_option){};
        }
        if (self->many.count)
            return (struct gen_script_script_option){};
    }
    self->kind = SCRIPT_SET_MANY;
    self->many = specific_exts;
    return previous;
}

// itemize.rs:169-174
enum gen_script_script scripts_get(const struct scripts *self, size_t i) {
    if (self->kind == SCRIPTS_UNIFORM)
        return self->uniform;
    if (i >= self->per_cell.count)
        UNREACHABLE("scripts index out of bounds");
    return self->per_cell.at[i];
}

// itemize.rs:177-245
struct scripts_size_pair itemize_scripts(const struct items_flow *flow, struct work_work *work) {
    if (items_flow_is_ascii(flow)) {
        struct slice text = shape_paragraph_as_str(&flow->text);
        size_t end = text.length;
        while (end > 0) {
            size_t start = end > 256 ? end - 256 : 0;
            for (size_t i = end; i > start; i--)
                if (is_ascii_letter(text.at[i - 1]))
                    return (struct scripts_size_pair){
                        {.kind = SCRIPTS_UNIFORM, .uniform = GEN_SCRIPT_SCRIPT_LATIN}, i};
            end = start;
        }
        return (struct scripts_size_pair){{.kind = SCRIPTS_UNIFORM, .uniform = GEN_SCRIPT_SCRIPT_COMMON}, 0};
    }
    uint32_t total = flow->cells.count;
    struct gen_script_script_list out = {};
    struct open open = open_default();
    struct script_set choices = {};
    size_t committed = 0;
    for (uint32_t i = 0; i < flow->cells.count; i++) {
        uint32_t ch = items_cell_ch(flow->cells.at[i]);
        struct gen_script_script_option completed = {};
        if (is_ascii_letter(ch)) {
            completed = script_set_apply_one(&choices, GEN_SCRIPT_SCRIPT_LATIN);
        } else {
            struct gen_script_script_option paired = {};
            struct scalar_bidi_bracket_type_pair_option bracket = bidi_char_bidi_bracket(ch);
            if (bracket.some) {
                if (bracket.value.second == BIDI_BRACKET_TYPE_OPEN) {
                    open_push(&open, bracket.value.first, i);
                } else {
                    struct size_size_pair_option closed = open_closed_by(&open, ch);
                    if (closed.some) {
                        open_pop(&open);
                        while (work_parts_scalar_size_size_option_triple_len(&open.stack)
                               > closed.value.first)
                            open_pop(&open);
                        size_t k = closed.value.second;
                        if (k < out.count && itemize_specific(out.at[k]))
                            paired = (struct gen_script_script_option){true, out.at[k]};
                    }
                }
            }
            if (paired.some) {
                completed = script_set_apply_one(&choices, paired.value);
            } else if (ch < 128) {
                continue;
            } else {
                completed = script_set_apply_extensions(&choices, text_tables_script_extensions(ch));
            }
        }
        if (completed.some)
            work_grow_gen_script_script(work, &out, completed.value, i);
        if (is_ascii_letter(ch) || (ch >= 128 && itemize_specific(text_tables_script(ch))))
            committed = items_flow_byte(flow, i + 1);
    }
    struct gen_script_script_option first = script_set_first(&choices);
    enum gen_script_script tail = first.some ? first.value : GEN_SCRIPT_SCRIPT_COMMON;
    if (!out.count)
        return (struct scripts_size_pair){{.kind = SCRIPTS_UNIFORM, .uniform = tail}, committed};
    work_grow_gen_script_script(work, &out, tail, total);
    return (struct scripts_size_pair){{.kind = SCRIPTS_PER_CELL, .per_cell = out}, committed};
}

// itemize.rs:246-252
bool itemize_same_metrics(const struct style_text_style *a, const struct style_text_style *b) {
    return style_font_style_equal(&a->font, &b->font) && lang_equal(a->lang, b->lang)
           && layout_unit_equal(a->letter_spacing, b->letter_spacing)
           && layout_unit_equal(a->word_spacing, b->word_spacing)
           && style_vertical_align_equal(a->vertical_align, b->vertical_align);
}

// itemize.rs:264-305
struct itemize_edge_list itemize_edges(const struct items_flow *flow, struct work_work *work) {
    (void)work;
    struct size_list stack = {};
    struct itemize_edge_list edges = {};
    EACH (e, flow->edges) {
        bool start, split;
        struct layout_unit parts[3];
        if (e->kind.kind == ITEMS_ITEM_KIND_INLINE_BOX_START) {
            start = true;
            parts[0] = e->kind.inline_box_start.padding_start;
            parts[1] = e->kind.inline_box_start.border_start;
            parts[2] = e->kind.inline_box_start.margin_start;
            split = e->kind.inline_box_start.vertical_align.kind != STYLE_VERTICAL_ALIGN_BASELINE;
        } else if (e->kind.kind == ITEMS_ITEM_KIND_INLINE_BOX_END) {
            start = false;
            parts[0] = e->kind.inline_box_end.padding_end;
            parts[1] = e->kind.inline_box_end.border_end;
            parts[2] = e->kind.inline_box_end.margin_end;
            split = false;
        } else {
            continue;
        }
        for (int k = 0; k < 3; k++)
            if (!layout_unit_equal(parts[k], LAYOUT_UNIT_ZERO))
                split = true;
        if (start) {
            PUSH(&stack, edges.count);
        } else if (stack.count) {
            struct itemize_edge *opener = &edges.at[*POP(&stack)];
            split |= opener->split;
            opener->split = split;
        }
        double width = 0;
        for (int k = 0; k < 3; k++)
            width += layout_unit_to_f64(parts[k]);
        PUSH(&edges, ((struct itemize_edge){e->bytes.start, start, width, split}));
    }
    return edges;
}
