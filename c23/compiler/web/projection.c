// web/src/projection/element.rs, nodes.rs, props.rs and head.rs
#include "cold-controls.h"
#include "login-form.h"
#include "route-loading.h"
#include "projection.h"
#include "symbol.h"
#include "paint-parts.h"
#include "preview.h"
#include "closure.h"
#include "css-sheet.h"
#include "select.h"
#include "viewport-pointer.h"
#include "world.h"
#include "drawing.h"
#include "actions.h"
#include "head.h"
#include "development.h"
#include "shortcuts.h"
#include "tab-keys.h"
#include "tooltip.h"
#include "live-styles.h"
#include "markdown.h"
#include "editor.h"
#include "field-input.h"
#include "decorations.h"
#include "media.h"
#include "module-views.h"
#include "modules.h"
#include "persistence.h"
#include "routes.h"
#include "route-modal.h"
#include "route-split.h"
#include "scroll.h"
#include "list-window.h"
#include "vector.h"
#include "../lower/dataset.h"
#include "../../engine/number.h"
#include "img-dims.h"

struct web_prop {
    enum generated_prop_id id;
    struct plan_value value;
    struct plan_code expr;
};
LIST(web_props, struct web_prop);

static struct plan_value_option property(struct web_props props, enum generated_prop_id id) {
    EACH (prop, props)
        if (prop->id == id)
            return (struct plan_value_option){true, prop->value};
    return (struct plan_value_option){};
}

static struct slice_option string_prop(struct web_props props, enum generated_prop_id id) {
    struct plan_value_option value = property(props, id);
    return value.some ? plan_value_as_str(&value.value) : (struct slice_option){};
}

// A list without a window rail lets the browser skip its offscreen rows. Each
// list owns its estimate so a nested list can also be a row of its parent.
static bool list_attributes(struct web_projection *context, uint32_t site, struct web_props props,
                            struct builder *css, struct slice *error) {
    struct plan_value_option enabled = property(props, GENERATED_PROP_ID_VIRTUALIZED);
    enum generated_prop_id estimate = web_list_estimate(context->plan, site);
    struct plan_value_option size = property(props, estimate);
    if ((enabled.some && enabled.value.kind != PLAN_VALUE_BOOL)
        || (size.some && size.value.kind != PLAN_VALUE_NUMBER)) {
        *error = TEXT("A list needs a Boolean virtualized flag and a numeric estimated item size");
        return false;
    }
    struct web_page *page = &context->page;
    if (size.some)
        web_attribute(&page->markup, TEXT("data-exact-estimate"), plan_value_text(&size.value));
    if (!enabled.some)
        return true;
    web_attribute(&page->markup, TEXT("data-exact-list"), enabled.value.bool_ ? TEXT("true") : TEXT("false"));
    if (!web_list_styles_rows(context->plan, site))
        return true;
    bool width = estimate == GENERATED_PROP_ID_ESTIMATED_ITEM_WIDTH;
    web_attribute(&page->markup, TEXT("data-exact-rows"), format("{}", site));
    if (u32_set_add(&page->scroll.contained_lists, site))
        put_format(&page->look_css,
                   "[data-exact-list=true][data-exact-rows=\"{}\"]>*{{content-visibility:auto;"
                   "contain-intrinsic-size:auto var(--exact-estimate-{},32px){};flex-shrink:0}}",
                   site, site, width ? TEXT(" 0") : TEXT(""));
    if (size.some)
        put_format(css, "--exact-estimate-{}:{}px;", site, plan_value_text(&size.value));
    return true;
}

// Atom faces reach the plan as records. The Markdown reader takes named JSON fields.
static bool atom_faces(struct plan_value *value, struct slice *error) {
    if (value->kind != PLAN_VALUE_LIST) {
        *error = TEXT("atomFaces needs a list of AtomFace records");
        return false;
    }
    struct json_list faces = {};
    EACH (face, value->list) {
        if (face->kind != PLAN_VALUE_RECORD || face->record.count != ATOM_FACE_FIELDS.count) {
            *error = TEXT("atomFaces needs an AtomFace record for each entry");
            return false;
        }
        struct json item = json_object();
        for (uint32_t i = 0; i < face->record.count; i++) {
            struct slice_option field = plan_value_as_str(&face->record.at[i]);
            if (!field.some) {
                *error = format("AtomFace.{} needs text", ATOM_FACE_FIELDS.at[i]);
                return false;
            }
            if (field.value.length)
                json_set(&item, ATOM_FACE_FIELDS.at[i], json_text(field.value));
        }
        PUSH(&faces, item);
    }
    *value = plan_value_str(json_print(json_array(faces)));
    return true;
}

bool web_inert_prop(enum generated_prop_id id) {
    switch (id) {
    case GENERATED_PROP_ID_NAVIGATION_SPLIT:
    case GENERATED_PROP_ID_NAVIGATION_HISTORY:
    case GENERATED_PROP_ID_NAVIGATION_BACK:
    case GENERATED_PROP_ID_NAVIGATION_BAR:
    case GENERATED_PROP_ID_NAVIGATION_SCROLL:
    case GENERATED_PROP_ID_SCROLL_RESTORATION:
    case GENERATED_PROP_ID_SCROLL_CLIP_MARGIN:
    case GENERATED_PROP_ID_NAVIGATION_SOURCE:
    case GENERATED_PROP_ID_NAVIGATION_GRABBER:
    case GENERATED_PROP_ID_NAVIGATION_SELECTED_DETENT:
    case GENERATED_PROP_ID_NAVIGATION_DETENT_REQUEST:
    case GENERATED_PROP_ID_TAB_BAR_MINIMIZE:
    case GENERATED_PROP_ID_TOOLBAR_PLACEMENT:
    case GENERATED_PROP_ID_MENU_PLACEMENT:
    case GENERATED_PROP_ID_MENU_ORDER:
    case GENERATED_PROP_ID_GROUPED_ACTION:
    case GENERATED_PROP_ID_LIST_ROWS:
    case GENERATED_PROP_ID_KEYBOARD_DISMISS_MODE:
    case GENERATED_PROP_ID_SCROLL_INSET_ADJUSTMENT:
    case GENERATED_PROP_ID_SCROLL_INDICATOR_ADJUSTMENT:
    case GENERATED_PROP_ID_SCROLL_CONTENT_INSET:
    case GENERATED_PROP_ID_SCROLL_VERTICAL_INDICATOR_INSETS:
    case GENERATED_PROP_ID_SCROLL_HORIZONTAL_INDICATOR_INSETS:
    case GENERATED_PROP_ID_LAYOUT_MARGINS:
    case GENERATED_PROP_ID_DIRECTIONAL_LAYOUT_MARGINS:
    case GENERATED_PROP_ID_PRESERVES_SUPERVIEW_LAYOUT_MARGINS:
    case GENERATED_PROP_ID_INSETS_LAYOUT_MARGINS_FROM_SAFE_AREA:
    case GENERATED_PROP_ID_RESPECTS_SYSTEM_MINIMUM_LAYOUT_MARGINS:
    case GENERATED_PROP_ID_BUTTON_STYLE:
    // The browser paints a popover's default surface within its own box.
    case GENERATED_PROP_ID_DEFAULT_SURFACE:
    case GENERATED_PROP_ID_GLASS_GROUP:
    case GENERATED_PROP_ID_SAFE_AREA_EXTEND:
    case GENERATED_PROP_ID_FOCUS_GUIDE:
    case GENERATED_PROP_ID_HATCH:
    case GENERATED_PROP_ID_HEIGHT_DRAG_FOR:
    case GENERATED_PROP_ID_FONT_SHORTHAND:
    case GENERATED_PROP_ID_TEXT_REPLACEMENT:
    case GENERATED_PROP_ID_SMART_DASHES:
    case GENERATED_PROP_ID_SMART_QUOTES:
    case GENERATED_PROP_ID_VIEWPORT_FIT:
    case GENERATED_PROP_ID_INTERACTIVE_WIDGET:
        return true;
    default:
        return false;
    }
}

