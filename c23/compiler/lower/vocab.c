// contract/lower/src/vocab.rs
#include "lower.h"

static const struct slice_generated_prop_id_pair TRANSFER_FIELDS_1[] = {
    {TEXT("text"), GENERATED_PROP_ID_TRANSFER_TEXT},
    {TEXT("html"), GENERATED_PROP_ID_TRANSFER_HTML},
    {TEXT("type"), GENERATED_PROP_ID_TRANSFER_TYPE},
    {TEXT("data"), GENERATED_PROP_ID_TRANSFER_DATA},
    {TEXT("pictures"), GENERATED_PROP_ID_TRANSFER_PICTURES},
    {TEXT("files"), GENERATED_PROP_ID_TRANSFER_FILES},
    {TEXT("names"), GENERATED_PROP_ID_TRANSFER_NAMES},
    {TEXT("effectAllowed"), GENERATED_PROP_ID_TRANSFER_EFFECT},
};
const struct slice_generated_prop_id_pair_list TRANSFER_FIELDS = {(void *)TRANSFER_FIELDS_1, 8, 0};

static struct slice_attr_target_pair_list vocab_attrs_ref(void);

// The attribute table, built on first use. A compile fills it once, in the arena.
static thread_local struct slice_attr_target_pair_list vocab_attrs_cache;
static thread_local bool vocab_attrs_cache_ready;

// Whether a style or widget name is an attribute an author can write: not a part's declaration.
static bool vocab_attr_name_kept(struct slice name) {
    return !slice_starts(name, TEXT("::")) && !slice_equal(name, PRESS_OPACITY_TO);
}

// vocab.rs:16-29
struct slice_option vocab_accepts(enum generated_prop_id prop) {
    switch (prop) {
    case GENERATED_PROP_ID_AUDIOVISUAL_BACKGROUND_PLAYBACK_POLICY:
        return (struct slice_option){true, TEXT("\"automatic\", \"pauses\" or \"continuesIfPossible\"")};
    case GENERATED_PROP_ID_LIFT_INSET:
        return (struct slice_option){true, TEXT("inset(<px>) with an optional round <px> radius")};
    case GENERATED_PROP_ID_LIFT_BACKGROUND:
        return (struct slice_option){
            true, TEXT("auto, transparent, or an Exact background or grouped background role")};
    case GENERATED_PROP_ID_DROP_ACCEPT:
        return (struct slice_option){
            true, TEXT("one literal x-exact/<name> with a drop action, or on the web a list of file types")};
    case GENERATED_PROP_ID_TEXT_RESERVATION:
        return (struct slice_option){true, TEXT("a list of strings, as in [\"Hide\", \"Reveal character\"]")};
    case GENERATED_PROP_ID_DROP_REJECT:
        return (struct slice_option){true, TEXT("a list of local item ids excluded by dropAccept")};
    case GENERATED_PROP_ID_NAVIGATION_DETENT:
        return (struct slice_option){true,
                                     TEXT("space-separated large, medium, finite positive point heights, or "
                                          "percentages of the sheet's maximum "
                                          "height above 0% and at most 100%; fit-content alone or as "
                                          "fit-content large; otherwise ascending, "
                                          "point heights and percentages (or medium) not mixed, large last")};
    case GENERATED_PROP_ID_TARGET:
        return (struct slice_option){
            true,
            TEXT("empty, _blank, _self, _parent or _top (HTML's keywords, in any case), or a window's name, "
                 "which does "
                 "not start with _ and is not window-<n> (the agent's label for a window without a name)")};
    case GENERATED_PROP_ID_PARAGRAPH_DIRS:
        return (struct slice_option){
            true, TEXT("ltr, rtl or auto, HTML's dir words: written, one word for every line; bound, one per "
                       "source line in "
                       "order, separated by white space, a line past the last word taking the last")};
    default:
        return (struct slice_option){};
    }
}

// vocab.rs:293-295
struct slice vocab_collection_edge_refusal(struct slice event) {
    return format(
        "`{}` belongs to a virtualized list. Write `list virtualized=true` with one direct keyed `for`. Only "
        "a non-empty collection reports edges. A plain list lays out all its children and has no collection "
        "window. For a plain feed or masonry on the web or macOS, place an `intersect=` marker after the "
        "columns as in `contract vocab responsive-columns`.\nview intersect=loadMore "
        "intersect-margin=\"0px 0px 800px 0px\"\n  height=1",
        event);
}

