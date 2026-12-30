// Admit plans at runtime or emit their links at build time. Generated products use
// `exact-core-plan` and the selected links, so they omit this crate and the kernel style parser.
#ifndef COMPILER_CORE_LINK_H
#define COMPILER_CORE_LINK_H
#include "../num/num.h"
#include "../color/color.h"
#include "../motion/motion.h"
#include "../plan/plan.h"
#include "../schema/schema.h"
#include "../style/style.h"
#include "../layout/layout.h"
#include "../scene/scene.h"
#include "../core/core.h"
#include "../core-eval/core-eval.h"
#include "../core-fetch/core-fetch.h"
#include "../origin-state/origin-state.h"
#include "../core-plan/core-plan.h"
#include "../core-layout/core-layout.h"

enum lengths_scope_kind : uint8_t {
    LENGTHS_SCOPE_BINDING,
    LENGTHS_SCOPE_ARM,
    LENGTHS_SCOPE_ACTION,
};
struct lengths_scope {
    enum lengths_scope_kind kind;
    union {
        struct u32_option arm;
        size_t action;
    };
};

enum lengths_source_kind : uint8_t {
    LENGTHS_SOURCE_LITERAL,
    LENGTHS_SOURCE_LOAD,
    LENGTHS_SOURCE_DIGITS,
    LENGTHS_SOURCE_BOOLEAN,
    LENGTHS_SOURCE_INVALID,
    LENGTHS_SOURCE_JOIN,
    LENGTHS_SOURCE_TEMPLATE,
    LENGTHS_SOURCE_PART,
    LENGTHS_SOURCE_PARTIAL,
    LENGTHS_SOURCE_OTHER,
};
struct lengths_source {
    enum lengths_source_kind kind;
    union {
        struct str_id literal;
        struct {
            enum opcode first;
            uint32_t second;
        } load;
        // A number as text, with its value if the source writes it.
        struct u32_option digits;
        struct str_id invalid;
        struct {
            struct detail first;
            struct detail second;
        } join;
        struct {
            struct str_id first;
            struct str_id second;
        } template;
        struct str_id part;
        struct {
            struct str_id first;
            struct str_id second;
            bool third;
        } partial;
    };
};

// A text around at most one live number.
struct lengths_text {
    struct slice head;
    // What stands after the number.
    struct slice_option tail;
    // The text with a mark for each piece that a guard can keep out of the length. A guard
    // can choose between texts of one form only.
    struct slice form;
};

enum math_source_kind : uint8_t {
    MATH_SOURCE_DIMENSION,
    MATH_SOURCE_TEMPLATE,
};
struct math_source {
    enum math_source_kind kind;
    union {
        uint32_t dimension;
        struct calc_node template;
    };
};

struct math_entry {
    struct dimension dim;
    struct u16_math_op_list_pair_option_option lowered;
};

// What the native tab bar of a plan needs from the build.
struct native_tabs {
    bool bar;
    bool remote_icons;
};

struct predicates_edge {
    struct bindings_row_option style;
    struct bindings_row_option width;
    struct bindings_row_option ink;
};

// How a host shows web pages in an `iframe`, beside the documents of the app.
struct web {
    // The words of `sandbox` that it knows beside `allow-scripts`.
    struct slice_list allows;
    // It tells the app where a page goes, with the events of `FRAME_EVENTS` after `load`.
    bool moves;
};

enum style_roles_kind : uint8_t {
    STYLE_ROLES_SCENE,
    STYLE_ROLES_ACCENT,
};
// The colour roles that a declaration keeps. The link step gives any other role its pair.
struct style_roles {
    enum style_roles_kind kind;
    union {
        // The scene carries pairs. The engine resolves a role that follows
        // `accent-color`, in a plan that sets one (LLP 1172.023.000).
        struct {
            bool macos;
        } accent;
    };
};

enum theme_batch_read_kind : uint8_t {
    THEME_BATCH_READ_DEFAULT,
    THEME_BATCH_READ_MARK,
};
// How the table has a colour that follows a dial.
struct theme_batch_read {
    enum theme_batch_read_kind kind;
    union {
        // As a mark that tells which token it is, in one of two sets that share no
        // colour.
        bool mark;
    };
};

struct size_theme_batch_read_pair {
    size_t first;
    struct theme_batch_read second;
};

