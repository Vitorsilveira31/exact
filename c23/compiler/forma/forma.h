// Forma, Exact's design system (LLP 1121): the `.forma` grammar (§3), its checker (D3–D5) and the
// build's one evaluator (D7), which folds a design to the IR every generator and the editor read
// (D2).
#ifndef COMPILER_FORMA_H
#define COMPILER_FORMA_H
#include "../svg-file/svg-file.h"

struct measure_kind_option_list {
    struct measure_kind_option *at;
    uint32_t count, room;
};

// One kind walk over a design's tokens (`Checker::kind_of`): which are on its path, each kind
// found, the cycles met, and its budget and depth.
struct bound_walk {
    struct bool_list on;
    struct measure_kind_option_list known;
    // The names followed to here: never past `MAX_REFERENCE_DEPTH`.
    size_t depth;
    // The first token reached past `MAX_REFERENCE_DEPTH`, which the design is refused at.
    struct size_option deep;
};

// One level of the fold held while it is alive, or none past `MAX_REFERENCE_DEPTH` (the caller
// refuses with `too_deep`).
struct deeper {
    char unused;
};

// A token's kind (D3), as the IR and the plan name it.
enum measure_kind : uint8_t {
    // A colour.
    MEASURE_KIND_COLOR,
    // A length.
    MEASURE_KIND_LENGTH,
    // A number.
    MEASURE_KIND_NUMBER,
    // A `box-shadow` row's value (stage 6 D).
    MEASURE_KIND_BOX_SHADOW,
    // A `text-shadow` row's value (stage 6 D).
    MEASURE_KIND_TEXT_SHADOW,
    // A time in a `transition` or `animation` (stage 6 E).
    MEASURE_KIND_DURATION,
    // An easing in a `transition` or `animation` (stage 6 E).
    MEASURE_KIND_EASING,
    // CSS `font` syntax on `font` (stage 6 C).
    MEASURE_KIND_TYPE,
    // A font-family stack on `font-family` (stage 6 C).
    MEASURE_KIND_FAMILY,
};

struct forma_measure_value_list {
    struct forma_measure_value *at;
    uint32_t count, room;
};

// What a token's value names in each full app tuple, as it folds there: a line no tuple selects
// in none.
struct by_tuple {
    // The base or `when` selected on the light and dark side of each tuple. Recorded by the
    // existing selector only during a traced check.
    struct size_option_x2_list selected;
    // Each distinct reading: the tokens named, by their index in `Folding::tokens`, and the
    // unset base names read bare, first time each.
    struct u32_list_slice_list_pair_list reads;
    // Per tuple, its reading's index in `reads` (empty with no reads).
    struct u8_list at;
};

// A checked token: its values, one per full app tuple.
struct forma_check_checked {
    // The token's name as the design writes it, or the role it overrides as a row writes it
    // (`-exact-secondary-label`, `Canvas`).
    struct slice name;
    // The role it overrides, by the schema's name, if it does.
    struct slice_option role;
    // Its kind (D3): written, or inferred from its value.
    enum measure_kind kind;
    // Its value for each full app tuple, in tuple order.
    struct forma_measure_value_list values;
    // The dials it depends on, in declaration order.
    struct slice_list dials;
    // The dials its own values name, in declaration order: what it reads itself, where
    // `dials` is every dial its value moves with, through the tokens it names too.
    struct slice_list reads;
    // The tokens its values name, the default's and every `when` line's, by their names here,
    // in declaration order.
    struct slice_list names;
    // The base names its own values read unset, bare (a length, a type's size), the default's
    // and every `when` line's, a value no tuple selects included, first time each (stage 11
    // D's `bases`).
    struct slice_list bases;
    // What its value names in each full app tuple, as it folds there (stage 13 D4,
    // `explain`'s `bases_by_tuple`), in a `crate::traced` check; empty when no value names
    // anything, and in any other check.
    struct by_tuple by_tuple;
    // Marked `scheme=fixed`: one colour in every scheme by design, which the one-scheme
    // warning leaves alone.
    bool fixed;
    // What it is drawn on (`pair=`, D3): colour tokens by their names here, or roles by their
    // rows, in the order written.
    struct slice_list pairs;
};

// A dial's type.
enum dial_kind : uint8_t {
    // `color`
    DIAL_KIND_COLOR,
    // `length`
    DIAL_KIND_LENGTH,
    // `number`
    DIAL_KIND_NUMBER,
};

// A colour's formula over a run-time dial (LLP 1172.020 E3).
struct fold_follow {
    // The formula.
    struct formula formula;
    // The dial, by its place in the design.
    size_t dial;
    // The colour at the dial's default.
    struct wide now;
};

enum half_kind : uint8_t {
    HALF_LEGACY,
    HALF_WIDE,
    HALF_DIAL,
};
// One colour, as CSS would serialise it.
struct half {
    enum half_kind kind;
    union {
        // A legacy sRGB colour: `Fixed` in the kernel, 8-bit, beside the unquantised
        // value a further fold starts from (§3: only the final legacy result is
        // quantised).
        struct {
            struct rgba8 srgb;
            struct wide wide;
        } legacy;
        // A colour in its own space: `Wide`.
        struct wide wide;
        // A colour that follows a dial while the app runs. As a colour it is the one at
        // the dial's default.
        struct fold_follow dial;
    };
};

enum fold_host_kind : uint8_t {
    FOLD_HOST_ROLE,
    FOLD_HOST_PLATFORM,
};
// A host value: what the build cannot fold, since a host resolves it.
struct fold_host {
    enum fold_host_kind kind;
    union {
        // A colour role, as a row writes it (`-exact-label`, `Canvas`).
        struct slice role;
        // A `-exact-platform-color(…)` with its fallback folded, and that fallback's
        // light and dark pair.
        struct {
            struct slice name;
            struct slice_x2 values;
        } platform;
    };
};

enum fold_folded_kind : uint8_t {
    FOLD_FOLDED_ONE,
    FOLD_FOLDED_PAIR,
    FOLD_FOLDED_HOST,
};
// A folded colour value.
struct fold_folded {
    enum fold_folded_kind kind;
    union {
        // One colour whatever the scheme.
        struct half one;
        // `light-dark()`: the light side and the dark side.
        struct {
            struct half first;
            struct half second;
        } pair;
        // A host value.
        struct fold_host host;
    };
};

enum dial_value_kind : uint8_t {
    DIAL_VALUE_INHERITED,
    DIAL_VALUE_COLOR,
    DIAL_VALUE_NUMBER,
    DIAL_VALUE_LENGTH,
};
// A dial's folded default.
struct dial_value {
    enum dial_value_kind kind;
    union {
        enum dial_kind inherited;
        struct fold_folded color;
        double number;
        double length;
    };
};

struct forma_diagnostic_list {
    struct forma_diagnostic *at;
    uint32_t count, room;
};

struct slice_size_dial_value_pair_map {
    struct slice_size_dial_value_pair_map_entry *at;
    uint32_t count, room;
};

struct forma_measure_value_option_option_list {
    struct forma_measure_value_option_option *at;
    uint32_t count, room;
};

struct measure_kind_list {
    enum measure_kind *at;
    uint32_t count, room;
};

struct check_checker {
    bool inherited;
    const struct design *design;
    struct forma_diagnostic_list errors;
    // Token index by every name it answers to.
    struct slice_size_map names;
    // Role by every spelling a value may use, to the row's spelling.
    struct slice_slice_slice_pair_map roles;
    struct slice_size_dial_value_pair_map dials;
    // Axis index and value index by name.
    struct slice_size_slice_size_map_pair_map axes;
    struct size_list radix;
    // Number of full app tuples (`<= MAX_TUPLES`).
    size_t tuples;
    // Flat `[tuple * radix.len() .. (tuple + 1) * radix.len()]` axis digit table.
    struct size_list table;
    // Dense `(token * tuples + tuple)` memo table: `None` uncomputed, `Some(None)` refused.
    struct forma_measure_value_option_option_list memo;
    // Per token, its kind: written, or inferred from its value.
    struct measure_kind_list kinds;
    // Whether a word is a named length the kernel reads (a text style, `-exact-hairline`).
    bool (*named_length)(void *context, struct slice);
    void *named_length_context;
    // The vocabulary's base names (`Vocab::bases`).
    struct slice_list bases;
    struct size_set_list used;
    // Whether the design has a run-time dial.
    bool runtime;
    // Per token, the run-time dials its values follow.
    struct size_set_list follows;
    // Per token, the tokens its values named as they folded.
    struct size_set_list refs;
    // Per token, the unset base names its values read, in fold order.
    struct slice_list_list based;
    // Each token's dials its own values name, by index.
    struct size_set_list reads;
    struct size_list stack;
    // Whether it records `Checked::by_tuple` (`crate::traced`).
    bool traced;
    // The tuple each frame of `stack` folds a token's value at, `None` where it checks a
    // value no tuple selects (`unselected`), or where it records none.
    struct size_option_list at;
    // Per token and tuple, the tokens and unset base names its value there named as it folded
    // (`Checked::by_tuple`).
    struct size_size_pair_u32_list_slice_list_pair_map tuple_refs;
    // The icons' names (D10), each a row's `symbol:`, no value's.
    struct slice_set icons;
    // Tokens refused as declared, which are not folded.
    struct bool_list refused;
    // Names of refused tokens and dials: a use says nothing more.
    struct slice_set refused_names;
    // Per token, the values (`None` the default, else a `when`) some tuple selected.
    struct size_option_set_list selected;
    struct size_size_pair_size_option_x2_map selected_by_tuple;
};

// A dial's default: literals only.
struct check_literal {
    struct slice_slice_slice_pair_map roles;
};

// The values of a run-time dial: `low + k * step` for `k` below `count`.
struct steps {
    double low;
    double step;
    size_t count;
};

// The numbers of a run-time dial's line.
struct running_dial {
    // The default.
    double initial;
    // The least value.
    double low;
    // The greatest value.
    double high;
    // The distance between two values.
    double step;
};

struct forma_scope_scope {
    struct check_checker *checker;
    size_t tuple;
};

enum color_fn_num_kind : uint8_t {
    COLOR_FN_NUM_N,
    COLOR_FN_NUM_ANGLE,
    COLOR_FN_NUM_PCT,
};
// A typed calc value (CSS Values 4 §10.9): a number, an angle in degrees, or a percentage not yet
// resolved.
struct color_fn_num {
    enum color_fn_num_kind kind;
    union {
        double n;
        double angle;
        double pct;
    };
};

enum color_fn_slot_kind : uint8_t {
    COLOR_FN_SLOT_CHANNEL,
    COLOR_FN_SLOT_HUE,
    COLOR_FN_SLOT_PERCENTAGE,
};
// What a component slot takes.
struct color_fn_slot {
    enum color_fn_slot_kind kind;
    union {
        // A number, or a percentage of this reference.
        double channel;
    };
};

// A relative colour's channel keywords and their values.
struct channels {
    struct slice_x3 names;
    struct f64_x3 values;
    // A powerless channel (CSS Color 4 §4.4: an achromatic colour's hue), which a further
    // fold would need to carry as missing.
    struct bool_x3 missing;
    struct f64_option alpha;
};

// A colour at one end of an interpolation in a space: its components, its alpha, whether its hue
// is powerless (an achromatic colour's), and whether its components are as written rather than
// converted.
struct color_fn_end {
    struct f64_x3 c;
    double alpha;
    bool gray;
    bool written;
};

// A dial that changes while the app runs, as a value names it.
struct fold_runtime_dial {
    // Its place in the design.
    size_t index;
    // Its default.
    double now;
};

// A form's reader: `None` where the text is not of the form, which the caller refuses as one; an
// error a constant part earns by itself.
struct dial_form {
    struct fold_runtime_dial dial;
    struct fold_names *names;
};

// Something with the place it was written.
struct syntax_at_slice {
    // What.
    struct slice value;
    // Its line, 1-based.
    uint32_t line;
    // Its column, 1-based.
    uint32_t col;
};

struct forma_component_param_list {
    struct forma_component_param *at;
    uint32_t count, room;
};

// `component MapCard` and its params.
struct component_component {
    // Its name.
    struct syntax_at_slice name;
    // Its params, in order.
    struct forma_component_param_list params;
};

