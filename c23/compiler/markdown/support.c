// Copies, equality and order of the types of markdown.h.
#include "markdown.h"

struct atom_form atom_form_clone(const struct atom_form *x) {
    struct atom_form copy = *x;
    switch (copy.kind) {
    case ATOM_FORM_PREFIX:
        copy.prefix = scalar_list_clone(copy.prefix);
        break;
    default:
        break;
    }
    return copy;
}
bool atom_form_equal(const struct atom_form *a, const struct atom_form *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ATOM_FORM_SCHEME:
        return slice_equal(a->scheme, b->scheme);
    case ATOM_FORM_PREFIX:
        return scalar_list_equal(a->prefix, b->prefix);
    default:
        return true;
    }
}
int atom_form_compare(const struct atom_form *a, const struct atom_form *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ATOM_FORM_SCHEME: {
        return slice_compare(a->scheme, b->scheme);
    }
    case ATOM_FORM_PREFIX: {
        return scalar_list_compare(a->prefix, b->prefix);
    }
    default:
        return 0;
    }
}
struct atoms_atom_kind atoms_atom_kind_clone(const struct atoms_atom_kind *x) {
    struct atoms_atom_kind copy = *x;
    copy.form = atom_form_clone(&copy.form);
    return copy;
}
bool atoms_atom_kind_equal(const struct atoms_atom_kind *a, const struct atoms_atom_kind *b) {
    return slice_equal(a->name, b->name) && atom_form_equal(&a->form, &b->form) && a->role == b->role;
}
int atoms_atom_kind_compare(const struct atoms_atom_kind *a, const struct atoms_atom_kind *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = atom_form_compare(&a->form, &b->form);
    return order ? order : (a->role > b->role) - (a->role < b->role);
}
struct atom_face atom_face_clone(const struct atom_face *x) {
    return *x;
}
bool atom_face_equal(const struct atom_face *a, const struct atom_face *b) {
    return slice_equal(a->label, b->label) && slice_equal(a->icon, b->icon) && slice_equal(a->title, b->title) && slice_equal(a->color, b->color) && slice_equal(a->background_color, b->background_color) && slice_equal(a->direction, b->direction) && slice_equal(a->aria_label, b->aria_label);
}
int atom_face_compare(const struct atom_face *a, const struct atom_face *b) {
    int order = slice_compare(a->label, b->label);
    if (!order) order = slice_compare(a->icon, b->icon);
    if (!order) order = slice_compare(a->title, b->title);
    if (!order) order = slice_compare(a->color, b->color);
    if (!order) order = slice_compare(a->background_color, b->background_color);
    if (!order) order = slice_compare(a->direction, b->direction);
    return order ? order : slice_compare(a->aria_label, b->aria_label);
}
struct atoms_atom_kind_list atoms_atom_kind_list_clone(struct atoms_atom_kind_list x) {
    struct atoms_atom_kind_list copy = COPY(x);
    EACH (item, copy) *item = atoms_atom_kind_clone(item);
    return copy;
}
bool atoms_atom_kind_list_equal(struct atoms_atom_kind_list a, struct atoms_atom_kind_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(atoms_atom_kind_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int atoms_atom_kind_list_compare(struct atoms_atom_kind_list a, struct atoms_atom_kind_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = atoms_atom_kind_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_atom_face_map slice_atom_face_map_clone(struct slice_atom_face_map x) {
    struct slice_atom_face_map copy = COPY(x);
    return copy;
}
bool slice_atom_face_map_equal(struct slice_atom_face_map a, struct slice_atom_face_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && atom_face_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_atom_face_map_compare(struct slice_atom_face_map a, struct slice_atom_face_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = atom_face_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct atoms atoms_clone(const struct atoms *x) {
    struct atoms copy = *x;
    copy.kinds = atoms_atom_kind_list_clone(copy.kinds);
    copy.faces = slice_atom_face_map_clone(copy.faces);
    return copy;
}
bool atoms_equal(const struct atoms *a, const struct atoms *b) {
    return atoms_atom_kind_list_equal(a->kinds, b->kinds) && slice_atom_face_map_equal(a->faces, b->faces);
}
int atoms_compare(const struct atoms *a, const struct atoms *b) {
    int order = atoms_atom_kind_list_compare(a->kinds, b->kinds);
    return order ? order : slice_atom_face_map_compare(a->faces, b->faces);
}
struct range range_clone(struct range x) {
    return x;
}
bool range_equal(struct range a, struct range b) {
    return a.start == b.start && a.end == b.end;
}
int range_compare(struct range a, struct range b) {
    int order = (a.start > b.start) - (a.start < b.start);
    return order ? order : (a.end > b.end) - (a.end < b.end);
}
struct atoms_atom atoms_atom_clone(const struct atoms_atom *x) {
    return *x;
}
bool atoms_atom_equal(const struct atoms_atom *a, const struct atoms_atom *b) {
    return range_equal(a->range, b->range) && a->kind == b->kind && slice_equal(a->source, b->source) && slice_equal(a->href, b->href) && slice_equal(a->label, b->label);
}
int atoms_atom_compare(const struct atoms_atom *a, const struct atoms_atom *b) {
    int order = range_compare(a->range, b->range);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = slice_compare(a->source, b->source);
    if (!order) order = slice_compare(a->href, b->href);
    return order ? order : slice_compare(a->label, b->label);
}
struct atoms_found atoms_found_clone(const struct atoms_found *x) {
    return *x;
}
bool atoms_found_equal(const struct atoms_found *a, const struct atoms_found *b) {
    return size_range_equal(a->range, b->range) && a->kind == b->kind && slice_equal(a->href, b->href) && slice_equal(a->default_, b->default_);
}
int atoms_found_compare(const struct atoms_found *a, const struct atoms_found *b) {
    int order = size_range_compare(a->range, b->range);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = slice_compare(a->href, b->href);
    return order ? order : slice_compare(a->default_, b->default_);
}
struct markdown_atoms_reader markdown_atoms_reader_clone(const struct markdown_atoms_reader *x) {
    struct markdown_atoms_reader copy = *x;
    copy.b = u8_list_clone(copy.b);
    return copy;
}
bool markdown_atoms_reader_equal(const struct markdown_atoms_reader *a, const struct markdown_atoms_reader *b) {
    return u8_list_equal(a->b, b->b) && a->at == b->at;
}
int markdown_atoms_reader_compare(const struct markdown_atoms_reader *a, const struct markdown_atoms_reader *b) {
    int order = u8_list_compare(a->b, b->b);
    return order ? order : (a->at > b->at) - (a->at < b->at);
}
struct block_kind block_kind_clone(const struct block_kind *x) {
    return *x;
}
bool block_kind_equal(const struct block_kind *a, const struct block_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case BLOCK_KIND_HEADING:
        return a->heading == b->heading;
    case BLOCK_KIND_TASK:
        return a->task == b->task;
    default:
        return true;
    }
}
int block_kind_compare(const struct block_kind *a, const struct block_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case BLOCK_KIND_HEADING: {
        return (a->heading > b->heading) - (a->heading < b->heading);
    }
    case BLOCK_KIND_TASK: {
        return (a->task > b->task) - (a->task < b->task);
    }
    default:
        return 0;
    }
}
struct marker_kind marker_kind_clone(const struct marker_kind *x) {
    return *x;
}
bool marker_kind_equal(const struct marker_kind *a, const struct marker_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MARKER_KIND_TASK_BOX:
        return a->task_box == b->task_box;
    case MARKER_KIND_FOOTNOTE_LABEL:
        return slice_equal(a->footnote_label, b->footnote_label);
    default:
        return true;
    }
}
int marker_kind_compare(const struct marker_kind *a, const struct marker_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MARKER_KIND_TASK_BOX: {
        return (a->task_box > b->task_box) - (a->task_box < b->task_box);
    }
    case MARKER_KIND_FOOTNOTE_LABEL: {
        return slice_compare(a->footnote_label, b->footnote_label);
    }
    default:
        return 0;
    }
}
struct size_range_marker_kind_pair_list size_range_marker_kind_pair_list_clone(struct size_range_marker_kind_pair_list x) {
    struct size_range_marker_kind_pair_list copy = COPY(x);
    return copy;
}
bool size_range_marker_kind_pair_list_equal(struct size_range_marker_kind_pair_list a, struct size_range_marker_kind_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_range_marker_kind_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_range_marker_kind_pair_list_compare(struct size_range_marker_kind_pair_list a, struct size_range_marker_kind_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_range_marker_kind_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct block_block block_block_clone(const struct block_block *x) {
    struct block_block copy = *x;
    copy.markers = size_range_marker_kind_pair_list_clone(copy.markers);
    copy.content = size_range_list_clone(copy.content);
    return copy;
}
bool block_block_equal(const struct block_block *a, const struct block_block *b) {
    return block_kind_equal(&a->kind, &b->kind) && size_range_equal(a->range, b->range) && size_range_equal(a->group, b->group) && a->depth == b->depth && a->quote == b->quote && slice_equal(a->lang, b->lang) && size_range_marker_kind_pair_list_equal(a->markers, b->markers) && size_range_list_equal(a->content, b->content) && a->cell == b->cell;
}
int block_block_compare(const struct block_block *a, const struct block_block *b) {
    int order = block_kind_compare(&a->kind, &b->kind);
    if (!order) order = size_range_compare(a->range, b->range);
    if (!order) order = size_range_compare(a->group, b->group);
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    if (!order) order = (a->quote > b->quote) - (a->quote < b->quote);
    if (!order) order = slice_compare(a->lang, b->lang);
    if (!order) order = size_range_marker_kind_pair_list_compare(a->markers, b->markers);
    if (!order) order = size_range_list_compare(a->content, b->content);
    return order ? order : (a->cell > b->cell) - (a->cell < b->cell);
}
struct list_marker list_marker_clone(const struct list_marker *x) {
    return *x;
}
bool list_marker_equal(const struct list_marker *a, const struct list_marker *b) {
    return a->columns == b->columns && size_range_equal(a->symbol, b->symbol) && size_range_bool_pair_option_equal(a->task, b->task) && u64_option_equal(a->number, b->number) && a->content == b->content;
}
int list_marker_compare(const struct list_marker *a, const struct list_marker *b) {
    int order = (a->columns > b->columns) - (a->columns < b->columns);
    if (!order) order = size_range_compare(a->symbol, b->symbol);
    if (!order) order = size_range_bool_pair_option_compare(a->task, b->task);
    if (!order) order = u64_option_compare(a->number, b->number);
    return order ? order : (a->content > b->content) - (a->content < b->content);
}
struct block_line block_line_clone(const struct block_line *x) {
    return *x;
}
bool block_line_equal(const struct block_line *a, const struct block_line *b) {
    return a->start == b->start && slice_equal(a->text, b->text);
}
int block_line_compare(const struct block_line *a, const struct block_line *b) {
    int order = (a->start > b->start) - (a->start < b->start);
    return order ? order : slice_compare(a->text, b->text);
}
struct block_move block_move_clone(struct block_move x) {
    return x;
}
bool block_move_equal(struct block_move a, struct block_move b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case BLOCK_MOVE_TO_GAP:
        return a.to_gap == b.to_gap;
    default:
        return true;
    }
}
int block_move_compare(struct block_move a, struct block_move b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case BLOCK_MOVE_TO_GAP: {
        return (a.to_gap > b.to_gap) - (a.to_gap < b.to_gap);
    }
    default:
        return 0;
    }
}
struct edit_command edit_command_clone(const struct edit_command *x) {
    return *x;
}
bool edit_command_equal(const struct edit_command *a, const struct edit_command *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case EDIT_COMMAND_LINK:
        return slice_equal(a->link, b->link);
    case EDIT_COMMAND_HEADING:
        return a->heading == b->heading;
    case EDIT_COMMAND_FIGURE:
        return slice_equal(a->figure, b->figure);
    default:
        return true;
    }
}
int edit_command_compare(const struct edit_command *a, const struct edit_command *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case EDIT_COMMAND_LINK: {
        return slice_compare(a->link, b->link);
    }
    case EDIT_COMMAND_HEADING: {
        return (a->heading > b->heading) - (a->heading < b->heading);
    }
    case EDIT_COMMAND_FIGURE: {
        return slice_compare(a->figure, b->figure);
    }
    default:
        return 0;
    }
}
struct range_slice_pair_list range_slice_pair_list_clone(struct range_slice_pair_list x) {
    struct range_slice_pair_list copy = COPY(x);
    return copy;
}
bool range_slice_pair_list_equal(struct range_slice_pair_list a, struct range_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(range_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int range_slice_pair_list_compare(struct range_slice_pair_list a, struct range_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = range_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct edit_edit edit_edit_clone(const struct edit_edit *x) {
    struct edit_edit copy = *x;
    copy.replacements = range_slice_pair_list_clone(copy.replacements);
    return copy;
}
bool edit_edit_equal(const struct edit_edit *a, const struct edit_edit *b) {
    return range_slice_pair_list_equal(a->replacements, b->replacements) && range_equal(a->selection, b->selection);
}
int edit_edit_compare(const struct edit_edit *a, const struct edit_edit *b) {
    int order = range_slice_pair_list_compare(a->replacements, b->replacements);
    return order ? order : range_compare(a->selection, b->selection);
}
struct draft draft_clone(const struct draft *x) {
    struct draft copy = *x;
    copy.reps = size_range_slice_pair_list_clone(copy.reps);
    return copy;
}
bool draft_equal(const struct draft *a, const struct draft *b) {
    return size_range_slice_pair_list_equal(a->reps, b->reps) && size_range_option_equal(a->selection, b->selection);
}
int draft_compare(const struct draft *a, const struct draft *b) {
    int order = size_range_slice_pair_list_compare(a->reps, b->reps);
    return order ? order : size_range_option_compare(a->selection, b->selection);
}
struct edit_lines edit_lines_clone(const struct edit_lines *x) {
    return *x;
}
bool edit_lines_equal(const struct edit_lines *a, const struct edit_lines *b) {
    return slice_equal(a->source, b->source);
}
int edit_lines_compare(const struct edit_lines *a, const struct edit_lines *b) {
    return slice_compare(a->source, b->source);
}
struct block_kind_option block_kind_option_clone(struct block_kind_option x) {
    return x;
}
bool block_kind_option_equal(struct block_kind_option a, struct block_kind_option b) {
    return a.some == b.some && (!a.some || block_kind_equal(&a.value, &b.value));
}
int block_kind_option_compare(struct block_kind_option a, struct block_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return block_kind_compare(&a.value, &b.value);
}
struct edit_prefix edit_prefix_clone(const struct edit_prefix *x) {
    return *x;
}
bool edit_prefix_equal(const struct edit_prefix *a, const struct edit_prefix *b) {
    return a->marker == b->marker && a->content == b->content && block_kind_option_equal(a->kind, b->kind) && a->number == b->number && a->quoted == b->quoted;
}
int edit_prefix_compare(const struct edit_prefix *a, const struct edit_prefix *b) {
    int order = (a->marker > b->marker) - (a->marker < b->marker);
    if (!order) order = (a->content > b->content) - (a->content < b->content);
    if (!order) order = block_kind_option_compare(a->kind, b->kind);
    if (!order) order = (a->number > b->number) - (a->number < b->number);
    return order ? order : (a->quoted > b->quoted) - (a->quoted < b->quoted);
}
struct edit_group edit_group_clone(const struct edit_group *x) {
    struct edit_group copy = *x;
    copy.sels = size_list_clone(copy.sels);
    copy.runs = size_range_list_clone(copy.runs);
    return copy;
}
bool edit_group_equal(const struct edit_group *a, const struct edit_group *b) {
    return size_list_equal(a->sels, b->sels) && size_range_list_equal(a->runs, b->runs) && size_range_equal(a->extent, b->extent);
}
int edit_group_compare(const struct edit_group *a, const struct edit_group *b) {
    int order = size_list_compare(a->sels, b->sels);
    if (!order) order = size_range_list_compare(a->runs, b->runs);
    return order ? order : size_range_compare(a->extent, b->extent);
}
struct inline_href inline_href_clone(const struct inline_href *x) {
    return *x;
}
bool inline_href_equal(const struct inline_href *a, const struct inline_href *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case INLINE_HREF_RANGE:
        return size_range_equal(a->range, b->range);
    case INLINE_HREF_OWNED:
        return slice_equal(a->owned, b->owned);
    default:
        return true;
    }
}
int inline_href_compare(const struct inline_href *a, const struct inline_href *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case INLINE_HREF_RANGE: {
        return size_range_compare(a->range, b->range);
    }
    case INLINE_HREF_OWNED: {
        return slice_compare(a->owned, b->owned);
    }
    default:
        return 0;
    }
}
struct inline_href_option inline_href_option_clone(struct inline_href_option x) {
    return x;
}
bool inline_href_option_equal(struct inline_href_option a, struct inline_href_option b) {
    return a.some == b.some && (!a.some || inline_href_equal(&a.value, &b.value));
}
int inline_href_option_compare(struct inline_href_option a, struct inline_href_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return inline_href_compare(&a.value, &b.value);
}
struct inline_mark inline_mark_clone(const struct inline_mark *x) {
    return *x;
}
bool inline_mark_equal(const struct inline_mark *a, const struct inline_mark *b) {
    return size_range_equal(a->range, b->range) && a->flags == b->flags && inline_href_option_equal(a->href, b->href);
}
int inline_mark_compare(const struct inline_mark *a, const struct inline_mark *b) {
    int order = size_range_compare(a->range, b->range);
    if (!order) order = (a->flags > b->flags) - (a->flags < b->flags);
    return order ? order : inline_href_option_compare(a->href, b->href);
}
struct construct construct_clone(const struct construct *x) {
    return *x;
}
bool construct_equal(const struct construct *a, const struct construct *b) {
    return a->kind == b->kind && size_range_equal(a->outer, b->outer) && size_range_equal(a->inner, b->inner) && slice_option_equal(a->href, b->href);
}
int construct_compare(const struct construct *a, const struct construct *b) {
    int order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = size_range_compare(a->outer, b->outer);
    if (!order) order = size_range_compare(a->inner, b->inner);
    return order ? order : slice_option_compare(a->href, b->href);
}
struct inline_mark_list inline_mark_list_clone(struct inline_mark_list x) {
    struct inline_mark_list copy = COPY(x);
    return copy;
}
bool inline_mark_list_equal(struct inline_mark_list a, struct inline_mark_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(inline_mark_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int inline_mark_list_compare(struct inline_mark_list a, struct inline_mark_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = inline_mark_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct construct_list construct_list_clone(struct construct_list x) {
    struct construct_list copy = COPY(x);
    return copy;
}
bool construct_list_equal(struct construct_list a, struct construct_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(construct_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int construct_list_compare(struct construct_list a, struct construct_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = construct_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct out out_clone(const struct out *x) {
    struct out copy = *x;
    copy.marks = inline_mark_list_clone(copy.marks);
    copy.hidden = size_range_size_range_pair_list_clone(copy.hidden);
    copy.footnotes = size_range_slice_pair_list_clone(copy.footnotes);
    copy.references = size_range_scalar_pair_list_clone(copy.references);
    copy.constructs = construct_list_clone(copy.constructs);
    return copy;
}
bool out_equal(const struct out *a, const struct out *b) {
    return inline_mark_list_equal(a->marks, b->marks) && size_range_size_range_pair_list_equal(a->hidden, b->hidden) && size_range_slice_pair_list_equal(a->footnotes, b->footnotes) && size_range_scalar_pair_list_equal(a->references, b->references) && construct_list_equal(a->constructs, b->constructs);
}
int out_compare(const struct out *a, const struct out *b) {
    int order = inline_mark_list_compare(a->marks, b->marks);
    if (!order) order = size_range_size_range_pair_list_compare(a->hidden, b->hidden);
    if (!order) order = size_range_slice_pair_list_compare(a->footnotes, b->footnotes);
    if (!order) order = size_range_scalar_pair_list_compare(a->references, b->references);
    return order ? order : construct_list_compare(a->constructs, b->constructs);
}
struct inline_delim_list inline_delim_list_clone(struct inline_delim_list x) {
    struct inline_delim_list copy = COPY(x);
    return copy;
}
bool inline_delim_list_equal(struct inline_delim_list a, struct inline_delim_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(inline_delim_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int inline_delim_list_compare(struct inline_delim_list a, struct inline_delim_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = inline_delim_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_dest_span_pair_list size_dest_span_pair_list_clone(struct size_dest_span_pair_list x) {
    struct size_dest_span_pair_list copy = COPY(x);
    return copy;
}
bool size_dest_span_pair_list_equal(struct size_dest_span_pair_list a, struct size_dest_span_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_dest_span_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_dest_span_pair_list_compare(struct size_dest_span_pair_list a, struct size_dest_span_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_dest_span_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct inline_scratch inline_scratch_clone(const struct inline_scratch *x) {
    struct inline_scratch copy = *x;
    copy.cs = size_scalar_pair_list_clone(copy.cs);
    copy.closes = size_list_clone(copy.closes);
    copy.bracket_stack = size_list_clone(copy.bracket_stack);
    copy.delims = inline_delim_list_clone(copy.delims);
    copy.code_next = size_list_clone(copy.code_next);
    copy.destinations = size_size_range_pair_list_clone(copy.destinations);
    copy.dest_opens = size_dest_span_pair_list_clone(copy.dest_opens);
    copy.cm_stack = size_bool_pair_list_clone(copy.cm_stack);
    copy.cm_links = u64_list_clone(copy.cm_links);
    return copy;
}
bool inline_scratch_equal(const struct inline_scratch *a, const struct inline_scratch *b) {
    return size_scalar_pair_list_equal(a->cs, b->cs) && size_list_equal(a->closes, b->closes) && size_list_equal(a->bracket_stack, b->bracket_stack) && inline_delim_list_equal(a->delims, b->delims) && size_list_equal(a->code_next, b->code_next) && size_size_range_pair_list_equal(a->destinations, b->destinations) && size_dest_span_pair_list_equal(a->dest_opens, b->dest_opens) && size_bool_pair_list_equal(a->cm_stack, b->cm_stack) && u64_list_equal(a->cm_links, b->cm_links);
}
int inline_scratch_compare(const struct inline_scratch *a, const struct inline_scratch *b) {
    int order = size_scalar_pair_list_compare(a->cs, b->cs);
    if (!order) order = size_list_compare(a->closes, b->closes);
    if (!order) order = size_list_compare(a->bracket_stack, b->bracket_stack);
    if (!order) order = inline_delim_list_compare(a->delims, b->delims);
    if (!order) order = size_list_compare(a->code_next, b->code_next);
    if (!order) order = size_size_range_pair_list_compare(a->destinations, b->destinations);
    if (!order) order = size_dest_span_pair_list_compare(a->dest_opens, b->dest_opens);
    if (!order) order = size_bool_pair_list_compare(a->cm_stack, b->cm_stack);
    return order ? order : u64_list_compare(a->cm_links, b->cm_links);
}
struct inline_delim inline_delim_clone(struct inline_delim x) {
    return x;
}
bool inline_delim_equal(struct inline_delim a, struct inline_delim b) {
    return a.ch == b.ch && a.start == b.start && a.len == b.len && a.total == b.total && a.open == b.open && a.close == b.close;
}
int inline_delim_compare(struct inline_delim a, struct inline_delim b) {
    int order = (a.ch > b.ch) - (a.ch < b.ch);
    if (!order) order = (a.start > b.start) - (a.start < b.start);
    if (!order) order = (a.len > b.len) - (a.len < b.len);
    if (!order) order = (a.total > b.total) - (a.total < b.total);
    if (!order) order = (a.open > b.open) - (a.open < b.open);
    return order ? order : (a.close > b.close) - (a.close < b.close);
}
struct autolink_end autolink_end_clone(const struct autolink_end *x) {
    return *x;
}
bool autolink_end_equal(const struct autolink_end *a, const struct autolink_end *b) {
    return a->close == b->close && size_option_equal(a->last_at, b->last_at);
}
int autolink_end_compare(const struct autolink_end *a, const struct autolink_end *b) {
    int order = (a->close > b->close) - (a->close < b->close);
    return order ? order : size_option_compare(a->last_at, b->last_at);
}
struct cm_brackets cm_brackets_clone(const struct cm_brackets *x) {
    struct cm_brackets copy = *x;
    copy.stack = size_bool_pair_list_clone(copy.stack);
    return copy;
}
bool cm_brackets_equal(const struct cm_brackets *a, const struct cm_brackets *b) {
    return size_bool_pair_list_equal(a->stack, b->stack) && a->link_floor == b->link_floor;
}
int cm_brackets_compare(const struct cm_brackets *a, const struct cm_brackets *b) {
    int order = size_bool_pair_list_compare(a->stack, b->stack);
    return order ? order : (a->link_floor > b->link_floor) - (a->link_floor < b->link_floor);
}
struct url_end url_end_clone(const struct url_end *x) {
    return *x;
}
bool url_end_equal(const struct url_end *a, const struct url_end *b) {
    return a->end == b->end && a->floor == b->floor && a->is_fn == b->is_fn && a->next_ws == b->next_ws && a->cm_link_floor == b->cm_link_floor && a->code_end == b->code_end && autolink_end_equal(&a->url_auto, &b->url_auto) && a->cm_links_ready == b->cm_links_ready;
}
int url_end_compare(const struct url_end *a, const struct url_end *b) {
    int order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = (a->floor > b->floor) - (a->floor < b->floor);
    if (!order) order = (a->is_fn > b->is_fn) - (a->is_fn < b->is_fn);
    if (!order) order = (a->next_ws > b->next_ws) - (a->next_ws < b->next_ws);
    if (!order) order = (a->cm_link_floor > b->cm_link_floor) - (a->cm_link_floor < b->cm_link_floor);
    if (!order) order = (a->code_end > b->code_end) - (a->code_end < b->code_end);
    if (!order) order = autolink_end_compare(&a->url_auto, &b->url_auto);
    return order ? order : (a->cm_links_ready > b->cm_links_ready) - (a->cm_links_ready < b->cm_links_ready);
}
struct dest_span dest_span_clone(const struct dest_span *x) {
    return *x;
}
bool dest_span_equal(const struct dest_span *a, const struct dest_span *b) {
    return a->first_nw == b->first_nw && a->last_nw == b->last_nw && a->first_ws == b->first_ws && a->ws_after_nw == b->ws_after_nw && a->nw_after_ws == b->nw_after_ws && a->nw_after_ws_after_nw == b->nw_after_ws_after_nw && a->first_nl == b->first_nl && a->nl_after_nw == b->nl_after_nw;
}
int dest_span_compare(const struct dest_span *a, const struct dest_span *b) {
    int order = (a->first_nw > b->first_nw) - (a->first_nw < b->first_nw);
    if (!order) order = (a->last_nw > b->last_nw) - (a->last_nw < b->last_nw);
    if (!order) order = (a->first_ws > b->first_ws) - (a->first_ws < b->first_ws);
    if (!order) order = (a->ws_after_nw > b->ws_after_nw) - (a->ws_after_nw < b->ws_after_nw);
    if (!order) order = (a->nw_after_ws > b->nw_after_ws) - (a->nw_after_ws < b->nw_after_ws);
    if (!order) order = (a->nw_after_ws_after_nw > b->nw_after_ws_after_nw) - (a->nw_after_ws_after_nw < b->nw_after_ws_after_nw);
    if (!order) order = (a->first_nl > b->first_nl) - (a->first_nl < b->first_nl);
    return order ? order : (a->nl_after_nw > b->nl_after_nw) - (a->nl_after_nw < b->nl_after_nw);
}
struct scanner scanner_clone(const struct scanner *x) {
    struct scanner copy = *x;
    copy.cs = size_scalar_pair_list_clone(copy.cs);
    return copy;
}
bool scanner_equal(const struct scanner *a, const struct scanner *b) {
    return slice_equal(a->source, b->source) && size_scalar_pair_list_equal(a->cs, b->cs) && a->end == b->end && (a->closes == b->closes || (a->closes && b->closes && size_list_equal((*a->closes), (*b->closes)))) && (a->delims == b->delims || (a->delims && b->delims && inline_delim_list_equal((*a->delims), (*b->delims)))) && (a->code_next == b->code_next || (a->code_next && b->code_next && size_list_equal((*a->code_next), (*b->code_next)))) && (a->destinations == b->destinations || (a->destinations && b->destinations && size_size_range_pair_list_equal((*a->destinations), (*b->destinations)))) && (a->dest_opens == b->dest_opens || (a->dest_opens && b->dest_opens && size_dest_span_pair_list_equal((*a->dest_opens), (*b->dest_opens)))) && a->destinations_ready == b->destinations_ready && (a->cm_stack == b->cm_stack || (a->cm_stack && b->cm_stack && size_bool_pair_list_equal((*a->cm_stack), (*b->cm_stack)))) && (a->cm_links == b->cm_links || (a->cm_links && b->cm_links && u64_list_equal((*a->cm_links), (*b->cm_links)))) && url_end_equal(&a->url, &b->url) && a->need_constructs == b->need_constructs && a->need_construct_href == b->need_construct_href && a->cell == b->cell && (a->out == b->out || (a->out && b->out && out_equal(a->out, b->out)));
}
int scanner_compare(const struct scanner *a, const struct scanner *b) {
    int order = slice_compare(a->source, b->source);
    if (!order) order = size_scalar_pair_list_compare(a->cs, b->cs);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = (!a->closes || !b->closes ? !!a->closes - !!b->closes : size_list_compare((*a->closes), (*b->closes)));
    if (!order) order = (!a->delims || !b->delims ? !!a->delims - !!b->delims : inline_delim_list_compare((*a->delims), (*b->delims)));
    if (!order) order = (!a->code_next || !b->code_next ? !!a->code_next - !!b->code_next : size_list_compare((*a->code_next), (*b->code_next)));
    if (!order) order = (!a->destinations || !b->destinations ? !!a->destinations - !!b->destinations : size_size_range_pair_list_compare((*a->destinations), (*b->destinations)));
    if (!order) order = (!a->dest_opens || !b->dest_opens ? !!a->dest_opens - !!b->dest_opens : size_dest_span_pair_list_compare((*a->dest_opens), (*b->dest_opens)));
    if (!order) order = (a->destinations_ready > b->destinations_ready) - (a->destinations_ready < b->destinations_ready);
    if (!order) order = (!a->cm_stack || !b->cm_stack ? !!a->cm_stack - !!b->cm_stack : size_bool_pair_list_compare((*a->cm_stack), (*b->cm_stack)));
    if (!order) order = (!a->cm_links || !b->cm_links ? !!a->cm_links - !!b->cm_links : u64_list_compare((*a->cm_links), (*b->cm_links)));
    if (!order) order = url_end_compare(&a->url, &b->url);
    if (!order) order = (a->need_constructs > b->need_constructs) - (a->need_constructs < b->need_constructs);
    if (!order) order = (a->need_construct_href > b->need_construct_href) - (a->need_construct_href < b->need_construct_href);
    if (!order) order = (a->cell > b->cell) - (a->cell < b->cell);
    return order ? order : (!a->out || !b->out ? !!a->out - !!b->out : out_compare(a->out, b->out));
}
struct offsets offsets_clone(const struct offsets *x) {
    struct offsets copy = *x;
    copy.table = u32_list_option_clone(copy.table);
    return copy;
}
bool offsets_equal(const struct offsets *a, const struct offsets *b) {
    return u32_list_option_equal(a->table, b->table) && a->bytes == b->bytes;
}
int offsets_compare(const struct offsets *a, const struct offsets *b) {
    int order = u32_list_option_compare(a->table, b->table);
    return order ? order : (a->bytes > b->bytes) - (a->bytes < b->bytes);
}
struct range_option range_option_clone(struct range_option x) {
    return x;
}
bool range_option_equal(struct range_option a, struct range_option b) {
    return a.some == b.some && (!a.some || range_equal(a.value, b.value));
}
int range_option_compare(struct range_option a, struct range_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return range_compare(a.value, b.value);
}
struct markdown_pieces_piece markdown_pieces_piece_clone(const struct markdown_pieces_piece *x) {
    struct markdown_pieces_piece copy = *x;
    copy.atom = copy.atom ? BOX(*copy.atom) : nullptr;
    return copy;
}
bool markdown_pieces_piece_equal(const struct markdown_pieces_piece *a, const struct markdown_pieces_piece *b) {
    return slice_equal(a->text, b->text) && a->scale == b->scale && a->weight == b->weight && a->italic == b->italic && a->mono == b->mono && a->strike == b->strike && slice_equal(a->href, b->href) && a->role == b->role && range_option_equal(a->source, b->source) && a->indent == b->indent && a->hang == b->hang && (a->atom == b->atom || (a->atom && b->atom && atom_piece_equal(a->atom, b->atom)));
}
int markdown_pieces_piece_compare(const struct markdown_pieces_piece *a, const struct markdown_pieces_piece *b) {
    int order = slice_compare(a->text, b->text);
    if (!order) order = (a->scale > b->scale) - (a->scale < b->scale);
    if (!order) order = (a->weight > b->weight) - (a->weight < b->weight);
    if (!order) order = (a->italic > b->italic) - (a->italic < b->italic);
    if (!order) order = (a->mono > b->mono) - (a->mono < b->mono);
    if (!order) order = (a->strike > b->strike) - (a->strike < b->strike);
    if (!order) order = slice_compare(a->href, b->href);
    if (!order) order = (a->role > b->role) - (a->role < b->role);
    if (!order) order = range_option_compare(a->source, b->source);
    if (!order) order = (a->indent > b->indent) - (a->indent < b->indent);
    if (!order) order = (a->hang > b->hang) - (a->hang < b->hang);
    return order ? order : (!a->atom || !b->atom ? !!a->atom - !!b->atom : atom_piece_compare(a->atom, b->atom));
}
struct atom_piece atom_piece_clone(const struct atom_piece *x) {
    return *x;
}
bool atom_piece_equal(const struct atom_piece *a, const struct atom_piece *b) {
    return slice_equal(a->kind, b->kind) && a->role == b->role && slice_equal(a->icon, b->icon) && slice_equal(a->title, b->title) && slice_equal(a->href, b->href) && slice_equal(a->source, b->source) && slice_equal(a->color, b->color) && slice_equal(a->background_color, b->background_color) && slice_equal(a->direction, b->direction) && slice_equal(a->aria_label, b->aria_label);
}
int atom_piece_compare(const struct atom_piece *a, const struct atom_piece *b) {
    int order = slice_compare(a->kind, b->kind);
    if (!order) order = (a->role > b->role) - (a->role < b->role);
    if (!order) order = slice_compare(a->icon, b->icon);
    if (!order) order = slice_compare(a->title, b->title);
    if (!order) order = slice_compare(a->href, b->href);
    if (!order) order = slice_compare(a->source, b->source);
    if (!order) order = slice_compare(a->color, b->color);
    if (!order) order = slice_compare(a->background_color, b->background_color);
    if (!order) order = slice_compare(a->direction, b->direction);
    return order ? order : slice_compare(a->aria_label, b->aria_label);
}
struct embed embed_clone(const struct embed *x) {
    return *x;
}
bool embed_equal(const struct embed *a, const struct embed *b) {
    return a->provider == b->provider && slice_equal(a->id, b->id) && slice_equal(a->url, b->url) && slice_equal(a->frame, b->frame) && slice_equal(a->poster, b->poster);
}
int embed_compare(const struct embed *a, const struct embed *b) {
    int order = (a->provider > b->provider) - (a->provider < b->provider);
    if (!order) order = slice_compare(a->id, b->id);
    if (!order) order = slice_compare(a->url, b->url);
    if (!order) order = slice_compare(a->frame, b->frame);
    return order ? order : slice_compare(a->poster, b->poster);
}
struct selection_selection selection_selection_clone(const struct selection_selection *x) {
    return *x;
}
bool selection_selection_equal(const struct selection_selection *a, const struct selection_selection *b) {
    return slice_equal(a->formats, b->formats) && a->mixed == b->mixed && slice_equal(a->link, b->link) && slice_equal(a->unavailable, b->unavailable);
}
int selection_selection_compare(const struct selection_selection *a, const struct selection_selection *b) {
    int order = slice_compare(a->formats, b->formats);
    if (!order) order = (a->mixed > b->mixed) - (a->mixed < b->mixed);
    if (!order) order = slice_compare(a->link, b->link);
    return order ? order : slice_compare(a->unavailable, b->unavailable);
}
struct paragraph_kind paragraph_kind_clone(const struct paragraph_kind *x) {
    return *x;
}
bool paragraph_kind_equal(const struct paragraph_kind *a, const struct paragraph_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PARAGRAPH_KIND_HEADING:
        return a->heading == b->heading;
    case PARAGRAPH_KIND_TASK:
        return a->task == b->task;
    case PARAGRAPH_KIND_CODE:
        return slice_equal(a->code, b->code);
    default:
        return true;
    }
}
int paragraph_kind_compare(const struct paragraph_kind *a, const struct paragraph_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PARAGRAPH_KIND_HEADING: {
        return (a->heading > b->heading) - (a->heading < b->heading);
    }
    case PARAGRAPH_KIND_TASK: {
        return (a->task > b->task) - (a->task < b->task);
    }
    case PARAGRAPH_KIND_CODE: {
        return slice_compare(a->code, b->code);
    }
    default:
        return 0;
    }
}
struct style_paragraph style_paragraph_clone(const struct style_paragraph *x) {
    return *x;
}
bool style_paragraph_equal(const struct style_paragraph *a, const struct style_paragraph *b) {
    return range_equal(a->range, b->range) && a->content == b->content && paragraph_kind_equal(&a->kind, &b->kind) && a->depth == b->depth && a->quote == b->quote;
}
int style_paragraph_compare(const struct style_paragraph *a, const struct style_paragraph *b) {
    int order = range_compare(a->range, b->range);
    if (!order) order = (a->content > b->content) - (a->content < b->content);
    if (!order) order = paragraph_kind_compare(&a->kind, &b->kind);
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    return order ? order : (a->quote > b->quote) - (a->quote < b->quote);
}
struct style_span style_span_clone(const struct style_span *x) {
    return *x;
}
bool style_span_equal(const struct style_span *a, const struct style_span *b) {
    return range_equal(a->range, b->range) && a->style == b->style && slice_equal(a->href, b->href);
}
int style_span_compare(const struct style_span *a, const struct style_span *b) {
    int order = range_compare(a->range, b->range);
    if (!order) order = (a->style > b->style) - (a->style < b->style);
    return order ? order : slice_compare(a->href, b->href);
}
struct replacement replacement_clone(const struct replacement *x) {
    return *x;
}
bool replacement_equal(const struct replacement *a, const struct replacement *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case REPLACEMENT_TASK_BOX:
        return a->task_box == b->task_box;
    case REPLACEMENT_FOOTNOTE:
        return slice_equal(a->footnote, b->footnote);
    default:
        return true;
    }
}
int replacement_compare(const struct replacement *a, const struct replacement *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case REPLACEMENT_TASK_BOX: {
        return (a->task_box > b->task_box) - (a->task_box < b->task_box);
    }
    case REPLACEMENT_FOOTNOTE: {
        return slice_compare(a->footnote, b->footnote);
    }
    default:
        return 0;
    }
}
struct style_replaced style_replaced_clone(const struct style_replaced *x) {
    return *x;
}
bool style_replaced_equal(const struct style_replaced *a, const struct style_replaced *b) {
    return range_equal(a->range, b->range) && replacement_equal(&a->with, &b->with);
}
int style_replaced_compare(const struct style_replaced *a, const struct style_replaced *b) {
    int order = range_compare(a->range, b->range);
    return order ? order : replacement_compare(&a->with, &b->with);
}
struct style_paragraph_list style_paragraph_list_clone(struct style_paragraph_list x) {
    struct style_paragraph_list copy = COPY(x);
    return copy;
}
bool style_paragraph_list_equal(struct style_paragraph_list a, struct style_paragraph_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(style_paragraph_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int style_paragraph_list_compare(struct style_paragraph_list a, struct style_paragraph_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = style_paragraph_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_span_list style_span_list_clone(struct style_span_list x) {
    struct style_span_list copy = COPY(x);
    return copy;
}
bool style_span_list_equal(struct style_span_list a, struct style_span_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(style_span_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int style_span_list_compare(struct style_span_list a, struct style_span_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = style_span_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct range_list range_list_clone(struct range_list x) {
    struct range_list copy = COPY(x);
    return copy;
}
bool range_list_equal(struct range_list a, struct range_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(range_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int range_list_compare(struct range_list a, struct range_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = range_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_replaced_list style_replaced_list_clone(struct style_replaced_list x) {
    struct style_replaced_list copy = COPY(x);
    return copy;
}
bool style_replaced_list_equal(struct style_replaced_list a, struct style_replaced_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(style_replaced_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int style_replaced_list_compare(struct style_replaced_list a, struct style_replaced_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = style_replaced_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct footnote_list footnote_list_clone(struct footnote_list x) {
    struct footnote_list copy = COPY(x);
    EACH (item, copy) *item = footnote_clone(item);
    return copy;
}
bool footnote_list_equal(struct footnote_list a, struct footnote_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(footnote_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int footnote_list_compare(struct footnote_list a, struct footnote_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = footnote_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct link_syntax_list link_syntax_list_clone(struct link_syntax_list x) {
    struct link_syntax_list copy = COPY(x);
    return copy;
}
bool link_syntax_list_equal(struct link_syntax_list a, struct link_syntax_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(link_syntax_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int link_syntax_list_compare(struct link_syntax_list a, struct link_syntax_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = link_syntax_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct range_range_pair_list range_range_pair_list_clone(struct range_range_pair_list x) {
    struct range_range_pair_list copy = COPY(x);
    return copy;
}
bool range_range_pair_list_equal(struct range_range_pair_list a, struct range_range_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(range_range_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int range_range_pair_list_compare(struct range_range_pair_list a, struct range_range_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = range_range_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct atoms_atom_list atoms_atom_list_clone(struct atoms_atom_list x) {
    struct atoms_atom_list copy = COPY(x);
    return copy;
}
bool atoms_atom_list_equal(struct atoms_atom_list a, struct atoms_atom_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(atoms_atom_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int atoms_atom_list_compare(struct atoms_atom_list a, struct atoms_atom_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = atoms_atom_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct styled styled_clone(const struct styled *x) {
    struct styled copy = *x;
    copy.paragraphs = style_paragraph_list_clone(copy.paragraphs);
    copy.spans = style_span_list_clone(copy.spans);
    copy.hidden = range_list_clone(copy.hidden);
    copy.replaced = style_replaced_list_clone(copy.replaced);
    copy.footnotes = footnote_list_clone(copy.footnotes);
    copy.links = link_syntax_list_clone(copy.links);
    copy.delimiters = range_range_pair_list_clone(copy.delimiters);
    copy.atoms = atoms_atom_list_clone(copy.atoms);
    return copy;
}
bool styled_equal(const struct styled *a, const struct styled *b) {
    return style_paragraph_list_equal(a->paragraphs, b->paragraphs) && style_span_list_equal(a->spans, b->spans) && range_list_equal(a->hidden, b->hidden) && style_replaced_list_equal(a->replaced, b->replaced) && footnote_list_equal(a->footnotes, b->footnotes) && link_syntax_list_equal(a->links, b->links) && range_range_pair_list_equal(a->delimiters, b->delimiters) && atoms_atom_list_equal(a->atoms, b->atoms);
}
int styled_compare(const struct styled *a, const struct styled *b) {
    int order = style_paragraph_list_compare(a->paragraphs, b->paragraphs);
    if (!order) order = style_span_list_compare(a->spans, b->spans);
    if (!order) order = range_list_compare(a->hidden, b->hidden);
    if (!order) order = style_replaced_list_compare(a->replaced, b->replaced);
    if (!order) order = footnote_list_compare(a->footnotes, b->footnotes);
    if (!order) order = link_syntax_list_compare(a->links, b->links);
    if (!order) order = range_range_pair_list_compare(a->delimiters, b->delimiters);
    return order ? order : atoms_atom_list_compare(a->atoms, b->atoms);
}
struct link_syntax link_syntax_clone(const struct link_syntax *x) {
    return *x;
}
bool link_syntax_equal(const struct link_syntax *a, const struct link_syntax *b) {
    return range_equal(a->open, b->open) && range_equal(a->close, b->close);
}
int link_syntax_compare(const struct link_syntax *a, const struct link_syntax *b) {
    int order = range_compare(a->open, b->open);
    return order ? order : range_compare(a->close, b->close);
}
struct footnote footnote_clone(const struct footnote *x) {
    struct footnote copy = *x;
    copy.references = range_list_clone(copy.references);
    return copy;
}
bool footnote_equal(const struct footnote *a, const struct footnote *b) {
    return slice_equal(a->label, b->label) && a->ordinal == b->ordinal && range_list_equal(a->references, b->references) && range_option_equal(a->definition, b->definition);
}
int footnote_compare(const struct footnote *a, const struct footnote *b) {
    int order = slice_compare(a->label, b->label);
    if (!order) order = (a->ordinal > b->ordinal) - (a->ordinal < b->ordinal);
    if (!order) order = range_list_compare(a->references, b->references);
    return order ? order : range_option_compare(a->definition, b->definition);
}
struct block_block_list block_block_list_clone(struct block_block_list x) {
    struct block_block_list copy = COPY(x);
    EACH (item, copy) *item = block_block_clone(item);
    return copy;
}
bool block_block_list_equal(struct block_block_list a, struct block_block_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(block_block_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int block_block_list_compare(struct block_block_list a, struct block_block_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = block_block_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_range_replacement_pair_list size_range_replacement_pair_list_clone(struct size_range_replacement_pair_list x) {
    struct size_range_replacement_pair_list copy = COPY(x);
    return copy;
}
bool size_range_replacement_pair_list_equal(struct size_range_replacement_pair_list a, struct size_range_replacement_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_range_replacement_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_range_replacement_pair_list_compare(struct size_range_replacement_pair_list a, struct size_range_replacement_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_range_replacement_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct atoms_found_list atoms_found_list_clone(struct atoms_found_list x) {
    struct atoms_found_list copy = COPY(x);
    return copy;
}
bool atoms_found_list_equal(struct atoms_found_list a, struct atoms_found_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(atoms_found_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int atoms_found_list_compare(struct atoms_found_list a, struct atoms_found_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = atoms_found_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_analysis style_analysis_clone(const struct style_analysis *x) {
    struct style_analysis copy = *x;
    copy.blocks = block_block_list_clone(copy.blocks);
    copy.spans = size_range_u8_slice_triple_list_clone(copy.spans);
    copy.hidden = size_range_list_clone(copy.hidden);
    copy.replaced = size_range_replacement_pair_list_clone(copy.replaced);
    copy.constructs = construct_list_clone(copy.constructs);
    copy.footnotes = slice_size_range_list_size_range_option_triple_list_clone(copy.footnotes);
    copy.atoms = atoms_found_list_clone(copy.atoms);
    copy.references = size_range_scalar_pair_list_clone(copy.references);
    return copy;
}
bool style_analysis_equal(const struct style_analysis *a, const struct style_analysis *b) {
    return block_block_list_equal(a->blocks, b->blocks) && size_range_u8_slice_triple_list_equal(a->spans, b->spans) && size_range_list_equal(a->hidden, b->hidden) && size_range_replacement_pair_list_equal(a->replaced, b->replaced) && construct_list_equal(a->constructs, b->constructs) && slice_size_range_list_size_range_option_triple_list_equal(a->footnotes, b->footnotes) && atoms_found_list_equal(a->atoms, b->atoms) && size_range_scalar_pair_list_equal(a->references, b->references);
}
int style_analysis_compare(const struct style_analysis *a, const struct style_analysis *b) {
    int order = block_block_list_compare(a->blocks, b->blocks);
    if (!order) order = size_range_u8_slice_triple_list_compare(a->spans, b->spans);
    if (!order) order = size_range_list_compare(a->hidden, b->hidden);
    if (!order) order = size_range_replacement_pair_list_compare(a->replaced, b->replaced);
    if (!order) order = construct_list_compare(a->constructs, b->constructs);
    if (!order) order = slice_size_range_list_size_range_option_triple_list_compare(a->footnotes, b->footnotes);
    if (!order) order = atoms_found_list_compare(a->atoms, b->atoms);
    return order ? order : size_range_scalar_pair_list_compare(a->references, b->references);
}
struct flatten_scratch flatten_scratch_clone(const struct flatten_scratch *x) {
    struct flatten_scratch copy = *x;
    copy.events = size_i8_size_triple_list_clone(copy.events);
    copy.links = size_list_clone(copy.links);
    return copy;
}
bool flatten_scratch_equal(const struct flatten_scratch *a, const struct flatten_scratch *b) {
    return size_i8_size_triple_list_equal(a->events, b->events) && size_list_equal(a->links, b->links);
}
int flatten_scratch_compare(const struct flatten_scratch *a, const struct flatten_scratch *b) {
    int order = size_i8_size_triple_list_compare(a->events, b->events);
    return order ? order : size_list_compare(a->links, b->links);
}
struct atom_source_atoms_shared_pair atom_source_atoms_shared_pair_clone(const struct atom_source_atoms_shared_pair *x) {
    struct atom_source_atoms_shared_pair copy = *x;
    copy.second = SHARE(copy.second);
    return copy;
}
bool atom_source_atoms_shared_pair_equal(const struct atom_source_atoms_shared_pair *a, const struct atom_source_atoms_shared_pair *b) {
    return atom_source_equal(&a->first, &b->first) && (a->second == b->second || (a->second && b->second && atoms_equal(a->second, b->second)));
}
int atom_source_atoms_shared_pair_compare(const struct atom_source_atoms_shared_pair *a, const struct atom_source_atoms_shared_pair *b) {
    int order = atom_source_compare(&a->first, &b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : atoms_compare(a->second, b->second));
}
struct atom_source_atoms_shared_pair_option atom_source_atoms_shared_pair_option_clone(struct atom_source_atoms_shared_pair_option x) {
    struct atom_source_atoms_shared_pair_option copy = x;
    if (copy.some) copy.value = atom_source_atoms_shared_pair_clone(&copy.value);
    return copy;
}
bool atom_source_atoms_shared_pair_option_equal(struct atom_source_atoms_shared_pair_option a, struct atom_source_atoms_shared_pair_option b) {
    return a.some == b.some && (!a.some || atom_source_atoms_shared_pair_equal(&a.value, &b.value));
}
int atom_source_atoms_shared_pair_option_compare(struct atom_source_atoms_shared_pair_option a, struct atom_source_atoms_shared_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return atom_source_atoms_shared_pair_compare(&a.value, &b.value);
}
struct list_marker_option list_marker_option_clone(struct list_marker_option x) {
    return x;
}
bool list_marker_option_equal(struct list_marker_option a, struct list_marker_option b) {
    return a.some == b.some && (!a.some || list_marker_equal(&a.value, &b.value));
}
int list_marker_option_compare(struct list_marker_option a, struct list_marker_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return list_marker_compare(&a.value, &b.value);
}
struct size_range_marker_kind_pair size_range_marker_kind_pair_clone(const struct size_range_marker_kind_pair *x) {
    return *x;
}
bool size_range_marker_kind_pair_equal(const struct size_range_marker_kind_pair *a, const struct size_range_marker_kind_pair *b) {
    return size_range_equal(a->first, b->first) && marker_kind_equal(&a->second, &b->second);
}
int size_range_marker_kind_pair_compare(const struct size_range_marker_kind_pair *a, const struct size_range_marker_kind_pair *b) {
    int order = size_range_compare(a->first, b->first);
    return order ? order : marker_kind_compare(&a->second, &b->second);
}
struct block_line_list block_line_list_clone(struct block_line_list x) {
    struct block_line_list copy = COPY(x);
    return copy;
}
bool block_line_list_equal(struct block_line_list a, struct block_line_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(block_line_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int block_line_list_compare(struct block_line_list a, struct block_line_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = block_line_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_range_replacement_pair size_range_replacement_pair_clone(const struct size_range_replacement_pair *x) {
    return *x;
}
bool size_range_replacement_pair_equal(const struct size_range_replacement_pair *a, const struct size_range_replacement_pair *b) {
    return size_range_equal(a->first, b->first) && replacement_equal(&a->second, &b->second);
}
int size_range_replacement_pair_compare(const struct size_range_replacement_pair *a, const struct size_range_replacement_pair *b) {
    int order = size_range_compare(a->first, b->first);
    return order ? order : replacement_compare(&a->second, &b->second);
}
struct construct_ref_list construct_ref_list_clone(struct construct_ref_list x) {
    struct construct_ref_list copy = COPY(x);
    return copy;
}
bool construct_ref_list_equal(struct construct_ref_list a, struct construct_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && construct_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int construct_ref_list_compare(struct construct_ref_list a, struct construct_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : construct_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct range_slice_pair range_slice_pair_clone(struct range_slice_pair x) {
    return x;
}
bool range_slice_pair_equal(struct range_slice_pair a, struct range_slice_pair b) {
    return range_equal(a.first, b.first) && slice_equal(a.second, b.second);
}
int range_slice_pair_compare(struct range_slice_pair a, struct range_slice_pair b) {
    int order = range_compare(a.first, b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct range_slice_pair_list_range_list_pair range_slice_pair_list_range_list_pair_clone(const struct range_slice_pair_list_range_list_pair *x) {
    struct range_slice_pair_list_range_list_pair copy = *x;
    copy.first = range_slice_pair_list_clone(copy.first);
    copy.second = range_list_clone(copy.second);
    return copy;
}
bool range_slice_pair_list_range_list_pair_equal(const struct range_slice_pair_list_range_list_pair *a, const struct range_slice_pair_list_range_list_pair *b) {
    return range_slice_pair_list_equal(a->first, b->first) && range_list_equal(a->second, b->second);
}
int range_slice_pair_list_range_list_pair_compare(const struct range_slice_pair_list_range_list_pair *a, const struct range_slice_pair_list_range_list_pair *b) {
    int order = range_slice_pair_list_compare(a->first, b->first);
    return order ? order : range_list_compare(a->second, b->second);
}
struct range_slice_pair_list_range_list_pair_option range_slice_pair_list_range_list_pair_option_clone(struct range_slice_pair_list_range_list_pair_option x) {
    struct range_slice_pair_list_range_list_pair_option copy = x;
    if (copy.some) copy.value = range_slice_pair_list_range_list_pair_clone(&copy.value);
    return copy;
}
bool range_slice_pair_list_range_list_pair_option_equal(struct range_slice_pair_list_range_list_pair_option a, struct range_slice_pair_list_range_list_pair_option b) {
    return a.some == b.some && (!a.some || range_slice_pair_list_range_list_pair_equal(&a.value, &b.value));
}
int range_slice_pair_list_range_list_pair_option_compare(struct range_slice_pair_list_range_list_pair_option a, struct range_slice_pair_list_range_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return range_slice_pair_list_range_list_pair_compare(&a.value, &b.value);
}
struct size_dest_span_pair size_dest_span_pair_clone(const struct size_dest_span_pair *x) {
    return *x;
}
bool size_dest_span_pair_equal(const struct size_dest_span_pair *a, const struct size_dest_span_pair *b) {
    return a->first == b->first && dest_span_equal(&a->second, &b->second);
}
int size_dest_span_pair_compare(const struct size_dest_span_pair *a, const struct size_dest_span_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : dest_span_compare(&a->second, &b->second);
}
struct markdown_pieces_piece_list markdown_pieces_piece_list_clone(struct markdown_pieces_piece_list x) {
    struct markdown_pieces_piece_list copy = COPY(x);
    EACH (item, copy) *item = markdown_pieces_piece_clone(item);
    return copy;
}
bool markdown_pieces_piece_list_equal(struct markdown_pieces_piece_list a, struct markdown_pieces_piece_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(markdown_pieces_piece_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int markdown_pieces_piece_list_compare(struct markdown_pieces_piece_list a, struct markdown_pieces_piece_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = markdown_pieces_piece_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct embed_option embed_option_clone(struct embed_option x) {
    return x;
}
bool embed_option_equal(struct embed_option a, struct embed_option b) {
    return a.some == b.some && (!a.some || embed_equal(&a.value, &b.value));
}
int embed_option_compare(struct embed_option a, struct embed_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return embed_compare(&a.value, &b.value);
}
struct u8_slice_block_block_ref_triple_list u8_slice_block_block_ref_triple_list_clone(struct u8_slice_block_block_ref_triple_list x) {
    struct u8_slice_block_block_ref_triple_list copy = COPY(x);
    return copy;
}
bool u8_slice_block_block_ref_triple_list_equal(struct u8_slice_block_block_ref_triple_list a, struct u8_slice_block_block_ref_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u8_slice_block_block_ref_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u8_slice_block_block_ref_triple_list_compare(struct u8_slice_block_block_ref_triple_list a, struct u8_slice_block_block_ref_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u8_slice_block_block_ref_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_slice_block_block_ref_triple u8_slice_block_block_ref_triple_clone(struct u8_slice_block_block_ref_triple x) {
    return x;
}
bool u8_slice_block_block_ref_triple_equal(struct u8_slice_block_block_ref_triple a, struct u8_slice_block_block_ref_triple b) {
    return a.first == b.first && slice_equal(a.second, b.second) && (a.third == b.third || (a.third && b.third && block_block_equal(a.third, b.third)));
}
int u8_slice_block_block_ref_triple_compare(struct u8_slice_block_block_ref_triple a, struct u8_slice_block_block_ref_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = slice_compare(a.second, b.second);
    return order ? order : (!a.third || !b.third ? !!a.third - !!b.third : block_block_compare(a.third, b.third));
}
struct range_range_pair range_range_pair_clone(struct range_range_pair x) {
    return x;
}
bool range_range_pair_equal(struct range_range_pair a, struct range_range_pair b) {
    return range_equal(a.first, b.first) && range_equal(a.second, b.second);
}
int range_range_pair_compare(struct range_range_pair a, struct range_range_pair b) {
    int order = range_compare(a.first, b.first);
    return order ? order : range_compare(a.second, b.second);
}
struct edit_command_option edit_command_option_clone(struct edit_command_option x) {
    return x;
}
bool edit_command_option_equal(struct edit_command_option a, struct edit_command_option b) {
    return a.some == b.some && (!a.some || edit_command_equal(&a.value, &b.value));
}
int edit_command_option_compare(struct edit_command_option a, struct edit_command_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return edit_command_compare(&a.value, &b.value);
}
struct slice_range_list_pair slice_range_list_pair_clone(const struct slice_range_list_pair *x) {
    struct slice_range_list_pair copy = *x;
    copy.second = range_list_clone(copy.second);
    return copy;
}
bool slice_range_list_pair_equal(const struct slice_range_list_pair *a, const struct slice_range_list_pair *b) {
    return slice_equal(a->first, b->first) && range_list_equal(a->second, b->second);
}
int slice_range_list_pair_compare(const struct slice_range_list_pair *a, const struct slice_range_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : range_list_compare(a->second, b->second);
}
struct edit_edit_option edit_edit_option_clone(struct edit_edit_option x) {
    struct edit_edit_option copy = x;
    if (copy.some) copy.value = edit_edit_clone(&copy.value);
    return copy;
}
bool edit_edit_option_equal(struct edit_edit_option a, struct edit_edit_option b) {
    return a.some == b.some && (!a.some || edit_edit_equal(&a.value, &b.value));
}
int edit_edit_option_compare(struct edit_edit_option a, struct edit_edit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return edit_edit_compare(&a.value, &b.value);
}
struct atom_piece_box_list atom_piece_box_list_clone(struct atom_piece_box_list x) {
    struct atom_piece_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(*(*item)) : nullptr;
    return copy;
}
bool atom_piece_box_list_equal(struct atom_piece_box_list a, struct atom_piece_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && atom_piece_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int atom_piece_box_list_compare(struct atom_piece_box_list a, struct atom_piece_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : atom_piece_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