struct size_theme_batch_read_pair_style_style_theme_entry_list_pair_list {
    struct size_theme_batch_read_pair_style_style_theme_entry_list_pair *at;
    uint32_t count, room;
};

struct theme_batch_batch {
    const struct plan *plan;
    // The tuple of modes the pass reads now, and the table of each it has read.
    struct size_theme_batch_read_pair now;
    struct size_theme_batch_read_pair_style_style_theme_entry_list_pair_list tables;
};

struct theme_batch_batch_option {
    bool some;
    struct theme_batch_batch value;
};

struct theme_batch_guard {
    struct theme_batch_batch_option value;
};

struct predicates_edge_x4 {
    struct predicates_edge at[4];
};

struct predicates_edge_x4_bindings_row_option_pair {
    struct predicates_edge_x4 first;
    struct bindings_row_option second;
};

struct math_entry_list {
    struct math_entry *at;
    uint32_t count, room;
};

struct size_theme_batch_read_pair_style_style_theme_entry_list_pair {
    struct size_theme_batch_read_pair first;
    struct style_style_theme_entry_list second;
};

struct theme_batch_guard_option {
    bool some;
    struct theme_batch_guard value;
};

#include "support.h"

// ---- engine/core-link/src/android_admission.rs -------------------------------------------------

// Check the commands at compile time and again with the linked Android presenters.
bool android_check_android_commands(const struct plan *plan, bool fields, bool reveals, struct slice *error);
// ---- engine/core-link/src/atoms.rs -------------------------------------------------------------

// Report the atoms that the Android canvas cannot draw.
bool atoms_check_canvas_atoms(const struct plan *plan, bool tier2, struct slice *error);
// What a row of the `atoms` table measures. The compiler wrote each length in px or em. No Rust
// literal is infinite, so a longer length is the longest one.
struct atom_room atoms_room(const struct json *row);
bool atoms_paint(const struct plan *plan, struct slice name, const struct style_table *styles, struct atom_paint *out, struct slice *error);
#if EXACT_CORE_DYNAMIC && EXACT_INLINE_ATOMS
// The same readings of whichever plan is open, for a development host.
extern const struct atom_link OPENED;
#endif
// ---- engine/core-link/src/box_values.rs --------------------------------------------------------

bool box_values_supports(struct style_prop_id p);
struct i32_option box_values_units(float n, double scale);
// A row's length as the core holds it. `original` is the value written for it.
struct value_style_value_option box_values_dimension(struct style_prop_id p, struct dimension d, const struct plan_value *original);
struct value_style_value_option box_values_lower(struct style_prop_id p, enum generated_style_id k, const struct style_props *patch, const struct plan_value *original);
// ---- engine/core-link/src/decorations.rs -------------------------------------------------------

// Report field errors even when shared admission prevents link generation.
bool decorations_check_decorations(const struct plan *plan, enum admission_host host, struct slice *error);
// The light and dark values of a colour that `owner` declares.
bool decorations_pair(const struct plan *plan, struct slice owner, struct color_value colour, struct u32_x2 *out, struct slice *error);
// The flags of a decoration, then its colour and its background in each scheme.
bool decorations_paint(const struct plan *plan, struct slice name, const struct style_props *style, struct u32_x5 *out, struct slice *error);
#if !EXACT_CORE_PRODUCT && EXACT_FIELD_DECORATIONS
// The same reading of whichever plan is open, for a host built without the plan's own link.
struct u32_x5_option decorations_opened(const struct plan *plan, struct slice table, struct slice name);
#endif
// The styles of a table whose readers keep one colour. They cannot follow a mode.
bool decorations_decode(const struct plan *plan, struct slice kind, struct slice table, struct style_table *out, struct slice *error);
// The link's `decoration` field.
bool decorations_field(const struct plan *plan, enum admission_host host, struct slice *out, struct slice *error);
// ---- engine/core-link/src/development.rs -------------------------------------------------------

extern const struct source_links DATA;
struct theme_link development_dynamic_theme(struct theme_link theme);
// Dynamic windows on Apple, Linux and Windows present split routes.
struct core_plan_links development_dynamic_window(enum metrics_column column, bool images);
// A window can load a different plan on the next launch. Only per-app products select the reader
// from the current plan.
struct core_plan_links development_split_readers(struct core_plan_links links, bool accounts);
// ---- engine/core-link/src/grid.rs --------------------------------------------------------------