// `inset: length = 8px  in 0..24  control=slider`.
struct forma_component_param {
    // Its name, an identifier.
    struct syntax_at_slice name;
    // Its kind as written; what kinds a param may be is the compiler's.
    struct slice kind;
    // Its default, as CSS text.
    struct syntax_at_slice value;
    // Its closed range, as written.
    struct slice_slice_pair_option range;
    // Editor metadata (`control=`, `priority=` …), in order.
    struct slice_slice_pair_list meta;
};

struct item_list_list {
    struct item_list *at;
    uint32_t count, room;
};

enum item_kind : uint8_t {
    ITEM_IDENT,
    ITEM_HASH,
    ITEM_NUMBER,
    ITEM_PERCENT,
    ITEM_DIM,
    ITEM_STR,
    ITEM_FUNC,
    ITEM_SLASH,
    ITEM_OP,
};
// One component of a CSS value.
struct item {
    enum item_kind kind;
    union {
        // An identifier, or a dotted token name.
        struct slice ident;
        // `#rrggbb` and the like, without the `#`.
        struct slice hash;
        // A number.
        double number;
        // A percentage, as its number (`50%` is 50).
        double percent;
        // A dimension: a number and its unit (`12px`, `90deg`).
        struct {
            double value;
            struct slice unit;
        } dim;
        // A quoted string, unescaped.
        struct slice str;
        // A function: its lower-cased name, its comma-separated arguments, and its text
        // as written.
        struct {
            struct slice name;
            struct item_list_list args;
            struct slice text;
        } func;
        // `+`, `-` or `*` between calc operands.
        uint32_t op;
    };
};

struct css_reader {
    struct u8_list s;
    struct slice text;
    size_t i;
    // The functions and groups it is inside: never past `MAX_VALUE_DEPTH`.
    size_t depth;
};

enum edit_op_kind : uint8_t {
    EDIT_OP_SET_DIAL,
    EDIT_OP_SET_TOKEN,
    EDIT_OP_UNSET_TOKEN_WHEN,
    EDIT_OP_ADD_TOKEN,
    EDIT_OP_RENAME_TOKEN,
    EDIT_OP_REMOVE_TOKEN,
    EDIT_OP_SET_PARAM,
    EDIT_OP_UNSET_PARAM,
    EDIT_OP_ADD_AXIS_VALUE,
    EDIT_OP_REMOVE_AXIS_VALUE,
    EDIT_OP_ADD_AXIS,
    EDIT_OP_RESTORE,
};
// One operation (D13's table).
struct edit_op {
    enum edit_op_kind kind;
    union {
        // `set-dial name value`.
        struct {
            // The dial.
            struct slice name;
            // Its new value, CSS text.
            struct slice value;
        } set_dial;
        // `set-token name [when …] value`: the default, or one `when` line, added where
        // there is none.
        struct {
            // The token.
            struct slice name;
            // The `when` line's conditions (`axis`, `value`); none is the default.
            struct slice_slice_pair_list when;
            // The value, CSS text.
            struct slice value;
            // Where a new `when` line goes among the token's (by index); none is
            // after the last. An inverse names it.
            struct size_option at;
            // A new `when` line's trailing comment, as written (`// …`).
            struct slice_option comment;
        } set_token;
        // `unset-token-when name when…`: remove one `when` line.
        struct {
            // The token.
            struct slice name;
            // The line's conditions.
            struct slice_slice_pair_list when;
        } unset_token_when;
        // `add-token`: a new token, before `before` (else after the last).
        struct {
            // Its name.
            struct slice name;
            // Its kind, when written (`color`).
            struct slice_option kind;
            // Its default value.
            struct slice value;
            // Its metadata (`scheme=fixed`), as written.
            struct slice_list meta;
            // Its `when` lines: conditions, value, trailing comment.
            struct slice_slice_pair_list_slice_slice_option_triple_list whens;
            // Its line's trailing comment.
            struct slice_option comment;
            // The token it goes before; none is after the last.
            struct slice_option before;
        } add_token;
        // `rename-token from to`: the declaration and every use in the design.
        struct {
            // The name now.
            struct slice from;
            // The new name.
            struct slice to;
        } rename_token;
        // `remove-token name`, with its `when` lines.
        struct {
            // The token.
            struct slice name;
        } remove_token;
        // `set-param name [when …] value` (D15): the app's value of a component's param,
        // in the design's `params` block (made at the end when there is none), its line
        // or one `when` line of it. A `when` line needs the param's own line first.
        struct {
            // The param, by the name its line has (full or short).
            struct slice name;
            // The `when` line's conditions; none is the param's own line.
            struct slice_slice_pair_list when;
            // The value, a token's.
            struct slice value;
            // The name the param's line has now, when the write spells it `name`
            // instead (a library component's param, whose short spelling the build
            // refuses, written in full: LLP 1139 D8).
            struct slice_option respell;
        } set_param;
        // `unset-param name [when …]`: the param's line and its `when` lines (the
        // component's default applies again), or one `when` line; an emptied `params`
        // block goes with it.
        struct {
            // The param, by the name its line has.
            struct slice name;
            // The `when` line's conditions; none is the whole param.
            struct slice_slice_pair_list when;
            // As `set-param`'s: the line's name now, when the param's line, which a
            // `when` line's removal keeps, is spelled `name` instead.
            struct slice_option respell;
        } unset_param;
        // `add-axis-value axis value`, before `before` (else last).
        struct {
            // The axis.
            struct slice axis;
            // The value.
            struct slice value;
            // The value it goes before; none is last.
            struct slice_option before;
        } add_axis_value;
        // `remove-axis-value axis value`.
        struct {
            // The axis.
            struct slice axis;
            // The value.
            struct slice value;
        } remove_axis_value;
        // `add-axis name = a | b`: a new app axis, its first value the default, after the
        // axes there are (an `axes` block made after the header when there is none). An
        // importer proposes one for a theme class.
        struct {
            // The axis.
            struct slice name;
            // Its values, the first the default.
            struct slice_list values;
            // `under scheme=dark`.
            bool under_dark;
        } add_axis;
        // An inverse: lines `line` (1-based) to `line + remove - 1` replaced by `lines`,
        // as they were, and whether the text ends with a newline. Only `undo` takes it,
        // and a server takes it only as an inverse it issued for the file as it is:
        // `apply` refuses it.
        struct {
            // The first line replaced.
            uint32_t line;
            // How many lines are replaced.
            uint32_t remove;
            // The lines put back, each without its `\n` (a `\r` kept).
            struct slice_list lines;
            // Whether the text ends with a newline.
            bool newline;
        } restore;
    };
};

// A design's tokens by exact name and by the role a name spells, each the first (as
// `super::token_index_roles` finds them: the exact name, else the role).
struct batch_index {
    struct slice_size_map by_name;
    struct slice_size_map by_role;
};

// Why a value does not fold: a refusal's id and message.
struct fold_error {
    // Stable id (`forma-residual`, `forma-unknown-token` …).
    struct slice id;
    // What and why.
    struct slice message;
};

struct atom_f64_pair_list {
    struct atom_f64_pair *at;
    uint32_t count, room;
};

// A sum of terms, each an `Atom` times a coefficient, plus px.
struct residual {
    // Each term and its coefficient, in the order first written; none is 0.
    struct atom_f64_pair_list terms;
    // The px the terms are added to.
    double px;
};

enum measure_length_kind : uint8_t {
    MEASURE_LENGTH_PX,
    MEASURE_LENGTH_REM,
    MEASURE_LENGTH_EM,
    MEASURE_LENGTH_NAMED,
    MEASURE_LENGTH_BASE,
};
// A folded length, in the form the kernel reads back.
struct measure_length {
    enum measure_length_kind kind;
    union {
        // Pixels: a `px` value, or a function folded to px.
        double px;
        // Root font sizes.
        double rem;
        // The element's font sizes.
        double em;
        // A named length as written: a text style (`-exact-body`) or `-exact-hairline`,
        // which the kernel's relative side table reads, or a base name the design leaves
        // unset (stage 11 B).
        struct slice named;
        // An expression over base names the design leaves unset, each host's in its
        // column (D11, stage 12 B2).
        struct residual base;
    };
};

struct shadow_shadow_list {
    struct shadow_shadow *at;
    uint32_t count, room;
};

// A folded shadow row: `none`, or its shadows (one for a `text-shadow`).
struct shadows {
    // A `text-shadow`, rather than a `box-shadow`.
    bool text;
    // The shadows, the first on top; empty for `none`.
    struct shadow_shadow_list list;
};

// A folded type token: the longhands it writes, each as its row reads it.
struct typeface_type {
    // `italic`, when written (the kernel's `font-style` holds `normal` and `italic`).
    struct slice_option style;
    // The weight, 1 to 1000, when written.
    struct u16_option weight;
    // The size: px, `rem`, `em`, or a platform text style.
    struct measure_length size;
    // The line height as `line-height` reads it (a number, a length, `normal`), when written.
    struct slice_option leading;
    // The family stack, when written (`family`'s form).
    struct slice_option family;
};

enum fold_named_kind : uint8_t {
    FOLD_NAMED_COLOR,
    FOLD_NAMED_NUMBER,
    FOLD_NAMED_LENGTH,
    FOLD_NAMED_DURATION,
    FOLD_NAMED_EASING,
    FOLD_NAMED_SHADOW,
    FOLD_NAMED_TYPE,
    FOLD_NAMED_FAMILY,
    FOLD_NAMED_ROLE,
    FOLD_NAMED_UNKNOWN,
};
// What a name in a value is.
struct fold_named {
    enum fold_named_kind kind;
    union {
        // A token or colour dial's value.
        struct fold_folded color;
        // A number dial's or number token's value.
        double number;
        // A length dial's or length token's value, which no colour takes.
        struct measure_length length;
        // A duration token's milliseconds.
        double duration;
        // An easing token's text.
        struct slice easing;
        // A shadow token's value, which only a whole shadow value names.
        struct shadows shadow;
        // A type token's value, which only a whole type value names.
        struct typeface_type type;
        // A family token's stack.
        struct slice family;
        // A colour role no token overrides.
        struct slice role;
    };
};

struct fold_runtime_dial_option;
// The names a value may use, answered by the checker.
struct fold_names {
    void *self;
    bool (*named)(void *, struct slice, struct fold_named *out, struct fold_error *error);
    // Whether `name` is a base name the design leaves unset, which an expression keeps (LLP
    // 1121 D11, stage 12 B2).
    bool (*base)(void *, struct slice);
    // `name` as a dial a colour may follow. `Names::named` refuses one, so only a form that
    // keeps the dial open reads it.
    struct fold_runtime_dial_option (*runtime)(void *, struct slice);
    // The refusal of run-time dial `dial` where no form reads it; `mixed` where that is a
    // `color-mix()`.
    struct fold_error (*runtime_use)(void *, size_t, bool);
};

// What an edit is to.
enum what : uint8_t {
    // A token's default (`when` empty) or one `when` line.
    WHAT_TOKEN,
    // A value in the design's `params` block, or one of its `when` lines.
    WHAT_PARAM,
    // A dial's value.
    WHAT_DIAL,
    // An axis's values, as `a | b`, and `under scheme=dark` after two spaces when it has it.
    WHAT_AXIS,
    // Anything else declared: a token's or dial's kind, range or metadata, the design's name,
    // its exports, icons or components. Read, never reverted.
    WHAT_OTHER,
};

// One icon token, as declared.
struct icon_icon {
    // Its name.
    struct slice name;
    // The SF Symbol Apple draws.
    struct slice_option sf;
    // A Material Symbol's name: an annotation, which nothing resolves.
    struct slice_option material;
    // The SVG other hosts draw, relative to the `assets/` of the root whose file writes its
    // sources (the app's directory, or a package's root: LLP 1121 D11, stage 13).
    struct slice_option svg;
    // Where it was declared.
    uint32_t line;
    // The line its sources are written on: its own value's, or, for one naming another, that
    // one's (whose file its SVG is read beside).
    uint32_t written;
    // Its column.
    uint32_t col;
};

enum astryx_kind_kind : uint8_t {
    ASTRYX_KIND_COLOUR,
    ASTRYX_KIND_OTHER,
    ASTRYX_KIND_REPORTED,
};
// What Forma makes of an Astryx token.
struct astryx_kind {
    enum astryx_kind_kind kind;
    union {
        // A colour token, by these segments.
        struct slice_list colour;
        // Another kind, and the token's segments.
        struct {
            struct slice name;
            struct slice_list values;
        } other;
        // Not mapped: why.
        struct slice reported;
    };
};

