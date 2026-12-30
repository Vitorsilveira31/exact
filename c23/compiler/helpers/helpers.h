// Static plan helpers over `exact-kernel-style` isolated from `exact-plan-analysis` during
// `exact-runner` retirement (LLP 1230 D2).
#ifndef COMPILER_HELPERS_H
#define COMPILER_HELPERS_H
#include "../plan-analysis/plan-analysis.h"

// One reason that an element cannot name or follow a drag.
struct drags_refusal {
    uint32_t node;
    // The end of the diagnostic key, after `host.<name>.`.
    struct slice key;
    struct slice message;
    struct slice hint;
};

// A capability beyond the core, linked into an artifact only when its plan uses it (LLP 1047 §4's
// roster, as each one moves behind its seam).
enum capability : uint8_t {
    // `markup="markdown"` text: its source styled as pieces.
    CAPABILITY_MARKDOWN,
    // Springs and holds: a `transition` that can be a `-exact-spring()`, and the gestures
    // that hold a value (a swipe, a height, transform or reorder drag). CSS plays every other
    // transition.
    CAPABILITY_MOTION,
    // Lists the host windows: a `virtualized` list, or a handler for a list's edges.
    CAPABILITY_COLLECTIONS,
    // Drags a host tracks at every commit: height, transform and reorder handles. A drag
    // holds a value, so it uses motion too.
    CAPABILITY_DRAG,
    // GPU canvas surfaces: a canvas with a surface, or a resource reading a surface's record;
    // the host answers both (the GPU module is loaded).
    CAPABILITY_SURFACES,
    // The router (LLP 1038): a plan that declares `routes`.
    CAPABILITY_ROUTER,
    // `formatDate` and `formatNumber` (LLP 1054.000.003 D8): a plan whose code calls one.
    CAPABILITY_FORMAT,
    // `backgroundMaterial` (LLP 1053.000 D4): the materials table, and on the web its
    // approximation's CSS.
    CAPABILITY_MATERIALS,
    // `backdrop-filter` (LLP 1053.000 D1): its grammar and named refusals.
    CAPABILITY_BACKDROP,
    // `share(…)` (LLP 1069.003): a plan whose code runs the command.
    CAPABILITY_SHARE,
    // `saveFile` and the three file pickers (LLP 1069.010): a plan whose code runs one, or
    // that hears a `drop` of files.
    CAPABILITY_DOCUMENTS,
    // `input type="file"` and `showPicker` (LLP 1069.002): a plan with a file input, or whose
    // code runs the command.
    CAPABILITY_PICKER,
    // Timelines (LLP 1057.003): `-exact-drag-timeline`, the scroll and view timeline rows,
    // `animation-timeline`, `animation-range` and `timeline-scope`, their grammar, lowering,
    // name lookup and placement. A timeline follows a held value or a scroll, so it uses
    // motion too.
    CAPABILITY_TIMELINES,
    // `text-transform` (LLP 1064 D5): its Unicode case mapping, for a plan that binds the
    // row.
    CAPABILITY_TEXT_TRANSFORM,
    // `filter` and `clip-path` (LLP 1055.000 D10, D14): their grammars, for a plan that binds
    // either row.
    CAPABILITY_EFFECTS,
    // CSS animations (LLP 1055 D5): the `animation` shorthand's and `@keyframes`' grammars,
    // for a plan that declares keyframes or binds `animation` or `-exact-exit-animation`.
    CAPABILITY_ANIMATIONS,
    // Gradient grammars (LLP 1066, LLP 1077 D2), for a plan that binds `background-image` or
    // `mask-image`.
    CAPABILITY_GRADIENTS,
    // CSS grid's track, placement and keyword grammars, for a plan that binds any of the six
    // grid rows.
    CAPABILITY_GRID,
    // `frame` and `measure` (LLP 1051.000): a plan whose actions read geometry. Native hosts
    // answer from the kernel; the web links a synchronous import the page answers.
    CAPABILITY_GEOMETRY,
    // `env(viewport-segment-*)` lengths (LLP 1078 D3): the segment grammar, resolution and
    // wire decode, for a plan whose strings name a segment. The fold's `exactViewport` fields
    // are the core's.
    CAPABILITY_SEGMENTS,
    // `data-*` words (LLP 1075.003 §3.3): a plan that binds `dataset`. The web writes each
    // word as its own attribute.
    CAPABILITY_DATASET,
    // A navigation root's tabs (LLP 1075.003 §3.7): a plan that binds `aria-controls`. The
    // web's document shows each tab's stack.
    CAPABILITY_TABS,
    // A native grouped list: a `list` whose appearance is `auto`, which Contract marks with
    // `listStyle` (LLP 1084 D2). A native host draws it with the platform's list; the web
    // draws its authored nodes, so the web links nothing for it (LLP 1047.001 D2).
    CAPABILITY_GROUPED_LISTS,
    // The host's I/O: the requests a data source makes (fetch, sockets, files, SQLite) and
    // the kept secrets and answers it stores. A plan uses it for kept answers and surface
    // records. An app's grants link it too, which the bake reads (LLP 1047.001). The browser
    // does its own, so the web links nothing for it.
    CAPABILITY_IO,
    // What a native engine plays that CSS plays on the web: a `transition`, a
    // `-exact-layout-transition` or a shared element's flight. A native host's motion engine
    // moves them; without them it only settles values (LLP 1047.001). The browser plays them,
    // so the web links nothing for it.
    CAPABILITY_TRANSITIONS,
    // iOS's photo picker (LLP 1047.001.000 E): a file input whose `accept` is only images and
    // videos, or is computed. Linking it costs every launch PhotosUI's images, so a document
    // input does not; the picker itself is `Capability::Picker`.
    CAPABILITY_MEDIA_PICKER,
    // The sign-in sheet behind `openAuthSession` (LLP 1047.001.000 E): never set by a plan,
    // since a data source's requests are the source's; the bake links it for an app whose
    // grants name `auth.session`, and a manifest's `link` may name it.
    CAPABILITY_AUTH_SESSION,
    // A text's numerals rolling as they change, per glyph (`-exact-content-transition`, LLP
    // 1077 D15): on Apple, SwiftUI's numeric text, whose framework an app links only for this
    // (LLP 1115.003 D3). A plan uses it when it binds the row.
    CAPABILITY_NUMERALS,
    // A date or time control (`input type="date"`, `"time"` or `"datetime-local"`): on
    // Android its picker is Compose Material 3's, which an app links only for it (LLP
    // 1115.001.000 D2). Every other host shows its platform's own picker and links nothing
    // for it.
    CAPABILITY_DATES,
    // SQL storage, selected by a data module's `sqlite.open` grants or by the manifest's
    // `link`, since requests live below the plan.
    CAPABILITY_SQLITE,
    // A tip over an element (`tip`, LLP 1035.006.000): on Apple, TipKit's popover, whose
    // frameworks (TipKit, SwiftUI) an app links only for it. Hosts with no tip system show
    // none and link nothing for it.
    CAPABILITY_TIPS,
    // `box-shadow` and `text-shadow` grammars (LLP 1077 D3, D4).
    CAPABILITY_SHADOWS,
    // `corner-shape`'s grammar (LLP 1077 D1).
    CAPABILITY_CORNERS,
    // `rotate`'s angle and axis grammars (LLP 1077 D8).
    CAPABILITY_ROTATE,
    // `-webkit-text-stroke`'s shorthand grammar (LLP 1077 D7).
    CAPABILITY_TEXT_STROKE,
    // `-exact-symbol-palette`'s grammar (LLP 1077 D10).
    CAPABILITY_SYMBOL_PALETTE,
    // Locked secrets (LLP 1133.010 D16), selected by `secret.keep` grants with a presence
    // policy, including names whose protection is optional.
    CAPABILITY_PRESENCE,
};