struct templates_track_list_option grid_tracks(struct slice text);
struct templates_track_list_option grid_recipe(const struct grid_tracks *tracks);
bool grid_lower(struct slice text, struct templates_track_list *result, bool *has_auto);
struct slice_option grid_function(struct slice word, struct slice prefix);
struct templates_track_option grid_track(struct slice word);
extern const struct grid_link GRID_LINK;
extern const struct grid_link TERMINAL_LINK;
// ---- engine/core-link/src/lib.rs ---------------------------------------------------------------

enum : uint32_t { DISPLAY_CHOICES = 50331648 };
enum : uint32_t { KEYWORDS = 50331664 };
enum : uint32_t { STYLE_CHOICES = 50364436 };
// ---- engine/core-link/src/links.rs -------------------------------------------------------------

extern const struct style_unit DYNAMIC_STYLES;
// Every link, each answering at run time: the dynamic loader's. Its style parser is given no
// metric column and refuses a value one decides; `dynamic` is these links for a session in a
// column.
extern const struct core_plan_links LINKS_DYNAMIC;
// The columns of `DYNAMIC` for a host that shows status items outside its windows.
extern const struct column_link *const STATUS_COLUMNS;
struct style_unit links_product_styles(uint32_t rows, struct style_unit base);
// Check the archive's filter choices with the editor's image and colour readers.
struct core_plan_links links_ios_target(void);
// Dynamic links find fetched lists at runtime. Product links name them at build time.
struct u32_u32_pair_list links_delivered(const struct plan *p);
enum : uint32_t { BOUND_ROWS = 1275102720 };
enum : uint32_t { IMAGE_ROWS = 1275233792 };
struct paint_unit links_loader_paint(uint32_t rows, bool preview);
// The paint of a scene that carries pairs of colours: a role that follows `accent-color` is left
// to the engine.
struct paint_unit links_paired(struct paint_unit paint);
// The columns a session may be given.
extern const struct metrics_column_list METRIC_COLUMNS;
// The style parser of a session in the column `METRIC_COLUMNS[COLUMN]`: what that column decides
// is read there, and the rest as the parser with no column reads it.
bool predicates_any_word(const struct plan *p, struct bindings_row b, bool (*pred)(void *context, struct slice), void *context);
struct computed_declaration_option links_parse_in(size_t column, const struct plan *plan, struct bindings_row binding, const struct plan_value *value);
// The dynamic loader's links for a session in `column`: every value a metric column decides is
// read in that one, at boot and at each later mount, and nothing reads the process's switch
// (`exact_kernel_style::style::metrics::set_column`).
struct core_plan_links links_dynamic(enum metrics_column column);
// Dynamic links for hosts whose scene catalogue admits image nodes even without `--cfg
// exact_canvas_images` (such as Apple companion image archives).
struct core_plan_links links_dynamic_images(enum metrics_column column);
// Android can answer account calls in an Auth Tab without opening a partition.
struct core_plan_links links_android_accounts(struct core_plan_links links, const struct plan *plan);
struct core_plan_links links_column_links(uint32_t rows, bool product, enum metrics_column column);
// ---- engine/core-link/src/math.rs --------------------------------------------------------------

void math_link_segments(void);
const struct u16_math_op_list_pair *math_entry_ops(struct math_entry *self);
extern thread_local struct math_entry_list TABLE;
uint32_t math_intern(struct dimension dim);
struct bool_option math_with_entry_bool(uint32_t id, struct bool_option (*f)(void *context, struct math_entry *), void *context);
struct font_calculation_option math_with_entry_font_calculation(uint32_t id, struct font_calculation_option (*f)(void *context, struct math_entry *), void *context);
struct dimension_option math_with_entry_dimension(uint32_t id, struct dimension_option (*f)(void *context, struct math_entry *), void *context);
struct length_value_option math_with_entry_length_value(uint32_t id, struct length_value_option (*f)(void *context, struct math_entry *), void *context);
struct dimension_option math_dimension(uint32_t id);
struct font_calculation_option math_resolve_font(uint32_t id, double input_px, struct f32_x2 viewport, float root_font, float parent);
bool math_attach(struct layout_driver *driver, struct layout_driver **out, struct slice *error);
struct u16_option math_push(struct math_op_list *ops, struct math_op op);
// Lower a `Dimension` into `ops`, returning its root index, or `None` when not representable.
struct u16_option math_lower_dimension(const struct dimension *dim, struct math_op_list *ops);
// Whether the interned calculation `id` reads the line height of its element.
bool math_in_lines(uint32_t id);
// Whether an expression reads the line height of its element.
bool math_reads_lines(struct math_op_list ops);
// ---- engine/core-link/src/native.rs ------------------------------------------------------------