struct forma_dtcg_scope_list {
    struct forma_dtcg_scope *at;
    uint32_t count, room;
};

enum forma_dtcg_scope_kind : uint8_t {
    FORMA_DTCG_SCOPE_BASE,
    FORMA_DTCG_SCOPE_SCHEME,
    FORMA_DTCG_SCOPE_AXIS,
    FORMA_DTCG_SCOPE_ALL,
};
// Where a layer applies.
struct forma_dtcg_scope {
    enum forma_dtcg_scope_kind kind;
    union {
        // One side of the scheme: `true` dark.
        bool scheme;
        // One value of a proposed axis.
        struct {
            struct slice name;
            struct slice value;
        } axis;
        // Every one of these at once (a Pencil entry's theme of several axes).
        struct forma_dtcg_scope_list all;
    };
};

// One token as a source declares it.
struct def {
    // Where it came from, for the report.
    struct slice file;
    struct slice path;
    struct slice_option ty;
    struct json value;
    // Why it cannot be mapped whatever its type (a Tokens Studio modifier).
    struct slice_option refused;
};

// A layer: the modes it is active in (any of them), and its tokens (indices into the defs).
struct layer {
    struct forma_dtcg_scope_list scopes;
    struct size_list defs;
};

struct def_list {
    struct def *at;
    uint32_t count, room;
};

struct layer_list {
    struct layer *at;
    uint32_t count, room;
};

// What the files make: every def, the layers in precedence order, the defs no layer uses (with
// why), and each axis and value's name as written, to refuse two that become one identifier.
struct dtcg_read {
    struct def_list defs;
    struct layer_list layers;
    struct size_slice_pair_list unused;
    struct slice_slice_option_pair_slice_set_map written;
    // Each axis and its values, in the order the source gives them (a theme group's, a
    // collection's modes by name, a modifier's default first): the first value the default.
    struct slice_slice_list_pair_list dims;
    // Names are flat (Pencil's): `a` and `a.b` are two tokens, no group.
    bool flat;
};

enum dtcg_kind_kind : uint8_t {
    DTCG_KIND_COLOUR,
    DTCG_KIND_OTHER,
    DTCG_KIND_REPORTED,
};
// What Forma makes of a `$type`.
struct dtcg_kind {
    enum dtcg_kind_kind kind;
    union {
        // Another kind, by the name `add-token` writes.
        struct slice other;
        struct slice reported;
    };
};

// Where a value sits: its key, its parent's key, the `type` of the object holding it and of the
// one holding that (a shadow's, for its `offset`), and whether it is inside a gradient (whose
// sizes and centres are fractions of the box) or a map of the author's own names.
struct pen_at {
    struct slice_option key;
    struct slice_option parent;
    struct slice_option holder;
    struct slice_option outer;
    bool gradient;
    bool opaque;
    // This object is a `descendants` map: its keys are node ids.
    bool ids;
};

// Each variable's token name, first seen first; a later variable whose name is taken collides
// with the first.
struct engine_names {
    // Variable → token.
    struct slice_slice_map names;
    // The variables with tokens, in order.
    struct slice_list order;
    // Variable → the variable whose token name it would have.
    struct slice_slice_map collided;
    // Variables that make no token but may be read through a reference (Tailwind's backing
    // variables): a reference to one is written as the colour it resolves to.
    struct slice_set aux;
};

// The read of the declarations: who wins each block, and what each block sees.
struct engine_read {
    struct slice_slice_slice_slice_option_bool_pair_list_tuple_list decls;
    struct slice_option_bool_pair_slice_pair_size_map winners;
    const struct engine_names *names;
    struct slice_option (*literal)(void *context, struct slice);
    void *literal_context;
    // Each variable's colour as a block sees it, once found, and how many links down its
    // chain the colour is.
    struct slice_option_bool_pair_slice_pair_slice_slice_pair_option_size_pair_map memo;
};

// The source's values, mapped and reported.
struct counted {
    // Every value the source declares.
    size_t source;
    // Those an operation (or an unchanged token) carries.
    size_t mapped;
    // Those in the unmapped report.
    size_t reported;
};

// One block's custom properties: the preludes enclosing it, outermost first (`@layer base`,
// `@media (prefers-color-scheme: dark)`, `:root`), and its own `--name: value` declarations in
// order.
struct block {
    // The preludes, outermost first; the last is the block's own selector.
    struct slice_list context;
    // Its custom properties.
    struct slice_slice_pair_list decls;
};

struct block_list {
    struct block *at;
    uint32_t count, room;
};

// What `body` has read so far: the blocks, the rules not read (each its prelude, offset and why),
// and the bytes of context the blocks copied.
struct reading {
    struct block_list out;
    struct slice_size_slice_triple_list deep;
    size_t copied;
};

// A design's tokens by name, as `edit::token_index` finds one: the first of that name, else the
// first spelling of the same role.
struct reach_index {
    struct slice_bool_pair_list roles;
    struct slice_size_map exact;
    struct slice_size_map by_role;
};

enum tailwind_kind_kind : uint8_t {
    TAILWIND_KIND_COLOUR,
    TAILWIND_KIND_OTHER,
    TAILWIND_KIND_REPORTED,
};
// What Forma makes of a variable by its namespace.
struct tailwind_kind {
    enum tailwind_kind_kind kind;
    union {
        // A colour token, by 1 or 2 borrowed segments under the prefix.
        struct {
            struct slice name;
            struct slice_option mode;
        } colour;
        // A token of another kind: the kind and 1 or 2 borrowed segments.
        struct {
            struct slice first;
            struct slice second;
            struct slice_option third;
        } other;
        // No Forma kind: why.
        struct slice reported;
    };
};

// One logical line: its indent in spaces, its text without the comment, and where it starts.
struct lex_line {
    size_t indent;
    struct slice text;
    uint32_t line;
    // The column of `text`'s first character, 1-based.
    uint32_t col;
};

// A refusal, at a line and column of the source.
struct forma_diagnostic {
    // Stable id (`forma-dial-inert`, `forma-under-light` …).
    struct slice id;
    // What and why.
    struct slice message;
    // The line, 1-based.
    uint32_t line;
    // The column, 1-based.
    uint32_t col;
};

// A colour role, as the kernel's schema lists it (LLP 1095 D2).
struct forma_role {
    // The schema's name: CSS's (`Canvas`) or Exact's (`secondary-label`).
    struct slice name;
    // A CSS system colour, written by its CSS name; else `-exact-<name>`.
    bool system;
    // The light and dark pair every host shows until it reports its own.
    struct slice_x2 fallback;
    // The web draws it in the nearest accent (`--exact-accent`): a token whose value is it is
    // written so on the JS target.
    bool accent;
};

struct forma_role_list {
    struct forma_role *at;
    uint32_t count, room;
};

// What a design is checked against: the schema's vocabulary, which the caller reads from
// `kernel/tables/schema.json`.
struct vocab {
    // The colour roles, in the schema's order.
    struct forma_role_list roles;
    // The named lengths the kernel reads, as a row writes them (a text style, `-exact-body`
    // or its WebKit alias; `-exact-hairline`); matched without case, as CSS matches keywords.
    struct slice_list named_lengths;
    // Each named length's px at the default root size (16), as text: what the DTCG export
    // writes a text style or the hairline as (and a base name, the caller's chosen column's:
    // Exact gives the neutral one's).
    struct slice_slice_pair_list sizes;
    // The base names the host resolves per platform (Exact's base scale, `space.md`; LLP 1121
    // stage 11 B), matched exactly. One the design leaves unset: a value naming it bare is a
    // named length, kept as written and never folded, so each host reads its own; a length's
    // `calc()`, `min()`, `max()` or `clamp()` over it is kept too, folded as far as it goes
    // (`Residual`, stage 12 B2), and so is a shadow's length over it (`ShadowLength`, stage
    // 12 B3); any other value over it is refused (`forma-base-expression`). One the design
    // sets is its token, as any.
    struct slice_list bases;
};

struct forma_syntax_axis_list {
    struct forma_syntax_axis *at;
    uint32_t count, room;
};

struct dial_list {
    struct dial *at;
    uint32_t count, room;
};

struct syntax_token_list {
    struct syntax_token *at;
    uint32_t count, room;
};

struct syntax_at_slice_list {
    struct syntax_at_slice *at;
    uint32_t count, room;
};

struct syntax_at_slice_list_option {
    bool some;
    struct syntax_at_slice_list value;
};

struct component_component_list {
    struct component_component *at;
    uint32_t count, room;
};

// A parsed design, before checking.
struct design {
    // The name after `forma`.
    struct slice name;
    // App axes, as declared (D5).
    struct forma_syntax_axis_list axes;
    // Dials, as declared (D4).
    struct dial_list dials;
    // Tokens, as declared (D3).
    struct syntax_token_list tokens;
    // The `exports` block, when there is one (D7's retention).
    struct syntax_at_slice_list_option exports;
    // Icon tokens, the `icons` block's (D10).
    struct syntax_token_list icons;
    // Components that aren't Contract, each with its params (D15).
    struct component_component_list components;
    // The app's values of its components' params, the `params` block's (D15): each named by a
    // param's full name (`post.contract#PostButton.radius`) or its short one
    // (`PostButton.radius`), with a token's value and `when` lines.
    struct syntax_token_list params;
    // Trailing comments by source line for history edits that recreate a row.
    struct u32_slice_map comments;
};

struct forma_check_checked_list {
    struct forma_check_checked *at;
    uint32_t count, room;
};

struct icon_icon_list {
    struct icon_icon *at;
    uint32_t count, room;
};

// A checked, folded design.
struct folding {
    // The design as parsed, but an icon naming another holds that one's `icon(…)` (a written
    // alias is the source's to say).
    struct design design;
    // Its tokens, in declaration order.
    struct forma_check_checked_list tokens;
    // Its icon tokens, in declaration order (D10).
    struct icon_icon_list icons;
    // How many full app tuples its axes make.
    size_t tuples;
    // What the author should know and the build does not refuse: a pair below WCAG's text
    // contrast (`forma-contrast`, D3); a type token in px (`forma-type-fixed`, D6).
    struct forma_diagnostic_list warnings;
    struct slice_x2_option_list fallbacks;
    struct slice_list dials;
};

enum forma_shown_kind : uint8_t {
    FORMA_SHOWN_FIXED,
    FORMA_SHOWN_DIAL,
};
// One side of a pair as a host shows it: its 8-bit sRGB clip, or the formula that gives one at
// each value of a run-time dial.
struct forma_shown {
    enum forma_shown_kind kind;
    union {
        struct f64_x4 fixed;
        struct fold_follow dial;
    };
};

// The value of a run-time dial where a pair is at its lowest, and at how many of its values the
// pair is below the text ratio.
struct over_range {
    size_t dial;
    double value;
    size_t below;
    size_t count;
};

struct over_range_option {
    bool some;
    struct over_range value;
};

// Where a pair is at its lowest, below the text ratio.
struct lowest {
    double ratio;
    size_t tuple;
    size_t side;
    bool residual;
    struct over_range_option range;
};

enum forma_measure_value_kind : uint8_t {
    FORMA_MEASURE_VALUE_INHERITED,
    FORMA_MEASURE_VALUE_COLOR,
    FORMA_MEASURE_VALUE_LENGTH,
    FORMA_MEASURE_VALUE_NUMBER,
    FORMA_MEASURE_VALUE_SHADOW,
    FORMA_MEASURE_VALUE_DURATION,
    FORMA_MEASURE_VALUE_EASING,
    FORMA_MEASURE_VALUE_TYPE,
    FORMA_MEASURE_VALUE_FAMILY,
};
// A folded token value, of any kind built.
struct forma_measure_value {
    enum forma_measure_value_kind kind;
    union {
        // No authored declaration: a direct read of an inherited dial.
        enum measure_kind inherited;
        // A colour.
        struct fold_folded color;
        // A length.
        struct measure_length length;
        // A number.
        double number;
        // A shadow row's value.
        struct shadows shadow;
        // A duration, in milliseconds.
        double duration;
        // An easing, as written.
        struct slice easing;
        // A type token's longhands.
        struct typeface_type type;
        // A family stack.
        struct slice family;
    };
};