// A set of capabilities.
struct uses_uses {
    uint64_t value;
};

struct drags_refusal_list {
    struct drags_refusal *at;
    uint32_t count, room;
};

struct capability_x37 {
    enum capability at[37];
};

struct capability_list {
    enum capability *at;
    uint32_t count, room;
};

#include "support.h"

// ---- plan/kernel-helpers/src/drags.rs ----------------------------------------------------------

// The timelines that a style of one element names. `none` names nothing.
struct slice_set drags_names(const struct plan *plan, const struct nodes_row *node, enum generated_style_id id);
struct slice_set drags_all_names(const struct plan *plan, enum generated_style_id id);
// The names of the plan's drag timelines.
struct slice_set drags_dragged(const struct plan *plan);
// Each element that names a drag it does not make, or follows one it cannot.
struct drags_refusal_list drags_refusals(const struct plan *plan);
// ---- plan/kernel-helpers/src/head.rs -----------------------------------------------------------

extern const struct generated_prop_id_list HELPERS_HEAD_FIELDS;
// ---- plan/kernel-helpers/src/uses.rs -----------------------------------------------------------

// Every capability, in bit order.
extern const struct capability_list CAPABILITY_ALL;
// The name an entry, a refusal and a report use.
struct slice capability_name(enum capability self);
uint64_t capability_bit(enum capability self);
// The core alone.
extern const struct uses_uses USES_USES_NONE;
// This set and `capability`.
struct uses_uses uses_uses_with(struct uses_uses self, enum capability capability);
// Whether the set holds `capability`.
bool uses_uses_has(struct uses_uses self, enum capability capability);
// What this set holds that `linked` doesn't.
struct uses_uses uses_uses_beyond(struct uses_uses self, struct uses_uses linked);
// Whether the set is the core alone.
bool uses_uses_is_empty(struct uses_uses self);
#endif
