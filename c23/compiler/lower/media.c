// contract/lower/src/media.rs
#include "lower.h"

#define SOURCE_FORM                                                                                          \
    TEXT("`source \"assets/clip.webm\" type=\"video/webm; codecs=vp9\"`, directly in the `video` or "        \
         "`audio`")
#define STACKED_FORM                                                                                         \
    TEXT("`source \"assets/clip.mp4\" type=\"video/mp4\" alpha=\"stacked\"`, directly in the `video`")
static const struct generated_prop_id_slice_pair LOWER_MEDIA_AUDIO_1[] = {
    {GENERATED_PROP_ID_SEMANTIC_TAG, TEXT("audio")}};
const struct tag LOWER_MEDIA_AUDIO = {.node_type = GENERATED_NODE_TYPE_VIDEO,
                                      .fixed_styles = {},
                                      .fixed_props = {(void *)LOWER_MEDIA_AUDIO_1, 1, 0},
                                      .positional = {true, GENERATED_PROP_ID_SRC}};
static const struct generated_style_id_slice_pair MEDIA_SOURCE_1[] = {
    {GENERATED_STYLE_ID_DISPLAY, TEXT("none")}};
static const struct generated_prop_id_slice_pair MEDIA_SOURCE_2[] = {
    {GENERATED_PROP_ID_SEMANTIC_TAG, TEXT("source")}};
const struct tag MEDIA_SOURCE = {.node_type = GENERATED_NODE_TYPE_VIEW,
                                 .fixed_styles = {(void *)MEDIA_SOURCE_1, 1, 0},
                                 .fixed_props = {(void *)MEDIA_SOURCE_2, 1, 0},
                                 .positional = {true, GENERATED_PROP_ID_SRC}};
static const struct slice SESSION_OFFSETS_1[] = {TEXT("seekbackwardOffset"), TEXT("seekforwardOffset")};
static const struct slice_list SESSION_OFFSETS = {(void *)SESSION_OFFSETS_1, 2, 0};
static const struct slice_generated_prop_id_pair MEDIA_METADATA_1[] = {
    {TEXT("title"), GENERATED_PROP_ID_MEDIA_TITLE},
    {TEXT("artist"), GENERATED_PROP_ID_MEDIA_ARTIST},
    {TEXT("album"), GENERATED_PROP_ID_MEDIA_ALBUM},
    {TEXT("artwork"), GENERATED_PROP_ID_MEDIA_ARTWORK},
};
const struct slice_generated_prop_id_pair_list MEDIA_METADATA = {(void *)MEDIA_METADATA_1, 4, 0};

// media.rs:18-31
struct media_literal_option media_literal(struct slice name) {
    if (slice_is(name, "preload"))
        return (struct media_literal_option){
            true,
            {MEDIA_LITERAL_WORDS,
             .words = LIST_OF(struct slice_list, TEXT(""), TEXT("none"), TEXT("metadata"), TEXT("auto"))}};
    if (slice_is(name, "crossorigin"))
        return (struct media_literal_option){
            true,
            {MEDIA_LITERAL_WORDS,
             .words = LIST_OF(struct slice_list, TEXT(""), TEXT("anonymous"), TEXT("use-credentials"))}};
    if (slice_is(name, "controlslist"))
        return (struct media_literal_option){true, {MEDIA_LITERAL_CONTROLS}};
    if (slice_in(name, "volume", "playbackVisibilityThreshold"))
        return (struct media_literal_option){true, {MEDIA_LITERAL_FRACTION}};
    if (slice_is(name, "playbackRate"))
        return (struct media_literal_option){true, {MEDIA_LITERAL_RATE}};
    if (slice_in(name, "currentTime", "startTime", "endTime", "preferredPeakBitRate",
                 "preferredForwardBufferDuration"))
        return (struct media_literal_option){true, {MEDIA_LITERAL_NONNEGATIVE}};
    if (slice_list_has(SESSION_OFFSETS, name))
        return (struct media_literal_option){true, {MEDIA_LITERAL_OFFSET}};
    return (struct media_literal_option){};
}