enum measure_quantity_kind : uint8_t {
    MEASURE_QUANTITY_PX,
    MEASURE_QUANTITY_NUMBER,
    MEASURE_QUANTITY_BASE,
};
// A function's operand: px, a plain number, or a length over base names the design leaves unset.
struct measure_quantity {
    enum measure_quantity_kind kind;
    union {
        double px;
        double number;
        struct residual base;
    };
};

// A param as the design's folds take it: its token name, full name, kind and default (another
// param named by its token name).
struct forma_params_param {
    // `param.f3f9a01c2.PostButton.radius`.
    struct slice token;
    // `post.contract#PostButton.radius`.
    struct slice full;
    // Its kind as its component writes it (`length`, `icon`).
    struct slice kind;
    // Its default.
    struct slice default_;
    // Declared in the file being folded: read its current default from that design's
    // component block instead of the loaded default.
    bool from_design;
};

struct forma_params_param_list {
    struct forma_params_param *at;
    uint32_t count, room;
};

// The app's params and every component it has (its identity, with params or none): a short name
// is ambiguous where two components share a name.
struct forma_params_params {
    // Every param.
    struct forma_params_param_list list;
    // Every component's identity (`post.contract#PostButton`).
    struct slice_list components;
    // Tokens folded beside the design's own: its packages' (LLP 1121 D11), numbered as the
    // compiler numbers them. One the design defines is the design's, whole.
    struct syntax_token_list joined;
    // Icons folded beside the design's own: its packages' (stage 13), numbered as the
    // compiler numbers them. One the design defines is the design's, whole.
    struct syntax_token_list joined_icons;
};

// Why a name names no single param.
enum params_unnamed : uint8_t {
    // No param of the app is called that.
    PARAMS_UNNAMED_UNKNOWN,
    // A short name of a component name two components share, whichever of them has the param,
    // or neither.
    PARAMS_UNNAMED_AMBIGUOUS,
};

// `named` for many names at once: the params by full name and by short name (each the first), and
// how many components share each component name, made once (the checker's work in param counts: a
// scan per name was a square, a scan per param a cube). Owned, so a caller can keep it beside the
// `Params` it indexes.
struct params_index {
    struct slice_size_map full;
    struct slice_size_map short_;
    struct slice_size_map sharing;
};

struct residual_list {
    struct residual *at;
    uint32_t count, room;
};

enum atom_kind : uint8_t {
    ATOM_BASE,
    ATOM_MIN,
    ATOM_MAX,
    ATOM_CLAMP,
};
// What a term is.
struct atom {
    enum atom_kind kind;
    union {
        // A base name.
        struct slice base;
        // `min()` of these, at least one a residual and at most one px.
        struct residual_list min;
        // `max()` of these, likewise.
        struct residual_list max;
        // `clamp()`'s low, middle and high, one at least a residual.
        struct residual_x3 *clamp;
    };
};

// D7's retention: which of a design's tokens an app's plan keeps. The compiler keeps a token by
// `Retention::keeps` (and a synthetic token its rows write), and a transaction's class asks the
// same, so `propose` and the dev loops, which compare the plans' structures, agree.
struct retention {
    // The app can name a token outside its views (D12's bindings: a data module, a native
    // module): every token, bounded by `exports`.
    bool bindable;
    // A colour row's value is computed somewhere: any colour token may be named.
    bool computed;
    // A length or number row's value is computed and may be a string somewhere: any length or
    // number token may be named.
    bool computed_measure;
    // Every word the views' literals write, plus native-param references after
    // `Self::retain_native_params`, any of which may name a token.
    struct slice_set words;
    // Params declared by designs: roots read outside Contract views. Their closure is added
    // to `words` by `Self::retain_native_params`.
    struct slice_set native_params;
    // Every word a colour keyframe writes: a token (or a role's override) one names is folded
    // into the plan's `@keyframes`, so its value is structure, and an edit of it rebuilds.
    struct slice_set folded;
};

struct shadow_length_list {
    struct shadow_length *at;
    uint32_t count, room;
};

struct fold_folded_option {
    bool some;
    struct fold_folded value;
};

// One folded shadow.
struct shadow_shadow {
    // Inside the padding box (`box-shadow` only).
    bool inset;
    // Offset x, offset y, blur, spread: two to four of them.
    struct shadow_length_list lengths;
    // Its colour; `None` only in a `text-shadow` (`currentcolor`).
    struct fold_folded_option color;
};

enum shadow_length_kind : uint8_t {
    SHADOW_LENGTH_PX,
    SHADOW_LENGTH_BASE,
};
// One of a shadow's lengths: px, or over base names the design leaves unset, each host's in its
// column (stage 12 B3), as a length token's `Length::Base` is.
struct shadow_length {
    enum shadow_length_kind kind;
    union {
        // Pixels.
        double px;
        // Over base names: a bare one (`space.md`) or an expression.
        struct residual base;
    };
};

// Something with the place it was written.
struct syntax_at_unit {
    // Its line, 1-based.
    uint32_t line;
    // Its column, 1-based.
    uint32_t col;
};

// `dark-style = black | dim  under scheme=dark`.
struct forma_syntax_axis {
    // The axis.
    struct syntax_at_slice name;
    // Its values, the first the default.
    struct slice_list values;
    // `under scheme=dark`: it matters only where the host shows dark.
    bool under_dark;
};

// `accent: color = #1083fe`, `roundness: number = 1  in 0..2 step=0.1`.
struct dial {
    // The dial.
    struct syntax_at_slice name;
    // Its type.
    enum dial_kind kind;
    // Its default, as CSS text.
    struct syntax_at_slice value;
    // Its closed range, as written.
    struct slice_slice_pair_option range;
    // Editor metadata (`step=`, `label=` …), in order.
    struct slice_slice_pair_list meta;
    // `runtime`: an action can change the value while the app runs.
    bool runtime;
    // `persist`: the app keeps the value and opens with it.
    bool persist;
};

struct when_list {
    struct when *at;
    uint32_t count, room;
};

// `surface.page = light-dark(#fff, #000)` and its `when` lines.
struct syntax_token {
    // The name as written: dotted, or a role's spelling.
    struct syntax_at_slice name;
    // The kind written after `:`, when there is one.
    struct slice_option kind;
    // The value, as CSS text.
    struct syntax_at_slice value;
    // Its `when` lines, in order.
    struct when_list whens;
    // Metadata after the value (`scheme=fixed`, `label=…`), in order.
    struct slice_slice_pair_list meta;
};

// `when dark-style=dim: #161e27`.
struct when {
    // `axis=value` conditions, in order.
    struct slice_slice_pair_list conds;
    // The value, as CSS text.
    struct syntax_at_slice value;
    // Where the line starts.
    uint32_t line;
    // Its column.
    uint32_t col;
};

// A colour token's kind.
struct tokens_color {
    char unused;
};

// A length token's kind (stage 6 G): its points at the place.
struct tokens_length {
    char unused;
};

// A number token's kind (stage 6 G).
struct number {
    char unused;
};

// A type token's kind (stage 6 G): the `Font` it draws at the place.
struct tokens_type {
    char unused;
};

struct deeper_option {
    bool some;
    struct deeper value;
};

struct forma_diagnostic_option {
    bool some;
    struct forma_diagnostic value;
};

struct dial_value_list {
    struct dial_value *at;
    uint32_t count, room;
};

struct forma_check_checked_list_size_dial_value_list_triple {
    struct forma_check_checked_list first;
    size_t second;
    struct dial_value_list third;
};

struct atom_f64_pair {
    struct atom first;
    double second;
};

struct residual_x3 {
    struct residual at[3];
};

struct forma_diagnostic_list_measure_kind_list_pair {
    struct forma_diagnostic_list first;
    struct measure_kind_list second;
};

struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple_list {
    struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple *at;
    uint32_t count, room;
};

struct folding_forma_diagnostic_list_result {
    bool ok;
    union {
        struct folding value;
        struct forma_diagnostic_list error;
    };
};

struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple {
    struct design first;
    struct vocab second;
    bool third;
    struct folding_forma_diagnostic_list_result fourth;
};

struct fold_runtime_dial_option {
    bool some;
    struct fold_runtime_dial value;
};

struct item_list {
    struct item *at;
    uint32_t count, room;
};

struct item_list_option {
    bool some;
    struct item_list value;
};

struct color_fn_slot_x3 {
    struct color_fn_slot at[3];
};

struct mix_space_slice_x3_color_fn_slot_x3_triple {
    enum mix_space first;
    struct slice_x3 second;
    struct color_fn_slot_x3 third;
};

struct mix_space_slice_x3_color_fn_slot_x3_triple_option {
    bool some;
    struct mix_space_slice_x3_color_fn_slot_x3_triple value;
};

struct item_list_item_ref_pair {
    struct item_list first;
    const struct item *second;
};

struct component_component_option {
    bool some;
    struct component_component value;
};

struct lex_line_list {
    struct lex_line *at;
    uint32_t count, room;
};

struct fold_folded_ref_list {
    const struct fold_folded **at;
    uint32_t count, room;
};

struct half_list {
    struct half *at;
    uint32_t count, room;
};

struct icon_icon_list_forma_diagnostic_list_pair {
    struct icon_icon_list first;
    struct forma_diagnostic_list second;
};

struct lex_line_list_forma_diagnostic_list_pair {
    struct lex_line_list first;
    struct forma_diagnostic_list second;
};

struct measure_kind_option {
    bool some;
    enum measure_kind value;
};

struct measure_quantity_list {
    struct measure_quantity *at;
    uint32_t count, room;
};

struct shadow_length_option {
    bool some;
    struct shadow_length value;
};

struct forma_syntax_axis_option {
    bool some;
    struct forma_syntax_axis value;
};

struct dial_option {
    bool some;
    struct dial value;
};

struct forma_component_param_option {
    bool some;
    struct forma_component_param value;
};

struct syntax_token_option {
    bool some;
    struct syntax_token value;
};

struct when_option {
    bool some;
    struct when value;
};

struct folding_option {
    bool some;
    struct folding value;
};

struct f64_fold_error_result {
    bool ok;
    union {
        double value;
        struct fold_error error;
    };
};

struct f64_fold_error_result_option {
    bool some;
    struct f64_fold_error_result value;
};

struct measure_length_fold_error_result {
    bool ok;
    union {
        struct measure_length value;
        struct fold_error error;
    };
};

struct measure_length_fold_error_result_option {
    bool some;
    struct measure_length_fold_error_result value;
};

struct f64_over_range_option_pair {
    double first;
    struct over_range_option second;
};

struct f64_over_range_option_pair_option {
    bool some;
    struct f64_over_range_option_pair value;
};

struct size_dial_value_pair {
    size_t first;
    struct dial_value second;
};

struct forma_measure_value_option {
    bool some;
    struct forma_measure_value value;
};

struct forma_measure_value_option_option {
    bool some;
    struct forma_measure_value_option value;
};

struct item_ref_list {
    const struct item **at;
    uint32_t count, room;
};

struct running_dial_option {
    bool some;
    struct running_dial value;
};

struct size_forma_check_checked_pair_list {
    struct size_forma_check_checked_pair *at;
    uint32_t count, room;
};

struct size_forma_check_checked_pair {
    size_t first;
    struct forma_check_checked second;
};

struct forma_measure_value_fold_error_result {
    bool ok;
    union {
        struct forma_measure_value value;
        struct fold_error error;
    };
};

struct forma_measure_value_fold_error_result_option {
    bool some;
    struct forma_measure_value_fold_error_result value;
};

struct steps_option {
    bool some;
    struct steps value;
};

struct residual_option {
    bool some;
    struct residual value;
};

struct slice_measure_kind_option_pair_list {
    struct slice_measure_kind_option_pair *at;
    uint32_t count, room;
};

struct slice_measure_kind_option_pair {
    struct slice first;
    struct measure_kind_option second;
};

struct slice_measure_kind_slice_list_triple_list {
    struct slice_measure_kind_slice_list_triple *at;
    uint32_t count, room;
};

struct slice_measure_kind_slice_list_triple {
    struct slice first;
    enum measure_kind second;
    struct slice_list third;
};

struct retention_option {
    bool some;
    struct retention value;
};

