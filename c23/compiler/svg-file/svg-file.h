// An SVG file as an image (LLP 1011.001): parsed from XML/CSS into typed SVG operations (`SvgOp`)
// and natural size metadata. A browser's `<img>` of an SVG is the model: no scripts, no external
// references, no interaction; animation is ignored (§3's declared deviation).
#ifndef COMPILER_SVG_FILE_H
#define COMPILER_SVG_FILE_H
#include "../style/style.h"

// The caps one `Sheet` reads under: the constants above.
struct bounds {
    size_t bytes;
    size_t rules;
    size_t declarations;
    size_t nesting;
};

// A stylesheet bound exceeded while reading or matching rules.
enum css_limit : uint8_t {
    CSS_LIMIT_BYTES,
    CSS_LIMIT_RULES,
    CSS_LIMIT_DECLARATIONS,
    CSS_LIMIT_WORK,
    CSS_LIMIT_NESTING,
    CSS_LIMIT_APPLIED,
};

enum class_lookup_kind : uint8_t {
    CLASS_LOOKUP_SLICE,
    CLASS_LOOKUP_SET,
};
// Element class names, linearly searched when few and hashed when many.
struct class_lookup {
    enum class_lookup_kind kind;
    union {
        struct slice_list slice;
        struct slice_set set;
    };
};

// A simple selector: every part given must match.
struct css_selector {
    struct slice_option tag;
    struct slice_list classes;
    struct slice_option id;
};

// One rule of a `style` element; declarations live once per block in `Sheet`.
struct css_rule {
    struct css_selector selector;
    size_t block;
    // The rule's place in document order, for the cascade among equals.
    size_t order;
};

struct css_rule_list {
    struct css_rule *at;
    uint32_t count, room;
};

// Indexed rules from a document's `<style>` elements. Each rule belongs to exactly one bucket
// (id, first class, or tag) and shares its declaration block by index with comma-separated
// siblings.
struct css_sheet {
    struct slice_list names;
    struct slice_size_map name_ids;
    struct size_slice_pair_list_list blocks;
    struct css_rule_list rules;
    struct slice_size_list_map by_id;
    struct slice_size_list_map by_class;
    struct slice_size_list_map by_tag;
    size_t next_order;
    size_t bytes;
    size_t declarations;
    struct bounds bounds;
};

// Why a file is not an SVG this host reads, with the line it was found on.
struct svg_file_error {
    size_t line;
    struct slice message;
};

// What the root element says of the picture's size (LLP 1011.001 D1).
struct natural {
    // An absolute `width`, in CSS pixels; a percentage counts as absent.
    struct f32_option width;
    // An absolute `height`, likewise.
    struct f32_option height;
    // The `viewBox`: x, y, width, height, when it has an area.
    struct f32_x4_option view_box;
};

enum svg_op_kind : uint8_t {
    SVG_OP_CREATE_VIEW,
    SVG_OP_SET_PROP,
    SVG_OP_SET_STYLE,
    SVG_OP_SET_CHILDREN,
    SVG_OP_ATTACH_ROOT,
};
// A minimal lowered SVG tree operation produced by `parse`.
struct svg_op {
    enum svg_op_kind kind;
    union {
        // Allocate a node with the given SVG or container `NodeType`.
        struct {
            uint32_t id;
            enum generated_node_type node_type;
        } create_view;
        // Set a typed prop on `id`.
        struct {
            uint32_t id;
            enum generated_prop_id prop;
            struct prop_value value;
        } set_prop;
        // Apply a style patch to `id`.
        struct {
            uint32_t id;
            struct style_props *patch;
        } set_style;
        // Set the ordered children of `id`.
        struct {
            uint32_t id;
            struct u32_list children;
        } set_children;
        // Attach `id` as the document root.
        struct {
            uint32_t id;
        } attach_root;
    };
};

struct svg_op_list {
    struct svg_op *at;
    uint32_t count, room;
};

// A parsed document: the ops that describe it under a root view holding the `svg`.
struct document {
    struct svg_op_list ops;
    // The root view's id (`SvgOp::AttachRoot`).
    uint32_t root;
    // The `svg` node's id.
    uint32_t svg;
    struct natural natural;
    // What was dropped or not read, each named once, for the build check and the host's log.
    struct slice_list warnings;
    // Whether the picture has text, which a host draws where its fonts are (D3).
    bool text;
    // Image-local font stacks, indexed from 8 after the built-in generics. Each member is
    // `(installed_family, name)`; false names a generic.
    struct bool_slice_pair_list_list fonts;
};

struct svg_file_lower_lowerer {
    void (*observe)(void *context, uint32_t, enum generated_style_id, const struct style_value *);
    void *observe_context;
    struct svg_op_list ops;
    uint32_t next;
    struct slice_list warnings;
    struct css_sheet sheet;
    size_t style_work;
    size_t style_applied;
    size_t elements;
    bool text;
    struct bool_slice_pair_list_list fonts;
    struct bool_slice_pair_list_u16_map font_ids;
};