// media.rs:33-75
bool media_check(struct media_literal kind, struct slice name, const struct expr *value,
                 struct syntax_span span, struct lower_error *error) {
    if (value->kind == EXPR_STR) {
        struct slice text = value->str.text;
        if (kind.kind == MEDIA_LITERAL_WORDS && !slice_list_has(kind.words, text))
            return error_err(TEXT("lower-attr-value"), format("invalid `{}` value `{}`", name, text), span,
                             error);
        if (kind.kind == MEDIA_LITERAL_CONTROLS) {
            struct slice_list tokens = slice_split_whitespace(text);
            EACH (token, tokens)
                if (!slice_in(*token, "nodownload", "nofullscreen", "noremoteplayback"))
                    return error_err(TEXT("lower-attr-value"), TEXT("unknown controlslist token"), span,
                                     error);
        }
    }
    struct f64_option number = values_numeric_literal(value);
    if (!number.some)
        return true;
    if (kind.kind == MEDIA_LITERAL_OFFSET && !(isfinite(number.value) && number.value > 0.0))
        return error_err(TEXT("lower-attr-value"), format("`{}` is a number of seconds greater than 0", name),
                         span, error);
    double low = 0.0, high = 0.0;
    switch (kind.kind) {
    case MEDIA_LITERAL_FRACTION:
        low = 0.0;
        high = 1.0;
        break;
    case MEDIA_LITERAL_RATE:
        low = 0.25;
        high = 4.0;
        break;
    case MEDIA_LITERAL_NONNEGATIVE:
        low = 0.0;
        high = DBL_MAX;
        break;
    default:
        return true;
    }
    if (!(number.value >= low && number.value <= high))
        return error_err(TEXT("lower-attr-value"), format("`{}` is outside its supported range", name), span,
                         error);
    return true;
}

// The row of `audio_rows` that the author did not write.
static struct ast_attr media_audio_attr(struct slice name, struct expr value, struct syntax_span span) {
    return (struct ast_attr){name, value, span, false};
}

// The `width` and `height` of an audio with controls.
static struct ast_attr_list media_audio_sized(struct syntax_span span) {
    return LIST_OF(
        struct ast_attr_list,
        media_audio_attr(TEXT("width"), (struct expr){EXPR_NUMBER, .number = {300.0, span}}, span),
        media_audio_attr(TEXT("height"), (struct expr){EXPR_NUMBER, .number = {54.0, span}}, span));
}

// media.rs:92-161
bool media_audio_rows(struct slice tag, struct ast_attr_list attrs, struct syntax_span span,
                      struct ast_attr_list_option *out, struct lower_error *error) {
    *out = (struct ast_attr_list_option){};
    if (!slice_is(tag, "audio"))
        return true;
    EACH (a, attrs)
        if (slice_in(a->name, "poster", "playsinline", "playbackVisibilityThreshold"))
            return error_err(TEXT("lower-attr-tag"),
                             format("`{}` belongs to `video`: an `audio` shows no picture", a->name), a->span,
                             error);
    struct expr_option shown = {};
    EACH_BACK (a, attrs)
        if (slice_is(a->name, "display")) {
            shown = (struct expr_option){true, expr_clone(&a->value)};
            break;
        }
    const struct expr *controls = nullptr;
    EACH_BACK (a, attrs)
        if (slice_is(a->name, "controls")) {
            controls = &a->value;
            break;
        }
    struct ast_attr_list rows = {};
    if (controls && controls->kind == EXPR_BOOL && controls->bool_.value) {
        EXTEND(&rows, media_audio_sized(span));
        EXTEND(&rows, ast_attr_list_clone(attrs));
    } else if (!controls || (controls->kind == EXPR_BOOL && !controls->bool_.value)) {
        EACH (a, attrs)
            if (!slice_is(a->name, "display"))
                PUSH(&rows, ast_attr_clone(a));
        PUSH(&rows,
             media_audio_attr(TEXT("display"), (struct expr){EXPR_STR, .str = {TEXT("none"), span}}, span));
    } else {
        EXTEND(&rows, media_audio_sized(span));
        EACH (a, attrs)
            if (!slice_is(a->name, "display"))
                PUSH(&rows, ast_attr_clone(a));
        struct expr on = shown.some ? shown.value : (struct expr){EXPR_STR, .str = {TEXT("block"), span}};
        struct expr display = {EXPR_TERNARY,
                               .ternary = {BOX(expr_clone(controls)), BOX(on),
                                           BOX((struct expr){EXPR_STR, .str = {TEXT("none"), span}}), span}};
        PUSH(&rows, media_audio_attr(TEXT("display"), display, span));
    }
    *out = (struct ast_attr_list_option){true, rows};
    return true;
}

// media.rs:172-174
bool media_is_source(const struct ast_node *node) {
    return node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "source");
}

LIST(media_file_list, struct media_file);

static bool media_sources_unplayed(struct slice format, struct slice_list unplayed) {
    EACH (word, unplayed)
        if (slice_contains(format, *word))
            return true;
    return false;
}

// The first file that `stacked` selects and whose format plays on the host.
static const struct media_file *media_sources_first_file(struct media_file_list files,
                                                         struct slice_list unplayed, bool stacked) {
    EACH (file, files)
        if (file->stacked.some == stacked && !media_sources_unplayed(file->format, unplayed))
            return file;
    return nullptr;
}