struct slice_measure_kind_pair_list {
    struct slice_measure_kind_pair *at;
    uint32_t count, room;
};

struct slice_measure_kind_pair {
    struct slice first;
    enum measure_kind second;
};

struct measure_kind_slice_list_pair {
    enum measure_kind first;
    struct slice_list second;
};

struct measure_kind_slice_list_pair_option {
    bool some;
    struct measure_kind_slice_list_pair value;
};

struct slice_forma_check_checked_ref_map {
    struct slice_forma_check_checked_ref_map_entry *at;
    uint32_t count, room;
};

struct design_option {
    bool some;
    struct design value;
};

struct theme_scope_slice_measure_kind_pair_list_pair {
    struct theme_scope first;
    struct slice_measure_kind_pair_list second;
};

struct slice_syntax_token_ref_map {
    struct slice_syntax_token_ref_map_entry *at;
    uint32_t count, room;
};

struct slice_forma_measure_value_list_map {
    struct slice_forma_measure_value_list_map_entry *at;
    uint32_t count, room;
};

struct slice_size_dial_value_pair_map_entry {
    struct slice key;
    struct size_dial_value_pair value;
};

struct slice_forma_check_checked_ref_map_entry {
    struct slice key;
    const struct forma_check_checked *value;
};

struct slice_syntax_token_ref_map_entry {
    struct slice key;
    const struct syntax_token *value;
};

struct slice_forma_measure_value_list_map_entry {
    struct slice key;
    struct forma_measure_value_list value;
};

#include "support.h"

// ---- forma/src/bound.rs ------------------------------------------------------------------------

// One level deeper, for token `i`'s walk: a name followed or a function entered. Past
// `MAX_REFERENCE_DEPTH` it isn't (`deep` names `i`); a caller that enters leaves with `depth -=
// 1`.
bool bound_walk_enter(struct bound_walk *self, size_t i);
// The deepest a chain of tokens naming one another may go (the checker's own bound, beside a
// value's bytes and nesting): each name followed is a level of recursion, so a longer one is
// refused before it would overflow the stack (`forma-reference-depth`). Past the importers' own
// 256 links, so every chain they write folds.
enum : size_t { MAX_REFERENCE_DEPTH = 512 };
// The most axes a design declares (`forma-axes`): its tuples are capped at 64, but an axis of one
// value adds none, and every pass over a tuple's modes reads each axis.
enum : size_t { BOUND_MAX_AXES = 32 };
// The most `when` lines a token has (`forma-whens`): one per tuple at most is all a design needs.
enum : size_t { MAX_WHENS = 64 };
// Every value, name and word a design holds, past `css::over_limit` or a name's bytes: each
// refused where it is written, before aliasing, kind inference or any reader sees one (a token's,
// `when` line's, dial's, range end's, icon's, param's, component param's, metadata's, axis's or
// export's). The work is the design's text, once.
struct forma_diagnostic_list bound_preflight(const struct design *design);
// A chain of names past `MAX_REFERENCE_DEPTH`, the functions its values nest counted with it: its
// id and words.
struct slice_slice_pair bound_too_deep(void);
// The folds on this thread's stack now: each token followed (`Checker::value`) and each function
// folded (`measure::func`, `fold::func`), which compose (512 tokens each nesting 32 functions
// inside both bounds overflowed a 2 MB stack).
extern thread_local size_t BOUND_DEPTH;
void deeper_drop(struct deeper *self);
// A level more of the fold, if the bound has one left.
struct deeper_option bound_deeper(void);
// ---- forma/src/budget.rs -----------------------------------------------------------------------

extern thread_local uint64_t LEFT;
extern thread_local uint64_t BUDGET_LIMIT;
extern thread_local uint32_t BUDGET_DEPTH;
// ---- forma/src/check.rs ------------------------------------------------------------------------

// A design's tuples are capped (LLP 1121 D5).
enum : size_t { MAX_TUPLES = 64 };
// Role and token rows use ASCII case folding. Keep common names on the stack.
struct size_option check_lookup_size(struct slice_size_map rows, struct slice prefix, struct slice key);
// Role and token rows use ASCII case folding. Keep common names on the stack.
struct slice_slice_pair_option check_lookup_slice_slice_pair(struct slice_slice_slice_pair_map rows, struct slice prefix, struct slice key);
// Check `design` against the schema's vocabulary.
bool check(const struct design *design, const struct vocab *vocab, struct forma_check_checked_list_size_dial_value_list_triple *out, struct forma_diagnostic_list_measure_kind_list_pair *error);
// Note unset base name `name` on the token folding at its tuple (`Checked::by_tuple`), where it
// folds at one.
void check_checker_note_base(struct check_checker *self, struct slice name);
// Whether `t` is marked `scheme=fixed`, refusing the mark on a token whose value differs between
// the schemes in some tuple (a pair with two sides, a role or a platform colour, which follow the
// scheme) and any other `scheme=` word.
bool check_checker_scheme(struct check_checker *self, const struct syntax_token *t, struct forma_measure_value_list values);
struct forma_diagnostic_list check_checker_finish(struct check_checker self);
void check_checker_at_slice(struct check_checker *self, const struct syntax_at_slice *at, struct slice id, struct slice message);
void check_checker_at_unit(struct check_checker *self, const struct syntax_at_unit *at, struct slice id, struct slice message);
// The role a token's key overrides: its schema name and its row spelling.
// `-exact-secondary-label`, LLP 1095 D4's bare `secondary-label`, or a CSS system colour's name.
struct slice_slice_pair_option check_checker_role_key(const struct check_checker *self, struct slice key);
// Whether a token or dial may take `name`: not a CSS colour keyword, a CSS-wide keyword, or a
// word CSS's colour functions read.
bool check_checker_reserved(struct slice name);
struct size_option check_checker_axes(struct check_checker *self);
void check_checker_dials(struct check_checker *self);
// Every token's names; duplicates and reserved names refused.
void check_checker_declare(struct check_checker *self);
// Each token's kind: written, else inferred from its default value (§3), a lone name taking the
// kind of what it names; else a colour.
struct size_option check_checker_kinds(struct check_checker *self);
// Token `i`'s kind; `walk` holds the names followed to it, so a cycle (refused when it folds)
// ends as a colour, and each kind found, so a chain is followed once however many tokens read it,
// a cycle's too (its design is refused, and the walk's order is the build's and the check's
// alike: no 2^n over a cycle read twice a level). A chain past
// `crate::bound::MAX_REFERENCE_DEPTH` stops where it passes (`Walk::deep`).
enum measure_kind check_checker_kind_of(const struct check_checker *self, size_t i, struct bound_walk *walk);
// Whether a function's items hold a length: a dimension, or a name of a length token or dial, at
// any depth (each function a level of `crate::bound::MAX_REFERENCE_DEPTH`, as each name followed
// is).
bool check_checker_measures(const struct check_checker *self, struct item_ref_list items, size_t i, struct bound_walk *walk);
// A `when` names declared axes and values, each axis once.
void check_checker_whens(struct check_checker *self, const struct syntax_token *t);
// The value index of each axis in `tuple` (first axis slowest).
struct size_list check_checker_digits(const struct check_checker *self, size_t tuple);
bool check_checker_holds_at(const struct check_checker *self, struct slice_slice_pair cond, size_t tuple);
bool check_checker_under(const struct check_checker *self, struct slice axis);
// The `when` a tuple selects (the one naming the most axes among those that hold), skipping those
// that name an axis `under` when `base`. Two that hold and name as many are refused.
struct size_option check_checker_select(struct check_checker *self, const struct syntax_token *t, size_t tuple, bool base);
bool check_scheme_differs(struct forma_measure_value_list values);
// The same colour, whatever its form: `#ffffff` is `color(srgb 1 1 1)`.
bool check_same(struct half a, struct half b);
// `1.5` for a number dial, `12px` for a length one (`0` too), in px.
struct f64_option check_number(struct slice text, enum dial_kind kind);
bool check_literal_named(struct check_literal *self, struct slice name, struct fold_named *out, struct fold_error *error);
// ---- forma/src/check/fold_tokens.rs ------------------------------------------------------------

// Token `i`'s value for `tuple`, folded once; refusals reported.
struct forma_measure_value_option check_checker_value(struct check_checker *self, size_t i, size_t tuple);
struct size_option check_checker_alias(const struct check_checker *self, size_t i, struct slice value);
struct deeper_option check_checker_enter(struct check_checker *self, size_t i, size_t tuple);
// A value no tuple selects is still checked (folded at the first).
void check_checker_unselected(struct check_checker *self, size_t i);
// Which dials move which tokens (D4's completeness, the IR's per-token list): each dial set to
// other values, every token refolded, and a token that changes is moved by it. A dial read only
// where nothing shows (a discarded `light-dark()` side) moves nothing.
void check_checker_influence(struct check_checker *self, size_t tuples);
// A token's value at `tuple`, folded as its kind.
struct forma_measure_value_option check_checker_fold_kind(struct check_checker *self, size_t tuple, const struct syntax_at_slice *value, enum measure_kind kind);
void check_checker_note_bases(struct check_checker *self, const struct forma_measure_value *v);
// A value under a `when` naming an axis `under scheme=dark` (D5): the light side is the value's
// without such axes, the dark side the `when`'s.
struct fold_folded_option check_checker_under_value(struct check_checker *self, size_t i, size_t tuple, size_t w, struct size_option base);
void check_checker_completeness(struct check_checker *self);
void check_checker_exports(struct check_checker *self);
// ---- forma/src/check/inherit.rs ----------------------------------------------------------------

struct fold_error inherit_computed(struct slice name);
struct forma_measure_value_option_option check_checker_inherited_value(struct check_checker *self, size_t tuple, const struct syntax_at_slice *value, enum measure_kind kind);
// ---- forma/src/check/pairs.rs ------------------------------------------------------------------

// What `t` (token `i`) says it is drawn on (`pair=`, comma-separated, once or more): each a
// colour token or a role, and never `t` itself (`forma-pair`). Every token is a colour today, so
// a token is one.
struct slice_list check_checker_pairs(struct check_checker *self, size_t i, const struct syntax_token *t);
// ---- forma/src/check/runtime.rs ----------------------------------------------------------------

// The refusal of all of it.
#define RUNTIME_ID TEXT("forma-dial-runtime")
// The most values a dial that changes while the app runs may have: the contrast check looks at
// each.
enum : size_t { RUNTIME_MAX_VALUES = 1000 };
// Those of a dial the checker passed.
struct steps_option steps_of(const struct dial *d);
struct f64_list steps_iter(struct steps self);
// The default, the range and the step of a dial that changes while the app runs; none where the
// checker refuses its line.
struct running_dial_option dial_while_running(const struct dial *self);
struct f64_option runtime_step(const struct dial *d);
// `steps` as a count, when it is one but for a decimal step's rounding.
struct f64_option runtime_whole(double steps);
// Why `d`'s line cannot be a run-time dial's, if it cannot.
struct forma_diagnostic_option runtime_refusal(const struct dial *d);
// `` `accent.fill` reads `hue` and `tint` ``, and why it may not.
struct slice runtime_two(struct slice token, struct slice a, struct slice b);
// `name` as a run-time dial, noted as read by the token folding.
struct fold_runtime_dial_option check_checker_runtime_dial(struct check_checker *self, struct slice name);
// The refusal of what the token folding does with run-time dial `dial`: a `color-mix()` where
// `mixed`.
struct fold_error check_checker_runtime_use(const struct check_checker *self, size_t dial, bool mixed);
// Note the run-time dials `value` of token `i` follows.
void check_checker_follow(struct check_checker *self, size_t i, const struct forma_measure_value *value);
// A token follows one run-time dial, and none when it replaces a role.
void check_checker_followed(struct check_checker *self, size_t i, struct slice_option role);
// A token and what it is drawn on follow one run-time dial between them.
void check_checker_paired(struct check_checker *self, struct size_forma_check_checked_pair_list tokens);
// ---- forma/src/check/scope.rs ------------------------------------------------------------------