enum lower_attr_kind : uint8_t {
    LOWER_ATTR_PROP,
    LOWER_ATTR_STYLE,
    LOWER_ATTR_IGNORED,
    LOWER_ATTR_EXTERNAL_REFERENCE,
    LOWER_ATTR_UNKNOWN,
};
struct lower_attr {
    enum lower_attr_kind kind;
    union {
        struct {
            enum generated_prop_id id;
            struct prop_value value;
        } prop;
        struct {
            enum generated_style_id id;
            struct style_value value;
        } style;
    };
};

enum event_form : uint8_t {
    EVENT_START,
    EVENT_END,
    EVENT_TEXT,
};
// One event of the document, in order.
struct event {
    enum event_form kind;
    union {
        // An element's start, with its attributes in document order; `empty` for `<a/>`,
        // which has no end event.
        struct {
            struct slice name;
            struct slice_slice_pair_list attrs;
            bool empty;
            size_t line;
        } start;
        // An element's end.
        struct {
            struct slice name;
            size_t line;
        } end;
        // Character data, entities decoded; CDATA as written.
        struct slice text;
    };
};

struct event_list {
    struct event *at;
    uint32_t count, room;
};

// XML events and constructs an icon template must distinguish from plain SVG.
struct xml_tokens {
    struct event_list events;
    bool has_doctype;
    bool has_cdata;
};

struct tokenizer {
    struct slice src;
    size_t at;
    size_t line;
    struct event_list out;
    struct slice_size_pair_list open;
    bool has_doctype;
    bool has_cdata;
    bool root_seen;
    // `<style>` text bytes still allowed.
    size_t style_left;
};

struct css_selector_option {
    bool some;
    struct css_selector value;
};

#include "support.h"

// ---- host/svg-file/src/css.rs ------------------------------------------------------------------

// Most stylesheet bytes read across all `<style>` elements in one SVG file, as written (the
// tokenizer refuses past it before it keeps the text).
enum : size_t { MAX_STYLE_BYTES = 1048576 };
// Most selector checks and declarations applied across one SVG file.
enum : size_t { MAX_STYLE_WORK = 1000000 };
// Most bytes of stylesheet names and values applied to elements across one SVG file: each element
// copies only the declaration that wins per property.
enum : size_t { MAX_STYLE_APPLIED_BYTES = 67108864 };
// Most warnings retained for one SVG file.
enum : size_t { CSS_MAX_WARNINGS = 256 };
struct bounds bounds_default(void);
void css_limit_put(struct builder *b, enum css_limit self);
static inline struct slice css_limit_text(enum css_limit self) {
    struct builder b = {};
    css_limit_put(&b, self);
    return built(&b);
}
struct class_lookup class_lookup_new(struct slice_list classes);
bool class_lookup_contains(const struct class_lookup *self, struct slice class);
// (ids, classes, tags): CSS specificity.
struct size_size_size_triple css_selector_specificity(const struct css_selector *self);
bool css_selector_matches(const struct css_selector *self, struct slice tag, struct slice_option id, const struct class_lookup *classes);
// `tag.class#id` and any order of those; `None` for a selector with a combinator, a pseudo-class,
// an attribute test or anything else.
struct css_selector_option css_selector_parse(struct slice text);
size_t css_sheet_intern(struct css_sheet *self, struct slice name);
// Parse a `<style>` element's text into this sheet; `dropped` records up to `MAX_WARNINGS`
// skipped selectors or at-rules.
bool css_sheet_parse(struct css_sheet *self, struct slice text, struct slice_list *dropped, enum css_limit *error);
// The declarations of every rule matching an element, in cascade order (specificity, then sheet
// order), charging candidate checks and matched declarations against `budget`.
bool css_sheet_matching(const struct css_sheet *self, struct slice tag, struct slice_option id, struct slice_list classes, size_t *budget, struct size_slice_pair_list *out, enum css_limit *error);
// What applying `decls` in turn leaves: the last value of each interned property id, in the order
// each property first appears, borrowed. One pass keyed by `usize`, so repeated long property
// names are never re-hashed per element.
struct slice_slice_pair_list css_sheet_winners(const struct css_sheet *self, struct size_slice_pair_list decls);
bool css_charge(size_t *budget, size_t cost, enum css_limit *error);
// `value` trimmed and without a final `!important`, which CSS reads in any case and with
// whitespace after the `!` (CSS Syntax 3 §5.4.6). An escaped `\!` belongs to the identifier
// before it.
struct slice css_unmarked(struct slice value);
// `a: b; c: d` as pairs, names lowercased and values trimmed; `!important` is read as the value
// without it. Linear in `text`: a `style=""` attribute is read once, so it is charged to no
// stylesheet budget.
struct slice_slice_pair_list css_declarations(struct slice text);
// Charge the bytes `winners` copies against `budget`.
bool css_charge_applied(struct slice_slice_pair_list winners, size_t *budget, enum css_limit *error);
struct slice css_strip_comments(struct slice text);
// The offset of the `}` closing the block `text` opens with its first `{`. Where the block `text`
// opens ends: the `}` that closes its `{`, or `None` if none does. More than `nesting` blocks
// open at once is refused.
bool css_block_end(struct slice text, size_t nesting, struct size_option *out, enum css_limit *error);
// ---- host/svg-file/src/lib.rs ------------------------------------------------------------------