static bool evaluate_props(struct web_projection *context, const struct nodes_row *node,
                           struct web_props *props, struct slice *error) {
    const struct plan *plan = context->plan;
    EACH (binding, sites_node_bindings(plan, node)) {
        if (binding->kind == BINDING_KIND_STYLE)
            continue;
        enum generated_prop_id id = binding->id;
        if ((node->node_type == GENERATED_NODE_TYPE_NATIVE_VIEW
             && (id == GENERATED_PROP_ID_NATIVE_VIEW_MODULE_NAME || id == GENERATED_PROP_ID_NATIVE_VIEW_PROPS))
            || (web_inert_prop(id) && id != GENERATED_PROP_ID_NAVIGATION_SPLIT
                && id != GENERATED_PROP_ID_NAVIGATION_HISTORY)
            || id == GENERATED_PROP_ID_DECORATIONS || id == GENERATED_PROP_ID_DECORATION_STYLES
            || web_scroll_offset(id)) {
            web_closure_prop(context, (uint32_t)(node - plan->nodes.at), id);
            continue;
        }
        if (plan->router.some && !binding->written && !node->parent.some && !node->arm.some
            && id == GENERATED_PROP_ID_NAVIGATION_KEY)
            continue;
        struct plan_value value;
        // A hidden row may have no valid input until its first live turn.
        if ((id == GENERATED_PROP_ID_HREF || id == GENERATED_PROP_ID_SRC
             || id == GENERATED_PROP_ID_POSTER || id == GENERATED_PROP_ID_TEXT)
            && web_defer_binding(context, binding->expr))
            value = plan_value_str(TEXT(""));
        else
            TRY(web_evaluate_prop(context, binding->expr, &value, error));
        if (value.kind == PLAN_VALUE_OPTION) {
            if (!value.option)
                continue;
            value = *value.option;
        }
        if (id == GENERATED_PROP_ID_ATOM_FACES)
            TRY(atom_faces(&value, error));
        // PropList iterates by PropId, preserving the order of repeated dataset bindings.
        uint32_t at = props->count;
        while (at && props->at[at - 1].id > id)
            at--;
        INSERT(props, at, ((struct web_prop){id, value, binding->expr}));
    }
    return true;
}

static void image(struct web_projection *context, uint32_t site, struct slice source, struct slice url,
                  struct web_props props, struct builder *css) {
    struct web_page *page = &context->page;
    const struct plan *plan = context->plan;
    struct slice_option priority = string_prop(props, GENERATED_PROP_ID_FETCHPRIORITY);
    bool high = priority.some && slice_is(priority.value, "high");
    if (high && source.length && url.length && page->preloads.count < 2
        && !slice_list_has(page->preloads, url))
        PUSH(&page->preloads, url);
    if (!property(props, GENERATED_PROP_ID_ACCESSIBILITY_LABEL).some
        && !property(props, GENERATED_PROP_ID_ACCESSIBILITY_LABELLED_BY).some
        && !property(props, GENERATED_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN).some)
        web_attribute(&page->markup, TEXT("alt"), TEXT(""));
    struct slice_option loading = string_prop(props, GENERATED_PROP_ID_LOADING);
    struct slice_option hint =
        sites_literal_text(plan, &plan->nodes.at[site], GENERATED_PROP_ID_FETCHPRIORITY);
    bool eager = hint.some && slice_is(hint.value, "high");
    web_attribute(&page->markup, TEXT("loading"),
                  loading.some ? loading.value
                  : eager      ? TEXT("eager")
                               : TEXT("lazy"));
    if (!string_prop(props, GENERATED_PROP_ID_DECODING).some)
        web_attribute(&page->markup, TEXT("decoding"), TEXT("async"));
    struct web_img_policy policy = {};
    if (web_image_policy(plan, site, TEXT("img"), source, &context->assets, &policy))
        put_format(&page->markup, " width=\"{}\" height=\"{}\"", policy.width, policy.height);
    if (policy.auto_css.length)
        put(css, policy.auto_css);
    if (url.length || !web_head_hidden(context))
        web_attribute(&page->markup, TEXT("src"), url);
}

static bool decorative_image(const struct plan *plan, const struct nodes_row *node, struct web_props props) {
    if (property(props, GENERATED_PROP_ID_ACCESSIBILITY_ROLE).some
        || property(props, GENERATED_PROP_ID_ACCESSIBILITY_LABEL).some
        || property(props, GENERATED_PROP_ID_ACCESSIBILITY_LABELLED_BY).some
        || property(props, GENERATED_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN).some
        || property(props, GENERATED_PROP_ID_TITLE).some || property(props, GENERATED_PROP_ID_TAB_INDEX).some)
        return false;
    struct u32_option parent = node->parent, arm = node->arm;
    while (parent.some || arm.some) {
        if (!parent.some) {
            const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
            parent = region->parent;
            arm = region->arm;
            continue;
        }
        node = &plan->nodes.at[parent.value];
        if (node->node_type == GENERATED_NODE_TYPE_PRESSABLE
            || node->node_type == GENERATED_NODE_TYPE_CONTROL)
            return true;
        parent = node->parent;
        arm = node->arm;
    }
    return false;
}

static void symbol_attributes(struct builder *out, const struct artwork *art, bool decorative,
                              struct web_props props) {
    web_attribute(out, TEXT("viewBox"), art->view_box);
    put(out, TEXT(" width=\"1em\" height=\"1em\""));
    if (art->mask.length)
        web_attribute(out, TEXT("mask"), art->mask);
    bool role = property(props, GENERATED_PROP_ID_ACCESSIBILITY_ROLE).some;
    struct slice_option label = string_prop(props, GENERATED_PROP_ID_ACCESSIBILITY_LABEL);
    if (!role && !decorative)
        web_attribute(out, TEXT("role"), TEXT("img"));
    if (decorative
        || (!role && label.some && !label.value.length
            && !property(props, GENERATED_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN).some))
        web_attribute(out, TEXT("aria-hidden"), TEXT("true"));
}

static struct slice merge_noopener(struct slice rel) {
    struct slice_list tokens = slice_split_ascii_whitespace(rel);
    EACH (token, tokens)
        if (slice_is_ignore_case(*token, "noopener"))
            return slice_join(tokens, TEXT(" "));
    PUSH(&tokens, TEXT("noopener"));
    return slice_join(tokens, TEXT(" "));
}

enum attribute_target {
    ATTR_ANY_ELEMENT,
    ATTR_IMAGE,
    ATTR_MEDIA,
    ATTR_VIDEO,
    ATTR_EDITOR,
    ATTR_FIELD,
    ATTR_FORM_CONTROL,
    ATTR_DISABLEABLE,
    ATTR_VALUE_ELEMENT,
    ATTR_BUTTON,
    ATTR_INPUT,
    ATTR_MULTIPLE,
    ATTR_CELL,
    ATTR_TH,
    ATTR_DIALOG,
    ATTR_TIME,
    ATTR_INPUT_MODE,
    ATTR_BUTTON_ONLY,
};
enum attribute_print { ATTR_SCALAR, ATTR_PRESENCE, ATTR_INVERSE };
struct attribute {
    const char *name;
    enum attribute_target target;
    enum attribute_print print;
};

static bool accepts(enum attribute_target target, struct slice tag) {
    switch (target) {
    case ATTR_ANY_ELEMENT:
        return true;
    case ATTR_IMAGE:
        return slice_is(tag, "img");
    case ATTR_MEDIA:
        return slice_in(tag, "video", "audio");
    case ATTR_VIDEO:
        return slice_is(tag, "video");
    case ATTR_EDITOR:
        return slice_in(tag, "input", "textarea");
    case ATTR_FIELD:
        return slice_in(tag, "input", "textarea", "select");
    case ATTR_FORM_CONTROL:
        return slice_in(tag, "input", "textarea", "select", "button");
    case ATTR_DISABLEABLE:
        return slice_in(tag, "input", "textarea", "select", "button", "option", "optgroup", "fieldset");
    case ATTR_VALUE_ELEMENT:
        return slice_in(tag, "input", "textarea", "select", "option", "progress");
    case ATTR_BUTTON:
        return slice_in(tag, "button", "input");
    case ATTR_INPUT:
        return slice_is(tag, "input");
    case ATTR_MULTIPLE:
        return slice_in(tag, "input", "select");
    case ATTR_CELL:
        return slice_in(tag, "td", "th");
    case ATTR_TH:
        return slice_is(tag, "th");
    case ATTR_DIALOG:
        return slice_is(tag, "dialog");
    case ATTR_TIME:
        return slice_is(tag, "time");
    case ATTR_INPUT_MODE:
        return slice_in(tag, "input", "textarea", "div");
    case ATTR_BUTTON_ONLY:
        return slice_is(tag, "button");
    }
    return false;
}