// vocab.rs:378-383
struct slice_list vocab_sorted(struct slice_list names) {
    struct slice_list list = slice_list_clone(names);
    SORT(&list, slice_order);
    DEDUP(&list, slice_order);
    return list;
}

// vocab.rs:513-531
static struct slice_attr_target_pair_list vocab_attrs_ref(void) {
    if (!vocab_attrs_cache_ready) {
        clear_at_end(&vocab_attrs_cache, sizeof vocab_attrs_cache);
        clear_at_end(&vocab_attrs_cache_ready, sizeof vocab_attrs_cache_ready);
        // A part's declaration (`::placeholder color`) is no attribute to write:
        // `contract vocab ::placeholder` describes the block. Nor is lowering's
        // own row for `:active`'s `opacity` (LLP 1121 D8).
        struct slice_list styles = {};
        EACH (row, STYLE_NAMES)
            if (vocab_attr_name_kept(row->first))
                PUSH(&styles, row->first);
        EACH (row, GENERATED_PROP_ID_WIDGET_ARIA)
            if (vocab_attr_name_kept(row->name))
                PUSH(&styles, row->name);
        struct slice_list names = {};
        EACH (name, ATTR_CANDIDATES)
            PUSH(&names, *name);
        EACH (name, styles)
            PUSH(&names, *name);
        names = vocab_sorted(names);
        struct slice_attr_target_pair_list out = {};
        EACH (name, names) {
            if (slice_equal(*name, TEXT("alertPart")))
                continue;
            struct attr_target_option target = tags_attr(*name);
            if (target.some)
                PUSH(&out, ((struct slice_attr_target_pair){*name, target.value}));
        }
        vocab_attrs_cache = out;
        vocab_attrs_cache_ready = true;
    }
    return vocab_attrs_cache;
}

// vocab.rs:535-539
struct slice_option vocab_style_longhand(enum generated_style_id id) {
    EACH (pair, vocab_attrs_ref()) {
        const struct attr_target *target = &pair->second;
        if (target->kind == ATTR_TARGET_STYLES && target->styles.count == 1 && target->styles.at[0] == id)
            return (struct slice_option){true, pair->first};
    }
    return (struct slice_option){};
}

// vocab.rs:565-572
struct slice_list vocab_authored_names(enum generated_style_id row) {
    struct slice_list refused = generated_style_id_refused_enum_names(row);
    struct slice_list names = generated_style_id_enum_names(row);
    struct slice_list out = {};
    EACH (name, names)
        if (!slice_list_has(refused, *name))
            PUSH(&out, *name);
    return out;
}

// vocab.rs:619-630
struct style_host_list vocab_style_hosts(enum generated_style_id row) {
    struct slice name = generated_style_id_name(row);
    struct style_host_list out = {};
    EACH (entry, STYLE_HOSTS)
        if (slice_equal(entry->first, name))
            PUSH(&out, ((struct style_host){
                           .host = entry->second,
                           .on = {entry->third.length > 0, entry->third},
                           .none = entry->fourth,
                           .why = entry->fifth,
                       }));
    return out;
}

// vocab.rs:634-654
struct slice_option vocab_default(enum generated_style_id row) {
    struct slice name = generated_style_id_name(row);
    struct slice value = {};
    bool found = false;
    EACH (entry, STYLE_DEFAULTS)
        if (slice_equal(entry->first, name)) {
            value = entry->second;
            found = true;
            break;
        }
    if (!found)
        return (struct slice_option){};
    // An unset pressed colour paints nothing over the node's own (LLP 1061 D7).
    if (row == GENERATED_STYLE_ID_PRESS_BACKGROUND_COLOR || row == GENERATED_STYLE_ID_PRESS_COLOR)
        return (struct slice_option){true, TEXT("none (the node's own)")};
    // Wire `auto` is authored `none` (CSS Sizing 4 `contain-intrinsic-height`), and so is
    // the limit of 100 that shrinks no text.
    if (row == GENERATED_STYLE_ID_CONTAIN_INTRINSIC_HEIGHT || row == GENERATED_STYLE_ID_FIT)
        return (struct slice_option){true, TEXT("none")};
    bool colour = generated_style_id_codec(row) == STYLE_CODEC_COLOR_VALUE;
    if (colour && slice_is(value, "0"))
        return (struct slice_option){true, TEXT("transparent")};
    return (struct slice_option){true, value};
}
