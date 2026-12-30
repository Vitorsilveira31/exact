// Markdown for reading and editing, over the source string itself.
#ifndef COMPILER_MARKDOWN_H
#define COMPILER_MARKDOWN_H
#include "../core/core.h"

enum atom_form_kind : uint8_t {
    ATOM_FORM_SCHEME,
    ATOM_FORM_RELATIVE,
    ATOM_FORM_PREFIX,
};
// How an atom kind is written in the source (LLP 1045.000 D1's forms).
struct atom_form {
    enum atom_form_kind kind;
    union {
        // `[text](dest)` or `![text](dest)` whose destination begins with this scheme,
        // `:` included, compared ASCII case-insensitively. Lowercase.
        struct slice scheme;
        // One of these characters at the start of a word, then a bare run or a quoted
        // string, followed by whitespace, when a face names it.
        struct scalar_list prefix;
    };
};

// What assistive technology calls an atom (LLP 1045.000 D8).
enum atom_role : uint8_t {
    // A button: the default.
    ATOM_ROLE_BUTTON,
    // A link.
    ATOM_ROLE_LINK,
    // Read the label as part of the surrounding text.
    ATOM_ROLE_NONE,
};

// One declared `atom` kind.
struct atoms_atom_kind {
    // The declaration's name, the `AtomEvent`'s `kind`.
    struct slice name;
    // Its source form.
    struct atom_form form;
    // Its role.
    enum atom_role role;
};

// What the app draws for an atom (LLP 1045.000 D2). Empty fields take the defaults: the default
// label, no icon, no tooltip, the kind's paint, the line's direction, the label as the accessible
// name.
struct atom_face {
    // The text drawn in the pill, and read by assistive technology unless
    // `AtomFace::aria_label` says otherwise.
    struct slice label;
    // An image source for the icon before the label.
    struct slice icon;
    // The tooltip and accessible description.
    struct slice title;
    // The label's colour over the kind's `color`, as text the host reads as a colour.
    struct slice color;
    // The pill's fill over the kind's `background-color`, as text the host reads as a colour.
    struct slice background_color;
    // The pill's own direction, `ltr` or `rtl`, which lays out its icon and label (D4); empty
    // to follow its line's.
    struct slice direction;
    // The accessible name in place of the label (D8, the app's `ariaLabel`); empty for the
    // label.
    struct slice aria_label;
};

struct atoms_atom_kind_list {
    struct atoms_atom_kind *at;
    uint32_t count, room;
};

struct slice_atom_face_map {
    struct slice_atom_face_map_entry *at;
    uint32_t count, room;
};

// A field's declared kinds and the app's faces, by source text.
struct atoms {
    // The kinds, in declaration order.
    struct atoms_atom_kind_list kinds;
    // The faces, by the atom's whole source text.
    struct slice_atom_face_map faces;
};

// A half-open range of UTF-16 code units.
struct range {
    // First code unit.
    uint32_t start;
    // One past the last code unit.
    uint32_t end;
};

// An atom the styler recognized.
struct atoms_atom {
    // Its source range, UTF-16: for a link from `[` or `![` to `)`.
    struct range range;
    // Its kind, an index into `Atoms::kinds`.
    size_t kind;
    // Its whole source text, the faces' key.
    struct slice source;
    // A link atom's destination; empty for a prefix token.
    struct slice href;
    // The label drawn: the face's, else the default (a link's text, or a token without its
    // prefix character and quotes).
    struct slice label;
};

// An atom in bytes, as the styler finds it.
struct atoms_found {
    struct size_range range;
    size_t kind;
    struct slice href;
    // The default label.
    struct slice default_;
};

struct markdown_atoms_reader {
    struct u8_list b;
    size_t at;
};

enum block_kind_kind : uint8_t {
    BLOCK_KIND_BODY,
    BLOCK_KIND_HEADING,
    BLOCK_KIND_BULLET,
    BLOCK_KIND_ORDERED,
    BLOCK_KIND_TASK,
    BLOCK_KIND_RULE,
    BLOCK_KIND_FENCE,
    BLOCK_KIND_CODE,
    BLOCK_KIND_FOOTNOTE_DEF,
    BLOCK_KIND_TABLE,
    BLOCK_KIND_EMBED,
    BLOCK_KIND_IMAGE,
    BLOCK_KIND_VIDEO,
};
struct block_kind {
    enum block_kind_kind kind;
    union {
        uint8_t heading;
        bool task;
    };
};

enum marker_kind_kind : uint8_t {
    MARKER_KIND_HIDE,
    MARKER_KIND_BULLET,
    MARKER_KIND_TASK_BOX,
    MARKER_KIND_ORDERED,
    MARKER_KIND_RULE,
    MARKER_KIND_FOOTNOTE_LABEL,
};
struct marker_kind {
    enum marker_kind_kind kind;
    union {
        // Always drawn as a checkbox.
        bool task_box;
        // A footnote definition's `[^label]:`.
        struct slice footnote_label;
    };
};

struct size_range_marker_kind_pair_list {
    struct size_range_marker_kind_pair *at;
    uint32_t count, room;
};

struct block_block {
    struct block_kind kind;
    // The block's lines, without the final newline.
    struct size_range range;
    // What the selection must touch to reveal `Hide` markers: the block, or for a fence or
    // code paragraph the whole fenced block.
    struct size_range group;
    uint8_t depth;
    uint8_t quote;
    // A code block's info string, on its `Code` and opening `Fence`.
    struct slice lang;
    struct size_range_marker_kind_pair_list markers;
    // Inline content, one range per line.
    struct size_range_list content;
    // The text of one table cell, read apart from its table.
    bool cell;
};

// A line's list marker, in bytes relative to the line.
struct list_marker {
    // Columns of indent; a tab is one level.
    size_t columns;
    // The symbol: `-`, or `12.`.
    struct size_range symbol;
    // A task's `[ ]`, and whether it is checked.
    struct size_range_bool_pair_option task;
    // The ordered number, if ordered.
    struct u64_option number;
    // Where the item's text begins.
    size_t content;
};