// The links of a check for Android. A build selects the image host by its plan.
struct core_plan_links native_android_target(void);
// ---- engine/core-link/src/open_colours.rs ------------------------------------------------------

// Reads a style value for Android.
//
// Android resolves a system caret at the field, where the palette and any local accent are known.
// A fixed theme override still supplies a pair.
struct computed_declaration_option open_colours_android(const struct plan *plan, struct bindings_row binding, const struct plan_value *value);
struct u8_option open_colours_caret_role(const struct plan *plan, struct slice word);
bool open_colours_caret_follows_host(const struct plan *plan, struct bindings_row binding);
// Whether the value just loaded is what the code returns, or what it stores in `slot`.
bool open_colours_becomes(const struct plan *plan, struct u8_list code, size_t at, struct u32_option slot);
// ---- engine/core-link/src/paint_values.rs ------------------------------------------------------

struct f32_option paint_values_foreground_blur_radius(const struct filter_list *filters);
// The layers of a background, the bottom one holding those above it.
struct linear_fill_shared_option paint_values_gradient(const struct background_image *image);
// Bake both appearances once. The host only resolves the current appearance and Core Animation
// interpolates the kernel's premultiplied ramp.
struct linear_fill_option paint_values_layer(const struct gradient *g);
bool paint_values_literal_none(const struct plan *p, struct bindings_row b);
struct motion_timeline_option paint_values_timeline(const struct plan *p, struct bindings_row binding, const struct plan_value *value);
struct computed_declaration_option paint_values_parse_keyframe_anim(const struct plan *plan, enum generated_style_id id, const struct plan_value *value);
struct paint_op_option paint_values_parse(const struct plan *p, struct bindings_row b, enum generated_style_id k, struct paint_field f, const struct plan_value *v, struct style_roles allow_roles);
// ---- engine/core-link/src/predicates.rs --------------------------------------------------------

// Check individual lists because a page can also have text-only tabs.
bool predicates_any_native_tab_bar(const struct plan *p, bool (*include)(void *context, uint32_t), void *context);
bool predicates_plan_uses_android_progress(const struct plan *p);
// Native control defaults read the same palette as authored colour roles.
bool predicates_plan_uses_android_palette(const struct plan *p);
// Whether `p` declares any `color-scheme` binding (`Table::ColourScope` scheme override).
bool predicates_plan_uses_color_scheme(const struct plan *p);
// Whether `p` declares any `accent-color` binding (`Table::ColourScope` accent override).
bool predicates_plan_uses_accent_color(const struct plan *p);
bool predicates_binds_style(const struct plan *p, struct generated_style_id_list styles);
struct predicates_edge_x4_bindings_row_option_pair predicates_edges(const struct plan *p, const struct nodes_row *node);
// Whether `p` can emit `Table::ColourRoles` or `ColourScope.accent` at runtime (`P9`, `P13`).
//
// Delegates declaration parsing to `crate::style::parse_with_roles` (`P11`) and enumerates closed
// binding outcomes with the same border guards as the product links. Returns `false` for
// `apps/hello` and apps using only fixed/literal colours so they carry zero dynamic-colour host
// bytes, failing closed (`true`) on open/non-literal colour expressions, metric roles, theme
// tokens that are bound to a role or not a literal colour in every mode, and drawn border sides
// without a provably literal colour.
bool predicates_plan_uses_colour_roles(const struct plan *p);
// Whether `p` declares pull-to-refresh (`refresh=` handler or `refreshing=` prop) on any
// `<scroll>` (`ScrollView`) or `<list>` (`List`) node (`P9`).
bool predicates_plan_uses_refresh(const struct plan *p);
// ---- engine/core-link/src/style.rs -------------------------------------------------------------