struct svg_file_error svg_file_error_at(size_t line, struct slice message);
void svg_file_error_put(struct builder *b, const struct svg_file_error *self);
static inline struct slice svg_file_error_text(const struct svg_file_error *self) {
    struct builder b = {};
    svg_file_error_put(&b, self);
    return built(&b);
}
// From a root `svg`'s attributes.
struct natural natural_read(struct slice_slice_pair_list attrs);
// A length with an absolute unit in CSS pixels; `None` for a percentage or a unit no picture
// resolves. `em` and `rem` are the initial 16 px.
struct f32_option svg_file_absolute_length(struct slice text);
struct f32_option svg_file_length_pixels(struct slice text, bool initial_font);
// Parse a document into its ops. With no user languages supplied to this loader, elements
// supporting `systemLanguage` fail its condition when present.
bool svg_file_parse(struct slice text, struct document *out, struct svg_file_error *error);
// ---- host/svg-file/src/lower.rs ----------------------------------------------------------------

// Elements past this count are a file no picture needs (D2's bound).
enum : size_t { MAX_ELEMENTS = 50000 };
// Nesting past this depth is a file no picture needs.
enum : size_t { LOWER_MAX_DEPTH = 256 };
// Lower the events of a document to its ops.
bool lower(struct event_list events, void (*observe)(void *context, uint32_t, enum generated_style_id, const struct style_value *), void *context, struct document *out, struct svg_file_error *error);
// A name without its namespace prefix (`svg:path` is `path`); `None` for a foreign prefix
// (`inkscape:`, `sodipodi:`), which a browser ignores.
struct slice lower_local(struct slice name);
// The node type an element lowers to; `None` for one that is skipped whole (with the subtree),
// with the warning to give.
bool lower_node_type(struct slice tag, bool nested_svg, enum generated_node_type *out, struct slice_option *error);
void svg_file_lower_lowerer_warn(struct svg_file_lower_lowerer *self, struct slice (*message)(void *context), void *context);
// Skip the subtree from the start event at `*i`, leaving `*i` past it.
void svg_file_lower_lowerer_skip(struct event_list events, size_t *i);
// Lower the element whose start event is at `*i`, leaving `*i` past its end; its node id and
// whether its conditions pass.
bool svg_file_lower_lowerer_element(struct svg_file_lower_lowerer *self, struct event_list events, size_t *i, struct slice_option parent, size_t depth, uint16_t inherited_weight, struct u32_bool_pair *out, struct svg_file_error *error);
bool svg_file_lower_lowerer_text_child(struct svg_file_lower_lowerer *self, struct slice text, size_t line, uint32_t *out, struct svg_file_error *error);
// The element's attributes, cascaded: presentation attributes, then the sheet's matching rules,
// then `style=""`, each later one overriding.
bool svg_file_lower_lowerer_attributes(struct svg_file_lower_lowerer *self, uint32_t id, struct slice tag, struct slice_slice_pair_list attrs, uint16_t inherited_weight, size_t line, uint16_t *out, struct svg_file_error *error);
// One attribute as the kernel takes it.
struct lower_attr svg_file_lower_lowerer_attribute(const struct svg_file_lower_lowerer *self, struct slice tag, struct slice name, struct slice value, bool in_text, bool is_fe);
struct slice lower_value_text(const struct style_value *value);
struct slice lower_clip(const struct style_value *value);
// ---- host/svg-file/src/values.rs ---------------------------------------------------------------

struct slice values_presentation(struct slice name, struct slice value, uint16_t weight);
struct bool_slice_pair_list_option values_families(struct slice value);
// ---- host/svg-file/src/xml.rs ------------------------------------------------------------------

// The events of `text`, or the first error with its line. The text of `<style>` elements, as
// written, is refused past `css::MAX_STYLE_BYTES` in all before any more of it is kept.
bool xml_tokenize(struct slice text, struct xml_tokens *out, struct svg_file_error *error);
bool tokenizer_run(struct tokenizer *self, struct svg_file_error *error);
// The unread text: a borrow of the source alone, not of the tokenizer.
struct slice tokenizer_rest(const struct tokenizer *self);
void tokenizer_advance(struct tokenizer *self, size_t n);
struct svg_file_error tokenizer_err(const struct tokenizer *self, struct slice message);
bool tokenizer_step(struct tokenizer *self, struct svg_file_error *error);
// `raw` with its entity and character references decoded: the five predefined entities, `&#NNN;`
// and `&#xHH;`; anything else is refused, since no declaration could have defined it.
bool xml_decode(struct slice raw, size_t line, struct slice *out, struct svg_file_error *error);
#endif