struct block_line {
    size_t start;
    struct slice text;
};

enum block_move_kind : uint8_t {
    BLOCK_MOVE_UP,
    BLOCK_MOVE_DOWN,
    BLOCK_MOVE_TO_GAP,
};
// Move a whole top-level Markdown block.
struct block_move {
    enum block_move_kind kind;
    union {
        // Insert before block n in the original document, or at the end for n == block
        // count.
        size_t to_gap;
    };
};

enum edit_command_kind : uint8_t {
    EDIT_COMMAND_BOLD,
    EDIT_COMMAND_ITALIC,
    EDIT_COMMAND_CODE,
    EDIT_COMMAND_STRIKE,
    EDIT_COMMAND_LINK,
    EDIT_COMMAND_HEADING,
    EDIT_COMMAND_BULLET,
    EDIT_COMMAND_ORDERED,
    EDIT_COMMAND_TASK,
    EDIT_COMMAND_QUOTE,
    EDIT_COMMAND_CODE_BLOCK,
    EDIT_COMMAND_FOOTNOTE,
    EDIT_COMMAND_FIGURE,
    EDIT_COMMAND_INDENT,
    EDIT_COMMAND_OUTDENT,
    EDIT_COMMAND_TOGGLE_TASK,
    EDIT_COMMAND_NEWLINE,
    EDIT_COMMAND_PARAGRAPH,
};
// What a toolbar button, a shortcut or the Return key asks for.
struct edit_command {
    enum edit_command_kind kind;
    union {
        // Wrap the selection in a link to this target, or unwrap the link.
        struct slice link;
        // Toggle a heading of this level on the selected lines.
        uint8_t heading;
        // Insert an image or video figure of this source as its own paragraph, with the
        // caret in its caption.
        struct slice figure;
    };
};

struct range_slice_pair_list {
    struct range_slice_pair *at;
    uint32_t count, room;
};

// Replacements against the source the command was given, sorted and never overlapping, and the
// selection once they are applied.
struct edit_edit {
    // (range of the old source, its new text)
    struct range_slice_pair_list replacements;
    // The selection in the new source.
    struct range selection;
};

// Replacements in bytes, and the selection in the new text's bytes.
struct draft {
    struct size_range_slice_pair_list reps;
    struct size_range_option selection;
};

struct edit_lines {
    struct slice source;
};

struct block_kind_option {
    bool some;
    struct block_kind value;
};

// A line's block syntax, in bytes of the source.
struct edit_prefix {
    // After any quote markers and indent: where a block marker goes.
    size_t marker;
    // Where the text begins.
    size_t content;
    struct block_kind_option kind;
    uint64_t number;
    bool quoted;
};

// Selected text that takes one new pair of delimiters per line, with the source it can change.
struct edit_group {
    // Indexes of the selections it covers.
    struct size_list sels;
    struct size_range_list runs;
    struct size_range extent;
};

enum inline_href_kind : uint8_t {
    INLINE_HREF_RANGE,
    INLINE_HREF_OWNED,
};
struct inline_href {
    enum inline_href_kind kind;
    union {
        struct size_range range;
        struct slice owned;
    };
};

struct inline_href_option {
    bool some;
    struct inline_href value;
};

struct inline_mark {
    struct size_range range;
    uint8_t flags;
    struct inline_href_option href;
};

// A marked-up stretch: `outer` includes its markers, `inner` does not.
struct construct {
    uint8_t kind;
    struct size_range outer;
    struct size_range inner;
    struct slice_option href;
};

struct inline_mark_list {
    struct inline_mark *at;
    uint32_t count, room;
};

struct construct_list {
    struct construct *at;
    uint32_t count, room;
};

struct out {
    struct inline_mark_list marks;
    // (marker, the construct that reveals it)
    struct size_range_size_range_pair_list hidden;
    // (range, footnote label, the construct that reveals it)
    struct size_range_slice_pair_list footnotes;
    // (character reference, what it reads as), in source order
    struct size_range_scalar_pair_list references;
    struct construct_list constructs;
};

struct inline_delim_list {
    struct inline_delim *at;
    uint32_t count, room;
};

struct size_dest_span_pair_list {
    struct size_dest_span_pair *at;
    uint32_t count, room;
};

struct inline_scratch {
    struct size_scalar_pair_list cs;
    struct size_list closes;
    struct size_list bracket_stack;
    struct inline_delim_list delims;
    struct size_list code_next;
    struct size_size_range_pair_list destinations;
    struct size_dest_span_pair_list dest_opens;
    struct size_bool_pair_list cm_stack;
    struct u64_list cm_links;
};

struct inline_delim {
    uint32_t ch;
    size_t start;
    size_t len;
    size_t total;
    bool open;
    bool close;
};

struct autolink_end {
    size_t close;
    struct size_option last_at;
};

struct cm_brackets {
    // Open CommonMark brackets: `(opener_index, is_image)`.
    struct size_bool_pair_list stack;
    // Non-image brackets below this index were deactivated by a link or strict autolink.
    size_t link_floor;
};

struct url_end {
    size_t end;
    size_t floor;
    bool is_fn;
    size_t next_ws;
    size_t cm_link_floor;
    size_t code_end;
    struct autolink_end url_auto;
    bool cm_links_ready;
};

// Monoid aggregating trim, whitespace, and line-break byte offsets across a `(...)` body.
struct dest_span {
    size_t first_nw;
    size_t last_nw;
    size_t first_ws;
    size_t ws_after_nw;
    size_t nw_after_ws;
    size_t nw_after_ws_after_nw;
    size_t first_nl;
    size_t nl_after_nw;
};