// media.rs:198-307
bool media_sources(struct slice_slice_option_pair arg0, bool has_src, struct ast_attr_list attrs,
                   struct ast_node_list children, struct slice_option host, struct syntax_span span,
                   struct ast_attr_list_ast_node_list_pair_option *out, struct lower_error *error) {
    struct slice tag = arg0.first;
    struct slice_option parent = arg0.second;
    *out = (struct ast_attr_list_ast_node_list_pair_option){};
    if (slice_is(tag, "source")
        && !(parent.some && (slice_is(parent.value, "video") || slice_is(parent.value, "audio"))))
        return error_err(TEXT("lower-media-source"), format("Write {}.", SOURCE_FORM), span, error);
    if (!slice_in(tag, "video", "audio"))
        return true;
    EACH (a, attrs)
        if (slice_is(a->name, "alpha"))
            return error_err(TEXT("lower-media-source"),
                             format("`alpha` describes one file. Write {}.", STACKED_FORM), a->span, error);
    const struct ast_node *first = nullptr;
    struct ast_node_ref_list walk = ast_node_walk(children);
    EACH (node, walk)
        if (media_is_source(*node)) {
            first = *node;
            break;
        }
    if (!first)
        return true;
    EACH (child, children)
        if (!media_is_source(child))
            return error_err(
                TEXT("lower-media-source"),
                format("Write each `source` directly in the `{}`, which holds nothing else. To play other "
                       "files, change the `src` of a `source`, or write one `{}` in each arm of an `if`.",
                       tag, tag),
                ast_node_span(child), error);
    if (has_src)
        return error_err(TEXT("lower-media-source"),
                         format("A `{}` with a `src` plays no `source`. Remove one of the two.", tag),
                         ast_node_span(first), error);
    struct media_file_list files = {};
    EACH (child, children) {
        struct media_file file = {};
        if (!media_check_source(tag, child, &file, error))
            return false;
        PUSH(&files, file);
    }
    struct slice host_name;
    if (!host.some || slice_is(host.value, "web")) {
        struct ast_node_list plain = {};
        EACH (file, files)
            if (!file->stacked.some)
                PUSH(&plain, ast_node_clone(file->node));
        if (plain.count == files.count)
            return true;
        if (plain.count) {
            *out =
                (struct ast_attr_list_ast_node_list_pair_option){true, {ast_attr_list_clone(attrs), plain}};
            return true;
        }
        if (host.some)
            return error_err(
                TEXT("lower-media-source"),
                TEXT("Only Android plays a stacked file. Add a `source` with VP9 with alpha for Chromium "
                     "and Firefox, and one with HEVC with alpha for Safari."),
                ast_node_span(first), error);
        host_name = TEXT("android");
    } else {
        host_name = host.value;
    }
    struct slice_list unplayed = {};
    if (slice_in(host_name, "ios", "macos"))
        unplayed = LIST_OF(struct slice_list, TEXT("webm"), TEXT("ogg"), TEXT("ogv"), TEXT("oga"));
    else if (slice_is(host_name, "android") && slice_is(tag, "audio"))
        unplayed = LIST_OF(struct slice_list, TEXT("webm"), TEXT("quicktime"), TEXT("mov"));
    else if (slice_is(host_name, "android"))
        unplayed = LIST_OF(struct slice_list, TEXT("webm"), TEXT("ogg"), TEXT("ogv"), TEXT("quicktime"),
                           TEXT("mov"));
    else
        return error_err(
            TEXT("lower-media-source"),
            format("`source` works on the web, iOS, macOS and Android. For {}, give the `{}` one `src`. "
                   "An app for both puts the `{}` in a component and loads that file `by platform`.",
                   host_name, tag, tag),
            ast_node_span(first), error);
    bool joins = slice_is(host_name, "android");
    const struct media_file *file = joins ? media_sources_first_file(files, unplayed, true) : nullptr;
    if (!file)
        file = media_sources_first_file(files, unplayed, false);
    if (!file) {
        struct slice played = TEXT("MPEG-4 or QuickTime file");
        if (slice_is(tag, "audio"))
            played = TEXT("MP3 or MPEG-4 file");
        else if (joins)
            played = TEXT(
                "MPEG-4 file. For a clear background, stack the picture and its mask in that file and add "
                "`alpha=\"stacked\"`");
        return error_err(
            TEXT("lower-media-source"),
            format("{} plays none of these files. Add a `source` with an {}.", host_name, played),
            ast_node_span(first), error);
    }
    struct ast_attr_list rows = ast_attr_list_clone(attrs);
    PUSH(&rows, ((struct ast_attr){TEXT("src"), expr_clone(file->address), expr_span(file->address), true}));
    if (file->stacked.some) {
        struct syntax_span at = file->stacked.value;
        EACH (a, rows)
            if (slice_is(a->name, "controls") && !(a->value.kind == EXPR_BOOL && !a->value.bool_.value))
                return error_err(
                    TEXT("lower-media-source"),
                    TEXT("Android draws a stacked video in the page, where the player's own controls cannot "
                         "appear. Remove `controls` and draw buttons that set `paused` and `muted`."),
                    a->span, error);
        PUSH(&rows, ((struct ast_attr){TEXT("alpha"), {EXPR_STR, .str = {TEXT("stacked"), at}}, at, true}));
    }
    *out = (struct ast_attr_list_ast_node_list_pair_option){true, {rows, {}}};
    return true;
}