struct forma_measure_value_fold_error_result_option forma_scope_scope_declared(struct forma_scope_scope *self, struct slice name);
bool forma_scope_scope_base(struct forma_scope_scope *self, struct slice name);
struct fold_runtime_dial_option forma_scope_scope_runtime(struct forma_scope_scope *self, struct slice name);
struct fold_error forma_scope_scope_runtime_use(const struct forma_scope_scope *self, size_t dial, bool mixed);
bool forma_scope_scope_named(struct forma_scope_scope *self, struct slice name, struct fold_named *out, struct fold_error *error);
void check_checker_note_token(struct check_checker *self, size_t j);
// ---- forma/src/checked.rs ----------------------------------------------------------------------

// The most designs kept.
enum : size_t { CHECKED_KEPT = 4 };
extern thread_local struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple_list CHECKED_CHECKED;
// ---- forma/src/color_fn.rs ---------------------------------------------------------------------

struct fold_error color_fn_syntax(struct slice message);
extern const struct channels NO_CHANNELS;
struct f64_fold_error_result_option channels_get(const struct channels *self, struct slice word);
bool color_fn_is_math(struct slice f);
bool color_fn_finite_components(struct f64_list values, struct fold_error *error);
// One component, typed for its slot, as a number (degrees for a hue, a percentage's number for a
// percentage slot).
bool color_fn_component(const struct item *item, struct color_fn_slot slot, const struct channels *ch, struct fold_names *names, double *out, struct fold_error *error);
// One operand, typed; a percentage stays one until its slot resolves it (CSS Values 4 §10.9), so
// `calc(10 + 50%)` is a sum of two types.
bool color_fn_operand(const struct item *item, const struct channels *ch, struct fold_names *names, struct color_fn_num *out, struct fold_error *error);
// `calc()`, `min()`, `max()`, `clamp()` or a group.
bool color_fn_math(struct slice f, struct item_list_list args, const struct channels *ch, struct fold_names *names, struct color_fn_num *out, struct fold_error *error);
// Terms joined by `+` and `-`, each factors joined by `*` and `/`: a sum takes one type, a
// product a number on one side, a quotient a number below.
bool color_fn_sum(struct item_list items, const struct channels *ch, struct fold_names *names, struct color_fn_num *out, struct fold_error *error);
struct color_fn_num color_fn_scale(struct color_fn_num n, double by);
// A function's space, its channel keywords and slots, and whether its channels are 0–255
// (`rgb()`).
struct mix_space_slice_x3_color_fn_slot_x3_triple_option color_fn_spec(struct slice name);
// `color()`'s space after its leading identifier.
struct mix_space_slice_x3_pair_option color_fn_color_space(struct slice id);
// A colour in `space`'s components; in its own space, as it is.
struct f64_x3 color_fn_components(struct wide w, enum mix_space space);
// Whether `w` is written in `space`'s components (an `hsl()` colour in `hsl`), so taken as it is.
bool color_fn_in_own_space(struct wide w, enum mix_space space);
// Components in `space` as a colour, hsl and hwb as sRGB. A relative colour's components stay
// unclamped, so a fold over it starts from them (CSS Color 5 §4); the kernel clamps what it shows
// when it parses them.
bool color_fn_wide_from(enum mix_space space, struct f64_x3 c, double alpha, struct half *out, struct fold_error *error);
// The three channels and the alpha of a space-separated component list.
bool color_fn_channels(struct item_list items, struct slice text, struct item_list_item_ref_pair *out, struct fold_error *error);
// `rgb(…)`, `hsl(…)`, `oklch(…)`, `color(<space> …)`: each component typed for its slot (dials
// and `calc()` put in), then read by `exact_color` from its numbers as the kernel reads the
// literal. A legacy result keeps its unquantised sRGB for a further fold.
bool color_fn_absolute(struct slice name, struct item_list_list args, struct slice text, struct fold_names *names, struct fold_folded *out, struct fold_error *error);
// `rgb(from X r g b / alpha)`, `oklch(from X l c h)`, `color(from X display-p3 r g b)` … (CSS
// Color 5 §4): X's channels in the function's space (0–255 for `rgb()`), each component typed for
// its slot. The result is `Wide` (LLP 1121 D7).
bool color_fn_relative(struct slice name, struct item_list_list args, struct slice text, struct fold_names *names, struct fold_folded *out, struct fold_error *error);
// A Rec. 2100 space `color()` names, which no interpolation method does.
struct space_option color_fn_hdr_space(struct slice id);
// `color-mix([in <space>,] a [p], b [q], …)` (CSS Color 5 §2): the method is optional (oklab);
// one or more colours, their percentages normalised (an omitted one takes an equal share of what
// is left, a sum over 100% scales down, a sum under it is an alpha multiplier, 0% throughout an
// equal mix at alpha 0), interpolated premultiplied in the mix's space from each colour's exact
// components, one after another; the result is `Wide` in that space even in sRGB (LLP 1121 D7).
bool color_fn_mix(struct item_list_list args, struct slice text, struct fold_names *names, struct fold_folded *out, struct fold_error *error);
struct size_option color_fn_polar(enum mix_space space);
struct color_fn_end color_fn_end(struct wide w, enum mix_space space);
// One interpolation between two ends (CSS Color 4 §12): premultiplied in `how`'s space, a
// powerless hue taking the other's, the hue going round by its method. The result's hue is
// powerless only where both ends' were, so a running n-ary mix keeps the hue it has.
struct color_fn_end color_fn_step(struct color_fn_end a, struct color_fn_end b, double t, struct interpolation how);
// ---- forma/src/color_fn/dial.rs ----------------------------------------------------------------

// The run-time dial an item names, at any depth.
struct fold_runtime_dial_option dial_named(const struct item *item, struct fold_names *names);
bool dial_form_is_dial(struct dial_form *self, const struct item *item);
bool dial_form_follows(struct dial_form *self, struct item_list items);
// A sum of constants, as a number.
bool dial_form_constant(struct dial_form *self, struct item_list items, struct f64_option *out, struct fold_error *error);
// The constant beside an operator that binds it to what follows the dial. A further term would be
// of the whole sum, not of this constant.
bool dial_form_term(struct dial_form *self, struct item_list items, struct f64_option *out, struct fold_error *error);
// `hue + 60` or `hue - 60`: what is added to the dial.
bool dial_form_moved(struct dial_form *self, struct item_list items, struct f64_option *out, struct fold_error *error);
// `hue`, `calc(hue + 60)` or `calc(hue - 60)`.
bool dial_form_hue(struct dial_form *self, const struct item *item, struct f64_option *out, struct fold_error *error);
// `calc(c0 + c1 * pow(max(0, cos((hue - peak) * 1deg)), n))`, as `c0`, `c1`, `peak` and `n`;
// `pow(…, 1)` may be left out.
bool dial_form_lobe(struct dial_form *self, const struct item *item, struct f64_f64_f64_u8_tuple_option *out, struct fold_error *error);
// `oklch(L C H)` or `oklch(L C H / A)`.
bool dial_form_oklch(struct dial_form *self, struct item_list_list args, struct slice text, struct formula_option *out, struct fold_error *error);
// The items of `f(…)` with one argument.
struct item_list_option dial_one(const struct item *item, struct slice f);
// The formula of these numbers, clamped as CSS clamps them; none when its chroma would go below
// 0.
struct formula_option dial_formula(double l, double a, struct f64_f64_f64_u8_tuple arg2, double k);
// An `oklch()` over run-time dial `dial`.
bool color_fn_dial_oklch(struct fold_runtime_dial dial, struct item_list_list args, struct slice text, struct fold_names *names, struct fold_folded *out, struct fold_error *error);
// ---- forma/src/component.rs --------------------------------------------------------------------

struct forma_diagnostic component_refused(const struct lex_line *l, struct slice message);
// A `component` block: `head` its line, `body` the lines under it; `known` the components above
// it in the file.
struct component_component_option component_block(const struct lex_line *head, struct lex_line_list body, struct component_component_list known, struct forma_diagnostic_list *errors);
// ---- forma/src/css.rs --------------------------------------------------------------------------

// The most a value's text may be, in bytes (the design checker's own bound: every value the build
// reads is far shorter, and one a paired client writes can't make the checker's work grow past
// it).
enum : size_t { CSS_MAX_VALUE_BYTES = 4096 };
// The deepest a value may nest functions and calc groups: the reader recurses once a level, so a
// deeper one is refused before it would overflow the stack.
enum : size_t { CSS_MAX_VALUE_DEPTH = 32 };
// `what` (a name, a kind, a metadata word: text no reader nests) past `MAX_VALUE_BYTES`: the
// bound's id and words, never the text. The wire (`edit::valid`) and a design on disk
// (`bound::preflight`) say it alike.
struct slice_slice_pair_option css_over_bytes(struct slice what, struct slice text);
// A value past `MAX_VALUE_BYTES` or `MAX_VALUE_DEPTH`: its id and words, which never echo the
// value (it may be a megabyte).
struct slice_slice_pair_option css_over_limit(struct slice text);
// The id of a value `parse` refused: the checker's bound's, else `forma-syntax`.
struct slice css_refusal_id(struct slice text, struct slice why);
// Whether a value is one unadorned identifier, including a dotted token name.
bool css_is_single_ident(struct slice text);
// Read `text` as space-separated items, or say why it is not a value. A value past the checker's
// bounds (`over_limit`) is refused before it is read.
bool css_parse(struct slice text, struct item_list *out, struct slice *error);
// `parse` of a part of a value already `depth` functions deep (a platform colour's fallback), the
// reader counting on from there.
bool css_parse_at(struct slice text, size_t depth, struct item_list *out, struct slice *error);
struct u8_option css_reader_peek(const struct css_reader *self, size_t at);
// Items up to `,` or `)` inside a function, or the end at top level.
bool css_reader_items(struct css_reader *self, bool nested, struct item_list *out, struct slice *error);
bool css_reader_item(struct css_reader *self, struct item *out, struct slice *error);
bool css_reader_number(struct css_reader *self, struct item *out, struct slice *error);
// `name(` at `self.i`, through its `)`.
bool css_reader_call(struct css_reader *self, size_t start, struct slice name, struct item *out, struct slice *error);
// `-exact-platform-color(ios <name>, …, <fallback>)`: the platform names are the kernel's text
// (`named:My Asset` included), kept as written; only the fallback is CSS value text.
bool css_reader_platform(struct css_reader *self, size_t start, struct slice name, struct item *out, struct slice *error);
// ---- forma/src/edit.rs -------------------------------------------------------------------------

// Words relative colours, `color()` and `color-mix()` read (channels, spaces, hue methods), which
// a rename never touches.
extern const struct slice_list EDIT_KEYWORDS;
// ---- forma/src/export.rs -----------------------------------------------------------------------

// The header's `export`: what the document is, for the importer.
#define EXPORT_MARK TEXT("forma-dtcg/1")
// ---- forma/src/fold.rs -------------------------------------------------------------------------