static struct attribute attribute_for(enum generated_prop_id id, struct slice tag) {
    if (id == GENERATED_PROP_ID_ACCESSIBILITY_EXPANDED) {
        if (slice_is(tag, "details"))
            return (struct attribute){"open", ATTR_ANY_ELEMENT, ATTR_PRESENCE};
        if (slice_is(tag, "summary"))
            return (struct attribute){.name = "data-exact-open"};
    }
    if (id == GENERATED_PROP_ID_ACCESSIBILITY_LABEL) {
        if (slice_is(tag, "img"))
            return (struct attribute){.name = "alt"};
        if (slice_is(tag, "optgroup"))
            return (struct attribute){.name = "label"};
    }
    if (id == GENERATED_PROP_ID_CHECKED && slice_is(tag, "option"))
        return (struct attribute){"selected", ATTR_ANY_ELEMENT, ATTR_PRESENCE};
    if (id == GENERATED_PROP_ID_TYPE && slice_is(tag, "source"))
        return (struct attribute){.name = "type"};
    static const struct attribute rows[] = {
        [GENERATED_PROP_ID_ID] = {.name = "id"},
        [GENERATED_PROP_ID_TEST_ID] = {.name = "data-testid"},
        [GENERATED_PROP_ID_TITLE] = {.name = "title"},
        [GENERATED_PROP_ID_LANG] = {.name = "lang"},
        [GENERATED_PROP_ID_TAB_INDEX] = {.name = "tabindex"},
        [GENERATED_PROP_ID_ACCESSIBILITY_LABEL] = {.name = "aria-label"},
        [GENERATED_PROP_ID_ACCESSIBILITY_ROLE] = {.name = "role"},
        [GENERATED_PROP_ID_LIST_STYLE] = {.name = "data-exact-list-style"},
        [GENERATED_PROP_ID_AUTOPLAY] = {"autoplay", ATTR_MEDIA, ATTR_PRESENCE},
        [GENERATED_PROP_ID_CONTROLS] = {"controls", ATTR_MEDIA, ATTR_PRESENCE},
        [GENERATED_PROP_ID_LOOP] = {"loop", ATTR_MEDIA, ATTR_PRESENCE},
        [GENERATED_PROP_ID_MUTED] = {"muted", ATTR_MEDIA, ATTR_PRESENCE},
        [GENERATED_PROP_ID_PLAYSINLINE] = {"playsinline", ATTR_VIDEO, ATTR_PRESENCE},
        [GENERATED_PROP_ID_DISABLEPICTUREINPICTURE] = {"disablepictureinpicture", ATTR_MEDIA, ATTR_PRESENCE},
        [GENERATED_PROP_ID_DISABLEREMOTEPLAYBACK] = {"disableremoteplayback", ATTR_MEDIA, ATTR_PRESENCE},
        [GENERATED_PROP_ID_PRELOAD] = {.name = "preload", .target = ATTR_MEDIA},
        [GENERATED_PROP_ID_CROSSORIGIN] = {.name = "crossorigin", .target = ATTR_MEDIA},
        [GENERATED_PROP_ID_CONTROLSLIST] = {.name = "controlslist", .target = ATTR_MEDIA},
        [GENERATED_PROP_ID_REORDER_FOR] = {.name = "data-reorderfor"},
        [GENERATED_PROP_ID_REORDER_GROUP] = {.name = "data-reordergroup"},
        [GENERATED_PROP_ID_TRANSFORM_DRAG_FOR] = {.name = "data-transformdragfor"},
        [GENERATED_PROP_ID_NAVIGATION_DETENT] = {.name = "navigationdetent"},
        [GENERATED_PROP_ID_NAVIGATION_PRESENTATION] = {.name = "navigationpresentation"},
        [GENERATED_PROP_ID_ACCESSIBILITY_HINT] = {.name = "aria-description"},
        [GENERATED_PROP_ID_ACCESSIBILITY_LIVE] = {.name = "aria-live"},
        [GENERATED_PROP_ID_ACCESSIBILITY_CHECKED] = {.name = "aria-checked"},
        [GENERATED_PROP_ID_ACCESSIBILITY_SELECTED] = {.name = "aria-selected"},
        [GENERATED_PROP_ID_ACCESSIBILITY_EXPANDED] = {.name = "aria-expanded"},
        [GENERATED_PROP_ID_ACCESSIBILITY_DISABLED] = {.name = "aria-disabled"},
        [GENERATED_PROP_ID_ACCESSIBILITY_BUSY] = {.name = "aria-busy"},
        [GENERATED_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN] = {.name = "aria-hidden"},
        [GENERATED_PROP_ID_ACCESSIBILITY_MODAL] = {.name = "aria-modal"},
        [GENERATED_PROP_ID_ACCESSIBILITY_REQUIRED] = {.name = "aria-required"},
        [GENERATED_PROP_ID_ACCESSIBILITY_ATOMIC] = {.name = "aria-atomic"},
        [GENERATED_PROP_ID_ACCESSIBILITY_ACTIONS] = {.name = "aria-actions"},
        [GENERATED_PROP_ID_ACCESSIBILITY_DETAILS] = {.name = "aria-details"},
        [GENERATED_PROP_ID_ACCESSIBILITY_SPEAK_AS] = {.name = "data-exact-speak-as"},
        [GENERATED_PROP_ID_ACCESSIBILITY_PRESSED] = {.name = "aria-pressed"},
        [GENERATED_PROP_ID_ACCESSIBILITY_HAS_POPUP] = {.name = "aria-haspopup"},
        [GENERATED_PROP_ID_ACCESSIBILITY_CURRENT] = {.name = "aria-current"},
        [GENERATED_PROP_ID_ACCESSIBILITY_INVALID] = {.name = "aria-invalid"},
        [GENERATED_PROP_ID_ACCESSIBILITY_ORIENTATION] = {.name = "aria-orientation"},
        [GENERATED_PROP_ID_ACCESSIBILITY_SORT] = {.name = "aria-sort"},
        [GENERATED_PROP_ID_ACCESSIBILITY_VALUE_NOW] = {.name = "aria-valuenow"},
        [GENERATED_PROP_ID_ACCESSIBILITY_VALUE_MIN] = {.name = "aria-valuemin"},
        [GENERATED_PROP_ID_ACCESSIBILITY_VALUE_MAX] = {.name = "aria-valuemax"},
        [GENERATED_PROP_ID_ACCESSIBILITY_VALUE_TEXT] = {.name = "aria-valuetext"},
        [GENERATED_PROP_ID_ACCESSIBILITY_KEY_SHORTCUTS] = {.name = "aria-keyshortcuts"},
        [GENERATED_PROP_ID_ACCESSIBILITY_CONTROLS] = {.name = "aria-controls"},
        [GENERATED_PROP_ID_ACCESSIBILITY_DESCRIBED_BY] = {.name = "aria-describedby"},
        [GENERATED_PROP_ID_ACCESSIBILITY_LABELLED_BY] = {.name = "aria-labelledby"},
        [GENERATED_PROP_ID_ACCESSIBILITY_ACTIVE_DESCENDANT] = {.name = "aria-activedescendant"},
        [GENERATED_PROP_ID_ACCESSIBILITY_HEADING_LEVEL] = {.name = "aria-level"},
        [GENERATED_PROP_ID_FETCHPRIORITY] = {.name = "fetchpriority", .target = ATTR_IMAGE},
        [GENERATED_PROP_ID_DECODING] = {.name = "decoding", .target = ATTR_IMAGE},
        [GENERATED_PROP_ID_INERT] = {"inert", ATTR_ANY_ELEMENT, ATTR_PRESENCE},
        [GENERATED_PROP_ID_AUTOFOCUS] = {"autofocus", ATTR_ANY_ELEMENT, ATTR_PRESENCE},
        [GENERATED_PROP_ID_DISABLED] = {"disabled", ATTR_DISABLEABLE, ATTR_PRESENCE},
        [GENERATED_PROP_ID_CHECKED] = {"checked", ATTR_EDITOR, ATTR_PRESENCE},
        [GENERATED_PROP_ID_MULTIPLE] = {"multiple", ATTR_MULTIPLE, ATTR_PRESENCE},
        [GENERATED_PROP_ID_EDITABLE] = {"readonly", ATTR_EDITOR, ATTR_INVERSE},
        [GENERATED_PROP_ID_DESTRUCTIVE] = {.name = "data-destructive", .target = ATTR_BUTTON_ONLY},
        [GENERATED_PROP_ID_TYPE] = {.name = "type", .target = ATTR_FORM_CONTROL},
        [GENERATED_PROP_ID_NAME] = {.name = "name", .target = ATTR_FORM_CONTROL},
        [GENERATED_PROP_ID_VALUE] = {.name = "value", .target = ATTR_VALUE_ELEMENT},
        [GENERATED_PROP_ID_MIN] = {.name = "min", .target = ATTR_EDITOR},
        [GENERATED_PROP_ID_MAX] = {.name = "max", .target = ATTR_VALUE_ELEMENT},
        [GENERATED_PROP_ID_STEP] = {.name = "step", .target = ATTR_EDITOR},
        [GENERATED_PROP_ID_ACCEPT] = {.name = "accept", .target = ATTR_EDITOR},
        [GENERATED_PROP_ID_PLACEHOLDER] = {.name = "placeholder", .target = ATTR_EDITOR},
        [GENERATED_PROP_ID_ROWS] = {.name = "rows", .target = ATTR_EDITOR},
        [GENERATED_PROP_ID_MAXLENGTH] = {.name = "maxlength", .target = ATTR_EDITOR},
        [GENERATED_PROP_ID_AUTOCAPITALIZE] = {.name = "autocapitalize", .target = ATTR_EDITOR},
        [GENERATED_PROP_ID_AUTOCORRECT] = {.name = "autocorrect", .target = ATTR_EDITOR},
        [GENERATED_PROP_ID_SPELLCHECK] = {.name = "spellcheck", .target = ATTR_EDITOR},
        [GENERATED_PROP_ID_WRITING_SUGGESTIONS] = {.name = "writingsuggestions", .target = ATTR_EDITOR},
        [GENERATED_PROP_ID_ENTER_KEY_HINT] = {.name = "enterkeyhint", .target = ATTR_EDITOR},
        [GENERATED_PROP_ID_AUTOCOMPLETE] = {.name = "autocomplete", .target = ATTR_FIELD},
        [GENERATED_PROP_ID_INPUT_MODE] = {.name = "inputmode", .target = ATTR_INPUT_MODE},
        [GENERATED_PROP_ID_ANCHOR_NAME] = {.name = "data-exact-anchor"},
        [GENERATED_PROP_ID_INTERSECT_MARGIN] = {.name = "data-exact-intersect-margin"},
        [GENERATED_PROP_ID_DROP_ACCEPT] = {.name = "data-exact-drop"},
        [GENERATED_PROP_ID_REFRESHING] = {.name = "data-exact-refreshing"},
        [GENERATED_PROP_ID_POSITION_ANCHOR] = {.name = "data-exact-position"},
        [GENERATED_PROP_ID_POPOVER] = {.name = "popover"},
        [GENERATED_PROP_ID_CONTEXT_POPOVER] = {.name = "data-exact-context"},
        [GENERATED_PROP_ID_RETAIN_FOCUS] = {"data-exact-retain-focus", ATTR_ANY_ELEMENT, ATTR_PRESENCE},
        [GENERATED_PROP_ID_INTERESTFOR] = {.name = "data-exact-interestfor"},
        [GENERATED_PROP_ID_POPOVERTARGET] = {.name = "popovertarget", .target = ATTR_BUTTON},
        [GENERATED_PROP_ID_POPOVERTARGETACTION] = {.name = "popovertargetaction", .target = ATTR_BUTTON},
        [GENERATED_PROP_ID_COMMANDFOR] = {.name = "commandfor", .target = ATTR_BUTTON},
        [GENERATED_PROP_ID_COMMAND] = {.name = "command", .target = ATTR_BUTTON},
        [GENERATED_PROP_ID_LIST] = {.name = "list", .target = ATTR_INPUT},
        [GENERATED_PROP_ID_CLOSEDBY] = {.name = "closedby", .target = ATTR_DIALOG},
        [GENERATED_PROP_ID_SCOPE] = {.name = "scope", .target = ATTR_TH},
        [GENERATED_PROP_ID_COL_SPAN] = {.name = "colspan", .target = ATTR_CELL},
        [GENERATED_PROP_ID_ROW_SPAN] = {.name = "rowspan", .target = ATTR_CELL},
        [GENERATED_PROP_ID_DATETIME] = {.name = "data-exact-epoch", .target = ATTR_TIME},
        [GENERATED_PROP_ID_TIME_FORMAT] = {.name = "data-exact-time", .target = ATTR_TIME},
        [GENERATED_PROP_ID_APP_REGION] = {.name = "data-exact-app-region"},
        [GENERATED_PROP_ID_SCROLL_DOCUMENT] = {"data-exact-scroll-document", ATTR_ANY_ELEMENT, ATTR_PRESENCE},
    };
    return id < sizeof rows / sizeof *rows ? rows[id] : (struct attribute){};
}