struct scanner {
    struct slice source;
    // The content's characters at their byte positions, lines joined by `\n`.
    struct size_scalar_pair_list cs;
    size_t end;
    // Closing brackets (`[`), code runs (`` ` ``), and destination entries (`(`) share slots
    // at their opening character. `usize::MAX` is unvisited; `NO_CODE` records a failed code
    // search. Empty when the block has no `[` or `` ` ``.
    struct size_list *closes;
    struct inline_delim_list *delims;
    struct size_list *code_next;
    struct size_size_range_pair_list *destinations;
    struct size_dest_span_pair_list *dest_opens;
    bool destinations_ready;
    struct size_bool_pair_list *cm_stack;
    struct u64_list *cm_links;
    struct url_end url;
    bool need_constructs;
    bool need_construct_href;
    // The content is a table cell's, where `\|` is a pipe even in code and URLs.
    bool cell;
    struct out *out;
};

// A source's byte-to-UTF-16 table; absent when the source is ASCII.
struct offsets {
    struct u32_list_option table;
    size_t bytes;
};

// The colour a piece takes, resolved by the host from its theme.
enum pieces_role : uint8_t {
    // Body text.
    PIECES_ROLE_INK,
    // Code, inline and block.
    PIECES_ROLE_CODE,
    // A link.
    PIECES_ROLE_LINK,
    // Bullets, boxes, rules, quote bars, footnote marks: quieter than ink.
    PIECES_ROLE_MARKER,
    // Quoted text.
    PIECES_ROLE_QUOTE,
};

struct range_option {
    bool some;
    struct range value;
};

// One run of display text.
struct markdown_pieces_piece {
    // The text, exactly as painted; may end in a newline.
    struct slice text;
    // Font size relative to the node's own.
    float scale;
    // CSS weight; 0 keeps the node's own.
    uint16_t weight;
    // Italic.
    bool italic;
    // Monospace.
    bool mono;
    // Strikethrough.
    bool strike;
    // A link's target; empty otherwise.
    struct slice href;
    // Its colour.
    enum pieces_role role;
    // Where in the source it came from, in UTF-16 units; `None` for a synthesized glyph such
    // as a bullet.
    struct range_option source;
    // The head indent, CSS px, of the paragraph (the line up to a newline) this piece is in:
    // every line of it starts this far in. A list item's is `LIST_INDENT` per level, as the
    // browser's `padding-inline-start: 40px` on each `<ul>`/`<ol>`; 0 elsewhere. A host takes
    // a paragraph's from its first piece.
    float indent;
    // A list item's marker (`• `, `1. `, `☐ `): the first piece of its paragraph, outside the
    // indent — its end at the indent, so it is right-aligned in the gutter and a wrapped line
    // starts under the text, as the browser's `list-style-position: outside` marker sits.
    bool hang;
    // An inline atom (LLP 1045.000 D6): one box whose text is its label, drawn as a pill by
    // the hosts that draw atoms.
    struct atom_piece *atom;
};

// What an atom piece carries besides its label (LLP 1045.000 D6, D7).
struct atom_piece {
    // The declaring kind's name.
    struct slice kind;
    // Its role.
    enum atom_role role;
    // The face's icon, an image source; empty for none.
    struct slice icon;
    // The face's title; empty for none.
    struct slice title;
    // A link atom's destination; empty for a prefix token.
    struct slice href;
    // The atom's whole source text.
    struct slice source;
    // The face's `color`; empty for its kind's.
    struct slice color;
    // The face's `backgroundColor`; empty for its kind's.
    struct slice background_color;
    // The face's `direction`, `ltr` or `rtl`; empty to follow the line.
    struct slice direction;
    // The face's `ariaLabel`, the accessible name; empty for the label.
    struct slice aria_label;
};

// Who serves an embed.
enum provider : uint8_t {
    // YouTube.
    PROVIDER_YOU_TUBE,
    // X, formerly Twitter.
    PROVIDER_X,
    // Instagram.
    PROVIDER_INSTAGRAM,
    // TikTok.
    PROVIDER_TIK_TOK,
};

// A URL recognized as embeddable content.
struct embed {
    // Who serves it.
    enum provider provider;
    // The provider's identifier for the content.
    struct slice id;
    // The URL passed to `embed`. For figure destinations, Markdown escapes and character
    // references have already been decoded.
    //
    // ```
    // use exact_markdown::{segments, Segment};
    // let parts = segments(r"[Watch](<https://youtu.be/abc\_123>)", 0);
    // let Segment::Embed { embed, .. } = &parts[0] else {
    //     panic!("expected an embed");
    // };
    // assert_eq!(embed.url, "https://youtu.be/abc_123");
    // ```
    struct slice url;
    // What an `iframe` loads; empty when the identifier cannot be framed.
    struct slice frame;
    // A poster image derivable without a request; empty when there is none.
    struct slice poster;
};

// The small `select` event record; offsets remain owned by the editor.
struct selection_selection {
    // Common formats as space-separated tokens: inline command names, `heading1` through
    // `heading6`, `bullet`, `ordered`, `task`, `quote`, `codeblock`.
    struct slice formats;
    // The selected content spans different formats or link targets.
    bool mixed;
    // The common link target, or empty when there is none or it is mixed.
    struct slice link;
    // Space-separated names of commands that the selection refuses, because it touches a
    // fenced code block or has several ranges.
    struct slice unavailable;
};

enum paragraph_kind_kind : uint8_t {
    PARAGRAPH_KIND_BODY,
    PARAGRAPH_KIND_HEADING,
    PARAGRAPH_KIND_BULLET,
    PARAGRAPH_KIND_ORDERED,
    PARAGRAPH_KIND_TASK,
    PARAGRAPH_KIND_RULE,
    PARAGRAPH_KIND_FENCE,
    PARAGRAPH_KIND_CODE,
    PARAGRAPH_KIND_FOOTNOTE,
    PARAGRAPH_KIND_TABLE,
    PARAGRAPH_KIND_EMBED,
    PARAGRAPH_KIND_IMAGE,
    PARAGRAPH_KIND_VIDEO,
};
// A block's paragraph style.
struct paragraph_kind {
    enum paragraph_kind_kind kind;
    union {
        // A heading of level 1 to 6.
        uint8_t heading;
        // A task item, checked or not.
        bool task;
        // A code block's lines, with its info string.
        struct slice code;
    };
};

