// contract/lower/src/routes/place.rs
#include "../lower.h"

static const struct slice PLACE_PLAIN_1[] = {
    TEXT("view"), TEXT("box"),     TEXT("column"), TEXT("row"),     TEXT("main"),  TEXT("header"),
    TEXT("nav"),  TEXT("section"), TEXT("footer"), TEXT("article"), TEXT("aside"),
};
const struct slice_list PLACE_PLAIN = {(void *)PLACE_PLAIN_1, 11, 0};

// The first attribute named `name`, or null.
static const struct ast_attr *place_attr_first(struct ast_attr_list attrs, const char *name) {
    EACH (a, attrs)
        if (slice_is(a->name, name))
            return a;
    return nullptr;
}

// The last attribute named `name`, or null: the one that counts when a name is written twice.
static const struct ast_attr *place_attr_last(struct ast_attr_list attrs, const char *name) {
    EACH_BACK (a, attrs)
        if (slice_is(a->name, name))
            return a;
    return nullptr;
}

static bool place_has_attr(struct ast_attr_list attrs, const char *name) {
    return place_attr_first(attrs, name) != nullptr;
}

static bool place_any_covers_sides(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (place_covers_sides(a))
            return true;
    return false;
}

// Whether a route's bar is drawn: its `navigationBar` is unwritten, or every literal mode it can take is not "none".
static bool place_bar_child(struct ast_attr_list attrs) {
    const struct ast_attr *bar = place_attr_last(attrs, "navigationBar");
    if (!bar)
        return true;
    struct slice_syntax_span_pair_list_option modes = shorthands_literals(&bar->value);
    if (!modes.some)
        return false;
    EACH (mode, modes.value)
        if (slice_is(mode->first, "none"))
            return false;
    return true;
}

// The attributes of `attrs` with a `background-color` row of `ground` first: the compiler's row, pushed before
// the author's, so the author's own `background-color` wins.
static struct ast_attr_list place_with_ground(struct ast_attr_list attrs, struct slice ground,
                                              struct syntax_span span) {
    struct ast_attr role = {
        .name = TEXT("background-color"),
        .value = {.kind = EXPR_STR, .str = {ground, span}},
        .span = span,
        .written = IMPLIED,
    };
    struct ast_attr_list out = ast_attr_list_clone(attrs);
    INSERT(&out, 0, role);
    return out;
}

// place.rs:34-38
const struct ast_attr *place_split_placeholder(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (slice_is(a->name, "navigationSplit") && a->value.kind == EXPR_STR
            && slice_is(a->value.str.text, "placeholder"))
            return a;
    return nullptr;
}

// place.rs:41-45
bool nav_place_is_root(const struct nav_place *self, bool first_root, struct ast_attr_list attrs) {
    return first_root && self->kind == NAV_PLACE_OUTSIDE && place_has_attr(attrs, "navigationKey");
}

// place.rs:53-70
struct ast_attr_list_option nav_place_unnamed(const struct nav_place *self, bool first_root,
                                              struct ast_attr_list attrs, struct syntax_span span) {
    if (!nav_place_is_root(self, first_root, attrs) || place_has_attr(attrs, "navigationBack"))
        return (struct ast_attr_list_option){};
    struct ast_attr_list copy = ast_attr_list_clone(attrs);
    PUSH(&copy, ((struct ast_attr){
                    .name = TEXT("navigationBack"),
                    .value = {.kind = EXPR_STR, .str = {TEXT(""), span}},
                    .span = span,
                    .written = IMPLIED,
                }));
    return (struct ast_attr_list_option){true, copy};
}

// place.rs:85-106
struct ast_attr_list_option nav_place_grouped_page(const struct nav_place *self, struct slice tag,
                                                   struct ast_attr_list attrs, struct ast_node_list children,
                                                   struct syntax_span span) {
    if (!nav_place_is_route(self, attrs) || place_has_attr(attrs, "background-color")
        || !place_scrolls_a_grouped_list(tag, attrs, children))
        return (struct ast_attr_list_option){};
    return (struct ast_attr_list_option){
        true, place_with_ground(attrs, metrics_grouped(TEXT("page-ground")), span)};
}

// place.rs:121-141
struct ast_attr_list_option nav_place_sheet_page(const struct nav_place *self, struct ast_attr_list attrs,
                                                 struct syntax_span span) {
    bool route = nav_place_is_route(self, attrs);
    const struct ast_attr *modal = place_attr_last(attrs, "navigationPresentation");
    if (!route || place_has_attr(attrs, "background-color") || !modal || modal->value.kind != EXPR_STR
        || !slice_is(modal->value.str.text, "modal"))
        return (struct ast_attr_list_option){};
    return (struct ast_attr_list_option){true, place_with_ground(attrs, TEXT("-exact-background"), span)};
}