struct computed_declaration_option style_safe_area(const struct plan_value *value, enum metrics_column column);
struct computed_declaration_option style_product_literal(const struct plan *plan, struct bindings_row b, const struct plan_value *value, enum metrics_column column, bool literal_colours);
struct computed_declaration_slice_list_pair_option style_parse_with_roles_and_themes(const struct plan *plan, struct bindings_row binding, const struct plan_value *value, struct style_roles allow_roles);
struct computed_declaration_option style_parse_with_roles(const struct plan *plan, struct bindings_row binding, const struct plan_value *value, struct style_roles allow_roles);
// `value` as `column` has it, where a column decides it: a metric the compiler names on a row it
// implied, or the base lengths a row that takes a length names, whole or inside a math function.
// `None` where no column decides the value or `column` gives it none.
struct plan_value_option style_in_column(const struct plan *plan, struct bindings_row b, const struct plan_value *value, enum metrics_column column);
struct style_roles style_roles_read(struct metrics_column_option column);
struct style_roles style_roles_pairs(bool macos);
// Whether a colour's name stays a role, though the design has a colour for it.
bool style_roles_keeps_name(struct style_roles self, const struct plan *plan, struct slice name);
bool style_roles_keeps(struct style_roles self, const struct plan *plan, uint8_t id);
// The pairs of the roles that `Roles::Accent` keeps.
struct u32_x2_accent_use_pair_option style_accent_pair(const struct plan *plan, uint8_t role);
// Resolve `ColorValue::Role(id)` under literal-colour Apple links (`Roles::Accent`), checking
// fixed literal `plan.theme` role overrides first (e.g. `AccentColor` in `app.forma`, `LLP
// 1258.003` D3) before falling back to `roles::role_pair(id, Column::Apple)`.
struct u32_x2_option style_resolve_role_pair(const struct plan *plan, uint8_t role_id);
struct u32_x2_option style_fixed_role_pair(const struct plan *plan, struct slice role);
struct u32_x2_option style_literal_role(const struct plan *plan, struct slice name);
// Each fixed colour of the theme, by its name.
struct slice_u32_x2_pair_list style_theme_pairs(const struct plan *plan);
struct u32_x2_option style_literal_pair(struct color_value colour);
struct slice_option style_theme_colour_value(const struct plan *plan, struct slice name);
// Whether a token's text is a colour of its own, which no tint around it decides.
bool style_own_colour(struct slice css);
struct u32_x2_option style_fixed_or_pair_u32_x2(struct color_value colour, struct u32_x2 (*fixed)(uint32_t), struct u32_x2 (*pair)(struct u32_x2));
struct value_style_value_option style_fixed_or_pair_value_style_value(struct color_value colour, struct value_style_value (*fixed)(uint32_t), struct value_style_value (*pair)(struct u32_x2));
struct shadow_colour_option style_fixed_or_pair_shadow_colour(struct color_value colour, struct shadow_colour (*fixed)(uint32_t), struct shadow_colour (*pair)(struct u32_x2));
struct u32_x3_option style_palette_role(const struct plan *plan, uint8_t role);
// Pack a CSS `grid-column` / `grid-row` placement (`GridPlacement`) into two `u32` words (`0 =
// Auto`, `(1<<30) | (line as u16)`, `(2<<30) | span`), refusing named lines (`LLP 1258.003` D3).
struct u32_x2_option style_pack_grid_placement(struct slice text);
// The row setter's answer for one declaration, read in whatever column the process shows: only
// `parse` calls it, for a value no column decides.
struct computed_declaration_option style_set(const struct plan *plan, struct bindings_row binding, const struct plan_value *value, struct style_roles allow_roles);
// What a column decides, for a session in `column`: a metric the compiler names or a base length
// an author names, as that column has it. A product embeds only the representable answers for its
// own literals, one for each column that has one.
struct computed_declaration_option style_metric(const struct plan *plan, struct bindings_row b, const struct plan_value *value, enum metrics_column column);
struct computed_declaration_option style_parse_in_column(const struct plan *plan, struct bindings_row b, const struct plan_value *value, enum metrics_column column);
struct computed_declaration_option style_metric_with_roles(const struct plan *plan, struct bindings_row b, const struct plan_value *value, enum metrics_column column, struct style_roles allow_roles);
// Whether `value` is a CSS-wide keyword that leaves row `id` unset.
bool style_unsets(uint16_t id, const struct plan_value *value);
struct declaration_scope style_bind_profiles(const struct plan *plan);
// Parse one style binding of `plan` into `patch` without depending on `exact-runner`.
bool style_set_binding_style(struct style_props *patch, struct bindings_row binding, const struct plan_value *value, const struct plan *plan, enum generated_style_id *out);
// The stack for a family that a page computes: one that the plan holds, or a generic one.
struct u16_option style_font_stack(const struct plan *plan, struct slice family);
// The theme as `tuple` of the design's modes has it. The first is the default.
struct style_style_theme_entry_list style_plan_theme_table(const struct plan *plan, size_t tuple, struct theme_batch_read read);
// ---- engine/core-link/src/style_dials.rs -------------------------------------------------------

