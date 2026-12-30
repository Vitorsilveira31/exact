// Contract syntax: the lexer, the AST, and the parser.
#ifndef COMPILER_SYNTAX_H
#define COMPILER_SYNTAX_H
#include "../motion/motion.h"

struct part_decl_list {
    struct part_decl *at;
    uint32_t count, room;
};

struct mark_list {
    struct mark *at;
    uint32_t count, room;
};

// What a component says of its parts.
struct anatomy {
    // Each part declared, with its groups, in order.
    struct part_decl_list parts;
    // Each node named as a part, in view order.
    struct mark_list marks;
};

struct slice_syntax_span_pair_list {
    struct slice_syntax_span_pair *at;
    uint32_t count, room;
};

// A token range in one source file. Lines and byte columns are 1-based. Expression extents
// describe nodes in the parsed file. The expression occurrence carried by a rewritten span is
// unspecified.
struct syntax_span {
    // Line.
    uint32_t line;
    // Inclusive byte column.
    uint32_t col;
    // Exclusive byte column; equal to `col` for a structural position.
    uint32_t end_col;
    // File identity assigned by the loader; zero for a standalone source.
    uint32_t source_id;
    struct u32_option expression;
};

// One declared part.
struct part_decl {
    // Its name.
    struct slice name;
    // The row groups it takes, each with where it is written.
    struct slice_syntax_span_pair_list groups;
    // Where it is declared.
    struct syntax_span span;
};

// A node named as a part.
struct mark {
    // The part it names; empty when the name isn't a string literal.
    struct slice part;
    // Where the name is written.
    struct syntax_span span;
    // The node's own span: what finds it in the component's view.
    struct syntax_span node;
    // Whether the node is of the component's own view, not inside a used component's slot
    // fill (which is the used component's content).
    bool own;
};

struct syntax_span_syntax_span_map {
    struct syntax_span_syntax_span_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_syntax_span_slice_pair_map {
    struct syntax_span_syntax_span_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u32_syntax_span_syntax_span_pair_list_map {
    struct u32_syntax_span_syntax_span_pair_list_map_entry *at;
    uint32_t count, room;
};

struct expression_ranges {
    struct u32_syntax_span_syntax_span_pair_list_map value;
};

// Authored source ranges beside the AST's diagnostic spans. Compiler tooling consumes these; they
// never enter an executable plan.
struct name_spans {
    // Whole declarations beside their diagnostic token positions.
    struct syntax_span_syntax_span_map extents;
    // Declaration, local binding, or target name, keyed by its construct.
    struct syntax_span_syntax_span_map names;
    // Data source name in a resource or send, keyed by its construct.
    struct syntax_span_syntax_span_map sources;
    // Authored margin values for diagnostics on windowed flow roots.
    struct syntax_span_syntax_span_slice_pair_map margin_values;
    struct expression_ranges expressions;
    struct collection_syntax *collections;
    struct v_next_syntax *vnext;
};

// The location of an element attribute in the parsed file.
struct authored_attribute {
    const struct ast_attr *attribute;
    const struct name_spans *ranges;
};

// A name a refused declaration or member declared.
struct hidden {
    // The name, as written.
    struct slice name;
    // The word that declared it (`fn`, `state`, `action`), or `use` for a name a refused
    // `use` line imported.
    struct slice kind;
    // The component whose member it named; `None` for a declaration.
    struct slice_option component;
    // The first and last lines of that component, where alone its member's name is read;
    // `None` for a declaration, and for a member of a component some of whose members are in
    // another file.
    struct u32_u32_pair_option lines;
};

struct ast_attr_list {
    struct ast_attr *at;
    uint32_t count, room;
};

struct route_decl_list {
    struct route_decl *at;
    uint32_t count, room;
};

struct slice_syntax_span_syntax_span_list_pair_map {
    struct slice_syntax_span_syntax_span_list_pair_map_entry *at;
    uint32_t count, room;
};

struct route_redirect_decl_list {
    struct route_redirect_decl *at;
    uint32_t count, room;
};

// `routes <slot>` with rows and static redirects in declaration order. @ref LLP 1038 D2, LLP 1209
// D2.
struct routes_decl {
    // The root slot filled at launch.
    struct slice slot;
    // Optional header fields (`back="back"`, `shell=ShopShell`).
    struct ast_attr_list fields;
    // The table, flattened from indentation.
    struct route_decl_list rows;
    // Fragment declaration and call sites, before expansion.
    struct slice_syntax_span_syntax_span_list_pair_map fragments;
    // Rows the formatter needs even when no mount emitted them.
    struct route_decl_list unused_rows;
    // Static acyclic single-hop redirects declared inside `routes`.
    struct route_redirect_decl_list redirects;
    // Where.
    struct syntax_span span;
};

struct routes_decl_option {
    bool some;
    struct routes_decl value;
};

struct use_decl_list {
    struct use_decl *at;
    uint32_t count, room;
};

struct font_decl_list {
    struct font_decl *at;
    uint32_t count, room;
};

struct sound_decl_list {
    struct sound_decl *at;
    uint32_t count, room;
};

struct ast_shape_decl_list {
    struct ast_shape_decl *at;
    uint32_t count, room;
};

struct ast_enum_decl_list {
    struct ast_enum_decl *at;
    uint32_t count, room;
};

struct style_decl_list {
    struct style_decl *at;
    uint32_t count, room;
};

struct keyframes_decl_list {
    struct keyframes_decl *at;
    uint32_t count, room;
};

struct timeline_decl_list {
    struct timeline_decl *at;
    uint32_t count, room;
};

struct color_profile_decl_list {
    struct color_profile_decl *at;
    uint32_t count, room;
};

// `theme`, one `name="colour"` line an entry (LLP 1095 D4): a colour any row takes, another
// entry's name, or a role's; an entry named like a role overrides it.
struct theme_decl {
    // The entries, in order; each value a string literal.
    struct ast_attr_list entries;
    // Where.
    struct syntax_span span;
};

struct theme_decl_option {
    bool some;
    struct theme_decl value;
};

// The app's design (LLP 1121 D2): `app.forma` beside `app.contract`, or the file `app.json`'s
// `"forma"` names, read by the driver. The compiler checks and folds it with `exact-forma`, as it
// does an inline `theme`; an app has one or the other.
struct design_source {
    // The file, as the driver found it.
    struct slice path;
    // The file as a component's identity names it (LLP 1121 D15): relative to the app's
    // directory.
    struct slice home;
    // Its text.
    struct slice text;
    // Its source id, as a span names the file it is in.
    uint32_t source_id;
    // The app beside it has code that can name a token outside its views (an `app.ts`, a Rust
    // data crate, declared native modules or hatches): the driver's half of
    // `names_tokens_outside_views` (LLP 1121 D7).
    bool bindable;
    // The package whose design this is (LLP 1121 D11), by its `package.json` name
    // (`@exact/reading`); none for the app's.
    struct slice_option package;
    // The package's directory, where its `assets/` are (an icon's SVG is read under the
    // assets of the root whose file writes it, stage 13); none for the app's, whose `assets/`
    // are the app's.
    struct slice_option root;
};

struct design_source_option {
    bool some;
    struct design_source value;
};

struct design_source_list {
    struct design_source *at;
    uint32_t count, room;
};

struct fn_decl_list {
    struct fn_decl *at;
    uint32_t count, room;
};

struct source_decl_list {
    struct source_decl *at;
    uint32_t count, room;
};

struct module_decl_list {
    struct module_decl *at;
    uint32_t count, room;
};

struct test_decl_list {
    struct test_decl *at;
    uint32_t count, room;
};

struct property_decl_list {
    struct property_decl *at;
    uint32_t count, room;
};

struct test_steps_step_list {
    struct test_steps_step *at;
    uint32_t count, room;
};

struct ast_component_list {
    struct ast_component *at;
    uint32_t count, room;
};

struct syntax_ast_param_list {
    struct syntax_ast_param *at;
    uint32_t count, room;
};

struct ast_binding_list {
    struct ast_binding *at;
    uint32_t count, room;
};

struct persist_list {
    struct persist *at;
    uint32_t count, room;
};

struct resource_decl_list {
    struct resource_decl *at;
    uint32_t count, room;
};

struct mutation_decl_list {
    struct mutation_decl *at;
    uint32_t count, room;
};

struct ast_action_list {
    struct ast_action *at;
    uint32_t count, room;
};

struct task_list {
    struct task *at;
    uint32_t count, room;
};

struct sequence_list {
    struct sequence *at;
    uint32_t count, room;
};

struct tool_list {
    struct tool *at;
    uint32_t count, room;
};

struct requires_clause_list {
    struct requires_clause *at;
    uint32_t count, room;
};

struct ast_node_list {
    struct ast_node *at;
    uint32_t count, room;
};

struct component_param_list {
    struct component_param *at;
    uint32_t count, room;
};

// A component's params and its identity.
struct syntax_params_params {
    // `post.contract#PostButton`, as the driver sets it; `None` until then.
    struct slice_option identity;
    // The package whose file declares it, by its `package.json` name, as the driver sets it;
    // none for the app's (LLP 1121 stage 13).
    struct slice_option package;
    // That package's directory, where its `assets/` are: a literal `icon(svg …)` default
    // reads its SVG there.
    struct slice_option root;
    // The section's params, in order; empty without one.
    struct component_param_list list;
};

struct members_line_list {
    struct members_line *at;
    uint32_t count, room;
};

// A component's members files and the names they share (D5).
struct members_members {
    // Its `members` lines, in order.
    struct members_line_list lines;
    // For a members block, the component's props and injects.
    struct slice_list props;
    // Members of the component declared in its other files, each with whether it is an
    // action. The loader fills this and `props` so that scoping binds every member, as the
    // type checker will.
    struct slice_bool_pair_list outer;
};

// A component.
struct ast_component {
    // The name.
    struct slice name;
    // `props` (empty for the root).
    struct syntax_ast_param_list props;
    // The optional value and action props supplied by one `bind=` argument.
    struct binding_pair *binding;
    // `inject` declarations: typed names a use site does not pass — the nearest enclosing
    // component's `provide` section fills them (LLP 1017 P4a, LLP 1035.005.000 D9).
    struct syntax_ast_param_list injects;
    // The `provide` section (LLP 1035.005.000 D9): each binding fills the same-named `inject`
    // of every component used in this component's view, unless a nearer component's section
    // provides it too. A bare name is `name = name`; the span is the name's.
    struct ast_binding_list provides;
    // Whether the component accepts any slot content.
    bool slot;
    // Whether `slot` declares unnamed children, with or without bindings (LLP 1017 P4b).
    bool unnamed_slot;
    // Bindings for matching injects in the caller's default fill only.
    struct ast_binding_list exposes;
    // `state` declarations.
    struct ast_binding_list states;
    // The states that say `persist` (LLP 1116 D5), in declaration order.
    struct persist_list persist;
    // `derive` declarations.
    struct ast_binding_list derives;
    // `resource` declarations.
    struct resource_decl_list resources;
    // `mutation` declarations (LLP 1016).
    struct mutation_decl_list mutations;
    // `action` declarations.
    struct ast_action_list actions;
    // `task` declarations.
    struct task_list tasks;
    // `sequence` declarations (LLP 1125 D2), the root's only.
    struct sequence_list sequences;
    // `tool` lines (LLP 1111 D2), the root's only.
    struct tool_list tools;
    // Erased component-level `requires <expr>` preconditions (LLP 1196 D3b).
    struct requires_clause_list requires;
    // Properties declared directly beside/inside the component (LLP 1196 D3b).
    struct property_decl_list properties;
    // The view's top-level nodes.
    struct ast_node_list view;
    // The `params` section and the component's identity (LLP 1121 D15).
    struct syntax_params_params params;
    // Its parts and the nodes named as them (LLP 1139 D2).
    struct anatomy anatomy;
    // Its `members` lines (LLP 1091.002).
    struct members_members members;
    // Where.
    struct syntax_span span;
};

struct ast_component_option {
    bool some;
    struct ast_component value;
};

struct deferred_list {
    struct deferred *at;
    uint32_t count, room;
};

// One source file.
struct ast_file {
    // Parser-owned source ranges for navigation and provenance.
    struct name_spans names;
    // The app's router declaration. @ref LLP 1038 D2/D3.
    struct routes_decl_option routes;
    // `use … from "…"` declarations, in order (LLP 1017 P8); resolved by the driver, which
    // scopes each file's names (LLP 1091).
    struct use_decl_list uses;
    // `font "Name"` declarations, in order (LLP 1019 D1).
    struct font_decl_list fonts;
    // `sound "assets/…wav"` declarations, in order (LLP 1096 D1).
    struct sound_decl_list sounds;
    // `shape` declarations, in order.
    struct ast_shape_decl_list shapes;
    // Payload-bearing `enum` declarations, in order (LLP 1196 D2b).
    struct ast_enum_decl_list enums;
    // `style` declarations, in order (LLP 1017 P6).
    struct style_decl_list styles;
    // Named textarea decoration rows (LLP 1114.007).
    struct style_decl_list decorations;
    // Loaded files' visible decoration aliases, by source identity.
    struct u32_slice_slice_pair_list_map decoration_scopes;
    // `atom` declarations: the inline atoms' source forms (LLP 1045.000 D3).
    struct style_decl_list atoms;
    // Loaded files' visible atom aliases, by source identity.
    struct u32_slice_slice_pair_list_map atom_scopes;
    // The shapes, enums and calls a loaded file sees under a name other than their
    // program-unique one, as `(local, unique)`, by source identity.
    struct u32_slice_slice_pair_list_map call_scopes;
    // `keyframes` declarations, in order (LLP 1055 D5): CSS `@keyframes`, scoped to their
    // file as in CSS Modules (LLP 1091 D5).
    struct keyframes_decl_list keyframes;
    // `timeline` declarations, in order (LLP 1055.002 D1): clock timelines that
    // `animation-timeline=Name` puts animations on.
    struct timeline_decl_list timelines;
    // `color-profile` declarations, in order (LLP 1100 D3).
    struct color_profile_decl_list color_profiles;
    // The app's `theme` (LLP 1095 D4): the root file's only.
    struct theme_decl_option theme;
    // The app's design, `app.forma` (LLP 1121 D2), set by the driver.
    struct design_source_option design;
    // The designs of the packages the app's sources link (LLP 1121 D11), each `<name>.forma`
    // beside its package's entry, set by the driver.
    struct design_source_list package_designs;
    // The identities of the exported library components (LLP 1139 D0): each component a
    // private package that ships a design declares in its entry, or re-exports there; set by
    // the driver.
    struct slice_list library;
    // The names of the app's library packages (LLP 1139 D0): each linked package that is
    // `"private": true` and ships a design; set by the driver.
    struct slice_list library_packages;
    // `fn` declarations, in order (LLP 1017 P5).
    struct fn_decl_list fns;
    // `source` declarations (LLP 1162.001): the root file's only.
    struct source_decl_list sources;
    // Native modules' sources and sends, read from packages (LLP 1133.001).
    struct module_decl_list modules;
    // Events declared by app-local views, keyed by the resolved tag.
    struct slice_slice_slice_list_map_shared_map view_events;
    // `test` declarations, in order (LLP 1017 P7) — normally in a file of their own beside
    // the app, `app.test.contract`.
    struct test_decl_list tests;
    // Properties checked against test observations, never compiled.
    struct property_decl_list properties;
    // A test file's launch lines (`size`, `epoch`, `time-zone`, `locale`, `seed`, `before
    // data`), which every test in the file opens with unless it names its own.
    struct test_steps_step_list launch;
    // `component` declarations, in order. The first is the root.
    struct ast_component_list components;
    // A members file's `members Name` block (LLP 1091.002 D2): members of the component
    // `Name`, which lists this file.
    struct ast_component_option members;
    // Refusals left to the loader (LLP 1091.002).
    struct deferred_list deferred;
};

struct font_face_decl_list {
    struct font_face_decl *at;
    uint32_t count, room;
};

// A declared font family: its faces, each one file at a weight or a weight range, and a style.
struct font_decl {
    // The Contract alias; hosts bind this name to these bytes.
    struct slice name;
    // Its faces.
    struct font_face_decl_list faces;
    // Where.
    struct syntax_span span;
};

// A declared sound (LLP 1096 D1): a WAV under the app's `assets/`, which `playSound` and
// `playSounds` name by its path.
struct sound_decl {
    // App-relative WAV source, as `playSound` names it.
    struct slice source;
    // Where.
    struct syntax_span span;
};

// One face in a `FontDecl`.
struct font_face_decl {
    // CSS weights 1–1000, low and high, as `@font-face`'s `font-weight` descriptor: one
    // weight is both. `None` is the descriptor's `auto`, the file's own range (`font "Name" =
    // "path"`).
    struct u16_x2_option weight;
    // Italic, rather than normal.
    bool italic;
    // App-relative TTF/OTF source.
    struct slice source;
    // Where.
    struct syntax_span span;
};

// Wire carrier for an opaque `TypeExpr::Id` (LLP 1196 D2a).
enum id_carrier : uint8_t {
    // String-carried identifier (`Id<T>` / `Id<T, string>`).
    ID_CARRIER_STRING,
    // Number-carried identifier (`Id<T, number>`).
    ID_CARRIER_NUMBER,
};

struct type_expr_list {
    struct type_expr *at;
    uint32_t count, room;
};

struct type_expr_list_option {
    bool some;
    struct type_expr_list value;
};

enum type_expr_kind : uint8_t {
    TYPE_EXPR_ENUM,
    TYPE_EXPR_ID,
    TYPE_EXPR_NAMED,
    TYPE_EXPR_OPTION,
    TYPE_EXPR_LIST,
    TYPE_EXPR_BOUNDED_LIST,
    TYPE_EXPR_ACTION,
    TYPE_EXPR_INFER,
};
// A written type: `number`, `string`, `bool`, a shape or enum name, `Id<T>`, `option<T>`, `T[]`.
struct type_expr {
    enum type_expr_kind kind;
    union {
        // A finite string vocabulary, `enum<"a", "b">`.
        struct {
            struct slice_list values;
            struct syntax_span span;
        } enum_;
        // An opaque nominal identifier with an explicit wire carrier, `Id<T[,
        // string|number]>`.
        struct {
            struct slice entity;
            enum id_carrier carrier;
            struct syntax_span span;
        } id;
        // A named type: a primitive, shape, or payload enum.
        struct {
            struct slice name;
            struct syntax_span span;
        } named;
        // `option<T>`.
        struct {
            struct type_expr *item;
            struct syntax_span span;
        } option;
        // `T[]`.
        struct {
            struct type_expr *item;
            struct syntax_span span;
        } list;
        // `T[N]`, a list of at most `N` items.
        struct {
            struct type_expr *item;
            uint32_t maximum;
            struct syntax_span span;
        } bounded_list;
        // A typed or legacy wildcard action reference: `None` is legacy bare `action`,
        // `Some(vec![])` is explicit zero-arg `action()`, `Some(ts)` is `action(T1, T2)`
        // (`LLP 1223.001` D1).
        struct {
            struct type_expr_list_option params;
            struct syntax_span span;
        } action;
        // Inferred resource shape when `as shape T` is omitted and resolved from `source`
        // (`LLP 1223.001` D1).
        struct syntax_span infer;
    };
};

struct template_part_list {
    struct template_part *at;
    uint32_t count, room;
};

struct expr_list {
    struct expr *at;
    uint32_t count, room;
};

// A unary operator.
enum un_op : uint8_t {
    // `-`
    UN_OP_NEG,
    // `not` / `!`
    UN_OP_NOT,
};

// A binary operator.
enum bin_op : uint8_t {
    // `+`
    BIN_OP_ADD,
    // `-`
    BIN_OP_SUB,
    // `*`
    BIN_OP_MUL,
    // `/`
    BIN_OP_DIV,
    // `%`
    BIN_OP_REM,
    // `==`
    BIN_OP_EQ,
    // `!=`
    BIN_OP_NE,
    // `<`
    BIN_OP_LT,
    // `<=`
    BIN_OP_LE,
    // `>`
    BIN_OP_GT,
    // `>=`
    BIN_OP_GE,
    // `and` / `&&`
    BIN_OP_AND,
    // `or` / `||`
    BIN_OP_OR,
};

struct enum_match_arm_list {
    struct enum_match_arm *at;
    uint32_t count, room;
};

// Outcome state discriminator for `expr is Ok|Pending|Failed|Idle` (`LLP 1223.001` D1/D6).
enum outcome_variant : uint8_t {
    // Settled successfully with a value.
    OUTCOME_VARIANT_OK,
    // In-flight request.
    OUTCOME_VARIANT_PENDING,
    // Settled with a `Failure`.
    OUTCOME_VARIANT_FAILED,
    // Inactive gated resource or uninvoked mutation.
    OUTCOME_VARIANT_IDLE,
};

enum expr_kind : uint8_t {
    EXPR_NUMBER,
    EXPR_STR,
    EXPR_TEMPLATE,
    EXPR_BOOL,
    EXPR_NONE,
    EXPR_LIST,
    EXPR_SOME,
    EXPR_IDENT,
    EXPR_MEMBER,
    EXPR_RECORD_UPDATE,
    EXPR_CALL,
    EXPR_NAMED_ARG,
    EXPR_UNARY,
    EXPR_BINARY,
    EXPR_TERNARY,
    EXPR_MATCH,
    EXPR_PARSE_ID,
    EXPR_ENUM_VARIANT,
    EXPR_ENUM_MATCH,
    EXPR_HOLE,
    EXPR_OUTCOME_IS,
    EXPR_ARROW,
    EXPR_LET,
    EXPR_TYPED,
};
// An expression.
struct expr {
    enum expr_kind kind;
    union {
        // A number literal.
        struct {
            double value;
            struct syntax_span span;
        } number;
        // A string literal.
        struct {
            struct slice text;
            struct syntax_span span;
        } str;
        // A template string: literal and expression parts in order.
        struct {
            struct template_part_list parts;
            struct syntax_span span;
        } template;
        // `true` / `false`.
        struct {
            bool value;
            struct syntax_span span;
        } bool_;
        // `none`.
        struct syntax_span none;
        // `[a, b, c]`: a list of its items, which unify as the arms of `?:` do (LLP 1088
        // §9.1). `[]`'s element type comes from where it is written (the other arm of a
        // `match` or `?:`, a declared `T[]`, a write into the state it initializes).
        struct {
            struct expr_list items;
            struct syntax_span span;
        } list;
        // `some(expr)`.
        struct {
            struct expr *value;
            struct syntax_span span;
        } some;
        // A name.
        struct {
            struct slice name;
            struct syntax_span span;
        } ident;
        // `expr.field`.
        struct {
            struct expr *base;
            struct slice field;
            struct syntax_span span;
        } member;
        // `base with { field: expr, ... }`: immutable nominal record update (`LLP 1249`
        // D1).
        struct {
            // Base record expression (inferred as `Ty::Record(shape)`).
            struct expr *base;
            // Updated fields stored as `Expr::NamedArg(field, value, field_span)` in
            // source order.
            struct expr_list fields;
            // Span anchored at `with`.
            struct syntax_span span;
        } record_update;
        // `name(args)`.
        struct {
            struct slice name;
            struct expr_list args;
            struct syntax_span span;
        } call;
        // An authored named surface argument.
        struct {
            struct slice name;
            struct expr *value;
            struct syntax_span span;
        } named_arg;
        // A unary operation.
        struct {
            enum un_op op;
            struct expr *operand;
            struct syntax_span span;
        } unary;
        // A binary operation.
        struct {
            enum bin_op op;
            struct expr *left;
            struct expr *right;
            struct syntax_span span;
        } binary;
        // `cond ? a : b`.
        struct {
            struct expr *condition;
            struct expr *yes;
            struct expr *no;
            struct syntax_span span;
        } ternary;
        // `match subject { case some(x) => a, case none => b }`.
        struct {
            // Subject.
            struct expr *subject;
            // Bound name in the `some` arm.
            struct slice var;
            // `some` arm.
            struct expr *some;
            // `none` arm.
            struct expr *none;
            // Where.
            struct syntax_span span;
        } match;
        // Explicit ingress cast `parseId<Entity[, string|number]>(expr)` (LLP 1196 D2a).
        struct {
            // Entity tag name.
            struct slice entity;
            // Wire carrier.
            enum id_carrier carrier;
            // Underlying raw value expression.
            struct expr *expr;
            // Where.
            struct syntax_span span;
        } parse_id;
        // Tagged enum constructor `Enum.Variant` or `Enum.Variant(args…)` (LLP 1196 D2b).
        struct {
            // Enum type name.
            struct slice enum_name;
            // Variant name.
            struct slice variant;
            // Positional payload arguments (empty for a unit variant).
            struct expr_list args;
            // Where.
            struct syntax_span span;
        } enum_variant;
        // Exhaustive `match subject { case Variant(a, b) => expr, … }` over a payload
        // enum, string-vocab enum, or `Outcome` (LLP 1196 D2b, LLP 1223.001 D6).
        struct {
            // Subject expression.
            struct expr *subject;
            // Populated during normalization when matching an unshadowed `resource`
            // or `mutation`.
            struct outcome_subject *outcome;
            // Match arms in source order.
            struct enum_match_arm_list arms;
            // Where.
            struct syntax_span span;
        } enum_match;
        // Dev-only typed hole `?` (`LLP 1223.001` D1).
        struct syntax_span hole;
        // First-class `expr is Ok|Pending|Failed|Idle` predicate (`LLP 1223.001` D1/D6).
        struct {
            // Subject expression.
            struct expr *subject;
            // Variant tested.
            enum outcome_variant variant;
            // Where.
            struct syntax_span span;
        } outcome_is;
        // `(item, index) => body`: a callback, only ever the second argument of `map`,
        // `filter` or `sortBy` (LLP 1017.003 D1, LLP 1116.016 §5). Its zero to two
        // parameters are the item and its index.
        struct {
            // Parameter names, in order.
            struct slice_list params;
            // The one expression it returns.
            struct expr *body;
            // Where.
            struct syntax_span span;
        } arrow;
        // `value` evaluated once and bound to `name` in `body`. Compiler-only: no surface
        // syntax spells it. Expansion introduces it so a child's derive read twice, or a
        // `fn` call repeated, is computed and emitted once rather than copied into every
        // place it is read.
        struct {
            // The bound name.
            struct slice name;
            // Evaluated first, once.
            struct expr *value;
            // Where `name` is in scope.
            struct expr *body;
            // Where.
            struct syntax_span span;
        } let;
        // `value` as the declared type it fills. Compiler-only: no surface syntax spells
        // it. Expansion wraps a use's argument that holds a `none` or a `[]` in the
        // prop's declared type, so `C(o=none)` for `o: option<number>` is an
        // `option<number>` wherever the child reads it.
        struct {
            struct expr *value;
            struct type_expr type;
            struct syntax_span span;
        } typed;
    };
};

// `fn name(param: type, …): type = expr` — a pure function written in Contract: one expression
// over its parameters and the roster, expanded inline wherever it is called (LLP 1017 P5). No
// recursion, no loops, no state: the escape for a price string or a palette choice, not for a
// traversal, which is the data crate's.
struct fn_decl {
    // The name.
    struct slice name;
    // Typed parameters.
    struct syntax_ast_param_list params;
    // The declared result type.
    struct type_expr ret;
    // The body, one expression.
    struct expr body;
    // Where.
    struct syntax_span span;
};

// Wire profile for a declared `source` or `resource` (`LLP 1162.001`, `LLP 1210.000` D4.1).
enum source_profile : uint8_t {
    // Ordinary typed `as shape T` HTTP/JSON data source.
    SOURCE_PROFILE_SHAPE,
    // `as remote X3RS` first-party reactive-document screen stream.
    SOURCE_PROFILE_REMOTE_X3RS,
};

struct source_line_list {
    struct source_line *at;
    uint32_t count, room;
};

// `source name(param: type, …) as shape T` or `as remote X3RS` and its request's lines (LLP
// 1162.001 D1, LLP 1210.000 D4.1).
struct source_decl {
    // The source's name, which a `resource` or a `send` calls.
    struct slice name;
    // Typed parameters.
    struct syntax_ast_param_list params;
    // Declared reply profile (`shape` vs `remote X3RS`).
    enum source_profile profile;
    // The answer's shape (for `RemoteX3rs`, `string` carrying the wire/region handle).
    struct type_expr shape;
    // The request's lines, in order, as written; lowering reads them.
    struct source_line_list lines;
    // Whether `event_streams` in `app.json` names every resource that reads it. The compiler
    // sets this once it holds the manifest.
    bool streamed;
    // Where.
    struct syntax_span span;
};

struct source_word_list {
    struct source_word *at;
    uint32_t count, room;
};

// One line of a `source`: a key and the authored kinds of its words.
struct source_line {
    // The key.
    struct slice key;
    // Its words.
    struct source_word_list words;
    // Where.
    struct syntax_span span;
};

struct use_name_list {
    struct use_name *at;
    uint32_t count, room;
};

// `use A, B as C from "./file.contract"` — declarations of another Contract file, named one by
// one, each optionally renamed in this file (LLP 1017 P8, LLP 1091 D1/D2); never anything else
// (`contract-no-imports`).
struct use_decl {
    // The names, in order; at least one.
    struct use_name_list names;
    // The file, relative to this one.
    struct slice path;
    // `by platform`: a target's own sibling of the file replaces it (LLP 1091).
    bool by_platform;
    // Where.
    struct syntax_span span;
};

// One name a `use` brings: `Card`, or `Card as UiCard`.
struct use_name {
    // The declaration's name in the used file.
    struct slice name;
    // The name in this file, when `as` renames it.
    struct slice_option alias;
    // The declaration's name as written.
    struct syntax_span span;
};

// `style Name`, `style Child = Base with`, or `style name(p: T)` — a named set of style rows
// applied via `class=Name` or `style=[...]` (LLP 1017 P6, LLP 1223.001 D1).
struct style_decl {
    // The name.
    struct slice name;
    // Optional base style name for `style Child = Base with ...` inheritance.
    struct slice_option base;
    // Optional typed parameters for parameterized `style name(p: T)`.
    struct syntax_ast_param_list params;
    // The rows, as attributes (literal for static styles; may reference `params` when
    // parameterized).
    struct ast_attr_list attrs;
    // Conditional viewport rows in source order, before style inheritance.
    struct ast_attr_list media;
    // Where.
    struct syntax_span span;
};

struct keyframe_decl_list {
    struct keyframe_decl *at;
    uint32_t count, room;
};

// `keyframes Name`: CSS `@keyframes` (LLP 1055 D5).
struct keyframes_decl {
    // The name `animation-name` refers to.
    struct slice name;
    // The keyframes, in source order.
    struct keyframe_decl_list frames;
    // Where.
    struct syntax_span span;
};

// `timeline Name`: a clock timeline (LLP 1055.002 D1). Every animation on it starts in step with
// the others.
struct timeline_decl {
    // The name `animation-timeline` refers to.
    struct slice name;
    // Where.
    struct syntax_span span;
};

// One line of a `keyframes` declaration.
struct keyframe_decl {
    // Selectors as percentages: `from` is 0, `to` is 100.
    struct f64_list selectors;
    // The values, literal.
    struct ast_attr_list attrs;
    // Where.
    struct syntax_span span;
};

struct ast_field_list {
    struct ast_field *at;
    uint32_t count, room;
};

// `shape Name` with its fields.
struct ast_shape_decl {
    // The name.
    struct slice name;
    // Fields in declaration order.
    struct ast_field_list fields;
    // Where it was declared.
    struct syntax_span span;
};

struct variant_decl_list {
    struct variant_decl *at;
    uint32_t count, room;
};

// `enum Name` with its variants (LLP 1196 D2b).
struct ast_enum_decl {
    // The enum's name.
    struct slice name;
    // Variants in declaration order.
    struct variant_decl_list variants;
    // Where it was declared.
    struct syntax_span span;
};

// One variant of a payload-bearing `EnumDecl`.
struct variant_decl {
    // The variant's name.
    struct slice name;
    // Payload fields in declaration order (empty for a unit variant).
    struct ast_field_list fields;
    // Where it was declared.
    struct syntax_span span;
};

// One shape field.
struct ast_field {
    // Name.
    struct slice name;
    // Type.
    struct type_expr ty;
    // Where.
    struct syntax_span span;
};

// `state name = expr persist` (LLP 1116 D5): a root state the host keeps across launches; the
// state's name, and where `persist` is written.
struct persist {
    // The state's name.
    struct slice name;
    // Where `persist` is written.
    struct syntax_span span;
};

// `name = expr`.
struct ast_binding {
    // Name.
    struct slice name;
    // Initializer or body.
    struct expr expr;
    // Where.
    struct syntax_span span;
};

// A resource's placeholder: a source call, as a resource's value is (a record comes from a
// source), whose arguments are values — it reads no state, so the build answers it once for every
// launch.
struct placeholder {
    // The data source's name.
    struct slice source;
    // Argument expressions.
    struct expr_list args;
    // Where.
    struct syntax_span span;
};

struct placeholder_option {
    bool some;
    struct placeholder value;
};

struct expr_option {
    bool some;
    struct expr value;
};

// A resource's `for x in list [key=k]`: the element's name, the list, and the key that identifies
// an element's request, the element itself when none is written.
struct resource_each {
    // The element's name, which the arguments and the key read.
    struct slice item;
    // The list, read in the root's scope.
    struct expr list;
    // `key=`.
    struct expr_option key;
    // Where `for` is written.
    struct syntax_span span;
};

struct resource_each_option {
    bool some;
    struct resource_each value;
};

struct syntax_span_list {
    struct syntax_span *at;
    uint32_t count, room;
};

// The cursor binder is private to the request. Only `page` and `prev` bind in `next`.
struct resource_pages {
    // Name of the optional cursor in the source arguments.
    struct slice cursor;
    // Type of a continuation token, without its option wrapper.
    struct type_expr cursor_ty;
    // First parameter of `next`, bound to the reply.
    struct slice page;
    // Declaration ranges of the reply and optional cursor parameters.
    struct syntax_span_list params;
    // Optional second parameter, bound to the cursor used for that request.
    struct slice_option prev;
    // Returns the next token or `none` at the end of the sequence.
    struct expr next;
    // Positive literal bound on the number of committed pages.
    uint32_t max_pages;
    // Where `pages` is written.
    struct syntax_span span;
};

struct resource_pages_option {
    bool some;
    struct resource_pages value;
};

// `resource name = source(args) [with context, …] as shape T [else source(args)]`, or `resource
// name = source(args) for x in list [key=k] as shape T`.
struct resource_decl {
    // Name.
    struct slice name;
    // The data source's name.
    struct slice source;
    // Call arguments followed by request context expressions. Over a list, they read the
    // element by `ResourceEach::item`.
    struct expr_list args;
    // Number of call arguments when `with` is present; otherwise all arguments identify the
    // answer. @ref LLP 1027.005 D6.
    struct size_option identity;
    // The declared shape.
    struct type_expr shape;
    // `else source(args)` (LLP 1048.003 D6): what shows while the source hasn't answered.
    struct placeholder_option placeholder;
    // `for x in list [key=k]`: one request for each element (LLP 1017.000 P4c).
    struct resource_each_option each;
    // A bounded sequence of replies requested one page at a time.
    struct resource_pages_option pages;
    // `transient` (LLP 1156.005 D4): its answer is never kept across launches.
    bool transient;
    // Keep this surface reader's last publication for launch.
    bool keep;
    // `when cond` (LLP 1161.002): asked only while `cond` holds.
    struct expr_option gate;
    // Normalizing `is Idle` erases the resource name before placement is known.
    bool tests_idle;
    // Where.
    struct syntax_span span;
};

// How a mutation's sends overlap.
enum ast_mutation_mode : uint8_t {
    // A send forgets the one in flight: the newest wins (LLP 1016 §4).
    AST_MUTATION_MODE_NEWEST,
    // `queue`: one send in flight, later sends wait their turn in order (LLP 1092 D1, D2).
    AST_MUTATION_MODE_QUEUE,
    // `parallel`: every send is asked when it is made, and its reply lands whatever else is
    // out (LLP 1161.000 D1, D2).
    AST_MUTATION_MODE_PARALLEL,
};

struct slice_syntax_span_pair {
    struct slice first;
    struct syntax_span second;
};

struct slice_syntax_span_pair_option {
    bool some;
    struct slice_syntax_span_pair value;
};

// `mutation name as shape T` (LLP 1016): an `option<T>` slot, `none` at boot, that a `send` fills
// from an action.
struct mutation_decl {
    // Name.
    struct slice name;
    // The reply's shape, `T`.
    struct type_expr shape;
    // How its sends overlap: the newest wins, they wait their turn (`queue`), or they run
    // together (`parallel`).
    enum ast_mutation_mode mode;
    // `refreshes a, b`: resources the runner re-asks, forced, when a send to this mutation
    // runs and when its reply lands (LLP 1054.000.000 D1).
    struct slice_syntax_span_pair_list refreshes;
    // `then action`: run after each answer lands (LLP 1016.001), and where.
    struct slice_syntax_span_pair_option then;
    // Private action with the accepted failure as its only argument.
    struct slice_syntax_span_pair_option failed;
    // Where.
    struct syntax_span span;
};

struct type_expr_option {
    bool some;
    struct type_expr value;
};

// A typed parameter (`props` entry or action parameter).
struct syntax_ast_param {
    // Name.
    struct slice name;
    // Type, when written (action parameters may omit it).
    struct type_expr_option ty;
    // Where.
    struct syntax_span span;
};

struct stmt_list {
    struct stmt *at;
    uint32_t count, room;
};

// `action name(params)` with optional erased `requires` clauses and a body of statements.
struct ast_action {
    // Name.
    struct slice name;
    // Parameters.
    struct syntax_ast_param_list params;
    // Erased preconditions (`requires <expr>`, LLP 1196 D3b); compiles to nothing at runtime.
    struct requires_clause_list requires;
    // Statements.
    struct stmt_list body;
    // Where.
    struct syntax_span span;
};

// One slot an action body assigns (`x = …`) or sends (`send m = …`).
struct effect {
    // The state or mutation.
    struct slice target;
    // The statement.
    struct syntax_span span;
    // `send`, not an assignment.
    bool send;
    // Whether this send supplies a local key.
    bool keyed;
    // The outermost call it is made through (the callee, the call's span), when a called
    // action makes it (LLP 1089 D5).
    struct slice_syntax_span_pair_option call;
};

struct slice_stmt_list_pair {
    struct slice first;
    struct stmt_list second;
};

struct stmt_match_arm_list {
    struct stmt_match_arm *at;
    uint32_t count, room;
};

struct syntax_span_option {
    bool some;
    struct syntax_span value;
};

enum stmt_kind : uint8_t {
    STMT_LET,
    STMT_ASSIGN,
    STMT_COMMAND,
    STMT_SEND,
    STMT_REFRESH,
    STMT_MORE,
    STMT_RETRY,
    STMT_IF,
    STMT_MATCH,
    STMT_MATCH_ARMS,
    STMT_CALL,
};
// A statement in an action body.
struct stmt {
    enum stmt_kind kind;
    union {
        // `let name = expr` (LLP 1035.005.000 D2): an immutable local, read by the
        // statements after it in its block and the blocks nested there.
        struct {
            // The local.
            struct slice name;
            // Its value, evaluated once where the statement stands.
            struct expr expr;
            // The name.
            struct syntax_span span;
        } let;
        // `slot = expr`.
        struct {
            // The slot.
            struct slice target;
            // The value.
            struct expr expr;
            // Where.
            struct syntax_span span;
        } assign;
        // `name(args)` — a command (capability call).
        struct {
            // The capability.
            struct slice name;
            // Arguments.
            struct expr_list args;
            // Where.
            struct syntax_span span;
        } command;
        // `send target = source(args)` — the mutation's request (LLP 1016).
        struct {
            // The mutation.
            struct slice target;
            // The data source.
            struct slice source;
            // Arguments.
            struct expr_list args;
            // Local identity for a parallel send, separate from the request.
            struct expr_option key;
            // Where.
            struct syntax_span span;
        } send;
        // `refresh target` — re-request a resource with its current arguments.
        struct {
            // The resource.
            struct slice target;
            // Where.
            struct syntax_span span;
        } refresh;
        // `more target` requests the next page of an idle resource.
        struct {
            // The paginated resource.
            struct slice target;
            // Where.
            struct syntax_span span;
        } more;
        // `retry target` repeats a failed resource request.
        struct {
            // The resource.
            struct slice target;
            // Where.
            struct syntax_span span;
        } retry;
        // `if cond` … `else` … — a branch of statements (LLP 1017 P2).
        struct {
            // The condition, a bool.
            struct expr cond;
            // When true.
            struct stmt_list then;
            // When false; may be empty.
            struct stmt_list otherwise;
            // Where.
            struct syntax_span span;
        } if_;
        // `match subject` with `case some(x)` and `case none` blocks of statements (LLP
        // 1017 P2).
        struct {
            // The option.
            struct expr subject;
            // The bound name and the `some` block.
            struct slice_stmt_list_pair some;
            // The `none` block.
            struct stmt_list none;
            // Where.
            struct syntax_span span;
        } match;
        // Multi-arm exhaustive `match` over `Outcome`, tagged `enum`, or string-vocab
        // `enum` (`LLP 1223.001` D1/D6).
        struct {
            // Subject expression.
            struct expr subject;
            // Populated during normalization when matching an unshadowed `resource`
            // or `mutation`.
            struct outcome_subject *outcome;
            // Match arms in source order.
            struct stmt_match_arm_list arms;
            // Where.
            struct syntax_span span;
        } match_arms;
        // A call of an action, expanded in place (LLP 1089 D2, D8): the callee's
        // statements, run where the call stands in the caller's one commit, reading the
        // state the action started with. The parser never makes one; expansion turns a
        // `name(args)` statement naming an action of the same component, an `action` prop
        // or an injected action into one (`crate::inline::calls`).
        struct {
            // The callee: an action of the expanded root.
            struct slice action;
            // The callee's whole argument list, in its parameters' order: a lifted
            // callee's capture parameters, the arguments curried where the action was
            // passed, then the call's own (the last `authored`).
            struct expr_list args;
            // The callee's statements, every name it binds renamed apart, its
            // parameters first as `let`s of `args`. One block: its locals drop before
            // the statement after the call.
            struct stmt_list body;
            // How many arguments the call itself writes.
            size_t authored;
            // How many of the callee's own parameters were curried where it was
            // passed (`close=dismiss("photo")`); 0 for a same-component call.
            size_t curried;
            // The prop's or the `provide`'s binding (`go=move(id)`), for a prop or
            // inject call.
            struct syntax_span_option binding;
            // Where.
            struct syntax_span span;
        } call;
    };
};

// A task's schedule.
enum task_kind : uint8_t {
    // `every(ms, action)`: fires at boot+ms, then every ms.
    TASK_KIND_EVERY,
    // `after(ms, action)`: fires once at boot+ms, then is spent.
    TASK_KIND_AFTER,
    // `every(frame, action)`: fires once per presented frame (LLP 1073); the timer's
    // expression is a placeholder `0`.
    TASK_KIND_FRAME,
    // `change(action)`: once after activation or a changed key, without a delay.
    TASK_KIND_CHANGE,
};

struct expr_slice_syntax_span_triple {
    struct expr first;
    struct slice second;
    struct syntax_span third;
};

struct slice_expr_syntax_span_triple_list {
    struct slice_expr_syntax_span_triple *at;
    uint32_t count, room;
};

// `task name mount` (or `when cond`, `key=expr` or both) with `every(ms, action)`, `every(frame,
// action)`, `after(ms, action)` or keyed `change(action)`.
struct task {
    // Name.
    struct slice name;
    // The timer or keyed change schedule.
    enum task_kind kind;
    // `when cond`: the timer exists while `cond` holds (LLP 1092 D7); `None` for `mount` and
    // for `key=` alone (`when true`).
    struct expr_option gate;
    // `key=expr`: a new key restarts the timer or queues a change action, as a `for` key
    // makes a new row (LLP 1092 D7).
    struct expr_option key;
    // `(ms, action)` and the entry's span.
    struct expr_slice_syntax_span_triple timer;
    // Named scheduling options, validated by lowering.
    struct slice_expr_syntax_span_triple_list options;
    // Where.
    struct syntax_span span;
};

struct slice_ast_node_list_pair {
    struct slice first;
    struct ast_node_list second;
};

struct view_match_arm_list {
    struct view_match_arm *at;
    uint32_t count, room;
};

enum ast_node_kind : uint8_t {
    AST_NODE_ELEMENT,
    AST_NODE_USE,
    AST_NODE_CHILDREN,
    AST_NODE_WHEN,
    AST_NODE_EACH,
    AST_NODE_MATCH,
    AST_NODE_MATCH_ARMS,
    AST_NODE_EMPTY,
    AST_NODE_HOLE,
    AST_NODE_LET,
    AST_NODE_WITH_STYLE,
    AST_NODE_SECTION,
    AST_NODE_SLOT,
};
// A view node.
struct ast_node {
    enum ast_node_kind kind;
    union {
        // `tag positional attr=expr …` with children.
        struct {
            // The tag.
            struct slice tag;
            // Positional arguments (a `text` literal, for instance).
            struct expr_list positional;
            // Named attributes.
            struct ast_attr_list attrs;
            // Children.
            struct ast_node_list children;
            // Where.
            struct syntax_span span;
            // The inliner's (LLP 1035.005 D3): the index into `Expanded::instances`
            // of the component instantiation this element was expanded in — the
            // root's own elements are 0, a used component's are its use's; 0 as
            // parsed. The development map and refusal diagnostics read it.
            uint32_t instance;
        } element;
        // `Name(arg=expr, …)`, with the nodes indented under it filling the component's
        // `slot` (LLP 1017 P4b).
        struct {
            // The component.
            struct slice name;
            // Named arguments.
            struct ast_attr_list args;
            // The slot's fill; empty when nothing is indented under the use.
            struct ast_node_list children;
            // Where.
            struct syntax_span span;
        } use;
        // `children` — where a `slot` component's use puts the nodes indented under it
        // (LLP 1017 P4b).
        struct {
            // Where.
            struct syntax_span span;
        } children;
        // `if cond … else …`. `tag` is the inliner's, as on `Each`: its arms own the
        // state of the children used in them; 0 as parsed.
        struct {
            // The inliner's tag.
            uint32_t tag;
            // Condition.
            struct expr cond;
            // Then-branch.
            struct ast_node_list then;
            // Else-branch (possibly empty).
            struct ast_node_list otherwise;
            // Where.
            struct syntax_span span;
        } when;
        // `for x in list key=expr`, or `for x, i in list key=expr` binding the item's
        // position too (LLP 1062 D8). `tag` is the inliner's: unique per region (`for`,
        // `if`, `match`) in the expanded root, so a lifted slot can name the region that
        // owns it before regions exist (LLP 1017 P4c); 0 as parsed.
        struct {
            // The inliner's tag.
            uint32_t tag;
            // The item variable.
            struct slice var;
            // The position variable, a number from 0, when named.
            struct slice_option index;
            // The list.
            struct expr list;
            // The key expression (may name `var`).
            struct expr key;
            // Body.
            struct ast_node_list body;
            // Where.
            struct syntax_span span;
        } each;
        // `match subject` with `case some(x)` and `case none` arms; `tag` as on `When`.
        struct {
            // The inliner's tag.
            uint32_t tag;
            // The subject.
            struct expr subject;
            // The bound name and body of `case some(x)`.
            struct slice_ast_node_list_pair some;
            // The body of `case none`.
            struct ast_node_list none;
            // Where.
            struct syntax_span span;
        } match;
        // Multi-arm exhaustive view `match` over `Outcome`, tagged `enum`, or
        // string-vocab `enum` (`LLP 1223.001` D1/D6).
        struct {
            // The inliner's tag (arm `i` owns `Owner::Arm { tag, arm: i as u8 }`).
            uint32_t tag;
            // Subject expression.
            struct expr subject;
            // Populated during normalization when matching an unshadowed `resource`
            // or `mutation`.
            struct outcome_subject *outcome;
            // Match arms in source order.
            struct view_match_arm_list arms;
            // Where.
            struct syntax_span span;
        } match_arms;
        // Explicit empty view branch (`empty`, `LLP 1223.001` D1).
        struct syntax_span empty;
        // Dev-only view-position typed hole (`?`, `LLP 1223.001` D1).
        struct syntax_span hole;
        // View-local `let name = value` scoped over trailing sibling nodes (`LLP
        // 1223.001` D1/D5).
        struct {
            // Local binder name.
            struct slice name;
            // Bound value expression.
            struct expr value;
            // Trailing sibling nodes in scope of `name`.
            struct ast_node_list body;
            // Where.
            struct syntax_span span;
        } let;
        // Lexical inherited style block `with style(...) { ... }` (`LLP 1223.001` D1/D2).
        struct {
            // Inherited/contextual style rows.
            struct ast_attr_list attrs;
            // Child nodes inheriting these defaults.
            struct ast_node_list body;
            // Where.
            struct syntax_span span;
        } with_style;
        // `@section` child block (`@header`, `@sticky`, `@grid`, `@rows`, `@empty`, or
        // named slot fill, `LLP 1223.001` D1).
        struct {
            // Section name without leading `@`.
            struct slice name;
            // Optional section attributes (e.g. `columns=2, gap=12px` on `@grid`).
            struct ast_attr_list attrs;
            // Optional `when cond` guard.
            struct expr_option when;
            // Section body nodes.
            struct ast_node_list body;
            // Where.
            struct syntax_span span;
        } section;
        // Component-body named slot placeholder `@name` (or default when `None`, `LLP
        // 1223.001` D1).
        struct {
            // Named slot identifier without leading `@`.
            struct slice_option name;
            // Where.
            struct syntax_span span;
        } slot;
    };
};

// `name=expr`.
struct ast_attr {
    // Name.
    struct slice name;
    // Value.
    struct expr value;
    // Where.
    struct syntax_span span;
    // Whether the author wrote it (LLP 1115.000 D2): the parser's are; a row the compiler
    // adds to an element (a sheet's, an implied one) is not.
    bool written;
};

struct collection_decl_list {
    struct collection_decl *at;
    uint32_t count, room;
};

struct syntax_span_collection_write_map {
    struct syntax_span_collection_write_map_entry *at;
    uint32_t count, room;
};

struct collection_syntax {
    struct collection_decl_list declarations;
    struct syntax_span_collection_write_map writes;
    struct syntax_span_list reads;
};

// Additional collection forms. The parser reads the words and the census parses each example.
enum collection_form : uint8_t {
    // `key (a, b)`: a two-field key, opened after `key`.
    COLLECTION_FORM_COMPOSITE_KEY,
    // `order served`: the rows in the order the reply holds them.
    COLLECTION_FORM_SERVED_ORDER,
    // `<field> from "<pointer>"`: a field read at a JSON Pointer inside its row.
    COLLECTION_FORM_MAPPED_FIELD,
    // An account owns these rows and they remain sealed after sign-out.
    COLLECTION_FORM_ACCOUNT_PARTITION,
};

enum source_word_kind : uint8_t {
    SOURCE_WORD_BARE,
    SOURCE_WORD_QUOTED,
    SOURCE_WORD_NUMBER,
    SOURCE_WORD_API_BASE,
};
// One argument of a source line.
struct source_word {
    enum source_word_kind kind;
    union {
        // An unquoted keyword or identifier.
        struct slice bare;
        // The decoded contents of a quoted string.
        struct slice quoted;
        // The authored spelling of a number.
        struct slice number;
        // A build setting followed by the optional endpoint path until the loader
        // resolves it.
        struct slice api_base;
    };
};

// Optional forms of a declared source.
enum source_form : uint8_t {
    // `socket` names the connection that accepts a JSON message.
    SOURCE_FORM_SOCKET,
    // `next` selects a cursor pointer or a Link header.
    SOURCE_FORM_PAGED,
    // The fallback member of an HTTP error body.
    SOURCE_FORM_REFUSAL,
    // `live` keeps the answer on screen up to date (LLP 1016.004).
    SOURCE_FORM_LIVE,
    // `timeout` limits one whole request (LLP 1162.002).
    SOURCE_FORM_TIMEOUT,
};

// `from <source>(…)`: the declared source that serves the collection's rows.
struct served_from {
    // The source's name.
    struct slice source;
    // The authored source name.
    struct syntax_span span;
    // The call's arguments; a served collection's source takes none in this slice.
    struct expr_list arguments;
};

// `<field> from "<pointer>"`: a served collection field read at a JSON Pointer inside its row.
struct collection_field_path {
    // The declared shape field name.
    struct slice field;
    // The authored field name's range.
    struct syntax_span field_span;
    // The authored RFC 6901 JSON Pointer inside each row.
    struct slice pointer;
    // The authored pointer literal's range.
    struct syntax_span pointer_span;
};

// An origin partition sealed for its account at sign-out.
struct collection_partition {
    // The partition clause's range.
    struct syntax_span span;
};

struct served_from_option {
    bool some;
    struct served_from value;
};

struct collection_partition_option {
    bool some;
    struct collection_partition value;
};

struct collection_field_path_list {
    struct collection_field_path *at;
    uint32_t count, room;
};

// One collection and its single order (LLP 1172.026.006): its rows are the origin's, or a
// declared source's when it is served.
struct collection_decl {
    // The collection's name.
    struct slice name;
    // Its declared row shape.
    struct slice shape;
    // The authored shape name.
    struct syntax_span shape_span;
    // The first (or sole) field holding each row's key: a string, or for a served collection
    // a number.
    struct slice key;
    // The `key` keyword's range.
    struct syntax_span key_kw_span;
    // Optional second key field for a served collection's two-field composite key.
    struct slice_syntax_span_pair_option second_key;
    // The first field in the key order, or empty for `order served`.
    struct slice order;
    // Whether the order is descending.
    bool descending;
    // Whether the collection keeps the order the server served (`order served`).
    bool order_served;
    // The order keyword, or the key if the order is implicit.
    struct syntax_span order_span;
    // The declaration keyword.
    struct syntax_span span;
    // The authority word, or the key line for a collection with implicit origin authority.
    struct syntax_span origin_span;
    // A served collection's source; none for an origin collection.
    struct served_from_option served;
    // Whether the origin belongs to an account.
    struct collection_partition_option partition;
    // The authored first key field.
    struct syntax_span key_span;
    // Per-field JSON Pointer mappings declared inside a served collection block.
    struct collection_field_path_list field_paths;
};

// The point operation requested by a collection write.
enum collection_op : uint8_t {
    // Insert a row with a generated key.
    COLLECTION_OP_ADD,
    // Store a row with a supplied key.
    COLLECTION_OP_PUT,
    // Change the named fields of the row at a key.
    COLLECTION_OP_SET,
    // Remove a row by key.
    COLLECTION_OP_REMOVE,
};

// Authored operands beside a write statement's argument expressions.
struct collection_write {
    // The action containing the authored statement.
    struct syntax_span action;
    // The collection being written.
    struct slice target;
    // The collection name's range.
    struct syntax_span target_span;
    // The requested point operation.
    enum collection_op op;
    // The operation's name, where a refusal of the call as a whole points.
    struct syntax_span op_span;
    // An optional status name and its range.
    struct slice_syntax_span_pair_option result;
};

enum property_kind_kind : uint8_t {
    PROPERTY_KIND_ALWAYS,
    PROPERTY_KIND_AFTER,
    PROPERTY_KIND_CLOCK,
    PROPERTY_KIND_NEVER_REFUSES,
};
// The observations a property quantifies over.
struct property_kind {
    enum property_kind_kind kind;
    union {
        // An input committing this handler, followed by its landing.
        struct slice after;
    };
};

struct property_line_list {
    struct property_line *at;
    uint32_t count, room;
};

// A property in a test file (LLP 1148 D1).
struct property_decl {
    // Declaration location.
    struct syntax_span span;
    // When this property is checked.
    struct property_kind kind;
    // Authored name; for `never refuses`, the action's name.
    struct slice name;
    // Predicates in source order.
    struct property_line_list lines;
};

enum property_value_kind : uint8_t {
    PROPERTY_VALUE_NUMBER,
    PROPERTY_VALUE_STRING,
    PROPERTY_VALUE_BOOL,
    PROPERTY_VALUE_NONE,
    PROPERTY_VALUE_SOME,
    PROPERTY_VALUE_EMPTY_LIST,
};
// A literal in the property vocabulary.
struct property_value {
    enum property_value_kind kind;
    union {
        // A binary64 number.
        double number;
        // A string.
        struct slice string;
        // A boolean.
        bool bool_;
    };
};

struct property_value_list {
    struct property_value *at;
    uint32_t count, room;
};

enum property_test_kind : uint8_t {
    PROPERTY_TEST_EQUAL,
    PROPERTY_TEST_OLD,
    PROPERTY_TEST_ADD,
    PROPERTY_TEST_SUBTRACT,
    PROPERTY_TEST_NOT_OLD,
    PROPERTY_TEST_IN,
    PROPERTY_TEST_AT_LEAST,
    PROPERTY_TEST_AT_MOST,
    PROPERTY_TEST_WHOLE,
    PROPERTY_TEST_STAYS,
};
// A test of one value, optionally against its previous observation.
struct property_test {
    enum property_test_kind kind;
    union {
        // Exact printed value.
        struct property_value equal;
        // Previous number plus this number, in binary64.
        double add;
        // Previous number minus this number, in binary64.
        double subtract;
        // Membership by value or option kind.
        struct property_value_list in;
        // IEEE greater than or equal.
        double at_least;
        // IEEE less than or equal.
        double at_most;
        // Once this value is seen, the next observation retains it.
        struct property_value stays;
    };
};

enum property_form_kind : uint8_t {
    PROPERTY_FORM_HOLD,
    PROPERTY_FORM_EXPR,
    PROPERTY_FORM_ONLY_WRITES,
    PROPERTY_FORM_COMMAND,
};
// A property line's parsed form.
struct property_form {
    enum property_form_kind kind;
    union {
        // A whole root state or derive value.
        struct {
            // Bare root name.
            struct slice name;
            // Test of its observation.
            struct property_test test;
        } hold;
        // Generalized boolean expression predicate (`expect <expr>`, LLP 1196 D3b).
        // Inside `after`, `old(slot)` reads the pre-state value of `slot`.
        struct expr expr;
        // Every changed root slot belongs to this set; empty means `writes none`.
        struct slice_list only_writes;
        // A host command emitted by the step or pair.
        struct {
            // Command name.
            struct slice name;
            // Literal arguments in order.
            struct property_value_list args;
        } command;
    };
};

// One predicate and its authored location.
struct property_line {
    // Line location.
    struct syntax_span span;
    // Parsed predicate.
    struct property_form form;
};

// An erased `requires <expr>` precondition clause on a component or action (LLP 1196 D3b).
struct requires_clause {
    // Boolean precondition expression.
    struct expr expr;
    // Where.
    struct syntax_span span;
};

enum template_part_kind : uint8_t {
    TEMPLATE_PART_TEXT,
    TEMPLATE_PART_EXPR,
};
// One part of a template string.
struct template_part {
    enum template_part_kind kind;
    union {
        // Literal text.
        struct slice text;
        // `${expr}`.
        struct expr expr;
    };
};

enum field_literal_kind : uint8_t {
    FIELD_LITERAL_BOOL,
    FIELD_LITERAL_NUMBER,
    FIELD_LITERAL_STRING,
    FIELD_LITERAL_NONE,
    FIELD_LITERAL_EMPTY_LIST,
};
// The literal forms supported at all record boundaries.
struct field_literal {
    enum field_literal_kind kind;
    union {
        // A truth value.
        bool bool_;
        // Keep the digits for collections whose keys distinguish numeric spellings.
        struct {
            double first;
            struct slice second;
        } number;
        // Unescaped string contents.
        struct slice string;
    };
};

// A scalar field initializer, checked where the shape is declared.
struct field_default {
    // The literal before lifting it into an option.
    struct field_literal literal;
    // Whether the field is optional.
    bool optional;
    // The first token of the literal.
    struct syntax_span span;
};

// Resolved resource or mutation subject attached to an `Outcome` `match` (`LLP 1223.001` D6).
struct outcome_subject {
    // Resource or mutation identifier (rewritten to lifted name on route-resource lifting).
    struct slice name;
    // `true` when matching a `mutation`, `false` when matching a `resource`.
    bool is_mutation;
    // For gated `resource ... when cond`, the hoisted gate expression (`__gate_<r>`).
    struct expr *gate;
};

enum match_pattern_kind : uint8_t {
    MATCH_PATTERN_VARIANT,
    MATCH_PATTERN_STR_LITS,
    MATCH_PATTERN_WILDCARD,
};
// Pattern on a multi-arm `match` over `Outcome`, tagged `enum`, or string-vocab `enum` (`LLP
// 1223.001` D6).
struct match_pattern {
    enum match_pattern_kind kind;
    union {
        // `[Enum.]Variant[(a, b)]` (covers tagged `enum` variants and `Outcome`
        // `Ok`/`Pending`/`Failed`/`Idle`).
        struct {
            // Optional enum qualifier written before `.Variant`.
            struct slice_option qualifier;
            // Variant name.
            struct slice variant;
            // Bound payload names in positional order.
            struct slice_list bindings;
        } variant;
        // One or more string-vocabulary literal patterns (`"featured"` or `"price-asc" |
        // "price-desc"`).
        struct slice_list str_lits;
    };
};

// One arm of an `crate::ast::Expr::EnumMatch` (`LLP 1196` D2b, `LLP 1223.001` D6).
struct enum_match_arm {
    // Pattern matched by this arm.
    struct match_pattern pattern;
    // Arm expression.
    struct expr body;
    // Where.
    struct syntax_span span;
};

// One arm of a view `Node::MatchArms` (`LLP 1223.001` D1/D6).
struct view_match_arm {
    // Pattern matched by this arm.
    struct match_pattern pattern;
    // Arm view body.
    struct ast_node_list body;
    // Where.
    struct syntax_span span;
};

// One arm of an action `Stmt::MatchArms` (`LLP 1223.001` D1/D6).
struct stmt_match_arm {
    // Pattern matched by this arm.
    struct match_pattern pattern;
    // Arm statement body.
    struct stmt_list body;
    // Where.
    struct syntax_span span;
};

struct preview_decl_list {
    struct preview_decl *at;
    uint32_t count, room;
};

// What a preview compiles from when the file has components that calls size.
struct unsized {
    // The components as written.
    struct ast_component_list components;
    // The previews as written.
    struct preview_decl_list previews;
};

// A component's `bind value = edit`, resolved against its declared props.
struct binding_pair {
    // Index of the value prop.
    size_t value;
    // Index of the action prop.
    size_t edit;
    // Location of the declaration.
    struct syntax_span span;
};

struct slice_slice_pair_expr_map {
    struct slice_slice_pair_expr_map_entry *at;
    uint32_t count, room;
};

struct slice_syntax_span_map {
    struct slice_syntax_span_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_pair_field_default_map {
    struct slice_slice_pair_field_default_map_entry *at;
    uint32_t count, room;
};

struct slice_enum_vocab_map {
    struct slice_enum_vocab_map_entry *at;
    uint32_t count, room;
};

struct scalar_refinement_list {
    struct scalar_refinement *at;
    uint32_t count, room;
};

struct slice_slice_pair_fragment_decl_map {
    struct slice_slice_pair_fragment_decl_map_entry *at;
    uint32_t count, room;
};

struct slice_named_slot_list_map {
    struct slice_named_slot_list_map_entry *at;
    uint32_t count, room;
};

struct slice_chrome_decl_map {
    struct slice_chrome_decl_map_entry *at;
    uint32_t count, room;
};

struct assert_decl_list {
    struct assert_decl *at;
    uint32_t count, room;
};

struct assert_scenario_decl_list {
    struct assert_scenario_decl *at;
    uint32_t count, room;
};

struct app_capability_list {
    struct app_capability *at;
    uint32_t count, room;
};

// Capability-closed explicit root declaration (`app RootComponent uses [...]`).
struct app_decl {
    // Explicit root component name.
    struct slice root;
    // Allowed capability grants.
    struct app_capability_list capabilities;
    // Declaration span.
    struct syntax_span span;
};

struct app_decl_option {
    bool some;
    struct app_decl value;
};

struct slice_type_expr_map {
    struct slice_type_expr_map_entry *at;
    uint32_t count, room;
};

struct data_decl_list {
    struct data_decl *at;
    uint32_t count, room;
};

// Parts of this origin served by other sites.
struct external_paths {
    // Whole path prefixes, including their descendants.
    struct slice_list prefixes;
    // Individual paths, including the root when another site serves it.
    struct slice_list exact;
};

// Top-level and component-level Contract vNext metadata carried beside a `crate::File`.
struct v_next_syntax {
    // At least one element has width rows to fold after module resolution.
    bool element_media;
    // Root resource selected after merging styles and expanding fragments.
    struct slice_option media_viewport;
    // Props and injects share a namespace and a file-scoped default per name.
    struct slice_slice_pair_expr_map prop_defaults;
    // Where a component declares `style: sizing?`, by the component's name.
    struct slice_syntax_span_map sized;
    // The components and previews before their calls' sizes became numbers.
    struct unsized *unsized_app;
    // Default shape field literals keyed by `(shape_name, field_name)`.
    struct slice_slice_pair_field_default_map field_defaults;
    // The most UTF-8 bytes that the server takes for a field, keyed like `field_defaults`: a
    // generated client writes it after the field, as `// 1 to 120 bytes.`
    struct slice_slice_pair_u32_map byte_bounds;
    // Shorthand string-vocabulary enums (`enum Sort = *"featured" | "price-asc"`).
    struct slice_enum_vocab_map enum_vocabs;
    // Inline bounded scalar refinements (`number where lo..hi`, `string where !isEmpty`).
    struct scalar_refinement_list refinements;
    // Component-local pure `fragment` declarations keyed by `(component, fragment)`.
    struct slice_slice_pair_fragment_decl_map fragments;
    // Named `@section` slots declared by custom components.
    struct slice_named_slot_list_map named_slots;
    // Pure upward `chrome` declarations keyed by component name.
    struct slice_chrome_decl_map chrome;
    // Compile-time normalizing assertions (`assert lhs === rhs` / `assert expr`).
    struct assert_decl_list asserts;
    // Build-time pure component state-transition assertions (`LLP 1223.002` D2).
    struct assert_scenario_decl_list assert_scenarios;
    // Source-resident component preview declarations (`preview "Name" (...)`).
    struct preview_decl_list previews;
    // Root providers synthesized for omitted actions in a verified preview. A slot can supply
    // the real action in its own fill.
    struct size_range preview_fallbacks;
    // Explicit root & capability header (`app Root uses [...]`).
    struct app_decl_option app;
    // Spans of dev-only typed holes (`?`) written in the file.
    struct syntax_span_list holes;
    // Build settings read by shared `api` URLs, including groups with absolute endpoints.
    struct slice_syntax_span_pair_list api_settings;
    // `api` endpoint aliases `(api_name, endpoint_name) -> lowered_source_name`.
    struct slice_slice_pair_slice_map api_aliases;
    // Declared `source` return shapes keyed by lowered source name (for `resource` shape
    // inference).
    struct slice_type_expr_map source_shapes;
    // Build-time typed static data declarations (`data name: T from "./path"`, `LLP 1234`).
    struct data_decl_list data_decls;
    // Evaluated static route page slugs keyed by route name (`pages=<pure-expr>`, `LLP
    // 1235`).
    struct slice_slice_list_map route_static_pages;
    // Same-origin links admitted after merging a web entry's source files.
    struct external_paths external_paths;
    // Retain every call to a component compiled once, set by `inline::or_shared`.
    bool share_all_calls;
    // Keep the frame of a component that a call gives a key, also where its body loses a
    // style of the caller. Set for a page that is refused otherwise.
    bool keep_keyed_calls;
};

// A slot a component declares by name (`@footer: view` or `slot footer`).
struct named_slot {
    // Its name, without the `@`.
    struct slice name;
    // Whether every use must fill it: declared `@footer: view`, without `?`.
    bool required;
};

// Admitted static data file format (`LLP 1234` D1).
enum static_data_format : uint8_t {
    // Strict RFC 8259 JSON (`.json`), validated against the declared Contract type.
    STATIC_DATA_FORMAT_JSON,
    // UTF-8 text (`.md` or `.txt`), bound as `string` (or `string where !isEmpty`).
    STATIC_DATA_FORMAT_TEXT,
};

// Contents of a static data file loaded by the Contract file driver (`LLP 1234` D2).
struct loaded_data_file {
    // Format selected by the resolved file extension.
    enum static_data_format format;
    // Public display path relative to the app or package root (for diagnostics).
    struct slice display_path;
    // Full UTF-8 file contents, loaded under the 16 MiB cap.
    struct slice text;
};

struct loaded_data_file_option {
    bool some;
    struct loaded_data_file value;
};

// Build-time typed static data binding:
// - `data name: T from "./path"` (`LLP 1234` D1)
// - `data name: T = expr` (`LLP 1254.001` D1)
struct data_decl {
    // Binding name (lives in `Kind::Call`, rescoped across `use` boundaries).
    struct slice name;
    // Declared Contract type (validated against file contents or inline expr in
    // `contract/types`).
    struct type_expr ty;
    // Relative path specifier written after `from` (empty when `inline_expr` is `Some`).
    struct slice path;
    // Optional pure constant inline initializer (`data name: T = expr`, `LLP 1254.001` D1).
    struct expr_option inline_expr;
    // Declaration span.
    struct syntax_span span;
    // Span of the path string literal or inline initializer expression.
    struct syntax_span path_span;
    // File contents loaded by the driver (`None` in standalone text-only compiles or inline
    // `data`).
    struct loaded_data_file_option loaded;
};

// Finite string vocabulary with an optional `*` default (`enum Sort = *"featured" |
// "price-asc"`).
struct enum_vocab {
    // Distinct allowed string values in declaration order.
    struct slice_list values;
    // Optional default value marked with `*`.
    struct slice_option default_;
    // Declaration span.
    struct syntax_span span;
};

enum refinement_target_kind : uint8_t {
    REFINEMENT_TARGET_SHAPE_FIELD,
    REFINEMENT_TARGET_PROP,
    REFINEMENT_TARGET_STATE,
    REFINEMENT_TARGET_FN_PARAM,
    REFINEMENT_TARGET_FN_RET,
    REFINEMENT_TARGET_ACTION_PARAM,
    REFINEMENT_TARGET_DATA,
};
// Typed declaration site to which a `ScalarRefinement` attaches (`LLP 1223.002` D3).
struct refinement_target {
    enum refinement_target_kind kind;
    union {
        // Field of a declared `shape`.
        struct {
            // Shape name.
            struct slice shape;
            // Field name.
            struct slice field;
        } shape_field;
        // Component `prop` / `in` parameter.
        struct {
            // Component name.
            struct slice component;
            // Prop name.
            struct slice prop;
        } prop;
        // Component `state` slot.
        struct {
            // Component name.
            struct slice component;
            // State name.
            struct slice state;
        } state;
        // Parameter of a top-level `fn`.
        struct {
            // Function name.
            struct slice func;
            // Parameter name.
            struct slice param;
        } fn_param;
        // Return type of a top-level `fn`.
        struct {
            // Function name.
            struct slice func;
        } fn_ret;
        // Parameter of a component `action`.
        struct {
            // Component name.
            struct slice component;
            // Action name.
            struct slice action;
            // Parameter name.
            struct slice param;
        } action_param;
        // Top-level build-time `data` binding (`LLP 1234` D3).
        struct {
            // Binding name.
            struct slice name;
        } data;
    };
};

enum refinement_kind_kind : uint8_t {
    REFINEMENT_KIND_RANGE,
    REFINEMENT_KIND_NON_EMPTY,
};
// Bounded predicate admitted on scalar types (`LLP 1218.000` D2).
struct refinement_kind {
    enum refinement_kind_kind kind;
    union {
        // Inclusive numeric range `lo..hi`.
        struct {
            // Inclusive lower bound.
            double min;
            // Inclusive upper bound.
            double max;
        } range;
    };
};

// Bounded scalar refinement attached to a shape field, prop, state, fn, or action (`T where
// pred`).
struct scalar_refinement {
    // Typed declaration target (`LLP 1223.002` D3).
    struct refinement_target target;
    // Constraint kind.
    struct refinement_kind kind;
    // Declaration span.
    struct syntax_span span;
};

// Component-local pure view fragment (`fragment name(p: T, ...)`).
struct fragment_decl {
    // Fragment name.
    struct slice name;
    // Typed parameters.
    struct syntax_ast_param_list params;
    // View body nodes.
    struct ast_node_list body;
    // Declaration span.
    struct syntax_span span;
};

// Pure upward `chrome` preference declaration on a route component.
struct chrome_decl {
    // Navigation bar title expression.
    struct expr_option title;
    // Whether the enclosing tab bar is shown (`true` / `false`).
    struct expr_option tab_bar;
    // Navigation bar mode (`"none"`, `"auto"`, etc.).
    struct expr_option bar;
    // Whether `scroll-edge = primary` auto-binds the first scroll/list descendant.
    bool scroll_edge_primary;
    // Declaration span.
    struct syntax_span span;
};

// Top-level compile-time normalizing assertion (`assert lhs === rhs` or `assert expr`).
struct assert_decl {
    // Left-hand (or sole boolean) expression.
    struct expr lhs;
    // Optional expected right-hand expression for `lhs === rhs`.
    struct expr_option rhs;
    // Declaration span.
    struct syntax_span span;
};

enum assert_step_kind : uint8_t {
    ASSERT_STEP_DO,
    ASSERT_STEP_EXPECT,
};
// One step inside a pure component state-transition `assert` scenario (`LLP 1223.002` D2).
struct assert_step {
    enum assert_step_kind kind;
    union {
        // `do actionName` or `do actionName(arg1, ...)`.
        struct {
            // Action name on the target component.
            struct slice action;
            // Pure argument expressions.
            struct expr_list args;
            // Step span.
            struct syntax_span span;
        } do_;
        // `expect expr` or `expect lhs === rhs`.
        struct {
            // Condition or left-hand side expression.
            struct expr lhs;
            // Optional right-hand side expression for `===`.
            struct expr_option rhs;
            // Step span.
            struct syntax_span span;
        } expect;
    };
};

struct assert_step_list {
    struct assert_step *at;
    uint32_t count, room;
};

// Build-time pure component state-transition assertion (`LLP 1223.002` D2): `assert
// Component(prop=expr, ...) { do act(...); expect ... }`.
struct assert_scenario_decl {
    // Target component name.
    struct slice component;
    // Component prop arguments (`name=expr`).
    struct ast_attr_list args;
    // Sequence of `do` and `expect` steps.
    struct assert_step_list steps;
    // Declaration span.
    struct syntax_span span;
};

// Top-level source-resident component preview (`preview "Name" (scheme="dark", ...)`).
struct preview_decl {
    // Human-readable preview name.
    struct slice name;
    // Preview environment options (`scheme`, `text-scale`, `width`, `height`, `now`, etc.).
    struct ast_attr_list options;
    // Optional `provide { ... }` bindings injected into previewed components (`LLP 1223.003`
    // D3).
    struct ast_binding_list provides;
    // Previewed view tree (typically one `Node::Use`).
    struct ast_node_list body;
    // Declaration span.
    struct syntax_span span;
};

enum app_capability_kind : uint8_t {
    APP_CAPABILITY_HTTP,
    APP_CAPABILITY_ROUTES,
    APP_CAPABILITY_TIMERS,
    APP_CAPABILITY_STORAGE,
    APP_CAPABILITY_NAMED,
};
// One capability listed inside `app Name uses [...]`.
struct app_capability {
    enum app_capability_kind kind;
    union {
        // Allowed HTTP origin prefix, e.g. `http("https://notes.example")`.
        struct {
            struct slice status;
            struct syntax_span span;
        } http;
        // Declarative routing (`routes`).
        struct syntax_span routes;
        // Timers (`every` / `after` tasks).
        struct syntax_span timers;
        // Local persistence / collections (`storage`).
        struct syntax_span storage;
        // Named package or capability identifier.
        struct {
            struct slice name;
            struct syntax_span span;
        } named;
    };
};

enum route_param_kind_ast_kind : uint8_t {
    ROUTE_PARAM_KIND_AST_TEXT,
    ROUTE_PARAM_KIND_AST_SAFE_UINT,
    ROUTE_PARAM_KIND_AST_SAFE_INT,
    ROUTE_PARAM_KIND_AST_BOOL,
    ROUTE_PARAM_KIND_AST_ENUM,
};
// Declared type of a route path or query parameter (`LLP 1209` D1/D2).
struct route_param_kind_ast {
    enum route_param_kind_ast_kind kind;
    union {
        // Named closed enum declared in the same file.
        struct slice enum_;
    };
};

// One typed path parameter extracted from a route pattern (e.g. `:id: uint`).
struct route_path_param_decl {
    // Parameter name without leading `:`.
    struct slice name;
    // Declared parameter type.
    struct route_param_kind_ast kind;
    // Where.
    struct syntax_span span;
};

// One route-scoped typed query parameter (e.g. `?edit: bool = false`, `?tab: string identity`).
struct route_query_param_decl {
    // Query key name.
    struct slice name;
    // Declared parameter type.
    struct route_param_kind_ast kind;
    // Optional literal default spelling (when omitted, parameter is optional).
    struct slice_option default_value;
    // Whether changing this query parameter on `replace` mints a fresh `VisitId`.
    bool identity;
    // Where.
    struct syntax_span span;
};

struct route_path_param_decl_list {
    struct route_path_param_decl *at;
    uint32_t count, room;
};

// One static single-hop redirect row (`redirect "/n/:id: uint" -> note`, `LLP 1209` D1/D2).
struct route_redirect_decl {
    // Normalized source pattern (without inline `: type` annotations).
    struct slice from_pattern;
    // Typed path captures extracted from `from_pattern`.
    struct route_path_param_decl_list typed_params;
    // Target route name.
    struct slice to_route;
    // HTTP redirect status (`301`, `302`, `307`, or `308`; default `302`).
    uint32_t status;
    // Where.
    struct syntax_span span;
};

// One synchronous two-state guard (`when <cond> else redirect <target>`, `LLP 1209` D1/D2).
struct route_guard_decl {
    // Pure synchronous boolean predicate expression.
    struct expr condition;
    // Target route name when `condition` evaluates to `false`.
    struct slice redirect_to;
    // Where.
    struct syntax_span span;
};

struct route_query_param_decl_list {
    struct route_query_param_decl *at;
    uint32_t count, room;
};

struct route_guard_decl_option {
    bool some;
    struct route_guard_decl value;
};

// One route line. Parent indices refer to earlier rows of the same table.
struct route_decl {
    // Route name, or `notfound` for the fallback.
    struct slice name;
    // Normalized absolute pattern (without inline `: type` annotations); empty for
    // `notfound`.
    struct slice pattern;
    // Enclosing route, if any.
    struct size_option parent;
    // Outermost fragment call that placed this declaration in the table.
    struct syntax_span_option mount;
    // A tab root.
    bool tab;
    // The bare fallback line.
    bool notfound;
    // Adaptive multi-pane split modifier on a parent route (`LLP 1212.000` D2).
    bool split;
    // Optional presentation keyword (`modal`, `fullscreen`, `modal-on-compact`, or
    // `inspector`).
    struct slice_option presentation;
    // The route supplied the presentation before keyed panes were resolved.
    bool presentation_written;
    // Optional screen component bound to this route (LLP 1209 D2).
    struct slice_option component;
    // Typed path parameters parsed from `:name: type` segments in the pattern.
    struct route_path_param_decl_list path_params;
    // Route-scoped typed query parameters (`?edit: bool = false & sort: string =
    // "relevance"`).
    struct route_query_param_decl_list query_params;
    // Optional synchronous two-state guard (`when <pred> else redirect <target>`).
    struct route_guard_decl_option guard;
    // Policy and route fields after the pattern (`render=build`, `activate=idle`,
    // `paint=settled`, `pages=source()`, `scroll="id"`, `detents="medium,large"`).
    struct ast_attr_list fields;
    // Where.
    struct syntax_span span;
};

// The path or query parameter a route passes to one prop of its component.
struct route_param {
    // Declared type; an untyped path parameter is `string`.
    const struct route_param_kind_ast *kind;
    // A query parameter's default, as written.
    struct slice_option default_value;
    // Whether the value comes from the query.
    bool is_query;
    // Where.
    struct syntax_span span;
};

enum class_error_kind : uint8_t {
    CLASS_ERROR_INVALID,
    CLASS_ERROR_TOO_MANY_LEAVES,
};
// A malformed or oversized class choice.
struct class_error {
    enum class_error_kind kind;
    union {
        // An arm must name a style or use `none`.
        struct syntax_span invalid;
        // The count includes every arm before folding.
        struct {
            size_t count;
            struct syntax_span span;
        } too_many_leaves;
    };
};

enum const_scalar_kind : uint8_t {
    CONST_SCALAR_BOOL,
    CONST_SCALAR_NUMBER,
    CONST_SCALAR_STR,
    CONST_SCALAR_NONE,
    CONST_SCALAR_SOME,
};
struct const_scalar {
    enum const_scalar_kind kind;
    union {
        bool bool_;
        double number;
        struct slice str;
        struct const_scalar *some;
    };
};

// `color-profile --name src="…" rendering-intent=…`: CSS's `@color-profile`.
struct color_profile_decl {
    // The dashed name `color()` refers to, `--` included.
    struct slice name;
    // The descriptors, literal: `src` and `rendering-intent`.
    struct ast_attr_list attrs;
    // Where.
    struct syntax_span span;
};

// Syntactic category of a lossless CST token or composite node.
enum syntax_kind : uint8_t {
    // Whole source file root.
    SYNTAX_KIND_ROOT,
    // Top-level or nested block delimited by indentation or `{ ... }`.
    SYNTAX_KIND_BLOCK,
    // Brace-delimited declaration, view, action, or style block `{ ... }`.
    SYNTAX_KIND_BRACE_BLOCK,
    // Indentation-delimited declaration, view, action, or style block.
    SYNTAX_KIND_INDENT_BLOCK,
    // Parenthesized argument or expression list `(...)`.
    SYNTAX_KIND_PAREN_GROUP,
    // Bracketed list or style array `[...]`.
    SYNTAX_KIND_BRACKET_GROUP,
    // Brace-delimited child, control, style, or import group `{...}`.
    SYNTAX_KIND_BRACE_GROUP,
    // A single logical line / item inside a block.
    SYNTAX_KIND_LINE,
    // A slashdash-disabled item (`/- <item>`).
    SYNTAX_KIND_SLASHDASH_ITEM,
    // `component ...` declaration.
    SYNTAX_KIND_COMPONENT_DECL,
    // `style ...` declaration.
    SYNTAX_KIND_STYLE_DECL,
    // `api ...` declaration.
    SYNTAX_KIND_API_DECL,
    // `assert ...` declaration.
    SYNTAX_KIND_ASSERT_DECL,
    // `assert Comp(...) { ... }` scenario declaration.
    SYNTAX_KIND_ASSERT_SCENARIO,
    // `preview ...` declaration.
    SYNTAX_KIND_PREVIEW_DECL,
    // `app ... uses [...]` declaration.
    SYNTAX_KIND_APP_DECL,
    // `data name: T from "./path"` build-time static data declaration (`LLP 1234`).
    SYNTAX_KIND_DATA_DECL,
    // `fragment ...` declaration.
    SYNTAX_KIND_FRAGMENT_DECL,
    // `query ...` declaration.
    SYNTAX_KIND_QUERY_DECL,
    // `chrome ...` block.
    SYNTAX_KIND_CHROME_BLOCK,
    // View element node (`tag(...) { ... }`).
    SYNTAX_KIND_ELEMENT_NODE,
    // Parenthesized element argument list `(...)`.
    SYNTAX_KIND_PAREN_ARGS,
    // Named attribute `k=v`.
    SYNTAX_KIND_ATTR,
    // Style property row.
    SYNTAX_KIND_STYLE_ROW,
    // `:hover` / `&:hover` pseudo-state block.
    SYNTAX_KIND_STATE_BLOCK,
    // `::placeholder` pseudo-element block.
    SYNTAX_KIND_PART_BLOCK,
    // `@media (...)` block.
    SYNTAX_KIND_MEDIA_BLOCK,
    // Postfix optional type `T?`.
    SYNTAX_KIND_OPTIONAL_TYPE,
    // Generic type arguments `<...>`.
    SYNTAX_KIND_GENERIC_ARGS,
    // Physical unit literal (`14px`, `300ms`, `100%`).
    SYNTAX_KIND_UNIT_LITERAL,
    // Ternary conditional expression `a ? b : c`.
    SYNTAX_KIND_TERNARY_EXPR,
    // Typed hole expression or node `?`.
    SYNTAX_KIND_HOLE_EXPR,
    // Horizontal spaces or tabs.
    SYNTAX_KIND_WHITESPACE,
    // `\n` or `\r\n` line ending.
    SYNTAX_KIND_NEWLINE,
    // `// ...` single-line comment (without trailing newline).
    SYNTAX_KIND_COMMENT,
    // Slashdash `/-` single-node/attribute disable prefix.
    SYNTAX_KIND_SLASHDASH,
    // Identifier or keyword (including hyphenated CSS/ARIA keys).
    SYNTAX_KIND_IDENT,
    // Numeric literal, optionally carrying a physical unit suffix (`14px`, `300ms`, `100%`).
    SYNTAX_KIND_NUMBER,
    // Double-quoted string literal (raw source spelling preserved).
    SYNTAX_KIND_STR,
    // Backtick template literal (raw source spelling preserved).
    SYNTAX_KIND_TEMPLATE,
    // Hex color literal (`#1C1B19`).
    SYNTAX_KIND_HEX_COLOR,
    // Section or slot marker (`@header`, `@grid`, `@rows`).
    SYNTAX_KIND_AT_IDENT,
    // Operator or punctuation token (`(`, `)`, `{`, `}`, ``, ``, `=>`, `??`, `?.`, `===`,
    // etc.).
    SYNTAX_KIND_PUNCT,
    // Any unrecognized byte sequence preserved losslessly for error recovery.
    SYNTAX_KIND_ERROR,
};

// Free reads and depth-first completion order for a set of bindings.
struct binding_dependencies {
    // Indices of the bindings read by each expression, excluding call heads.
    struct size_list_list reads;
    // The order in which the checker infers derives.
    struct size_list order;
};

struct thunk_list {
    struct thunk *at;
    uint32_t count, room;
};

struct inline_owner_list {
    struct inline_owner *at;
    uint32_t count, room;
};

struct instance_list {
    struct instance *at;
    uint32_t count, room;
};

struct slice_instance_list_map {
    struct slice_instance_list_map_entry *at;
    uint32_t count, room;
};

struct slice_expr_inline_owner_pair_map {
    struct slice_expr_inline_owner_pair_map_entry *at;
    uint32_t count, room;
};

struct slice_expr_map {
    struct slice_expr_map_entry *at;
    uint32_t count, room;
};

struct owned_row_list {
    struct owned_row *at;
    uint32_t count, room;
};

struct slice_inline_owner_u32_pair_map {
    struct slice_inline_owner_u32_pair_map_entry *at;
    uint32_t count, room;
};

// The expanded root (LLP 1017 P4c): its view inlined, plus the `state`s and `action`s of every
// stateful child use, renamed apart with the use's number, each owned by the instance it belongs
// to (`Owner`); a child's `derive` is substituted at each read in this view. Lowering may replace
// those reads with loads of one executable row per use.
struct expanded {
    // The root, with the children's declarations appended.
    struct ast_component root;
    // Keyed tasks with names substituted for analysis. Only their definitions emit timers.
    struct task_list framed_tasks;
    // Inlined calls whose tasks must be retained on a definition before lowering.
    struct slice_syntax_span_map task_frames;
    // Literal string arguments and the input types they read after substitution.
    struct syntax_span_syntax_span_map string_inputs;
    // At-read instance expressions available for sharing during lowering.
    struct thunk_list thunks;
    // For each of `root.states`, what owns it.
    struct inline_owner_list owners;
    // Every component instantiation, in the order the inliner expanded them; entry 0 is the
    // root (LLP 1035.005 D3). An element's `instance` and the two vectors below index it.
    struct instance_list instances;
    // Instance indices in a separately expanded shared body are local to that body.
    struct slice_instance_list_map body_instances;
    // For each of `root.states`, the instance whose component declared it (0 for the root's
    // own; a lifted `name#N` names its child's).
    struct u32_list state_instances;
    // For each of `root.actions`, the same.
    struct u32_list action_instances;
    // Each curried argument a body call reads that is still, as substituted, at the span its
    // calling use wrote (`Leaf(go=run("hello"))`), by the hidden capture parameter carrying
    // it, with that use's owner.
    struct slice_expr_inline_owner_pair_map curried_args;
    // Curried arguments omitted from at least one sibling's signature. A handler for that
    // sibling can still supply their scope for inference.
    struct slice_expr_map sibling_captures;
    // Each region tag's declaring instance, for compile-time cost reports.
    struct u32_u32_map region_instances;
    // Each component-owned resource lifted into `root.resources` (LLP 1191 S4b), with the use
    // that owns it.
    struct owned_row_list owned;
    // Mutations with local pending and failure slots for each instance.
    struct slice_set instance_mutations;
    // Each component-owned resource and mutation, by its root name: the region arm its use
    // sits in (or none) and the instance that declares it.
    struct slice_inline_owner_u32_pair_map requests;
    // Resource and arm slot indices, with whether only initialization reads the slot.
    struct size_size_bool_triple_list visit_inputs;
    // Instance slots needed before boot settlement.
    struct size_set early;
    // Components left unexpanded during frontend checking (`LLP 1243.002` D4 / Wave 4). The
    // checks of the root still read each body once: one call of a component is expanded, or
    // if it has a slot holds a copy of the body. Non-empty only when closed-interface
    // components bypass full expansion to prevent $O(2^D)$ `slot` blowup or $O(U \cdot |C|)$
    // frontend work.
    struct slice_set unexpanded;
    // The instance of each such copy, the last child of its call.
    struct u32_set bodies;
    // A literal argument rules out a nonempty arm that `expand_pruned` can omit.
    bool decided_arms;
    // A constant condition stands here whose taken arm `expand_pruned` can put in its place.
    bool folded_arms;
    // Every condition is kept and owns what its arms declare.
    bool owning_arms;
    // Whether it shares every retained call because inlining some makes it too large.
    // Lowering then shares them too.
    bool too_large;
};

// A component-owned resource's row in the expanded root.
struct owned_row {
    // Its root name (`got#3`).
    struct slice name;
    // The component that declares it.
    struct slice component;
    // The use that owns it.
    struct syntax_span span;
    // What shows that use, in the root's scope (the conjunction of the `if` arms around it);
    // `None` outside every region.
    struct expr_option shown;
};

enum inline_owner_kind : uint8_t {
    INLINE_OWNER_ROOT,
    INLINE_OWNER_INSTANCE,
    INLINE_OWNER_ARM,
};
// A child slot initializes once in the scope of its owner, after settlement unless a resource
// needs it earlier (LLP 1191 S4b).
struct inline_owner {
    enum inline_owner_kind kind;
    union {
        // A child used inside a region: arm `arm` of the region tagged `tag` (a `for` row
        // is arm 0; an `if`'s then/else and a `match`'s some/none are arms 0 and 1) owns
        // it, one value per arm instance.
        struct {
            // The innermost enclosing region's tag.
            uint32_t tag;
            // Which of its arms.
            uint8_t arm;
        } arm;
    };
};

// One instance expression. Source expansion keeps substitution; lowering may replace its
// occurrences with a load of one executable row.
struct thunk {
    // A name outside the authored namespace.
    struct slice name;
    // The resolved expression in the use site's scope.
    struct expr expr;
    // The instance frame in which the expression is evaluated.
    struct inline_owner owner;
    // The declaring component use in the source map.
    uint32_t instance;
    // The declaration or argument's source span.
    struct syntax_span span;
};

// One component instantiation the inliner expanded (LLP 1035.005 D3): which component, which
// instantiation's view holds the use, and where the use is written there. The development map
// walks `parent` to render a node's chain (`Bubble ← Messages app.contract:459`); refusal
// diagnostics also trace supplied actions through it. None of it reaches the plan.
struct instance {
    // The component instantiated.
    struct slice component;
    // The instance whose view holds the use; `None` for the root.
    struct u32_option parent;
    // The call in the parent's view, which names the same use in two expansions of a file.
    struct syntax_span call;
    // The call, when caller locations are requested.
    struct syntax_span_option span;
};

struct syntax_span_type_expr_ref_map {
    struct syntax_span_type_expr_ref_map_entry *at;
    uint32_t count, room;
};

struct shared_reads_reader_set {
    struct shared_reads_reader *at;
    uint32_t count, room;
};

struct shared_reads_reader_set_option {
    bool some;
    struct shared_reads_reader_set value;
};

struct slice_ast_binding_ref_expr_pair_list_shared_map {
    struct slice_ast_binding_ref_expr_pair_list_shared_map_entry *at;
    uint32_t count, room;
};

struct provided_list {
    struct provided *at;
    uint32_t count, room;
};

struct gate_list {
    struct gate *at;
    uint32_t count, room;
};

struct slice_expr_pair_list {
    struct slice_expr_pair *at;
    uint32_t count, room;
};

struct ast_binding_inline_owner_u32_triple_list {
    struct ast_binding_inline_owner_u32_triple *at;
    uint32_t count, room;
};

struct ast_action_u32_pair_list {
    struct ast_action_u32_pair *at;
    uint32_t count, room;
};

struct slice_inline_owner_slice_pair_map {
    struct slice_inline_owner_slice_pair_map_entry *at;
    uint32_t count, room;
};

// The outlet arm and the component that contains it. A subsection at the same region depth mounts
// once for the whole life of each matching visit.
struct route_visit {
    struct slice route;
    struct slice entry;
    uint32_t parent_instance;
    size_t depth;
};

struct route_visit_option {
    bool some;
    struct route_visit value;
};

enum arms_expansion_kind : uint8_t {
    ARMS_EXPANSION_FULL,
    ARMS_EXPANSION_CHECKED,
    ARMS_EXPANSION_TYPED,
    ARMS_EXPANSION_PRUNED,
    ARMS_EXPANSION_FOLDED,
};
// Which arms of a constant condition to expand.
struct arms_expansion {
    enum arms_expansion_kind kind;
    union {
        // Without an arm that a call's argument excludes. Unless `owning`, a taken arm
        // can also replace its condition (`Ctx::folds`).
        struct {
            bool owning;
        } pruned;
    };
};

struct syntax_span_set {
    struct syntax_span *at;
    uint32_t count, room;
};

struct u32_syntax_span_pair_set {
    struct u32_syntax_span_pair *at;
    uint32_t count, room;
};

struct syntax_span_size_map {
    struct syntax_span_size_map_entry *at;
    uint32_t count, room;
};

// The copies of each fill, by its first node. Copied components write the same fill again, so all
// instances add to one count. The first draw in each instance is no copy: a component may have
// any number of uses.
struct copies {
    struct u32_syntax_span_pair_set drawn;
    struct syntax_span_size_map copies;
    bool over;
};

// What decides whether an arm can stand in the place of its condition.
struct arms_reach {
    // Components with state or a derived value, which the arm would own.
    struct slice_set owning;
    // Components that ask, send or run a timer. In a file with a request, also those with a
    // state that starts from another value, because only in an arm may that value come from a
    // request.
    struct slice_set busy;
};

struct arms_reach_option {
    bool some;
    struct arms_reach value;
};

struct syntax_span_slice_pair_size_size_set_pair_map {
    struct syntax_span_slice_pair_size_size_set_pair_map_entry *at;
    uint32_t count, room;
};

struct syntax_error_list {
    struct syntax_error *at;
    uint32_t count, room;
};

// What inlining carries down the tree besides the substitution.
struct ctx {
    struct syntax_span_type_expr_ref_map string_inputs;
    struct shared_reads_reader_set_option clock_readers;
    struct slice_list_option hidden_data;
    const struct ast_file *file;
    // First-declared component index by name for O(1) lookups during inlining.
    struct slice_size_map component_index;
    // Per-component cached resolved derives so repeated uses don't re-resolve them.
    struct slice_ast_binding_ref_expr_pair_list_shared_map resolved_derives_cache;
    // The file's record constructors (`record_constructors`).
    struct slice_set records;
    // Slot components whose views cannot reach their supplied fill.
    struct slice_set discarded_slots;
    uint32_t *counter;
    uint32_t depth;
    // The components whose views are being inlined, outermost first: a use of one of them is
    // recursion, which never terminates.
    struct slice_list path;
    // Emitted view/region sites above the node being expanded. A component use and a slot's
    // `children` are replaced, so neither consumes a site.
    size_t site_depth;
    // Provided bindings in force, outermost component first, each already substituted into
    // the scope of the component that provides it.
    struct provided_list provides;
    // What fills `children` here: `Some` inside a slot view that can render the supplied
    // nodes, `None` elsewhere.
    struct inline_fill *fill;
    // Keys of rows in slot receivers, in the receivers' substituted scopes.
    struct expr_list slot_keys;
    // The region arms enclosing the current site, outermost first.
    struct inline_owner_list arms;
    // One gate per enclosing arm, in the same order as `arms`.
    struct gate_list gates;
    // A single enclosing loop can supply a keyed request's list and key.
    struct syntax_owned_row *row;
    // An enclosing list can omit a row while its key is still present.
    bool row_blocked;
    // A virtualized panel has no synthetic arm to mark its lifetime.
    bool virtual_panel;
    // Names bound by enclosing view arms and local declarations.
    struct slice_list binders;
    // The view `let`s around the current site, with their values.
    struct slice_expr_pair_list lets;
    // The first emitted element or region consumes the app's root position.
    bool first_root;
    struct slice_option declared_router;
    // Whether the current site lies between a navigation root and its routes, where a
    // `tabpanel` is a tab built when first selected.
    bool tabs;
    // The next region tag.
    uint32_t next_tag;
    struct u32_u32_map region_instances;
    // The children's `state`s lifted into the root, with their owners and the instance that
    // declared them.
    struct ast_binding_inline_owner_u32_triple_list extra_states;
    struct thunk_list thunks;
    // The children's `action`s lifted into the root, with their instance.
    struct ast_action_u32_pair_list extra_actions;
    struct slice_expr_inline_owner_pair_map curried_args;
    struct slice_expr_map sibling_captures;
    // Visit-keyed route-component `resource`s, and the component-owned ones (`owned`), lifted
    // into the root.
    struct resource_decl_list extra_resources;
    // Component-owned `mutation`s lifted into the root (`owned`).
    struct mutation_decl_list extra_mutations;
    // Component-owned `task`s lifted into the root (`owned::lift_tasks`).
    struct task_list extra_tasks;
    struct task_list framed_tasks;
    struct slice_syntax_span_map task_frames;
    // The component-owned resources among `extra_resources`.
    struct owned_row_list owned;
    // `Expanded::requests`.
    struct slice_set instance_mutations;
    struct slice_inline_owner_u32_pair_map requests;
    struct slice_inline_owner_slice_pair_map visits;
    struct route_visit_option route_entry;
    // The instantiation whose view is being inlined: 0 at the root.
    uint32_t instance;
    bool capture_callers;
    struct arms_expansion mode;
    bool decided_arms;
    bool folded_arms;
    // Components kept as `Node::Use` for compiled-once lowering.
    struct slice_set_option compiled;
    bool (*compiled_sites)(void *context, struct slice, struct syntax_span, bool);
    void *compiled_sites_context;
    // Calls to inline although their component is in `compiled`.
    struct syntax_span_set unshared;
    // Components with a body here for `Expansion::Checked`.
    struct slice_set shown;
    // Whether the next call is expanded for a copy of its body (`Fill::unknown`).
    bool copied;
    // See `Expanded::bodies`.
    struct u32_set bodies;
    // Retained calls to inline (`Ctx::check_fill`).
    struct syntax_span_set misplaced;
    struct slice_set_option parted_slots;
    // How many sites the expansion has so far.
    size_t sites;
    struct copies copies;
    bool popover_child;
    // Whether the current site is a child of an element of the same component and region arm.
    bool in_element;
    struct arms_reach_option reach;
    // Every instantiation so far, the root first (LLP 1035.005 D3).
    struct instance_list instances;
    // A shared call site can lack different providers on different visits. Keep the first
    // error's position and the union of missing declaration indices.
    struct syntax_span_slice_pair_size_size_set_pair_map missing_injects;
    // Uses that could not be expanded, in the order met.
    struct syntax_error_list errors;
};

struct slice_ast_node_list_map {
    struct slice_ast_node_list_map_entry *at;
    uint32_t count, room;
};

// A named operation addresses the whole lifted resource. For a row use remember the first such
// reference, including through a slot fill.
struct resources {
    struct slice_slice_map names;
    struct slice_option *row_operation;
};

// A slot fill expands at each yield in its caller's scope. Each copy inherits the arm around that
// yield, including its state lifetime.
struct inline_fill {
    // Whether `children` stays as written, in the copy of a body that a kept call holds.
    bool unknown;
    bool local_ids;
    struct ast_node_list nodes;
    struct slice_ast_node_list_map named;
    struct slice_expr_map subst;
    struct resources resources;
    struct slice_set value_only;
    // The caller's providers remain below the callee's on the stack.
    size_t provider_depth;
    struct provided_list exposes;
    struct inline_fill *outer;
    uint32_t instance;
    // The use site's component path: a use in the fill is that site's.
    struct slice_list path;
};

struct route_visit_option_option {
    bool some;
    struct route_visit_option value;
};

// An `if` that is ready to inline.
struct opened {
    uint32_t tag;
    struct expr cond;
    struct ast_node_list then;
    struct ast_node_list otherwise;
    // The route visit around an arm that has one of its own.
    struct route_visit_option_option prev_route;
};

// The lifted pass can start with local calls already expanded. Their leading parameter locals
// include captures and curried arguments, just like the full argument vector used to build them
// (LLP 1268.000).
struct cost {
    size_t statements;
    size_t bindings;
};

// A statement `name(…)` whose name is both a host command and an action, an `action` prop or an
// injected action of the component it is written in (LLP 1089 D1). It is refused at every
// statement position, whatever its arguments, in a same-named action too: a host command added
// later must never silently take a call over. Declaring or binding such a name stays legal.
struct ambiguous {
    // The call statement.
    struct syntax_span span;
    // The name it calls.
    struct slice name;
    // `action`, `action prop` or `injected action`.
    struct slice what;
    // The component it is written in.
    struct slice owner;
    // Where that component declares the name.
    struct syntax_span declared;
};

struct size_syntax_span_pair_list {
    struct size_syntax_span_pair *at;
    uint32_t count, room;
};

struct calls_budget {
    bool expand;
    struct cost cost;
    struct size_syntax_span_pair_list calls;
    struct syntax_span_option write;
};

struct calls_budget_list {
    struct calls_budget *at;
    uint32_t count, room;
};

struct calls_cx {
    struct ast_action_list actions;
    struct slice_size_map named;
    struct calls_budget_list budgets;
    // Step 1 recognizes local calls. Step 2 expands only the calls lifting marked.
    bool local;
    struct slice_set records;
    struct scalar_scalar_pair tags;
    uint32_t fresh;
    struct syntax_error_list errors;
    struct slice_set curried_args;
};

enum derives_summary_kind : uint8_t {
    DERIVES_SUMMARY_INLINE,
    DERIVES_SUMMARY_HEAP,
};
// What evaluating an expression does to each derive: how often its value is read, through other
// derives too (0, 1, or 2 for "more"), and whether it is read on every path through the
// expression. Each byte packs `reads` (0..=2) in bits 0..2 and `always` in bit 2.
struct derives_summary {
    enum derives_summary_kind kind;
    union {
        struct {
            struct u8_x32 bytes;
            size_t length;
        } inline_;
        struct u8_list heap;
    };
};

struct derives_summary_list {
    struct derives_summary *at;
    uint32_t count, room;
};

struct derives_cx {
    struct slice component;
    struct slice_size_map indices;
    struct slice_list names;
    struct expr_list bodies;
    struct derives_summary_list summaries;
    struct size_list rank;
    bool resolve;
};

struct syntax_owned_row {
    struct resource_each each;
    struct slice_option index;
};

enum gate_kind : uint8_t {
    GATE_SHOWN,
    GATE_OPTION,
    GATE_KEYED,
    GATE_ROW,
    GATE_LOCAL,
};
// A root expression can show an `if` or view `match` arm. A component key adds one mount. Rows,
// option arms and tab panels have separate owners.
struct gate {
    enum gate_kind kind;
    union {
        struct expr shown;
    };
};

enum attr_value_kind : uint8_t {
    ATTR_VALUE_CLASS_CHOICE,
    ATTR_VALUE_ATTRIBUTE_CALL,
    ATTR_VALUE_SYNTAX,
    ATTR_VALUE_VALUE,
};
struct attr_value {
    enum attr_value_kind kind;
    union {
        // A `class=` choice tree; only its conditions are values (`crate::class`).
        const struct expr *class_choice;
        struct {
            struct slice name;
            struct expr_list args;
            struct syntax_span span;
        } attribute_call;
        const struct expr *value;
    };
};

enum subst_replacement_kind : uint8_t {
    SUBST_REPLACEMENT_NAME,
    SUBST_REPLACEMENT_EXPR,
};
struct subst_replacement {
    enum subst_replacement_kind kind;
    union {
        struct slice name;
        const struct expr *expr;
    };
};

struct slice_expr_map_option {
    bool some;
    struct slice_expr_map value;
};

// Replacements by name, applied under the binders in force.
struct subst_expr {
    struct slice_expr_map map;
    // Every name free in some replacement, computed at the first binder.
    struct slice_set_option free;
    // Binders in force, innermost last: each hides its name's replacement, and a renamed one
    // replaces its name by the new spelling.
    struct slice_slice_option_pair_list binders;
    // Whether a call's name is replaced too. Renamed locals (a view's loop and `match`
    // variables) are values, never callable, so a call that spells one names a function
    // (`t("key")` beside `for t in …`).
    bool calls;
    // Value props, injects, states, device facts and derives replace value reads only, even
    // when a derive's body looks like a curried action.
    struct slice_set value_only;
    // Declared constructors keep their head when called with named fields.
    struct slice_set records;
    // What a called action's body is substituted with past its parameters' `let`s (LLP 1089
    // D2): nothing, when this substitution is of the caller's own names, which the callee
    // never reads; the component's names, when lifting substitutes them into caller and
    // callee alike.
    struct slice_expr_map_option callee;
    // Route-component resources lifted into visit-keyed root `each` resources: `pending(r)`,
    // `failed(r)`, `failure(r)` and `refresh r` name the lifted resource identifier even
    // though value reads of `r` expand to the visit-lookup expression.
    const struct resources *resources;
};

// Replacements by name, applied under the binders in force.
struct subst_slice {
    struct slice_slice_map map;
    // Every name free in some replacement, computed at the first binder.
    struct slice_set_option free;
    // Binders in force, innermost last: each hides its name's replacement, and a renamed one
    // replaces its name by the new spelling.
    struct slice_slice_option_pair_list binders;
    // Whether a call's name is replaced too. Renamed locals (a view's loop and `match`
    // variables) are values, never callable, so a call that spells one names a function
    // (`t("key")` beside `for t in …`).
    bool calls;
    // Value props, injects, states, device facts and derives replace value reads only, even
    // when a derive's body looks like a curried action.
    struct slice_set value_only;
    // Declared constructors keep their head when called with named fields.
    struct slice_set records;
    // What a called action's body is substituted with past its parameters' `let`s (LLP 1089
    // D2): nothing, when this substitution is of the caller's own names, which the callee
    // never reads; the component's names, when lifting substitutes them into caller and
    // callee alike.
    struct slice_slice_map_option callee;
    // Route-component resources lifted into visit-keyed root `each` resources: `pending(r)`,
    // `failed(r)`, `failure(r)` and `refresh r` name the lifted resource identifier even
    // though value reads of `r` expand to the visit-lookup expression.
    const struct resources *resources;
};

enum use_node_origin_kind : uint8_t {
    USE_NODE_ORIGIN_VIEW,
    USE_NODE_ORIGIN_SLOT,
    USE_NODE_ORIGIN_FALLBACK,
};
struct use_node_origin {
    enum use_node_origin_kind kind;
    union {
        size_t slot;
    };
};

struct provided {
    struct slice name;
    struct expr value;
    struct use_node_origin origin;
};

// A component use, ready to inline: what `prepare_use` made of it.
struct use_node_prepared {
    // The callee's view, renamed apart for this use.
    struct ast_node_list view;
    // What the callee's names read at this use.
    struct slice_expr_map subst;
    struct resources resources;
    struct slice_set value_only;
    struct inline_fill *fill;
    uint32_t instance;
    // The callee's `provide` bindings, in this use's scope.
    struct provided_list provides;
};

enum shared_reads_reader_kind : uint8_t {
    SHARED_READS_READER_CALL,
    SHARED_READS_READER_DERIVE,
};
struct shared_reads_reader {
    enum shared_reads_reader_kind kind;
    union {
        struct slice call;
        struct slice derive;
    };
};

// The attributes of an element at one use, and what they say about it.
struct element_attrs {
    struct ast_attr_list attrs;
    bool nav_key;
    bool tabpanel;
    bool virtualized;
};

// Category of a lossless raw token.
enum raw_kind : uint8_t {
    // Leading UTF-8 BOM (`\u{feff}`) at byte 0.
    RAW_KIND_BOM,
    // Spaces or tabs.
    RAW_KIND_WHITESPACE,
    // `\n` or `\r\n` line ending.
    RAW_KIND_NEWLINE,
    // `//...` single-line comment (excluding trailing newline).
    RAW_KIND_COMMENT,
    // Slashdash `/-` disable prefix.
    RAW_KIND_SLASHDASH,
    // Identifier, keyword, hyphenated CSS/ARIA key, or vendor-prefixed attr name.
    RAW_KIND_IDENT,
    // Numeric literal without a unit suffix.
    RAW_KIND_NUMBER,
    // Numeric literal directly followed by a known physical unit (`14px`, `300ms`).
    RAW_KIND_UNIT_NUMBER,
    // Double-quoted string literal (may be unterminated on line/EOF; validated by `Lexer`).
    RAW_KIND_STR,
    // Backtick template literal (verbatim; validated by `Lexer`).
    RAW_KIND_TEMPLATE,
    // `#...` hex color literal (validated by `Lexer`).
    RAW_KIND_HEX_COLOR,
    // Operator or punctuation token (longest match from `crate::grammar_table::OPERATORS`).
    RAW_KIND_PUNCT,
    // Unrecognized byte sequence preserved losslessly for error recovery.
    RAW_KIND_ERROR,
};

// One zero-copy lossless token indexing UTF-8 byte offsets in the source text.
struct raw_token {
    // Token category.
    enum raw_kind kind;
    // Inclusive UTF-8 byte offset in source.
    uint32_t start;
    // Exclusive UTF-8 byte offset in source.
    uint32_t end;
    // 1-based line number of `start`.
    uint32_t line;
    // 1-based byte column of `start` within its line.
    uint32_t col;
};

enum token_kind_kind : uint8_t {
    TOKEN_KIND_IDENT,
    TOKEN_KIND_NUMBER,
    TOKEN_KIND_UNIT,
    TOKEN_KIND_STR,
    TOKEN_KIND_TEMPLATE,
    TOKEN_KIND_PUNCT,
    TOKEN_KIND_NEWLINE,
    TOKEN_KIND_INDENT,
    TOKEN_KIND_DEDENT,
    TOKEN_KIND_EOF,
};
// A token kind.
struct token_kind {
    enum token_kind_kind kind;
    union {
        // An identifier or keyword.
        struct slice ident;
        // A number literal.
        double number;
        // A number literal directly followed by a known physical unit (`14px`, `300ms`).
        struct {
            double value;
            struct slice unit;
        } unit;
        // A `"…"` string literal, unescaped.
        struct slice str;
        // A `` `…` `` template, raw (escapes preserved for the parser).
        struct slice template;
        // Punctuation or an operator, as written.
        struct slice punct;
    };
};

// A token with its position.
struct lexer_token {
    // What.
    struct token_kind kind;
    // Where.
    struct syntax_span span;
    // Index into the source `RawToken` stream for non-synthetic tokens.
    struct u32_option raw_idx;
};

// A lexing failure.
struct lex_error {
    // Stable id.
    struct slice id;
    // What went wrong.
    struct slice message;
    // Where.
    struct syntax_span span;
};

enum delim : uint8_t {
    DELIM_PAREN,
    DELIM_BRACKET,
    DELIM_BRACE,
};

enum nest_kind : uint8_t {
    NEST_TEMPLATE,
    NEST_EXPR,
};
struct nest {
    enum nest_kind kind;
    union {
        size_t expr;
    };
};

// What turns a handler on and off.
struct handler_switch {
    // The boolean that the author wrote.
    const struct expr *condition;
    // The value of `condition` that turns the handler off.
    bool off;
};

// How many of each kind of member the component declares before a line: where that file's members
// are inserted (D4).
struct splice {
    // `state`s before the line.
    size_t states;
    // `persist` states before the line.
    size_t persist;
    // `derive`s before the line.
    size_t derives;
    // `resource`s before the line.
    size_t resources;
    // `mutation`s before the line.
    size_t mutations;
    // `action`s before the line.
    size_t actions;
    // `task`s before the line.
    size_t tasks;
    // `sequence`s before the line.
    size_t sequences;
};

// A `members "./file.contract"` line in a component's body (D1).
struct members_line {
    // The path as written.
    struct slice path;
    // The line's place among the component's own members.
    struct splice at;
    // Where.
    struct syntax_span span;
};

// A parse failure.
struct syntax_error {
    // Stable id.
    struct slice id;
    // What went wrong.
    struct slice message;
    // Where.
    struct syntax_span span;
};

// A refusal the parser cannot decide in a file that is part of a component across files: whether
// a method's name (`trim`) is an action, which another of the component's files may declare (LLP
// 1116.015 D2, 1116.016 D2). The loader decides it once the component is whole, as the parser
// would in the one file the members are pasted into: against the actions of every component of
// the file that lists the block, for a call in a block, or of this file, for a call in a file
// that lists members files.
struct deferred {
    // The method's name.
    struct slice name;
    // Whether `error` is raised when the component has an action of the name (a method call
    // it would capture), rather than when it has none (a free call that is no action's).
    bool if_action;
    // Whether the call is in a members block.
    bool in_block;
    // The refusal.
    struct syntax_error error;
};

enum midi_step_kind : uint8_t {
    MIDI_STEP_PREFER,
    MIDI_STEP_TAP,
    MIDI_STEP_TAP_CLOCK,
    MIDI_STEP_EXPECT,
};
// One MIDI test step.
struct midi_step {
    enum midi_step_kind kind;
    union {
        // `prefer midi.state granted midi.outputs "synth" midi.inputs "keys"`: what a
        // request finds under the agent, the ports by name.
        struct {
            // `state` (`prompt`, `granted`, `denied`, `unavailable`), if named.
            struct slice_option state;
            // The inputs, if named.
            struct slice_list_option inputs;
            // The outputs, if named.
            struct slice_list_option outputs;
        } prefer;
        // `tap midi "keys" 90 3c 64`: a message from that input now.
        struct {
            // The input, by id.
            struct slice input;
            // The bytes.
            struct u8_list data;
        } tap;
        // `tap midi "clock" clock 120 2000`: Timing Clock from that input at that tempo
        // for that long, from now (LLP 1125 D9).
        struct {
            // The input, by id.
            struct slice input;
            // Beats a minute.
            double bpm;
            // How long it ticks, ms.
            double ms;
        } tap_clock;
        // `expect midi sent|missing "synth" 90 3c 64 [at N]`: a message the runner queued
        // for that output (not taken back), or none.
        struct {
            // The output, by id.
            struct slice output;
            // The bytes.
            struct u8_list data;
            // When it is due, runner ms.
            struct f64_option at;
            // `sent`, or `missing`.
            bool present;
        } expect;
    };
};

struct migrate_edit {
    struct syntax_span start;
    struct syntax_span end;
    struct slice text;
};

// An owner of press rows: a node's rows, or a style's.
struct press_owner {
    struct ast_attr_list attrs;
    struct expr_list positional;
    struct syntax_span span;
    bool unsupported;
    // The style's name, for a style.
    struct slice_option style;
};

// Whether a module name is read, as a resource reads a source, sent, as a mutation's `send` is,
// or heard, as an event on the app's root.
enum module_decl_module_kind : uint8_t {
    // A source: `resource r = name(…)`.
    MODULE_DECL_MODULE_KIND_SOURCE,
    // A send: `send m = name(…)`, or a statement when it answers nothing (LLP 1133.004 D5).
    MODULE_DECL_MODULE_KIND_SEND,
    // An event (LLP 1133.004 D6): `name=action` on the root component's outermost node.
    MODULE_DECL_MODULE_KIND_EVENT,
    // What a `canvas` draws with (LLP 1181): `surface=name(…)`.
    MODULE_DECL_MODULE_KIND_SURFACE,
};

struct platform_words_list {
    struct platform_words *at;
    uint32_t count, room;
};

// One source or send a module declares.
struct module_decl {
    // The name a call writes: the declared one, or its program-unique name once scoped.
    struct slice name;
    // The name the module declares, which the wire carries.
    struct slice declared;
    // The interface's package name, `@exact/geolocation`.
    struct slice package;
    // The wire's `extension`, the package's name without its scope.
    struct slice extension;
    // Read or sent.
    enum module_decl_module_kind kind;
    // Its keyword arguments. One typed `option<T>` may be omitted, and then stays the
    // platform's own default (LLP 1133.002 D2); any other is required.
    struct ast_field_list options;
    // Each platform's words for it, by the key a call writes (`apple`).
    struct platform_words_list words;
    // What it answers; `None` for a send that answers nothing, which is a statement (LLP
    // 1133.004 D5), and for an event.
    struct type_expr_option answers;
    // An event's arguments, in order; its handler takes a prefix of them.
    struct type_expr_list args;
    // An event's origin rule: `activation`, a person's act on the platform's UI that only the
    // host raises; `emit`, the device's; or `wake`, raised by the host at the platform's call
    // (LLP 1133.017 D5).
    struct slice raised;
    // How many of an event's deliveries are held before a handler hears them; past it the
    // oldest is dropped.
    uint32_t hold;
    // A wake event's milliseconds from the wake's first delivery to its deadline; 0 for any
    // other event.
    uint32_t budget;
    // The action an event is bound to, set once its root attribute is read.
    struct slice_option handler;
    // A live source: the module announces when its answer changes.
    bool live;
    // Whether a call may show the platform's prompt: `always`, `when-prompt` (a source, while
    // the state is `prompt`) or `never`.
    struct slice request;
    // Its synchronous form's name, where it has one (LLP 1133 D6 rule 4).
    struct slice_option sync;
    // Callable from data code alone (`"contract": false`, LLP 1133.011 D10 item 1): a
    // Contract `use` of it is refused, so its answer never becomes a mutation's value in
    // `state`.
    bool data_only;
    // The app's TypeScript data code imports its package, so the module is in the plan though
    // no Contract file reads one of its names.
    bool imported;
    // Read only to type a package view, with no explicit Contract or data import. Its names
    // enter the plan only if the expanded root uses it.
    bool view_only;
    // The module tag whose mounted view this command goes to; `None` for any other name.
    struct slice_option command_view;
    // The agent's substitute as the package declares it, a JSON object (LLP 1133.002 §6):
    // `default`, `from`, `ticket`, `short`, `fill`, `cancel`, `timeout`, and the interface's
    // `permission`.
    struct slice substitute;
    // The declaration, in the package's `exact.json`.
    struct syntax_span span;
};

// One platform's words on a module name (LLP 1133 D2, tier 2), as the implementation that owns
// them declares them. Every word is optional, and one a call omits stays distinct from one it
// writes.
struct platform_words {
    // The key a call writes, `apple` in `apple.desiredAccuracy=…`.
    struct slice platform;
    // The implementation that declares them, `@exact/geolocation/apple`.
    struct slice package;
    // The words and their types.
    struct ast_field_list words;
};

struct slice_slice_slice_type_expr_triple_map {
    struct slice_slice_slice_type_expr_triple_map_entry *at;
    uint32_t count, room;
};

struct slice_expr_ref_map {
    struct slice_expr_ref_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_pair_ast_action_map {
    struct slice_slice_pair_ast_action_map_entry *at;
    uint32_t count, room;
};

struct bind_bindings {
    struct slice_slice_slice_type_expr_triple_map pairs;
    struct slice_slice_map dialogs;
    struct ast_action_list generated;
    struct slice_list persist;
    struct slice_expr_ref_map states;
    struct slice_slice_pair_ast_action_map setters;
    struct syntax_span_option list_press;
};

struct slice_expr_option_map {
    struct slice_expr_option_map_entry *at;
    uint32_t count, room;
};

struct outcome_ctx {
    struct slice_expr_option_map res_gates;
    // Resources whose declared record shape defines a field named `"ok"` or `"err"`. Field
    // access (`r.ok`, `r.err`) on those resources reads the record field rather than
    // hijacking it for an `Outcome` projection (`r is Ok` / `match r` / `failure(r)` remain).
    struct slice_bool_bool_pair_map res_shape_fields;
    struct slice_set muts;
    struct slice_set shadowed;
    struct slice_set used_gates;
    struct slice_set idle_tests;
};

struct size_expr_map {
    struct size_expr_map_entry *at;
    uint32_t count, room;
};

// The values that calls give one property.
struct choices {
    struct slice property;
    // Whether the property takes a computed number.
    bool number;
    // Choice `n` is `values[n - 1]`. Choice zero leaves the property alone.
    struct expr_list values;
    // The choice of each call that sets the property, by the call's number.
    struct size_expr_map chosen;
    bool computed;
};

struct slice_choices_map {
    struct slice_choices_map_entry *at;
    uint32_t count, room;
};

// What the calls of one component set.
struct sizing_calls {
    size_t count;
    struct slice_choices_map rows;
};

enum outer_kind : uint8_t {
    OUTER_ELEMENT,
    OUTER_CALL,
};
// What a component's view starts with.
struct outer {
    enum outer_kind kind;
    union {
        struct slice element;
        struct slice call;
    };
};

struct slice_style_decl_map {
    struct slice_style_decl_map_entry *at;
    uint32_t count, room;
};

// Where a component places the style of its calls.
struct sizing_site {
    // The styles, and the sizes in them.
    struct slice_style_decl_map styles;
    // The styles as they are written, with their shorthands.
    struct slice_style_decl_map declared;
    struct slice_style_decl_map sizes;
    struct slice_sizing_calls_map *sized;
};

struct ast_node_list_x7 {
    struct ast_node_list at[7];
};

struct ast_attr_list_expr_option_syntax_span_triple {
    struct ast_attr_list first;
    struct expr_option second;
    struct syntax_span third;
};

struct ast_attr_list_expr_option_syntax_span_triple_option {
    bool some;
    struct ast_attr_list_expr_option_syntax_span_triple value;
};

struct expr_syntax_error_result {
    bool ok;
    union {
        struct expr value;
        struct syntax_error error;
    };
};

struct expr_syntax_error_result_option {
    bool some;
    struct expr_syntax_error_result value;
};

struct list_sections {
    struct ast_attr_list attrs;
    bool virtualized;
    struct ast_node_list_x7 bodies;
    // The grid box's attributes, the `@grid` condition and its span.
    struct ast_attr_list_expr_option_syntax_span_triple_option grid;
    // The span of the first `@sticky` section with a body.
    struct syntax_span_option sticky;
    // The collection `@empty` tests, or the refusal when no loop names one.
    struct expr_syntax_error_result_option empty_list;
};

struct param_attr_list {
    struct param_attr *at;
    uint32_t count, room;
};

// `radius: length = "radius.md"  range="0..40"  step=1  control="slider"`.
struct component_param {
    // Its name, which `param.<name>` names.
    struct slice name;
    // Its kind as written (`length`, `box-shadow`).
    struct slice kind;
    // Its default: a token value.
    struct slice default_;
    // Where the default is written.
    struct syntax_span default_span;
    // Its attributes, in order.
    struct param_attr_list attrs;
    // Where its name is written.
    struct syntax_span span;
};

enum param_value_kind : uint8_t {
    PARAM_VALUE_STR,
    PARAM_VALUE_NUMBER,
};
// A param attribute's value.
struct param_value {
    enum param_value_kind kind;
    union {
        // `"slider"`.
        struct slice str;
        // `1`.
        double number;
    };
};

// One of a param's attributes: `range`, `step`, `control`, `options`, `label`, `help`, `group` or
// `priority`.
struct param_attr {
    // Its name.
    struct slice name;
    // Its value: a string, or a number.
    struct param_value value;
    // Where it is written.
    struct syntax_span span;
};

struct hidden_list {
    struct hidden *at;
    uint32_t count, room;
};

// A file some of which was refused: what parsed, when later passes can check it, and the names of
// what was refused.
struct partial {
    // The declarations and members that parsed; `None` when the file's declarations cannot
    // all be told apart (a line that does not lex, or `MAX_REFUSALS` reached) or its first
    // component was refused, which would make another component the app.
    struct ast_file *file;
    // Every refusal, as `parse_source_all` reports them.
    struct syntax_error_list errors;
    // The names the refused declarations and members declared: what a later pass says about
    // one of them may be only that it is missing.
    struct hidden_list hidden;
};

struct lexer_token_list {
    struct lexer_token *at;
    uint32_t count, room;
};

struct syntax_span_syntax_span_syntax_span_triple_list {
    struct syntax_span_syntax_span_syntax_span_triple *at;
    uint32_t count, room;
};

struct syntax_span_syntax_span_pair_list {
    struct syntax_span_syntax_span_pair *at;
    uint32_t count, room;
};

struct slice_syntax_error_migrate_edit_list_bool_tuple_list {
    struct slice_syntax_error_migrate_edit_list_bool_tuple *at;
    uint32_t count, room;
};

struct migrate_edit_list {
    struct migrate_edit *at;
    uint32_t count, room;
};

struct migrate_edit_list_option {
    bool some;
    struct migrate_edit_list value;
};

struct slice_syntax_span_bool_triple_list {
    struct slice_syntax_span_bool_triple *at;
    uint32_t count, room;
};

struct cst_event_list {
    struct cst_event *at;
    uint32_t count, room;
};

// Optional parser-attached CST event sink (`None` during normal compile → 0 overhead).
struct cst_sink {
    struct cst_event_list events;
    uint32_t seq;
};

struct cst_sink_option {
    bool some;
    struct cst_sink value;
};

struct parser {
    struct slice source;
    struct slice_list lines;
    struct lexer_token_list tokens;
    size_t pos;
    struct syntax_span_option last_content_span;
    struct name_spans names;
    struct syntax_span_syntax_span_syntax_span_triple_list margin_ranges;
    // Expression IDs index this file's ranges, including its interpolations.
    struct syntax_span_syntax_span_pair_list expression_ranges;
    // Expressions (and prefix operators) open around the current token.
    uint32_t depth;
    // Types open around the current token (`option<…>`, `action(…)`).
    size_t type_depth;
    // Statements open around the current token.
    size_t stmt_depth;
    size_t view_depth;
    // The tree depth of the expression last parsed.
    size_t last;
    // Free calls of a method's name (`trim(s)`), each with its refusal: refused at the end of
    // the file unless the file declares a `fn`, shape or action of that name (LLP 1116.015
    // D2).
    struct slice_syntax_error_migrate_edit_list_bool_tuple_list free;
    struct syntax_error_list retired;
    struct migrate_edit_list edits;
    struct migrate_edit_list_option canonical_option_edits;
    // The types whose nested optional was refused, in order.
    struct slice_list nested_optionals;
    // Method calls (`s.trim()`, `xs.length`): refused at the end of the file when it declares
    // a `fn`, shape or action of that name, which the rewritten call would reach where
    // TypeScript's method never would (LLP 1116.016 D2).
    struct slice_syntax_span_bool_triple_list methods;
    // Whether the parser is in a members block (LLP 1091.002): each `free` and `methods`
    // entry records it.
    bool in_block;
    // Whether a refused component member is recorded and skipped.
    bool recover;
    // The refusals recorded inside a declaration that was kept.
    struct syntax_error_list recovered;
    // What the refused declarations and members named (`Partial::hidden`).
    struct hidden_list hidden;
    // Whether a component was refused before any component parsed.
    bool first_refused;
    // Deterministic sequential counter for synthetic option binders.
    uint32_t opt_seq;
    // Optional parser-driven lossless CST event sink (`None` during normal compile).
    struct cst_sink_option cst;
    // When true, `binary()` stops before `===` so `assert lhs === rhs` can consume it.
    bool stop_before_strict_eq;
    // Whether `/-` disables the item being read: the block that holds it drops the result.
    bool disabled;
};

// Copyable start marker for a completed-interval CST node (`LLP 1223.000` D4).
//
// Marks abandoned on `Err` drop with zero stack imbalance.
struct cst_mark {
    uint32_t value;
};

// One completed grammar interval referencing `crate::lex_raw::RawToken` indices.
struct cst_event {
    // Inclusive raw token index.
    uint32_t start_raw;
    // Exclusive raw token index.
    uint32_t end_raw;
    // Grammar-aware node kind.
    enum syntax_kind kind;
    // Monotonic emission order (breaks ties for identical spans).
    uint32_t seq;
};

struct match_pattern_ast_node_list_syntax_span_triple_list {
    struct match_pattern_ast_node_list_syntax_span_triple *at;
    uint32_t count, room;
};

enum cases_ast_node_list_kind : uint8_t {
    CASES_AST_NODE_LIST_OPTION,
    CASES_AST_NODE_LIST_LISTED,
};
// The cases of one `match`.
struct cases_ast_node_list {
    enum cases_ast_node_list_kind kind;
    union {
        // `some(x)` and its body, then `none`'s.
        struct {
            struct slice_ast_node_list_pair some;
            struct ast_node_list none;
        } option;
        // An enum's, a string's or a resource's cases, as written.
        struct match_pattern_ast_node_list_syntax_span_triple_list listed;
    };
};

struct match_pattern_stmt_list_syntax_span_triple_list {
    struct match_pattern_stmt_list_syntax_span_triple *at;
    uint32_t count, room;
};

enum cases_stmt_list_kind : uint8_t {
    CASES_STMT_LIST_OPTION,
    CASES_STMT_LIST_LISTED,
};
// The cases of one `match`.
struct cases_stmt_list {
    enum cases_stmt_list_kind kind;
    union {
        // `some(x)` and its body, then `none`'s.
        struct {
            struct slice_stmt_list_pair some;
            struct stmt_list none;
        } option;
        // An enum's, a string's or a resource's cases, as written.
        struct match_pattern_stmt_list_syntax_span_triple_list listed;
    };
};

struct slice_expr_pair {
    struct slice first;
    struct expr second;
};

struct match_pattern_expr_syntax_span_triple_list {
    struct match_pattern_expr_syntax_span_triple *at;
    uint32_t count, room;
};

enum cases_expr_kind : uint8_t {
    CASES_EXPR_OPTION,
    CASES_EXPR_LISTED,
};
// The cases of one `match`.
struct cases_expr {
    enum cases_expr_kind kind;
    union {
        // `some(x)` and its body, then `none`'s.
        struct {
            struct slice_expr_pair some;
            struct expr none;
        } option;
        // An enum's, a string's or a resource's cases, as written.
        struct match_pattern_expr_syntax_span_triple_list listed;
    };
};

struct element_head {
    struct expr_list positional;
    struct ast_attr_list attrs;
    bool paren_touching;
    bool indented;
};

enum fact_kind : uint8_t {
    FACT_PAGE,
    FACT_PLATFORM,
    FACT_IS,
};
// What an expression says on the target.
struct fact {
    enum fact_kind kind;
    union {
        // Whether a condition on the platform holds.
        bool is;
    };
};

struct platform {
    struct slice name;
    struct slice_list known;
};

struct routes_line_list {
    struct routes_line *at;
    uint32_t count, room;
};

enum routes_line_kind : uint8_t {
    ROUTES_LINE_FRAGMENT,
    ROUTES_LINE_CALL,
    ROUTES_LINE_ROUTE,
    ROUTES_LINE_REDIRECT,
};
struct routes_line {
    enum routes_line_kind kind;
    union {
        struct {
            struct slice name;
            struct syntax_span span;
            struct routes_line_list lines;
        } fragment;
        struct {
            struct slice name;
            struct syntax_span span;
        } call;
        struct {
            struct route_decl *row;
            struct routes_line_list lines;
        } route;
        struct route_redirect_decl redirect;
    };
};

struct slice_syntax_span_routes_line_list_syntax_span_list_triple_map {
    struct slice_syntax_span_routes_line_list_syntax_span_list_triple_map_entry *at;
    uint32_t count, room;
};

struct routes_expansion {
    struct slice_syntax_span_routes_line_list_syntax_span_list_triple_map fragments;
    struct route_decl_list unused_rows;
    struct slice_list active;
    struct slice_set checked;
    struct route_decl_list rows;
    struct route_redirect_decl_list redirects;
};

// The namespaces a top-level name lives in. Shapes and `fn`s share one: both are called as
// `Name(…)`.
enum scope_kind : uint8_t {
    // `component`.
    SCOPE_KIND_COMPONENT,
    // `shape`, `fn`, and a native module's sources and sends.
    SCOPE_KIND_CALL,
    // `style`.
    SCOPE_KIND_STYLE,
    // `decoration`.
    SCOPE_KIND_DECORATION,
    // `atom` (LLP 1045.000).
    SCOPE_KIND_ATOM,
    // `keyframes`.
    SCOPE_KIND_KEYFRAMES,
    // `timeline`.
    SCOPE_KIND_TIMELINE,
};

// A name another loaded file declares, which a file does not see.
struct elsewhere {
    // The declaring file, as a refusal shows it.
    struct slice file;
    // The loader's index of that file.
    size_t unit;
    // The declaration's own name, which a `use` names: a generated one (`Card__ui`) is not.
    struct slice declared;
    // Every file that declares a name `declared` in this namespace, by the loader's index:
    // more than one, and which is meant is the author's.
    struct size_list declaring;
};

// A reference to a name only another file declares.
struct scope_missing {
    // Its namespace.
    enum scope_kind kind;
    // The name as written.
    struct slice name;
    // Where.
    struct syntax_span span;
};

struct scope_kind_slice_pair_slice_map {
    struct scope_kind_slice_pair_slice_map_entry *at;
    uint32_t count, room;
};

struct scope_missing_list {
    struct scope_missing *at;
    uint32_t count, room;
};

// One file's view of the program's names.
struct syntax_scope_scope {
    // Each name this file may write, by namespace, to the program-unique name of the
    // declaration it means: its own declarations and its uses.
    struct scope_kind_slice_pair_slice_map names;
    // The loader's index of this file, excluded from shared refusal lookups.
    size_t unit;
    // Every declared name, to the first file that declares it, shared by every file's scope.
    // A name another file declares and this file does not see (`Scope::elsewhere`) is refused
    // with the `use` that would bring it rather than resolved behind the author's back.
    struct scope_kind_slice_pair_elsewhere_map *elsewhere;
    // Every reference `rescope` met to a name in `elsewhere`, in order: the loader refuses
    // them together, naming each `use` line the file lacks, so one compile shows them all
    // (rules: every failure in one run).
    struct scope_missing_list missing;
    // Refusals that are no `use` line's to fix, reported with the missing names rather than
    // ending the pass before them.
    struct syntax_error_list refused;
    // Whether a call names a roster function, which no file declares and every file sees:
    // never another file's name, so never refused.
    bool (*roster)(struct slice);
    // The types the compiler declares (`PointerEvent`, `Geometry`, …): every file sees them,
    // so another file's `fn` of the name is never what a type means.
    struct slice_set *builtin_types;
    // The program-unique names that are shapes, not `fn`s: a call of a shape named `path` is
    // the router's `path()`, as the checker reads it.
    struct slice_set *shapes;
    // Every file's shapes, by their declared and their generated name, to the files that
    // declare them (the loader's index and the path a refusal shows), in the loader's order,
    // shared by every file's scope. A shape another file declares that this file does not see
    // as a shape (`Scope::foreign_shape`) is refused as a written type even when this file
    // has a `fn` of the name, which is no type.
    struct slice_size_slice_pair_list_map *foreign_shapes;
    // The program-unique names that are native modules' sources and sends (LLP 1133.001): a
    // resource or a `send` naming one in scope takes its name, where a data source's name is
    // left as written.
    struct slice_set *modules;
    // The program-unique names that are build-time `data` bindings (`LLP 1234`): value
    // identifiers that live in `Kind::Call` and are rescoped across `use`.
    struct slice_set *data_bindings;
    // The program-unique names of components that take `style: sizing?`.
    struct slice_set *sized;
};

// What a collecting walk records.
struct scope_seen {
    struct slice_set bound;
    struct slice_set called;
    struct slice_set typed;
    struct slice_syntax_span_map sources;
};

struct slice_syntax_span_bool_pair_map {
    struct slice_syntax_span_bool_pair_map_entry *at;
    uint32_t count, room;
};

struct local_ids_targets {
    struct slice_syntax_span_bool_pair_map ids;
    struct slice_slice_u8_map_map slots;
    uint8_t copies;
    // Whether the app declares its own `langOf`.
    bool own_lang_of;
};

struct local_ids_targets_option {
    bool some;
    struct local_ids_targets value;
};

struct rewriter {
    struct syntax_scope_scope *scope;
    // The bindings in scope where the rewrite stands — a component's members, an action's or
    // `fn`'s parameters, `for`, `match`, arrow and `let` binders. A call of one is the
    // binding's, never a top-level name.
    struct slice_list locals;
    // Counts keep an outer binding visible after an inner binding is removed.
    struct slice_size_map bound;
    // For each of `locals`, whether it is an action, prop or inject: the innermost binding of
    // `t` being one stops `t(…)` being the strings intrinsic, as the type checker reads it.
    struct bool_list callable;
    // Every binding seen, when collecting them.
    struct scope_seen *seen;
    struct slice_set_option data;
    const struct defaults *defaults;
    void (*command)(void *context, struct slice);
    void *command_context;
    struct local_ids_targets_option targets;
    struct dials_words *dials;
};

struct slice_slice_field_default_pair_list_map {
    struct slice_slice_field_default_pair_list_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_slice_map {
    struct syntax_span_slice_map_entry *at;
    uint32_t count, room;
};

struct defaults {
    struct slice_slice_field_default_pair_list_map fields;
    struct slice_set functions;
    struct syntax_span_slice_map generated_keys;
};

// A dial that an action can change while the app runs.
struct dials_runtime_dial {
    // Its name.
    struct slice name;
    // The design's default.
    double initial;
    // The least value.
    double low;
    // The greatest value, which is on a step.
    double high;
    // The distance between two values.
    double step;
    // The app keeps the value and opens with it.
    bool persist;
    // The dial's name in the design.
    struct syntax_span span;
};

struct dials_runtime_dial_list {
    struct dials_runtime_dial *at;
    uint32_t count, room;
};

// What the app's design and the program say of the two words.
struct dials {
    // The run-time dials, in the design's order.
    struct dials_runtime_dial_list runtime;
    // The dials that fold at build.
    struct slice_list fixed;
    // The design has errors of its own: a name it lacks is taken as a dial, so that the
    // design's refusals are the ones reported.
    bool unreadable;
    // For each file, by the loader's index, the `fn` or shape that `dial(…)` calls there, by
    // its name in the program.
    struct slice_option_list own;
    // Whether the program has a `fn` or shape named `dial`.
    bool declared;
    // Whether it has one named `setDial`.
    bool set_declared;
};

// Where a rewrite stands, which decides what a read becomes.
enum dials_place : uint8_t {
    // A value that the build fixes.
    DIALS_PLACE_FIXED,
    // A `fn`, which has a parameter for each dial it reads.
    DIALS_PLACE_FUNCTION,
    // The root's state initializers, which cannot read a derive.
    DIALS_PLACE_INITIAL,
    // A route's options, a preview, or the root itself.
    DIALS_PLACE_ROOT,
    // A child component.
    DIALS_PLACE_CHILD,
};

// The dials a component reads and writes.
struct dials_uses {
    struct size_set read;
    struct size_set write;
};

struct slice_dials_uses_map {
    struct slice_dials_uses_map_entry *at;
    uint32_t count, room;
};

struct dials_words {
    struct dials dials;
    enum dials_place place;
    struct slice component;
    struct slice_dials_uses_map uses;
    // The dials each `fn` reads, itself or through another.
    struct slice_size_set_map functions;
    // How many parameters the author gave each of those.
    struct slice_size_map parameters;
    bool initial;
    struct syntax_error_list refused;
};

enum motion_part_kind : uint8_t {
    MOTION_PART_TEXT,
    MOTION_PART_COMPUTED,
};
// One part of an `animation` literal: text to read, or a computed value.
struct motion_part {
    enum motion_part_kind kind;
    union {
        struct slice *text;
    };
};

// Read-only reference summary of a parsed `File`.
struct file_ref_summary {
    // Local bindings outside `file.members` (excluding synthetic
    // `members.props`/`members.outer`).
    struct slice_set bound;
    // Local bindings inside `file.members` (excluding synthetic
    // `members.props`/`members.outer`).
    struct slice_set members_bound;
    // Every name called as `name(…)`.
    struct slice_set called;
    // Every source named by a resource, send, command, placeholder, or route `pages=`.
    struct slice_set sources;
};

// A `sequence` declaration: a task's gate grammar and one `play(...)`.
struct sequence {
    // Name.
    struct slice name;
    // `when cond`: the sequence plays while `cond` holds, armed from the commit that made it
    // true; `None` for `mount` and for `key=` alone.
    struct expr_option gate;
    // `key=expr`: a new key restarts it from `from`.
    struct expr_option key;
    // `play`'s first argument, the tracks.
    struct expr tracks;
    // `play`'s named arguments but `ended=`, in written order: `bpm`, `from`, `countIn`,
    // `clock`, `clockOut` (the type pass refuses any other, and a repeat).
    struct slice_expr_syntax_span_triple_list options;
    // `ended=action`: run when the last finite track finishes.
    struct slice_syntax_span_pair_option ended;
    // Where.
    struct syntax_span span;
};

enum tap_form_kind : uint8_t {
    TAP_FORM_PRESS,
    TAP_FORM_PRESS_AT,
    TAP_FORM_DRAG_ENTER,
    TAP_FORM_DROP,
    TAP_FORM_HOVER,
    TAP_FORM_DBLCLICK,
    TAP_FORM_CONTEXTMENU,
    TAP_FORM_INTO,
    TAP_FORM_HISTORY,
    TAP_FORM_PINCH,
    TAP_FORM_WHEEL,
    TAP_FORM_MEDIA_SESSION,
};
// Which input a `tap` step gives: the driver's `tap` forms (LLP 1012).
struct tap_form {
    enum tap_form_kind kind;
    union {
        // A host hit test at a point measured from the target's top left.
        struct {
            double x;
            double y;
        } press_at;
        // Bring an offer over the target without releasing it.
        struct drag_offer *drag_enter;
        // Release over the target and check the host's decision.
        struct {
            // The offered representations.
            struct drag_offer *offer;
            // Whether the target must decline the offer.
            bool refused;
        } drop;
        // `into "key"`: a virtualized list's row brought into view by its key (LLP
        // 1070.000 §5), so a row outside the rendered window can be tapped.
        struct slice into;
        // `history <delta>`: browser Back or Forward through `history.go` on the
        // navigation root (LLP 1038 D11).
        int32_t history;
        // `pinch <scale> [at x y]`: two fingers about the node's middle, or about `at` in
        // its box (stocks: the agent's pinch, in a test file).
        struct {
            // How far the fingers spread, greater than 0. `1` is no change.
            double scale;
            // Where the pinch is centred, in the node's box; its middle when `None`.
            struct f64_f64_pair_option at;
        } pinch;
        // `wheel <dx> <dy>`: the agent's wheel at the node's middle, in points, as `tap
        // <t> wheel dx dy`: a positive `dy` scrolls on toward the content's end (the
        // offset grows), a negative one back toward its start. Applied at once, with no
        // momentum (a macOS scroll, where a drag selects text instead).
        struct {
            // Across, positive toward the content's right.
            double dx;
            // Down, positive toward the content's end.
            double dy;
        } wheel;
        // `mediasession "action" [seconds]`: the media element's session action, as the
        // platform's handler would call it (LLP 1098 D10); never a press.
        struct {
            // `play`, `pause`, or one of the six actions.
            struct slice action;
            // A seek's `seekOffset` (else the element's own), `seekto`'s `seekTime`
            // (required there).
            struct f64_option seconds;
        } media_session;
    };
};

// Representations requested by an authored target interaction.
struct drag_offer {
    // Paths relative to the test.
    struct slice_list files;
    // Ordered type and data pairs.
    struct slice_slice_pair_list items;
    // Plain text representation.
    struct slice_option text;
    // Link representation.
    struct slice_option url;
};

// A synthetic credential. Diagnostic dumps must omit the literal.
struct secret_value {
    struct slice value;
};

enum stream_event_kind : uint8_t {
    STREAM_EVENT_VALUE,
    STREAM_EVENT_CLOSE,
    STREAM_EVENT_ERROR,
};
// A delivery to one subscription in an authored test.
struct stream_event {
    enum stream_event_kind kind;
    union {
        // JSON checked by the issuing source when the event arrives.
        struct slice value;
    };
};

enum fetch_check_kind : uint8_t {
    FETCH_CHECK_TIMES,
    FETCH_CHECK_HAS_HEADER,
};
// What to check on HTTP requests matching an `expect fetch` filter.
struct fetch_check {
    enum fetch_check_kind kind;
    union {
        // Total releases since the test began.
        uint32_t times;
        // Presence of a field on the last matching release.
        struct slice has_header;
    };
};

// An assertion on HTTP releases since the first launch of a test.
struct fetch_assertion {
    // Prefix of the released request URL.
    struct slice prefix;
    // Optional HTTP method restriction.
    struct slice_option method;
    // The assertion on this filter.
    struct fetch_check check;
};

// The literal comparison in an authored `expect state` step.
enum state_comparison : uint8_t {
    // Structural literal equality.
    STATE_COMPARISON_EQUAL,
    // A numeric lower bound, inclusive.
    STATE_COMPARISON_AT_LEAST,
    // A numeric upper bound, inclusive.
    STATE_COMPARISON_AT_MOST,
    // Membership in a list of literal alternatives.
    STATE_COMPARISON_IN,
};

// A typed failure the test driver can deliver at the engine's door.
enum fetch_failure : uint8_t {
    // timeout
    FETCH_FAILURE_TIMEOUT,
    // refused
    FETCH_FAILURE_REFUSED,
    // status
    FETCH_FAILURE_STATUS,
    // decode
    FETCH_FAILURE_DECODE,
};

// A typed failure the test driver can deliver at the engine's door.
enum call_failure_kind : uint8_t {
    // unknown-source
    CALL_FAILURE_KIND_UNKNOWN_SOURCE,
    // bad-arguments
    CALL_FAILURE_KIND_BAD_ARGUMENTS,
    // unavailable
    CALL_FAILURE_KIND_UNAVAILABLE,
};

enum call_failure_form : uint8_t {
    CALL_FAILURE_KIND,
    CALL_FAILURE_ERROR,
};
// A failed app call, either a protocol failure or an application error.
struct call_failure {
    enum call_failure_form kind;
    union {
        // A failure with no application code.
        enum call_failure_kind kind_;
        // The code of a thrown Error.
        struct slice error;
    };
};

// `test "name"` with steps: the agent API's own operations (LLP 1012) and `expect` lines that
// read their replies — compiled to a script the agent driver runs against the real hosts; never a
// second evaluator (LLP 1017 P7).
struct test_decl {
    // The name.
    struct slice name;
    // `on web, macos`: the hosts the test is for; empty for every host.
    struct slice_list hosts;
    // The steps, in order.
    struct test_steps_step_list steps;
    // Where.
    struct syntax_span span;
};

enum layout_box_kind : uint8_t {
    LAYOUT_BOX_LIVE,
    LAYOUT_BOX_REMEMBERED,
};
// The box that a layout check measures.
struct layout_box {
    enum layout_box_kind kind;
    union {
        // The node with this testId, as it is laid out now.
        struct slice live;
        // The box that an earlier `remember layout … as NAME` kept.
        struct slice remembered;
    };
};

enum layout_operand_kind : uint8_t {
    LAYOUT_OPERAND_POINTS,
    LAYOUT_OPERAND_BOX_MEASURE,
};
// The right side of a comparison in viewport points.
struct layout_operand {
    enum layout_operand_kind kind;
    union {
        // A viewport coordinate or length.
        double points;
        // A measurement of another box, optionally moved by a signed offset in points.
        struct {
            // The other box.
            struct layout_box target;
            // The coordinate or size to measure.
            struct slice dimension;
            // Signed offset in viewport points (`+ <points>` or `- <points>`).
            struct f64_option offset;
        } box_measure;
    };
};

struct during_op_list {
    struct during_op *at;
    uint32_t count, room;
};

struct drag_leg_list {
    struct drag_leg *at;
    uint32_t count, room;
};

struct u32_stream_event_pair_list {
    struct u32_stream_event_pair *at;
    uint32_t count, room;
};

struct fetch_failure_option {
    bool some;
    enum fetch_failure value;
};

enum test_steps_step_kind : uint8_t {
    TEST_STEPS_STEP_BURST,
    TEST_STEPS_STEP_TAP,
    TEST_STEPS_STEP_TAP_REFUSAL,
    TEST_STEPS_STEP_DRAG,
    TEST_STEPS_STEP_SIZE,
    TEST_STEPS_STEP_STORED,
    TEST_STEPS_STEP_STORED_SECRET,
    TEST_STEPS_STEP_EXPECT_STORED_SECRET,
    TEST_STEPS_STEP_EPOCH,
    TEST_STEPS_STEP_TIME_ZONE,
    TEST_STEPS_STEP_AT,
    TEST_STEPS_STEP_LOCALE,
    TEST_STEPS_STEP_PREFER,
    TEST_STEPS_STEP_BEFORE_DATA,
    TEST_STEPS_STEP_ANSWER_EVENTS,
    TEST_STEPS_STEP_ANSWER_FETCH,
    TEST_STEPS_STEP_FAIL_FETCH,
    TEST_STEPS_STEP_ANSWER_CALL,
    TEST_STEPS_STEP_FAIL_CALL,
    TEST_STEPS_STEP_FAIL_SECRET,
    TEST_STEPS_STEP_DEFER_SEND,
    TEST_STEPS_STEP_RELEASE_SEND,
    TEST_STEPS_STEP_EMIT,
    TEST_STEPS_STEP_RELEASE_EMIT,
    TEST_STEPS_STEP_DEFER_FETCH,
    TEST_STEPS_STEP_RELEASE_FETCH,
    TEST_STEPS_STEP_DEFER_CALL,
    TEST_STEPS_STEP_RELEASE_CALL,
    TEST_STEPS_STEP_PASS_FETCH,
    TEST_STEPS_STEP_REQUEST,
    TEST_STEPS_STEP_FRESH,
    TEST_STEPS_STEP_SEED,
    TEST_STEPS_STEP_TYPE,
    TEST_STEPS_STEP_TYPE_REFUSAL,
    TEST_STEPS_STEP_KEY,
    TEST_STEPS_STEP_PICK,
    TEST_STEPS_STEP_AUTHORIZE,
    TEST_STEPS_STEP_CLIPBOARD,
    TEST_STEPS_STEP_CLOCK,
    TEST_STEPS_STEP_ROTATE,
    TEST_STEPS_STEP_FOLD,
    TEST_STEPS_STEP_KEYBOARD_HEIGHT,
    TEST_STEPS_STEP_AWAIT_KEYBOARD,
    TEST_STEPS_STEP_RESIZE,
    TEST_STEPS_STEP_SCREENSHOT,
    TEST_STEPS_STEP_SCREENSHOT_REGION,
    TEST_STEPS_STEP_EXPECT_REFUSAL,
    TEST_STEPS_STEP_EXPECT_TREE,
    TEST_STEPS_STEP_EXPECT_DISABLED,
    TEST_STEPS_STEP_EXPECT_FOCUSED,
    TEST_STEPS_STEP_REMEMBER_LAYOUT,
    TEST_STEPS_STEP_EXPECT_LAYOUT,
    TEST_STEPS_STEP_EXPECT_TEXT,
    TEST_STEPS_STEP_DISMISS_BROWSER,
    TEST_STEPS_STEP_SCROLL,
    TEST_STEPS_STEP_EXPECT_SENT,
    TEST_STEPS_STEP_EXPECT_NAME,
    TEST_STEPS_STEP_EXPECT_DRAG,
    TEST_STEPS_STEP_RELOAD,
    TEST_STEPS_STEP_CLOSE,
    TEST_STEPS_STEP_BACK,
    TEST_STEPS_STEP_EXPECT_STATE,
    TEST_STEPS_STEP_EXPECT_MEDIA_SESSION,
    TEST_STEPS_STEP_EXPECT_MEDIA_SESSION_ACTION,
    TEST_STEPS_STEP_EXPECT_SOUND,
    TEST_STEPS_STEP_EXPECT_WAKELOCK,
    TEST_STEPS_STEP_MIDI,
    TEST_STEPS_STEP_PERF,
    TEST_STEPS_STEP_EXPECT_PERF,
    TEST_STEPS_STEP_EXPECT_FETCH,
    TEST_STEPS_STEP_EXPECT_REQUEST,
    TEST_STEPS_STEP_EXPECT_NO_REQUESTS,
    TEST_STEPS_STEP_EXPECT_NO_FAILURES,
};
// One step of a `test`.
struct test_steps_step {
    enum test_steps_step_kind kind;
    union {
        // Inputs committed in order before the test lets replies land.
        struct {
            // Plain taps, edits and key presses.
            struct test_steps_step_list steps;
            // The block's opening line.
            struct syntax_span span;
        } burst;
        // `tap "testId"`, or one of the driver's other forms of it (`modifiers "Shift"`
        // for a press with keys held).
        struct {
            // The node, by `testId`.
            struct slice target;
            // Which input: a press, unless the step names another.
            struct tap_form form;
            // `modifiers "Shift+Meta"`: the keys held through a press; the empty
            // string means none.
            struct slice modifiers;
            // Where.
            struct syntax_span span;
        } tap;
        // `tap "testId" … expect refusal`: a tap that must be refused or dropped by the
        // engine.
        struct {
            // The node, by `testId`.
            struct slice target;
            // Which input: a press, unless the step names another.
            struct tap_form form;
            // `modifiers "Shift+Meta"`: the keys held through a press; the empty
            // string means none.
            struct slice modifiers;
            // Where.
            struct syntax_span span;
        } tap_refusal;
        // `tap "testId" drag dx dy [from x y] [mouse] [press ms] [over ms] [hold ms]
        // [into keyboard] [during "op" …]`: one whole drag from the node's middle, or
        // from `from` in its box, a finger's or the left button's; the driver's `tap …
        // drag`. `tap "A" drag to "B" [at x y] …` ends at B's middle, or at `at` from its
        // top left (LLP 1094 D12). `during` is last: quoted reads or `clock` while the
        // finger is down, after the move and before the hold.
        struct {
            // The node, by `testId`.
            struct slice target;
            // Points across (0 for a drag `to` a node).
            double dx;
            // Points down (0 for a drag `to` a node).
            double dy;
            // The node it ends on, by `testId`, and where in its box.
            struct slice_f64_f64_pair_option_pair_option to;
            // Where it starts, an offset from the node's top left; its middle when
            // `None`.
            struct f64_f64_pair_option from;
            // The left button rather than a finger, where a carrier has both.
            bool mouse;
            // Extend the end below the viewport, above the screen's bottom safe area.
            struct slice_option into;
            // Milliseconds held before the move.
            struct f64_option press;
            // Milliseconds the move takes.
            struct f64_option over;
            // Milliseconds held after the move.
            struct f64_option hold;
            // Quoted ops run while the finger is down, after the move, before the
            // hold. Empty when the step names none.
            struct during_op_list during;
            // Additional moves relative to the previous position, before release.
            struct drag_leg_list path;
            // Where.
            struct syntax_span span;
        } drag;
        // `size 1200x800`: the viewport the test's session opens at, its first step.
        struct {
            // Points across.
            double width;
            // Points down.
            double height;
            // Where.
            struct syntax_span span;
        } size;
        // `stored draft "old note"` supplies a persisted root value at first launch.
        struct {
            // The root state's name.
            struct slice name;
            // The setting as JSON text.
            struct slice value;
            // Where.
            struct syntax_span span;
        } stored;
        // Seed the case's secret store before launch.
        struct {
            // Kept name.
            struct slice name;
            // Synthetic credential.
            struct secret_value value;
            // Where.
            struct syntax_span span;
        } stored_secret;
        // Check that the store no longer holds a credential.
        struct {
            // Kept name.
            struct slice name;
            // Where.
            struct syntax_span span;
        } expect_stored_secret;
        // `epoch "2026-09-21T12:00:00Z"` (or Unix milliseconds, or `now`): the date at
        // the session clock's zero, the driver's `--epoch`.
        struct {
            // An ISO date, whole milliseconds or `now`, as the driver takes it.
            struct slice value;
            // Where.
            struct syntax_span span;
        } epoch;
        // `time-zone "America/New_York"`: the session's IANA zone, `--time-zone`.
        struct {
            // The zone.
            struct slice zone;
            // Where.
            struct syntax_span span;
        } time_zone;
        // `at "/item/7#moves"`: the location the app opens at, its fragment included, the
        // driver's `--url` with a path (LLP 1153 D5).
        struct {
            // The location, a path with its query and fragment.
            struct slice location;
            // Where.
            struct syntax_span span;
        } at;
        // `locale "fr-FR"`: the session's BCP 47 locale, `--locale`.
        struct {
            // The tag.
            struct slice tag;
            // Where.
            struct syntax_span span;
        } locale;
        // A media preference or a module's permission, before observations or between
        // steps.
        struct {
            // A CSS media feature, or `permission.` and the module's name.
            struct slice name;
            // The driver's value.
            struct slice value;
            // Where.
            struct syntax_span span;
        } prefer;
        // `before data` skips the initial `clock data` wait. A native app runs on real
        // time before the driver connects; the web uses the agent's.
        struct {
            // Where.
            struct syntax_span span;
        } before_data;
        // One schedule per subscription to a declared stream.
        struct {
            // Resource selected by the app.
            struct slice resource;
            // Milliseconds after opening, in delivery order.
            struct u32_stream_event_pair_list events;
            // Where.
            struct syntax_span span;
        } answer_events;
        // An immediate HTTP response supplied by the test at request delivery.
        struct {
            // Prefix of the released request URL.
            struct slice prefix;
            // Optional method restriction.
            struct slice_option method;
            // Final HTTP status the data source receives.
            uint16_t status;
            // Ordered header fields, including the body's content type.
            struct slice_slice_pair_list headers;
            // UTF-8 text or serialized JSON.
            struct slice body;
            // Where.
            struct syntax_span span;
        } answer_fetch;
        // `fail fetch "https://api.example.com/" [times 2]` (LLP 1103): every later fetch
        // whose URL starts with the prefix fails as a refused connection does, or the
        // next `times` of them. Leading a test's steps (or at a file's top level) it is
        // armed before the app's first data load, as a launch line; later it is a step.
        struct {
            // What a matching fetch's URL starts with.
            struct slice prefix;
            // The failure at the door; omission keeps the network failure.
            struct fetch_failure_option kind;
            // How many matching fetches fail; `None`, every one until `pass`.
            struct u32_option times;
            // Where.
            struct syntax_span span;
        } fail_fetch;
        // A JSON reply delivered to a named source or module operation in this test.
        struct {
            // Name exported by the provider.
            struct slice source;
            // The JSON value, checked at the ordinary delivery boundary.
            struct slice body;
            // Where.
            struct syntax_span span;
        } answer_call;
        // Fail the next calls to a declared app source at the delivery door.
        struct {
            // The declared app source's name.
            struct slice source;
            // Which typed failure the source receives.
            struct call_failure kind;
            // How many matching calls fail.
            uint32_t times;
            // Where.
            struct syntax_span span;
        } fail_call;
        // Fail the next admitted `exact:secrets` operation on a declared name without
        // changing its value.
        struct {
            // The declared secret name.
            struct slice name;
            // Where.
            struct syntax_span span;
        } fail_secret;
        // Keep a mutation's replies pending until `release send`.
        struct {
            // The mutation name in the app.
            struct slice slot;
            // Where.
            struct syntax_span span;
        } defer_send;
        // Resume delivery and land the slot's live replies in readiness order.
        struct {
            // The mutation name in the app.
            struct slice slot;
            // Where.
            struct syntax_span span;
        } release_send;
        // `emit "testId" event with JSON`: the native view sends one of its declared
        // events. `defer emit … as name` keeps the event for the mount that exists at
        // this step.
        struct {
            // The view, by `testId`.
            struct slice target;
            // The event its module declares.
            struct slice event;
            // The payload as JSON text. None for an event without one.
            struct slice_option payload;
            // The name `release emit` takes. None sends the event now.
            struct slice_option held;
            // `expect refusal`: the event must be refused or dropped.
            bool refused;
            // Where.
            struct syntax_span span;
        } emit;
        // `release emit name`: the mount of the `defer emit` sends its event.
        struct {
            // The name in the `defer emit`.
            struct slice name;
            // `expect refusal`: the event must be refused or dropped.
            bool refused;
            // Where.
            struct syntax_span span;
        } release_emit;
        // Keep replies to matching requests pending until `release fetch`.
        struct {
            // Prefix of the released request URL.
            struct slice prefix;
            // Optional method restriction.
            struct slice_option method;
            // Where.
            struct syntax_span span;
        } defer_fetch;
        // Land the live replies that the same selector deferred, in readiness order.
        struct {
            // The prefix of the `defer fetch`.
            struct slice prefix;
            // The method of the `defer fetch`.
            struct slice_option method;
            // How many of the oldest replies land while the deferral stays; `None`
            // ends it.
            struct u32_option times;
            // Where.
            struct syntax_span span;
        } release_fetch;
        // Keep replies to calls of an app source or package operation pending until
        // `release call`.
        struct {
            // The declared name.
            struct slice source;
            // Where.
            struct syntax_span span;
        } defer_call;
        // Land the live replies that `defer call` holds under this name, in readiness
        // order.
        struct {
            // The declared name.
            struct slice source;
            // How many of the oldest replies land while the deferral stays; `None`
            // ends it.
            struct u32_option times;
            // Where.
            struct syntax_span span;
        } release_call;
        // `pass fetch "…"`: the prefix stops failing (LLP 1103).
        struct {
            // The prefix a `fail fetch` armed.
            struct slice prefix;
            // Where.
            struct syntax_span span;
        } pass_fetch;
        // `request POST "/items" {"title": "Bread"} as grace [expect 409]` (LLP 1116.006
        // D8): the driver writes through the app's server as another person.
        struct {
            // `GET`, `POST`, `PUT`, `PATCH` or `DELETE`.
            struct slice method;
            // Under the server URL the app calls (`/items`), or a whole URL.
            struct slice path;
            // The body, as JSON text.
            struct slice_option body;
            // Whose cookies and bearer token it carries.
            struct slice_option persona;
            // `expect 409` (LLP 1116.010 D3): the refusal's status; `None`: any 2xx.
            struct u16_option status;
            // Where.
            struct syntax_span span;
        } request;
        // `fresh` or `fresh "seed.json"`: before the test opens, the data service dev
        // server the app fetches is emptied (`POST /dev/reset`), and seeded with the
        // file's `[{table, row}]` when one is named (a path from the test file). At a
        // file's top level, before every test in it.
        struct {
            // The seed file, as written.
            struct slice_option seed;
            // Where.
            struct syntax_span span;
        } fresh;
        // `seed 7`: the session's `exactTime().seed`, `--seed`.
        struct {
            // A whole number from 0 through 2^32 − 1.
            double seed;
            // Where.
            struct syntax_span span;
        } seed;
        // `type "testId" "text"`, or `… append`.
        struct {
            // The field, by `testId`.
            struct slice target;
            // The text.
            struct slice text;
            // `append`: after the field's value, not in place of it.
            bool append;
            // Where.
            struct syntax_span span;
        } type;
        // `type "testId" "text" [append] expect refusal`: a write that must be refused or
        // dropped.
        struct {
            // The field, by `testId`.
            struct slice target;
            // The text.
            struct slice text;
            // `append`: after the field's value, not in place of it.
            bool append;
            // Where.
            struct syntax_span span;
        } type_refusal;
        // `type "testId" key "Enter"`, or `down`, `up`, or `for <ms>`.
        struct {
            // The field, by `testId`.
            struct slice target;
            // The key's web name.
            struct slice key;
            // `down` or `up`; `None` is a press (down and up).
            struct slice_option phase;
            // Milliseconds the key stays down, on the virtual clock. Not with
            // `phase`.
            struct f64_option duration;
            // Where.
            struct syntax_span span;
        } key;
        // `pick "id" "path"…` / `pick "id" cancel`: answer the device request held at the
        // node whose `id` (or `testId`) a picker named, or the one hold with that
        // capability (`open-directory`, `pick`, `export`, …), whatever its ticket. Paths
        // are the test file's.
        struct {
            // The node the answer arrives at, or a capability.
            struct slice target;
            // The files or folders chosen; empty for `cancel`.
            struct slice_list paths;
            // Where.
            struct syntax_span span;
        } pick;
        // `authorize` / `authorize cancel`: complete the held sign-in (LLP 1146 D4). The
        // driver requests its authorization URL from the app's declared fixture server,
        // redirects not followed, and answers the hold with the `Location` it returns;
        // `cancel` answers 499.
        struct {
            // `authorize cancel`.
            bool cancel;
            // Where.
            struct syntax_span span;
        } authorize;
        // `type "testId" copy`, `… cut`, `… paste "text"`: the clipboard's event at the
        // node, a paste carrying `text` as the clipboard's.
        struct {
            // The node, by `testId`.
            struct slice target;
            // `copy`, `cut` or `paste`.
            struct slice edit;
            // A paste's text; empty for copy and cut.
            struct slice text;
            // Where.
            struct syntax_span span;
        } clipboard;
        // `clock settle`, `clock data`, `clock held …`, `clock until state …`, `clock
        // +ms`, `clock +ms real`, `clock ms`.
        struct {
            // The argument as the agent takes it.
            struct slice arg;
            // Where.
            struct syntax_span span;
        } clock;
        // Turn an iOS simulator and wait for the scene.
        struct {
            // The requested interface orientation, as reported by `layout`.
            struct slice orientation;
            // Where.
            struct syntax_span span;
        } rotate;
        // Move the iOS simulator's hinge and wait for its angle.
        struct {
            // Hinge angle from closed (0) to fully open (180).
            double degrees;
            // Where.
            struct syntax_span span;
        } fold;
        // Commit a resting keyboard overlap in an authored test.
        struct {
            // Logical points, or None to release the test override.
            struct f64_option points;
            // Where.
            struct syntax_span span;
        } keyboard_height;
        // `await keyboard overlap` / `await keyboard no overlap` (LLP 1039 D11): wait on
        // iOS simulator or Android API 31+ for the current generation's accepted resting
        // overlap to be > 0 or == 0.
        struct {
            // `true` for `overlap` (> 0), `false` for `no overlap` (== 0).
            bool overlap;
            // Where.
            struct syntax_span span;
        } await_keyboard;
        // `resize 800x600`: the window (a desktop's, the browser's), mid-test, as the
        // driver's `resize` (reader: repagination on resize).
        struct {
            // Points.
            double width;
            // Points.
            double height;
            // Where.
            struct syntax_span span;
        } resize;
        // `screenshot "file.png"`.
        struct {
            // The file.
            struct slice path;
            // Where.
            struct syntax_span span;
        } screenshot;
        // Save a crop for this test or compare it with a saved one.
        struct {
            // The node whose top left anchors the crop.
            struct slice target;
            // Left, top, width and height in logical pixels.
            struct u32_x4 rect;
            // The reference local to this test.
            struct slice name;
            // None saves the reference. Some compares each channel with this
            // tolerance.
            struct u8_option within;
            // Where.
            struct syntax_span span;
        } screenshot_region;
        // `expect refusal "mutation"`: the named send must be refused.
        struct {
            // Mutation name, as reported by the runner.
            struct slice target;
            // Where.
            struct syntax_span span;
        } expect_refusal;
        // `expect tree has "testId"` / `expect tree missing "testId"`.
        struct {
            // The node, by `testId`.
            struct slice target;
            // Present, or absent.
            bool present;
            // Where.
            struct syntax_span span;
        } expect_tree;
        // `expect disabled "testId"` / `expect enabled "testId"` (LLP 1116.010 D3):
        // whether the control the node names is disabled (its `disabled` attribute).
        struct {
            // The node, by `testId`.
            struct slice target;
            // `disabled`, or `enabled`.
            bool disabled;
            // Where.
            struct syntax_span span;
        } expect_disabled;
        // `expect focused "testId"`: the node holds the keyboard focus, as each host's
        // tree reports it (the web's `document.activeElement`, the platform's first
        // responder).
        struct {
            // The node, by `testId`.
            struct slice target;
            // Where.
            struct syntax_span span;
        } expect_focused;
        // `remember layout "testId" as NAME`: keep the node's box for the rest of the
        // test.
        struct {
            // The node, by `testId`.
            struct slice target;
            // The name that later checks give in place of a testId.
            struct slice name;
            // Where.
            struct syntax_span span;
        } remember_layout;
        // A comparison between measurements of presented boxes in viewport points (LLP
        // 1012).
        struct {
            // The box to measure.
            struct layout_box target;
            // The measurement to read from the box.
            struct slice dimension;
            // `Equal`, `AtLeast` or `AtMost`.
            enum state_comparison comparison;
            // The expected measurement.
            struct layout_operand value;
            // The allowed difference, in viewport points.
            struct f64_option tolerance;
            // Where.
            struct syntax_span span;
        } expect_layout;
        // `expect text "testId" == "value"`: the node's text — its `text` prop, else its
        // descendants' text in order (the web's `textContent`), else a field's value.
        struct {
            // The node, by `testId`.
            struct slice target;
            // The text.
            struct slice value;
            // Where.
            struct syntax_span span;
        } expect_text;
        // Answer the live browser invocation with a dismissal.
        struct {
            // Source extent.
            struct syntax_span span;
        } dismiss_browser;
        // Reveal a mounted test ID through its enclosing scroll views.
        struct {
            // The test ID.
            struct slice target;
            // Source extent.
            struct syntax_span span;
        } scroll;
        // Count committed sends or read a path in the most recent arguments.
        struct {
            // Source name with an optional argument index and field path.
            struct slice path;
            // Expected count or argument literal.
            struct expr value;
            // Source extent.
            struct syntax_span span;
        } expect_sent;
        // `expect name "testId" == "value"` reads a control's accessible name.
        struct {
            // The control's test ID.
            struct slice target;
            // The whole nonblank name.
            struct slice value;
            // Source extent.
            struct syntax_span span;
        } expect_name;
        // Inspect a mounted source without starting a drag (LLP 1263.003 D1).
        struct {
            // Source test ID.
            struct slice target;
            // A missing kind asks for the complete absence of an offer.
            struct slice_option kind;
            // A required representation, or a forbidden one.
            bool present;
            // Optional exact text or app-local value.
            struct slice_option value;
            // Optional exported file name.
            struct slice_option name;
            // Source extent.
            struct syntax_span span;
        } expect_drag;
        // `reload`: the app restarts on the scratch store it had, so what it kept is what
        // it reads.
        struct {
            // Where.
            struct syntax_span span;
        } reload;
        // `close`: the window's close button, as ⌘W or the red button press it, asking
        // its `beforeunload` first; a window a handler keeps stays, and the test goes on.
        struct {
            // Where.
            struct syntax_span span;
        } close;
        // `back`: the platform's Back, as a person takes it (LLP 1116.006 D4): an open
        // dialog's cancel (Escape), else the top sheet dismissed (its swipe down), else
        // the pushed route popped (iOS's Back button, the browser's Back, ⌘[). With
        // nothing to go back from, the step fails.
        struct {
            // Where.
            struct syntax_span span;
        } back;
        // `expect state name <comparison> literal`: a slot, derive, or resource from the
        // `state` reply, or a field of one (`name.field.field`), or a list index
        // (`rows.0`), compared to a number (negative included), string, bool, or `none`.
        struct {
            // The declaration's name, then fields and list indexes, joined by `.`.
            struct slice name;
            // The comparison.
            enum state_comparison comparison;
            // A literal, alternatives for `in`, or an identifier holding the other
            // state path.
            struct expr value;
            // Where.
            struct syntax_span span;
        } expect_state;
        // `expect mediasession FIELD == "value"` (LLP 1098 D10): a field of
        // `state.mediaSession`, the owner by its testId; `none` for no owner.
        struct {
            // `owner`, `title`, `artist`, `album`, `artwork` or `playbackState`.
            struct slice field;
            // The value; `None` is `none`.
            struct slice_option value;
            // Where.
            struct syntax_span span;
        } expect_media_session;
        // `expect mediasession has|missing "action"` (LLP 1098 D10): whether the
        // session's owner offers it to the platform.
        struct {
            // `play`, `pause`, or one of the six.
            struct slice action;
            // `has`, or `missing`.
            bool present;
            // Where.
            struct syntax_span span;
        } expect_media_session_action;
        // `expect sound has|missing "src" [at N] [gain N] [ends N] [playbackRate N] [pan
        // N] [by word]` (LLP 1096 D10): a voice in the runner's record of that source
        // that matches every clause given, or none that does.
        struct {
            // The declared sound, by its path.
            struct slice src;
            // `has`, or `missing`.
            bool present;
            // Its effective start, in runner milliseconds.
            struct f64_option at;
            // Its gain.
            struct f64_option gain;
            // Its end, in runner milliseconds.
            struct f64_option ends;
            // Its playback rate (LLP 1125 D10); a voice without one has 1.
            struct f64_option playback_rate;
            // Its pan; a voice without one has 0.
            struct f64_option pan;
            // How it ended: `end`, `group`, `cut`, `stop` or `cancelled` (D4).
            struct slice_option by;
            // Where.
            struct syntax_span span;
        } expect_sound;
        // `expect wakelock held|released`: the displayed elements requesting the lock,
        // not whether the OS granted it (LLP 1125 D11).
        struct {
            // Whether the holder record is nonempty.
            bool held;
            // Where.
            struct syntax_span span;
        } expect_wakelock;
        // MIDI's steps (LLP 1125 §4): `prefer midi.…`, `tap midi`, `expect midi`.
        struct {
            // Which.
            struct midi_step step;
            // Where.
            struct syntax_span span;
        } midi;
        // `perf` with an indented block of steps: their work, counted as one window that
        // the `expect perf` lines after it read (LLP 1146 D3).
        struct {
            // The measured steps.
            struct test_steps_step_list steps;
            // Where.
            struct syntax_span span;
        } perf;
        // `expect perf query <resource> == n`, `built "<name>" <= n` or `evaluated
        // "<name>" == n`: a count of the last `perf` block's window.
        struct {
            // `query`, `built` or `evaluated`.
            struct slice subject;
            // The resource, or a `testId` or component name.
            struct slice target;
            // `<=` rather than `==`.
            bool at_most;
            // The count.
            uint32_t value;
            // Where.
            struct syntax_span span;
        } expect_perf;
        // Check matching HTTP releases since the test began, including earlier launches.
        struct {
            // The filter and what it must match.
            struct fetch_assertion assertion;
            // Where.
            struct syntax_span span;
        } expect_fetch;
        // The final tap released exactly this HTTP request (and optional JSON body).
        struct {
            // HTTP method.
            struct slice method;
            // Complete request URL.
            struct slice url;
            // Expected JSON value, or `None` for a bodiless request (such as `GET`).
            struct slice_option body;
            // Where.
            struct syntax_span span;
        } expect_request;
        // `expect no requests`: the preceding input released no HTTP work.
        struct {
            // Where.
            struct syntax_span span;
        } expect_no_requests;
        // `expect no failures`: no resource or send failed, and the runner raised no
        // alert, that the test did not arrange (LLP 1146 D4).
        struct {
            // Where.
            struct syntax_span span;
        } expect_no_failures;
    };
};

// One move with the original pointer still down.
struct drag_leg {
    // Horizontal displacement in points.
    double dx;
    // Vertical displacement in points.
    double dy;
    // Move duration in milliseconds.
    struct f64_option over;
    // Delay before continuing in milliseconds.
    struct f64_option hold;
    // Observations at the end of the move.
    struct during_op_list during;
};

enum during_op_kind : uint8_t {
    DURING_OP_READ,
    DURING_OP_EXPECT,
};
// A quoted operation while the pointer is down.
struct during_op {
    enum during_op_kind kind;
    union {
        // A driver read or clock command.
        struct slice read;
        // A parsed assertion at the quoted command's source position.
        struct test_steps_step *expect;
    };
};

// What a tool does, in the author's word (LLP 1111 D3).
enum consequence : uint8_t {
    // `reads`: changes nothing the person keeps.
    CONSEQUENCE_READS,
    // `writes`: changes or adds to what the person keeps.
    CONSEQUENCE_WRITES,
    // `destroys`: removes what the person keeps.
    CONSEQUENCE_DESTROYS,
};

// A `tool` line.
struct tool {
    // Its name, as a caller calls it.
    struct slice name;
    // `reads`, `writes` or `destroys`.
    enum consequence consequence;
    // `additive` (after `writes` only): adds, never overwrites.
    bool additive;
    // `idempotent`: a repeat has no further effect.
    bool idempotent;
    // `closed`: touches only the app's own data.
    bool closed;
    // The description, as a caller reads it.
    struct slice description;
    // The root action it runs, and where its name is.
    struct slice_syntax_span_pair action;
    // `returns EXPR`: the call's value.
    struct expr_option returns;
    // `fails when EXPR`: the call failed.
    struct expr_option fails;
    // `available when EXPR`: while false, the tool is not offered.
    struct expr_option available;
    // Where.
    struct syntax_span span;
};

// The names a node or an expression binds over one list or operand under it: a `for`'s item and
// position over its body, a `match`'s `some(x)` or variant pattern over that arm, a view `let`'s
// name over its body, an arrow's parameters over its body, an expression `let`'s name over its
// body. Empty everywhere else.
struct binds {
    struct slice_list names;
    struct slice_option index;
};

struct ast_node_list_binds_pair {
    struct ast_node_list first;
    struct binds second;
};

struct ast_node_list_binds_pair_x2 {
    struct ast_node_list_binds_pair at[2];
};

enum scoped_child_lists_kind : uint8_t {
    SCOPED_CHILD_LISTS_FIXED,
    SCOPED_CHILD_LISTS_ARMS,
};
// Zero-allocation iterator over a `Node`'s direct child lists with their binders.
struct scoped_child_lists {
    enum scoped_child_lists_kind kind;
    union {
        // Fixed 0..=2 child lists (`Element`, `Use`, `When`, `Each`, `Match`, `Let`,
        // `WithStyle`, `Section`, leaf).
        struct {
            // Slots in source order.
            struct ast_node_list_binds_pair_x2 items;
            // Next front index.
            uint8_t front;
            // Exclusive back index.
            uint8_t back;
        } fixed;
        // Multi-arm match child lists (`Node::MatchArms`).
        struct view_match_arm_list arms;
    };
};

struct ast_node_list_mut_binds_pair {
    struct ast_node_list *first;
    struct binds second;
};

struct ast_node_list_mut_binds_pair_option {
    bool some;
    struct ast_node_list_mut_binds_pair value;
};

enum scoped_child_lists_mut_kind : uint8_t {
    SCOPED_CHILD_LISTS_MUT_FIXED,
    SCOPED_CHILD_LISTS_MUT_ARMS,
};
// Zero-allocation mutable iterator over a `Node`'s direct child lists with their binders.
struct scoped_child_lists_mut {
    enum scoped_child_lists_mut_kind kind;
    union {
        // Fixed 0..=2 mutable child lists.
        struct {
            // First child list.
            struct ast_node_list_mut_binds_pair_option first;
            // Second child list.
            struct ast_node_list_mut_binds_pair_option second;
        } fixed;
        // Multi-arm match mutable child lists.
        struct view_match_arm_list arms;
    };
};

struct ast_node_list_binds_pair_list {
    struct ast_node_list_binds_pair *at;
    uint32_t count, room;
};

// Zero-allocation iterator over a `Node`'s direct child lists.
struct child_lists {
    struct ast_node_list_binds_pair_list value;
};

struct ast_node_list_mut_binds_pair_list {
    struct ast_node_list_mut_binds_pair *at;
    uint32_t count, room;
};

// Zero-allocation mutable iterator over a `Node`'s direct child lists.
struct child_lists_mut {
    struct ast_node_list_mut_binds_pair_list value;
};

struct ast_node_list_list {
    struct ast_node_list *at;
    uint32_t count, room;
};

// The iterator `Node::walk` returns.
struct walk_walk {
    struct ast_node_list_list stack;
};

struct const_scalar_option {
    bool some;
    struct const_scalar value;
};

struct slice_const_scalar_pair_list {
    struct slice_const_scalar_pair *at;
    uint32_t count, room;
};

struct slice_const_scalar_pair {
    struct slice first;
    struct const_scalar second;
};

struct syntax_span_slice_pair {
    struct syntax_span first;
    struct slice second;
};

struct syntax_span_syntax_span_pair {
    struct syntax_span first;
    struct syntax_span second;
};

struct slice_expr_syntax_span_triple {
    struct slice first;
    struct expr second;
    struct syntax_span third;
};

struct named_slot_list {
    struct named_slot *at;
    uint32_t count, room;
};

struct syntax_span_syntax_span_list_pair {
    struct syntax_span first;
    struct syntax_span_list second;
};

struct u32_stream_event_pair {
    uint32_t first;
    struct stream_event second;
};

struct slice_bin_op_pair_list {
    struct slice_bin_op_pair *at;
    uint32_t count, room;
};

struct slice_bin_op_pair {
    struct slice first;
    enum bin_op second;
};

struct ast_binding_ref_expr_pair_list {
    struct ast_binding_ref_expr_pair *at;
    uint32_t count, room;
};

struct ast_binding_ref_expr_pair {
    const struct ast_binding *first;
    struct expr second;
};

struct ast_binding_inline_owner_u32_triple {
    struct ast_binding first;
    struct inline_owner second;
    uint32_t third;
};

struct ast_action_u32_pair {
    struct ast_action first;
    uint32_t second;
};

struct expr_inline_owner_pair {
    struct expr first;
    struct inline_owner second;
};

struct inline_owner_u32_pair {
    struct inline_owner first;
    uint32_t second;
};

struct inline_owner_slice_pair {
    struct inline_owner first;
    struct slice second;
};

struct u32_syntax_span_pair {
    uint32_t first;
    struct syntax_span second;
};

struct stmt_ref_list {
    const struct stmt **at;
    uint32_t count, room;
};

struct expr_ref_expr_list_pair {
    const struct expr *first;
    struct expr_list second;
};

struct expr_ref_expr_list_pair_option {
    bool some;
    struct expr_ref_expr_list_pair value;
};

struct stmt_option {
    bool some;
    struct stmt value;
};

struct ambiguous_list {
    struct ambiguous *at;
    uint32_t count, room;
};

struct ast_file_syntax_error_list_pair {
    struct ast_file first;
    struct syntax_error_list second;
};

struct expanded_syntax_error_list_pair {
    struct expanded first;
    struct syntax_error_list second;
};

struct bool_arms_expansion_pair {
    bool first;
    struct arms_expansion second;
};

struct syntax_span_syntax_span_pair_option {
    bool some;
    struct syntax_span_syntax_span_pair value;
};

struct syntax_span_u32_pair_list {
    struct syntax_span_u32_pair *at;
    uint32_t count, room;
};

struct syntax_span_u32_pair {
    struct syntax_span first;
    uint32_t second;
};

struct syntax_span_x2 {
    struct syntax_span at[2];
};

struct syntax_span_x2_x2 {
    struct syntax_span_x2 at[2];
};

struct slice_syntax_span_slice_pair_result {
    bool ok;
    union {
        struct slice value;
        struct syntax_span_slice_pair error;
    };
};

struct u32_u16_pair_syntax_span_map {
    struct u32_u16_pair_syntax_span_map_entry *at;
    uint32_t count, room;
};

struct u32_u32_pair_syntax_span_map {
    struct u32_u32_pair_syntax_span_map_entry *at;
    uint32_t count, room;
};

struct u32_size_pair_syntax_span_syntax_span_list_pair_map {
    struct u32_size_pair_syntax_span_syntax_span_list_pair_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_slice_pair_list {
    struct syntax_span_slice_pair *at;
    uint32_t count, room;
};

struct slice_syntax_span_set_map {
    struct slice_syntax_span_set_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_slice_option_pair {
    struct syntax_span first;
    struct slice_option second;
};

struct syntax_span_slice_option_pair_option {
    bool some;
    struct syntax_span_slice_option_pair value;
};

struct syntax_span_set_option {
    bool some;
    struct syntax_span_set value;
};

struct u32_size_pair_syntax_span_map {
    struct u32_size_pair_syntax_span_map_entry *at;
    uint32_t count, room;
};

struct u32_size_pair_syntax_span_map_option {
    bool some;
    struct u32_size_pair_syntax_span_map value;
};

struct u64_syntax_span_pair_list {
    struct u64_syntax_span_pair *at;
    uint32_t count, room;
};

struct u64_syntax_span_pair {
    uint64_t first;
    struct syntax_span second;
};

struct expr_option_option {
    bool some;
    struct expr_option value;
};

struct ast_action_list_option {
    bool some;
    struct ast_action_list value;
};

struct expr_ref_list {
    const struct expr **at;
    uint32_t count, room;
};

struct route_guard_decl_ref_list {
    const struct route_guard_decl **at;
    uint32_t count, room;
};

struct ast_node_list_option {
    bool some;
    struct ast_node_list value;
};

struct syntax_ast_param_expr_slice_triple_list {
    struct syntax_ast_param_expr_slice_triple *at;
    uint32_t count, room;
};

struct syntax_ast_param_expr_slice_triple {
    struct syntax_ast_param first;
    struct expr second;
    struct slice third;
};

struct stmt_expr_ref_expr_ref_triple {
    struct stmt first;
    const struct expr *second;
    const struct expr *third;
};

struct stmt_expr_ref_expr_ref_triple_option {
    bool some;
    struct stmt_expr_ref_expr_ref_triple value;
};

struct expr_list_resource_pages_option_pair {
    struct expr_list first;
    struct resource_pages_option second;
};

struct match_pattern_size_pair {
    struct match_pattern first;
    size_t second;
};

struct shared_reads_reader_list {
    struct shared_reads_reader *at;
    uint32_t count, room;
};

struct ast_node_list_slice_ast_node_list_map_pair {
    struct ast_node_list first;
    struct slice_ast_node_list_map second;
};

struct use_node_prepared_option {
    bool some;
    struct use_node_prepared value;
};

struct slice_instance_list_map_syntax_error_list_pair {
    struct slice_instance_list_map first;
    struct syntax_error_list second;
};

struct expanded_ast_component_list_syntax_error_list_triple {
    struct expanded first;
    struct ast_component_list second;
    struct syntax_error_list third;
};

struct slice_ast_component_ref_map {
    struct slice_ast_component_ref_map_entry *at;
    uint32_t count, room;
};

struct expanded_syntax_error_list_syntax_span_set_option_triple {
    struct expanded first;
    struct syntax_error_list second;
    struct syntax_span_set_option third;
};

struct slice_syntax_ast_param_ref_list_map {
    struct slice_syntax_ast_param_ref_list_map_entry *at;
    uint32_t count, room;
};

struct syntax_ast_param_ref_list {
    const struct syntax_ast_param **at;
    uint32_t count, room;
};

struct slice_slice_expr_list_syntax_span_triple_map {
    struct slice_slice_expr_list_syntax_span_triple_map_entry *at;
    uint32_t count, room;
};

struct slice_expr_list_syntax_span_triple {
    struct slice first;
    struct expr_list second;
    struct syntax_span third;
};

struct raw_token_list {
    struct raw_token *at;
    uint32_t count, room;
};

struct delim_list {
    enum delim *at;
    uint32_t count, room;
};

struct slice_bool_syntax_span_triple_list {
    struct slice_bool_syntax_span_triple *at;
    uint32_t count, room;
};

struct slice_bool_syntax_span_triple {
    struct slice first;
    bool second;
    struct syntax_span third;
};

struct slice_slice_type_expr_triple {
    struct slice first;
    struct slice second;
    struct type_expr third;
};

struct ast_component_ref_list {
    const struct ast_component **at;
    uint32_t count, room;
};

struct ast_file_ref_list {
    const struct ast_file **at;
    uint32_t count, room;
};

struct outer_ast_attr_list_mut_pair {
    struct outer first;
    struct ast_attr_list *second;
};

struct outer_ast_attr_list_mut_pair_option {
    bool some;
    struct outer_ast_attr_list_mut_pair value;
};

struct slice_sizing_calls_map {
    struct slice_sizing_calls_map_entry *at;
    uint32_t count, room;
};

struct slice_fragment_decl_ref_map {
    struct slice_fragment_decl_ref_map_entry *at;
    uint32_t count, room;
};

struct ast_node_option {
    bool some;
    struct ast_node value;
};

struct collection_op_option {
    bool some;
    enum collection_op value;
};

struct ast_file_partial_result {
    bool ok;
    union {
        struct ast_file value;
        struct partial error;
    };
};

struct ast_file_partial_result_migrate_edit_list_pair {
    struct ast_file_partial_result first;
    struct migrate_edit_list second;
};

struct slice_route_path_param_decl_list_pair {
    struct slice first;
    struct route_path_param_decl_list second;
};

struct ast_file_option {
    bool some;
    struct ast_file value;
};

struct ast_file_list {
    struct ast_file *at;
    uint32_t count, room;
};

struct slice_fact_map {
    struct slice_fact_map_entry *at;
    uint32_t count, room;
};

struct ast_file_ref_ast_component_ref_pair_list {
    struct ast_file_ref_ast_component_ref_pair *at;
    uint32_t count, room;
};

struct ast_file_ref_ast_component_ref_pair {
    const struct ast_file *first;
    const struct ast_component *second;
};

struct slice_field_default_pair_list {
    struct slice_field_default_pair *at;
    uint32_t count, room;
};

struct slice_field_default_pair {
    struct slice first;
    struct field_default second;
};

struct expr_slice_option_pair {
    struct expr first;
    struct slice_option second;
};

struct ast_binding_option {
    bool some;
    struct ast_binding value;
};

struct expr_mut_slice_slice_pair_pair {
    struct expr *first;
    struct slice_slice_pair second;
};

struct expr_mut_slice_slice_pair_pair_option {
    bool some;
    struct expr_mut_slice_slice_pair_pair value;
};

struct scope_kind_slice_pair {
    enum scope_kind first;
    struct slice second;
};

struct scope_kind_slice_pair_elsewhere_map {
    struct scope_kind_slice_pair_elsewhere_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_bool_pair {
    struct syntax_span first;
    bool second;
};

struct handler_switch_option {
    bool some;
    struct handler_switch value;
};

struct expr_ref_handler_switch_option_pair {
    const struct expr *first;
    struct handler_switch_option second;
};

struct bool_syntax_error_result {
    bool ok;
    union {
        bool value;
        struct syntax_error error;
    };
};

struct bool_syntax_error_result_option {
    bool some;
    struct bool_syntax_error_result value;
};

struct syntax_span_syntax_span_syntax_span_triple {
    struct syntax_span first;
    struct syntax_span second;
    struct syntax_span third;
};

struct slice_syntax_error_migrate_edit_list_bool_tuple {
    struct slice first;
    struct syntax_error second;
    struct migrate_edit_list third;
    bool fourth;
};

struct slice_syntax_span_bool_triple {
    struct slice first;
    struct syntax_span second;
    bool third;
};

struct ast_component_syntax_error_result {
    bool ok;
    union {
        struct ast_component value;
        struct syntax_error error;
    };
};

struct ast_component_syntax_error_result_option {
    bool some;
    struct ast_component_syntax_error_result value;
};

struct effect_list {
    struct effect *at;
    uint32_t count, room;
};

struct lex_error_list {
    struct lex_error *at;
    uint32_t count, room;
};

struct lexer_token_list_raw_token_list_lex_error_list_triple {
    struct lexer_token_list first;
    struct raw_token_list second;
    struct lex_error_list third;
};

struct lexer_token_list_lex_error_list_pair {
    struct lexer_token_list first;
    struct lex_error_list second;
};

struct route_param_option {
    bool some;
    struct route_param value;
};

struct slice_syntax_span_pair_ref_list {
    const struct slice_syntax_span_pair **at;
    uint32_t count, room;
};

struct slice_fact_map_list {
    struct slice_fact_map *at;
    uint32_t count, room;
};

struct fact_option {
    bool some;
    struct fact value;
};

struct match_pattern_ref_list {
    const struct match_pattern **at;
    uint32_t count, room;
};

struct ast_node_list_mut_list {
    struct ast_node_list **at;
    uint32_t count, room;
};

struct ast_node_ref_list {
    const struct ast_node **at;
    uint32_t count, room;
};

struct expr_mut_list {
    struct expr **at;
    uint32_t count, room;
};

struct stmt_list_list {
    struct stmt_list *at;
    uint32_t count, room;
};

struct stmt_list_mut_binds_pair_list {
    struct stmt_list_mut_binds_pair *at;
    uint32_t count, room;
};

struct stmt_list_mut_binds_pair {
    struct stmt_list *first;
    struct binds second;
};

struct size_resource_decl_ref_pair {
    size_t first;
    const struct resource_decl *second;
};

struct size_resource_decl_ref_pair_option {
    bool some;
    struct size_resource_decl_ref_pair value;
};

struct syntax_span_collection_write_ref_pair_list {
    struct syntax_span_collection_write_ref_pair *at;
    uint32_t count, room;
};

struct syntax_span_collection_write_ref_pair {
    struct syntax_span first;
    const struct collection_write *second;
};

struct scalar_refinement_option {
    bool some;
    struct scalar_refinement value;
};

struct syntax_span_expr_ast_node_list_triple_list {
    struct syntax_span_expr_ast_node_list_triple *at;
    uint32_t count, room;
};

struct syntax_span_expr_ast_node_list_triple {
    struct syntax_span first;
    struct expr second;
    struct ast_node_list third;
};

struct match_pattern_ast_node_list_syntax_span_triple {
    struct match_pattern first;
    struct ast_node_list second;
    struct syntax_span third;
};

struct slice_syntax_span_slice_syntax_span_pair_option_triple {
    struct slice first;
    struct syntax_span second;
    struct slice_syntax_span_pair_option third;
};

struct syntax_span_served_from_option_pair {
    struct syntax_span first;
    struct served_from_option second;
};

struct call_failure_kind_option {
    bool some;
    enum call_failure_kind value;
};

struct ast_attr_list_ast_attr_list_pair {
    struct ast_attr_list first;
    struct ast_attr_list second;
};

struct bin_op_f64_pair {
    enum bin_op first;
    double second;
};

struct bin_op_f64_pair_option {
    bool some;
    struct bin_op_f64_pair value;
};

struct cst_mark_option {
    bool some;
    struct cst_mark value;
};

struct ast_node_list_x2 {
    struct ast_node_list at[2];
};

struct outcome_variant_option {
    bool some;
    enum outcome_variant value;
};

struct ast_binding_ref_list {
    const struct ast_binding **at;
    uint32_t count, room;
};

struct authored_attribute_list {
    struct authored_attribute *at;
    uint32_t count, room;
};

struct test_steps_step_list_test_steps_step_list_pair {
    struct test_steps_step_list first;
    struct test_steps_step_list second;
};

struct instance_ref_slice_pair_list {
    struct instance_ref_slice_pair *at;
    uint32_t count, room;
};

struct instance_ref_slice_pair {
    const struct instance *first;
    struct slice second;
};

struct expr_expr_option_pair {
    struct expr first;
    struct expr_option second;
};

struct expr_expr_option_pair_option {
    bool some;
    struct expr_expr_option_pair value;
};

struct syntax_span_routes_line_list_syntax_span_list_triple {
    struct syntax_span first;
    struct routes_line_list second;
    struct syntax_span_list third;
};

struct size_syntax_span_pair {
    size_t first;
    struct syntax_span second;
};

struct size_stmt_list_pair_list {
    struct size_stmt_list_pair *at;
    uint32_t count, room;
};

struct size_stmt_list_pair {
    size_t first;
    struct stmt_list second;
};

struct requires_clause_list_stmt_list_pair {
    struct requires_clause_list first;
    struct stmt_list second;
};

struct collection_form_list {
    enum collection_form *at;
    uint32_t count, room;
};

struct subst_replacement_option {
    bool some;
    struct subst_replacement value;
};

struct match_pattern_stmt_list_syntax_span_triple {
    struct match_pattern first;
    struct stmt_list second;
    struct syntax_span third;
};

struct match_pattern_expr_syntax_span_triple {
    struct match_pattern first;
    struct expr second;
    struct syntax_span third;
};

struct expr_ref_binds_pair_list {
    struct expr_ref_binds_pair *at;
    uint32_t count, room;
};

struct expr_ref_binds_pair {
    const struct expr *first;
    struct binds second;
};

struct expr_ref_binds_pair_option {
    bool some;
    struct expr_ref_binds_pair value;
};

struct expr_mut_binds_pair_list {
    struct expr_mut_binds_pair *at;
    uint32_t count, room;
};

struct expr_mut_binds_pair {
    struct expr *first;
    struct binds second;
};

struct expr_option_expr_option_pair {
    struct expr_option first;
    struct expr_option second;
};

struct expr_option_expr_option_pair_option {
    bool some;
    struct expr_option_expr_option_pair value;
};

struct size_expr_pair_list {
    struct size_expr_pair *at;
    uint32_t count, room;
};

struct size_expr_pair {
    size_t first;
    struct expr second;
};

struct motion_part_list {
    struct motion_part *at;
    uint32_t count, room;
};

struct slice_id_carrier_pair {
    struct slice first;
    enum id_carrier second;
};

struct match_pattern_syntax_span_pair {
    struct match_pattern first;
    struct syntax_span second;
};

struct stmt_list_option {
    bool some;
    struct stmt_list value;
};

struct slice_slice_pair_route_param_kind_ast_map {
    struct slice_slice_pair_route_param_kind_ast_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_pair_slice_syntax_span_pair_map {
    struct slice_slice_pair_slice_syntax_span_pair_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_bool_map {
    struct syntax_span_bool_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_slice_syntax_span_map_map {
    struct syntax_span_slice_syntax_span_map_map_entry *at;
    uint32_t count, room;
};

struct u32_size_size_expr_ref_triple_list_map {
    struct u32_size_size_expr_ref_triple_list_map_entry *at;
    uint32_t count, room;
};

struct size_size_expr_ref_triple_list {
    struct size_size_expr_ref_triple *at;
    uint32_t count, room;
};

struct size_size_expr_ref_triple {
    size_t first;
    size_t second;
    const struct expr *third;
};

struct inline_owner_list_option {
    bool some;
    struct inline_owner_list value;
};

struct collection_decl_ref_list {
    const struct collection_decl **at;
    uint32_t count, room;
};

struct slice_slice_syntax_span_triple {
    struct slice first;
    struct slice second;
    struct syntax_span third;
};

struct slice_slice_syntax_span_triple_option {
    bool some;
    struct slice_slice_syntax_span_triple value;
};

struct bin_op_option {
    bool some;
    enum bin_op value;
};

struct refinement_target_scalar_refinement_ref_map {
    struct refinement_target_scalar_refinement_ref_map_entry *at;
    uint32_t count, room;
};

struct slice_scalar_refinement_ref_list_map {
    struct slice_scalar_refinement_ref_list_map_entry *at;
    uint32_t count, room;
};

struct scalar_refinement_ref_list {
    const struct scalar_refinement **at;
    uint32_t count, room;
};

struct syntax_span_slice_pair_option {
    bool some;
    struct syntax_span_slice_pair value;
};

struct slice_slice_pair_scalar_refinement_ref_map {
    struct slice_slice_pair_scalar_refinement_ref_map_entry *at;
    uint32_t count, room;
};

struct slice_scalar_refinement_ref_map {
    struct slice_scalar_refinement_ref_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_syntax_span_pair_syntax_span_map {
    struct syntax_span_syntax_span_pair_syntax_span_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_slice_map_syntax_span_syntax_span_pair_syntax_span_map_pair {
    struct syntax_span_slice_map first;
    struct syntax_span_syntax_span_pair_syntax_span_map second;
};

struct slice_ast_binding_ref_map {
    struct slice_ast_binding_ref_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_syntax_span_pair_syntax_span_list_set_map {
    struct syntax_span_syntax_span_pair_syntax_span_list_set_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_list_set {
    struct syntax_span_list *at;
    uint32_t count, room;
};

struct slice_expr_option_map_option {
    bool some;
    struct slice_expr_option_map value;
};

struct ast_attr_option {
    bool some;
    struct ast_attr value;
};

struct ast_attr_option_option {
    bool some;
    struct ast_attr_option value;
};

struct syntax_span_slice_bool_map_map {
    struct syntax_span_slice_bool_map_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_syntax_span_list_map {
    struct syntax_span_syntax_span_list_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_syntax_span_pair_map {
    struct slice_slice_syntax_span_pair_map_entry *at;
    uint32_t count, room;
};

struct slice_expr_ref_slice_list_pair_option_map {
    struct slice_expr_ref_slice_list_pair_option_map_entry *at;
    uint32_t count, room;
};

struct expr_ref_slice_list_pair {
    const struct expr *first;
    struct slice_list second;
};

struct expr_ref_slice_list_pair_option {
    bool some;
    struct expr_ref_slice_list_pair value;
};

struct ast_component_ref_bool_pair_list {
    struct ast_component_ref_bool_pair *at;
    uint32_t count, room;
};

struct ast_component_ref_bool_pair {
    const struct ast_component *first;
    bool second;
};

struct ast_node_ref_list_option {
    bool some;
    struct ast_node_ref_list value;
};

struct ast_attr_ref_list {
    const struct ast_attr **at;
    uint32_t count, room;
};

struct slice_ast_attr_list_ast_node_list_triple {
    struct slice first;
    struct ast_attr_list second;
    struct ast_node_list third;
};

struct slice_ast_attr_list_ast_node_list_triple_option {
    bool some;
    struct slice_ast_attr_list_ast_node_list_triple value;
};

struct syntax_span_authored_attribute_map {
    struct syntax_span_authored_attribute_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_authored_attribute_map_option {
    bool some;
    struct syntax_span_authored_attribute_map value;
};

struct slice_slice_pair_field_default_map_option {
    bool some;
    struct slice_slice_pair_field_default_map value;
};

struct syntax_span_u32_u32_pair_map {
    struct syntax_span_u32_u32_pair_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_u32_slice_triple {
    struct syntax_span first;
    uint32_t second;
    struct slice third;
};

struct u32_syntax_span_pair_size_list_map {
    struct u32_syntax_span_pair_size_list_map_entry *at;
    uint32_t count, room;
};

struct slice_ast_attr_list_map {
    struct slice_ast_attr_list_map_entry *at;
    uint32_t count, room;
};

struct slice_fn_decl_ref_expr_ref_pair_map {
    struct slice_fn_decl_ref_expr_ref_pair_map_entry *at;
    uint32_t count, room;
};

struct fn_decl_ref_expr_ref_pair {
    const struct fn_decl *first;
    const struct expr *second;
};

struct u32_expr_pair {
    uint32_t first;
    struct expr second;
};

struct u32_expr_pair_option {
    bool some;
    struct u32_expr_pair value;
};

struct ast_attr_bool_pair {
    struct ast_attr first;
    bool second;
};

struct ast_attr_bool_pair_option {
    bool some;
    struct ast_attr_bool_pair value;
};

struct syntax_span_u32_pair_set {
    struct syntax_span_u32_pair *at;
    uint32_t count, room;
};

struct ast_attr_list_list {
    struct ast_attr_list *at;
    uint32_t count, room;
};

struct expr_expr_pair {
    struct expr first;
    struct expr second;
};

struct expr_expr_pair_option {
    bool some;
    struct expr_expr_pair value;
};

struct ast_attr_list_option {
    bool some;
    struct ast_attr_list value;
};

struct expr_x3 {
    struct expr at[3];
};

struct slice_expr_slice_u32_bool_triple_list_pair_option_map {
    struct slice_expr_slice_u32_bool_triple_list_pair_option_map_entry *at;
    uint32_t count, room;
};

struct expr_slice_u32_bool_triple_list_pair {
    struct expr first;
    struct slice_u32_bool_triple_list second;
};

struct expr_slice_u32_bool_triple_list_pair_option {
    bool some;
    struct expr_slice_u32_bool_triple_list_pair value;
};

struct slice_chrome_decl_ref_map {
    struct slice_chrome_decl_ref_map_entry *at;
    uint32_t count, room;
};

struct slice_ast_attr_list_pair {
    struct slice first;
    struct ast_attr_list second;
};

struct slice_ast_attr_list_pair_option {
    bool some;
    struct slice_ast_attr_list_pair value;
};

struct slice_expr_expr_triple {
    struct slice first;
    struct expr second;
    struct expr third;
};

struct slice_expr_expr_triple_option {
    bool some;
    struct slice_expr_expr_triple value;
};

struct slice_size_ast_component_ref_pair_map {
    struct slice_size_ast_component_ref_pair_map_entry *at;
    uint32_t count, room;
};

struct size_ast_component_ref_pair {
    size_t first;
    const struct ast_component *second;
};

struct slice_expr_list_pair {
    struct slice first;
    struct expr_list second;
};

struct slice_expr_list_pair_option {
    bool some;
    struct slice_expr_list_pair value;
};

struct expr_ref_slice_list_pair_list {
    struct expr_ref_slice_list_pair *at;
    uint32_t count, room;
};

struct ast_attr_ref_list_list {
    struct ast_attr_ref_list *at;
    uint32_t count, room;
};

struct ast_attr_list_syntax_span_pair {
    struct ast_attr_list first;
    struct syntax_span second;
};

struct ast_attr_list_syntax_span_pair_option {
    bool some;
    struct ast_attr_list_syntax_span_pair value;
};

struct u16_syntax_span_pair {
    uint16_t first;
    struct syntax_span second;
};

struct u16_syntax_span_pair_option {
    bool some;
    struct u16_syntax_span_pair value;
};

struct slice_expr_list_syntax_span_triple_option {
    bool some;
    struct slice_expr_list_syntax_span_triple value;
};

struct ast_node_ref_bool_pair_list {
    struct ast_node_ref_bool_pair *at;
    uint32_t count, room;
};

struct ast_node_ref_bool_pair {
    const struct ast_node *first;
    bool second;
};

struct ast_attr_x3 {
    struct ast_attr at[3];
};

struct expr_ref_x2 {
    const struct expr *at[2];
};

struct expr_ref_x2_option {
    bool some;
    struct expr_ref_x2 value;
};

struct f64_syntax_span_pair {
    double first;
    struct syntax_span second;
};

struct f64_syntax_span_pair_option {
    bool some;
    struct f64_syntax_span_pair value;
};

struct ast_node_list_ast_node_list_pair {
    struct ast_node_list first;
    struct ast_node_list second;
};

struct ast_node_list_ast_node_list_pair_option {
    bool some;
    struct ast_node_list_ast_node_list_pair value;
};

struct ast_node_x2 {
    struct ast_node at[2];
};

struct expr_ast_attr_list_syntax_span_triple {
    struct expr first;
    struct ast_attr_list second;
    struct syntax_span third;
};

struct size_ast_attr_pair {
    size_t first;
    struct ast_attr second;
};

struct size_ast_attr_pair_option {
    bool some;
    struct size_ast_attr_pair value;
};

struct size_ast_attr_pair_option_x2 {
    struct size_ast_attr_pair_option at[2];
};

struct ast_attr_list_ast_attr_list_option_pair {
    struct ast_attr_list first;
    struct ast_attr_list_option second;
};

struct fn_decl_ref_expr_ref_pair_option {
    bool some;
    struct fn_decl_ref_expr_ref_pair value;
};

struct slice_expr_ref_pair_list {
    struct slice_expr_ref_pair *at;
    uint32_t count, room;
};

struct slice_expr_ref_pair {
    struct slice first;
    const struct expr *second;
};

struct ast_attr_list_ast_node_list_pair {
    struct ast_attr_list first;
    struct ast_node_list second;
};

struct ast_attr_list_ast_node_list_pair_option {
    bool some;
    struct ast_attr_list_ast_node_list_pair value;
};

struct ast_attr_list_option_slice_list_pair {
    struct ast_attr_list_option first;
    struct slice_list second;
};

struct syntax_span_slice_list_pair_list {
    struct syntax_span_slice_list_pair *at;
    uint32_t count, room;
};

struct syntax_span_slice_list_pair {
    struct syntax_span first;
    struct slice_list second;
};

struct ast_attr_syntax_span_slice_list_pair_list_pair {
    struct ast_attr first;
    struct syntax_span_slice_list_pair_list second;
};

struct ast_attr_syntax_span_slice_list_pair_list_pair_option {
    bool some;
    struct ast_attr_syntax_span_slice_list_pair_list_pair value;
};

struct ast_attr_list_ast_attr_list_pair_option {
    bool some;
    struct ast_attr_list_ast_attr_list_pair value;
};

struct expr_bool_pair {
    struct expr first;
    bool second;
};

struct expr_bool_pair_option {
    bool some;
    struct expr_bool_pair value;
};

struct expr_list_bool_pair {
    struct expr_list first;
    bool second;
};

struct expr_x2 {
    struct expr at[2];
};

struct slice_syntax_span_pair_list_option {
    bool some;
    struct slice_syntax_span_pair_list value;
};

struct expr_list_option {
    bool some;
    struct expr_list value;
};

struct expr_size_pair {
    struct expr first;
    size_t second;
};

struct expr_size_pair_option {
    bool some;
    struct expr_size_pair value;
};

struct expr_option_expr_pair_list {
    struct expr_option_expr_pair *at;
    uint32_t count, room;
};

struct expr_option_expr_pair {
    struct expr_option first;
    struct expr second;
};

struct expr_ref_option {
    bool some;
    const struct expr *value;
};

struct ast_node_ast_attr_list_pair {
    struct ast_node first;
    struct ast_attr_list second;
};

struct syntax_span_slice_pair_set {
    struct syntax_span_slice_pair *at;
    uint32_t count, room;
};

struct syntax_span_bool_option_map {
    struct syntax_span_bool_option_map_entry *at;
    uint32_t count, room;
};

struct style_decl_ref_list {
    const struct style_decl **at;
    uint32_t count, room;
};

struct syntax_span_option_option {
    bool some;
    struct syntax_span_option value;
};

struct syntax_span_slice_bool_triple {
    struct syntax_span first;
    struct slice second;
    bool third;
};

struct syntax_span_slice_bool_triple_option {
    bool some;
    struct syntax_span_slice_bool_triple value;
};

struct slice_ast_node_ref_pair_list {
    struct slice_ast_node_ref_pair *at;
    uint32_t count, room;
};

struct slice_ast_node_ref_pair {
    struct slice first;
    const struct ast_node *second;
};

struct u32_u32_u32_triple_ast_attr_ref_slice_option_pair_map {
    struct u32_u32_u32_triple_ast_attr_ref_slice_option_pair_map_entry *at;
    uint32_t count, room;
};

struct ast_attr_ref_slice_option_pair {
    const struct ast_attr *first;
    struct slice_option second;
};

struct ast_component_ref_style_decl_list_pair {
    const struct ast_component *first;
    struct style_decl_list second;
};

struct ast_attr_list_ast_node_list_pair_slice_result {
    bool ok;
    union {
        struct ast_attr_list_ast_node_list_pair value;
        struct slice error;
    };
};

struct syntax_span_expr_pair_list {
    struct syntax_span_expr_pair *at;
    uint32_t count, room;
};

struct syntax_span_expr_pair {
    struct syntax_span first;
    struct expr second;
};

struct expr_ref_ast_node_list_pair {
    const struct expr *first;
    struct ast_node_list second;
};

struct expr_ref_ast_node_list_pair_option {
    bool some;
    struct expr_ref_ast_node_list_pair value;
};

struct expr_ref_ast_node_list_pair_list {
    struct expr_ref_ast_node_list_pair *at;
    uint32_t count, room;
};

struct syntax_span_slice_bool_triple_list {
    struct syntax_span_slice_bool_triple *at;
    uint32_t count, room;
};

struct expr_ref_stmt_list_stmt_list_triple_list {
    struct expr_ref_stmt_list_stmt_list_triple *at;
    uint32_t count, room;
};

struct expr_ref_stmt_list_stmt_list_triple {
    const struct expr *first;
    struct stmt_list second;
    struct stmt_list third;
};

struct expr_ref_set {
    const struct expr **at;
    uint32_t count, room;
};

struct syntax_span_slice_slice_triple_set {
    struct syntax_span_slice_slice_triple *at;
    uint32_t count, room;
};

struct syntax_span_slice_slice_triple {
    struct syntax_span first;
    struct slice second;
    struct slice third;
};

struct ast_attr_ref_list_option {
    bool some;
    struct ast_attr_ref_list value;
};

struct slice_syntax_span_bool_pair_option_map {
    struct slice_syntax_span_bool_pair_option_map_entry *at;
    uint32_t count, room;
};

struct syntax_span_bool_pair_option {
    bool some;
    struct syntax_span_bool_pair value;
};

struct slice_ast_attr_list_syntax_span_triple {
    struct slice first;
    struct ast_attr_list second;
    struct syntax_span third;
};

struct slice_u8_pair_syntax_span_slice_bool_triple_option_map {
    struct slice_u8_pair_syntax_span_slice_bool_triple_option_map_entry *at;
    uint32_t count, room;
};

struct u8_syntax_span_slice_triple_list {
    struct u8_syntax_span_slice_triple *at;
    uint32_t count, room;
};

struct u8_syntax_span_slice_triple {
    uint8_t first;
    struct syntax_span second;
    struct slice third;
};

struct slice_ast_attr_list_pair_list {
    struct slice_ast_attr_list_pair *at;
    uint32_t count, room;
};

struct bool_syntax_span_pair {
    bool first;
    struct syntax_span second;
};

struct bool_syntax_span_pair_option {
    bool some;
    struct bool_syntax_span_pair value;
};

struct slice_syntax_span_option_pair {
    struct slice first;
    struct syntax_span_option second;
};

struct slice_syntax_span_option_pair_x2 {
    struct slice_syntax_span_option_pair at[2];
};

struct slice_ast_action_ref_map {
    struct slice_ast_action_ref_map_entry *at;
    uint32_t count, room;
};

struct instance_list_option {
    bool some;
    struct instance_list value;
};

struct slice_syntax_span_set_pair {
    struct slice first;
    struct syntax_span_set second;
};

struct slice_syntax_span_set_pair_option {
    bool some;
    struct slice_syntax_span_set_pair value;
};

struct slice_slice_expr_ref_triple {
    struct slice first;
    struct slice second;
    const struct expr *third;
};

struct slice_slice_expr_ref_triple_option {
    bool some;
    struct slice_slice_expr_ref_triple value;
};

struct expr_ref_expr_ref_pair {
    const struct expr *first;
    const struct expr *second;
};

struct expr_ref_expr_ref_pair_option {
    bool some;
    struct expr_ref_expr_ref_pair value;
};

struct slice_expr_list_pair_list {
    struct slice_expr_list_pair *at;
    uint32_t count, room;
};

struct ast_attr_ref_ast_attr_list_pair {
    const struct ast_attr *first;
    struct ast_attr_list second;
};

struct syntax_span_bool_option_u32_triple {
    struct syntax_span first;
    struct bool_option second;
    uint32_t third;
};

struct slice_ast_file_pair {
    struct slice first;
    struct ast_file second;
};

struct ast_file_size_size_map_pair {
    struct ast_file first;
    struct size_size_map second;
};

struct syntax_span_ast_attr_list_pair {
    struct syntax_span first;
    struct ast_attr_list second;
};

struct syntax_span_ast_attr_list_pair_option {
    bool some;
    struct syntax_span_ast_attr_list_pair value;
};

struct syntax_scope_scope_list {
    struct syntax_scope_scope *at;
    uint32_t count, room;
};

struct slice_expr_list_syntax_span_triple_list {
    struct slice_expr_list_syntax_span_triple *at;
    uint32_t count, room;
};

struct slice_list_syntax_span_slice_triple_list {
    struct slice_list_syntax_span_slice_triple *at;
    uint32_t count, room;
};

struct slice_list_syntax_span_slice_triple {
    struct slice_list first;
    struct syntax_span second;
    struct slice third;
};

struct u32_hidden_pair_list {
    struct u32_hidden_pair *at;
    uint32_t count, room;
};

struct u32_hidden_pair {
    uint32_t first;
    struct hidden second;
};

struct ast_file_ref_ast_file_ref_pair {
    const struct ast_file *first;
    const struct ast_file *second;
};

struct slice_slice_syntax_span_pair_option_map {
    struct slice_slice_syntax_span_pair_option_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_syntax_span_pair_option_pair {
    struct slice first;
    struct slice_syntax_span_pair_option second;
};

struct expr_ref_ast_attr_list_pair_list {
    struct expr_ref_ast_attr_list_pair *at;
    uint32_t count, room;
};

struct expr_ref_ast_attr_list_pair {
    const struct expr *first;
    struct ast_attr_list second;
};

struct size_ast_attr_pair_list {
    struct size_ast_attr_pair *at;
    uint32_t count, room;
};

struct slice_module_decl_map {
    struct slice_module_decl_map_entry *at;
    uint32_t count, room;
};

struct slice_ast_shape_decl_map {
    struct slice_ast_shape_decl_map_entry *at;
    uint32_t count, room;
};

struct expr_ref_syntax_span_bool_triple_list {
    struct expr_ref_syntax_span_bool_triple *at;
    uint32_t count, room;
};

struct expr_ref_syntax_span_bool_triple {
    const struct expr *first;
    struct syntax_span second;
    bool third;
};

struct slice_expr_expr_triple_list {
    struct slice_expr_expr_triple *at;
    uint32_t count, room;
};

struct scope_kind_slice_pair_list_list {
    struct scope_kind_slice_pair_list *at;
    uint32_t count, room;
};

struct scope_kind_slice_pair_list {
    struct scope_kind_slice_pair *at;
    uint32_t count, room;
};

struct scope_kind_slice_pair_slice_map_list {
    struct scope_kind_slice_pair_slice_map *at;
    uint32_t count, room;
};

struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair {
    struct scope_kind_slice_pair_slice_map_list first;
    struct syntax_scope_scope_list second;
};

struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair_option {
    bool some;
    struct scope_kind_slice_pair_slice_map_list_syntax_scope_scope_list_pair value;
};

struct slice_ast_file_shared_map {
    struct slice_ast_file_shared_map_entry *at;
    uint32_t count, room;
};

struct size_expr_ref_pair {
    size_t first;
    const struct expr *second;
};

struct size_expr_ref_pair_option {
    bool some;
    struct size_expr_ref_pair value;
};

struct slice_slice_option_syntax_span_triple_list {
    struct slice_slice_option_syntax_span_triple *at;
    uint32_t count, room;
};

struct slice_slice_option_syntax_span_triple {
    struct slice first;
    struct slice_option second;
    struct syntax_span third;
};

struct slice_scope_kind_slice_pair_list_map {
    struct slice_scope_kind_slice_pair_list_map_entry *at;
    uint32_t count, room;
};

struct slice_mut_syntax_span_pair_list {
    struct slice_mut_syntax_span_pair *at;
    uint32_t count, room;
};

struct slice_mut_syntax_span_pair {
    struct slice *first;
    struct syntax_span second;
};

struct syntax_span_slice_option_map {
    struct syntax_span_slice_option_map_entry *at;
    uint32_t count, room;
};

struct ast_file_file_ref_summary_shared_pair {
    struct ast_file first;
    struct file_ref_summary *second;
};

struct slice_syntax_span_syntax_span_pair_pair {
    struct slice first;
    struct syntax_span_syntax_span_pair second;
};

struct slice_syntax_span_syntax_span_pair_pair_option {
    bool some;
    struct slice_syntax_span_syntax_span_pair_pair value;
};

struct slice_syntax_span_map_option {
    bool some;
    struct slice_syntax_span_map value;
};

struct size_size_slice_syntax_span_tuple {
    size_t first;
    size_t second;
    struct slice third;
    struct syntax_span fourth;
};

struct file_ref_summary_list {
    struct file_ref_summary *at;
    uint32_t count, room;
};

struct ast_file_syntax_scope_scope_list_pair {
    struct ast_file first;
    struct syntax_scope_scope_list second;
};

struct slice_syntax_span_pair_set {
    struct slice_syntax_span_pair *at;
    uint32_t count, room;
};

struct slice_loaded_data_file_map {
    struct slice_loaded_data_file_map_entry *at;
    uint32_t count, room;
};

struct slice_syntax_span_map_bool_pair {
    struct slice_syntax_span_map first;
    bool second;
};

struct syntax_scope_scope_option_list {
    struct syntax_scope_scope_option *at;
    uint32_t count, room;
};

struct syntax_scope_scope_option {
    bool some;
    struct syntax_scope_scope value;
};

struct slice_scope_kind_slice_pair_list_map_option_list {
    struct slice_scope_kind_slice_pair_list_map_option *at;
    uint32_t count, room;
};

struct slice_scope_kind_slice_pair_list_map_option {
    bool some;
    struct slice_scope_kind_slice_pair_list_map value;
};

struct ast_file_file_ref_summary_shared_pair_partial_result {
    bool ok;
    union {
        struct ast_file_file_ref_summary_shared_pair value;
        struct partial error;
    };
};

struct ast_file_file_ref_summary_shared_pair_partial_result_option {
    bool some;
    struct ast_file_file_ref_summary_shared_pair_partial_result value;
};

struct ast_component_list_ast_component_option_pair_list {
    struct ast_component_list_ast_component_option_pair *at;
    uint32_t count, room;
};

struct ast_component_list_ast_component_option_pair_list_option {
    bool some;
    struct ast_component_list_ast_component_option_pair_list value;
};

struct ast_component_list_ast_component_option_pair {
    struct ast_component_list first;
    struct ast_component_option second;
};

struct scope_missing_elsewhere_pair_list {
    struct scope_missing_elsewhere_pair *at;
    uint32_t count, room;
};

struct scope_missing_elsewhere_pair {
    struct scope_missing first;
    struct elsewhere second;
};

struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple_list {
    struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple *at;
    uint32_t count, room;
};

struct ast_attr_list_mut_bool_bool_slice_u32_bool_triple_list_tuple {
    struct ast_attr_list *first;
    bool second;
    bool third;
    struct slice_u32_bool_triple_list fourth;
};

struct syntax_span_syntax_span_map_entry {
    struct syntax_span key;
    struct syntax_span value;
};

struct syntax_span_syntax_span_slice_pair_map_entry {
    struct syntax_span key;
    struct syntax_span_slice_pair value;
};

struct u32_syntax_span_syntax_span_pair_list_map_entry {
    uint32_t key;
    struct syntax_span_syntax_span_pair_list value;
};

struct syntax_span_collection_write_map_entry {
    struct syntax_span key;
    struct collection_write value;
};

struct slice_slice_pair_expr_map_entry {
    struct slice_slice_pair key;
    struct expr value;
};

struct slice_syntax_span_map_entry {
    struct slice key;
    struct syntax_span value;
};

struct slice_slice_pair_field_default_map_entry {
    struct slice_slice_pair key;
    struct field_default value;
};

struct slice_enum_vocab_map_entry {
    struct slice key;
    struct enum_vocab value;
};

struct slice_slice_pair_fragment_decl_map_entry {
    struct slice_slice_pair key;
    struct fragment_decl value;
};

struct slice_named_slot_list_map_entry {
    struct slice key;
    struct named_slot_list value;
};

struct slice_chrome_decl_map_entry {
    struct slice key;
    struct chrome_decl value;
};

struct slice_type_expr_map_entry {
    struct slice key;
    struct type_expr value;
};

struct slice_syntax_span_syntax_span_list_pair_map_entry {
    struct slice key;
    struct syntax_span_syntax_span_list_pair value;
};

struct slice_expr_map_entry {
    struct slice key;
    struct expr value;
};

struct syntax_span_type_expr_ref_map_entry {
    struct syntax_span key;
    const struct type_expr *value;
};

struct slice_ast_binding_ref_expr_pair_list_shared_map_entry {
    struct slice key;
    struct ast_binding_ref_expr_pair_list *value;
};

struct slice_ast_node_list_map_entry {
    struct slice key;
    struct ast_node_list value;
};

struct slice_expr_inline_owner_pair_map_entry {
    struct slice key;
    struct expr_inline_owner_pair value;
};

struct slice_inline_owner_u32_pair_map_entry {
    struct slice key;
    struct inline_owner_u32_pair value;
};

struct slice_inline_owner_slice_pair_map_entry {
    struct slice key;
    struct inline_owner_slice_pair value;
};

struct syntax_span_size_map_entry {
    struct syntax_span key;
    size_t value;
};

struct syntax_span_slice_pair_size_size_set_pair_map_entry {
    struct syntax_span_slice_pair key;
    struct size_size_set_pair value;
};

struct slice_instance_list_map_entry {
    struct slice key;
    struct instance_list value;
};

struct u32_u16_pair_syntax_span_map_entry {
    struct u32_u16_pair key;
    struct syntax_span value;
};

struct u32_u32_pair_syntax_span_map_entry {
    struct u32_u32_pair key;
    struct syntax_span value;
};

struct u32_size_pair_syntax_span_syntax_span_list_pair_map_entry {
    struct u32_size_pair key;
    struct syntax_span_syntax_span_list_pair value;
};

struct slice_syntax_span_set_map_entry {
    struct slice key;
    struct syntax_span_set value;
};

struct u32_size_pair_syntax_span_map_entry {
    struct u32_size_pair key;
    struct syntax_span value;
};

struct slice_ast_component_ref_map_entry {
    struct slice key;
    const struct ast_component *value;
};

struct slice_syntax_ast_param_ref_list_map_entry {
    struct slice key;
    struct syntax_ast_param_ref_list value;
};

struct slice_slice_expr_list_syntax_span_triple_map_entry {
    struct slice key;
    struct slice_expr_list_syntax_span_triple value;
};

struct slice_slice_slice_type_expr_triple_map_entry {
    struct slice key;
    struct slice_slice_type_expr_triple value;
};

struct slice_expr_option_map_entry {
    struct slice key;
    struct expr_option value;
};

struct slice_style_decl_map_entry {
    struct slice key;
    struct style_decl value;
};

struct slice_sizing_calls_map_entry {
    struct slice key;
    struct sizing_calls value;
};

struct slice_choices_map_entry {
    struct slice key;
    struct choices value;
};

struct size_expr_map_entry {
    size_t key;
    struct expr value;
};

struct slice_fragment_decl_ref_map_entry {
    struct slice key;
    const struct fragment_decl *value;
};

struct slice_fact_map_entry {
    struct slice key;
    struct fact value;
};

struct slice_dials_uses_map_entry {
    struct slice key;
    struct dials_uses value;
};

struct scope_kind_slice_pair_slice_map_entry {
    struct scope_kind_slice_pair key;
    struct slice value;
};

struct scope_kind_slice_pair_elsewhere_map_entry {
    struct scope_kind_slice_pair key;
    struct elsewhere value;
};

struct slice_slice_field_default_pair_list_map_entry {
    struct slice key;
    struct slice_field_default_pair_list value;
};

struct syntax_span_slice_map_entry {
    struct syntax_span key;
    struct slice value;
};

struct slice_syntax_span_bool_pair_map_entry {
    struct slice key;
    struct syntax_span_bool_pair value;
};

struct slice_expr_ref_map_entry {
    struct slice key;
    const struct expr *value;
};

struct slice_slice_pair_ast_action_map_entry {
    struct slice_slice_pair key;
    struct ast_action value;
};

struct slice_syntax_span_routes_line_list_syntax_span_list_triple_map_entry {
    struct slice key;
    struct syntax_span_routes_line_list_syntax_span_list_triple value;
};

struct slice_slice_pair_route_param_kind_ast_map_entry {
    struct slice_slice_pair key;
    struct route_param_kind_ast value;
};

struct slice_slice_pair_slice_syntax_span_pair_map_entry {
    struct slice_slice_pair key;
    struct slice_syntax_span_pair value;
};

struct syntax_span_bool_map_entry {
    struct syntax_span key;
    bool value;
};

struct syntax_span_slice_syntax_span_map_map_entry {
    struct syntax_span key;
    struct slice_syntax_span_map value;
};

struct u32_size_size_expr_ref_triple_list_map_entry {
    uint32_t key;
    struct size_size_expr_ref_triple_list value;
};

struct refinement_target_scalar_refinement_ref_map_entry {
    struct refinement_target key;
    const struct scalar_refinement *value;
};

struct slice_scalar_refinement_ref_list_map_entry {
    struct slice key;
    struct scalar_refinement_ref_list value;
};

struct slice_slice_pair_scalar_refinement_ref_map_entry {
    struct slice_slice_pair key;
    const struct scalar_refinement *value;
};

struct slice_scalar_refinement_ref_map_entry {
    struct slice key;
    const struct scalar_refinement *value;
};

struct syntax_span_syntax_span_pair_syntax_span_map_entry {
    struct syntax_span_syntax_span_pair key;
    struct syntax_span value;
};

struct slice_ast_binding_ref_map_entry {
    struct slice key;
    const struct ast_binding *value;
};

struct syntax_span_syntax_span_pair_syntax_span_list_set_map_entry {
    struct syntax_span_syntax_span_pair key;
    struct syntax_span_list_set value;
};

struct syntax_span_slice_bool_map_map_entry {
    struct syntax_span key;
    struct slice_bool_map value;
};

struct syntax_span_syntax_span_list_map_entry {
    struct syntax_span key;
    struct syntax_span_list value;
};

struct slice_slice_syntax_span_pair_map_entry {
    struct slice key;
    struct slice_syntax_span_pair value;
};

struct slice_expr_ref_slice_list_pair_option_map_entry {
    struct slice key;
    struct expr_ref_slice_list_pair_option value;
};

struct syntax_span_authored_attribute_map_entry {
    struct syntax_span key;
    struct authored_attribute value;
};

struct syntax_span_u32_u32_pair_map_entry {
    struct syntax_span key;
    struct u32_u32_pair value;
};

struct u32_syntax_span_pair_size_list_map_entry {
    struct u32_syntax_span_pair key;
    struct size_list value;
};

struct slice_ast_attr_list_map_entry {
    struct slice key;
    struct ast_attr_list value;
};

struct slice_fn_decl_ref_expr_ref_pair_map_entry {
    struct slice key;
    struct fn_decl_ref_expr_ref_pair value;
};

struct slice_expr_slice_u32_bool_triple_list_pair_option_map_entry {
    struct slice key;
    struct expr_slice_u32_bool_triple_list_pair_option value;
};

struct slice_chrome_decl_ref_map_entry {
    struct slice key;
    const struct chrome_decl *value;
};

struct slice_size_ast_component_ref_pair_map_entry {
    struct slice key;
    struct size_ast_component_ref_pair value;
};

struct syntax_span_bool_option_map_entry {
    struct syntax_span key;
    struct bool_option value;
};

struct u32_u32_u32_triple_ast_attr_ref_slice_option_pair_map_entry {
    struct u32_u32_u32_triple key;
    struct ast_attr_ref_slice_option_pair value;
};

struct slice_syntax_span_bool_pair_option_map_entry {
    struct slice key;
    struct syntax_span_bool_pair_option value;
};

struct slice_u8_pair_syntax_span_slice_bool_triple_option_map_entry {
    struct slice_u8_pair key;
    struct syntax_span_slice_bool_triple_option value;
};

struct slice_ast_action_ref_map_entry {
    struct slice key;
    const struct ast_action *value;
};

struct slice_slice_syntax_span_pair_option_map_entry {
    struct slice key;
    struct slice_syntax_span_pair_option value;
};

struct slice_module_decl_map_entry {
    struct slice key;
    struct module_decl value;
};

struct slice_ast_shape_decl_map_entry {
    struct slice key;
    struct ast_shape_decl value;
};

struct slice_ast_file_shared_map_entry {
    struct slice key;
    struct ast_file *value;
};

struct slice_scope_kind_slice_pair_list_map_entry {
    struct slice key;
    struct scope_kind_slice_pair_list value;
};

struct syntax_span_slice_option_map_entry {
    struct syntax_span key;
    struct slice_option value;
};

struct slice_loaded_data_file_map_entry {
    struct slice key;
    struct loaded_data_file value;
};

#include "support.h"
#include "debug.h"

// ---- contract/syntax/src/anatomy.rs ------------------------------------------------------------

// Whether the component says anything of parts.
bool anatomy_is_empty(const struct anatomy *self);
// The attribute a node is named as a part by.
#define PART TEXT("part")
// How a part is declared, as a diagnostic quotes it: the section's name.
#define ANATOMY_SECTION TEXT("parts")
// How part `name` is declared with `groups`, as a diagnostic quotes it: `go: control`.
struct slice anatomy_declared(struct slice name, struct slice_list groups);
// How a node is named as part `name`, as a diagnostic quotes it: `part="surface"`.
struct slice anatomy_written(struct slice name);
// Lift every `part=` out of `view` into marks: a node of the view's own, or of a used component's
// slot fill (`own: false`, refused later).
struct mark_list anatomy_take_marks(struct ast_node_list *view);
void anatomy_walk(struct ast_node_list *nodes, bool own, struct mark_list *marks);
// ---- contract/syntax/src/ast.rs ----------------------------------------------------------------

// The complete scalar count expression. Dots keep it distinct from authored function names.
#define ARRAY_FROM_LENGTH TEXT("Array.from(...).length")
// Internal call encoding one row key as a segment of a private target path.
#define LOCAL_ID_KEY TEXT("local id key")
// Implicit component argument carrying the path to a private focus target.
#define LOCAL_ID_PATH TEXT("@mount")
// The complete authored extent, including operators and parentheses.
struct syntax_span_syntax_span_pair_option name_spans_expression(const struct name_spans *self, const struct expr *expr);
// Include another source unit. Reuse of a source ID is refused before changing any records. Give
// each file a distinct ID with `parse_source`.
bool name_spans_extend(struct name_spans *self, struct name_spans other, uint32_t *error);
// The exact identifier range, or the construct when it already names a token.
struct syntax_span name_spans_name(const struct name_spans *self, struct syntax_span span);
// The attribute at this location in the parsed file.
const struct ast_attr *authored_attribute_attribute(const struct authored_attribute *self);
// The first and last tokens of this attribute's ternary condition.
struct syntax_span_syntax_span_pair_option authored_attribute_condition_range(const struct authored_attribute *self);
// Visit the element attributes at their locations in this parsed file.
struct authored_attribute_list ast_file_authored_attributes(const struct ast_file *self);
// Rewrite every span's `source_id` across this parsed file (used to instantiate a normalized
// content-addressed cached AST at a new `source_id`, `LLP 1243.003` D2).
void ast_file_remap_source_id(struct ast_file *self, uint32_t source_id);
// Describe an unknown component and the merged declarations in source order. Only refusal paths
// call this; valid uses allocate no diagnostic list.
struct slice ast_file_unknown_component_message(const struct ast_file *self, struct slice name);
// The name this file reads it by.
struct slice use_name_local(const struct use_name *self);
void id_carrier_put(struct builder *b, enum id_carrier self);
static inline struct slice id_carrier_text(enum id_carrier self) {
    struct builder b = {};
    id_carrier_put(&b, self);
    return built(&b);
}
// Whether this type carries a finite string vocabulary.
bool type_expr_contains_enum(const struct type_expr *self);
// Where it was written.
struct syntax_span type_expr_span(const struct type_expr *self);
// Expressions in both sections resolve in the declaring component.
struct ast_binding_ref_list ast_component_provider_bindings(const struct ast_component *self);
// State initializers, derives and bindings supplied to descendants.
struct ast_binding_ref_list ast_component_bindings(const struct ast_component *self);
// A component identity keeps the declaration spelling even if the loader renamed the component to
// distinguish two files.
struct slice ast_component_declared_name(const struct ast_component *self);
// Describe every required prop absent from a use, in declaration order. Called only after a
// missing argument is found; valid uses allocate nothing.
struct slice ast_component_missing_props_message(const struct ast_component *self, struct ast_attr_list args);
// Whether the state `name` says `persist`.
bool ast_component_persists(const struct ast_component *self, struct slice name);
// Actions reachable from a send, whichever way it settles.
struct slice_syntax_span_pair_ref_list mutation_decl_continuations(const struct mutation_decl *self);
// Every slot the body assigns or sends, through every branch of its `if`s and `match`es, in
// statement order with repeats. An action's effects are inferred, never declared (LLP
// 1035.005.000 D1).
//
// A call's are its callee's, through every call it makes in turn (LLP 1089 D5): the union is the
// plan's write allowlist, which the VM holds every store and send to.
struct effect_list ast_action_effects(const struct ast_action *self);
struct stmt stmt_rename_resource(const struct stmt *self, struct slice (*rename)(void *context, struct slice), void *context);
// The local expression evaluated after the source arguments.
const struct expr *stmt_send_key(const struct stmt *self);
// The statement's span.
struct syntax_span stmt_span(const struct stmt *self);
// A singleton keyed region has no author-visible row variable. Expansion can append a fresh
// suffix to the binder when it renames a child's view.
#define AST_NODE_USE_BINDER TEXT("@componentKey")
// Whether this region gives one component call an explicit identity.
bool ast_node_is_keyed_use(const struct ast_node *self);
// Where.
struct syntax_span ast_node_span(const struct ast_node *self);
// ---- contract/syntax/src/ast/collections.rs ----------------------------------------------------

// The call the parser writes for the repeat key of a window over a two-field key, its arguments
// the two fields: a name no app can declare, lowered by `exact_plan::collection::composite_key`.
#define COMPOSITE_KEY TEXT("composite key")
// Every row, in declaration order.
extern const struct collection_form_list COLLECTION_FORM_ALL;
// The word that admits the form where the parser reads it.
struct slice collection_form_word(enum collection_form self);
// The remaining words the parser reads after the first.
struct slice_list collection_form_tail(enum collection_form self);
// A declaration that uses this form and no other.
struct slice collection_form_example(enum collection_form self);
// Join a literal or resolved API base to a relative endpoint.
struct slice source_word_api_url(struct slice base, struct slice_option path);
void source_word_visit_spans(struct source_word *self, void (*arg1)(void *context, struct syntax_span *), void *context);
// A message names the source of the connection, independent of its URL.
struct slice_option source_decl_socket_target(const struct source_decl *self);
// Whether a WebSocket supplies the answers (LLP 1016.000).
bool source_decl_is_socket(const struct source_decl *self);
// Check API defaults before merging so an override cannot hide a bad declaration.
bool source_line_refusal_field(const struct source_line *self, bool api, struct slice_option *out, struct slice *error);
// RFC 6901: empty, or `/` and reference tokens in which `~` is `~0` or `~1`.
bool collections_pointer_ok(struct slice p);
// The largest delay a browser timer takes, about 24.8 days.
enum : uint64_t { MAX_TIMEOUT_MS = 2147483647 };
// The limit a `timeout` line sets, in milliseconds; none for `timeout none`.
bool source_line_timeout_ms(const struct source_line *self, bool api, struct u32_option *out, struct slice *error);
// The word the source's admission reads.
struct slice source_form_word(enum source_form self);
// A declaration that uses this form.
struct slice source_form_example(enum source_form self);
// Collection writes by the span of their statement.
struct syntax_span_collection_write_ref_pair_list name_spans_collection_writes(const struct name_spans *self);
// The list operands of collection repeats with a key supplied by the declaration.
struct syntax_span_list name_spans_collection_reads(const struct name_spans *self);
// The collections declared by the file, in source order.
struct collection_decl_list ast_file_collections(const struct ast_file *self);
// ---- contract/syntax/src/ast/controls.rs -------------------------------------------------------

// Whether `positional` is the word `document` in `scroll document`: the view's scroll container
// is the page's (LLP 1048.003 D4). It is a word, never a name in scope, so checking and lowering
// read it by spelling.
bool controls_is_scroll_document(struct slice tag, const struct expr *positional);
// Whether `positional` is the word `switch` in `input type="checkbox" switch`: HTML's boolean
// attribute, a checkbox drawn as a switch (LLP 1069.001 D1). A word like `scroll document`, never
// a name in scope.
bool controls_is_input_switch(struct slice tag, const struct expr *positional);
// Whether `positional` is the word `multiple` in `input type="file" multiple`: HTML's boolean
// attribute (LLP 1069.002 D1), a word like `switch`, never a name in scope. `multiple=true` says
// the same.
bool controls_is_input_multiple(struct slice tag, const struct expr *positional);
// Positional keywords keep their spelling even when a value has the same name.
bool controls_is_positional_keyword(struct slice tag, const struct expr *value);
// Whether the element is HTML's `select multiple`, whose `change` carries the values of every
// chosen option as a `string[]`. The parser writes the bare word as `multiple=true`.
bool controls_select_multiple(struct slice tag, struct ast_attr_list attrs);
// The form control an `input` is, by its literal `type` (LLP 1069.001 D1): `Some("checkbox")` for
// a checkbox (a switch is one too), whose `change` and `input` carry a bool; `Some("radio")` for
// a radio, whose carry its `value`; `Some("file")` for a file input (LLP 1069.002 D1), whose
// `change` carries a `Picked[]`; `Some("select")` for a `select`, whose `change` and `input`
// carry the chosen option's value; `None` for a text field or any other element.
struct slice_option controls_input_control(struct slice tag, struct ast_attr_list attrs);
// The `appearance` that gives a range plus and minus buttons for its track.
const struct ast_attr *controls_stepper(struct ast_attr_list attrs);
// An `-exact-menu` apart: its `menu(Title)`, and the words around it, which a title can also
// hold.
struct slice_option_slice_list_pair controls_menu_words(struct slice placement);
// Whether an `-exact-menu` adds its button to the menu of selected text.
bool controls_selection_menu(struct slice placement);
// A plain text field's `select` carries an `InputEvent`. A textarea with atoms or Markdown
// supplies a `MarkdownSelection` instead. Its other field events still report the source text
// (LLP 1045 D6).
struct slice_option controls_payload_control(struct slice tag, struct ast_attr_list attrs);
// Whether a `payload_control` edits text: a text field's or the Markdown editor's `input`,
// `selectionchange` and `beforeinput` carry the field's `InputEvent`.
bool controls_edits_text(struct slice_option control);
// The control an `input`'s literal `type` names; `None` for a text field's (`text`, `password`,
// `email`, …).
struct slice_option controls_control_type(struct slice t);
// A non-text HTML `input` kind Exact has not admitted. HTML classifies the `type` attribute
// ASCII-case-insensitively; return the authored spelling so a refusal can name the value that
// would change the DOM's node kind.
struct slice_option controls_unsupported_input_type(const struct expr *value);
// Whether `value`, an `input`'s `type`, is a text field's whatever it evaluates to: a text
// field's literal, or a choice between such literals (`shown ? "text" : "password"`, a password's
// show and hide). The node is a text field either way, so the choice can be made as the app runs,
// as the attribute can be set on the web; any other expression could name a control the compiler
// has to know (LLP 1069.001 D1). A `let` around the choice (a prop read twice, evaluated once) is
// the same choice.
bool controls_text_input_type(const struct expr *value);
// ---- contract/syntax/src/ast/expr.rs -----------------------------------------------------------

struct u32_option expr_expression_id(const struct expr *self);
// The parser represents a negative literal as a negation.
struct f64_option expr_numeric_literal(const struct expr *self);
// Visit the possible values of a choice, leaving its condition alone.
bool expr_all_results(const struct expr *self, bool (*check)(void *context, const struct expr *), void *context);
// A scalar whose value needs no further type information to lower.
bool expr_is_literal_of(const struct expr *self, const struct type_expr *ty);
// The existing token range used by diagnostics and source identities.
struct syntax_span expr_span(const struct expr *self);
// `$` avoids authored names. An `@` prefix would exempt the payload from argument checks.
#define EXPR_BIND_PARAM TEXT("__bind$")
// Generated option binders contain `$`, which cannot occur in an authored identifier. Inlining
// can append a suffix without losing this distinction.
#define EXPR_OPT_BINDER TEXT("__opt$")
// The value unwrapped by `?.` or a field read from that value.
bool expr_in_optional_chain(const struct expr *self);
void expr_mark_expression(struct expr *self, uint32_t id);
struct syntax_span expr_site(const struct expr *self);
// ---- contract/syntax/src/ast/spelling.rs -------------------------------------------------------

// The one candidate a misspelled `name` most plausibly meant: the same letters in another case,
// else one spelling edit away. `None` when no candidate fits or two different ones do — a refusal
// never guesses.
struct slice_option spelling_suggestion(struct slice name, struct slice_list candidates);
// One ASCII insertion, deletion, substitution, or adjacent transposition.
bool spelling_one_spelling_edit(struct u8_list a, struct u8_list b);
// Levenshtein distance in Unicode scalar values, for a refusal's nearest candidates.
size_t spelling_edit_distance(struct slice a, struct slice b);
// ---- contract/syntax/src/ast/vnext.rs ----------------------------------------------------------

// The start of the name that the compiler gives the action behind `prop: action = noop`. The name
// of the prop follows, for messages.
#define NOOP TEXT("@noop:")
// Read `noop` as a value again in the defaults of `props` that scoping found to be records:
// `action` can name a shape of another file.
void v_next_syntax_unmark_noops(struct v_next_syntax *self, struct slice owner, struct syntax_ast_param_list props);
// Whether it is the `noop` of an `action` prop's default.
bool expr_is_noop(const struct expr *self);
// Whether the file declares it, rather than a prop's default or a run-time dial.
bool ast_action_is_authored(const struct ast_action *self);
// The value checked at the declaration and supplied to an omitted argument.
struct expr field_default_expression(const struct field_default *self);
// Synthetic attribute carrying `style=[...]` composed styles until post-merge normalization.
#define STYLE_LIST_ATTR TEXT("@style-list")
// Canonical spelling (`"Ok"`, `"Pending"`, `"Failed"`, `"Idle"`).
struct slice outcome_variant_as_str(enum outcome_variant self);
// Parse from identifier spelling.
struct outcome_variant_option outcome_variant_from_name(struct slice name);
// Bound variable names introduced by this pattern in source order.
struct slice_list match_pattern_bindings(const struct match_pattern *self);
// Variant name if this is a `MatchPattern::Variant`.
struct slice_option match_pattern_variant_name(const struct match_pattern *self);
void match_pattern_put(struct builder *b, const struct match_pattern *self);
static inline struct slice match_pattern_text(const struct match_pattern *self) {
    struct builder b = {};
    match_pattern_put(&b, self);
    return built(&b);
}
// Whether all root-relative links follow local routing rules.
bool external_paths_is_empty(const struct external_paths *self);
// A header and a member can name the same slot. An optional declaration cannot cancel a required
// one.
void v_next_syntax_declare_slot(struct v_next_syntax *self, struct slice component, struct slice name, bool required);
// Merge another file's vNext metadata into this one.
void v_next_syntax_extend(struct v_next_syntax *self, struct v_next_syntax other);
// Human-readable description of this refinement site for diagnostics.
struct slice refinement_target_describe(const struct refinement_target *self);
// Whether the author wrote the prop. A prop that the compiler adds, for a `localId` or for
// `style: sizing?`, starts with `@`, which no name in a file does. A run-time dial adds one under
// a name of its own.
bool syntax_ast_param_is_authored(const struct syntax_ast_param *self);
// Read-only access to Contract vNext metadata, when present.
const struct v_next_syntax *name_spans_vnext(const struct name_spans *self);
// Mutable access to Contract vNext metadata, allocating lazily on first use.
struct v_next_syntax *name_spans_vnext_mut(struct name_spans *self);
// The declared name of a file's `data`, including reads moved into another scope.
struct slice vnext_data_name(struct slice name);
// Read-only access to Contract vNext metadata on this file.
const struct v_next_syntax *ast_file_vnext(const struct ast_file *self);
// The root viewport that answers the applied media queries.
struct size_resource_decl_ref_pair_option ast_file_media_viewport(const struct ast_file *self);
// Compile-time assertions declared in this file.
struct assert_decl_list ast_file_asserts(const struct ast_file *self);
// Build-time pure component state-transition assertions (`LLP 1223.002` D2).
struct assert_scenario_decl_list ast_file_assert_scenarios(const struct ast_file *self);
// Source-resident previews declared in this file.
struct preview_decl_list ast_file_previews(const struct ast_file *self);
// Explicit `app Root uses [...]` header, when declared.
const struct app_decl *ast_file_app_decl(const struct ast_file *self);
// The slots `component` declares by name, in order.
struct named_slot_list ast_file_named_slots(const struct ast_file *self, struct slice component);
// Spans of dev-only typed holes (`?`) written in this file.
struct syntax_span_list ast_file_typed_holes(const struct ast_file *self);
// The names of `component`'s props as its author declares them.
struct slice_list ast_file_prop_names(const struct ast_file *self, const struct ast_component *component);
// Whether `b` is the stub a verified preview provides for an omitted action.
bool ast_file_is_preview_fallback(const struct ast_file *self, const struct ast_binding *b);
// Default expression for a prop or inject, when declared.
const struct expr *ast_file_prop_default(const struct ast_file *self, struct slice component, struct slice prop);
// A prop or inject default reads data in file scope.
struct expr_option ast_file_filled_default(const struct ast_file *self, struct slice component, struct slice prop);
bool ast_file_shadows_data(const struct ast_file *self, const struct ast_component *c, struct slice name);
// Preserve free file data reads when copying an expression into another component. No caller can
// bind `name@`. Local binders still win.
struct expr ast_file_bind_data(const struct ast_file *self, struct expr expr, const struct ast_component *owner);
// Build-time static `data` declarations in this file (`LLP 1234`).
struct data_decl_list ast_file_data_decls(const struct ast_file *self);
// Evaluated static route page slugs for a route name (`LLP 1235`).
struct slice_list_option ast_file_route_static_pages(const struct ast_file *self, struct slice route_name);
// ---- contract/syntax/src/ast_routes.rs ---------------------------------------------------------

void route_param_kind_ast_put(struct builder *b, const struct route_param_kind_ast *self);
static inline struct slice route_param_kind_ast_text(const struct route_param_kind_ast *self) {
    struct builder b = {};
    route_param_kind_ast_put(&b, self);
    return built(&b);
}
// The router is in scope at the root and in the component named by each route.
bool routes_decl_visible_in(const struct routes_decl *self, struct slice component, bool root);
// Components the outlet can draw, with the route or field that names each one.
struct slice_syntax_span_pair_list routes_decl_components(const struct routes_decl *self);
// The parameter called `name`. The path is read before the query.
struct route_param_option route_decl_param(const struct route_decl *self, struct slice name);
// ---- contract/syntax/src/class.rs --------------------------------------------------------------

// Point to the invalid arm or to the whole choice if it exceeds the limit.
struct syntax_span class_error_span(struct class_error self);
// The same repair applies during type checking, lowering and host admission.
struct slice class_error_message(struct class_error self);
// Validate the shape before resolving styles or folding conditions.
bool class_validate(const struct expr *expr, struct class_error *error);
// Each distinct alternative in source order. Keep an empty alternative so a check of the complete
// set of rows also sees the unstyled node.
bool class_alternatives(const struct expr *expr, struct slice_option_list *out, struct class_error *error);
// Include repeated references and skip malformed arms during editing.
struct slice_syntax_span_pair_list class_style_names(const struct expr *expr);
// Visit every condition expression in a `class=` ternary tree in source order.
void class_for_each_cond(const struct expr *expr, void (*f)(void *context, const struct expr *), void *context);
// Map every condition in a `class=` ternary tree while preserving style and `none` leaves
// unchanged.
struct expr class_map_conds(const struct expr *expr, struct expr (*f)(void *context, const struct expr *), void *context);
// Fold any ternary in `expr` whose condition is a pure constant boolean.
struct expr class_fold_expr(const struct expr *expr);
// Fold comparisons of literal props, leaving conditions that read state intact.
struct bool_option class_eval_const_bool(const struct expr *expr);
// ---- contract/syntax/src/clock.rs --------------------------------------------------------------

// Rewrite every `animation-timeline` (or `animationTimeline`) whose value is a bare name a
// `timeline` declares into `"-exact-clock(Name)"`, on view elements and in `style` declarations.
// On an element any other value is left as written (a bare name there may be a binding, and a
// component's prop, inject, state, derive, resource, mutation, action, or a `for` or `match`
// binder of the name shadows the timeline as it shadows any name); in a style, a bare name that
// is neither a `timeline`'s nor one of the style's parameters, which shadow a timeline too, is
// refused, and any other row takes only a parameter's. A quoted declared name,
// `animation-timeline="Name"`, is refused with the unquoted spelling, unless it is a CSS keyword
// or a local takes the name: as a string it would be a CSS timeline's name, and CSS's are
// `--dashed`.
bool clock_resolve_clock_timelines(struct ast_file *file, struct syntax_error *error);
// `resolve_clock_timelines` through a file's scope (LLP 1091 D5): `names` maps each timeline name
// the file may write, its own or one its `use` lines bring, to the program-unique name of the
// declaration it means.
bool clock_resolve_clock_timelines_in(struct ast_file *file, struct slice_slice_map names, struct syntax_error *error);
bool clock_attrs(struct slice_slice_map names, struct slice_set locals, struct ast_attr_list *attrs, struct syntax_error *error);
bool clock_nodes(struct slice_slice_map names, struct slice_set locals, struct ast_node_list *list, struct syntax_error *error);
// ---- contract/syntax/src/cst.rs ----------------------------------------------------------------

// Physical units admitted by Contract vNext (`LLP 1223.000` D1).
bool cst_is_known_unit(struct slice unit);
// ---- contract/syntax/src/dependencies.rs -------------------------------------------------------

// Find the first free value or call accepted by its predicate. A `let`, `match` or arrow
// parameter hides a name only inside its body.
struct slice_syntax_span_pair_option dependencies_first_free(const struct expr *e, bool (*calls)(void *context, struct slice, struct syntax_span), void *calls_context, bool (*hit)(void *context, struct slice), void *hit_context);
// Resolve dependencies between declarations in the same component.
struct binding_dependencies binding_dependencies_new(struct ast_binding_list bindings);
struct binding_dependencies binding_dependencies_resolve(struct ast_binding_list bindings, struct slice_size_map index);
// Mark members of cycles, leaving their readers unmarked.
struct bool_list binding_dependencies_cyclic(const struct binding_dependencies *self);
// Reverse traversal visits strongly connected groups, readers first.
void binding_dependencies_groups(const struct binding_dependencies *self, void (*emit)(void *context, struct size_list *), void *context);
void dependencies_visit(size_t start, struct size_list_list reads, struct bool_list *seen, struct size_list *order);
// Place each state after its inputs. Only members of the same cycle retain forward reads for the
// type checker to diagnose.
void dependencies_order_states(struct ast_component *c);
// ---- contract/syntax/src/flex.rs ---------------------------------------------------------------

// The longhands that `flex` sets, in its own order.
extern const struct slice_list FLEX_LONGHANDS;
// The refusal of a malformed `flex` literal.
#define FLEX_SYNTAX TEXT("`flex` expects none, auto, or <grow> [<shrink>] [<basis>]")
// Longhand `index` of a `flex` value, through its choices. The error is the span of a malformed
// literal.
bool flex_component(const struct expr *value, size_t index, struct expr *out, struct syntax_span *error);
// ---- contract/syntax/src/fmt.rs ----------------------------------------------------------------

// The preferred width; indivisible literals and comments may exceed it.
enum : size_t { FMT_WIDTH = 100 };
// ---- contract/syntax/src/grammar_table.rs ------------------------------------------------------

// The identity suffix on a `for`, component call or mutation send.
#define VIEW_KEY TEXT("key")
// Authoritative Contract Slate v1 structural, declaration, and expression keywords (`LLP 1248`).
//
// Excludes non-keywords (`null`) and retired keywords (`out`, `shape`, `and`, `or`, `not`).
extern const struct slice_list GRAMMAR_TABLE_KEYWORDS;
// Canonical `&'static str` slice for a known unit suffix, if admitted.
struct slice_option grammar_table_known_unit_static(struct slice word);
// Inclusive pixel bounds admitted in a style or element `@media` block.
extern const struct slice_bin_op_pair_list WIDTH_FEATURES;
// Compound and single-character punctuation/operators, ordered longest-first.
extern const struct slice_list OPERATORS;
// Index the grammar by first byte. The lowest set bit names the longest remaining candidate,
// since the table puts longer spellings first.
struct slice_option grammar_table_match_operator(struct slice rest);
// Infix operators that continue an expression across a newline at the end of a line (`LLP
// 1254.000` D2). Explicitly excludes `:`, `?`, `<`, `>`, and `%` so block headers, option types,
// generics, and units stay unambiguous.
extern const struct slice_list CONTINUATION_OPERATORS;
// Pseudo-element part names admitted in `style` and element blocks.
extern const struct slice_list PART_PSEUDOS;
// Whether `word` is an admitted physical unit suffix (excluding `%`).
bool grammar_table_is_known_unit(struct slice word);
// Whether `word` begins a top-level declaration at column 0.
bool grammar_table_is_top_level_keyword(struct slice word);
// ---- contract/syntax/src/idioms.rs -------------------------------------------------------------

// Why `now()` is refused (`type-now-renamed`), with both repairs: Contract's clock is the web's
// `performance.now()`, so it wears that name, and the date is the boot instant plus it.
#define NOW_REFUSED TEXT("`now()` is not in Contract: write `performanceNow()` for durations and timers (milliseconds since this launch of the app, restarting at 0 on every launch, the web's `performance.now()`), or `time.epochAtZero + performanceNow()` for the date, with `resource time = exactTime() as shape Clock` declared and `shape Clock` holding `epochAtZero: number`")
// The roster functions written as a call on their first argument, the web's method of the same
// name and meaning (@ref LLP 1116.015 D2): `s.trim()`, `xs.map(x => …)`. `length` is the property
// `xs.length`.
extern const struct slice_list IDIOMS_METHODS;
// Whether `name` is written `x.name(…)`.
bool idioms_is_method(struct slice name);
// The refusal of `name(x, …)` for a function written on its value: the edit, with the author's
// receiver when it is a name.
struct slice idioms_method_form(struct slice name, struct expr_list args);
// Argument `i` (from 0) of a call to `name`, as the author wrote the call: a method's value, then
// its arguments counted inside its parentheses.
struct slice idioms_argument(struct slice name, size_t i);
// The fix for `recv.name(…)` that is no method, or for `recv.name` read as a field of a value
// that has none.
struct slice idioms_method_fix(struct slice name);
// The method name used in both plain call edits and optional call advice.
struct slice_option idioms_method_replacement(struct slice name);
// How a refusal of `x?.name` or `x?.name(…)` ends: the `match` to write when `name` is a method
// or `length`, as `?.` reads only a record's fields.
struct slice idioms_optional_call_fix(struct slice name);
// Why a list operation or number formatter the web has is refused, and what to do instead; `None`
// for any other name.
struct slice_option idioms_refusal(struct slice name);
// ---- contract/syntax/src/inline.rs -------------------------------------------------------------

bool inline_err(struct slice id, struct slice message, struct syntax_span span, struct syntax_error *error);
// A name use `n` gives a child's declaration. `#` cannot appear in an authored identifier, so no
// author's name can collide with it.
struct slice inline_lifted(struct slice name, uint32_t n);
// Whether `r` reads a device fact, gated or not, as a child may declare.
bool inline_device_fact(const struct resource_decl *r);
// Whether `r` reads an ungated device fact, which every instance shares. A gated one is its
// instance's own: its gate reads the instance's props.
bool inline_reads_device(const struct resource_decl *r);
// The root's name for child `component`'s device-fact resource `name`: one for every instance, as
// the answer is. `@` cannot appear in an authored identifier.
struct slice inline_hoisted(struct slice component, struct slice name);
// Each expanded action name and the instance that declared it, including the root.
struct instance_ref_slice_pair_list expanded_component_actions(const struct expanded *self);
// Expand the file's root: inline every use and lift every child's own declarations into it, every
// action call expanded (LLP 1089).
bool inline_expand(const struct ast_file *file, struct expanded *out, struct syntax_error *error);
// Expand with development source provenance for the mapped compiler entry.
bool inline_expand_mapped(const struct ast_file *file, struct expanded *out, struct syntax_error *error);
bool inline_first(struct expanded_syntax_error_list_pair arg0, struct expanded *out, struct syntax_error *error);
// Expand, recording every use that cannot be expanded and going on: a use of an unknown component
// (or one nested too deeply) is left out, and a prop, provider, or derive it lacks reads as `?`,
// so what depends on it is a consequence the checker does not repeat. The expansion is complete
// only when no error is returned; a file without a component returns an empty expansion and a
// refusal. Instance ownership is preserved for lowering.
struct expanded_syntax_error_list_pair inline_expand_all(const struct ast_file *file, bool _mapped);
struct expanded_syntax_error_list_pair inline_expand_hygienic(const struct ast_file *file, struct bool_arms_expansion_pair flags);
// `expand_all` before `hygiene`: what the type pass checks, so a caller's own names are still the
// author's when a `let` is refused.
struct expanded_syntax_error_list_pair inline_expand_checked(const struct ast_file *file, bool _mapped);
// `expand_checked` keeping closed-interface components in `unexpanded` uninlined so frontend
// checking never pays $O(2^D)$ `slot` blowup or $O(U \cdot |C|)$ expansion cost (`LLP 1243.002`
// D4 / Wave 4).
struct expanded_syntax_error_list_pair inline_expand_checked_selective(const struct ast_file *file, bool capture_callers, struct slice_set unexpanded);
// Expand with ownership identities but without retaining component caller spans.
struct expanded_syntax_error_list_pair inline_expand_checked_for_verification(const struct ast_file *file);
// Expand for publication without the arms that constant conditions exclude, and keep the calls
// that the `checked` expansion left unexpanded. In a file with such calls, only the arms that
// `Expanded::folded_arms` stands for are left out.
struct expanded_syntax_error_list_pair inline_expand_pruned(const struct ast_file *file, bool capture_callers, const struct expanded *checked);
// Retain calls to `compiled` components that pass the site filter and inline the rest (LLP
// 1243.002 D4). As in the `checked` expansion, keep the arms `expand_pruned` omits in the root
// and in shared component bodies, and share every retained call.
struct expanded_ast_component_list_syntax_error_list_triple inline_expand_selective_sites(const struct ast_file *file, struct slice_set compiled, bool (*sites)(void *context, struct slice, struct syntax_span, bool), void *context, bool capture_callers, const struct expanded *checked);
void inline_ascribe_use_args(struct ast_node_list *nodes, const struct ast_file *file, struct slice_ast_component_ref_map declarations);
// Keep matching scalar literals visible to lowering.
struct expr inline_ascribe_input(struct expr value, const struct type_expr *ty, bool defaulted);
// Rename apart the parameters and binders of every action that calls another (`calls::hygiene`):
// the last step of `expand_all`.
void inline_hygiene(struct expanded *expanded, const struct ast_file *file);
// Shape names that can head a constructor (LLP 1035.005.000 D3).
struct slice_set inline_record_constructors(const struct ast_file *file);
// Whether `e` holds a `none` or a `[]` outside an `Expr::Typed`: a leaf whose element type only a
// declaration can say.
bool inline_untyped_leaf(const struct expr *e);
// `action`: a prop that names an action, never a value.
bool inline_is_action(const struct type_expr *ty);
// Whether a prop of type `ty` takes an action: a file can name a shape `action`.
bool inline_is_callback(const struct type_expr *ty, struct ast_shape_decl_list shapes);
// The stand-in for a value a refused use could not supply.
struct expr inline_absent(struct syntax_span span);
// One expansion, which also inlines the retained calls at `unshared`. Returns the calls it
// retained that should be inlined (`Ctx::check_fill`), or `None` when it stopped at
// `owned::MAX_SITES`.
struct expanded_syntax_error_list_syntax_span_set_option_triple inline_expand_once(const struct ast_file *file, struct bool_arms_expansion_pair arg1, struct slice_set_option compiled, bool (*compiled_sites)(void *context, struct slice, struct syntax_span, bool), void *context, bool app_root, struct syntax_span_set unshared);
bool ctx_retained(struct ctx *self, struct slice name, struct syntax_span span, bool popover);
// Whether this call to a component with or without a `slot` shows its body.
bool ctx_shows(struct ctx *self, struct slice name, bool slot);
// A fresh region tag.
uint32_t ctx_tag(struct ctx *self);
// Inline under arm `arm` of the region tagged `tag`, which `gate` shows: what a child used there
// declares, that arm's instance owns.
bool ctx_in_arm(struct ctx *self, uint32_t tag, uint8_t arm, struct gate gate, bool (*f)(void *context, struct ctx *, struct ast_node_list *out, struct syntax_error *error), void *context, struct ast_node_list *out, struct syntax_error *error);
void ctx_refuse(struct ctx *self, struct slice id, struct slice message, struct syntax_span span);
bool inline_match(const struct expr *subject, const struct slice_ast_node_list_pair *some, struct ast_node_list none, struct syntax_span span, struct subst_expr *subst, struct ctx *ctx, struct ast_node_list *out, struct syntax_error *error);
bool inline_nodes(struct ast_node_list nodes, struct subst_expr *subst, struct ctx *ctx, struct ast_node_list *out, struct syntax_error *error);
// Whether a statement of `body`, in a called action's too, is `name(…)`.
bool inline_commands(struct stmt_list body, struct slice name);
// Whether `body` calls the action `name`, or names it for later with `then=`.
bool inline_names_action(struct stmt_list body, struct slice name);
// Test each host command, including those in called actions.
bool inline_any_command(struct stmt_list body, bool (*test)(void *context, struct slice, struct expr_list), void *context);
// Whether a command in `body` names an action for later with `then=`.
bool inline_continues(struct stmt_list body);
// Pass each lifted callee's captures before its authored arguments and bind them in the same
// order in its expanded body (LLP 1089 D9).
void inline_bind_captures(struct stmt_list *body, struct slice_syntax_ast_param_ref_list_map captures);
// A lifted body whose calls of an action prop or injected action, at every position, are marked
// with the action it named, its curried arguments first, for `calls::resolve`.
struct stmt_list inline_call_marked(struct stmt_list body, struct slice_slice_expr_list_syntax_span_triple_map called);
// ---- contract/syntax/src/inline/arms.rs --------------------------------------------------------

bool arms_expansion_owning(struct arms_expansion self);
bool arms_expansion_prunes(struct arms_expansion self);
// Whether `cond` always holds or never does. Unlike `decided_arm`, this sees through a negation
// and through the parameter type that an operand was given.
struct bool_option arms_settled(const struct expr *cond);
const struct expr *arms_untyped(const struct expr *e);
// The components for which `own` holds, and those that use one of them.
struct slice_set arms_reaching(const struct ast_file *file, bool (*own)(void *context, const struct ast_component *), void *context);
bool arms_uses(struct ast_node_list nodes, struct slice_set names);
struct arms_reach arms_reach_new(const struct ast_file *file);
// Whether an arm of a constant condition here takes its place, so that what the arm declares
// belongs to the owner around it. An arm that declares nothing stays, and so does the region that
// a row, a route's arm, the shell around tabs, a component's root, a request, a timer or a
// caller's children need.
bool ctx_folds(struct ctx *self, struct ast_node_list_x2 arms);
// Inline an `if`. The stack holds this frame under every view site in its arms, so the work
// before and after the arms is in functions of its own.
bool arms_inline_when(const struct expr *cond, struct ast_node_list then, struct ast_node_list otherwise, struct syntax_span span, struct subst_expr *subst, struct ctx *ctx, struct ast_node_list *out, struct syntax_error *error);
// The gate of the arm that `cond` shows, or with a span, of the arm that it hides.
struct gate arms_shown(const struct expr *cond, struct syntax_span_option hidden);
// ---- contract/syntax/src/inline/calls.rs -------------------------------------------------------

// A prop or inject call between lifting and `resolve`: the action the prop named, after this
// prefix (`@` cannot begin an authored name), on a `Stmt::Call` with no body yet.
#define CALLS_MARK TEXT("@call:")
// The independent bounds on statements and generated bindings (LLP 1268.000).
enum : size_t { CALLS_LIMIT = 1024 };
// The prefix of a lifted action's capture parameters (`inline.rs`).
#define SYNTAX_CALLS_CAPTURE TEXT("@capture:")
void cost_charge(struct cost *self, struct stmt_list body, void (*visit)(void *context, const struct stmt *), void *context);
// The statements executed in sequence after hygiene, including each call's argument bindings. A
// branch stays intact and owns its arms.
struct stmt_ref_list calls_straight_line(struct stmt_list body);
// The base and overrides in `slot = slot with { … }` when the base names the assigned slot.
struct expr_ref_expr_list_pair_option calls_self_update(struct slice target, const struct expr *expr, bool (*is_slot)(void *context, struct slice), void *context);
// A branch that always edits the same field can choose its value instead. Keep each arm's
// arguments and locals inside that arm of the expression.
struct stmt_option calls_field_choice(const struct stmt *stmt, bool (*is_slot)(void *context, struct slice), void *context);
// The refusal's id.
#define AMBIGUOUS_ID TEXT("syntax-call-ambiguous")
// What the refusal says.
struct slice ambiguous_message(const struct ambiguous *self);
// Every ambiguous call statement in `file`'s actions, each checked against the component it is
// written in, before any expansion or lifting.
struct ambiguous_list calls_ambiguous(const struct ast_file *file);
// Whether any statement of `body`, in a call's body too, is a call `want` accepts.
bool inline_calls_any_call(struct stmt_list body, bool (*want)(void *context, const struct stmt *), void *context);
// A frame dispatches each action prop separately. Keep the caller inline if different calls can
// supply fields of one record store.
bool calls_joins_record_edits(const struct ast_action *action);
// The file with every same-component call expanded, each component's in its own scope, and what
// could not be. Running it again changes nothing.
struct ast_file_syntax_error_list_pair calls_expand_file(const struct ast_file *file);
// Resolve every marked prop and inject call in the lifted `actions`, in place: the owner's
// statements, run where the call stands.
void calls_resolve(struct ast_action_list *actions, struct slice_set records, const struct ast_file *file, struct slice_expr_inline_owner_pair_map *curried_args, struct syntax_error_list *errors);
// Rename every caller's own parameters and binders apart (`name@c{k}`, `name@b{k}`; expansion's
// are `@s`/`@v` and `@t`/`@u`), the arguments and the parameters' `let`s of its calls with them.
// A callee reads the component's names in the caller's block, where lowering puts it; renamed, no
// parameter, `let` or `match` binding of the caller spells one of them.
//
// `k` is drawn as LLP 1017 §11's tail call drew it, a caller's statements and then each callee's,
// so a plan built before calls existed keeps its parameters' names, and its bytes (LLP 1089 D8).
void calls_hygiene(struct ast_action_list *actions, struct slice_set records);
// Count the caller's local bindings and the names its calls draw (LLP 1017 §11). Even a caller
// with nothing to rename advances the counter for later actions.
struct u32_u32_pair calls_name_counts(struct stmt_list body);
// Every `let` and `match` binding in `body` renamed to a name no author can write, its reads with
// it; a call's body is its own and is left as it is, its arguments and parameters' `let`s renamed
// with the rest.
void calls_apart(struct stmt_list *body, uint32_t tag, struct slice_set records, uint32_t *fresh, struct slice_slice_map env);
// Keep one refusal per source site, even if several callers reach it.
void calls_dedup(struct syntax_error_list *errors);
bool calls_cx_checked(struct ast_action_list actions, bool local, const struct ast_file *file, struct slice_set records, struct calls_cx *out, struct syntax_error *error);
struct slice_size_pair_option calls_cx_target(const struct calls_cx *self, const struct stmt *stmt);
bool calls_cx_calls_local(const struct calls_cx *self, struct slice name);
struct syntax_error calls_cx_cycle(const struct calls_cx *self, struct size_size_pair_list stack, size_t target, struct syntax_span span);
struct syntax_error calls_cx_size_error(const struct calls_cx *self, size_t root, struct syntax_span span, bool statements);
bool calls_cx_dispatches(const struct calls_cx *self, struct stmt_list body, struct slice target);
struct size_stmt_list_pair_list calls_cx_expand(struct calls_cx *self);
// A block with every call in it expanded, at every position: a call's own body too, where step 2
// finds the prop calls of a callee of the same component.
void calls_cx_block(struct calls_cx *self, struct stmt_list *body);
// The call of `target` with `args` (`authored` of them the call's own, the rest held where the
// action was passed): the callee's parameters as `let`s of the arguments, then its statements,
// every name it binds renamed apart and its own calls expanded in turn. A call that cannot be
// expanded keeps no body: its refusal is made here, or by the type pass from its counts.
struct stmt calls_cx_call(struct calls_cx *self, struct slice target, struct expr_list args, size_t authored, struct syntax_span_option binding, struct syntax_span span);
struct stmt_list calls_cx_body(struct calls_cx *self, const struct ast_action *callee, struct slice target, struct expr_list args, struct syntax_span span);
// A name as its author wrote it, without its component, view or data suffix. The action behind a
// prop's `noop` shows as the prop.
struct slice calls_shown(struct slice name);
// ---- contract/syntax/src/inline/derives.rs -----------------------------------------------------

// Resolve derives reachable from reads outside the derive declarations. Dependencies also remain
// available to lowering as shared bodies when nothing outside another derive reads them.
bool derives_resolved_derives(const struct ast_component *c, struct ast_binding_ref_expr_pair_list *out, struct syntax_error *error);
bool derives_expr_mentions_free(const struct expr *expr, struct slice_set names);
// A callback can reload even a scalar prop for every item. Ignore reads that placement already
// bound outside the callback in this derive.
bool derives_callback_loads(const struct expr *e, struct slice prop);
// Only scalar arithmetic is known here to spend no list steps.
bool derives_may_spend_list_steps(const struct expr *e);
// Bind repeated prop reads within one evaluation of `component`'s view, preserving its lazy
// parts. Substitution supplies each let's value afterwards, in the caller's scope. Placement past
// the derive budgets is refused, not left unshared: unshared, each read would copy the caller's
// computation.
bool derives_share_props(const struct expr *e, struct slice_set names, struct slice component, struct expr *out, struct syntax_error *error);
// Depth-first dependency order (dependencies first); a cycle is refused at the derive where it
// closes. Iterative so long chains fit a small stack.
bool derives_visit(size_t start, const struct ast_component *c, struct size_set_list reads, struct u8_list *state, struct size_list *order, struct syntax_error *error);
struct derives_summary derives_summary_new(size_t n);
struct u8_list derives_summary_as_slice(const struct derives_summary *self);
struct u8_list *derives_summary_as_mut_slice(struct derives_summary *self);
void derives_summary_add(struct derives_summary *self, const struct derives_summary *other);
// Reads from a part evaluated on only some paths: counted, not always.
void derives_summary_add_sometimes(struct derives_summary *self, const struct derives_summary *other);
// Summarize `e`, whose derive reads are summarized in `summaries`.
struct derives_summary derives_summarize(const struct expr *e, struct slice_size_map indices, struct derives_summary_list summaries);
// Two exclusive branches: every read counts, and what both always read is always read.
void derives_branches(struct derives_summary *out, const struct derives_summary *a, const struct derives_summary *b);
struct syntax_error derives_cx_too_deep(const struct derives_cx *self, struct syntax_span span);
struct syntax_error derives_cx_too_large(const struct derives_cx *self, struct syntax_span span);
// `e` with every derive it reads resolved; `bound` are the derives an enclosing `let` binds.
// `whole` is true where no enclosing part of the same body always evaluates `e` (the body itself,
// a branch, the right of `and`/`or`): only there can a derive first qualify to be bound.
//
// A chain of derives recurses once a level, so this frame holds only the chain's state; each kind
// of part is placed by a function of its own, out of line, whose frame is open only while it
// runs.
bool derives_cx_place(const struct derives_cx *self, const struct expr *e, struct size_list *bound, bool whole, size_t depth, size_t *nodes, struct expr *out, struct syntax_error *error);
// A derive a `let` already binds, read again: one more node.
bool derives_cx_counted(const struct derives_cx *self, const struct expr *e, size_t *nodes, struct expr *out, struct syntax_error *error);
// `e` with every `match` binder and arrow parameter renamed to a spelling no author can write
// (`x@b1`), each distinct. Call heads keep their names.
struct expr derives_freshen(const struct expr *e, uint32_t *fresh);
// The derives `expr` reads as values (binders are fresh, so none shadows). A call head names a
// function or action, never a derive's value.
void derives_dependencies(const struct expr *expr, struct slice_size_map indices, struct size_set *out);
void derives_expr_reads(const struct expr *e, struct slice_set *out);
// Value names in a block, including arguments and expanded call bodies.
void derives_stmt_reads(struct stmt_list body, struct slice_set *out);
// Every name written in the component's view, states, actions and resources (their arguments,
// gates and lists): the derives any of them may read.
struct slice_set derives_read_outside_derives(const struct ast_component *c, struct slice_size_map indices);
struct expr derives_map_children(const struct expr *e, struct expr (*f)(void *context, const struct expr *), void *context);
bool derives_try_map_children(const struct expr *e, bool (*f)(void *context, const struct expr *, struct expr *out, struct syntax_error *error), void *context, struct expr *out, struct syntax_error *error);
// ---- contract/syntax/src/inline/owned.rs -------------------------------------------------------

bool owned_inline_each(const struct ast_node *node, struct subst_expr *subst, struct ctx *ctx, struct ast_node_list *out, struct syntax_error *error);
struct syntax_owned_row *ctx_request_row(struct ctx *self, const struct ast_component *c);
// The key owns the request. The index only selects its answer from the family in current view
// order. Leave other loops unchanged.
struct expr syntax_owned_row_answer(struct syntax_owned_row *self, struct slice name, struct expr fallback, struct syntax_span span);
// The root's name for each of `c`'s owned requests at use `n`: its data resources and its
// mutations.
struct slice_slice_map owned_names(const struct ast_component *c, uint32_t n);
// The most sites an expansion that inlines retained calls may have: three times those of the
// largest app in this repository with every call inlined. Each wrapper that mounts its `children`
// in four arms makes the expansion four times as large.
enum : size_t { MAX_SITES = 8192 };
// Expand `file` with the calls to `compiled` components retained, except those that share what
// their `children` own wrongly (`Ctx::check_fill`). Inlining those uncovers no others: a shared
// body holds only shared calls and children that own nothing, and a call it hands its `children`
// to is inlined with it.
struct expanded_syntax_error_list_pair owned_expand_prepared(const struct ast_file *file, struct bool_arms_expansion_pair flags, struct slice_set_option compiled, bool (*sites)(void *context, struct slice, struct syntax_span, bool), void *context, bool app_root);
// Whether `or_shared` can compile `file` twice.
bool owned_inlines_shared_calls(const struct ast_file *file);
// The slot components that pass `parts_fill`.
struct slice_set owned_parted_slots(const struct ast_file *file);
// Whether a component mounts its fill in a region or more than once, here or in a component of
// `parted` that it hands the fill to.
bool owned_parts_fill(struct ast_node_list nodes, bool in_region, struct slice_set parted, bool *mounted);
// Count a copy of a fill. Past `MAX_COPIES`, refuse it and stop the expansion.
bool ctx_overdrawn(struct ctx *self, uint32_t instance, struct ast_node_list fill);
// How many requests, mutations and tasks are lifted so far.
size_t ctx_lifted_work(struct ctx *self);
bool ctx_too_many_sites(struct ctx *self);
bool ctx_parts_fill(struct ctx *self, struct slice name);
// Check the fill of the retained call of `name` at `span`, inlined since `before`. Work it lifted
// has one row, which lasts as long as the call. The body needs more if it mounts the fill in a
// region, which starts and stops the work, or twice.
void ctx_check_fill(struct ctx *self, struct slice name, struct syntax_span span, size_t before);
bool ctx_lifts_state(struct ctx *self, struct ast_node_list children);
// Requests retain their separate placement rules for repeated calls.
bool owned_keyed_mount(struct ctx *ctx);
// A root row can only follow arms with a root expression.
struct expr_option_option owned_placement(struct ctx *ctx, struct syntax_span span);
struct expr_option owned_gated(struct expr_option shown, struct expr_option own, struct syntax_span span);
// Lift `c`'s owned requests for use `n`. Return `None` when placement rules refuse the use, so
// its body cannot read an unbound request. `subst` maps the child's names to expressions at this
// use. `owned` comes from `names`. A `routed` use mounts once per route visit.
struct ast_action_list_option owned_lift(const struct ast_component *c, uint32_t n, struct slice_slice_map owned, struct slice_expr_map subst, struct slice_set value_names, struct syntax_span span, bool routed, struct inline_owner state_owner, struct ctx *ctx);
// A lifted action takes its captured props before any argument from the scheduler. Only actions
// with captures need a wrapper to supply them.
struct slice owned_callback(struct slice action, struct syntax_span at, struct slice_expr_map subst, struct slice (*wrapper)(void *context), void *context, struct syntax_ast_param_list params, struct ast_action_list *wrappers);
// Whether each task can run in a mounted component frame. The root runs changes made in one
// commit in the order of the calls. Lift `change` there unless a call must keep its task.
bool ast_component_supports_frame_tasks(const struct ast_component *self, bool kept);
struct ast_action_list_option owned_lift_tasks(const struct ast_component *c, uint32_t n, struct subst_expr *child, struct syntax_span span, bool routed, struct ctx *ctx);
struct slice_list owned_arm_mutations(struct mutation_decl_list mutations, struct slice_inline_owner_u32_pair_map requests);
// Refuse a task-owning use's state that starts from what its arm owns or binds: the state lives
// in a root slot, which the root initializes.
void owned_refuse_framed_state(const struct ast_component *c, const struct expr *expr, const struct ast_binding *st, struct ctx *ctx);
// A callback passed as an action prop can reach its parent's state without capturing a value. Its
// body is available only after call expansion.
void owned_check_task_actions(const struct ast_component *root, struct inline_owner_list owners, struct slice_inline_owner_u32_pair_map requests, struct syntax_error_list *errors);
// Free value names in the request, gate, list and continuation, excluding their local binders.
struct slice_set resource_decl_request_reads(const struct resource_decl *self);
// The states of instances outside every region that a component-owned resource's arguments or
// gate read, and the states those start from: they start with the root's own, before boot
// settlement asks the resource. One that starts from what only settlement gives (a resource, a
// derive, a mutation's answer) is refused: the resource would be asked before it has a value.
struct size_set owned_early_states(const struct ast_component *root, struct inline_owner_list owners, struct owned_row_list owned, struct syntax_error_list *errors);
// ---- contract/syntax/src/inline/rename.rs ------------------------------------------------------

struct ast_attr_list rename_renamed_values(struct ast_attr_list attrs, struct slice_slice_map map);
struct ast_node_list rename_nodes(struct ast_node_list nodes, struct slice_slice_map map, uint32_t n, struct slice_set discarded_slots);
struct attr_value rename_attr_value(const struct ast_attr *a);
// Expressions read by an attribute, excluding syntax such as class names.
struct expr_ref_list rename_attribute_values(const struct ast_attr *a);
struct expr rename_map_attr_value(const struct ast_attr *a, struct expr (*f)(void *context, const struct expr *), void *context);
struct expr rename_map_positional(struct slice tag, const struct expr *e, struct expr (*f)(void *context, const struct expr *), void *context);
// ---- contract/syntax/src/inline/routes.rs ------------------------------------------------------

// Internal route entry loop variable synthesized by declarative `outlet` expansion.
#define ROUTE_ENTRY_VAR TEXT("@e")
// Internal tab loop variable synthesized by declarative `outlet` expansion.
#define ROUTE_TAB_VAR TEXT("@t")
// Internal root bool slot synthesized when any route guard depends on a root resource (`LLP
// 1212.001` D2).
#define ROUTE_HOLD_SLOT TEXT("@route_hold")
// Routes for which lowering supplies the root and visit navigation keys.
const struct routes_decl *routes_declared_router(const struct ast_file *file);
// A stack walk over the router or one of its tabs.
bool routes_is_stack_list(const struct expr *list, struct slice slot);
// Collect every identifier referenced by `expr` (excluding shadowed arrow/match/let bindings).
void routes_collect_expr_idents(const struct expr *expr, struct slice_set *bound, struct slice_set *out);
// Transitive root resource names (`file.components[0].resources`) referenced by a route guard
// expression `cond` directly or through root `derive`s (`LLP 1212.001` D2).
struct slice_list routes_guard_root_resources(const struct ast_file *file, const struct expr *cond);
// Whether `file` declares any resource-backed route guard (`R(guard) != empty`, `LLP 1212.001`
// D2).
bool routes_has_settled_route_guards(const struct ast_file *file);
// `top(nav).name == "<name>"`.
struct expr routes_top_is(const struct routes_decl *routes, struct slice name, struct syntax_span span);
struct expr routes_not_route_hold(struct syntax_span span);
// Expand every `outlet` node in `view` using `file.routes`. What a view without an `outlet` holds
// stands aside as a whole while the guard of the open page waits for its resource. Returns `None`
// when neither applies, also for a view that is expanded already.
struct ast_node_list_option routes_expand_outlets(const struct ast_file *file, struct ast_node_list view);
struct expr routes_stack_key_expr(const struct ast_file *_file, const struct routes_decl *_routes, struct syntax_span span);
struct ast_node routes_build_pending_outlet_node(const struct routes_decl *routes, struct syntax_span span);
struct ast_node_list routes_build_outlet_inner(const struct ast_file *file, const struct routes_decl *routes, struct syntax_span span);
struct expr routes_decode_typed_route_value(struct expr raw, struct route_param param, const struct type_expr *prop_ty, struct syntax_span span);
// The child name as written in a relative `path()` call.
struct slice_option routes_relative_path(struct expr_list args);
// Bind a child path like a partially applied action. The view reads the visit directly. A lifted
// action captures only the parameters it uses.
void routes_bind_child_paths(const struct routes_decl *routes, size_t index, struct slice entry, uint32_t instance, struct slice_expr_map *view, struct slice_expr_pair_list *actions, struct syntax_ast_param_expr_slice_triple_list *captures);
struct ast_attr_list routes_route_component_args(const struct ast_file *file, const struct route_decl *row, struct slice comp_name);
// A keyed pane can request a split, sheet or inspector (LLP 1263.002 D1, LLP 1263.001 D1).
// Resolve it before checking route depth, child presentations and width bounds.
void routes_normalize_stack_splits(struct ast_file *file);
// If `cond` is `<var>.name == "<route>"` (optionally gated by `and not @route_hold`) for a
// synthesized outlet entry variable (`@e` or `@e#N`), return `Some((route, var))`.
struct slice_slice_pair_option inline_routes_route_arm_match(const struct expr *cond);
// Whether `var` is the loop variable of an expanded `outlet`, renamed or not.
bool routes_is_outlet_entry(struct slice var);
// Keep the route operation in the ordinary expression checker. Only a complete router assignment
// can attach a result to the committed visit.
struct stmt_expr_ref_expr_ref_triple_option routes_result_call(struct stmt_list body, struct slice slot);
// ---- contract/syntax/src/inline/routes/refused.rs ----------------------------------------------

// The names that a root expression reads, also through derives.
struct slice_set refused_names_read(const struct ast_file *file, const struct expr *expr);
// The guard of a page and those of the routes around it.
struct route_guard_decl_ref_list refused_guards_around(const struct routes_decl *routes, const struct route_decl *row);
// The condition for drawing a visit of `row` and making its requests: the visit is open, or the
// page's guards allow it. A refused page can stay in the router under the open one or in a closed
// tab. A guard that the view cannot ask, such as one that reads more of the router than the
// visit, is left out.
struct expr_option refused_not_refused(const struct ast_file *file, const struct routes_decl *routes, const struct route_decl *row, struct slice visit);
// Whether `nodes`, the body of a page's arm, is the branch that asks `not_refused`.
bool refused_asks_guards(struct ast_node_list nodes);
// ---- contract/syntax/src/inline/routes/visits.rs -----------------------------------------------

// A fixed subsection and its screen share one arm per visit. Walk substituted expressions so a
// prop or a chain of derives cannot hide a different owner.
struct size_size_bool_triple_list visits_visit_inputs(const struct ast_component *root, struct inline_owner_list owners, struct slice_inline_owner_slice_pair_map visits, struct syntax_error_list *errors);
// List of all active `Entry` visits currently on route `route_name`. When `file` declares settled
// route guards, returns `[]` while `@route_hold` is true so lifted visit-owned `resources.each`
// fire 0 protected requests during `Hold` (`LLP 1212.001` D2).
struct expr visits_route_visits_expr(const struct ast_file *file, const struct routes_decl *routes, struct slice route_name, struct syntax_span span);
// Lookup expression selecting the single visit-owned member from lifted `each` resource
// `lifted_name` whose visit id matches `visit_id_expr`.
struct expr visits_route_resource_lookup_expr(const struct expr *visits, struct slice lifted_name, struct expr visit_id_expr, struct expr fallback, struct syntax_span span);
// Construct the zero (or `else empty(...)` overridden) value expression for a route-component
// resource shape.
struct expr visits_zero_expr_for_type(const struct type_expr *ty, const struct placeholder *placeholder, const struct ast_file *file, struct syntax_span span);
// ---- contract/syntax/src/inline/subst.rs -------------------------------------------------------

struct subst_replacement expr_replacement(const struct expr *self);
void expr_free_names(const struct expr *self, struct slice_set *out);
struct subst_slice subst_slice_new(struct slice_slice_map map, struct slice_set records);
struct subst_expr subst_expr_new(struct slice_expr_map map, struct slice_set records);
struct subst_expr subst_expr_with_resources(struct subst_expr self, const struct resources *resources);
struct slice_option subst_slice_resource_name(struct subst_slice *self, struct slice name);
struct slice_option subst_expr_resource_name(struct subst_expr *self, struct slice name);
// The same substitution, and `map` into the bodies of the calls it meets: the component's own
// names, which a callee of the same component reads as its caller does.
struct subst_expr subst_expr_into_calls(struct subst_expr self, struct slice_expr_map map);
// Renamed values only: a call's head names a function, never these.
struct subst_slice subst_slice_values(struct slice_slice_map map, struct slice_set records);
// Renamed values only: a call's head names a function, never these.
struct subst_expr subst_expr_values(struct slice_expr_map map, struct slice_set records);
// File-level defaults cannot capture a component's local binders.
void subst_expr_shadow(struct subst_expr *self, struct slice name);
struct subst_expr subst_expr_with_value_only(struct subst_expr self, struct slice_set names);
// The replacements, for a view's substitution (no binder is in force over a view: its binders are
// renamed apart, never entered).
struct slice_expr_map subst_expr_map(struct subst_expr *self);
struct subst_replacement_option subst_slice_get(struct subst_slice *self, struct slice name);
struct subst_replacement_option subst_expr_get(struct subst_expr *self, struct slice name);
struct slice_set subst_slice_free(struct subst_slice *self);
struct slice_set subst_expr_free(struct subst_expr *self);
bool subst_slice_introduced(struct subst_slice *self, struct slice name);
bool subst_expr_introduced(struct subst_expr *self, struct slice name);
// Enter a binder `var` whose scope mentions a name when `occurs` says so; returns the binder's
// spelling in the result. Renaming whenever a replacement mentions `var` is conservative and
// always correct.
struct slice subst_slice_enter(struct subst_slice *self, struct slice var, bool (*occurs)(void *context, struct slice), void *context);
// Enter a binder `var` whose scope mentions a name when `occurs` says so; returns the binder's
// spelling in the result. Renaming whenever a replacement mentions `var` is conservative and
// always correct.
struct slice subst_expr_enter(struct subst_expr *self, struct slice var, bool (*occurs)(void *context, struct slice), void *context);
void subst_slice_leave(struct subst_slice *self);
void subst_expr_leave(struct subst_expr *self);
// Keep the request and continuation scopes separate when lifting a child. A prop may be supplied
// by a root variable with the same name as either binder.
struct expr_list_resource_pages_option_pair subst_request(const struct resource_decl *r, struct subst_expr *s);
// `e` with renamed locals substituted: every reference, but no call's name.
struct expr subst_renamed_locals(const struct expr *e, struct slice_slice_map map);
// Substitute value identifiers in `e` using `map` (never rewriting call heads or shadowed
// binders). Used for derive-hygiene template substitution in `a11y-merge`.
struct expr subst_values(const struct expr *e, struct slice_expr_map map);
// Substitute prop names by argument expressions. A curried handler `prop(args)` where the prop's
// argument is an action `f` or `f(a…)` becomes `f(a…, args)`.
struct expr subst_expr_slice(const struct expr *e, struct subst_slice *s);
// Substitute prop names by argument expressions. A curried handler `prop(args)` where the prop's
// argument is an action `f` or `f(a…)` becomes `f(a…, args)`.
struct expr subst_expr_expr(const struct expr *e, struct subst_expr *s);
struct outcome_subject *subst_outcome_subject_slice(const struct outcome_subject *o, struct subst_slice *s);
struct outcome_subject *subst_outcome_subject_expr(const struct outcome_subject *o, struct subst_expr *s);
struct match_pattern_size_pair subst_pattern_slice(const struct match_pattern *pattern, struct subst_slice *s, bool (*occurs_fn)(void *context, struct slice), void *context);
struct match_pattern_size_pair subst_pattern_expr(const struct match_pattern *pattern, struct subst_expr *s, bool (*occurs_fn)(void *context, struct slice), void *context);
// A command's argument with `s` applied. `then=` keeps the action it names, a sibling by its
// lifted name: a value of the same name does not hide it.
struct expr subst_command_arg_slice(const struct expr *arg, struct subst_slice *s, struct slice_slice_map names);
// A command's argument with `s` applied. `then=` keeps the action it names, a sibling by its
// lifted name: a value of the same name does not hide it.
struct expr subst_command_arg_expr(const struct expr *arg, struct subst_expr *s, struct slice_slice_map names);
// A child action's body, its names substituted: assignment targets renamed with `names`,
// expressions through `s` (props, injects, renamed states and actions, derives as expressions). A
// `let` binds for the rest of its block (LLP 1035.005.000 D2) and is renamed apart, as a `match`
// binding is, when a replacement mentions its name.
struct stmt_list subst_stmts(struct stmt_list stmts, struct subst_expr *s, struct slice_slice_map names);
// Add the names free in `e` (a call's head included: substitution replaces it too), skipping
// those `bound` holds.
void subst_free_names(const struct expr *e, struct slice_list *bound, struct slice_set *out);
// Whether `name` is written anywhere in `e`, free or bound.
bool subst_occurs(const struct expr *e, struct slice name);
// ---- contract/syntax/src/inline/use_node.rs ----------------------------------------------------

// Only substitution can trigger another expansion. A constant written in the view keeps both
// arms, and an empty excluded arm saves no work.
struct bool_option use_node_decided_arm(const struct expr *written, const struct expr *cond, struct ast_node_list then, struct ast_node_list otherwise);
struct bool_option use_node_constant(const struct expr *cond);
struct provided provided_new(const struct ast_binding *b, struct subst_expr *subst, struct use_node_origin origin);
void use_node_root_providers(struct ctx *ctx, struct subst_expr *subst, bool app_root);
// Inline uses substitute these values. Shared uses pass them as arguments.
void use_node_bind_injects(const struct ast_component *c, struct syntax_span span, struct ctx *ctx, bool typed, void (*bind)(void *context, struct slice, struct expr), void *context);
// A default and its override both stand for a read of the declared input. Resolve a default in
// file scope and a supplied value in the caller's scope.
struct expr_option use_node_input_value(struct ctx *ctx, const struct ast_component *c, const struct syntax_ast_param *p, struct expr_option supplied, bool typed);
// The component's names that a read takes as a value: its states, derives, resources, mutations,
// and props and injects that are not actions.
struct slice_set use_node_value_names(const struct ast_component *c);
// `expr`, which the root evaluates, inside the view `let`s that it reads.
struct expr use_node_with_lets(struct expr expr, struct slice_expr_pair_list lets);
// Protect file data only where the destination would capture its name.
struct slice_expr_map use_node_data_reads(const struct ast_component *c, struct syntax_span span, struct ctx *ctx);
// Inline a component use. The stack holds this frame once for each use being expanded, under
// every view site below it, so the work done before the callee's view is inlined is in
// `prepare_use`, whose frame is gone by then, and the work after it in `finish_use`.
bool use_node_inline_use(const struct ast_node *node, struct subst_expr *subst, struct ctx *ctx, struct ast_node_list *out, struct syntax_error *error);
// The empty action of a use that omits `p`, whose default is `noop`. The caller declares it, so
// it is renamed with the caller's other actions.
struct expr_option use_node_omitted_noop(const struct ast_component *c, const struct syntax_ast_param *p, const struct ast_file *file, struct subst_expr *subst);
void use_node_fill_prop_defaults(const struct ast_file *file, const struct ast_component *c, struct ast_attr_list *args);
struct ast_node_list_slice_ast_node_list_map_pair use_node_split_slot_children(struct ast_node_list children);
// Check a use, lift the callee's declarations into the root, and rename its view apart: `None`
// when the use is refused.
struct use_node_prepared_option use_node_prepare_use(const struct ast_node *node, struct subst_expr *subst, struct ctx *ctx);
bool ast_component_binding_pair(const struct ast_component *self, struct slice value, struct slice edit, struct syntax_span span, struct binding_pair *out, struct syntax_error *error);
// Shared by expansion and the checks on uses that expansion skips.
struct slice ast_component_no_slot_message(const struct ast_component *self);
struct slice_set use_node_discarded_slots(const struct ast_file *file);
// Components that draw their unnamed children, including through other uses.
struct slice_set ast_file_child_renderers(const struct ast_file *self);
struct slice_set use_node_renderers(const struct ast_file *file, bool children_only);
// The slot components whose views pass `includes`, which reads the set found so far.
//
// A cycle of components passing children to each other passes only if another path does. Start
// from the components that pass directly, then follow forwarding through uses.
struct slice_set use_node_slot_components(const struct ast_file *file, bool (*includes)(void *context, struct ast_node_list, struct slice_set), void *context);
// Return None if the view exceeds the remaining depth budget.
struct bool_option use_node_needs_rename(struct ast_node_list nodes, const struct ast_file *file, struct slice_size_map component_index, struct slice_set discarded_slots, size_t parent_depth);
// ---- contract/syntax/src/inline/use_node/refusals.rs -------------------------------------------

void refusals_refuse_missing_injects(const struct ast_component *c, struct syntax_span span, struct ctx *ctx, struct size_list missing);
// Refuse a use of `name`, which `ctx.path` holds at `at`.
void refusals_refuse_recursion(struct ctx *ctx, struct slice name, size_t at, struct syntax_span span);
void refusals_refuse_missing_props(const struct ast_component *c, struct ast_attr_list args, struct syntax_span span, struct ctx *ctx);
// ---- contract/syntax/src/inline/use_node/shared_reads.rs ---------------------------------------

// The computed props and injects whose reads one evaluation can share. A prop that reads the
// clock is left to each read.
struct slice_set shared_reads_shared_props(const struct ast_component *c, struct slice_expr_map child_subst, struct ctx *ctx);
// Share the instance's repeated computed prop and inject reads in its renamed view
// (`share_view_props`).
bool shared_reads_share_instance_props(const struct ast_component *c, struct ast_node_list *view, struct slice_set charged, struct ast_binding_ref_expr_pair_list derives, struct slice_set shared, struct ctx *ctx, struct syntax_error *error);
bool shared_reads_computed(const struct expr *e);
struct shared_reads_reader_list shared_reads_reads(const struct expr *e);
// Follow dependencies from the clock to its readers once per expansion.
struct shared_reads_reader_set shared_reads_clock_readers(const struct ast_file *file);
// ---- contract/syntax/src/inline/vnext.rs -------------------------------------------------------

// An app root has no call site. A shared body temporarily expanded as a root still receives its
// inputs from its callers.
struct slice_expr_map vnext_root_defaults(bool app_root, struct ast_component *root, struct ctx *ctx);
// Expand calls excluded by the site filter even if another call shares the target. A body with a
// slot must keep its yields for the caller.
struct slice_instance_list_map_syntax_error_list_pair vnext_inline_non_compiled_body_uses(struct ast_file *called, struct slice_set compiled, bool (*sites)(void *context, struct slice, struct syntax_span, bool), void *context, struct bool_arms_expansion_pair flags);
// The nearest element determines whether a retained call needs a popover variant.
bool vnext_is_popover(struct ast_attr_list attrs);
// Inline an element. The stack holds this frame under every view site below it, so the work
// before and after its children is in functions of its own.
bool vnext_inline_element(struct slice tag, struct expr_list positional, struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span span, struct subst_expr *subst, struct ctx *ctx, struct ast_node_list *out, struct syntax_error *error);
struct element_attrs vnext_element_attrs(struct ast_attr_list attrs, bool check_panel, struct subst_expr *subst);
// Inline a default `children` or named `@slot` fill in its own stack frame so `inline_nodes`
// stays well within the 2 MiB debug stack budget.
bool vnext_inline_fill(struct slice_option slot_name, struct syntax_span span, struct ctx *ctx, struct ast_node_list *out, struct syntax_error *error);
bool vnext_inline_compiled_use(struct slice name, struct ast_attr_list args, struct ast_node_list children, struct syntax_span span, struct subst_expr *subst, struct ctx *ctx, struct ast_node_list *out, struct syntax_error *error);
bool vnext_inline_let(struct slice name, const struct expr *value, struct ast_node_list body, struct syntax_span span, struct subst_expr *subst, struct ctx *ctx, struct ast_node_list *out, struct syntax_error *error);
bool vnext_inline_with_style(struct ast_attr_list attrs, struct ast_node_list body, struct syntax_span span, struct subst_expr *subst, struct ctx *ctx, struct ast_node_list *out, struct syntax_error *error);
bool vnext_inline_section(struct slice name, struct ast_attr_list attrs, const struct expr *when, struct ast_node_list body, struct syntax_span span, struct subst_expr *subst, struct ctx *ctx, struct ast_node_list *out, struct syntax_error *error);
bool vnext_inline_match_arms(const struct expr *subject, const struct outcome_subject *outcome, struct view_match_arm_list arms, struct syntax_span span, struct subst_expr *subst, struct ctx *ctx, struct ast_node_list *out, struct syntax_error *error);
// Whether `nodes` can mount a component instance: a use, or a fill whose nodes the caller gives
// and which may hold one. Nothing under an arm without either reads the arm's gate.
bool vnext_mounts(struct ast_node_list nodes);
// The fresh name of a loop's or a `match` arm's binder. One that shadows a name of its view
// differs from it, since a state can take the outer `let` with it (`super::use_node`).
struct slice vnext_view_binder(struct slice name, struct slice_slice_map map, uint32_t n);
struct ast_node vnext_rename_match_arms(uint32_t tag, const struct expr *subject, const struct outcome_subject *outcome, struct view_match_arm_list arms, struct syntax_span span, struct slice_slice_map map, uint32_t n, struct slice_set discarded_slots);
struct ast_node vnext_rename_let(struct slice name, const struct expr *value, struct ast_node_list body, struct syntax_span span, struct slice_slice_map map, uint32_t n, struct slice_set discarded_slots);
struct ast_node vnext_rename_with_style(struct ast_attr_list attrs, struct ast_node_list body, struct syntax_span span, struct slice_slice_map map, uint32_t n, struct slice_set discarded_slots);
struct ast_node vnext_rename_section(struct slice name, struct ast_attr_list attrs, const struct expr *when, struct ast_node_list body, struct syntax_span span, struct slice_slice_map map, uint32_t n, struct slice_set discarded_slots);
// ---- contract/syntax/src/lex_raw.rs ------------------------------------------------------------

// Skip spacing and comments when locating adjacent syntax for edits.
bool raw_token_is_trivia(struct raw_token self);
// Exact source slice covered by this raw token.
struct slice raw_token_text(struct raw_token self, struct slice src);
// Scan `src` completely into byte-contiguous `RawToken`s (`concat == src`).
struct raw_token_list lex_raw_scan_raw(struct slice src);
// Split a `RawKind::UnitNumber` slice into `(number_text, unit_static)`.
struct slice_slice_pair_option lex_raw_split_unit_number(struct slice slice);
struct size_option lex_raw_vendor_attr_len(struct slice src, size_t pos);
// ---- contract/syntax/src/lexer.rs --------------------------------------------------------------

// Tokenize `src`, starting line numbers at `first_line`.
bool lexer_lexer_tokenize(struct slice src, uint32_t first_line, struct lexer_token_list *out, struct lex_error *error);
// Tokenize `src`, returning both the parser tokens and the underlying lossless raw tokens.
struct lexer_token_list_raw_token_list_lex_error_list_triple lexer_lexer_tokenize_with_raw(struct slice src, struct syntax_span origin);
// Tokens and every line's refusal.
struct lexer_token_list_lex_error_list_pair lexer_lexer_tokenize_recovering(struct slice src, struct syntax_span origin);
struct lexer_token_list_lex_error_list_pair lexer_lexer_from_raw(struct slice src, struct raw_token_list raw, struct syntax_span origin);
bool lexer_lexer_parse_number_literal(struct slice text, struct syntax_span span, struct lexer_token_list out, double *result, struct lex_error *error);
bool lexer_lexer_string(struct slice text, size_t start, uint32_t quote, struct syntax_span span, struct slice_size_pair *out, struct lex_error *error);
void lexer_pop_delim(struct delim_list *delims, enum delim target);
// The character the escape at the start of `rest` (the text after a `\`) stands for, and the
// bytes it takes, in a `"…"` string and a template's text alike: `\n`, `\t`, `\"`, `\\`, `` \`
// ``, `\$` (so `\${` is literal), and `\u{…}`, one to six hex digits naming a Unicode scalar
// value, as JavaScript and Swift write it (and JavaScript's four-digit `\u2011`). `Err` is the
// refusal's message.
bool lexer_escape(struct slice rest, struct scalar_size_pair *out, struct slice *error);
// The byte offset of the backtick closing a template literal. Nested `${…}` expressions may
// themselves contain strings, braces, or templates.
struct size_option lexer_template_literal_end(struct slice text, size_t start);
// The byte offset of the `}` matching an expression immediately after `${`. Braces in strings and
// nested template literals do not close it.
struct size_option lexer_template_expr_end(struct slice text);
size_t lexer_char_len(struct slice text, size_t pos);
// ---- contract/syntax/src/lib.rs ----------------------------------------------------------------

// A range at explicit token coordinates without an authored expression extent.
struct syntax_span syntax_span_at(uint32_t line, uint32_t col, uint32_t end_col, uint32_t source_id);
// An empty position in a standalone source.
struct syntax_span syntax_span_point(uint32_t line, uint32_t col);
// This token's diagnostic coordinates, without an expression extent.
struct syntax_span syntax_span_token(struct syntax_span self);
struct u32_u32_u32_u32_tuple syntax_span_coordinates(struct syntax_span self);
bool syntax_span_equal(struct syntax_span self, struct syntax_span other);
int syntax_span_compare(struct syntax_span self, struct syntax_span other);
void syntax_span_put(struct builder *b, struct syntax_span self);
static inline struct slice syntax_span_text(struct syntax_span self) {
    struct builder b = {};
    syntax_span_put(&b, self);
    return built(&b);
}
// The commands a host answers (LLP 1005 §3): every name an action body may call. The web host's
// `command` op, the Apple session's queue, and the Linux presenter's `run_commands` match these
// by name; any other name would reach them and be refused there, silently to the author, so the
// type pass refuses it. It lives here, not in the type pass, because expansion reads it too: a
// statement naming one is the command, never a call; one whose component also has an action,
// `action` prop or inject of that name, its own action included, is refused as ambiguous (LLP
// 1089 D1, `syntax-call-ambiguous`).
extern const struct slice_list HOST_COMMANDS;
// The name at `index` (0 for the first) of `name`, `name2`, `name3`, … without the names that are
// `taken`.
struct slice syntax_free_names(struct slice name, size_t index, bool (*taken)(void *context, struct slice), void *context);
void type_expr_put(struct builder *b, const struct type_expr *self);
static inline struct slice type_expr_text(const struct type_expr *self) {
    struct builder b = {};
    type_expr_put(&b, self);
    return built(&b);
}
// The event a handler's payload and record are typed by, on a node whose `ast::payload_control`
// is `control`: a text field's `selectionchange` and the `press` of a button in a field's
// selection menu can carry a `TextRange`, and an iframe's `navigate` is `framenavigate`, a
// `FrameNavigation` with no location (LLP 1020.002 D2). An image's `load` is `imageload`, which
// carries an `ImageLoadEvent`. Every other event is itself.
struct slice syntax_typed_event(struct slice event, struct slice_option control);
// The action of the handler `name=value`, and the condition that turns it on and off.
//
// `pan=(drawing ? none : move)` is `move` with `HandlerSwitch`. Every other handler is its own
// value (LLP 1215.003 D1).
struct expr_ref_handler_switch_option_pair syntax_switched_handler(struct slice name, const struct expr *value);
// ---- contract/syntax/src/media.rs --------------------------------------------------------------

// Whether `value` has no value while some media query is false.
bool media_unset(const struct expr *value);
// Put `under` where a false media query leaves `value` unset. An author's own `none` stays.
void media_over(struct expr *value, const struct expr *under);
// ---- contract/syntax/src/members.rs ------------------------------------------------------------

// Where a line written after `c`'s members so far stands.
struct splice splice_after(const struct ast_component *c);
struct slice_list members_members_outer_names(const struct members_members *self, bool actions);
// The names `c` declares in its body, each with whether it is callable.
struct slice_bool_syntax_span_triple_list members_declared(const struct ast_component *c);
// Insert `block`'s members into `host` where `at` says. Lines are spliced last first, so each
// `at`, counted among the host's own members, holds.
void members_splice(struct ast_component *host, struct splice at, struct ast_component block);
// ---- contract/syntax/src/migrate.rs ------------------------------------------------------------

struct migrate_edit migrate_edit_new(struct syntax_span start, struct syntax_span end, struct slice text);
// Byte-offset edits for every retired spelling found in `src` (`LLP 1223.003` D2).
struct size_size_slice_triple_list migrate_retired_edits(struct slice src);
// Whether a diagnostic names a retired spelling repaired by this migrator.
bool migrate_is_retired(struct slice id);
// ---- contract/syntax/src/normalize_vnext.rs ----------------------------------------------------

// Name prefix of a dialog's generated close action, preserved when a component is inlined.
#define BOUND_DIALOG_CLOSE TEXT("@__dialog_close_")
// Name prefix of the generated action that an assignment to a bound item calls.
#define BOUND_DIALOG_SET TEXT("@__present_")
// Synthesized root viewport resource that `@media` rows read (`LLP 1223.001` D2).
#define EXACT_RM_RESOURCE TEXT("@exact_rm")
// Synthesized shape for `@exact_rm`, with the fields its rows read (`LLP 1223.001` D2).
#define EXACT_RM_SHAPE TEXT("@ExactRM")
// Begins the name of the prop that carries a computed size from a call's style.
#define COMPUTED_SIZE TEXT("@size:")
// Marks a guarded width row until its owner's base rows are known.
#define WIDTH_PREFIX TEXT("@width ")
// Normalize all Contract vNext constructs on the merged program in place (`LLP 1223.001` D1).
bool normalize_vnext_normalize_merged(struct ast_file *file, struct syntax_error *error);
// Normalize a program that `select_platform` made. An arm that was left out can hold the element
// of a `localId`.
bool normalize_vnext_normalize_selected(struct ast_file *file, struct syntax_error *error);
bool normalize_vnext_normalize(struct ast_file *file, bool whole, struct syntax_error *error);
// Replace each call of a component's own fragment by its body.
bool normalize_vnext_expand_local_fragments(struct ast_file *file, struct syntax_error *error);
// `style=[...]`, whose name differs between an element and a call.
bool normalize_vnext_is_style_list(const struct ast_attr *attr);
void normalize_vnext_rewrite_expr_vocabs(struct expr *e, struct slice_enum_vocab_map vocabs);
void normalize_vnext_rewrite_stmts_vocabs(struct stmt_list *stmts, struct slice_enum_vocab_map vocabs);
void normalize_vnext_rewrite_nodes_vocabs(struct ast_node_list *nodes, struct slice_enum_vocab_map vocabs);
void normalize_vnext_rewrite_type_vocabs(struct type_expr *ty, struct slice_enum_vocab_map vocabs);
// Resolve inherited base rows before applying the parent's and child's media queries.
bool normalize_vnext_resolve_style_inheritance(struct ast_file *file, struct syntax_error *error);
// Styles and components with element queries that the app draws.
struct slice_set_slice_set_pair normalize_vnext_media_uses(const struct ast_file *file);
// Visit the nodes that the app draws, with the component of each, and name the components.
struct slice_set normalize_vnext_reached(const struct ast_file *file, void (*visit)(void *context, struct slice, const struct ast_node *), void *context);
bool normalize_vnext_fold_media(struct ast_file *file, struct syntax_error *error);
// Merge two attribute lists left-to-right (later overrides earlier by name).
struct ast_attr_list normalize_vnext_merge_attrs(struct ast_attr_list base, struct ast_attr_list overrides);
bool normalize_vnext_normalize_component(struct ast_component *c, const struct v_next_syntax *vnext, struct slice_style_decl_map styles, struct slice_slice_slice_type_expr_triple_map pairs, struct ast_shape_decl_list shapes, bool is_route, struct syntax_error *error);
// Expand component-local pure `fragment` invocations with cycle detection
// (`syntax-fragment-cycle`).
bool normalize_vnext_expand_fragments(struct ast_node_list nodes, struct slice_fragment_decl_ref_map frags, struct slice_list *stack, struct ast_node_list *out, struct syntax_error *error);
// Mark the `noop` that is the default of an `action` prop. Do it as the file is parsed: scoping
// gives a value of another file its own name, which can be `noop`.
void normalize_vnext_mark_noops(struct ast_file *file);
// `prop: action = noop` lets a use omit a callback. Declare an empty action in each component
// that omits one. This step can run again when a file gains a component.
void normalize_vnext_declare_noops(struct ast_file *file);
// ---- contract/syntax/src/normalize_vnext/bind.rs -----------------------------------------------

// Lower a binding in the component that owns the state, before expansion (LLP 1259.003).
bool bind_desugar_binds(struct ast_component *c, struct slice_slice_slice_type_expr_triple_map pairs, struct syntax_error *error);
bool bind_bindings_dialog(struct bind_bindings *self, struct ast_attr_list *attrs, size_t pos, struct syntax_error *error);
bool bind_bindings_expand(struct bind_bindings *self, struct ast_attr_list *attrs, size_t pos, struct slice prop, struct slice event, const struct type_expr *ty, struct syntax_error *error);
bool bind_bindings_scoped(struct bind_bindings *self, struct slice_list names, struct ast_node_list *body, struct syntax_error *error);
bool bind_bindings_nodes(struct bind_bindings *self, struct ast_node_list *nodes, struct syntax_error *error);
struct syntax_error bind_error(struct syntax_span span, struct slice message);
// ---- contract/syntax/src/normalize_vnext/outcome.rs --------------------------------------------

// Hoist gated resource `when cond` into the declaring component's `derives` (`__gate_<r>`)
// strictly on demand when `r` is observed via `Outcome` (`r.ok`, `r is Ok|Idle`, `match r`), then
// rewrite unshadowed `.ok`, `.err`, `is Variant`, and attach `OutcomeSubject` metadata.
// Pay-for-what-you-use (`P9`): gated resources without `Outcome` readers emit 0 extra derives.
void outcome_rewrite_component_outcomes(struct ast_component *c, struct ast_shape_decl_list shapes);
struct outcome_subject *outcome_subject_for(const struct expr *subject, struct outcome_ctx *ctx);
void outcome_rewrite_outcome_expr(struct expr *e, struct outcome_ctx *ctx);
struct expr outcome_lower_resource_outcome_is(struct slice name, const struct expr *gate, enum outcome_variant variant, struct syntax_span nspan, struct syntax_span sp);
struct expr outcome_lower_mutation_outcome_is(struct slice name, enum outcome_variant variant, struct syntax_span nspan, struct syntax_span sp);
struct expr outcome_resource_ok_cond(struct slice name, const struct expr *gate, struct syntax_span sp);
void outcome_rewrite_outcome_stmts(struct stmt_list *stmts, struct outcome_ctx *ctx);
void outcome_rewrite_outcome_nodes(struct ast_node_list *nodes, struct outcome_ctx *ctx);
// ---- contract/syntax/src/normalize_vnext/sizing.rs ---------------------------------------------

#define STYLE TEXT("style")
#define SIZING_CHOICE TEXT("@style:")
struct slice sizing_choice_prop(struct slice property);
// What an element declares for a size when no call chooses one.
const struct expr *sizing_unsized_value(const struct expr *value);
// Whether a size is chosen by a call: `value` compares a call's number.
bool sizing_is_choice(const struct expr *value);
struct slice sizing_computed_prop(struct slice property);
// Whether `prop` is a number that a call passes for its style.
bool sizing_is_number(struct slice prop);
// The value of a size that a call leaves alone, as `none` clears one.
#define UNSET TEXT("@unset")
bool sizing_is_unset(const struct expr *value);
// The rows of a call before its style. A choice without another arm falls back to them.
struct ast_attr_list sizing_unset_rows(struct syntax_span span);
bool sizing_is_sizing(const struct syntax_ast_param *prop);
// The components that calls may size, before `apply` replaces their prop. A `sizing` type that
// the file declares or imports keeps its own meaning.
struct ast_component_ref_list sizing_sized_components(const struct ast_file *file);
// Refuse a style named `style` in a program with a component that takes `style: sizing?`, where
// the name in a `style=[style]` is the size that a call passes.
bool sizing_check_style_name(struct ast_file_ref_list files, struct syntax_error *error);
// Replace every `style: sizing?` prop, and the styles that calls pass for it, by numbers.
bool sizing_apply(struct ast_file *file, struct slice_style_decl_map styles, struct syntax_error *error);
struct expr_list sizing_items(const struct expr *list);
bool sizing_is_style(const struct expr *item);
// Whether an element's or a call's `style=[...]` names the component's own `style`.
bool sizing_places(const struct ast_attr *attr);
// The attributes of a view's one outer element or call.
struct outer_ast_attr_list_mut_pair_option sizing_outer(struct ast_node_list *view);
// The sizes that lowering gives a control that declares none.
struct ast_attr_list sizing_tag_sizes(struct slice tag, struct ast_attr_list attrs, struct syntax_span span);
// Size the outer element from the calls and return the numbers that they pass. Lowering drops a
// number that the element does not read.
bool sizing_site_place(struct sizing_site *self, struct ast_node_list *view, const struct sizing_calls *calls, struct slice_list *out, struct syntax_error *error);
// `values[by - first]`, through comparisons as deep as the logarithm of their number.
struct expr sizing_choose(const struct expr *by, struct expr_list values, size_t first, struct syntax_span span);
bool sizing_each_call(struct ast_node_list *nodes, bool (*visit)(void *context, struct slice, struct ast_attr_list *, struct syntax_error *error), void *context, struct syntax_error *error);
// Leave the sizes of every call in `view` out of the app.
bool sizing_drop_numbers(struct ast_node_list *view, struct syntax_error *error);
// Replace the style of every call to a sized component by numbers.
bool sizing_style_calls(struct ast_node_list *view, struct slice_sizing_calls_map *sized, struct slice_style_decl_map styles, struct syntax_error *error);
// Pass the rows of a call's style to `name`.
bool sizing_pass(struct slice name, struct slice_sizing_calls_map *sized, struct ast_attr_list *args, struct ast_attr_list rows, struct syntax_span span, struct syntax_error *error);
// `-2`, which the parser keeps as a negation.
struct f64_option sizing_negative(const struct expr *value);
bool sizing_fits(const struct expr *value, const struct type_expr *ty);
// The literal that a call passes for a parameter of its type. Another argument stays bound to the
// parameter, for the type checker.
const struct expr *sizing_literal_argument(const struct expr *bound);
// The number of `value`'s choice, and the computed value if a branch has one. `None` is a value
// that the property cannot take from a call.
struct expr_expr_option_pair_option choices_choose(struct choices *self, const struct expr *value);
// ---- contract/syntax/src/normalize_vnext/view.rs -----------------------------------------------

// Attributes that write several rows, and CSS shorthands that write one.
extern const struct slice_list STYLE_SHORTHANDS;
// Props of an element that a style can hold. They have no absent value.
extern const struct slice_list STYLE_PROPS;
// Whether a class's `row` holds in the arm of a conditional style that omits it: a literal of a
// property that no other attribute writes, in a form that every element takes in a condition.
bool view_outlives_condition(const struct ast_attr *row);
// The class rows that can hold where a conditional style omits a property. There are none unless
// the class is one style without states or shorthands, and none on a module tag, whose attributes
// can be props of its view.
struct ast_attr_list view_rows_to_keep(struct slice tag, struct ast_attr_list attrs, struct slice_style_decl_map styles);
// Normalize view nodes: drop `Node::Empty`, validate `Node::WithStyle`, expand `style=[...]`, and
// lower `list` `@section`s.
bool view_normalize_view_nodes(struct ast_node_list nodes, struct slice_style_decl_map styles, struct ast_node_list *out, struct syntax_error *error);
bool view_normalize(struct ast_node_list *nodes, struct slice_style_decl_map styles, struct syntax_error *error);
bool view_resolve_style_item(const struct expr *expr, struct ast_attr_list prior, struct ast_attr_list kept, struct slice_style_decl_map styles, struct ast_attr_list *out, struct syntax_error *error);
void view_wrap_let_in_expr(struct expr *expr, struct slice name, const struct expr *val, struct syntax_span span);
bool view_expr_mentions_free(const struct expr *expr, struct slice target);
enum : size_t { VIEW_EMPTY = 1 };
enum : size_t { VIEW_HEADER = 2 };
// Honest `list` `@section` lowering (`LLP 1223.001` D3).
//
// The bodies are normalized from this frame, which holds only the sections. Splitting returns
// before the descent and joining starts after it, so their temporaries do not occupy the stack
// once per nested list.
bool view_lower_list_sections(struct ast_attr_list list_attrs, struct ast_node_list children, struct syntax_span span, uint32_t instance, struct slice_style_decl_map styles, struct ast_node *out, struct syntax_error *error);
// ---- contract/syntax/src/notfound.rs -----------------------------------------------------------

// Whether the compiler writes the `notfound` route and its screen for this app: it declares
// `routes` with no `notfound` line, and its view opens on a navigation root (the first node, an
// element with a `navigationKey`, which every host finds the routes under) that draws a route per
// stack entry (an `for` over a stack, `for e in stack(nav)` or `t.stack`). An app that writes
// `notfound` draws its own, and one with no navigation root has no screen to draw one in. The
// first tab's root route has no parameter, so the way to it is a location (`root_pattern`).
bool notfound_implicit_notfound(const struct ast_file *file);
// Whether the app declares a `notfound` line without a component and draws nothing for it: every
// `if` in each of its route `for`s asks for a route, and no component names this one. The
// compiler then draws the screen of `implicit_notfound` for the app's own route. `view` is the
// root's, with its `outlet` expanded.
bool notfound_undrawn_notfound(const struct ast_file *file, struct ast_node_list view);
// The root component's view with every route `for` of the navigation root wrapped (see
// `implicit_notfound`).
struct ast_node_list_option notfound_implicit_notfound_view(const struct routes_decl *routes, struct ast_node_list view);
// Wrap each route `for` in `nodes`; whether any was.
bool notfound_wrap(struct ast_node_list *nodes, const struct routes_decl *routes);
// The screen for the entry bound to `entry`: an `if` with no `else` yet. "Go Home" is a link to
// the first screen, so it works where the page is a document (a server's not-found page) and goes
// where any link to a route goes (the root's `navigate`, else the router's own `go`). Read as
// Contract, as an author would write it, and given the `routes` line's position. The link's
// `href` is set after the parse, as a value: the pattern is the author's text, which a quote in
// it would otherwise end.
struct ast_node_option notfound_screen(const struct routes_decl *routes, struct slice entry);
// ---- contract/syntax/src/params.rs -------------------------------------------------------------

// The attributes a param admits (D15).
extern const struct slice_list ATTRIBUTES;
// The attribute `name`'s value, when written.
const struct param_value *component_param_attr(const struct component_param *self, struct slice name);
// The value as text: a number as Contract writes it.
struct slice param_value_text(const struct param_value *self);
// ---- contract/syntax/src/parser.rs -------------------------------------------------------------

// How to write an element whose attributes take several lines, for a `:` after the last one.
#define ATTRIBUTE_LINES TEXT("an element's `:` ends its own first line. After attributes on lines of their own, write its children on the next lines, indented like those attributes, with no `:` between")
struct syntax_error syntax_error_from_lex_error(struct lex_error e);
// Parse one file.
bool parser_parse(struct slice src, struct ast_file *out, struct syntax_error *error);
// Parse a file with the loader's source identity on every token and error.
bool parser_parse_source(struct slice src, uint32_t source_id, struct ast_file *out, struct syntax_error *error);
// Parse a file and report every refusal: each line that does not lex, else each top-level
// declaration that does not parse — a refused declaration is skipped to the next line that starts
// in the first column, and parsing goes on from there — and within a component each member that
// does not parse.
bool parser_parse_source_all(struct slice src, uint32_t source_id, struct ast_file *out, struct syntax_error_list *error);
// `parse_source_all`, keeping what parsed beside the refusals.
bool parser_parse_source_partial(struct slice src, uint32_t source_id, struct ast_file *out, struct partial *error);
// `parse_source_partial` without running cross-file post-merge vNext normalization (`LLP
// 1223.001` D1: multi-file `sources.rs` runs `crate::normalize_merged` after `scope::rescope`).
bool parser_parse_source_partial_raw(struct slice src, uint32_t source_id, struct ast_file *out, struct partial *error);
bool parser_duplicate(struct slice what, struct slice name, struct syntax_span span, struct syntax_span first, struct syntax_error *error);
bool parser_named_ident(struct parser *self, struct syntax_span owner, struct slice *out, struct syntax_error *error);
bool parser_source_ident(struct parser *self, struct syntax_span owner, struct slice *out, struct syntax_error *error);
const struct lexer_token *parser_peek(const struct parser *self);
const struct token_kind *parser_peek_kind(const struct parser *self);
const struct token_kind *parser_peek2(const struct parser *self);
bool parser_is_content(const struct lexer_token *token);
void parser_refresh_last_content(struct parser *self);
struct syntax_span parser_bump(struct parser *self);
struct lexer_token parser_next(struct parser *self);
bool parser_at_ident(const struct parser *self, struct slice word);
bool parser_at_punct(const struct parser *self, struct slice p);
bool parser_eat_punct(struct parser *self, struct slice p);
bool parser_err(const struct parser *self, struct slice id, struct slice message, struct syntax_error *error);
bool parser_expect_punct(struct parser *self, struct slice p, struct syntax_span *out, struct syntax_error *error);
bool parser_expect_word(struct parser *self, struct slice w, struct syntax_span *out, struct syntax_error *error);
bool parser_newline(struct parser *self, struct syntax_error *error);
// Consume `Indent`, run `body` until the matching `Dedent`.
bool parser_block(struct parser *self, bool (*item)(void *context, struct parser *, struct syntax_error *error), void *context, struct syntax_error *error);
bool parser_block_rest(struct parser *self, bool (*item)(void *context, struct parser *, struct syntax_error *error), void *context, struct syntax_error *error);
bool parser_block_more(struct parser *self);
bool parser_required_block(struct parser *self, struct syntax_span span, struct slice construct, bool (*item)(void *context, struct parser *, struct syntax_error *error), void *context, struct syntax_error *error);
bool parser_file_all(struct parser *self, struct ast_file *out, struct partial *error);
bool parser_file_all_raw(struct parser *self, struct ast_file *out, struct partial *error);
// The file's declarations. With `recover`, a refused declaration is recorded and parsing resumes
// at the next line starting in column 1, and a refused component member at the next member.
bool parser_declarations(struct parser *self, bool recover, bool normalize, struct ast_file *out, struct partial *error);
struct partial parser_partial(struct parser *self, struct ast_file_option file, struct syntax_error_list errors);
// What the declaration refused at token `start` named: a `use` line's names, else the word after
// its keyword (`component Card`, `fn total`).
void parser_refused(struct parser *self, size_t start, const struct ast_file *file);
// Past a refused declaration: to the next token that begins a line in the first column, where
// every declaration begins (possibly the token the refusal stopped at), or the end.
void parser_skip_to_declaration(struct parser *self);
// One top-level declaration into `file`; `false` at the end.
bool parser_declaration(struct parser *self, struct ast_file *file, bool *out, struct syntax_error *error);
// One line of `attr=literal` pairs, through its newline: a `style`'s (several to a line, each
// name once) or a keyframe's.
bool parser_literal_line(struct parser *self, struct slice owner, struct ast_attr_list *out, struct syntax_error *error);
bool parser_action(struct parser *self, struct slice comp_name, struct ast_action *out, struct syntax_error *error);
bool parser_stmt(struct parser *self, struct syntax_span action, struct stmt *out, struct syntax_error *error);
bool parser_enter_view_site(struct parser *self, struct syntax_error *error);
bool parser_node(struct parser *self, struct ast_node_list *out, struct syntax_error *error);
bool parser_node_inner(struct parser *self, struct ast_node_list *out, struct syntax_error *error);
struct slice parser_describe(const struct token_kind *k);
// ---- contract/syntax/src/parser/anatomy.rs -----------------------------------------------------

// `parts` and its block of parts.
bool parser_parts_section(struct parser *self, struct part_decl_list *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/attrs.rs -------------------------------------------------------

// Whether the line begins `name=`: an element's continued attributes.
bool parser_at_continuation(const struct parser *self);
// One line of an element: `attr=expr` pairs and, on the element's own line, positional
// expressions.
bool parser_attr_line(struct parser *self, struct expr_list *positional, struct ast_attr_list *attrs, bool continuation, struct slice_syntax_span_pair_option element, struct syntax_error *error);
// An attribute's value. A negation of a lone number, as the whole value, is the negative literal
// (`min=-40`, `margin-top=-8`, `step=-0.5`, `min=-1e300`; the formatter's `- 1` is the same), the
// number it is, as the positive one is: every place that reads a literal number reads it, it is a
// constant in the plan, and `margin-top=-8px` is the unquoted length it is. Anything else is the
// expression it was: `a - b`, `-x`, `-(1 + 2)`, `-8 + a`. A `-exact-` name is no `-`: the lexer
// makes one token of it where it is an attribute's name, and a string holds it anywhere else.
bool parser_attr_value(struct parser *self, struct expr *out, struct syntax_error *error);
// `width=10px` lexes as the number `10` and then a name `px` written against it: say it is a
// string rather than let `px` be an unknown name.
bool parser_unquoted_unit(const struct parser *self, struct slice attr, const struct expr *value, struct syntax_error *error);
// The values of `commitTextRange(range=…, replacement=…)`, in that order.
bool parser_range_args(const struct parser *self, struct expr_list args, struct syntax_span span, struct expr_list *out, struct syntax_error *error);
bool parser_call_args(struct parser *self, struct expr_list *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/blocks.rs ------------------------------------------------------

void cst_sink_record(struct cst_sink *self, uint32_t start_raw, uint32_t end_raw, enum syntax_kind kind);
// Open a CST marker at the next non-synthetic raw token index.
struct cst_mark_option parser_mark(const struct parser *self);
// Close a CST marker at the end of the most recently consumed raw token.
void parser_finish(struct parser *self, struct cst_mark_option mark, enum syntax_kind kind);
// Sequential names survive line and column shifts during formatting (LLP 1223.000).
struct slice parser_fresh_opt_var(struct parser *self);
// Consume zero or more physical `Newline` tokens.
void parser_skip_newlines(struct parser *self);
// Execute `f` while isolating every AST side-table mutation (`names`, `holes`,
// `expression_ranges`, `free`, `retired`, `edits`, `methods`, `recovered`, `hidden`, `opt_seq`),
// keeping `self.cst` active so disabled slashdash items format losslessly (`LLP 1223.000` D3).
bool parser_discarding_bool(struct parser *self, bool (*f)(void *context, struct parser *, bool *out, struct syntax_error *error), void *context, bool *out, struct syntax_error *error);
// Execute `f` while isolating every AST side-table mutation (`names`, `holes`,
// `expression_ranges`, `free`, `retired`, `edits`, `methods`, `recovered`, `hidden`, `opt_seq`),
// keeping `self.cst` active so disabled slashdash items format losslessly (`LLP 1223.000` D3).
bool parser_discarding_ast_attr_list(struct parser *self, bool (*f)(void *context, struct parser *, struct ast_attr_list *out, struct syntax_error *error), void *context, struct ast_attr_list *out, struct syntax_error *error);
// Execute `f` while isolating every AST side-table mutation (`names`, `holes`,
// `expression_ranges`, `free`, `retired`, `edits`, `methods`, `recovered`, `hidden`, `opt_seq`),
// keeping `self.cst` active so disabled slashdash items format losslessly (`LLP 1223.000` D3).
bool parser_discarding_ast_node_list(struct parser *self, bool (*f)(void *context, struct parser *, struct ast_node_list *out, struct syntax_error *error), void *context, struct ast_node_list *out, struct syntax_error *error);
// Execute `f` while isolating every AST side-table mutation (`names`, `holes`,
// `expression_ranges`, `free`, `retired`, `edits`, `methods`, `recovered`, `hidden`, `opt_seq`),
// keeping `self.cst` active so disabled slashdash items format losslessly (`LLP 1223.000` D3).
bool parser_discarding_ast_binding(struct parser *self, bool (*f)(void *context, struct parser *, struct ast_binding *out, struct syntax_error *error), void *context, struct ast_binding *out, struct syntax_error *error);
// Execute `f` while isolating every AST side-table mutation (`names`, `holes`,
// `expression_ranges`, `free`, `retired`, `edits`, `methods`, `recovered`, `hidden`, `opt_seq`),
// keeping `self.cst` active so disabled slashdash items format losslessly (`LLP 1223.000` D3).
bool parser_discarding_syntax_ast_param(struct parser *self, bool (*f)(void *context, struct parser *, struct syntax_ast_param *out, struct syntax_error *error), void *context, struct syntax_ast_param *out, struct syntax_error *error);
// Execute `f` while isolating every AST side-table mutation (`names`, `holes`,
// `expression_ranges`, `free`, `retired`, `edits`, `methods`, `recovered`, `hidden`, `opt_seq`),
// keeping `self.cst` active so disabled slashdash items format losslessly (`LLP 1223.000` D3).
bool parser_discarding_source_line(struct parser *self, bool (*f)(void *context, struct parser *, struct source_line *out, struct syntax_error *error), void *context, struct source_line *out, struct syntax_error *error);
// Execute `f` while isolating every AST side-table mutation (`names`, `holes`,
// `expression_ranges`, `free`, `retired`, `edits`, `methods`, `recovered`, `hidden`, `opt_seq`),
// keeping `self.cst` active so disabled slashdash items format losslessly (`LLP 1223.000` D3).
bool parser_discarding_stmt(struct parser *self, bool (*f)(void *context, struct parser *, struct stmt *out, struct syntax_error *error), void *context, struct stmt *out, struct syntax_error *error);
// Execute `f` while isolating every AST side-table mutation (`names`, `holes`,
// `expression_ranges`, `free`, `retired`, `edits`, `methods`, `recovered`, `hidden`, `opt_seq`),
// keeping `self.cst` active so disabled slashdash items format losslessly (`LLP 1223.000` D3).
bool parser_discarding_variant_decl(struct parser *self, bool (*f)(void *context, struct parser *, struct variant_decl *out, struct syntax_error *error), void *context, struct variant_decl *out, struct syntax_error *error);
// Execute `f` while isolating every AST side-table mutation (`names`, `holes`,
// `expression_ranges`, `free`, `retired`, `edits`, `methods`, `recovered`, `hidden`, `opt_seq`),
// keeping `self.cst` active so disabled slashdash items format losslessly (`LLP 1223.000` D3).
bool parser_discarding_expr(struct parser *self, bool (*f)(void *context, struct parser *, struct expr *out, struct syntax_error *error), void *context, struct expr *out, struct syntax_error *error);
// Execute `f` while isolating every AST side-table mutation (`names`, `holes`,
// `expression_ranges`, `free`, `retired`, `edits`, `methods`, `recovered`, `hidden`, `opt_seq`),
// keeping `self.cst` active so disabled slashdash items format losslessly (`LLP 1223.000` D3).
bool parser_discarding_assert_step(struct parser *self, bool (*f)(void *context, struct parser *, struct assert_step *out, struct syntax_error *error), void *context, struct assert_step *out, struct syntax_error *error);
// Execute `f` while isolating every AST side-table mutation (`names`, `holes`,
// `expression_ranges`, `free`, `retired`, `edits`, `methods`, `recovered`, `hidden`, `opt_seq`),
// keeping `self.cst` active so disabled slashdash items format losslessly (`LLP 1223.000` D3).
bool parser_discarding_routes_line(struct parser *self, bool (*f)(void *context, struct parser *, struct routes_line *out, struct syntax_error *error), void *context, struct routes_line *out, struct syntax_error *error);
// Execute `f` while isolating every AST side-table mutation (`names`, `holes`,
// `expression_ranges`, `free`, `retired`, `edits`, `methods`, `recovered`, `hidden`, `opt_seq`),
// keeping `self.cst` active so disabled slashdash items format losslessly (`LLP 1223.000` D3).
bool parser_discarding_unit(struct parser *self, bool (*f)(void *context, struct parser *, struct syntax_error *error), void *context, struct syntax_error *error);
// Execute `f` while isolating every AST side-table mutation (`names`, `holes`,
// `expression_ranges`, `free`, `retired`, `edits`, `methods`, `recovered`, `hidden`, `opt_seq`),
// keeping `self.cst` active so disabled slashdash items format losslessly (`LLP 1223.000` D3).
bool parser_discarding_match_pattern_stmt_list_syntax_span_triple(struct parser *self, bool (*f)(void *context, struct parser *, struct match_pattern_stmt_list_syntax_span_triple *out, struct syntax_error *error), void *context, struct match_pattern_stmt_list_syntax_span_triple *out, struct syntax_error *error);
// Execute `f` while isolating every AST side-table mutation (`names`, `holes`,
// `expression_ranges`, `free`, `retired`, `edits`, `methods`, `recovered`, `hidden`, `opt_seq`),
// keeping `self.cst` active so disabled slashdash items format losslessly (`LLP 1223.000` D3).
bool parser_discarding_match_pattern_expr_syntax_span_triple(struct parser *self, bool (*f)(void *context, struct parser *, struct match_pattern_expr_syntax_span_triple *out, struct syntax_error *error), void *context, struct match_pattern_expr_syntax_span_triple *out, struct syntax_error *error);
// Parse an indented Slate block (`:` followed by newline + indented items), refusing retired
// Option B `{ ... }` block delimiters (`LLP 1248` D1, `P17`, `W5`).
bool parser_block_or_brace(struct parser *self, bool (*item)(void *context, struct parser *, struct syntax_error *error), void *context, struct syntax_error *error);
// Like `Self::block_or_brace`, requiring at least one non-slashdashed item.
bool parser_required_block_or_brace(struct parser *self, struct syntax_span span, struct slice construct, bool (*item)(void *context, struct parser *, struct syntax_error *error), void *context, struct syntax_error *error);
// Consume an optional line terminator: inside `{ ... }` blocks, `Newline`, `;`, or upcoming `}`
// all terminate an item cleanly; in indent mode, requires `Newline`.
bool parser_item_end(struct parser *self, struct syntax_error *error);
// Parse action `if` / `else if` / `else` supporting both Option A′ indent and Option B `{ ... }`.
bool parser_stmt_if(struct parser *self, struct syntax_span action, struct stmt *out, struct syntax_error *error);
// Parse action `match`: an option's cases to `Stmt::Match`, any others to `Stmt::MatchArms` (`LLP
// 1223.001` D1/D6).
bool parser_stmt_match(struct parser *self, struct syntax_span action, struct stmt *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/collections.rs -------------------------------------------------

#define COLLECTIONS_PAIR TEXT(",")
extern const struct slice TUPLE;
extern const struct slice_option_bool_pair_list ORDER_DIRECTIONS;
struct expr_option parser_implicit_collection_key(struct parser *self, const struct expr *list, struct slice item, struct syntax_span span);
bool parser_at_write(const struct parser *self);
struct syntax_error parser_view_write_error(const struct parser *self, struct syntax_error error, struct slice_syntax_span_pair_option element, size_t start, bool first);
bool parser_collection_write(struct parser *self, struct syntax_span action, struct stmt *out, struct syntax_error *error);
bool parser_collection(struct parser *self, struct slice_option_bool_pair_list directions, struct syntax_error *error);
bool collections_bad(struct slice id, struct slice message, struct syntax_span span, struct syntax_error *error);
struct collection_op_option collections_point_operation(struct slice name);
// ---- contract/syntax/src/parser/color_profile.rs -----------------------------------------------

// Parses one declaration into the file, refusing a repeated name.
bool parser_color_profile(struct parser *self, struct ast_file *file, struct syntax_error *error);
// ---- contract/syntax/src/parser/component.rs ---------------------------------------------------

bool parser_component(struct parser *self, struct ast_component *out, struct syntax_error *error);
// A members file's `members Name` block (LLP 1091.002 D2): a component's body holding members
// only.
bool parser_members_block(struct parser *self, struct ast_component *out, struct syntax_error *error);
// One member of a component's body, added to `c`.
bool parser_member(struct parser *self, struct ast_component *c, struct slice w, struct syntax_error *error);
// Past a refused member that began at token `start`: to the next token that begins a line at the
// member's own depth, or to the `Dedent` that closes the component, never before where the
// refusal stopped.
void parser_skip_member(struct parser *self, size_t start);
// ---- contract/syntax/src/parser/decls.rs -------------------------------------------------------

// `mutation NAME as shape T [queue | parallel] [refreshes a, b] [then action] [on failed(e)]`.
// The clauses after the shape may continue on deeper-indented lines, in the same order (`then` on
// the next line was `syntax-expected-section`).
bool parser_mutation(struct parser *self, struct ast_action_list *actions, struct mutation_decl *out, struct syntax_error *error);
bool parser_resource(struct parser *self, struct resource_decl *out, struct syntax_error *error);
bool parser_resource_keep(struct parser *self, bool paginated, struct syntax_error *error);
bool parser_pages_for_error(const struct parser *self, struct syntax_error *error);
bool parser_resource_pages(struct parser *self, bool *continued, struct resource_pages *out, struct syntax_error *error);
// Whether the next clause is `word`, on this line or on a continued one: the first continued line
// opens an indented block (`continued` records it), each later one is a line of that block.
bool parser_clause_ahead(struct parser *self, struct slice word, bool *continued);
bool parser_task(struct parser *self, struct task *out, struct syntax_error *error);
// A written type. Its nesting is bounded so a deep one is refused before it builds a tree every
// later pass would walk.
bool parser_type_expr(struct parser *self, struct type_expr *out, struct syntax_error *error);
struct syntax_error decls_too_deep(struct syntax_span span);
// ---- contract/syntax/src/parser/decorations.rs -------------------------------------------------

bool parser_decoration(struct parser *self, struct style_decl *out, struct syntax_error *error);
// `atom <name> link="scheme:" | link="relative" | prefix="@"`, with an optional `role` and style,
// then optionally an indented block of more rows and the `:hover` and `:checked` state parts (LLP
// 1045.000 D3); which rows it takes is the lowerer's.
bool parser_atom(struct parser *self, struct style_decl *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/drag.rs --------------------------------------------------------

bool parser_offer_step(struct parser *self, struct slice target, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
bool parser_drag_step(struct parser *self, struct slice target, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/enums.rs -------------------------------------------------------

// `Id<Entity>`, `Id<Entity, string>`, or `Id<Entity, number>`.
bool parser_id_type(struct parser *self, struct syntax_span span, struct type_expr *out, struct syntax_error *error);
// `parseId<Entity[, string|number]>(expr)`.
bool parser_parse_id_expr(struct parser *self, struct syntax_span span, struct expr *out, struct syntax_error *error);
// One case of an indented `match`: `[case] pattern`, and where it starts.
bool parser_match_case(struct parser *self, struct syntax_span owner, struct match_pattern_syntax_span_pair *out, struct syntax_error *error);
// Parse `{ case <pattern> => expr, … }` after `{` has been consumed.
bool parser_braced_match_expr(struct parser *self, struct expr subject, size_t below, struct syntax_span span, struct expr *out, struct syntax_error *error);
// Tell an option's cases from the others. An option's two come in any order, and `_` stands for
// the one not written. `without_none` is the body where `none` may be left out.
bool parser_match_cases_ast_node_list(struct match_pattern_ast_node_list_syntax_span_triple_list written, struct ast_node_list_option without_none, struct syntax_span span, struct cases_ast_node_list *out, struct syntax_error *error);
// Tell an option's cases from the others. An option's two come in any order, and `_` stands for
// the one not written. `without_none` is the body where `none` may be left out.
bool parser_match_cases_stmt_list(struct match_pattern_stmt_list_syntax_span_triple_list written, struct stmt_list_option without_none, struct syntax_span span, struct cases_stmt_list *out, struct syntax_error *error);
// Tell an option's cases from the others. An option's two come in any order, and `_` stands for
// the one not written. `without_none` is the body where `none` may be left out.
bool parser_match_cases_expr(struct match_pattern_expr_syntax_span_triple_list written, struct expr_option without_none, struct syntax_span span, struct cases_expr *out, struct syntax_error *error);
// Build the same expression for braced and indented cases.
bool parser_match_value(struct expr subject, struct match_pattern_expr_syntax_span_triple_list written, struct syntax_span span, struct expr *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/expr.rs --------------------------------------------------------

enum : size_t { MAX_TREE_DEPTH = 100 };
void parser_record_expression(struct parser *self, size_t start, struct expr *expr);
bool parser_state_literal(struct parser *self, struct expr *out, struct syntax_error *error);
bool parser_expr(struct parser *self, struct expr *out, struct syntax_error *error);
// Record the depth of a node just built over children `below` deep, refusing it past the bound
// before anything deeper exists.
bool parser_built(struct parser *self, size_t below, struct syntax_span span, struct syntax_error *error);
bool parser_nest(struct parser *self, struct syntax_error *error);
bool parser_ternary(struct parser *self, struct expr *out, struct syntax_error *error);
bool parser_binary(struct parser *self, uint8_t min_prec, struct expr *out, struct syntax_error *error);
bool parser_unary(struct parser *self, struct expr *out, struct syntax_error *error);
bool parser_postfix(struct parser *self, struct expr *out, struct syntax_error *error);
bool parser_refuse_update_operator(const struct parser *self, struct syntax_error *error);
bool parser_primary(struct parser *self, struct expr *out, struct syntax_error *error);
bool parser_primary_ident(struct parser *self, struct slice word, struct syntax_span span, struct expr *out, struct syntax_error *error);
// Whether an arrow function starts here: `x =>`, `() =>`, `(x) =>` or `(x, i) =>` (LLP 1017.003
// D1).
bool parser_arrow_ahead(const struct parser *self);
bool parser_arrow_params(struct parser *self, struct slice_syntax_span_pair_list *out, struct syntax_error *error);
// An arrow function: its parameters, `=>`, and one expression.
bool parser_arrow(struct parser *self, struct expr *out, struct syntax_error *error);
bool parser_template(struct parser *self, struct slice raw, struct syntax_span span, struct expr *out, struct syntax_error *error);
struct syntax_error expr_expected_expression(const struct token_kind *kind, struct syntax_span span);
// ---- contract/syntax/src/parser/fault_steps.rs -------------------------------------------------

bool parser_fault_step(struct parser *self, struct slice word, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
// `emit "testId" event [with JSON]`, after `emit`. A deferred one ends with its name.
bool parser_emit_step(struct parser *self, bool defer, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
// `defer` and `release`, for a view's event and for the replies to a mutation, to HTTP requests
// or to calls.
bool parser_defer_step(struct parser *self, struct slice word, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/json.rs --------------------------------------------------------

// The longest reply that a test can write. A test of a full list needs all its rows.
enum : size_t { MAX_REPLY = 8388608 };
bool parser_fetch_filter(struct parser *self, struct slice word, struct slice_slice_option_pair *out, struct syntax_error *error);
bool parser_expect_fetch(struct parser *self, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
bool parser_answer_events(struct parser *self, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
bool parser_answer_fetch(struct parser *self, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
// A JSON value from its tokens, as JSON text. Its brackets may span lines. `expected` keeps a
// number as written.
bool parser_json_value(struct parser *self, bool expected, struct slice *out, struct syntax_error *error);
// A string as JSON writes it.
struct slice json_string(struct slice s);
// ---- contract/syntax/src/parser/keyframes.rs ---------------------------------------------------

bool parser_keyframes_decl(struct parser *self, struct keyframes_decl *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/layout_step.rs -------------------------------------------------

// A testId in quotes, or the bare name of a remembered box.
bool parser_layout_box(struct parser *self, struct layout_box *out, struct syntax_error *error);
// After `remember layout`, read the node and the name.
bool parser_remember_layout(struct parser *self, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
// After `expect layout`, read the box, comparison and optional tolerance.
bool parser_expect_layout(struct parser *self, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
// `await keyboard overlap` or `await keyboard no overlap`.
bool parser_await_step(struct parser *self, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
// Each remembered box has one name, and a check names only a box remembered before it.
bool layout_step_check(struct test_steps_step_list steps, struct syntax_error *error);
bool layout_step_known(const struct layout_box *target, struct slice_syntax_span_map saved, struct syntax_span span, struct syntax_error *error);
// ---- contract/syntax/src/parser/media_session.rs -----------------------------------------------

// What `tap … mediasession` names: the platform's play and pause, then the six actions an element
// offers by binding them.
extern const struct slice_list MEDIA_SESSION_ACTIONS;
// The fields `expect mediasession FIELD ==` reads.
extern const struct slice_list MEDIA_SESSION_FIELDS;
// After `tap "target"`, at `mediasession`: the action, then its seconds: required for `seekto`
// (the `seekTime`), optional for a seek (its `seekOffset`; absent, the element's own), refused
// otherwise.
bool parser_tap_media_session(struct parser *self, struct tap_form *out, struct syntax_error *error);
// After `expect mediasession`: `has`/`missing "action"`, or a field `==` a string (`none` for no
// owner).
bool parser_expect_media_session(struct parser *self, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/midi.rs --------------------------------------------------------

// The bytes after an input or output: two hex digits a word, one or more.
bool parser_midi_bytes(struct parser *self, struct slice usage, struct u8_list *out, struct syntax_error *error);
// After `tap`: `midi "<input>" <hex…>`, or `midi "<input>" clock <bpm> <ms>` (LLP 1125 D9): ticks
// at that tempo for that long.
bool parser_tap_midi(struct parser *self, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
// After `expect midi`: `sent|missing "<output>" <hex…> [at N]`.
bool parser_expect_midi(struct parser *self, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
// After `prefer`: `midi.state <word>`, `midi.inputs "<a, b>"`, `midi.outputs "<a, b>"`, each at
// most once.
bool parser_prefer_midi(struct parser *self, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/migration.rs ---------------------------------------------------

struct parser parser_new(struct lexer_token_list tokens);
struct parser parser_for_file(struct lexer_token_list tokens, struct slice source);
// Read the authored digits for type suffixes, wire assertions and name diagnostics.
struct slice parser_number_spelling(struct parser *self, struct syntax_span span);
// The authored line that `span` starts on.
struct slice_option parser_authored_line(struct parser *self, struct syntax_span span);
void parser_retired_view(struct parser *self, struct syntax_span span, struct slice replacement);
struct migrate_edit_list parser_method_edits(const struct parser *self, size_t start, struct slice name, size_t count);
struct ast_file_partial_result_migrate_edit_list_pair migration_parsed_with_edits(struct slice src, uint32_t source_id);
struct ast_file_partial_result_migrate_edit_list_pair migration_parsed_with_edits_mode(struct slice src, uint32_t source_id, bool normalize);
// ---- contract/syntax/src/parser/names.rs -------------------------------------------------------

// The keys a platform's own words sit under (LLP 1133 D2).
extern const struct slice_list PLATFORM_KEYS;
// The words no binder may be.
extern const struct slice_list NAMES_RESERVED;
// Whether `w` is one of the sixteen reserved words.
bool names_is_reserved(struct slice w);
// The refusal of a reserved word where a name goes.
struct slice names_reserved_message(struct slice w);
// The section a mistaken section word means, as a refusal's tail (`prop pct: number` in a child
// component).
struct slice names_section_hint(struct slice word);
// A view's `else` or `case` with nothing to belong to, and where it goes (an `else` indented one
// level under its `if`).
struct slice names_stray(struct slice word);
// An expression continued on an indented line (`? …`, `: …`, `+ …`, `and …`): a declaration is
// one line unless parentheses hold it, including a multi-line ternary in a `fn` or a `derive`.
struct bool_syntax_error_result_option parser_continued_expression_bool(const struct parser *self, struct slice id);
// An expression continued on an indented line (`? …`, `: …`, `+ …`, `and …`): a declaration is
// one line unless parentheses hold it, including a multi-line ternary in a `fn` or a `derive`.
struct ast_component_syntax_error_result_option parser_continued_expression_ast_component(const struct parser *self, struct slice id);
// A plain `else` ends its line. `else if` is parsed by the caller first: an `else` around one
// nested branch. The indented form under `else` is the same tree.
bool parser_after_else(struct parser *self, struct slice _choice, struct syntax_error *error);
// A declaration whose expression starts on the line after its `=`.
bool parser_on_its_line(const struct parser *self, struct slice what, struct syntax_error *error);
// A TypeScript-style `: T` before a state's or derive's `=`, or `as T` after its initializer
// (`form` "as none" when that initializer is `none`): its type is inferred. The refusal leads
// with the edit, `drop` and the type as written (LLP 1116.014 D1).
bool parser_type_annotation(const struct parser *self, struct slice w, struct slice name, struct slice form, struct syntax_error *error);
// `persist` after a state's initializer (LLP 1116 D5): where it is written. A derive has nothing
// of its own to keep.
bool parser_persist_word(struct parser *self, struct slice w, struct slice name, struct syntax_span_option *out, struct syntax_error *error);
// A name a binder introduces, or one that refers to a binder's name: any word but the sixteen
// reserved ones.
bool parser_ident(struct parser *self, struct slice_syntax_span_pair *out, struct syntax_error *error);
// A name where the grammar can never read an expression: a shape field, a named argument, a
// member after `.`. Every word is one. How many words a dotted argument name ahead has (`a.b=` is
// 2), when the tokens ahead are one: two or more names joined by `.`, then `=`.
struct size_option parser_dotted_name_ahead(const struct parser *self);
// A dotted argument, a platform's word on a module call, `apple.desiredAccuracy=…` (LLP 1133.002
// D13): `=` is never an operator, so the words before it are no expression.
bool parser_dotted_arg(struct parser *self, size_t words, struct expr *out, struct syntax_error *error);
// Whether a platform's word on an element is ahead, `apple.<word>=` (LLP 1133 D2; LLP 1020.002
// §9): a platform key and one word.
bool parser_platform_attr_ahead(const struct parser *self);
// The platform word `Self::platform_attr_ahead` saw, through its `=`.
struct slice_syntax_span_pair parser_platform_attr_name(struct parser *self);
bool parser_field_name(struct parser *self, struct slice_syntax_span_pair *out, struct syntax_error *error);
// A `timer` (or `interval`) section, which Contract writes as a `task` (LLP 1092), rewritten with
// the builder's own interval, gate and action where the line names them (`timer t interval=1000
// running=on tick=step`, `timer t every 1000 when on then step`), so the repair keeps the timer
// (LLP 1116.018: three repairs deleted it).
struct slice names_timer_hint(struct slice word, struct lexer_token_list line);
// Each attribute name once in `owner`.
bool names_unique_attrs(struct ast_attr_list attrs, struct slice owner, struct syntax_error *error);
// ---- contract/syntax/src/parser/params.rs ------------------------------------------------------

// `params` and its block of params.
bool parser_params_section(struct parser *self, struct component_param_list *out, struct syntax_error *error);
// `radius: length = "radius.md"  range="0..40"  step=1`.
bool parser_param(struct parser *self, struct component_param *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/parts.rs -------------------------------------------------------

// Whether the line starts a part: `::` and a name.
bool parser_at_part(const struct parser *self);
// `::name`, through its block, its declarations added to `attrs`; `literal` in a `style`. `owner`
// names the style or element.
bool parser_part(struct parser *self, struct slice owner, bool literal, struct ast_attr_list *attrs, struct syntax_error *error);
bool parser_part_in_state(struct parser *self, struct slice owner, bool literal, struct ast_attr_list *attrs, struct slice state, struct syntax_error *error);
// ---- contract/syntax/src/parser/properties.rs --------------------------------------------------

bool parser_property_decl(struct parser *self, struct property_decl *out, struct syntax_error *error);
bool parser_property_value(struct parser *self, bool membership, struct property_value *out, struct syntax_error *error);
bool parser_requires_clause(struct parser *self, struct requires_clause *out, struct syntax_error *error);
bool parser_action_body(struct parser *self, struct syntax_span action, struct requires_clause_list_stmt_list_pair *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/screenshot.rs --------------------------------------------------

bool parser_screenshot_region(struct parser *self, struct syntax_span span, bool compare, struct test_steps_step *out, struct syntax_error *error);
bool parser_pixel(struct parser *self, struct slice label, uint32_t min, uint32_t max, uint32_t *out, struct syntax_error *error);
bool screenshot_check(struct test_steps_step_list steps, struct syntax_error *error);
// ---- contract/syntax/src/parser/sequence.rs ----------------------------------------------------

#define SEQUENCE_BODY TEXT("a sequence body is one `play(tracks, bpm=…)`: the tracks, then `bpm=` (or `clock=`), `from=`, `countIn=`, `clockOut=` and `ended=` by name")
// `mount`, or a gate: `when cond`, `key=expr` or both in either order (a key alone means `when
// true`), spelled as `for` spells its key. `None` when the next word is none of them, for the
// caller to refuse.
bool parser_gate(struct parser *self, struct expr_option_expr_option_pair_option *out, struct syntax_error *error);
bool parser_sequence(struct parser *self, struct sequence *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/slate.rs -------------------------------------------------------

// Consume an optional Slate trailing `:` that immediately precedes a newline/indent block.
bool parser_eat_block_colon(struct parser *self);
// Consume an optional Slate trailing `:` followed by `Newline` (for indented-only blocks).
bool parser_eat_block_colon_newline(struct parser *self, struct syntax_error *error);
bool parser_field_default(struct parser *self, const struct type_expr *ty, struct field_default *out, struct syntax_error *error);
// The bound in the comment `// 1 to 120 bytes.` at the end of a field's line.
struct u32_option parser_byte_bound(struct parser *self, struct syntax_span field);
// Parse Slate `type Name = { field: T [where ...], ... }` into `ShapeDecl` (`LLP 1248` D1).
bool parser_slate_type_decl(struct parser *self, struct ast_shape_decl *out, struct syntax_error *error);
// Whether `enum Name = ...` ahead is a Slate payload/unit enum (`Variant | ...`) rather than a
// string-vocabulary enum (`enum Sort = *"a" | "b"`).
bool parser_is_slate_enum_eq_ahead(const struct parser *self);
// Each member reads its own leading `|` because a variant can have `/-` before it.
bool parser_enum_members(struct parser *self, bool (*member)(void *context, struct parser *, struct syntax_error *error), void *context, struct syntax_error *error);
// Parse Slate `enum Name = Variant | Variant(field: T, ...)`.
bool parser_slate_enum_eq_decl(struct parser *self, struct ast_enum_decl *out, struct syntax_error *error);
// Parse optional Slate `#id` immediately following a view tag (`button#save(...)`).
bool parser_eat_tag_hash_id(struct parser *self, struct syntax_span tag_span, struct ast_attr_list *attrs, struct syntax_span *out, struct syntax_error *error);
// Parse Slate `when env.reducedMotion:` inside a `style:` block (`LLP 1248` D1).
bool parser_parse_slate_style_when(struct parser *self, struct slice owner, bool allow_expr, struct ast_attr_list *out, struct syntax_error *error);
// Parse Slate indented `match expr:` expression block (`Pattern: expr` arms) (`LLP 1248` D1).
bool parser_slate_indented_match_expr(struct parser *self, struct expr subject, size_t below, struct syntax_span span, struct expr *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/sounds.rs ------------------------------------------------------

// `sound "path"`: one WAV, which lowering reads and checks.
bool parser_sound_decl(struct parser *self, struct sound_decl *out, struct syntax_error *error);
// After `expect sound`: `has` or `missing`, the source, then any of `at N`, `gain N`, `ends N`,
// `playbackRate N`, `pan N` and `by word`, each at most once.
bool parser_expect_sound(struct parser *self, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/source_decl.rs -------------------------------------------------

bool parser_source_decl(struct parser *self, struct source_decl *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/states.rs ------------------------------------------------------

bool parser_check_property_owner(struct slice name, struct syntax_span span, struct slice owner, struct syntax_error *error);
// Whether the line starts a state part: `:` and a name (`::` is a part).
bool parser_at_state(const struct parser *self);
// `:state`, through its block, its rows added to `attrs`; `literal` in a `style`. `owner` names
// the style or element.
bool parser_state_part(struct parser *self, struct slice owner, bool literal, struct ast_attr_list *attrs, struct syntax_error *error);
// Refuse a child that a state part names and the element does not have.
bool states_check_children(struct ast_attr_list attrs, struct ast_node_list children, struct syntax_error *error);
// ---- contract/syntax/src/parser/steps.rs -------------------------------------------------------

// `font "Name" = "path.ttf"`, or a block of `weight [weight] [italic] = path`: one weight, or a
// variable face's range of them.
bool parser_font_decl(struct parser *self, struct font_decl *out, struct syntax_error *error);
bool parser_str_lit(struct parser *self, struct slice what, struct slice *out, struct syntax_error *error);
// `test "name"` with a block of steps (LLP 1017 P7): the agent API's operations by their names,
// and `expect` lines over their replies.
bool parser_test_decl(struct parser *self, struct test_decl *out, struct syntax_error *error);
bool parser_burst(struct parser *self, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
// `perf` and its indented steps (LLP 1146 D3). The counts repeat only on the agent's clock, so a
// step that waits on the wall clock is refused.
bool parser_perf_block(struct parser *self, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
// `expect perf query <resource>|built "<name>"|evaluated "<name>" ==|<= n`.
bool parser_expect_perf(struct parser *self, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
// A launch line's quoted value.
bool parser_launch_str(struct parser *self, struct slice word, struct slice what, struct slice *out, struct syntax_error *error);
// A viewport, `1200x800` (the lexer reads `1200` and then the word `x800`), in whole points.
bool parser_viewport(struct parser *self, struct slice word, struct f64_f64_pair *out, struct syntax_error *error);
// A step's number, a leading `-` included (a drag's offsets).
bool parser_step_number(struct parser *self, struct slice what, double *out, struct syntax_error *error);
bool parser_request_method(struct parser *self, struct slice *out, struct syntax_error *error);
// `request METHOD "/path" [json] [as persona]` (LLP 1116.006 D8): a write through the app's
// server as another person, by the driver.
bool parser_request_step(struct parser *self, struct syntax_span span, struct test_steps_step *out, struct syntax_error *error);
// A state's name, then fields and list indexes at any depth, joined by `.` (`gateway.state`,
// `rows.0`).
bool parser_state_path(struct parser *self, struct slice *out, struct syntax_error *error);
// `clock until state <path> == <literal> within <ms>`, after `until`: the driver's own words, the
// literal as JSON text.
bool parser_clock_until(struct parser *self, struct slice *out, struct syntax_error *error);
bool parser_step(struct parser *self, struct test_steps_step *out, struct syntax_error *error);
// The words of a test's launch lines, which a test file may also write at its top level for every
// test in it.
extern const struct slice_list STEPS_LAUNCH;
// A launch line's word, or `""` for any other step.
struct slice steps_launch_word(const struct test_steps_step *step);
// Whether a step is a launch line where it leads a test's steps.
bool steps_is_launch(const struct test_steps_step *step);
// Whether two launch lines set the same fact, including the selector for a fault or the feature
// name for a media preference.
bool steps_same_launch(const struct test_steps_step *a, const struct test_steps_step *b);
// `YYYY-MM-DD`, alone or before a `T` time: what the driver's epoch reads.
bool steps_iso_date(struct slice s);
bool parser_expect_refusal_suffix(struct parser *self, bool *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/theme.rs -------------------------------------------------------

// The file's one `theme` block.
bool parser_theme(struct parser *self, struct ast_file *file, struct syntax_error *error);
// ---- contract/syntax/src/parser/tool.rs --------------------------------------------------------

// `tool NAME CONSEQUENCE [MODIFIERS] "DESCRIPTION" = ACTION [CLAUSES]`, its clauses given to `c`
// as derives (`Tool::derive`).
bool parser_tool(struct parser *self, struct ast_component *c, struct syntax_error *error);
// ---- contract/syntax/src/parser/view.rs --------------------------------------------------------

void parser_record_extent(struct parser *self, struct syntax_span span);
bool parser_view_block(struct parser *self, struct ast_node_list *out, struct syntax_error *error);
bool parser_view_rest(struct parser *self, struct ast_node_list *out, struct syntax_error *error);
bool parser_node_children(struct parser *self, struct syntax_span span, struct ast_node_list *out, struct syntax_error *error);
// `if cond:` / `elif cond:` / `else:` (`LLP 1248` D1).
bool parser_node_if(struct parser *self, struct syntax_span span, struct ast_node_list *out, struct syntax_error *error);
bool parser_view_key(struct parser *self, struct expr_option *out, struct syntax_error *error);
// `for x in xs key=…`, or `for x, i in xs key=…` (@ref LLP 1116.015 D1).
bool parser_node_for(struct parser *self, struct syntax_span span, struct ast_node_list *out, struct syntax_error *error);
bool parser_node_match(struct parser *self, struct syntax_span span, struct ast_node_list *out, struct syntax_error *error);
bool parser_node_match_head(struct parser *self, struct expr *out, struct syntax_error *error);
// Read a case up to its body, which the caller reads and fills in.
bool parser_node_match_case(struct parser *self, struct syntax_span span, struct match_pattern_ast_node_list_syntax_span_triple_list *cases, struct syntax_error *error);
bool parser_skip_slashdash_case(struct parser *self, struct syntax_span span, struct syntax_error *error);
bool parser_finish_node_match(struct parser *self, struct expr_option *subject, struct match_pattern_ast_node_list_syntax_span_triple_list cases, struct syntax_span span, struct ast_node_list *out, struct syntax_error *error);
// The end of a block `match`'s `case pattern` line, whose arm (`what` it holds) is the indented
// lines under it. `=>` is the inline `match`'s, so it is named with the form to write.
bool parser_case_end(struct parser *self, const struct match_pattern *pattern, struct slice what, struct syntax_error *error);
bool parser_node_use(struct parser *self, struct slice word, struct syntax_span span, struct ast_node_list *out, struct syntax_error *error);
bool parser_node_element(struct parser *self, struct slice word, struct syntax_span span, struct ast_node_list *out, struct syntax_error *error);
// LLP 1116.017 D1: HTML's heading elements are headings, the level in the name; every host then
// sees the one form, `text role="heading"`. Apart from `node_element`, whose frame every nested
// view node costs.
bool view_heading_tag(struct slice word, struct syntax_span span, struct ast_attr_list *attrs, struct slice *out, struct syntax_error *error);
// ---- contract/syntax/src/parser/vnext.rs -------------------------------------------------------

// Format a float cleanly without trailing `.0` for CSS unit strings (`14px`, `1.5rem`).
struct slice vnext_format_unit_number(double n);
// Tags whose first parenthesized positional slot is their content (`text`, `button`, `a`/`link`,
// `img`/`image`, `h1`..`h6`).
bool vnext_has_positional_slot(struct slice tag);
// Normalize HTML core tag aliases (`a` -> `link`, `img` -> `image`, `div` -> `view`).
struct slice vnext_canonical_html_tag(struct slice word);
// Refuses a second attribute of this name on one element.
bool vnext_once(struct ast_attr_list attrs, struct slice name, struct syntax_span span, struct syntax_error *error);
// Whether the next token is the slashdash `/-` prefix (`LLP 1223.000` D1/D3).
bool parser_at_slashdash(const struct parser *self);
// Consume a slashdash `/-` and parse-and-discard the following view node (including children),
// isolating all side-table writes so disabled holes/diagnostics never leak (`LLP 1223.000` D3).
bool parser_skip_slashdash_node(struct parser *self, bool _in_braces, struct syntax_error *error);
// Parse `?` typed hole in view position (separate stack frame from `node_inner`).
bool parser_node_hole(struct parser *self, struct ast_node_list *out, struct syntax_error *error);
// Parse `empty` view node (separate stack frame from `node_inner`).
bool parser_node_empty(struct parser *self, struct syntax_span span, struct ast_node_list *out, struct syntax_error *error);
// Parse `let name = expr` inside an indented view block (separate stack frame from `view_rest`).
bool parser_view_rest_let(struct parser *self, struct ast_node_list *out, struct syntax_error *error);
// Parse `action(T1, T2)` or `action()` (`Some(...)`) vs legacy bare `action` (`None`).
bool parser_parse_action_type(struct parser *self, struct syntax_span span, struct type_expr *out, struct syntax_error *error);
// Apply postfix `?` optional sugar to `ty`, refusing nested `T??` (`syntax-nested-optional`).
bool parser_apply_optional_suffix(struct parser *self, struct type_expr ty, struct syntax_span span, struct type_expr *out, struct syntax_error *error);
// Parse an optional inline bounded scalar refinement: `where lo..hi` or `where !isEmpty`.
bool parser_parse_optional_refinement(struct parser *self, struct refinement_target target, struct scalar_refinement_option *out, struct syntax_error *error);
// Parse a string enum such as `enum Sort = *"featured" | "price-asc"`.
bool parser_parse_enum_vocab(struct parser *self, struct slice name, struct syntax_span span, struct syntax_error *error);
// Lower `lhs ?? rhs` to `match lhs { case some(v) => v, case none => rhs }`.
struct expr parser_build_nullish_coalesce(struct parser *self, struct expr lhs, struct expr rhs, struct syntax_span span);
// Lower `lhs?.field` to `match lhs { case some(v) => some(v.field), case none => none }`. When
// `lhs` is already a `?.` chain returning `option<T>`, flattens into one `option` layer. A field
// that is itself an option is not wrapped again (`Expr::in_optional_chain`).
struct expr parser_build_optional_member(struct parser *self, struct expr lhs, struct slice field, struct syntax_span span);
// `x?.map(…)`: `?.` reads a field, so a call after it is refused at the name.
bool parser_refuse_optional_call(const struct parser *self, struct slice field, struct syntax_span span, struct syntax_error *error);
// Lower `.find(pred)`, `.some(pred)`, `.every(pred)`, `.isSome()`, `.isNone()`, `.prepend(x[,
// cap])`, `.append(x)`, and `.toggle(x[, cap])` directly onto bounded Plan stdlib calls.
bool parser_try_vnext_collection_method(struct parser *self, struct expr recv, struct slice field, struct syntax_span span, struct expr_option *out, struct syntax_error *error);
// Parse `expr is Ok | Failed | Pending | Idle` (outcome state test).
bool parser_try_outcome_is(struct parser *self, struct expr lhs, struct expr_option *out, struct syntax_error *error);
// Parse a dev-only typed hole `?` in expression position (`LLP 1218.000` D5, `1223.001` D1).
struct expr parser_parse_typed_hole(struct parser *self, struct syntax_span span);
// Whether the next token is a `%` unit directly touching a numeric `left` with no remainder
// operand following (so `50%` is a CSS percentage, not `50 % rhs`).
bool parser_at_percent_unit(const struct parser *self, const struct expr *left);
// Consume an optional physical unit suffix (`px`, `%`, `ms`, `s`, `deg`, `rem`, `em`, `vh`, `vw`)
// directly touching a numeric literal in CSS attribute / `style` position.
bool parser_apply_physical_unit(struct parser *self, struct expr value, struct expr *out, struct syntax_error *error);
// Parse a duration expression in `after(...)` / `every(...)`, converting `300ms` -> `300`, `2s`
// -> `2000`, and refusing non-time units like `300px` with `syntax-unit-mismatch`.
bool parser_parse_duration_expr(struct parser *self, struct expr *out, struct syntax_error *error);
// Parse parenthesized element arguments `tag(pos?, k=v, shorthand, /- disabled, ...)`.
bool parser_parse_paren_element_args(struct parser *self, struct slice tag, struct expr_list *positional, struct ast_attr_list *attrs, struct syntax_error *error);
// The HTML boolean attribute whose bare word is next, which means true and names no value.
struct slice_option parser_boolean_attr(const struct parser *self, struct slice tag);
// Wrap `for x in xs key=k ... empty ...` into `if xs.length == 0 { empty } else { for ... }`.
struct ast_node parser_wrap_for_empty(const struct parser *self, struct expr list, struct ast_node each_node, struct ast_node_list empty_body, struct syntax_span span);
// Parse `let name = expr` inside a view block.
bool parser_parse_view_let_header(struct parser *self, bool in_braces, struct slice_expr_syntax_span_triple *out, struct syntax_error *error);
// Parse `@section` (`@header`, `@sticky`, `@grid(columns=2, ...)`, `@rows`, `@loading [when
// cond]`, `@error [when cond]`, `@empty`, or custom `@name`).
bool parser_node_section(struct parser *self, bool in_braces, struct ast_node_list *out, struct syntax_error *error);
// Parse lexical default frame `with style(color="#FFFFFF", color-scheme="dark"):`.
bool parser_node_with_style(struct parser *self, bool _in_braces, struct ast_node_list *out, struct syntax_error *error);
// Shared element finalization (`a`/`img`/`div` alias, `button`/`link` content slot, heading
// lowering).
bool parser_finalize_element(struct parser *self, struct slice word, bool paren_touching, struct syntax_span span, struct expr_list positional, struct ast_attr_list attrs, struct ast_node_list *children, struct ast_node_list *out, struct syntax_error *error);
// Parse call-site arguments for `Component(a=1, testId, ...)` supporting shorthand `testId`.
bool parser_parse_component_call_args(struct parser *self, struct ast_attr_list *out, struct syntax_error *error);
// Parse optional inline component header parameters: `component Price(price: string, compare:
// string = "", onOpen: action(string))`
bool parser_parse_component_inline_params(struct parser *self, struct slice comp_name, struct syntax_ast_param_list *out, struct syntax_error *error);
// Parse directional `in`, `event`, or `out` component member (`LLP 1218.000` D1).
bool parser_parse_directional_member(struct parser *self, struct ast_component *c, struct slice kw, struct syntax_error *error);
// ---- contract/syntax/src/parser/vnext_decls.rs -------------------------------------------------

// Parse component-local pure view fragment: `fragment name(a: T, b: U)` + indented or `{ ... }`
// body.
bool parser_parse_fragment_member(struct parser *self, struct slice comp_name, struct syntax_error *error);
// Parse upward pure `chrome` section inside a component (`LLP 1218.000` D4, `1223.000` D2).
bool parser_parse_chrome_member(struct parser *self, struct slice comp_name, struct syntax_error *error);
// Parse bounded relational `query name = from x in xs [where pred] [order by key [asc|desc]]
// [limit N]`. Lowers directly to a standard pure `derive` `Binding` (0 new Plan opcodes!).
bool parser_parse_query_member(struct parser *self, struct ast_binding *out, struct syntax_error *error);
// Parse multi-line grouped `use { A, B as C, ... } from "./file.contract"`.
bool parser_parse_grouped_use_names(struct parser *self, struct syntax_span span, struct use_name_list *out, struct syntax_error *error);
// Parse multi-line `fn` body supporting sequential `let x = expr` bindings before a final
// expression or indented `if`/`elif`/`else` expression (`LLP 1254.000` D1).
bool parser_parse_indented_fn_body(struct parser *self, struct expr *out, struct syntax_error *error);
// Parse literal, inherited and parameterized styles.
bool parser_parse_style_vnext(struct parser *self, struct ast_file *file, struct syntax_error *error);
bool parser_parse_indented_style_rows(struct parser *self, struct slice owner, bool allow_expr, bool allow_media, struct ast_attr_list_ast_attr_list_pair *out, struct syntax_error *error);
// Whether the line starts `@media`.
bool parser_at_media(const struct parser *self);
bool parser_parse_media_style_block(struct parser *self, struct slice owner, bool allow_expr, bool width_only, struct ast_attr_list *out, struct syntax_error *error);
bool parser_media_rows(struct parser *self, struct slice owner, bool allow_expr, struct bin_op_f64_pair_option width, struct syntax_span span, struct ast_attr_list *out, struct syntax_error *error);
// Parse top-level `api name` shared transport group (`LLP 1217.000` D4, `1223.000` D2) supporting
// both indented and `{ ... }` Option B blocks and empty-body inherited endpoints.
bool parser_parse_api_decl(struct parser *self, struct ast_file *file, struct syntax_error *error);
// Resolve `api.endpoint` or plain `sourceName` in a `resource` or `send`.
bool parser_parse_source_target(struct parser *self, struct syntax_span owner, struct slice *out, struct syntax_error *error);
// Parse top-level compile-time assertion (`assert lhs === rhs`, `assert expr`, or `assert
// Component(props...) { do ...; expect ... }` per `LLP 1223.002` D2).
bool parser_parse_assert_decl(struct parser *self, struct syntax_error *error);
// Parse top-level source-resident preview: `preview "Cart · Empty" (scheme="dark",
// text-scale=1.5)` + optional `provide` + body.
bool parser_parse_preview_decl(struct parser *self, struct syntax_error *error);
// Parse top-level capability-closed header: `app Notes uses [http("https://notes.example"),
// routes, timers]`
bool parser_parse_app_decl(struct parser *self, struct syntax_error *error);
// Parse top-level build-time typed static data declaration (`LLP 1234` D1, `LLP 1254.001` D1):
// - `data <name>: <Type> [where <pred>] from "<relative-path>"`
// - `data <name>: <Type> [where <pred>] = <const-expr>`
bool parser_parse_data_decl(struct parser *self, struct syntax_error *error);
// ---- contract/syntax/src/part.rs ---------------------------------------------------------------

// The attribute a part's declaration is carried as (LLP 1104 D3): CSS's `::placeholder { color }`
// is `::placeholder color` beside the element's own attributes, a name no author can write as
// one.
struct slice part_attr(struct slice part, struct slice property);
// `part_attr``("::placeholder", "color")`.
#define PLACEHOLDER_COLOR TEXT("::placeholder color")
// ---- contract/syntax/src/platform_arms.rs ------------------------------------------------------

// The source that answers with the page's facts.
#define PAGE TEXT("exactPage")
// A merged program before normalization, with only what `platform` shows. `None` if it compares
// the device's platform with none of the `known` names, so nothing can be left out.
//
// An `@section` guard stays: normalization turns it into an `if` later. So does a condition that
// can change or that another source answers. `started` are actions that something outside the
// program starts.
struct ast_file_option platform_arms_select_platform(const struct ast_file *file, struct slice platform, struct slice_list known, struct slice_list started);
// Whether the program that `files` hold compares the device's platform with one of the `known`
// names, `platform` being one.
bool platform_arms_compares_platform(struct ast_file_ref_list files, struct slice platform, struct slice_list known);
// Leave out what `platform` never shows or runs of a program that is not merged. The first file
// with a component has the root. Whether there was something.
bool platform_arms_select_platform_files(struct ast_file_list *files, struct slice platform, struct slice_list known, struct slice_list started);
// The view of `root`, an expanded root of `file`, with only what `platform` shows.
struct ast_node_list platform_arms_platform_view(const struct ast_file *file, const struct ast_component *root, struct slice platform, struct slice_list known);
// Whether `gate`, a condition of `root` in `file`, never holds on `platform`.
bool platform_arms_platform_closes(const struct ast_file *file, const struct ast_component *root, const struct expr *gate, struct slice platform, struct slice_list known);
// Whether a module or an app source of `PAGE`'s name answers instead of the device.
bool platform_arms_answered(const struct ast_file *file);
// The facts of `outer` under `bound` names.
struct slice_fact_map platform_arms_visible(struct slice_fact_map outer, struct binds bound);
// The root component of a program whose components are `all`, unless another file declares it.
const struct ast_component *platform_arms_root(struct ast_file_ref_ast_component_ref_pair_list all);
// The names that `exprs` read or call.
void platform_arms_named(struct expr_ref_list exprs, struct slice_list *names);
// The actions of `component` that something starts: its view, a value that it gives to another
// component, a schedule, a tool, something `outside` of it, or an action that one of these
// starts, by a call or by the continuation of a mutation that it sends.
struct slice_set platform_arms_started(const struct ast_component *component, struct slice_list outside);
// Whether an app that reads the page compares anything with a platform's name.
bool platform_compared(const struct platform *self, struct ast_file_ref_list files);
bool platform_compares(const struct platform *self, const struct expr *expr);
bool platform_matched(const struct platform *self, const struct match_pattern *pattern);
bool platform_names(const struct platform *self, struct slice name);
// What each component of `file` knows. A component injects a fact if every component that
// provides the name provides that fact: then its place in the tree does not matter.
struct slice_fact_map_list platform_facts(const struct platform *self, struct ast_file_ref_ast_component_ref_pair_list all);
// The names of `component`, one of `file`, that always hold a fact. A gate or a placeholder can
// replace the device's answer, and a default the provided one where no component of `all`
// provides it.
//
// A component that declares a name twice knows nothing, and the type check refuses it. So a name
// never changes its fact, and the loops here and in `Self::facts` only add some.
struct slice_fact_map platform_known_to(const struct platform *self, struct ast_file_ref_ast_component_ref_pair arg1, struct ast_file_ref_ast_component_ref_pair_list all, struct slice_fact_map injected);
// The fact that `expr` holds: a name, `page.platform`, a comparison of it by `==` or `!=` with
// the operands in either order, or decided conditions under `!`, `&&` and `||`.
//
// The right operand of `&&` and `||` counts only where it runs. An undecided left operand always
// runs and can trap, so it leaves the condition undecided.
struct fact_option platform_fact(const struct platform *self, const struct expr *expr, struct slice_fact_map facts);
// Whether `cond` holds or not wherever it has a value. Unlike `Self::fact` it also reads an
// operand behind one that is undecided, so the condition itself must stay.
struct bool_option platform_settles(const struct platform *self, const struct expr *cond, struct slice_fact_map facts);
// The arm of a `match` on the platform that runs.
struct size_option platform_arm(const struct platform *self, const struct expr *subject, struct match_pattern_ref_list patterns, struct slice_fact_map facts);
// Replace each decided `if` and `match` of an action by the statements that run, and each decided
// `?:` by its value. An arm that never runs behind an undecided operand becomes empty. Whether
// there was one.
bool platform_run(const struct platform *self, struct stmt_list *body, struct slice_fact_map facts);
// Replace each decided `if` and `match` by its arm, and each decided `?:` of an attribute, an
// argument or a text by its value. An arm that never shows behind an undecided operand becomes
// empty. Whether there was one.
bool platform_select(const struct platform *self, struct ast_node_list *nodes, struct slice_fact_map facts);
// Replace each decided `?:` in `expr` by its value. Whether there was one. A value with `none` or
// `[]` keeps both alternatives, because the other one settles its type. For a style, `none` is a
// name.
bool platform_choose(const struct platform *self, struct expr *expr, struct slice_fact_map facts, bool style);
// ---- contract/syntax/src/routes.rs -------------------------------------------------------------

bool routes_expansion_check(struct routes_expansion *self, struct routes_line_list lines, struct syntax_span_option mount, size_t depth, struct syntax_error *error);
bool routes_expansion_append(struct routes_expansion *self, struct routes_line_list lines, struct size_option parent, struct syntax_span_option mount, size_t depth, struct syntax_error *error);
struct syntax_error routes_syntax_err(struct slice id, struct slice message, struct syntax_span span);
// Split inline `:name: type` annotations out of a quoted route pattern string (e.g. `"/notes/:id:
// uint"` -> `("/notes/:id", [RoutePathParamDecl { name: "id", kind: SafeUint }])`).
bool routes_normalize_typed_pattern(struct slice raw, struct syntax_span span, struct slice_route_path_param_decl_list_pair *out, struct syntax_error *error);
bool parser_routes_decl(struct parser *self, struct routes_decl *out, struct syntax_error *error);
bool parser_parse_route_query_params(struct parser *self, struct route_query_param_decl_list *query_params, struct syntax_error *error);
bool parser_route_target(struct parser *self, struct syntax_span owner, struct slice *out, struct syntax_error *error);
bool parser_parse_route_guard_line(struct parser *self, struct route_decl *row, struct syntax_error *error);
bool parser_route_line(struct parser *self, size_t depth, bool fragment, struct routes_line *out, struct syntax_error *error);
bool parser_parse_query_default(struct parser *self, struct syntax_span span, struct slice *out, struct syntax_error *error);
// ---- contract/syntax/src/scope.rs --------------------------------------------------------------

// Status intrinsics resolve their target before looking up a function.
extern const struct slice_list STATUS_CALLS;
// The words a refusal uses.
struct slice scope_kind_what(enum scope_kind self);
struct slice_option syntax_scope_scope_get(struct syntax_scope_scope *self, enum scope_kind kind, struct slice name);
// The declaration of a name another loaded file declares and this file does not see.
const struct elsewhere *syntax_scope_scope_elsewhere(struct syntax_scope_scope *self, enum scope_kind kind, struct slice name);
// The file that declares a shape of `name` this file does not see as a shape, the last in the
// loader's order of the files other than this one.
struct slice_option syntax_scope_scope_foreign_shape(struct syntax_scope_scope *self, struct slice name);
// The program-unique name `name` means here; `Ok(None)` for a name no loaded file declares (a
// roster function, a primitive, a binding), left for later passes to resolve or refuse — and for
// one another file declares, recorded in `missing` for the loader to refuse.
bool syntax_scope_scope_resolve(struct syntax_scope_scope *self, enum scope_kind kind, struct slice name, struct syntax_span span, struct slice_option *out, struct syntax_error *error);
// A resource's or a `send`'s source: a module name in scope takes its program-unique name; any
// other is the data seam's, left as written. Only a module's operation takes named arguments, so
// a call with one that another file declares lacks its `use`.
void syntax_scope_scope_rename_source(struct syntax_scope_scope *self, struct slice *name, struct expr_list args, struct syntax_span span);
bool syntax_scope_scope_rename(struct syntax_scope_scope *self, enum scope_kind kind, struct slice *name, struct syntax_span span, struct syntax_error *error);
// Rewrite `file` through `scope`: its declarations take their program-unique names, and every
// reference to a top-level name — a component use, a call, a type, `class=`, the keyframes an
// `animation` literal names, a `-exact-clock(Name)` literal — takes the name of the declaration
// it means. `animation-timeline=Name` is left to `resolve_clock_timelines_in`, which knows the
// bindings that shadow it.
bool scope_rescope(struct ast_file *file, struct syntax_scope_scope *scope, struct syntax_error *error);
struct scope_seen scope_collect(struct ast_file *file);
// Every name `file` calls as `name(…)`.
struct slice_set scope_calls(struct ast_file *file);
// Each source and the first construct that uses it in the scope walk.
struct slice_syntax_span_map scope_source_sites(struct ast_file *file);
// Visit commands and retain the first use of each source in this component.
struct slice_syntax_span_map scope_component_source_sites(struct ast_component *component, void (*command)(void *context, struct slice), void *context);
bool scope_walk(struct ast_file *file, struct rewriter r, struct syntax_error *error);
struct rewriter rewriter_new(struct syntax_scope_scope *scope, struct scope_seen *seen);
void rewriter_place(struct rewriter *self, enum dials_place place);
bool rewriter_component(struct rewriter *self, struct ast_component *c, bool declared, struct v_next_syntax *vnext, struct slice orig_name, struct syntax_error *error);
bool rewriter_rescope_vnext(struct rewriter *self, struct v_next_syntax *vn, struct syntax_error *error);
bool rewriter_property(struct rewriter *self, struct property_decl *prop, struct syntax_error *error);
// Bring `names` into scope; returns the mark to unbind back to.
size_t rewriter_bind(struct rewriter *self, struct slice_list names);
void rewriter_unbind(struct rewriter *self, size_t mark);
// Whether the innermost binding of `name` is an action, prop or inject.
bool rewriter_callable(const struct rewriter *self, struct slice name);
bool rewriter_local(const struct rewriter *self, struct slice name);
bool rewriter_params(struct rewriter *self, struct syntax_ast_param_list *params, struct syntax_error *error);
bool rewriter_ty(struct rewriter *self, struct type_expr *ty, struct syntax_error *error);
void rewriter_source(struct rewriter *self, struct slice name, struct syntax_span span);
bool rewriter_stmts(struct rewriter *self, struct stmt_list *stmts, struct syntax_error *error);
bool rewriter_nodes(struct rewriter *self, struct ast_node_list *nodes, struct syntax_error *error);
bool rewriter_attrs(struct rewriter *self, struct ast_attr_list *attrs, struct syntax_error *error);
// `canvas` owns `surface` (lower/src/lib.rs): only there is a `surface=name(args)` head the
// drawing module's; on any other element or component argument it is a call like any other.
bool rewriter_element_attrs(struct rewriter *self, struct slice_option tag, struct ast_attr_list *attrs, struct syntax_error *error);
bool rewriter_exprs(struct rewriter *self, struct expr_list *exprs, struct syntax_error *error);
bool rewriter_expr(struct rewriter *self, struct expr *e, struct syntax_error *error);
// ---- contract/syntax/src/scope/calls.rs --------------------------------------------------------

// A call spelling a shape name builds it unless a file function takes that name or an empty
// argument list refers to a binding in the current scope. Named fields disambiguate a constructor
// even beside a local of that name.
bool calls_record_call(struct expr_list args, bool file_fn, bool (*bound)(void *context), void *context);
void calls_fill_shape_field_defaults(struct ast_file *file);
bool rewriter_call(struct rewriter *self, struct slice *name, struct expr_list *args, struct syntax_span span, struct syntax_span_option command, struct syntax_error *error);
void calls_fill(struct expr_list *args, struct syntax_span span, struct slice_field_default_pair_list fields, struct slice_option generated_key);
// ---- contract/syntax/src/scope/dials.rs --------------------------------------------------------

// The refusal of a name that is no run-time dial, or of a place that cannot follow one.
#define RUNTIME TEXT("forma-dial-runtime")
// The start of the name of each dial's slot.
#define DIAL_SLOT TEXT("#dial.")
// The root's slot of dial `name`.
struct slice dials_dial_slot(struct slice name);
// The state `name` in a message: a dial's slot is shown as an author reads it.
struct slice dials_shown_state(struct slice name);
// The root's derive of dial `name`, spelled as an author reads it.
struct slice dials_dial_read(struct slice name);
// The dial whose `dial_read` `derive` is.
struct slice_option dials_dial_name(struct slice derive);
// Whether `name` is one that a dial declares: its slot, derive or action.
bool dials_dial_word(struct slice name);
struct slice dials_dial_write(struct slice name);
void dials_words_at(struct dials_words *self, enum dials_place place);
void dials_words_enter(struct dials_words *self, struct slice component, bool root);
// The initializers of the component entered are next, or are done.
void dials_words_states(struct dials_words *self, bool begin);
void dials_words_refuse(struct dials_words *self, struct slice id, struct slice message, struct syntax_span span);
// Whether a call of `name` at `span` is one the author wrote as `dial(…)` for a `fn` or shape of
// the program.
bool dials_words_own(const struct dials_words *self, struct slice name, struct syntax_span span);
// The dial `name`, or its refusal.
struct size_option dials_words_find(struct dials_words *self, struct slice name, struct syntax_span span);
// Dial `i` as the place reads it.
struct expr dials_words_value(struct dials_words *self, size_t i, struct syntax_span span);
// Replace a call of the word `dial`; whether `e` was one. `handler` says that the component has
// an action, prop or inject of the name.
bool dials_words_read(struct dials_words *self, struct expr *e, bool handler);
// Refuse `setDial(…)`, which no action of the component is, where a value belongs; whether it was
// refused.
bool dials_words_written_as_value(struct dials_words *self, const struct expr *e);
// The hidden arguments of a call of `fn` `name`.
void dials_words_arguments(struct dials_words *self, struct slice name, struct expr_list *args, struct syntax_span span);
// Rewrite a statement `setDial(…)` as a call of the root's action. `declared` says that the
// component has an action, prop or inject of the name.
void dials_words_write(struct dials_words *self, struct slice *name, struct expr_list *args, struct syntax_span span, bool declared);
struct expr dials_number(double value, struct syntax_span span);
// `value` clamped to the range and rounded to a step as a range input does. The checker's value
// of step `k` is `low + k * step` too.
struct expr dials_runtime_dial_rounded(const struct dials_runtime_dial *self, struct expr value, struct syntax_span span);
// The action that stores a rounded value. Neither comparison holds for a value that is not a
// number, which so changes nothing.
struct ast_action dials_runtime_dial_setter(const struct dials_runtime_dial *self);
struct ast_binding dials_runtime_dial_binding(const struct dials_runtime_dial *self, struct slice name, struct expr expr);
// The slot and the derive, which a root and a preview's root declare.
void dials_runtime_dial_declare(const struct dials_runtime_dial *self, struct ast_component *root);
// `name` of the root for the components that inject it.
void dials_runtime_dial_provide(const struct dials_runtime_dial *self, struct ast_component *root, struct slice name);
// Rewrite the two words in `file`, whose root is its first component. The refusals are in the
// order of the walk.
bool dials_expand_dials(struct ast_file *file, struct dials dials, struct syntax_error_list *error);
// Give each `fn` that reads a dial, itself or through another, a parameter for it. The walk of
// the file then adds the arguments.
void dials_functions(struct ast_file *file, struct dials_words *words);
// ---- contract/syntax/src/scope/local_ids.rs ----------------------------------------------------

struct syntax_error local_ids_error(struct syntax_span span, struct slice message);
uint8_t local_ids_placements(struct slice_slice_u8_map_map slots, struct slice receiver, const struct ast_node *child);
// How often each instance of `child` appears in one of `node`.
uint8_t local_ids_copies(const struct ast_node *node, const struct ast_node *child, struct slice_slice_u8_map_map slots);
struct slice_slice_u8_map_map local_ids_slot_counts(const struct ast_file *file);
bool rewriter_region_nodes(struct rewriter *self, struct slice_option receiver, struct ast_node_list *nodes, struct syntax_error *error);
bool rewriter_private_target(struct rewriter *self, const struct expr *expr, bool declare, bool *out, struct syntax_error *error);
// `langOf` gives away no id, so it takes a private one.
bool rewriter_reads_private_target(struct rewriter *self, struct slice call, struct expr_list args, bool *out, struct syntax_error *error);
struct expr local_ids_path(bool root, struct syntax_span at, struct slice suffix);
bool local_ids_expand(struct ast_file *file, bool whole, struct syntax_error *error);
void local_ids_calls(struct ast_node_list *nodes, struct slice_set needed, bool root, size_t *site, struct expr_list *keys);
struct expr_slice_option_pair local_ids_row_key(const struct expr *key, bool keyed_call, const struct expr *list, struct slice var, struct slice_option *index, size_t depth, struct syntax_span span);
void local_ids_bind_source(struct ast_node *node, struct slice_option source);
struct ast_binding_option local_ids_push_key(struct expr_list *keys, struct expr value, struct ast_node_list body, bool keyed_call, struct syntax_span span);
void local_ids_bind_key(struct ast_node_list *body, struct ast_binding_option capture);
struct expr local_ids_keyed(struct expr value, struct expr_list keys, struct syntax_span span);
// An editor supplied through a slot needs the receiver's yield site and row keys.
bool ast_node_has_local_id_calls(struct ast_node_list nodes);
void local_ids_qualify_fill(struct ast_node_list *nodes, size_t site, struct expr_list keys);
struct syntax_error local_ids_escape(struct syntax_span span);
// ---- contract/syntax/src/scope/motion.rs -------------------------------------------------------

// What a computed part of a shorthand may be: any part.
extern const struct parse_role_list MOTION_ROLES;
// For each literal part of one animation, whether some reading `motion` would accept takes it as
// the name, and whether some takes it as anything else. A computed part (holding `hole`) whose
// text says its kind is that kind; any other may be any kind of value, or empty (no part at all).
// Read exactly, at any length, by the slots each prefix can leave filled: those reachable from
// the start, and those from which the rest still reads.
struct bool_bool_pair_list motion_literal_roles(struct slice_list tokens, uint32_t hole);
// The keyframes an `animation` literal names, where it is written (D5). In a shorthand that is
// each comma-separated animation's first word that is not one of CSS's animation keywords or a
// number, as CSS reads it; in `animation-name`, each item. A name computed as the app runs is
// matched against the table as it is today: no file can be said to have written it.
bool rewriter_animation(struct rewriter *self, struct expr *value, bool shorthand, struct syntax_error *error);
// A `-exact-clock(Name)` literal names a timeline where it is written (D5); a bare name is the
// clock pass's.
bool rewriter_timeline(struct rewriter *self, struct expr *value, struct syntax_error *error);
// ---- contract/syntax/src/scope/styles.rs -------------------------------------------------------

// Only conditions and arguments in `class=` and `style=[…]` read values.
bool rewriter_style_list(struct rewriter *self, struct expr *value, struct syntax_error *error);
// ---- contract/syntax/src/scope/summary.rs ------------------------------------------------------

// Summarize `file` in a single read-only walk without cloning `file`.
struct file_ref_summary summary(const struct ast_file *file);
void summary_collect_stmts(struct stmt_list stmts, struct slice_set *bound, struct slice_set *called, struct slice_set *sources);
void summary_collect_nodes(struct ast_node_list nodes, struct slice_set *bound, struct slice_set *called);
void summary_collect_attrs(struct ast_attr_list attrs, bool canvas, struct slice_set *bound, struct slice_set *called);
void summary_collect_expr(const struct expr *e, struct slice_set *bound, struct slice_set *called);
// ---- contract/syntax/src/scope/view_targets.rs -------------------------------------------------

// The attribute that addresses a mounted module view to its host.
#define VIEW_ADDRESS TEXT("@exact:id")
void view_targets_commands(struct stmt_list *body, void (*visit)(void *context, struct slice, struct expr_list *), void *context);
struct expr_mut_slice_slice_pair_pair_option view_targets_target(struct expr_list *args, struct slice tag);
void view_targets_placed(struct ast_node_list nodes, uint8_t copies, struct slice_slice_u8_map_map slots, struct slice_slice_pair_u8_map *out);
struct expr view_targets_address(struct slice_slice_pair target, struct syntax_span at);
// Whether `target` is an address that `qualify` gave a command and its view.
bool view_targets_is_view_address(const struct expr *target);
// Give each command and the one view it names in its own component an address for the instance.
// Returns the components that need their instance's path.
//
// Lowering checks every target left as written against the whole program: the root's, one whose
// id its component does not place exactly once, and one that a component without such a view
// commands too.
struct slice_set view_targets_qualify(struct ast_file *file);
void view_targets_mark(struct ast_node_list *nodes, struct slice_slice_pair_set targets);
// ---- contract/syntax/src/sequence.rs -----------------------------------------------------------

// The named argument `name`, if written.
const struct expr *sequence_option(const struct sequence *self, struct slice name);
// ---- contract/syntax/src/share.rs --------------------------------------------------------------

// `body` with its repeated calls to functions `is_fn` names bound once.
struct expr share_calls(const struct expr *body, bool (*is_fn)(void *context, struct slice), void *context);
struct expr share(struct expr e, bool (*is_fn)(void *context, struct slice), void *context, uint32_t *next);
// The calls both `a` and `b` always make, except those reading a name the first binds (`bound`).
void share_both(const struct expr *a, const struct expr *b, struct slice_list bound, bool (*is_fn)(void *context, struct slice), void *context, struct expr_list *out);
// An expression's structure without its source positions.
struct slice share_canonical(const struct expr *e);
struct slice_list share_free(const struct expr *e);
// Count each call once. All occurrences matter to inner scopes, but only those without a rebound
// argument can share a binding in this scope.
void share_count(const struct expr *e, bool (*is_fn)(void *context, struct slice), void *context, struct slice_list *bound, struct slice_size_size_pair_map *counts);
// `e` with every occurrence of `key` not under a rebinding of `free` replaced by the name `with`.
struct expr share_replace(struct expr e, struct slice key, struct slice_list free, struct slice with);
bool share_rebinds(struct binds binds, struct slice_list free);
struct expr share_take(struct expr *e);
// ---- contract/syntax/src/spans.rs --------------------------------------------------------------

void during_op_visit_spans(struct during_op *self, void (*visit)(void *context, struct syntax_span *), void *context);
void syntax_span_visit_spans(struct syntax_span *self, void (*visit)(void *context, struct syntax_span *), void *context);
void bool_visit_spans(bool *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void route_param_kind_ast_visit_spans(struct route_param_kind_ast *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void source_profile_visit_spans(enum source_profile *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void param_value_visit_spans(struct param_value *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void module_decl_module_kind_visit_spans(enum module_decl_module_kind *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void collection_op_visit_spans(enum collection_op *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void u32_visit_spans(uint32_t *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void layout_box_visit_spans(struct layout_box *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void property_kind_visit_spans(struct property_kind *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void task_kind_visit_spans(enum task_kind *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void u16_visit_spans(uint16_t *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void u8_visit_spans(uint8_t *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void state_comparison_visit_spans(enum state_comparison *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void tap_form_visit_spans(struct tap_form *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void splice_visit_spans(struct splice *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void secret_value_visit_spans(struct secret_value *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void ast_mutation_mode_visit_spans(enum ast_mutation_mode *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void f64_visit_spans(double *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void size_visit_spans(size_t *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void match_pattern_visit_spans(struct match_pattern *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void layout_operand_visit_spans(struct layout_operand *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void stream_event_visit_spans(struct stream_event *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void consequence_visit_spans(enum consequence *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void fetch_check_visit_spans(struct fetch_check *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void v_next_syntax_visit_spans(struct v_next_syntax *self, void (*visit)(void *context, struct syntax_span *), void *context);
void use_name_visit_spans(struct use_name *self, void (*visit)(void *context, struct syntax_span *), void *context);
void test_decl_visit_spans(struct test_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void theme_decl_visit_spans(struct theme_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void use_decl_visit_spans(struct use_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void part_decl_visit_spans(struct part_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void stmt_match_arm_visit_spans(struct stmt_match_arm *self, void (*visit)(void *context, struct syntax_span *), void *context);
void persist_visit_spans(struct persist *self, void (*visit)(void *context, struct syntax_span *), void *context);
void source_line_visit_spans(struct source_line *self, void (*visit)(void *context, struct syntax_span *), void *context);
void anatomy_visit_spans(struct anatomy *self, void (*visit)(void *context, struct syntax_span *), void *context);
void resource_pages_visit_spans(struct resource_pages *self, void (*visit)(void *context, struct syntax_span *), void *context);
void resource_decl_visit_spans(struct resource_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void color_profile_decl_visit_spans(struct color_profile_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void syntax_error_visit_spans(struct syntax_error *self, void (*visit)(void *context, struct syntax_span *), void *context);
void keyframe_decl_visit_spans(struct keyframe_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void ast_component_visit_spans(struct ast_component *self, void (*visit)(void *context, struct syntax_span *), void *context);
void ast_file_visit_spans(struct ast_file *self, void (*visit)(void *context, struct syntax_span *), void *context);
void members_line_visit_spans(struct members_line *self, void (*visit)(void *context, struct syntax_span *), void *context);
void members_members_visit_spans(struct members_members *self, void (*visit)(void *context, struct syntax_span *), void *context);
void requires_clause_visit_spans(struct requires_clause *self, void (*visit)(void *context, struct syntax_span *), void *context);
void routes_decl_visit_spans(struct routes_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void module_decl_visit_spans(struct module_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void ast_field_visit_spans(struct ast_field *self, void (*visit)(void *context, struct syntax_span *), void *context);
void ast_action_visit_spans(struct ast_action *self, void (*visit)(void *context, struct syntax_span *), void *context);
void route_redirect_decl_visit_spans(struct route_redirect_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void sequence_visit_spans(struct sequence *self, void (*visit)(void *context, struct syntax_span *), void *context);
void style_decl_visit_spans(struct style_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void route_decl_visit_spans(struct route_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void mutation_decl_visit_spans(struct mutation_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void drag_leg_visit_spans(struct drag_leg *self, void (*visit)(void *context, struct syntax_span *), void *context);
void ast_attr_visit_spans(struct ast_attr *self, void (*visit)(void *context, struct syntax_span *), void *context);
void ast_binding_visit_spans(struct ast_binding *self, void (*visit)(void *context, struct syntax_span *), void *context);
void property_decl_visit_spans(struct property_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void ast_enum_decl_visit_spans(struct ast_enum_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void resource_each_visit_spans(struct resource_each *self, void (*visit)(void *context, struct syntax_span *), void *context);
void task_visit_spans(struct task *self, void (*visit)(void *context, struct syntax_span *), void *context);
void collection_partition_visit_spans(struct collection_partition *self, void (*visit)(void *context, struct syntax_span *), void *context);
void fn_decl_visit_spans(struct fn_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void collection_write_visit_spans(struct collection_write *self, void (*visit)(void *context, struct syntax_span *), void *context);
void source_decl_visit_spans(struct source_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void name_spans_visit_spans(struct name_spans *self, void (*visit)(void *context, struct syntax_span *), void *context);
void font_face_decl_visit_spans(struct font_face_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void platform_words_visit_spans(struct platform_words *self, void (*visit)(void *context, struct syntax_span *), void *context);
void component_param_visit_spans(struct component_param *self, void (*visit)(void *context, struct syntax_span *), void *context);
void route_guard_decl_visit_spans(struct route_guard_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void property_line_visit_spans(struct property_line *self, void (*visit)(void *context, struct syntax_span *), void *context);
void syntax_ast_param_visit_spans(struct syntax_ast_param *self, void (*visit)(void *context, struct syntax_span *), void *context);
void variant_decl_visit_spans(struct variant_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void route_query_param_decl_visit_spans(struct route_query_param_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void placeholder_visit_spans(struct placeholder *self, void (*visit)(void *context, struct syntax_span *), void *context);
void fetch_assertion_visit_spans(struct fetch_assertion *self, void (*visit)(void *context, struct syntax_span *), void *context);
void mark_visit_spans(struct mark *self, void (*visit)(void *context, struct syntax_span *), void *context);
void design_source_visit_spans(struct design_source *self, void (*visit)(void *context, struct syntax_span *), void *context);
void tool_visit_spans(struct tool *self, void (*visit)(void *context, struct syntax_span *), void *context);
void collection_syntax_visit_spans(struct collection_syntax *self, void (*visit)(void *context, struct syntax_span *), void *context);
void collection_field_path_visit_spans(struct collection_field_path *self, void (*visit)(void *context, struct syntax_span *), void *context);
void ast_shape_decl_visit_spans(struct ast_shape_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void view_match_arm_visit_spans(struct view_match_arm *self, void (*visit)(void *context, struct syntax_span *), void *context);
void outcome_subject_visit_spans(struct outcome_subject *self, void (*visit)(void *context, struct syntax_span *), void *context);
void served_from_visit_spans(struct served_from *self, void (*visit)(void *context, struct syntax_span *), void *context);
void collection_decl_visit_spans(struct collection_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void enum_match_arm_visit_spans(struct enum_match_arm *self, void (*visit)(void *context, struct syntax_span *), void *context);
void param_attr_visit_spans(struct param_attr *self, void (*visit)(void *context, struct syntax_span *), void *context);
void sound_decl_visit_spans(struct sound_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void deferred_visit_spans(struct deferred *self, void (*visit)(void *context, struct syntax_span *), void *context);
void timeline_decl_visit_spans(struct timeline_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void syntax_params_params_visit_spans(struct syntax_params_params *self, void (*visit)(void *context, struct syntax_span *), void *context);
void font_decl_visit_spans(struct font_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void keyframes_decl_visit_spans(struct keyframes_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void binding_pair_visit_spans(struct binding_pair *self, void (*visit)(void *context, struct syntax_span *), void *context);
void route_path_param_decl_visit_spans(struct route_path_param_decl *self, void (*visit)(void *context, struct syntax_span *), void *context);
void expression_ranges_visit_spans(struct expression_ranges *self, void (*visit)(void *context, struct syntax_span *), void *context);
void test_steps_step_visit_spans(struct test_steps_step *self, void (*visit)(void *context, struct syntax_span *), void *context);
void fetch_failure_visit_spans(enum fetch_failure *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void call_failure_visit_spans(struct call_failure *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void midi_step_visit_spans(struct midi_step *self, void (*arg1)(void *context, struct syntax_span *), void *context);
void stmt_visit_spans(struct stmt *self, void (*visit)(void *context, struct syntax_span *), void *context);
void ast_node_visit_spans(struct ast_node *self, void (*visit)(void *context, struct syntax_span *), void *context);
void type_expr_visit_spans(struct type_expr *self, void (*visit)(void *context, struct syntax_span *), void *context);
void template_part_visit_spans(struct template_part *self, void (*visit)(void *context, struct syntax_span *), void *context);
void expr_visit_spans(struct expr *self, void (*visit)(void *context, struct syntax_span *), void *context);
// Where: the step's line.
struct syntax_span test_steps_step_span(const struct test_steps_step *self);
void property_form_visit_spans(struct property_form *self, void (*visit)(void *context, struct syntax_span *), void *context);
// ---- contract/syntax/src/state.rs --------------------------------------------------------------

// The states a part may name: the runner's (`disabled`, `checked`) and the host's (`active`,
// `hover`, `focus-visible`).
extern const struct slice_list STATE_STATES;
// The attribute a state part's row is carried as: `:disabled background-color` beside the node's
// own attributes, a name no author can write as one.
struct slice state_attr(struct slice state, struct slice property);
// A state part's attribute split into its state (without the `:`) and its row; `None` for any
// other attribute (a part's `::placeholder color` too). A named child's row (`:hover #dot
// opacity`) is `opacity`; `child_of` says whose.
struct slice_slice_pair_option state_of(struct slice attr);
// The `id` of the child that a state part's row styles, where it names one.
struct slice_option state_child_of(struct slice attr);
// Where a state part's row applies: its state, and the child it names (`:hover #dot`).
struct slice_option state_layer(struct slice attr);
struct slice_slice_option_slice_triple_option state_split(struct slice attr);
// ---- contract/syntax/src/test_steps.rs ---------------------------------------------------------

// The choices named in a refusal.
extern const struct slice FETCH_FAILURE_WORDS;
// Read a word from this family's vocabulary.
struct fetch_failure_option fetch_failure_named(struct slice word);
// The choices named in a refusal.
extern const struct slice CALL_FAILURE_KIND_WORDS;
// Read a word from this family's vocabulary.
struct call_failure_kind_option call_failure_kind_named(struct slice word);
// Separate the launch lines from later steps, including faults changed mid-test.
struct test_steps_step_list_test_steps_step_list_pair test_steps_step_split_launch(struct test_steps_step_list steps);
// The measures of a layout box. The last one needs a text baseline.
extern const struct slice_list LAYOUT_MEASURES;
// Every step kind the parser can produce.
extern const struct slice_list TEST_STEPS_STEP_KINDS;
// ---- contract/syntax/src/tool.rs ---------------------------------------------------------------

// The word as written.
struct slice consequence_word(enum consequence self);
// The name of the derive holding clause `clause` (`returns`, `fails`, `available`) of tool
// `tool`: a name no author can write.
struct slice tool_derive(struct slice tool, struct slice clause);
// ---- contract/syntax/src/walk.rs ---------------------------------------------------------------

extern const struct binds BINDS_NONE;
struct binds binds_one(struct slice name);
struct binds binds_slice(struct slice_list names);
// The bound names, in source order.
struct slice_list binds_iter(struct binds self);
// Whether `name` is bound.
bool binds_contains(struct binds self, struct slice name);
// Whether nothing is bound.
bool binds_is_empty(struct binds self);
// The node lists directly under this one, in source order.
struct ast_node_list_list ast_node_child_lists(const struct ast_node *self);
// `Node::child_lists`, mutably.
struct ast_node_list_mut_list ast_node_child_lists_mut(struct ast_node *self);
// `Node::child_lists`, each with the names bound over it.
struct ast_node_list_binds_pair_list ast_node_scoped_child_lists(const struct ast_node *self);
// `Node::scoped_child_lists`, mutably.
struct ast_node_list_mut_binds_pair_list ast_node_scoped_child_lists_mut(struct ast_node *self);
// The nodes directly under this one, in source order.
struct ast_node_ref_list ast_node_children(const struct ast_node *self);
// The expressions this node holds itself, in source order.
struct expr_ref_list ast_node_exprs(const struct ast_node *self);
// Every node in `nodes` and under them, each before the nodes under it and in source order
// otherwise.
struct ast_node_ref_list ast_node_walk(struct ast_node_list nodes);
// The expressions this statement holds itself, in source order. A gate that an outcome `match`
// takes from its resource is not one: normalization writes it.
struct expr_ref_list stmt_exprs(const struct stmt *self);
// `Self::exprs`, mutable.
struct expr_mut_list stmt_exprs_mut(struct stmt *self);
// The blocks directly under this statement, in source order.
struct stmt_list_list stmt_blocks(const struct stmt *self);
// `Self::blocks`, mutable, each with the names bound over it.
struct stmt_list_mut_binds_pair_list stmt_scoped_blocks_mut(struct stmt *self);
// The expressions directly under this one, in source order.
struct expr_ref_list expr_operands(const struct expr *self);
// `Expr::operands`, each with the names bound over it.
struct expr_ref_binds_pair_list expr_scoped_operands(const struct expr *self);
// `Expr::operands`, mutably.
struct expr_mut_list expr_operands_mut(struct expr *self);
// `Expr::scoped_operands`, mutably.
struct expr_mut_binds_pair_list expr_scoped_operands_mut(struct expr *self);
// This expression and every one under it, each before its operands and in source order otherwise.
struct expr_ref_list expr_walk(const struct expr *self);
#endif