// One block of the source and how its paragraphs are set.
struct style_paragraph {
    // The block's lines, without the final newline.
    struct range range;
    // Start of the first line's content after block markers, or `range.end` for a block with
    // no inline content.
    uint32_t content;
    // Its style.
    struct paragraph_kind kind;
    // List nesting, from zero.
    uint8_t depth;
    // Block quote nesting; zero is unquoted.
    uint8_t quote;
};

// A stretch of one inline style. Spans are sorted and never overlap.
struct style_span {
    // The text it covers.
    struct range range;
    // `BOLD | ITALIC | …` flags.
    uint8_t style;
    // A link's target or an image's source; empty otherwise.
    struct slice href;
};

enum replacement_kind : uint8_t {
    REPLACEMENT_BULLET,
    REPLACEMENT_TASK_BOX,
    REPLACEMENT_RULE,
    REPLACEMENT_FOOTNOTE,
};
// What is drawn in place of a range of source.
struct replacement {
    enum replacement_kind kind;
    union {
        // A checkbox.
        bool task_box;
        // A superscript footnote mark with this text.
        struct slice footnote;
    };
};

// A range drawn as something other than its characters.
struct style_replaced {
    // The source it stands for.
    struct range range;
    // What is drawn.
    struct replacement with;
};

struct style_paragraph_list {
    struct style_paragraph *at;
    uint32_t count, room;
};

struct style_span_list {
    struct style_span *at;
    uint32_t count, room;
};

struct range_list {
    struct range *at;
    uint32_t count, room;
};

struct style_replaced_list {
    struct style_replaced *at;
    uint32_t count, room;
};

struct footnote_list {
    struct footnote *at;
    uint32_t count, room;
};

struct link_syntax_list {
    struct link_syntax *at;
    uint32_t count, room;
};

struct range_range_pair_list {
    struct range_range_pair *at;
    uint32_t count, room;
};

struct atoms_atom_list {
    struct atoms_atom *at;
    uint32_t count, room;
};

// Everything a host needs to draw a source string.
struct styled {
    // Every block, in order.
    struct style_paragraph_list paragraphs;
    // Inline styles, sorted, never overlapping.
    struct style_span_list spans;
    // Marker ranges that draw nothing, sorted, never overlapping.
    struct range_list hidden;
    // Ranges drawn as a glyph or a mark, sorted.
    struct style_replaced_list replaced;
    // Every footnote label, in the order its first reference appears.
    struct footnote_list footnotes;
    // Every bracketed link and image that is not an atom, in source order.
    struct link_syntax_list links;
    // Matched (opener, closer) ranges for emphasis, code and strikethrough, excluding syntax
    // inside atoms.
    struct range_range_pair_list delimiters;
    // The inline atoms (LLP 1045.000 D1), sorted, never overlapping. No hidden range lies
    // inside one, and an atom link is not in `links`.
    struct atoms_atom_list atoms;
};

// A bracketed link's or image's own syntax, whether hidden or revealed.
struct link_syntax {
    // Its opener: `[`, or an image's `![`.
    struct range open;
    // Its `](target)`, a title included.
    struct range close;
};

// A footnote of the document: its label, and where it is written.
struct footnote {
    // The label as written after `[^`.
    struct slice label;
    // The number drawn for it: its position in first-reference order, from 1.
    uint32_t ordinal;
    // Each `[^label]` reference, in order.
    struct range_list references;
    // The `[^label]:` definition paragraph, if there is one.
    struct range_option definition;
};

struct block_block_list {
    struct block_block *at;
    uint32_t count, room;
};

struct size_range_replacement_pair_list {
    struct size_range_replacement_pair *at;
    uint32_t count, room;
};

struct atoms_found_list {
    struct atoms_found *at;
    uint32_t count, room;
};

// The analysis in bytes, shared by styling, editing and plain text.
struct style_analysis {
    struct block_block_list blocks;
    struct size_range_u8_slice_triple_list spans;
    struct size_range_list hidden;
    struct size_range_replacement_pair_list replaced;
    struct construct_list constructs;
    // (label, reference ranges, definition block range)
    struct slice_size_range_list_size_range_option_triple_list footnotes;
    // The inline atoms, sorted (LLP 1045.000 D1).
    struct atoms_found_list atoms;
    // (character reference, what it reads as), sorted; one can lie in an atom.
    struct size_range_scalar_pair_list references;
};

struct flatten_scratch {
    struct size_i8_size_triple_list events;
    // Open marks with a target. A label nests at most `MAX_LABEL_DEPTH` deep, so they stay
    // few however deep emphasis nests.
    struct size_list links;
};

struct atom_source_atoms_shared_pair {
    struct atom_source first;
    struct atoms *second;
};

struct atom_source_atoms_shared_pair_option {
    bool some;
    struct atom_source_atoms_shared_pair value;
};

struct list_marker_option {
    bool some;
    struct list_marker value;
};

struct size_range_marker_kind_pair {
    struct size_range first;
    struct marker_kind second;
};

struct block_line_list {
    struct block_line *at;
    uint32_t count, room;
};

struct size_range_replacement_pair {
    struct size_range first;
    struct replacement second;
};

struct construct_ref_list {
    const struct construct **at;
    uint32_t count, room;
};

struct range_slice_pair {
    struct range first;
    struct slice second;
};

struct range_slice_pair_list_range_list_pair {
    struct range_slice_pair_list first;
    struct range_list second;
};

struct range_slice_pair_list_range_list_pair_option {
    bool some;
    struct range_slice_pair_list_range_list_pair value;
};

struct size_dest_span_pair {
    size_t first;
    struct dest_span second;
};

struct markdown_pieces_piece_list {
    struct markdown_pieces_piece *at;
    uint32_t count, room;
};

struct embed_option {
    bool some;
    struct embed value;
};