struct fold_follow fold_follow_new(struct formula formula, struct fold_runtime_dial dial);
bool fold_fail(struct slice id, struct slice message, struct fold_error *error);
// An 8-bit legacy colour, exact as it is.
struct half half_legacy(struct rgba8 c);
// As a colour in its own space; a legacy colour in `srgb`, unquantised.
struct wide half_wide(struct half self);
// The text the kernel reads back to this form: `#rrggbbaa` for a legacy colour, as `style::wide`
// writes a legacy half; else CSS's serialisation.
struct slice half_css(struct half self);
// `Half::css`, with a colour that follows a dial as the canonical text of its formula; `dial`
// gives a dial's name.
struct slice half_formula(struct half self, struct slice (*dial)(void *context, size_t), void *context);
// The 8-bit sRGB clip, as a fallback.
struct slice half_clip(struct half self);
struct rgba8 half_clipped(struct half self);
struct slice fold_hex(struct rgba8 c);
// The side a scheme shows, or the host value that stops a fold.
bool fold_folded_side(const struct fold_folded *self, bool dark, struct half *out, const struct fold_host **error);
// The text the plan carries, which the kernel parses to the form.
struct slice fold_folded_css(const struct fold_folded *self);
// `Folded::css`, with each side that follows a run-time dial as the canonical text of its
// formula; `dial` gives a dial's name.
struct slice fold_folded_formula(const struct fold_folded *self, struct slice (*dial)(void *context, size_t), void *context);
struct slice fold_folded_text(const struct fold_folded *self, struct slice (*half)(void *context, struct half), void *context);
// The run-time dials its sides follow, by their places in the design.
struct size_list fold_folded_follows(const struct fold_folded *self);
// Refused where it follows a run-time dial: what reads it takes a colour that is known at build.
bool fold_folded_fixed(const struct fold_folded *self, struct fold_names *names, struct fold_error *error);
struct slice fold_host_text(const struct fold_host *self);
// `f` of each side, as one colour when the inputs are, else a pair.
bool fold_per_side(struct fold_folded_ref_list inputs, struct slice what, bool (*f)(void *context, struct half_list, struct half *out, struct fold_error *error), void *context, struct fold_folded *out, struct fold_error *error);
// Fold a whole value as a colour.
bool fold_color(struct item_list items, struct fold_names *names, struct fold_folded *out, struct fold_error *error);
bool fold_color_item(const struct item *item, struct fold_names *names, struct fold_folded *out, struct fold_error *error);
bool fold_ident(struct slice name, struct fold_names *names, struct fold_folded *out, struct fold_error *error);
bool fold_func(struct slice name, struct item_list_list args, struct slice text, struct fold_names *names, struct fold_folded *out, struct fold_error *error);
// `-exact-platform-color(ios <name>, macos <name>, web <name>, <fallback>)` (LLP 1095 D3), as the
// kernel reads it: each platform once, and a fallback that is a legacy colour or a pair of them,
// which may name tokens and is folded here.
bool fold_platform(struct item_list_list args, struct slice text, struct fold_names *names, struct fold_folded *out, struct fold_error *error);
// The kernel's rule for an iOS or macOS colour name (`roles::native_name_ok`): a class property
// ending `Color`, or `named:` and an asset catalogue name.
bool fold_native_name_ok(struct slice name);
// CSS Color 5's `contrast-color()`: white or black, whichever contrasts more with the colour
// (WCAG 2), white on a tie.
struct rgba8 fold_contrast(struct half h);
// ---- forma/src/icon.rs -------------------------------------------------------------------------

// The `icon(…)` value's sources, or why it is no icon.
bool icon_sources(struct slice value, struct slice_option_x3 *out, struct slice *error);
// A `theme` token that is an icon, which belongs under `icons`.
bool icon_misplaced(const struct syntax_token *t);
// Each icon whose value names another icon takes that one's sources, to a fixed point: the icons
// block folds only literals. One naming no icon, an icon whose sources don't read (its own error
// says why), or in a cycle, keeps its name, which `check` refuses.
void icon_aliased(struct syntax_token_list *icons);
// Check the `icons` block: each an `icon(…)` with one value, its name unique among the design's
// tokens and icons.
struct icon_icon_list_forma_diagnostic_list_pair icon_check(struct syntax_token_list icons, struct syntax_token_list tokens);
// ---- forma/src/import/dtcg/pen.rs --------------------------------------------------------------

// A pixel property's per-side or per-corner members (`strokeWidth: {top, …}`).
extern const struct slice_list PEN_SIDES;
// A variable's name, at most: Pencil's are short, and a report says one in every message about
// it.
enum : size_t { PEN_NAME = 128 };
// The axes, and values of one, a file may declare.
enum : size_t { PEN_AXES = 16 };
// A file name as a report's block says it, at most.
enum : size_t { PEN_LABEL = 120 };
// ---- forma/src/import/engine.rs ----------------------------------------------------------------

// How many references a colour may be followed through, as the DTCG importer allows: past it, the
// variable makes no token.
enum : size_t { ENGINE_LINKS = 256 };
// ---- forma/src/import/mod.rs -------------------------------------------------------------------

// The longest custom property name, and value or prelude, read: past them a declaration or a rule
// is reported, not copied about (no real one is near them).
enum : size_t { IMPORT_NAME = 256 };
// ---- forma/src/import/tailwind.rs --------------------------------------------------------------

// A variable in none of the namespaces Forma's mapping names.
#define TAILWIND_UNNAMED TEXT("a namespace Forma's Tailwind mapping does not name")
// ---- forma/src/ir.rs ---------------------------------------------------------------------------

struct slice ir_dial_text(const struct dial_value *v);
// ---- forma/src/lex.rs --------------------------------------------------------------------------

struct lex_line_list_forma_diagnostic_list_pair lex_lines_with_comments(struct slice src, void (*on_comment)(void *context, uint32_t, struct slice), void *context);
// Rewrite whole names outside strings, hex colours and function names.
struct slice lex_rewrite_names(struct slice text, struct slice_option (*named)(void *context, struct slice), void *context);
// A raw line's code and its comment (from `//`, as written), split where `strip_comment` cuts it.
struct slice_slice_option_pair lex_split_comment(struct slice raw);
// Split `text` at the first top-level `sep` (outside parentheses and strings).
struct slice_slice_pair_option lex_split_top(struct slice text, uint32_t sep);
// The byte offsets of each top-level word of `text` (separated by spaces outside parentheses and
// strings).
struct size_slice_pair_list lex_words(struct slice text);
// `a = b` as `a=b`: Contract's `=` is its own token, so spaces around it say nothing.
struct slice lex_tight_equals(struct slice text);
// A Contract string's contents (`contract/syntax/src/lexer.rs`): quotes off and `\n`, `\t`, `\"`,
// `\\`, `` \` `` and `\$` decoded; another escape is refused.
bool lex_unquote(struct slice s, struct slice *out, struct slice *error);
// An identifier as Contract writes one: a letter or `_` first, then letters, digits, `_` and `-`.
bool lex_is_ident(struct slice s);
// A token name: identifiers joined by `.`.
bool lex_is_name(struct slice s);
// ---- forma/src/lib.rs --------------------------------------------------------------------------

struct forma_diagnostic forma_diagnostic_new(struct slice id, struct slice message, uint32_t line, uint32_t col);
// `words` within `MAX_WORDS`: a diagnostic's, or a refusal's a caller words itself (the wire's).
struct slice forma_bounded_words(struct slice words);
struct slice_option forma_exact_role(struct slice row);
bool forma_role_matches_row(const struct forma_role *self, struct slice row);
// `Vocab::named_lengths` from the schema's text styles (each name and its WebKit alias, `title-1`
// for `title1` too, as the kernel reads them) and its named lengths (`hairline`), each
// `-exact-<name>`.
struct slice_list vocab_named_lengths(struct slice_slice_pair_list text_styles, struct slice_list lengths);
// Whether `text` is within the design checker's bounds on a value (its bytes and nesting): a
// caller that rewrites values before the check (the compiler's profile colours) leaves one past
// them as written, so the check refuses it in the same words the design server's does.
bool forma_within_bounds(struct slice text);
// Parse, check and fold a `.forma` source.
bool forma_check(struct slice src, const struct vocab *vocab, struct folding *out, struct forma_diagnostic_list *error);
// Check and fold a design already parsed, or built by a caller: the compiler's inline `theme`
// (LLP 1095 D4) and its synthetic tokens (D3).
bool forma_check_design(struct design design, const struct vocab *vocab, struct folding *out, struct forma_diagnostic_list *error);
// WCAG 2's text ratio, below which a declared pair is warned of.
#define TEXT_CONTRAST 4.5
struct f64_x4 forma_half_rgba(struct half h);
struct f64_x4 forma_rgba(struct rgba8 c);
struct f64_x4_option forma_hex_rgba(struct slice hex);
struct f64_option forma_ratio_rgba(struct f64_x4 f, struct f64_x4 b);
// Each declared pair (`pair=`, D3) whose colours, in some tuple and scheme, fall below 4.5:1: one
// warning a pair, at its lowest, naming the tuple, the scheme and the ratio. A residual side (a
// role, a platform colour) is read at its fallback, and the warning says so; a background that is
// not opaque has no one ratio, and is passed over. A pair that follows a run-time dial is read at
// each of the dial's values, and the warning names the one where it is lowest.
struct forma_diagnostic_list forma_contrast(const struct design *design, struct forma_check_checked_list tokens, size_t tuples, const struct vocab *vocab);
struct forma_shown forma_shown_of(struct half h);
struct size_option forma_shown_dial(struct forma_shown self);
struct f64_x4 forma_shown_at(struct forma_shown self, double v);
// Tuple `tuple`'s modes off their defaults, `axis=value`, the first axis most significant.
struct slice forma_modes_of(const struct design *design, size_t tuple);
// The lowest contrast white text has over the colour of the token that overrides `role` (by the
// schema's name), over the tuples and both schemes, and whether it falls in dark: what a filled
// button's white label reads at on `AccentColor` (LLP 1116.019 D3). None when no token overrides
// the role or its colour is the host's.
struct f64_bool_pair_option forma_white_over(struct forma_check_checked_list tokens, struct slice role);
// Minimum contrast for a prominent control's white label (LLP 1116.019 D3).
#define LABEL_CONTRAST 3.0
struct f64_bool_pair_option forma_white_over_token(const struct forma_check_checked *t);
// The lowest contrast of `AccentColor` as a link's text on the page, and whether it falls in
// dark. The page is the design's `Canvas` or `-exact-background`, else the web's own. An accent
// of one colour on a page the design gives no second side is read in light alone, since its app
// may have no dark page. None when no token overrides the accent.
struct f64_bool_pair_option forma_accent_as_text(struct forma_check_checked_list tokens);
// Whether an `exports` line (D7) names token `name`, which overrides `role` if it does: its name,
// or the role in any spelling a row may write (`canvastext`, `secondary-label` for
// `-exact-secondary-label`).
bool forma_exports_names(struct slice line, struct slice name, struct slice_option role);
// A value's fallback pair (D7): light and dark, roles at theirs.
struct slice_x2_option forma_fallback(const struct fold_folded *value, const struct vocab *vocab);
// ---- forma/src/measure.rs ----------------------------------------------------------------------

// The name the grammar, the IR and the plan write.
struct slice measure_kind_name(enum measure_kind self);
// The kind a grammar name names, of those built.
struct measure_kind_option measure_kind_parse(struct slice name);
// The text the plan carries.
struct slice measure_length_css(const struct measure_length *self);
// Its kind.
enum measure_kind forma_measure_value_kind(const struct forma_measure_value *self);
// The text the plan carries, which the kernel parses to the form.
struct slice forma_measure_value_css(const struct forma_measure_value *self);
// The colour, when it is one.
const struct fold_folded *forma_measure_value_color(const struct forma_measure_value *self);
// A number as CSS writes it: its shortest decimal, with no exponent, and `-0` as `0`.
struct slice measure_num(double n);
// The kind a value's text makes it, where the text says (§3: "a kind is inferred from the value
// where it can be"): a dimension, a named length or a function over dimensions is a length, a
// number or a function over numbers a number; `None` otherwise (a colour, or a name to follow).
struct measure_kind_option measure_inferred(struct item_list items, bool (*named)(void *context, struct slice), void *context);
// Fold a whole value as a length.
bool measure_length(struct item_list items, struct fold_names *names, bool (*named)(void *context, struct slice), void *context, struct measure_length *out, struct fold_error *error);
// Fold a whole value as a number.
bool measure_number(struct item_list items, struct fold_names *names, double *out, struct fold_error *error);
bool measure_quantity_length(const struct measure_quantity *self);
// A length as a residual, px as one with no base.
struct residual_option measure_quantity_residual(struct measure_quantity self);
// A residual as a quantity: px when no base is left in it.
struct measure_quantity measure_based(struct residual r);
bool measure_func(struct slice f, struct item_list_list args, struct slice text, struct fold_names *names, struct measure_quantity *out, struct fold_error *error);
// `q`, or the refusal when it is a length over base names past `MAX_RESIDUAL_ATOMS`.
bool measure_bounded(struct measure_quantity q, struct measure_quantity *out, struct fold_error *error);
// A length over base names past `MAX_RESIDUAL_ATOMS`, said without its size: it is refused as it
// passes the bound, before it is all built.
bool measure_too_large(struct measure_quantity *out, struct fold_error *error);
struct measure_quantity measure_with(const struct measure_quantity *q, double n);
// `a + b - c …`, each term a product.
bool measure_sum(struct item_list items, struct slice text, struct fold_names *names, struct measure_quantity *out, struct fold_error *error);
// `q`, or the refusal when it doesn't fold to a finite value.
bool measure_finite(struct measure_quantity q, struct slice text, struct measure_quantity *out, struct fold_error *error);
// `a * b / c …`: at most one side of each a length, except that a px length over another is their
// ratio, a number.
bool measure_product(struct item_list items, struct slice text, struct fold_names *names, struct measure_quantity *out, struct fold_error *error);
bool measure_operand(const struct item *item, struct slice text, struct fold_names *names, struct measure_quantity *out, struct fold_error *error);
// ---- forma/src/motion.rs -----------------------------------------------------------------------

