// contract/lower/src/media.rs
#include "lower.h"

#define SOURCE_FORM                                                                                          \
    TEXT("`source \"assets/clip.webm\" type=\"video/webm; codecs=vp9\"`, directly in the `video` or "        \
         "`audio`")
#define STACKED_FORM                                                                                         \
    TEXT("`source \"assets/clip.mp4\" type=\"video/mp4\" alpha=\"stacked\"`, directly in the `video`")
static const struct slice SESSION_ACTIONS_1[] = {
    TEXT("seekbackward"),  TEXT("seekforward"), TEXT("seekto"),
    TEXT("previoustrack"), TEXT("nexttrack"),   TEXT("stop"),
};
static const struct slice_list SESSION_ACTIONS = {(void *)SESSION_ACTIONS_1, 6, 0};
static const struct slice SESSION_OFFSETS_1[] = {TEXT("seekbackwardOffset"), TEXT("seekforwardOffset")};
static const struct slice_list SESSION_OFFSETS = {(void *)SESSION_OFFSETS_1, 2, 0};

// The first attribute named `name`, or null.
static const struct ast_attr *find_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// The last attribute named `name`, or null.
static const struct ast_attr *last_attr(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

static const struct ast_attr *find_session(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (slice_list_has(SESSION_ACTIONS, a->name) || slice_list_has(SESSION_OFFSETS, a->name))
            return a;
    return nullptr;
}

static struct f64_option number_of(struct ast_attr_list attrs, struct slice name) {
    const struct ast_attr *a = last_attr(attrs, name);
    return a ? values_numeric_literal(&a->value) : (struct f64_option){};
}

// media.rs:309-389
bool media_check_source(struct slice tag, const struct ast_node *node, struct media_file *out,
                        struct lower_error *error) {
    if (node->kind != AST_NODE_ELEMENT)
        UNREACHABLE("a source is an element");
    const struct ast_attr_list attrs = node->element.attrs;
    EACH (a, attrs) {
        if (!slice_in(a->name, "src", "type", "alpha", "id", "testId")
            && !slice_starts(a->name, TEXT("data-")))
            return error_err(TEXT("lower-media-source"),
                             format("`source` takes no `{}`. It names a file: {}.", a->name, SOURCE_FORM),
                             a->span, error);
    }

    // The addresses are the positional arguments, then the `src` attributes.
    const struct expr *addresses[2] = {};
    uint32_t found = 0;
    for (uint32_t i = 0; i < node->element.positional.count && found < 2; i++)
        addresses[found++] = &node->element.positional.at[i];
    for (uint32_t i = 0; i < attrs.count && found < 2; i++)
        if (slice_is(attrs.at[i].name, "src"))
            addresses[found++] = &attrs.at[i].value;
    if (!found)
        return error_err(TEXT("lower-media-source"), format("`source` needs its file: {}.", SOURCE_FORM),
                         node->element.span, error);
    const struct expr *address = addresses[0];
    if (found == 2)
        return error_err(TEXT("lower-media-source"),
                         format("Write one `source` for each file: {}.", SOURCE_FORM),
                         expr_span(addresses[1]), error);
    if (node->element.children.count)
        return error_err(TEXT("lower-media-source"),
                         format("`source` names a file and holds nothing: {}.", SOURCE_FORM),
                         ast_node_span(&node->element.children.at[0]), error);

    const struct ast_attr *type_attr = find_attr(attrs, TEXT("type"));
    const struct expr *type = type_attr ? &type_attr->value : nullptr;
    struct slice kind = TEXT("");
    if (!type) {
        if (address->kind == EXPR_STR) {
            kind = address->str.text;
            struct slice before = {}, after = {};
            if (slice_rsplit_once(kind, TEXT("."), &before, &after))
                kind = after;
        }
    } else if (type->kind == EXPR_STR && !slice_contains(type->str.text, TEXT("/"))) {
        return error_err(TEXT("lower-media-source"),
                         format("`{}` is no MIME type. Write {}.", type->str.text, SOURCE_FORM),
                         type->str.span, error);
    } else if (type->kind == EXPR_STR) {
        kind = type->str.text;
    } else {
        return error_err(
            TEXT("lower-media-source"),
            format("Write the `type` of a `source` as text, as in {}. Only its address can change.",
                   SOURCE_FORM),
            expr_span(type), error);
    }

    const struct ast_attr *alpha = find_attr(attrs, TEXT("alpha"));
    struct syntax_span_option stacked = {};
    if (alpha && slice_is(tag, "audio"))
        return error_err(TEXT("lower-media-source"), TEXT("An `audio` shows no picture. Remove `alpha`."),
                         alpha->span, error);
    if (alpha && alpha->value.kind == EXPR_STR && slice_is(alpha->value.str.text, "stacked"))
        stacked = (struct syntax_span_option){true, alpha->value.str.span};
    else if (alpha)
        return error_err(
            TEXT("lower-media-source"),
            format("`alpha` takes \"stacked\": the lower half of each frame is the mask of the upper "
                   "half. Write {}. A file with a clear background of its own needs no `alpha`.",
                   STACKED_FORM),
            alpha->span, error);

    *out = (struct media_file){node, address, slice_ascii_lower(kind), stacked};
    return true;
}

// media.rs:414-436
bool media_check_video_policy(struct slice tag, const struct ast_attr *a, struct lower_error *error) {
    if (!slice_is(tag, "video"))
        return error_err(TEXT("lower-attr-tag"), format("Use {} only on video", VIDEO_POLICY), a->span,
                         error);
    struct slice_syntax_span_pair_list choices = {};
    values_string_leaves(&a->value, &choices);
    EACH (choice, choices) {
        if (!slice_in(choice->first, "automatic", "pauses", "continuesIfPossible")) {
            struct slice_option accepted =
                vocab_accepts(GENERATED_PROP_ID_AUDIOVISUAL_BACKGROUND_PLAYBACK_POLICY);
            if (!accepted.some)
                UNREACHABLE("the video policy has a literal grammar");
            return error_err(TEXT("lower-attr-value"), format("Set {} to {}.", VIDEO_POLICY, accepted.value),
                             choice->second, error);
        }
    }
    return true;
}

// media.rs:442-472
bool media_check_part(struct slice tag, struct ast_attr_list attrs, struct lower_error *error) {
    const struct ast_attr *part = last_attr(attrs, LOWER_MEDIA_START);
    if (!part)
        part = last_attr(attrs, END);
    if (!part)
        return true;
    if (!slice_is(tag, "video"))
        return error_err(TEXT("lower-attr-tag"), format("`{}` belongs to `video`, not `{}`", part->name, tag),
                         part->span, error);
    const struct ast_attr *controls = last_attr(attrs, TEXT("controls"));
    if (controls && !(controls->value.kind == EXPR_BOOL && !controls->value.bool_.value))
        return error_err(
            TEXT("lower-attr-value"),
            TEXT("A `video` with `startTime` or `endTime` takes no `controls`, which show the whole "
                 "file. Give the app its own buttons."),
            controls->span, error);
    struct f64_option start = number_of(attrs, LOWER_MEDIA_START);
    struct f64_option end = number_of(attrs, END);
    double start_value = start.some ? start.value : 0.0;
    if (end.some && end.value <= start_value)
        return error_err(TEXT("lower-attr-value"), TEXT("`endTime` is a time after `startTime`"),
                         last_attr(attrs, END)->span, error);
    return true;
}

// media.rs:477-516
bool media_check_session(struct slice tag, struct ast_attr_list attrs, struct lower_error *error) {
    const struct ast_attr *policy = find_attr(attrs, VIDEO_POLICY);
    if (policy && !media_check_video_policy(tag, policy, error))
        return false;
    bool media = slice_in(tag, "audio", "video");
    const struct ast_attr *metadata = find_attr(attrs, TEXT("metadata"));
    if (metadata && !media)
        return error_err(
            TEXT("lower-attr-tag"),
            format("`metadata` belongs to `audio` or `video`, not `{}`: it claims the media session for "
                   "a player",
                   tag),
            metadata->span, error);
    const struct ast_attr *session = find_session(attrs);
    if (session && !media)
        return error_err(
            TEXT("lower-attr-tag"),
            format("`{}` belongs to an `audio` or `video`'s media session, not `{}`", session->name, tag),
            session->span, error);
    if (session && !metadata)
        return error_err(
            TEXT("lower-media-session"),
            format("`{}=` belongs to a media session: give this `{}` a `metadata=`", session->name, tag),
            session->span, error);
    return true;
}

// media.rs:523-559
bool lower_lowerer_media_metadata(struct lower_lowerer *self, const struct ast_attr *a,
                                  const struct types_scope *scope, uint16_t locals,
                                  struct bindings_row_list *bindings, struct lower_error *error) {
    struct asm_ asm_ = asm__new();
    struct types_ty ty = {};
    uint16_t compiled_locals = locals;
    if (!expr_compile(self, &asm_, &a->value, scope, &compiled_locals, &ty, error))
        return false;
    if (!(ty.kind == TYPES_TY_RECORD && slice_is(ty.record, "MediaMetadata")))
        return error_err(
            TEXT("lower-attr-type"),
            format("`metadata` takes a `MediaMetadata(title=…, artist=…, album=…, artwork=…)`, given `{}`",
                   types_ty_text(&ty)),
            a->span, error);
    const struct expr_list *literal = nullptr;
    if (a->value.kind == EXPR_CALL && slice_is(a->value.call.name, "MediaMetadata")
        && !records_base(a->value.call.args))
        literal = &a->value.call.args;
    EACH (metadata, MEDIA_METADATA) {
        const struct expr *named = nullptr;
        if (literal) {
            EACH (arg, *literal) {
                if (arg->kind == EXPR_NAMED_ARG && slice_equal(arg->named_arg.name, metadata->first)) {
                    named = arg->named_arg.value;
                    break;
                }
            }
        }
        struct expr fallback = {};
        if (!named)
            fallback =
                (struct expr){EXPR_MEMBER, .member = {BOX(expr_clone(&a->value)), metadata->first, a->span}};
        struct plan_code_types_ty_pair typed = {};
        if (!lower_lowerer_typed_code(self, named ? named : &fallback, scope, locals, &typed, error))
            return false;
        PUSH(bindings, lower_prop_row(metadata->second, typed.first, a->written));
    }
    return true;
}
