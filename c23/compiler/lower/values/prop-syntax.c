// contract/lower/src/values/prop_syntax.rs
#include "../lower.h"

// prop_syntax.rs:26-78
struct prop_syntax prop_syntax(struct slice name, enum generated_prop_id prop) {
    struct slice_list_slice_pair_option hint = generated_prop_id_image_hint(prop);
    if (hint.some)
        return (struct prop_syntax){PROP_SYNTAX_IMAGE_HINT, .image_hint = hint.value.first};
    struct slice_slice_list_pair_option aria = prop_value_aria_words(prop);
    if (aria.some)
        return (struct prop_syntax){PROP_SYNTAX_ARIA_WORDS,
                                    .aria_words = {aria.value.first, aria.value.second}};
    struct media_literal_option media = media_literal(name);
    if (media.some)
        return (struct prop_syntax){PROP_SYNTAX_MEDIA, .media = media.value};
    switch (prop) {
    case GENERATED_PROP_ID_TAB_BAR_MINIMIZE:
        return (struct prop_syntax){PROP_SYNTAX_WORDS,
                                    .words = {LIST_OF(struct slice_list, TEXT("automatic"), TEXT("never"),
                                                      TEXT("on-scroll-down"), TEXT("on-scroll-up")),
                                              TEXT("`tab-bar-minimize` takes \"automatic\", \"never\", "
                                                   "\"on-scroll-down\" or \"on-scroll-up\"")}};
    case GENERATED_PROP_ID_STATUS_BAR_ANIMATION:
        return (struct prop_syntax){PROP_SYNTAX_WORDS,
                                    .words = {LIST_OF(struct slice_list, TEXT("none"), TEXT("fade")),
                                              TEXT("`status-bar-animation` takes \"none\" or \"fade\"")}};
    // @ref LLP 1115.000 D5.2 — no bar is something a route says, in one word.
    case GENERATED_PROP_ID_NAVIGATION_BAR:
        return (struct prop_syntax){
            PROP_SYNTAX_WORDS,
            .words = {
                LIST_OF(struct slice_list, TEXT("none"), TEXT("auto"), TEXT("transparent"), TEXT("clear"),
                        TEXT("opaque")),
                TEXT(
                    "`navigationBar` takes \"none\" (this route shows no navigation bar: a full-bleed screen "
                    "that draws its own way back), \"transparent\" (the bar drawn clear at the top of the "
                    "route's scroller, whose content starts under it: a full-bleed picture), \"clear\" (no "
                    "background behind the bar's title and buttons, also while the page scrolls), \"opaque\" "
                    "(a "
                    "background also at the top of the page) or \"auto\" (the platform's bar, the "
                    "default)")}};
    // A sheet's grabber, said or left to the platform (LLP 1115 §2).
    case GENERATED_PROP_ID_NAVIGATION_GRABBER:
        return (struct prop_syntax){
            PROP_SYNTAX_WORDS,
            .words = {LIST_OF(struct slice_list, TEXT("visible"), TEXT("hidden"), TEXT("auto")),
                      TEXT("`navigationGrabber` takes \"visible\", \"hidden\" or \"auto\" (the default: the "
                           "platform's, "
                           "a grabber on a sheet with several detents)")}};
    // @ref LLP 1115.000 D5.5 — the ways the navigation root offers now.
    case GENERATED_PROP_ID_NAVIGATION_HISTORY:
        return (struct prop_syntax){
            PROP_SYNTAX_WORDS,
            .words = {
                LIST_OF(struct slice_list, TEXT("back forward"), TEXT("back"), TEXT("forward"), TEXT("none")),
                TEXT(
                    "`navigationHistory` takes \"back forward\" (the default: Back and Forward, wherever the "
                    "router has somewhere to go), \"back\", \"forward\" or \"none\", the ways through "
                    "history "
                    "the navigation root offers now")}};
    // LLP 1115 D6, LLP 1252 D3.
    case GENERATED_PROP_ID_RETURN_PRESSES:
        return (struct prop_syntax){
            PROP_SYNTAX_WORDS,
            .words = {LIST_OF(struct slice_list, TEXT("descendants"), TEXT("none"), TEXT("default")),
                      TEXT("`-exact-return-presses` takes \"descendants\" or \"none\" on a container, or "
                           "\"default\" "
                           "on one alert or header button")}};
    case GENERATED_PROP_ID_BUTTON_ROLE:
        return (struct prop_syntax){
            PROP_SYNTAX_WORDS,
            .words = {LIST_OF(struct slice_list, TEXT("close"), TEXT("cancel"), TEXT("confirm")),
                      TEXT("`-exact-button-role` takes \"close\", \"cancel\" or \"confirm\"")}};
    case GENERATED_PROP_ID_APP_REGION:
        return (struct prop_syntax){PROP_SYNTAX_WORDS,
                                    .words = {LIST_OF(struct slice_list, TEXT("drag"), TEXT("no-drag")),
                                              TEXT("`app-region` takes \"drag\" or \"no-drag\"")}};
    case GENERATED_PROP_ID_SEVERITY:
        return (struct prop_syntax){PROP_SYNTAX_WORDS,
                                    .words = {LIST_OF(struct slice_list, TEXT("critical")),
                                              TEXT("`-exact-severity` takes \"critical\"")}};
    case GENERATED_PROP_ID_TRANSFER_EFFECT:
        return (struct prop_syntax){
            PROP_SYNTAX_WORDS, .words = {LIST_OF(struct slice_list, TEXT("copy"), TEXT("move")),
                                         TEXT("`effectAllowed` takes \"copy\" (the default) or \"move\"")}};
    case GENERATED_PROP_ID_ALPHA:
        return (struct prop_syntax){PROP_SYNTAX_WORDS, .words = {LIST_OF(struct slice_list, TEXT("stacked")),
                                                                 TEXT("`alpha` takes \"stacked\"")}};
    case GENERATED_PROP_ID_SEARCH_BAR_PLACEMENT:
        return (struct prop_syntax){PROP_SYNTAX_WORDS,
                                    .words = {LIST_OF(struct slice_list, TEXT("automatic"), TEXT("stacked")),
                                              TEXT("`searchBarPlacement` takes \"stacked\" (the field has a "
                                                   "row of its own below the title) or "
                                                   "\"automatic\" (the default)")}};
    case GENERATED_PROP_ID_SEARCH_SCOPE_ACTIVATION:
        return (struct prop_syntax){
            PROP_SYNTAX_WORDS,
            .words = {LIST_OF(struct slice_list, TEXT("text-entry")),
                      TEXT("`searchScopeActivation` takes \"text-entry\". Without it, the scopes "
                           "appear with the search")}};
    case GENERATED_PROP_ID_WRITING_SUGGESTIONS:
        return (struct prop_syntax){PROP_SYNTAX_WORDS,
                                    .words = {LIST_OF(struct slice_list, TEXT("true"), TEXT("false")),
                                              TEXT("`writingsuggestions` takes true or false")}};
    case GENERATED_PROP_ID_TEXT_AXIS:
        return (struct prop_syntax){PROP_SYNTAX_WORDS,
                                    .words = {LIST_OF(struct slice_list, TEXT("vertical")),
                                              TEXT("`-exact-text-axis` takes \"vertical\"")}};
    case GENERATED_PROP_ID_FOCUS_GUIDE:
        return (struct prop_syntax){PROP_SYNTAX_WORDS, .words = {LIST_OF(struct slice_list, TEXT("auto")),
                                                                 TEXT("`focusGuide` takes \"auto\"")}};
    case GENERATED_PROP_ID_MENU_ORDER:
        return (struct prop_syntax){
            PROP_SYNTAX_WORDS,
            .words = {
                LIST_OF(struct slice_list, TEXT("fixed"), TEXT("priority"), TEXT("automatic")),
                TEXT(
                    "`menuOrder` takes \"fixed\" (the rows as written, wherever the menu opens), "
                    "\"priority\" "
                    "(the first row nearest the finger) or \"automatic\" (the default: the platform's order, "
                    "which on iOS shows a menu that opens upward last row first)")}};
    case GENERATED_PROP_ID_WAKELOCK:
        return (struct prop_syntax){PROP_SYNTAX_WORDS,
                                    .words = {LIST_OF(struct slice_list, TEXT("screen"), TEXT("none")),
                                              TEXT("`wakelock` takes \"screen\" (the display stays awake "
                                                   "while this element is displayed) or "
                                                   "\"none\" (the default)")}};
    case GENERATED_PROP_ID_ORIENTATIONLOCK:
        return (struct prop_syntax){
            PROP_SYNTAX_WORDS,
            .words = {LIST_OF(struct slice_list, TEXT("portrait"), TEXT("landscape"),
                              TEXT("portrait-primary"), TEXT("portrait-secondary"), TEXT("landscape-primary"),
                              TEXT("landscape-secondary"), TEXT("natural"), TEXT("any"), TEXT("current"),
                              TEXT("none")),
                      TEXT("`orientationlock` takes a Screen Orientation API lock type (\"portrait\", "
                           "\"landscape\", "
                           "\"portrait-primary\", \"portrait-secondary\", \"landscape-primary\", "
                           "\"landscape-secondary\", \"natural\", \"any\"), \"current\" (the orientation the "
                           "window has "
                           "when the lock begins) or \"none\" (the default)")}};
    case GENERATED_PROP_ID_ACCESSIBILITY_LIVE:
        return (struct prop_syntax){
            PROP_SYNTAX_WORDS,
            .words = {LIST_OF(struct slice_list, TEXT("off"), TEXT("polite"), TEXT("assertive")),
                      TEXT("`aria-live` takes \"off\", \"polite\" or \"assertive\"")}};
    case GENERATED_PROP_ID_ACCESSIBILITY_SPEAK_AS:
        return (struct prop_syntax){
            PROP_SYNTAX_WORDS,
            .words = {
                LIST_OF(struct slice_list, TEXT("normal"), TEXT("spell-out"), TEXT("literal-punctuation")),
                TEXT("`speak-as` takes \"normal\", \"spell-out\" or \"literal-punctuation\"")}};
    case GENERATED_PROP_ID_ATOMS:
        return (struct prop_syntax){PROP_SYNTAX_ATOMS};
    case GENERATED_PROP_ID_MARKUP:
        return (struct prop_syntax){PROP_SYNTAX_WORDS,
                                    .words = {LIST_OF(struct slice_list, TEXT("markdown"), TEXT("none")),
                                              TEXT("`markup` is \"markdown\" or \"none\"")}};
    case GENERATED_PROP_ID_GLASS_GROUP:
        return (struct prop_syntax){PROP_SYNTAX_GLASS_GROUP};
    case GENERATED_PROP_ID_INTERSECT_MARGIN:
        return (struct prop_syntax){PROP_SYNTAX_INTERSECT_MARGIN};
    case GENERATED_PROP_ID_IMAGE_SOURCE:
    case GENERATED_PROP_ID_TIP_IMAGE:
        return (struct prop_syntax){PROP_SYNTAX_SYMBOL};
    case GENERATED_PROP_ID_BACKGROUND_MATERIAL:
        return (struct prop_syntax){PROP_SYNTAX_MATERIAL};
    case GENERATED_PROP_ID_ACCESSIBILITY_ROLE:
        return (struct prop_syntax){PROP_SYNTAX_ROLE};
    case GENERATED_PROP_ID_TARGET:
        return (struct prop_syntax){PROP_SYNTAX_TARGET};
    case GENERATED_PROP_ID_STATUS_BAR_STYLE:
        return (struct prop_syntax){PROP_SYNTAX_STATUS_BAR_STYLE};
    case GENERATED_PROP_ID_NAVIGATION_DETENT:
        return (struct prop_syntax){PROP_SYNTAX_DETENT};
    case GENERATED_PROP_ID_PARAGRAPH_DIRS:
        return (struct prop_syntax){PROP_SYNTAX_PARAGRAPH_DIRS};
    case GENERATED_PROP_ID_NAVIGATION_SPLIT:
        return (struct prop_syntax){PROP_SYNTAX_SPLIT_WIDTH};
    default:
        if (valued_prop_ty(prop) == PROP_TY_INT)
            return (struct prop_syntax){PROP_SYNTAX_INTEGER};
        if (slice_starts(name, TEXT("aria-")) && valued_prop_ty(prop) == PROP_TY_BOOL)
            return (struct prop_syntax){PROP_SYNTAX_ARIA_BOOL};
        return (struct prop_syntax){PROP_SYNTAX_VALUE};
    }
}