struct u8_slice_block_block_ref_triple_list {
    struct u8_slice_block_block_ref_triple *at;
    uint32_t count, room;
};

struct u8_slice_block_block_ref_triple {
    uint8_t first;
    struct slice second;
    const struct block_block *third;
};

struct range_range_pair {
    struct range first;
    struct range second;
};

struct edit_command_option {
    bool some;
    struct edit_command value;
};

struct slice_range_list_pair {
    struct slice first;
    struct range_list second;
};

struct edit_edit_option {
    bool some;
    struct edit_edit value;
};

struct atom_piece_box_list {
    struct atom_piece **at;
    uint32_t count, room;
};

struct slice_atom_face_map_entry {
    struct slice key;
    struct atom_face value;
};

#include "support.h"

// ---- markdown/src/atoms.rs ---------------------------------------------------------------------

// The kinds the compiler wrote (`atoms`, `[{"name", "link" | "prefix", "role"}, …]`) and the
// faces the app bound (`atomFaces`, `[{"source", "label", "icon", "title", "color",
// "backgroundColor", "direction", "ariaLabel"}, …]`). Malformed input reads as none.
struct atoms atoms_parse(struct slice kinds, struct slice faces);
// Whether no kind is declared: nothing is an atom.
bool atoms_is_empty(const struct atoms *self);
// The face for `source`, if the app supplied one.
const struct atom_face *atoms_face(const struct atoms *self, struct slice source);
// Whether `dest` has a scheme by RFC 3986 §3.1: a letter, then letters, digits, `+`, `-`, `.`,
// then `:`; one letter and `:` before `\` or `/` is a Windows drive.
bool atoms_has_scheme(struct slice dest);
// The atoms of one block, from the inline pass's output, best first by the forms' order: scheme
// links, relative links, prefix tokens; within a form the earlier start. None crosses a line
// break or holds another.
struct atoms_found_list atoms_recognize(struct slice source, struct size_range_list content, const struct out *out, const struct atoms *atoms);
// A token's end and default label from just after its prefix character: `"` … `"` with `\"` and
// `\\` escapes and no line break, or one or more code points that are not whitespace, a prefix
// character or `"`.
struct size_slice_pair_option markdown_atoms_token(struct slice source, size_t body, size_t line_end, struct scalar_list chars);
bool markdown_atoms_reader_rows_4(struct slice text, struct slice_x4 fields, void (*emit)(void *context, struct slice_option_x4), void *context);
bool markdown_atoms_reader_rows_8(struct slice text, struct slice_x8 fields, void (*emit)(void *context, struct slice_option_x8), void *context);
void markdown_atoms_reader_space(struct markdown_atoms_reader *self);
// An atom with its face's label, or its default one.
struct atoms_atom atoms_named(const struct atoms *self, struct slice source, const struct offsets *offsets, struct atoms_found a);
// The atoms of a plain field, whose other characters are all literal.
struct atoms_atom_list atoms_in_plain_text(const struct atoms *self, struct slice source);
// What a plain field draws the token of a face with, and nothing if no kind claims it.
struct atom_piece atoms_own_token(const struct atoms *self, struct slice source);
// What an atom's box carries besides its label.
struct atom_piece atoms_piece(const struct atoms *self, size_t kind, struct slice source, struct slice href);
// ---- markdown/src/block.rs ---------------------------------------------------------------------

struct block_block block_block_new(struct block_kind kind, struct size_range range);
// Whether following plain lines continue this block.
bool block_block_continues(const struct block_block *self);
struct u8_size_pair block_scan_quotes(struct slice line, void (*marker)(void *context, struct size_range), void *context);
// `#` to `######` and the spaces or tabs after, as (level, marker length). CommonMark 0.31.2
// §4.2: up to three spaces of indent come first, inside the marker.
struct u8_size_pair_option block_heading(struct slice s);
// Like `heading` over a line without its ending. Reads at most one byte past the marker, so the
// title can stay in the editor.
struct u8_size_pair_option block_heading_bytes(struct u8_list line);
bool block_rule(struct slice s);
// Tab stops count from the start of the line, including any quote prefix.
struct list_marker_option block_list_marker(struct slice s, size_t quote_columns);
// Whether any line could open a fence outside a table or code block.
bool block_has_fence_marker(struct slice source);
// Whether a line continues an existing table. Even an escaped pipe keeps the line in the table.
// The cell pass handles escapes.
bool block_continues_table(struct slice line);
// An opening or closing fence: (character, length, info string).
struct u8_size_slice_triple_option block_fence(struct slice s);
struct block_block_list block_scan(struct slice source);
struct block_block_list block_scan_with_selection(struct slice source, struct size_range_option selection);
struct block_block_list block_blocks(struct slice source, struct block_line_list lines);
// A fenced block from line `i`: an opening fence, the code, a closing fence if there is one.
// Returns the next line.
size_t block_fenced(struct block_line_list lines, size_t i, struct u8_size_slice_triple arg2, struct block_block_list *blocks);
// ---- markdown/src/block_move.rs ----------------------------------------------------------------

// One source replacement, or none if the selection cannot move.
struct edit_edit_option block_move_edit(struct block_move self, struct slice source, struct range selection);
// What a screen reader says about the move: the block it passed, or why nothing moves.
struct slice block_move_announcement(struct block_move self, struct slice source, struct range selection);
// The first line of `block` as the reader draws it, cut to 80 characters.
struct slice block_move_label(struct slice source, struct size_range block);
struct size_range_list_bool_pair block_move_top_level(struct slice source);
// ---- markdown/src/edit.rs ----------------------------------------------------------------------