// place.rs:143-151
bool nav_place_may_cover(const struct nav_place *self, struct ast_node_list roots) {
    return (self->kind == NAV_PLACE_IN_ROUTE && self->in_route.cover_sides)
           || grouped_may_cover_viewport(roots);
}

// place.rs:153-164
bool nav_place_primary_scroll(const struct nav_place *self, struct ast_attr_list attrs) {
    if (self->kind != NAV_PLACE_IN_ROUTE || !self->in_route.scroll.some)
        return false;
    const struct ast_attr *id = place_attr_last(attrs, "id");
    return id && id->value.kind == EXPR_STR && slice_equal(id->value.str.text, self->in_route.scroll.value);
}

// place.rs:168-173
bool nav_place_is_route(const struct nav_place *self, struct ast_attr_list attrs) {
    return (self->kind == NAV_PLACE_ROOT_CHILD || self->kind == NAV_PLACE_PANEL_CHILD)
           && place_has_attr(attrs, "navigationKey") && !place_has_attr(attrs, "navigationBack");
}

// place.rs:177-401
bool nav_place_enter(const struct nav_place *self, bool first_root, struct slice tag,
                     struct ast_attr_list attrs, struct ast_node_list children, struct syntax_span span,
                     struct nav_place *out, struct lower_error *error) {
    bool keyed = place_has_attr(attrs, "navigationKey");
    bool back = place_has_attr(attrs, "navigationBack");
    bool root = nav_place_is_root(self, first_root, attrs);
    if (keyed && back && !root)
        return error_err(TEXT("lower-route-place"),
                         TEXT("`navigationKey` with `navigationBack` marks a navigation root, which must be "
                              "the app view's first element, "
                              "outside any wrapper, branch or existing navigation root. Move the pair onto "
                              "that first element and put the "
                              "keyed screens directly inside it or its linked tabpanels "
                              "(docs/recipes/navigation-stack.md)"),
                         place_attr_first(attrs, "navigationBack")->span, error);
    // @ref LLP 1115.000 D5.2 — the bar is each route's, so `navigationBar` is a route's word: on the root or on a box inside a screen no host
    // reads it, and the screen would keep the bar it meant to drop.
    if (place_has_attr(attrs, "navigationBar") && (!keyed || back)) {
        struct slice on = keyed ? TEXT("the navigation root") : TEXT("an element with no `navigationKey`");
        const struct ast_attr *bar = place_attr_first(attrs, "navigationBar");
        return error_err(
            TEXT("lower-route-bar"),
            format("`navigationBar` is on {}, where no host reads it: it belongs to a route (an element with "
                   "a `navigationKey`, "
                   "a child of the navigation root or of a linked `role=\"tabpanel\"` in it) and says "
                   "whether that one screen "
                   "shows the platform's navigation bar. Move it onto each route that draws its own chrome "
                   "(docs/recipes/navigation-stack.md)",
                   on),
            bar ? bar->span : span, error);
    }
    // Only a route is presented. gradebook wrote `navigationPresentation="modal"` on the
    // root of a form component its stack drew with no `navigationKey`: every host drew
    // the form in place, and on iOS its header sat under the status bar, where Save and
    // Cancel got no touches.
    const struct ast_attr *presented = place_attr_last(attrs, "navigationPresentation");
    if (presented && !keyed && !(presented->value.kind == EXPR_STR && presented->value.str.text.length == 0))
        return error_err(TEXT("lower-route-place"),
                         format("`navigationPresentation` is on a `{}` with no `navigationKey`, which is no "
                                "route, so no host presents it: "
                                "it is drawn in place, and on iOS what it draws at the screen's top sits "
                                "under the status bar, where its "
                                "buttons get no touches. A sheet is a route: write `navigationKey` (the "
                                "entry's id, `${{e.id}}`) and "
                                "`navigationPresentation` on the stack's child that draws this; or pass the "
                                "id into this component and "
                                "write `navigationKey` here beside it (docs/recipes/edit-sheet.md)",
                                tag),
                         presented->span, error);
    const struct ast_attr *selection = place_attr_first(attrs, "navigationSelectedDetent");
    const struct ast_attr *request = place_attr_first(attrs, "navigationDetentRequest");
    if (request && !selection)
        return error_err(TEXT("lower-attr-value"),
                         TEXT("navigationDetentRequest needs navigationSelectedDetent on the same route"),
                         request->span, error);
    if (selection && !nav_place_is_route(self, attrs))
        return error_err(TEXT("lower-attr-value"),
                         TEXT("navigationSelectedDetent belongs on the keyed root of a sheet route"),
                         selection->span, error);
    // A sheet opens at one of its own heights, which its route says; a
    // list the compiler cannot read is given the benefit of the doubt
    // (iOS journals a miss).
    const struct ast_attr *initial = place_attr_last(attrs, "navigationInitialDetent");
    if (initial) {
        if (!nav_place_is_route(self, attrs))
            return error_err(TEXT("lower-attr-value"),
                             TEXT("`navigationInitialDetent` is read only on a route (an element with a "
                                  "`navigationKey`, a child of the "
                                  "navigation root or of a linked `role=\"tabpanel\"` in it), beside its "
                                  "`navigationDetent`: move both "
                                  "onto the sheet's route"),
                             initial->span, error);
        // Empty, as `navigationDetent=""` is, it is unsaid: the first.
        if (initial->value.kind == EXPR_STR && initial->value.str.text.length
            && !detents_detent_word(initial->value.str.text))
            return error_err(TEXT("lower-attr-value"),
                             TEXT("`navigationInitialDetent` takes one word of the route's "
                                  "`navigationDetent`, the height its sheet opens at"),
                             initial->span, error);
        const struct ast_attr *detents = place_attr_last(attrs, "navigationDetent");
        // The words, and whether the route wrote them.
        bool known = true, written = false;
        struct slice heights = TEXT("large");
        if (detents && detents->value.kind == EXPR_STR && slice_trim(detents->value.str.text).length) {
            heights = detents->value.str.text;
            written = true;
        } else if (detents && detents->value.kind != EXPR_STR) {
            known = false;
        }
        if (known && initial->value.kind == EXPR_STR) {
            struct slice word = initial->value.str.text;
            if (word.length && !slice_list_has(slice_split(heights, TEXT(" ")), word)) {
                struct slice said = written ? format("`navigationDetent=\"{}\"`", heights)
                                            : TEXT("`large` alone, as the route says no `navigationDetent`");
                return error_err(TEXT("lower-attr-value"),
                                 format("`navigationInitialDetent=\"{}\"` is not one of this sheet's "
                                        "heights, {}; it names the one of "
                                        "them the sheet opens at",
                                        word, said),
                                 initial->span, error);
            }
        }
    }
    // @ref LLP 1116.006 D2 — the split's placeholder is a box in the root route; a route
    // marked so would never show.
    const struct ast_attr *placeholder = place_split_placeholder(attrs);
    if (placeholder && keyed)
        return error_err(TEXT("lower-attr-value"),
                         TEXT("`navigationSplit=\"placeholder\"` marks a box inside the stack's root route, "
                              "which a wide window shows in the "
                              "detail pane while nothing is selected; on a route it would hide the route. "
                              "Put it on a box in the route "
                              "(docs/recipes/navigation-stack.md)"),
                         placeholder->span, error);
    if (root) {
        struct slice_list path = {};
        PUSH(&path, tag);
        struct expr_list_bool_pair linked = place_linked_tabs(children);
        if (linked.second)
            *out = (struct nav_place){.kind = NAV_PLACE_TABBED_ROOT_CHILD,
                                      .tabbed_root_child = {path, linked.first}};
        else
            *out = (struct nav_place){.kind = NAV_PLACE_ROOT_CHILD, .root_child = {path, linked.first}};
        return true;
    }
    if (keyed && self->kind == NAV_PLACE_OUTSIDE) {
        *out = (struct nav_place){.kind = NAV_PLACE_OUTSIDE};
        return true;
    }
    if (keyed && self->kind == NAV_PLACE_IN_ROOT) {
        struct slice_list p = self->in_root.first;
        struct slice inside = slice_join(p, TEXT(" > "));
        // The author wrote the `outlet`, not the key it gives each screen.
        const struct ast_attr *key = nullptr;
        EACH (a, attrs)
            if (slice_is(a->name, "navigationKey") && a->written == IMPLIED) {
                key = a;
                break;
            }
        if (key)
            return error_err(TEXT("lower-route-place"),
                             format("the `outlet` that draws this `{}` is inside `{}`, where no host finds "
                                    "its screens. Put the `outlet` "
                                    "directly in `{}`. Only an app with tabs has a box around it, beside a "
                                    "`role=\"tablist\"` whose tabs "
                                    "name their panels in `aria-controls`",
                                    tag, inside, p.at[0]),
                             key->span, error);
        return error_err(
            TEXT("lower-route-place"),
            format("this `{}` has a `navigationKey` but sits at `{} > {}`; the hosts find a route only as a "
                   "child of the "
                   "navigation root (the app view's first element, carrying `navigationKey`) or of a linked "
                   "`role=\"tabpanel\"` in it, so this one is never shown. Put the route directly in the "
                   "root or a linked "
                   "panel; move any wrapper's layout onto the route or inside it "
                   "(docs/site/pages/navigation.md)",
                   tag, inside, tag),
            span, error);
    }
    if (keyed && self->kind == NAV_PLACE_TABBED_ROOT_CHILD) {
        // @ref LLP 1116.020 D2 — 's contacts took its add sheet out of the
        // tab's stack and drew it beside the tabs: no host presented it, and its
        // header sat under the status bar with Save and Cancel dead.
        const struct ast_attr *modal = place_attr_last(attrs, "navigationPresentation");
        struct slice sheet = modal ? TEXT(" (a `navigationPresentation=\"modal\"` here is no sheet: it is "
                                          "drawn over the page, its header under the status bar)")
                                   : TEXT("");
        return error_err(TEXT("lower-route-place"),
                         format("this `{}` has a `navigationKey` beside the root's tabpanels; with tabs "
                                "every host finds routes only among "
                                "a tabpanel's children, so this one is never a route{}. Render it in the "
                                "tab's stack, in the panel's "
                                "`for e in t.stack` with the other routes and not filtered out of it: a "
                                "modal route there is presented as "
                                "a sheet over the tabs (docs/site/pages/navigation.md)",
                                tag, sheet),
                         modal ? modal->span : span, error);
    }
    if (keyed && self->kind == NAV_PLACE_IN_ROUTE)
        return error_err(
            TEXT("lower-route-place"),
            format("this `{}` has a `navigationKey` inside another route; a route is a child of the "
                   "navigation root or of a "
                   "linked `role=\"tabpanel\"` in it, never of a route, so no host would show it",
                   tag),
            span, error);
    if (keyed) {
        struct slice_option scroll;
        if (!place_check_scroll(tag, attrs, children, &scroll, error))
            return false;
        *out = (struct nav_place){.kind = NAV_PLACE_IN_ROUTE,
                                  .in_route = {
                                      scroll,
                                      place_bar_child(attrs),
                                      place_any_covers_sides(attrs),
                                  }};
        return true;
    }
    // A computed role or link may name a tabpanel; a literal mismatch cannot.
    const struct ast_attr *role = place_attr_last(attrs, "role");
    bool panel = role && (role->value.kind != EXPR_STR || slice_is(role->value.str.text, "tabpanel"));
    struct slice_list p;
    struct expr_list tabs;
    switch (self->kind) {
    case NAV_PLACE_ROOT_CHILD:
        p = self->root_child.first;
        tabs = self->root_child.second;
        break;
    case NAV_PLACE_TABBED_ROOT_CHILD:
        p = self->tabbed_root_child.first;
        tabs = self->tabbed_root_child.second;
        break;
    case NAV_PLACE_PANEL_CHILD:
        p = self->panel_child.first;
        tabs = self->panel_child.second;
        break;
    case NAV_PLACE_IN_ROOT:
        p = self->in_root.first;
        tabs = self->in_root.second;
        break;
    case NAV_PLACE_IN_ROUTE:
        *out = (struct nav_place){.kind = NAV_PLACE_IN_ROUTE,
                                  .in_route = {
                                      self->in_route.scroll,
                                      false,
                                      self->in_route.cover_sides || place_any_covers_sides(attrs),
                                  }};
        return true;
    default:
        *out = (struct nav_place){.kind = NAV_PLACE_OUTSIDE};
        return true;
    }
    const struct ast_attr *id = place_attr_last(attrs, "id");
    bool names_tab = false;
    if (panel && id)
        EACH (tab, tabs)
            if (place_may_name(tab, &id->value)) {
                names_tab = true;
                break;
            }
    struct slice_list path = slice_list_clone(p);
    PUSH(&path, tag);
    if (names_tab)
        *out =
            (struct nav_place){.kind = NAV_PLACE_PANEL_CHILD, .panel_child = {path, expr_list_clone(tabs)}};
    else
        *out = (struct nav_place){.kind = NAV_PLACE_IN_ROOT, .in_root = {path, expr_list_clone(tabs)}};
    return true;
}