struct slice web_plain_attribute(uint16_t id, struct slice tag) {
    struct attribute attr = attribute_for(id, tag);
    if (attr.name)
        return attr.print == ATTR_SCALAR ? slice_of(attr.name) : (struct slice){};
    const struct widget_aria *aria = generated_prop_id_widget_aria(id);
    return aria ? aria->name : (struct slice){};
}

static bool emit_attribute(struct builder *out, struct slice tag, const struct web_prop *prop, uint32_t site,
                           struct slice *error) {
    struct attribute attr = attribute_for(prop->id, tag);
    struct slice name = {};
    if (attr.name && accepts(attr.target, tag))
        name = slice_of(attr.name);
    if (!attr.name) {
        const struct widget_aria *aria = generated_prop_id_widget_aria(prop->id);
        if (aria)
            name = aria->name;
    }
    if (!name.length)
        name = web_vector_attribute(tag, prop->id);
    if (!name.length) {
        *error = format("Use the full web publisher for {} on <{}> at node {}",
                        generated_prop_id_name(prop->id), tag, site);
        return false;
    }
    if (attr.print != ATTR_SCALAR) {
        if (prop->value.kind != PLAN_VALUE_BOOL) {
            *error = format("property {} needs a boolean value", generated_prop_id_name(prop->id));
            return false;
        }
        if (prop->value.bool_ == (attr.print == ATTR_PRESENCE)) {
            put_byte(out, ' ');
            put(out, name);
        }
    } else if (prop->value.kind == PLAN_VALUE_BOOL) {
        web_attribute(out, name, prop->value.bool_ ? TEXT("true") : TEXT("false"));
    } else if (prop->value.kind == PLAN_VALUE_NUMBER && isfinite(prop->value.number)) {
        struct builder number = {};
        put_number(&number, prop->value.number);
        web_attribute(out, name, built(&number));
    } else if (prop->value.kind == PLAN_VALUE_STR)
        web_attribute(out, name, prop->value.str);
    else {
        *error = format("property {} needs a scalar value", generated_prop_id_name(prop->id));
        return false;
    }
    return true;
}

static bool control_tag(struct web_props props, struct slice *tag, struct slice *error) {
    struct control_kind_option kind = control_kind_from_parts(
        GENERATED_NODE_TYPE_CONTROL, string_prop(props, GENERATED_PROP_ID_TYPE),
        string_prop(props, GENERATED_PROP_ID_ACCESSIBILITY_ROLE),
        property(props, GENERATED_PROP_ID_VALUE).some || property(props, GENERATED_PROP_ID_START).some);
    switch (kind.value) {
    case CONTROL_KIND_BUTTON:
        *tag = TEXT("button");
        break;
    case CONTROL_KIND_SELECT:
        *tag = TEXT("select");
        break;
    case CONTROL_KIND_PROGRESS:
    case CONTROL_KIND_PROGRESS_BAR:
        *tag = TEXT("progress");
        break;
    case CONTROL_KIND_RADIO:
        *error = TEXT("control Radio projection: radio needs controlled group selection; use a select");
        return false;
    default:
        *tag = TEXT("input");
        break;
    }
    return true;
}

static bool fixed_margin(struct web_projection *context, uint32_t site, enum generated_style_id id) {
    if (web_pointer_style(context, site, id, false))
        return false;
    const struct plan *plan = context->plan;
    EACH (binding, sites_node_bindings(plan, &plan->nodes.at[site])) {
        if (!bindings_row_is_style(*binding, id) || !unsettled_is_literal(plan, plan_code(plan, binding->expr)))
            continue;
        struct plan_value_option value = computed_scalar_value(plan, binding->expr);
        return value.some && (value.value.kind != PLAN_VALUE_OPTION || value.value.option)
               && !style_unsets(id, &value.value);
    }
    return false;
}

static bool has_style(const struct plan *plan, const struct nodes_row *node, enum generated_style_id id) {
    EACH (binding, sites_node_bindings(plan, node))
        if (bindings_row_is_style(*binding, id))
            return true;
    return false;
}

static bool handles(const struct plan *plan, const struct nodes_row *node, enum event_kind event) {
    for (uint32_t i = 0; i < node->handlers.len; ++i)
        if (plan->handlers.at[node->handlers.start + i].event == event)
            return true;
    return false;
}

static struct slice applied_role(struct slice_option role) {
    if (role.some) {
        EACH (word, slice_split_ascii_whitespace(role.value)) {
            struct slice name = slice_ascii_lower(*word);
            if (slice_list_has(ARIA_ROLES, name))
                return name;
        }
    }
    return (struct slice){};
}