// Whether a dial changes one of the tokens `read`.
bool dials_any(const struct plan *plan, struct slice_list read);
// `text`, which row `index` of the theme has in some mode, as the kernel reads it. None where no
// side of it follows a dial.
struct slice_option dials_read(const struct plan *plan, size_t index, struct slice text, struct theme_batch_read read);
// The 24 bits of the red, green and blue hold the token's row, the side and the set. The syntax
// is a modern one, as that of the formula is, and the alpha is the formula's.
struct slice dials_mark(size_t index, size_t side, bool second, struct formula formula);
// The row and the side that a place holds, whose colours in the two answers differ.
struct size_size_pair_option dials_marked(struct u32_x2 arg0);
// The formula at one side of `text`.
struct dials_dial_option dials_dial(const struct plan *plan, struct slice text, size_t at);
// The formulas of the two marked answers for one declaration, whose token `text` gives by its
// row, and the first answer with its marks computed at the dials' defaults.
struct computed_declaration_dials_dialed_option_pair_option dials_dialed(const struct plan *plan, struct computed_declaration_x2 arg1, struct ramp_list ramps, struct slice (*text)(void *context, size_t), void *context);
// The appearances of a `background-image` that have a stop which follows a dial.
struct ramp_list_option dials_ramps(const struct plan *plan, struct background_image_x2 arg1, struct slice (*text)(void *context, size_t), void *context);
// The declaration in the modes of `tuple`, at the dials' defaults, with its formulas.
struct computed_declaration_dials_dialed_option_pair_option dials_vary(const struct plan *plan, struct bindings_row binding, const struct plan_value *value, size_t tuple, struct computed_declaration_option (*parse)(void *context), void *context);
// What a text takes from a token with this `value`, where that follows a dial. None for a value
// that has no formula of its own.
struct computed_declaration_option dials_ink(const struct plan *plan, struct bindings_row binding, const struct plan_value *value, struct style_roles allow_roles);
// ---- engine/core-link/src/style_modes.rs -------------------------------------------------------

// `declared` is the default mode's answer, and `read` the tokens it came from. `None` where the
// engine cannot carry a value for each mode.
struct computed_declaration_option modes_vary(const struct plan *plan, struct bindings_row binding, const struct plan_value *value, struct style_roles allow_roles, struct computed_declaration declared, struct slice_list read);
// ---- engine/core-link/src/terminal.rs ----------------------------------------------------------

// Dynamic links for a terminal session (LLP 1211 D2, D6): selects `StyleColumn::Terminal`, the
// cell-quantized `driver_terminal` layout driver, and synchronous `exactSurface("terminal")`
// projection. Kept separate from `dynamic` so mobile and web hosts link zero bytes of terminal
// code (P9).
struct core_plan_links terminal(void);
// ---- engine/core-link/src/theme_batch.rs -------------------------------------------------------

void theme_batch_guard_drop(struct theme_batch_guard *self);
struct theme_batch_guard_option theme_batch_enter(const struct plan *plan);
void theme_batch_run(const struct plan *plan, void (*parse)(void *context), void *context);
struct theme_scope theme_batch_bind(const struct plan *plan);
// Parse with each colour as `tuple` has it.
struct computed_declaration_option theme_batch_at_computed_declaration_option(const struct plan *plan, size_t tuple, struct theme_batch_read read, struct computed_declaration_option (*parse)(void *context), void *context);
// Parse with each colour as `tuple` has it.
struct background_image_option theme_batch_at_background_image_option(const struct plan *plan, size_t tuple, struct theme_batch_read read, struct background_image_option (*parse)(void *context), void *context);
#endif