struct slice_option motion_keyword(struct slice name);
// The easing functions (`motion/src/parse.rs`'s `EASING_FUNCTIONS`).
extern const struct slice_list MOTION_FUNCTIONS;
// Whether a value reads as a duration or an easing, so its kind is inferred: a time, an easing
// keyword, an easing function.
struct measure_kind_option motion_inferred(struct item_list items);
// Whether `transition` reads as the motion crate reads a transition, and its timing is one the
// sampler takes.
bool motion_reads(struct slice transition);
// Fold a whole value as a duration: milliseconds, one a transition takes.
bool motion_duration(struct item_list items, struct fold_names *names, double *out, struct fold_error *error);
// Fold a whole value as an easing: its text as written, one a transition takes (with a duration
// beside it, or as a spring is written, alone). A keyword's spelling that is a declared token's
// or dial's name is that.
bool motion_easing(struct item_list items, struct fold_names *names, struct slice *out, struct fold_error *error);
// ---- forma/src/params.rs -----------------------------------------------------------------------

// `PostButton.radius`.
struct slice forma_params_param_short(const struct forma_params_param *self);
// Where a param's token is said to be written, past any design's own lines (as the compiler
// numbers it).
enum : uint32_t { FORMA_PARAMS_LINE = 536870912 };
// No params: an app without them.
extern const struct forma_params_params PARAMS_NONE;
// A component's name in its identity.
struct slice params_component(struct slice identity);
// The identities of the components called `name`, each once.
struct slice_list params_called(const struct forma_params_params *params, struct slice name);
// The index of `params`.
struct params_index params_index_new(const struct forma_params_params *params);
// As `named` answers, among the `params` this indexes.
bool params_index_named(const struct params_index *self, const struct forma_params_params *params, struct slice name, const struct forma_params_param **out, enum params_unnamed *error);
struct slice params_scoped(struct slice value, struct slice prefix);
// `design` with each param a token of its kind (an icon param among the icons) on line `LINE` +
// its index, and the first line of its `params` block that names it in place of its default and
// `when` lines (at that line, its name too). A param declared in the app's design reads its
// current default there. Then each icon whose value names another icon (a param's or the
// design's) takes that one's sources, the icons block folding only literals. A line naming none,
// ambiguously, or a param another line already named, is left out: the compiler says why. The
// compiler, the design server's `plan`, `resolve` and `describe` all lay a design out this way.
struct design params_laid(const struct design *design, const struct forma_params_params *params);
// ---- forma/src/residual.rs ---------------------------------------------------------------------

// The most atoms a length over base names may hold (each base, and each `min()`, `max()` and
// `clamp()`, counted through what it holds): the design checker's own bound. A token naming
// another copies its residual, so a chain naming the next three times a level would grow 3^n; it
// is refused at the level that passes this, in the build and the design server's check alike.
enum : size_t { MAX_RESIDUAL_ATOMS = 256 };
// Base name `name`, once.
struct residual residual_base(struct slice name);
// px alone.
struct residual residual_px(double n);
struct residual residual_atom(struct atom atom);
// Its px, when no base is left in it (`space.md - space.md`).
struct f64_option residual_constant(const struct residual *self);
// The base name it is, bare: an alias, which a host reads as it reads any bare base name.
struct slice_option residual_bare(const struct residual *self);
// `self + sign × other`, like terms added.
struct residual residual_plus(struct residual self, struct residual other, double sign);
void residual_add(struct residual *self, struct atom atom, double c);
// `self × n`, a term that underflows to 0 dropped (a NaN or an infinity kept, for
// `Residual::finite` to refuse).
struct residual residual_times(struct residual self, double n);
// `self ÷ n`, each coefficient divided (no reciprocal to overflow).
struct residual residual_over(struct residual self, double n);
struct residual residual_scaled(struct residual self, double (*f)(void *context, double), void *context);
// `min()` (or `max()`) of `args`, its px ones folded into one; one left alone is itself.
struct residual residual_pick(struct residual_list args, bool max);
// `clamp(low, middle, high)`, one at least a residual.
struct residual residual_clamp(struct residual low, struct residual middle, struct residual high);
// How many atoms it holds: each base, and each pick or clamp with what it holds
// (`MAX_RESIDUAL_ATOMS`).
size_t residual_atoms(const struct residual *self);
// Whether every coefficient and px is finite.
bool residual_finite(const struct residual *self);
// The base names it reads, each once, in order.
struct slice_list residual_bases(const struct residual *self);
// The text the plan carries: a lone function as itself (`min(space.md, 20px)`), any other sum in
// `calc()` (`calc(space.md * 2 + 4px)`).
struct slice residual_css(const struct residual *self);
// Its sum as CSS writes one inside a math function: `space.md * 2 - 4px`.
struct slice residual_sum(const struct residual *self);
// ---- forma/src/session.rs ----------------------------------------------------------------------

// Add the native params' closure over `design` to `words`, returning its names for icon
// retention. Cache the roots and view analysis; close a fresh copy against each design being
// built or proposed.
struct slice_set retention_retain_native_params(struct retention *self, const struct design *design);
// After `Self::retain_native_params`, whether the plan keeps `design`'s token `name` of `kind`,
// overriding `role` if it does: every role override; what the views may name (any of a kind a
// computed row of theirs reads); and in an app that can name a token outside its views, every
// token, or those `exports` lists.
bool retention_keeps(const struct retention *self, const struct design *design, struct slice name, struct slice_option role, enum measure_kind kind);
// A synthetic token's line, past any file's (as the compiler numbers it).
enum : uint32_t { SESSION_SYNTHETIC = 1073741824 };
// ---- forma/src/shadow.rs -----------------------------------------------------------------------

// Why a relative length inside a shadow is refused.
#define SHADOW_RELATIVE TEXT("the kernel takes only px in a shadow; use px values")
// The text the plan carries: `4px`, `space.md`, `calc(space.md * 0.5)`.
struct slice shadow_length_css(const struct shadow_length *self);
// The text the plan carries, which the row's codec reads.
struct slice shadows_css(const struct shadows *self);
// The base names its lengths read, each once, in order (stage 12 B3).
struct slice_list shadows_bases(const struct shadows *self);
// A value's shadows' texts: split at commas outside parentheses (the CSS reader takes a comma
// only inside a function).
struct slice_list shadow_split(struct slice text);
// Whether a value reads as a shadow (a list, two or more lengths, a length token's or dial's name
// or a length's function among them, or `inset`), so an unwritten kind is asked for rather than
// read as a colour. `length` says a name is a length token's or dial's; `named` a named length's
// or an unset base name's, which only a function's arguments are asked of.
bool shadow_looks(struct slice text, bool (*length)(void *context, struct slice), void *length_context, bool (*named)(void *context, struct slice), void *named_context);
// Fold a whole value's text as a shadow row: a `box-shadow` (`text` false) or a `text-shadow`.
bool shadow_fold(struct slice value, bool text, struct fold_names *names, struct shadows *out, struct fold_error *error);
bool shadow_one(struct item_list items, bool text, struct fold_names *names, struct shadow_shadow *out, struct fold_error *error);
// An item as a shadow's length, `None` when it is no length (a colour, by elimination). One over
// base names the design leaves unset is kept, as a length token's is (stage 12 B3): a bare one,
// or a token aliasing one or over some (its references inlined). A length's `calc()`, `min()`,
// `max()` or `clamp()` folds by the length's own code, whose refusals stand: px, or over base
// names.
bool shadow_length(const struct item *item, struct fold_names *names, struct shadow_length_option *out, struct fold_error *error);
// ---- forma/src/syntax.rs -----------------------------------------------------------------------

// As written.
struct slice dial_kind_name(enum dial_kind self);
// Parse a `.forma` source. Every line with a refusal reports one.
bool syntax_parse(struct slice src, struct design *out, struct forma_diagnostic_list *error);
bool syntax_param_name(struct slice name);
// `-exact-secondary-label` or a bare role key's name, without the prefix; whether it names a role
// is the checker's question.
struct slice_option syntax_role_spelling(struct slice name);
// A block's lines, one entry each at one indent.
void syntax_entries(struct lex_line_list body, struct forma_diagnostic_list *errors, bool (*each)(void *context, const struct lex_line *, struct forma_diagnostic_list *), void *context);
struct forma_diagnostic syntax(const struct lex_line *l, struct slice message);
// The text after `at` in `l`, with its column.
struct syntax_at_slice syntax_value_at(const struct lex_line *l, size_t at);
struct forma_syntax_axis_option syntax_axis(const struct lex_line *l, struct forma_diagnostic_list *errors);
struct dial_option syntax_dial(const struct lex_line *l, struct forma_diagnostic_list *errors);
// Whether `w` is one of a dial's bare words.
bool syntax_dial_word(struct slice w);
// A dial's or a param's line, `name: kind = value [in low..high] [meta=…]`, its kind as written;
// `shape` says what one is, `what` names it. A dial's bare words are metadata with no value.
struct forma_component_param_option syntax_ranged(const struct lex_line *l, struct forma_diagnostic_list *errors, struct slice shape, struct slice what);
// `step=0.1`, `label="Accent"`.
struct slice_slice_pair_option syntax_meta_word(struct slice w);
// A `theme` block: token lines, each with its deeper `when` lines. A block of tokens: `params`'
// are named by a param's full or short name.
void syntax_tokens(struct lex_line_list body, struct syntax_token_list *out, struct forma_diagnostic_list *errors, bool params);
struct syntax_token_option syntax_token(const struct lex_line *l, struct forma_diagnostic_list *errors, bool params);
struct when_option syntax_when(const struct lex_line *l, struct forma_diagnostic_list *errors);
// ---- forma/src/trace.rs ------------------------------------------------------------------------

// `f` with every check it makes on this thread recording what each token's value names in each
// tuple (`crate::Checked::by_tuple`): `explain`'s (stage 13 D4). Other checks keep none, so a
// large design's fold costs no more for it.
struct folding_option trace_traced(struct folding_option (*f)(void *context), void *context);
// Whether a check starting now on this thread records (`traced`).
bool trace_on(void);
// ---- forma/src/typeface.rs ---------------------------------------------------------------------

// The text the plan carries: the parts written, in `font`'s order.
struct slice typeface_type_css(const struct typeface_type *self);
// Whether `word` is a text style's name a font size takes, by the vocabulary's named lengths (not
// `-exact-hairline`).
bool typeface_text_style(struct slice word, bool (*named)(void *context, struct slice), void *context);
// Fold a type token's value.
bool typeface_fold(struct slice text, struct fold_names *names, bool (*named)(void *context, struct slice), void *context, struct typeface_type *out, struct fold_error *error);
bool typeface_size(struct slice word, struct fold_names *names, bool (*named)(void *context, struct slice), void *context, struct measure_length *out, struct fold_error *error);
// Keep a malformed decimal in its place in the shorthand so inference and folding can report it
// before trying a size or family name.
struct f64_fold_error_result_option typeface_number(struct slice word);
// `word` as px, `rem` or `em`; `None` when it is no dimension.
struct measure_length_fold_error_result_option typeface_dimension(struct slice word);
bool typeface_leading(struct slice word, struct fold_names *names, struct slice *out, struct fold_error *error);
// Fold a family token's value, or a type token's family: a stack, its members as CSS writes them
// (a quoted name, or identifiers), joined by `, `; or another family token's name.
bool forma_typeface_family(struct slice text, struct fold_names *names, struct slice *out, struct fold_error *error);
// Check a CSS family list and return its compiled stack names. Quoted generics remain quoted so
// the compiler treats them as named families.
bool typeface_family_names(struct slice value, struct slice_list *out, struct fold_error *error);
// The kind a value's text makes it, where it says (§3): CSS `font` syntax with more than a size
// (a line height, a family, a style or a weight before it) is a type; a stack with a quoted name
// or a comma, a family.
struct measure_kind_option typeface_inferred(struct slice text, bool (*named)(void *context, struct slice), void *context);
// A token's or dial's name, or a keyword: one word with no unit.
bool typeface_is_name(struct slice text);
#endif