static void press_keys(struct web_projection *context, const struct nodes_row *node, struct slice tag,
                       struct web_props props, struct slice_option role) {
    if (!handles(context->plan, node, EVENT_KIND_PRESS)
        || slice_in(tag, "button", "a", "input", "textarea", "select", "option", "summary")
        || property(props, GENERATED_PROP_ID_HREF).some)
        return;
    struct slice applied = applied_role(role);
    struct builder *out = &context->page.markup;
    web_attribute(out, TEXT("data-exact-press"), slice_is(applied, "link") ? TEXT("link") : TEXT(""));
    web_press_keys(context);
    if (slice_in(applied, "button", "link", "checkbox", "switch")
        && !property(props, GENERATED_PROP_ID_TAB_INDEX).some)
        web_attribute(out, TEXT("tabindex"), TEXT("0"));
}

static bool inherits_ink(const struct plan *plan, const struct nodes_row *node) {
    if (has_style(plan, node, GENERATED_STYLE_ID_TEXT_COLOR))
        return false;
    EACH (binding, sites_node_bindings(plan, node)) {
        if (binding->written && bindings_row_is_prop(*binding, GENERATED_PROP_ID_ACCESSIBILITY_ROLE)) {
            struct slice_option role = native_tables_literal_string(plan, binding->expr);
            if (role.some && slice_is(role.value, "link"))
                return false;
        }
    }
    return true;
}

// web/src/data_names.rs
bool web_data_reserved(struct slice word) {
    return dataset_reserved(word)
           || slice_in(word, "control-blank", "control-press", "preview-origins", "gesture-slot", "head",
                       "head-title", "head-status", "head-description", "head-image", "head-canonical",
                       "head-robots", "k", "route-col", "route-frame", "route-list", "route-min",
                       "route-modal", "route-navigate", "route-pane", "route-sheet", "route-split-detail",
                       "route-split-empty", "route-split-fold-hide", "route-split-host", "route-split-rail",
                       "route-split-sep", "route-top", "route-traverse", "route-width", "route-window",
                       "section-pos", "selection", "sheet-back", "sheet-resize", "sheet-width", "submit",
                       "tooltip-shortcut", "window-item", "window-pos", "world-cursor", "world-options",
                       "world-pressed", "x");
}

static bool dataset(struct web_projection *context, uint32_t site, struct builder *out, struct builder *custom,
                    struct slice value, struct slice *error) {
    struct json fields;
    if (!json_parse(value, &fields, error) || fields.kind != JSON_OBJECT) {
        *error = TEXT("dataset needs a record of text values");
        return false;
    }
    EACH (field, fields.object) {
        struct slice name = field->key, text;
        if (!json_is_text(&field->value, &text)) {
            *error = TEXT("dataset needs a record of text values");
            return false;
        }
        struct slice_option property = part_colors_property(name);
        if (property.some) {
            TRY(web_part_color(context, site, property.value, text, error));
            continue;
        }
        if (slice_starts(name, TEXT("--"))) {
            TRY(dataset_custom_name(name, error));
            if (text.length && dataset_custom_value(text))
                put_format(custom, "{}:{};", name, text);
            continue;
        }
        if (!dataset_is_word(name)) {
            *error = format("data-{} needs lowercase words separated by hyphens", name);
            return false;
        }
        const struct slice_slice_slice_triple *part = dataset_part_for_key(name);
        if (part)
            TRY(web_part_rule(context, part, text, error));
        else if (web_data_reserved(name) && !slice_in(name, "exact-gesture", "exact-pan")) {
            *error = format("data-{} is reserved by the web host; choose another data word", name);
            return false;
        }
        if (slice_contains(text, TEXT("\0"))) {
            *error = format("data-{} needs text without NUL", name);
            return false;
        }
        struct builder attr = {};
        web_attribute(&attr, format("data-{}", name), text);
        put(out, slice_replace(built(&attr), TEXT("\r"), TEXT("&#13;")));
    }
    return true;
}

// web/src/css_sheet.rs
static bool anchor_identifier(struct slice name) {
    if (!slice_starts(name, TEXT("--")) || name.length == 2)
        return false;
    for (uint32_t i = 2; i < name.length; i++) {
        uint8_t c = name.at[i];
        if (!(is_ascii_alphanumeric(c) || c == '-' || c == '_' || c >= 128))
            return false;
    }
    return true;
}

bool web_part_rules(struct web_projection *context, struct slice *error) {
    const struct plan *plan = context->plan;
    struct web_page *page = &context->page;
    bool speech = false, drag = false;
    struct slice_set rules = {};
    EACH (node, plan->nodes) {
        EACH (binding, sites_node_bindings(plan, node)) {
            speech |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_ACCESSIBILITY_SPEAK_AS);
            drag |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_APP_REGION);
            if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_DECORATIONS))
                TRY(web_decoration_rules(context, node, &rules, error));
            bool anchor = bindings_row_is_prop(*binding, GENERATED_PROP_ID_ANCHOR_NAME);
            bool position = bindings_row_is_prop(*binding, GENERATED_PROP_ID_POSITION_ANCHOR);
            if (!anchor && !position)
                continue;
            struct slice_option name = native_tables_literal_string(plan, binding->expr);
            if (!name.some || !anchor_identifier(name.value)) {
                *error = TEXT("Use a dashed identifier for anchor-name and position-anchor");
                return false;
            }
            struct slice rule =
                format("[data-exact-{}={}]{{{}:{}}}", anchor ? TEXT("anchor") : TEXT("position"), name.value,
                       anchor ? TEXT("anchor-name") : TEXT("position-anchor"), name.value);
            if (slice_set_add(&rules, rule))
                put(&page->look_css, rule);
            page->named_positions |= position;
            if (anchor) {
                struct u32_option arm = node->arm;
                while (arm.some) {
                    const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
                    if (region->kind == REGION_KIND_EACH)
                        u32_set_add(&page->anchor_rows, arm.value);
                    arm = region->arm;
                }
            }
        }
    }
    if (page->named_positions)
        put(&page->look_css, TEXT("[data-exact-anchor-row]{anchor-scope:all}"));
    if (speech)
        EACH (value, TEXTS(TEXT("normal"), TEXT("spell-out"), TEXT("literal-punctuation")))
            put_format(&page->look_css, "[data-exact-speak-as={}]{{speak-as:{}}}", *value, *value);
    if (drag)
        put(&page->look_css,
            TEXT("[data-exact-app-region=drag]{app-region:drag}"
                 "[data-exact-app-region=no-drag],[data-exact-app-region] :is(a,button,input,select,textarea,"
                 "summary,iframe,[tabindex],[contenteditable]):not([data-exact-app-region]){app-region:no-"
                 "drag}"));
    return true;
}

static bool anchor_scope(const struct web_projection *context, const struct nodes_row *node) {
    if (!context->page.named_positions || node->parent.some)
        return false;
    struct u32_option arm = node->arm;
    while (arm.some) {
        const struct regions_row *region =
            plan_region(context->plan, plan_arm(context->plan, arm.value)->region);
        if (region->kind == REGION_KIND_EACH)
            return u32_set_has(context->page.anchor_rows, arm.value);
        if (region->parent.some)
            break;
        arm = region->arm;
    }
    return false;
}

bool web_anchor_runtime(struct web_projection *context, struct slice *error) {
    web_slider_runtime(&context->page);
    if (!context->page.named_positions)
        return true;
    static const char anchors[] = {
#embed "../../../web/src/anchors.js"
    };
    struct slice body = {anchors, sizeof anchors};
    TRY(web_script_branch(&body, TEXT("/*dev{*/"), TEXT("/*}dev*/"), web_development(context), error));
    body = slice_replace(body, TEXT("/*root*/null"), TEXT("document.currentScript.parentElement"));
    put_format(&context->page.markup, "<script>{}</script>", body);
    return true;
}