struct slice edit_replace(struct slice source, struct size_range scope, struct size_range_slice_pair_list reps);
// Where an old position lands. At a replacement's start, `after` decides which side of the new
// text it takes.
size_t edit_shift(struct size_range_slice_pair_list reps, size_t pos, bool after);
size_t edit_lines_start(const struct edit_lines *self, size_t at);
// Return the last byte of the line break so the next line starts at end + 1.
size_t edit_lines_end(const struct edit_lines *self, size_t at);
// The lines a selection touches; a selection ending at a line's start does not take that line.
struct size_range_list edit_lines_touched(const struct edit_lines *self, struct size_range sel);
struct edit_prefix edit_prefix(struct slice source, struct size_range line);
// Toggle a format over sorted selections: remove it if each already has it, otherwise add it
// where it is missing. Return the replacements and the selections in the new text.
struct size_range_slice_pair_list_size_range_list_pair edit_inline(struct slice source, struct size_range_list sels, uint8_t kind, struct slice marker);
// The range of the blocks that `extent` touches.
struct size_range edit_around(struct block_block_list blocks, struct size_range extent);
struct u8_list edit_visible(struct slice source, struct size_range range, struct size_range_list hidden);
// The bytes outside syntax after an edit. Reparses only the affected blocks.
struct u8_list edit_shown(struct slice source, struct size_range scope, struct size_range_slice_pair_list reps);
struct slice edit_destination(struct slice target);
struct draft edit_link(struct slice source, struct size_range sel, struct slice target);
struct draft edit_blocks(struct slice source, struct size_range sel, const struct edit_command *command);
struct draft edit_quote(struct slice source, struct size_range sel);
struct draft edit_indent(struct slice source, struct size_range sel, bool out);
struct draft edit_figure(struct slice source, struct size_range sel, struct slice src);
struct draft edit_footnote(struct slice source, struct size_range sel);
struct draft edit_newline(struct slice source, struct size_range sel, bool paragraph);
// Turns `command` at `selection` into replacements and the selection after.
struct edit_edit edit(struct slice source, struct range selection, struct edit_command command);
// Toggles an inline format over several selections as one edit, and returns them after it in
// source order. Text between them keeps its formats unless a format it shares with a selection is
// removed or joined. Other commands need a single selection and return `None`.
struct range_slice_pair_list_range_list_pair_option edit_ranges(struct slice source, struct range_list selections, const struct edit_command *command);
struct range_slice_pair_list_range_list_pair edit_to16(struct slice source, const struct offsets *offsets, struct size_range_slice_pair_list reps, struct size_range_list after);
// ---- markdown/src/inline.rs --------------------------------------------------------------------

enum : size_t { MAX_LABEL_DEPTH = 32 };
struct slice inline_href_as_str(const struct inline_href *self, struct slice source);
void out_clear(struct out *self);
// CommonMark 0.31.2 §6.5 strict URI or email autolink closing `>`. Stops at `<`, so calling this
// at distinct `<` indices is O(n) total with no cursor state.
struct size_option inline_strict_autolink(struct slice src, struct size_scalar_pair_list cs, size_t i);
// Exact's permissive angle autolink closing `>` and whether it has a scheme.
struct size_bool_pair_option autolink_end_find(struct autolink_end *self, struct slice src, struct size_scalar_pair_list cs, size_t i);
extern const struct dest_span DEST_SPAN_EMPTY;
void dest_span_push(struct dest_span *self, size_t start, size_t end, uint32_t c);
void dest_span_extend(struct dest_span *self, struct dest_span b);
// The first whole run of this length; backslashes inside code are literal.
struct size_bool_pair inline_find_code(struct size_scalar_pair_list cs, size_t i, size_t len, size_t hi);
// Only a failed search with later runs pays for an index. Reuse the buffer, and drop the
// temporary length map before styling. An escaped first tick leaves the rest of its run as an
// opener, but only whole runs can close another run. The map is a vector by run length: no longer
// than the text, and no hash.
void inline_index_code(struct size_scalar_pair_list cs, struct size_list *closes, struct size_list *next);
// Scans one block's content ranges reusing `scratch` buffers across blocks. `cell` says that the
// content is one table cell.
void inline_scan_with(struct slice source, struct size_range_list content, struct inline_scratch *scratch, struct out *out, bool need_constructs, bool need_construct_href, bool cell);
bool inline_punctuation(uint32_t c);
struct size_size_range_pair_option inline_angle_destination(struct size_scalar_pair_list cs, size_t start, size_t hi);
// The link's `)`, and the destination outside `<…>` that white space ends. `None` leaves the link
// to `Scanner::dest_index`.
struct size_size_range_pair_option inline_titled_destination(struct size_scalar_pair_list cs, size_t start, size_t hi);
// The link's `)`, after white space and a title, if any, from its destination's end. A failed
// title stops at the next opener of its kind, which bounds failed scans across links.
struct size_option inline_title_end(struct size_scalar_pair_list cs, size_t end, size_t hi);
size_t scanner_pos(const struct scanner *self, size_t i);
uint32_t scanner_ch(const struct scanner *self, size_t i);
size_t scanner_run(const struct scanner *self, size_t i, size_t hi);
void scanner_construct(struct scanner *self, uint8_t kind, struct size_range outer, struct size_range inner, struct inline_href_option href);
void scanner_scan(struct scanner *self, size_t lo, size_t hi, size_t depth);
// Records the character reference that starts at `i`, if one does. A tab or line ending reads as
// the space that a browser draws for it.
void scanner_reference(struct scanner *self, size_t i);
struct size_option scanner_code_close(struct scanner *self, size_t i, size_t len, size_t hi);
struct size_option scanner_code(struct scanner *self, size_t i, size_t hi);
struct size_option scanner_autolink(struct scanner *self, size_t i, size_t hi, struct autolink_end *end);
// Exact's displayed link `)` and destination byte range from the `]` at `j`.
struct size_size_range_pair_option scanner_exact_link_dest(struct scanner *self, size_t j, size_t hi);
// CommonMark 0.31.2 §6.3 strict inline link destination + optional title closing `)`.
struct size_option scanner_strict_link_dest(const struct scanner *self, size_t j, size_t hi);
struct size_size_range_pair_option scanner_dest_entry(struct scanner *self, size_t open);
struct inline_delim scanner_delimiter(const struct scanner *self, size_t i, size_t len, size_t lo, size_t hi);
// CommonMark's delimiter algorithm: each closer takes its nearest opener. CommonMark's
// `openers_bottom`: once a closer of this shape finds no opener, no later closer of the same
// shape searches below it.
void scanner_emphasis(struct scanner *self, size_t base);
// Trims the punctuation and named character references at the end of a URL (GFM §6.9).
size_t scanner_trim(const struct scanner *self, size_t lo, size_t end, bool all);
struct size_option scanner_url_scheme(const struct scanner *self, size_t i, size_t hi);
// Walks `lo..end` in the CommonMark/GFM fallback stream, updating bracket stack and `code_end`.
void scanner_track_fallback(struct scanner *self, size_t lo, size_t end);
// End of a GFM §6.5 bare `http(s)` URL at `i`, advancing `self.url` monotonically.
struct size_option scanner_gfm_url_end(struct scanner *self, size_t i, size_t hi);
// ---- markdown/src/lib.rs -----------------------------------------------------------------------

// Bold.
enum : uint8_t { BOLD = 1 };
// Italic.
enum : uint8_t { ITALIC = 2 };
// Inline code.
enum : uint8_t { CODE = 4 };
// Strikethrough.
enum : uint8_t { STRIKE = 8 };
// A link; the span's `href` is its target.
enum : uint8_t { MARKDOWN_LINK = 16 };
// An image's alternative text; the span's `href` is its source.
enum : uint8_t { MARKDOWN_IMAGE = 32 };
// Markdown syntax left visible because the selection touches it; drawn dimmed.
enum : uint8_t { MARKER = 64 };
// The range from `start` to `end`.
struct range range_new(uint32_t start, uint32_t end);
// ---- markdown/src/offsets.rs -------------------------------------------------------------------

struct offsets offsets_new(struct slice source);
uint32_t offsets_to16(const struct offsets *self, size_t byte);
size_t offsets_to8(const struct offsets *self, uint32_t unit);
struct range offsets_range16(const struct offsets *self, struct size_range bytes);
struct size_range offsets_range8(const struct offsets *self, struct range range);
// ---- markdown/src/pieces.rs --------------------------------------------------------------------

struct markdown_pieces_piece markdown_pieces_piece_glyph(struct slice text, enum pieces_role role);
struct markdown_pieces_piece markdown_pieces_piece_glyph_owned(struct slice text, enum pieces_role role);
void pieces_push_piece(struct markdown_pieces_piece_list *out, struct markdown_pieces_piece p);
void pieces_push_newline(struct markdown_pieces_piece_list *out, float indent, float scale);
// `apart` keeps the run from joining the one before it.
void pieces_push_text_run(struct markdown_pieces_piece_list *out, struct slice raw, struct slice bars, bool list, bool mono, float scale, uint16_t weight, enum pieces_role role, float indent, const struct size_range_u8_slice_triple *span, struct range source_range, bool apart);
// A list item's marker at `depth` (0 the outermost), as the browser's UA sheet chooses it for
// nested `<ul>`s: disc, circle, then square, and its scale. No system face has the square; a
// fallback face's taller line box would open the line it is on, so it is drawn at three quarters.
struct slice_f32_pair pieces_bullet(size_t depth);
// The heading scale: h1 largest, h6 the body size, all bold.
float pieces_heading_scale(uint8_t level);
// The blank between two blocks: a short line, about half a line of body.
#define PIECES_GAP 0.5f
void pieces_advance_ranges_size_range(struct size_range_list *ranges, size_t at, struct size_range (*bounds)(struct size_range));
void pieces_advance_ranges_atoms_found(struct atoms_found_list *ranges, size_t at, struct size_range (*bounds)(const struct atoms_found *));
void pieces_advance_ranges_size_range_scalar_pair(struct size_range_scalar_pair_list *ranges, size_t at, struct size_range (*bounds)(struct size_range_scalar_pair));
void pieces_advance_ranges_size_range_u8_slice_triple(struct size_range_u8_slice_triple_list *ranges, size_t at, struct size_range (*bounds)(const struct size_range_u8_slice_triple *));
void pieces_advance_ranges_size_range_replacement_pair(struct size_range_replacement_pair_list *ranges, size_t at, struct size_range (*bounds)(const struct size_range_replacement_pair *));
struct size_range_list pieces_block_ranges_size_range(struct size_range_list *pending, struct size_range block, struct size_range (*bounds)(struct size_range));
struct atoms_found_list pieces_block_ranges_atoms_found(struct atoms_found_list *pending, struct size_range block, struct size_range (*bounds)(const struct atoms_found *));
struct size_range_scalar_pair_list pieces_block_ranges_size_range_scalar_pair(struct size_range_scalar_pair_list *pending, struct size_range block, struct size_range (*bounds)(struct size_range_scalar_pair));
struct size_range_u8_slice_triple_list pieces_block_ranges_size_range_u8_slice_triple(struct size_range_u8_slice_triple_list *pending, struct size_range block, struct size_range (*bounds)(const struct size_range_u8_slice_triple *));
struct size_range_replacement_pair_list pieces_block_ranges_size_range_replacement_pair(struct size_range_replacement_pair_list *pending, struct size_range block, struct size_range (*bounds)(const struct size_range_replacement_pair *));
// What assistive technology reads of a reader drawn from `pieces`: each piece's text as it is
// drawn, its syntax already hidden and a footnote its `[n]`, and an atom its accessible name (LLP
// 1045, "Accessibility"; LLP 1045.000 D8).
struct slice pieces_spoken(struct markdown_pieces_piece_list pieces);
// Flattens `source` into pieces for one paragraph engine.
struct markdown_pieces_piece_list pieces(struct slice source);
// The pieces with `atoms` recognized: each atom one piece whose text is its label, its runs of
// white space one space (LLP 1045.000 D4, D6).
struct markdown_pieces_piece_list pieces_with(struct slice source, const struct atoms *atoms);
struct markdown_pieces_piece_list pieces_flatten(struct slice source, const struct atoms *atoms, const struct style_analysis *analysis, bool mapped);
// A pill's label, which stays on one line.
struct slice pieces_one_line(struct slice label);
// ---- markdown/src/reference.rs -----------------------------------------------------------------