bool web_open_node(struct web_projection *context, uint32_t site, bool run, struct slice *tag,
                   struct slice *error) {
    const struct plan *plan = context->plan;
    const struct nodes_row *node = &plan->nodes.at[site];
    if (web_static_covered(context, node)) {
        *tag = (struct slice){};
        return true;
    }
    bool canvas = node->surface.some && node->node_type == GENERATED_NODE_TYPE_CANVAS;
    web_closure_site(context, site);
    if (plan->query_params.count && !context->page.hidden) {
        for (uint32_t i = 0; i < node->handlers.len; ++i)
            if (plan_handler(plan, node->handlers.start + i)->event != EVENT_KIND_NAVIGATE)
                context->page.interactive = true;
    }
    if (node->node_type == GENERATED_NODE_TYPE_HEAD) {
        *tag = (struct slice){};
        return web_head_node(context, site, error);
    }
    bool img = node->node_type == GENERATED_NODE_TYPE_IMAGE;
    bool media = node->node_type == GENERATED_NODE_TYPE_VIDEO;
    bool preview = node->node_type == GENERATED_NODE_TYPE_WEB_VIEW && context->previews;
    bool text = node->node_type == GENERATED_NODE_TYPE_TEXT;
    bool scroll =
        node->node_type == GENERATED_NODE_TYPE_SCROLL_VIEW || node->node_type == GENERATED_NODE_TYPE_LIST;
    bool pressable = node->node_type == GENERATED_NODE_TYPE_PRESSABLE;
    bool editor = node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT;
    bool control = node->node_type == GENERATED_NODE_TYPE_CONTROL;
    struct slice_option view = web_view_tag(context, node);
    struct slice_option vector = generated_node_type_svg_tag(node->node_type);
    bool filter = node->node_type == GENERATED_NODE_TYPE_SVG_FE;
    bool vector_text =
        node->node_type == GENERATED_NODE_TYPE_SVG_TEXT || node->node_type == GENERATED_NODE_TYPE_SVG_T_SPAN;
    if (!canvas && !img && !media && !text && !scroll && !pressable && !editor && !control && !vector.some
        && !view.some && !preview && node->node_type != GENERATED_NODE_TYPE_VIEW) {
        *error = format("Use the full web publisher for node {} ({})", site,
                        generated_node_type_name(node->node_type));
        return false;
    }
    struct web_props props = {};
    TRY(evaluate_props(context, node, &props, error));
    struct slice_option source = {};
    const struct json *template = nullptr;
    if (img) {
        source = string_prop(props, GENERATED_PROP_ID_IMAGE_SOURCE);
        const struct json *templates = json_get(&context->manifest->json, TEXT("web_image_templates"));
        if (templates && source.some)
            template = json_get(templates, source.value);
    }
    bool templated = template && template->kind == JSON_STRING;
    bool svg = templated || (source.some && slice_starts(source.value, TEXT("symbol:")));
    if (img && !svg && has_style(plan, node, GENERATED_STYLE_ID_TINT_COLOR)) {
        *error = TEXT("style tint_color on browser images needs a template image mask; use a symbol or "
                      "inline SVG with currentColor");
        return false;
    }
    *tag = svg ? TEXT("svg") : img ? TEXT("img") : run ? TEXT("span") : TEXT("div");
    struct slice_option semantic = string_prop(props, GENERATED_PROP_ID_SEMANTIC_TAG);
    bool remote = semantic.some && slice_is(semantic.value, "remote-surface");
    bool widget = semantic.some && slice_is(semantic.value, "widget-surface");
    bool href = string_prop(props, GENERATED_PROP_ID_HREF).some;
    if (view.some) {
        *tag = view.value;
    } else if (preview) {
        *tag = u32_set_has(context->previews->managed, site) ? TEXT("exact-preview") : TEXT("iframe");
    } else if (media) {
        *tag = semantic.some && slice_is(semantic.value, "audio") ? TEXT("audio") : TEXT("video");
    } else if (filter) {
        TRY(web_filter_tag(string_prop(props, GENERATED_PROP_ID_FE), tag, error));
    } else if (vector.some) {
        *tag = vector.value;
    } else if (control) {
        TRY(control_tag(props, tag, error));
    } else if (editor) {
        *tag = semantic.some && slice_is(semantic.value, "textarea") ? TEXT("textarea") : TEXT("input");
    } else if ((pressable || run) && href)
        *tag = TEXT("a");
    else if (pressable)
        *tag = TEXT("button");
    else if (remote || widget)
        *tag = remote ? TEXT("exact-slot") : TEXT("div");
    else if (semantic.some) {
        if (!slice_in(semantic.value, "a", "time", "source", "dl", "dt", "dd", "main", "label", "section",
                      "article", "aside", "nav", "header", "footer", "ul", "ol", "li", "span", "strong", "em",
                      "table", "caption", "fieldset", "legend", "thead", "tbody", "tfoot", "tr", "th", "td",
                      "option", "optgroup", "datalist", "hr", "dialog", "progress", "form", "details",
                      "summary")) {
            *error = format("Use the full web publisher for semantic element {}", semantic.value);
            return false;
        }
        *tag = semantic.value;
    }
    struct builder *out = &context->page.markup;
    struct builder css = {}, custom = {};
    struct slice content = {};
    struct artwork art = {};
    bool button = slice_is(*tag, "button");
    bool area = slice_is(*tag, "textarea");
    bool select = slice_is(*tag, "select");
    bool option = slice_is(*tag, "option");
    bool submit = editor && handles(plan, node, EVENT_KIND_SUBMIT);
    struct slice_option type = string_prop(props, GENERATED_PROP_ID_TYPE);
    if (slice_is(*tag, "input") && type.some && slice_is(type.value, "file")
        && (!web_app_sources(context) || !sites_file_input(plan, node))) {
        *error =
            TEXT("file inputs need picker and file-record delivery; use an app web module with pickFiles");
        return false;
    }
    bool markdown = false;
    if (property(props, GENERATED_PROP_ID_MARKUP).some) {
        struct slice_option reader = sites_literal_text(plan, node, GENERATED_PROP_ID_MARKUP);
        if (!reader.some || !slice_is(reader.value, "markdown")) {
            *error = TEXT("markup needs the constant markdown reader");
            return false;
        }
        if (!area && (!text || !string_prop(props, GENERATED_PROP_ID_TEXT).some)) {
            *error = TEXT("markup needs text");
            return false;
        }
        if (property(props, GENERATED_PROP_ID_ATOM_STYLES).some
            && !sites_literal_text(plan, node, GENERATED_PROP_ID_ATOM_STYLES).some) {
            *error = TEXT("Markdown atom styles need a constant declaration");
            return false;
        }
        markdown = !area;
    }
    if (scroll && !has_style(plan, node, GENERATED_STYLE_ID_OVERFLOW_Y))
        put(&css, TEXT("overflow-y:auto;"));
    if (pressable && button)
        put(&css, TEXT("background:none;border:0;padding:0;font:inherit;color:inherit;"));
    if (slice_is(*tag, "a") && inherits_ink(plan, node))
        put(&css, TEXT("color:inherit;"));
    bool optgroup = slice_is(*tag, "optgroup");
    bool disabled_option = false;
    if (option || optgroup) {
        struct plan_value_option disabled = property(props, GENERATED_PROP_ID_DISABLED);
        disabled_option = disabled.some && disabled.value.kind == PLAN_VALUE_BOOL && disabled.value.bool_;
    }
    if (select)
        web_select_open(context, string_prop(props, GENERATED_PROP_ID_VALUE),
                        property(props, GENERATED_PROP_ID_MULTIPLE).some);
    if (optgroup)
        context->selection.group_disabled = disabled_option;
    if (slice_is(*tag, "fieldset"))
        put(&css, TEXT("margin:0;padding:0;border:0;min-inline-size:0;"));
    if (slice_is(*tag, "legend"))
        put(&css, TEXT("padding:0;"));
    struct slice_option role = string_prop(props, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
    bool heading = text && role.some && slice_is(role.value, "heading");
    bool heading_margin = false;
    if (heading) {
        struct plan_value_option level = property(props, GENERATED_PROP_ID_ACCESSIBILITY_HEADING_LEVEL);
        double n = level.some && level.value.kind == PLAN_VALUE_NUMBER ? level.value.number : 0;
        if (!(n >= 1 && n <= 6) || n != (int)n) {
            *error = TEXT("Use an integer heading level from 1 to 6");
            return false;
        }
        *tag = format("h{}", (int)n);
        heading_margin = !has_style(plan, node, GENERATED_STYLE_ID_MARGIN_TOP)
                         || !has_style(plan, node, GENERATED_STYLE_ID_MARGIN_RIGHT)
                         || !has_style(plan, node, GENERATED_STYLE_ID_MARGIN_BOTTOM)
                         || !has_style(plan, node, GENERATED_STYLE_ID_MARGIN_LEFT);
        context->page.headings |= heading_margin;
    }
    struct web_group_part group =
        web_group_begin(context, site, *tag, property(props, GENERATED_PROP_ID_LIST_STYLE).some, role);
    struct slice login = {};
    if (editor)
        login = web_login_field(context, site, area, submit);
    if (submit) {
        put(out, TEXT("<form novalidate style=\"display:contents\""));
        if (login.length)
            web_attribute(out, TEXT("id"), login);
        put_byte(out, '>');
    }
    put_byte(out, '<');
    put(out, *tag);
    if (context->page.login_user.position == NONE)
        context->page.login_user.position = out->length;
    if (web_development(context))
        put_format(out, " data-site=\"{}\"", site);
    if (preview)
        put(out, slice_is(*tag, "iframe") ? TEXT(" referrerpolicy=\"no-referrer\"")
                                           : TEXT(" data-exact-preview=\"\""));
    web_pointer_mark(context, site);
    if (area && web_editor_site(plan, node)) {
        put(out, TEXT(" data-exact-editor"));
        struct slice_option kinds = sites_literal_text(plan, node, GENERATED_PROP_ID_ATOMS);
        if (kinds.some) {
            TRY(web_atom_declarations(context, site, kinds.value, error));
            put(out, TEXT(" data-exact-atoms"));
        }
    }
    if (remote || widget)
        web_attribute(out, TEXT("data-exact-surface"), remote ? TEXT("remote") : TEXT("widget"));
    if (editor && web_field_readonly(plan, node))
        put(out, TEXT(" readonly"));
    web_group_attributes(context, group);
    if (anchor_scope(context, node))
        put(out, TEXT(" data-exact-anchor-row"));
    press_keys(context, node, *tag, props, role);
    web_tab_marker(context, site, out);
    TRY(web_dialog_check(context, site, error));
    web_dialog_node(context, site, *tag, role.value);
    TRY(web_route_modal_attributes(context, site, out, error));
    if (context->split || (plan->router.some && !context->page.static_routes
                           && role.some && slice_is(role.value, "tabpanel"))) {
        struct plan_value_option inert = property(props, GENERATED_PROP_ID_INERT);
        web_split_host(context, site, inert.some && inert.value.kind == PLAN_VALUE_BOOL && inert.value.bool_);
    }
    const struct web_scope *visit = web_split_row(context, site);
    if (visit && !property(props, GENERATED_PROP_ID_NAVIGATION_KEY).some) {
        web_closure_prop(context, site, GENERATED_PROP_ID_NAVIGATION_KEY);
        struct plan_value_option inert = property(props, GENERATED_PROP_ID_INERT);
        bool authored = inert.some && inert.value.kind == PLAN_VALUE_BOOL && inert.value.bool_;
        struct u64_option current = core_route_routes_top_visit(&context->launch.first, &context->launch.second);
        struct u64_option id = core_route_visit_id(&visit->item);
        bool top = current.some && id.some && current.value == id.value;
        context->page.visit_rows = true;
        context->page.covered |= !top;
        web_split_attributes(context, site, format("{}", id.value), top, authored, (struct slice){}, false, out);
    }
    struct slice_option popover = string_prop(props, GENERATED_PROP_ID_POPOVER);
    struct plan_value_option retain = property(props, GENERATED_PROP_ID_RETAIN_FOCUS);
    if (retain.some && retain.value.kind == PLAN_VALUE_BOOL && retain.value.bool_)
        context->page.commands.retain_focus = true;
    if (popover.some)
        web_tooltip_node(context, site, *tag, role.value, popover.value);
    TRY(web_scroll_node(context, site, error));
    if (node->node_type == GENERATED_NODE_TYPE_LIST)
        TRY(list_attributes(context, site, props, &css, error));
    if (web_persisted_field(context->plan, site))
        put(out, TEXT(" data-exact-persist"));
    if (button && (pressable || !type.some))
        web_attribute(out, TEXT("type"), TEXT("button"));
    if (heading_margin)
        web_attribute(out, TEXT("data-exact-layout"), TEXT("h"));
    if (pressable && button) {
        if (!has_style(plan, node, GENERATED_STYLE_ID_BOX_SIZING)) {
            context->page.buttons = true;
            web_attribute(out, TEXT("data-exact-layout"), TEXT("b"));
        }
        if (property(props, GENERATED_PROP_ID_DISABLED).some
            && !property(props, GENERATED_PROP_ID_DISABLED_STYLED).some)
            context->page.disabled = true;
    }
    if (area)
        context->page.areas = true;
    if (slice_is(*tag, "hr") && !has_style(plan, node, GENERATED_STYLE_ID_WIDTH)) {
        context->page.rules = true;
        web_attribute(out, TEXT("data-exact-layout"), TEXT("r"));
    }
    if (slice_is(*tag, "dl") && (!fixed_margin(context, site, GENERATED_STYLE_ID_MARGIN_TOP)
                                 || !fixed_margin(context, site, GENERATED_STYLE_ID_MARGIN_BOTTOM))) {
        context->page.descriptions = true;
        web_attribute(out, TEXT("data-exact-layout"), TEXT("d"));
    }
    struct slice_option target = string_prop(props, GENERATED_PROP_ID_TARGET);
    struct slice_option alert = string_prop(props, GENERATED_PROP_ID_ALERT_PART);
    bool blank = target.some && (slice_is_ignore_case(target.value, "_blank")
                                 || slice_in(target.value, "_exact_auto", "_exact_reuse", "_exact_new"));
    // Control markers and SVG region lengths precede authored attributes. Only
    // images need the source's intrinsic size before emitting style declarations.
    bool share = !canvas && web_css_share(context, node);
    struct builder live_css = {};
    struct builder attributes = {};
    struct plan_value_option data = property(props, GENERATED_PROP_ID_DATASET);
    if (data.some)
        TRY(dataset(context, site, &attributes, &custom, plan_value_text(&data.value), error));
    if (!img)
        TRY(web_node_styles(context, node, *tag, templated, &css, share ? &live_css : nullptr, error));
    EACH (prop, props) {
        enum generated_prop_id id = prop->id;
        web_closure_prop(context, site, id);
        if (id == GENERATED_PROP_ID_DESTRUCTIVE && slice_is(*tag, "button"))
            web_destructive_button(context, site, out);
        if (media && web_media_controlled(id))
            continue;
        if (id == GENERATED_PROP_ID_BACKGROUND_MATERIAL || id == GENERATED_PROP_ID_PROGRESSIVE_BLUR_RADIUS) {
            TRY(web_material_attribute(context, site, *tag, id, &prop->value, out, error));
            continue;
        }
        if ((id == GENERATED_PROP_ID_ACCESSIBILITY_ROLE && group.role.length)
            || (id == GENERATED_PROP_ID_ID && group.override_id))
            continue;
        if ((id == GENERATED_PROP_ID_ID || id == GENERATED_PROP_ID_COMMANDFOR)
            && prop->value.kind == PLAN_VALUE_STR && web_dialog_attribute(context, site, id, prop->value.str))
            continue;
        if (id == GENERATED_PROP_ID_ALERT_PART
            || (id == GENERATED_PROP_ID_ACCESSIBILITY_LABEL && alert.some
                && slice_is(alert.value, "message")))
            continue;
        if (node->node_type == GENERATED_NODE_TYPE_LIST
            && (id == GENERATED_PROP_ID_VIRTUALIZED || id == GENERATED_PROP_ID_ESTIMATED_ITEM_HEIGHT
                || id == GENERATED_PROP_ID_ESTIMATED_ITEM_WIDTH || id == GENERATED_PROP_ID_REACH_MARGIN
                || id == GENERATED_PROP_ID_SCROLL_START || id == GENERATED_PROP_ID_SCROLL_FOLLOW_END
                || id == GENERATED_PROP_ID_KEEP_MOUNTED))
            continue;
        if (id == GENERATED_PROP_ID_GROUPED_ROW_SEPARATOR) {
            TRY(grouped_marker(context, node, site, &prop->value, error));
            continue;
        }
        if (filter && id == GENERATED_PROP_ID_FE)
            continue;
        if (id == GENERATED_PROP_ID_DATASET) {
            put(out, built(&attributes));
            continue;
        }
        if ((markdown || (area && web_editor_site(plan, node)))
            && (id == GENERATED_PROP_ID_MARKUP || id == GENERATED_PROP_ID_ATOMS
                || id == GENERATED_PROP_ID_ATOM_STYLES || id == GENERATED_PROP_ID_ATOM_FACES))
            continue;
        if (id == GENERATED_PROP_ID_ACCESSIBILITY_ROLE && role.some
            && ((pressable && slice_equal(role.value, button ? TEXT("button") : TEXT("link")))
                || (editor && slice_is(role.value, "textbox")) || (button && slice_is(role.value, "button"))
                || (select && slice_equal(role.value, context->selection.menu ? TEXT("combobox") : TEXT("listbox")))
                || (slice_is(*tag, "progress") && slice_is(role.value, "progressbar"))))
            continue;
        if (heading
            && (id == GENERATED_PROP_ID_ACCESSIBILITY_ROLE
                || id == GENERATED_PROP_ID_ACCESSIBILITY_HEADING_LEVEL))
            continue;
        if (id == GENERATED_PROP_ID_TYPE && button && !pressable)
            web_attribute(out, TEXT("type"), TEXT("button"));
        if ((id == GENERATED_PROP_ID_TYPE && (button || select || area || slice_is(*tag, "progress")))
            || (option
                && (id == GENERATED_PROP_ID_ROWS
                    || (context->selection.menu && id == GENERATED_PROP_ID_CHECKED)))
            || (select && id == GENERATED_PROP_ID_VALUE) || id == GENERATED_PROP_ID_DISABLED_STYLED)
            continue;
        struct slice value = prop->value.kind == PLAN_VALUE_STR ? prop->value.str : (struct slice){};
        if (id == GENERATED_PROP_ID_ACCESSIBILITY_EXPANDED && slice_is(*tag, "summary"))
            context->page.disclosure = true;
        if (id == GENERATED_PROP_ID_ACCESSIBILITY_KEY_SHORTCUTS) {
            web_shortcut_attribute(&context->page, *tag, value);
            continue;
        }
        if ((id == GENERATED_PROP_ID_NAVIGATION_SPLIT || id == GENERATED_PROP_ID_NAVIGATION_HISTORY)
            && web_split_property(context, site, id, value, out))
            continue;
        if (id == GENERATED_PROP_ID_NAVIGATION_KEY) {
            struct plan_value_option inert = property(props, GENERATED_PROP_ID_INERT);
            bool authored = inert.some && inert.value.kind == PLAN_VALUE_BOOL && inert.value.bool_;
            struct slice request = string_prop(props, GENERATED_PROP_ID_NAVIGATION_SPLIT).value;
            struct slice mode = string_prop(props, GENERATED_PROP_ID_NAVIGATION_PRESENTATION).value;
            web_route_key(context, site, prop->expr, value, authored, request, slice_is(mode, "modal"), out);
            continue;
        }
        if (slice_is(*tag, "use") && id == GENERATED_PROP_ID_HREF) {
            struct url_refusal refusal;
            if (!url_admit_url_scheme(value, URL_SINK_SVG_HREF, (struct slice_list){}, &refusal)) {
                *error = format("Unsupported SVG reference {}", value);
                return false;
            }
            web_attribute(out, TEXT("href"), value);
        } else if (slice_is(*tag, "a") && id == GENERATED_PROP_ID_HREF) {
            struct slice location;
            TRY(web_href(context, value, &location, error));
            web_attribute(out, TEXT("href"), location);
            if (context->report && !context->page.hidden && !context->page.covered
                && slice_starts(value, TEXT("/")) && !slice_starts(value, TEXT("//")))
                slice_set_add(&context->report->targets, value);
        } else if (slice_is(*tag, "a") && id == GENERATED_PROP_ID_TARGET) {
            if (slice_in(value, "_exact_auto", "_exact_reuse", "_exact_new")) {
                web_attribute(out, TEXT("target"), TEXT("_blank"));
                web_attribute(out, TEXT("data-route-window"), slice_from(value, 7));
            } else
                web_attribute(out, TEXT("target"), value);
            if (blank && !string_prop(props, GENERATED_PROP_ID_REL).some)
                web_attribute(out, TEXT("rel"), TEXT("noopener"));
        } else if (slice_is(*tag, "a") && id == GENERATED_PROP_ID_REL) {
            web_attribute(out, TEXT("rel"), blank ? merge_noopener(value) : value);
        } else if ((id == GENERATED_PROP_ID_TEXT && (text || vector_text))
                   || (id == GENERATED_PROP_ID_VALUE && area)) {
            content = value;
        } else if (preview && (id == GENERATED_PROP_ID_SRC || id == GENERATED_PROP_ID_SANDBOX)) {
            web_attribute(out, id == GENERATED_PROP_ID_SRC ? TEXT("src") : TEXT("sandbox"), value);
        } else if (id == GENERATED_PROP_ID_SRC && (media || slice_is(*tag, "source"))) {
            struct slice url;
            TRY(web_media_url(context, value, &url, error));
            if (url.length || !web_head_hidden(context))
                web_attribute(out, TEXT("src"), url);
        } else if (id == GENERATED_PROP_ID_POSTER && slice_is(*tag, "video")) {
            struct slice url;
            TRY(web_image_url(context, value, false, &url, error));
            web_asset_request(&context->assets, value, site);
            if (url.length || !web_head_hidden(context))
                web_attribute(out, TEXT("poster"), url);
        } else if (id == GENERATED_PROP_ID_IMAGE_SOURCE && svg) {
            grouped_symbol_attr(context, node, value);
            TRY(web_symbol_art(context, site, value, &art, error));
            symbol_attributes(out, &art, decorative_image(plan, node, props), props);
        } else if (id == GENERATED_PROP_ID_IMAGE_SOURCE && img) {
            struct slice url;
            TRY(web_image_url(context, value, false, &url, error));
            web_asset_request(&context->assets, value, site);
            struct slice_option literal = native_tables_literal_string(plan, prop->expr);
            image(context, site, literal.some ? literal.value : (struct slice){}, url, props, &css);
        } else if (id != GENERATED_PROP_ID_SEMANTIC_TAG && !(img && id == GENERATED_PROP_ID_LOADING)) {
            struct web_prop rendered = *prop;
            if (context->scope && prop->value.kind == PLAN_VALUE_STR)
                rendered.value.str = web_tooltip_reference(context, site, id, value);
            TRY(emit_attribute(out, *tag, &rendered, site, error));
        }
    }
    // A covered visit may move between pages and receive a measured inline size.
    if (context->page.covered && !context->page.hidden) {
        context->sheet = nullptr;
        share = false;
    }
    if (img)
        TRY(web_node_styles(context, node, *tag, templated, &css, share ? &live_css : nullptr, error));
    if (canvas) {
        if (!has_style(plan, node, GENERATED_STYLE_ID_POSITION_TYPE))
            put(&css, TEXT("position:relative;"));
        put(&css, TEXT("isolation:isolate;"));
    }
    if (custom.length)
        put(&css, built(&custom));
    if (css.length || live_css.length)
        web_css_attribute(context, built(&css), built(&live_css), share && !custom.length);
    if (context->page.groups.count) {
        struct plan_value_option inert = property(props, GENERATED_PROP_ID_INERT);
        struct plan_value_option hidden = property(props, GENERATED_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN);
        web_group_visibility(
            context, built(&css),
            (inert.some && inert.value.kind == PLAN_VALUE_BOOL && inert.value.bool_)
                || (hidden.some && hidden.value.kind == PLAN_VALUE_BOOL && hidden.value.bool_));
    }
    if (node->handlers.len && !context->page.hidden) {
        struct plan_value_option inert = property(props, GENERATED_PROP_ID_INERT);
        struct plan_value_option disabled = property(props, GENERATED_PROP_ID_DISABLED);
        bool enabled = !context->page.covered && !(inert.some && inert.value.kind == PLAN_VALUE_BOOL && inert.value.bool_)
                       && !(disabled.some && disabled.value.kind == PLAN_VALUE_BOOL && disabled.value.bool_);
        web_field_mounted(context, node, enabled);
        web_cold_mount(context, site, *tag, enabled);
        if (enabled && submit)
            put(out, TEXT(" data-submit"));
        if (enabled && control && plan->router.some && handles(plan, node, EVENT_KIND_PRESS))
            put(out, TEXT(" data-control-press"));
    }
    TRY(web_live_node(context, site, *tag, error));
    if (option)
        web_select_option(context, string_prop(props, GENERATED_PROP_ID_VALUE), content, disabled_option);
    put_byte(out, '>');
    if (canvas && !web_drawing_surface(context, node->surface.value))
        TRY(web_world_canvas(context, site, has_style(plan, node, GENERATED_STYLE_ID_TOUCH_ACTION),
                             has_style(plan, node, GENERATED_STYLE_ID_PRESS_CURSOR), error));
    if (area && content.length && (content.at[0] == '\n' || content.at[0] == '\r'))
        put_byte(out, '\n');
    if (option && web_option_lines(context, site))
        web_option_markup(context, site, content);
    else if (markdown) {
        struct slice_option kinds = string_prop(props, GENERATED_PROP_ID_ATOMS);
        struct slice_option faces = string_prop(props, GENERATED_PROP_ID_ATOM_FACES);
        TRY(web_markdown(context, site, content, kinds.value, faces.value, error));
    } else if (content.length)
        web_escape(out, content);
    if (svg)
        put(out, art.content);
    if (submit) {
        if (area)
            put(out, TEXT("</textarea>"));
        if (login.length)
            put(out, TEXT("<button type=\"submit\" hidden data-k=\"submit\"></button>"));
        put(out, TEXT("</form>"));
        *tag = (struct slice){};
    } else if (slice_in(*tag, "img", "input", "hr", "source"))
        *tag = (struct slice){};
    if (!tag->length)
        web_grouped_end(context, site);
    return true;
}