// The names read, each before its character: a part of HTML's 2,125. The web reader carries them,
// so they are the ones that generated and escaped text uses.
#define REFERENCE_NAMES TEXT("amp& lt< gt> quot\" apos' nbsp  copy© reg® trade™ hellip… ndash– mdash— lsquo‘ rsquo’ ldquo“ rdquo” bull• middot· times× deg° laquo« raquo» larr← rarr→ euro€ pound£")
// The character that the reference at the start of `text` stands for, and the reference's length
// in bytes, all of them ASCII (CommonMark 0.31.2 §2.5).
struct scalar_size_pair_option reference(struct slice text);
// `target` with its references read, and its backslash escapes if `escapes`.
struct slice reference_decode(struct slice target, bool escapes);
// ---- markdown/src/segment.rs -------------------------------------------------------------------

// What a paragraph that is one figure says: (caption, target, image syntax). `![Caption](src)`,
// `[Caption](url)`, a bare URL, or one in angle brackets.
struct slice_slice_bool_triple_option segment_figure(struct slice text);
// Whether a figure's target is a video file.
bool segment_video(struct slice target);
// What a lone figure paragraph is: an embed, a video, or an image.
struct block_kind_option segment_kind(struct slice text);
struct slice_option segment_identifier(struct slice s);
// Recognizes a YouTube, X, Instagram or TikTok URL.
struct embed_option segment_embed(struct slice url);
struct slice_list_list segment_table_rows(struct slice source, const struct block_block *block);
struct slice_list segment_cells(struct slice line);
// ---- markdown/src/selection.rs -----------------------------------------------------------------

#define UNAVAILABLE_IN_CODE TEXT("bold italic code strike link heading bullet ordered task quote footnote figure toggleTask")
// `blank` samples a block even where the selection holds none of its text. Code always counts,
// because it refuses inline formats.
struct u8_slice_block_block_ref_triple_list selection_samples(struct slice source, struct size_range sel, const struct style_analysis *a, bool blank);
// The same facts for several selections. Ranges without text do not count, and only inline
// formats stay available.
struct selection_selection selection_ranges(struct slice source, struct range_list selections);
// ---- markdown/src/style.rs ---------------------------------------------------------------------

bool style_touches(struct size_range_option reveal, struct size_range construct);
// Marks into sorted spans that never overlap: flags joined, the innermost link's target kept, and
// nothing over a hidden marker. One sweep over the range boundaries, so a paragraph of many marks
// stays linear.
void style_flatten(struct slice source, struct inline_mark_list marks, struct size_range_list hidden, struct flatten_scratch *scratch, struct size_range_u8_slice_triple_list *spans);
// Inline syntax cannot cross a block boundary. Only style the selected blocks.
struct style_analysis style_analyze_selection(struct slice source, struct size_range sel);
struct style_analysis style_analyze_with(struct slice source, struct size_range_option reveal, const struct atoms *atoms);
// `cell` says that `source` is the text of one table cell.
struct style_analysis style_analyze_for_pieces(struct slice source, const struct atoms *atoms, bool cell);
struct style_analysis style_analyze(struct slice source, struct size_range scope, struct size_range_option reveal, const struct atoms *atoms, struct block_block_list blocks, bool need_constructs, bool need_construct_href);
// How to draw `source`. `reveal` is the selection while editing: a construct touching a paragraph
// reveals all its markers, as `MARKER` spans. `None` is reading: every marker hidden.
struct styled style(struct slice source, struct range_option reveal);
bool style_in_atom(struct atoms_found_list found, struct size_range r);
// How to draw `source` with `atoms` recognized (LLP 1045.000 D1).
struct styled style_with(struct slice source, struct range_option reveal, const struct atoms *atoms);
struct styled style_styled(struct slice source, const struct offsets *offsets, struct style_analysis analysis, const struct atoms *atoms);
// ---- markdown/src/wire.rs ----------------------------------------------------------------------

// Serialize styling. A selection reveals every marker in its touched paragraphs.
struct slice wire_style(struct slice source, struct range_option reveal);
// Serialize a field's atoms in the order of its source. Each is its range, the index of what
// draws it, its label and its accessible name. The index counts the kinds, then the faces in the
// order of their sources. A `plain` field has no other syntax.
struct slice wire_atoms(struct slice source, struct slice kinds, struct slice faces, bool plain);
void wire_push_u32(struct builder *out, uint32_t n);
// Serialize styling already made, for a host that reads it for more.
struct slice wire_styled(const struct styled *styled);
// `s` as a JSON string.
void wire_json_string(struct builder *out, struct slice s);
// Parse the shared toolbar command vocabulary; arguments are literal strings.
struct edit_command_option wire_command(struct slice name, struct slice argument);
// The same for a native editor that can hold several selections. The result lists them as
// `selections`, in source order. Only inline formats accept more than one.
struct slice wire_edit_ranges(struct slice source, struct range_list selections, struct slice name, struct slice argument);
// The same for an edit already made.
struct slice wire_changes(const struct edit_edit *edit);
struct slice wire_close(struct slice json, struct range_list after);
// An open JSON object with the replacements, and the selections after them.
bool wire_edited(struct slice source, struct range_list selections, struct slice name, struct slice argument, struct slice_range_list_pair *out, struct slice *error);
struct slice wire_open(struct range_slice_pair_list replacements);
// The toolbar facts shared by several selections.
struct slice wire_selection_ranges(struct slice source, struct range_list ranges);
struct slice wire_facts(const struct selection_selection *state, struct slice atom);
// Source ranges for the same top-level blocks that a move can select.
struct slice wire_blocks(struct slice source);
#endif
