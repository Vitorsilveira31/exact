// kernel/style/src/decoration_styles.rs
#include "style.h"

#if STYLE_DECORATION_TABLES
// The text serde_json gives for a value of the wrong kind, as its `Unexpected` displays it.
static struct slice decoration_unexpected(const struct json *value) {
    switch (value->kind) {
    case JSON_NULL:
        return TEXT("null");
    case JSON_BOOL:
        return format("boolean `{}`", value->boolean);
    case JSON_UNSIGNED:
        return format("integer `{}`", value->whole);
    case JSON_SIGNED:
        return format("integer `{}`", value->negative);
    case JSON_DOUBLE:
        return format("floating point `{}`", value->number);
    case JSON_STRING: {
        struct builder b = {};
        put(&b, TEXT("string "));
        put_text_debug(&b, value->string);
        return built(&b);
    }
    case JSON_ARRAY:
        return TEXT("sequence");
    case JSON_OBJECT:
        return TEXT("map");
    }
}

static struct slice decoration_invalid_type(const struct json *value, struct slice expected) {
    return format("invalid type: {}, expected {}", decoration_unexpected(value), expected);
}

// The `u32` that a row's bit must be, as serde_json reads it.
static bool decoration_check_bit(const struct json *value, struct slice *error) {
    if (value->kind == JSON_UNSIGNED && value->whole <= UINT32_MAX)
        return true;
    if (value->kind == JSON_UNSIGNED)
        *error = format("invalid value: integer `{}`, expected u32", value->whole);
    else if (value->kind == JSON_SIGNED)
        *error = format("invalid value: integer `{}`, expected u32", value->negative);
    else
        *error = decoration_invalid_type(value, TEXT("u32"));
    return false;
}

// Each row is a pair of a `u32` and any value; the rows of one declaration are a sequence.
static bool decoration_check_rows(const struct json *rows, struct slice *error) {
    if (rows->kind != JSON_ARRAY) {
        *error = decoration_invalid_type(rows, TEXT("a sequence"));
        return false;
    }
    EACH (row, rows->array) {
        if (row->kind != JSON_ARRAY) {
            *error = decoration_invalid_type(row, TEXT("a tuple of size 2"));
            return false;
        }
        if (!row->array.count) {
            *error = TEXT("invalid length 0, expected a tuple of size 2");
            return false;
        }
        if (!decoration_check_bit(&row->array.at[0], error))
            return false;
        if (row->array.count < 2) {
            *error = format("invalid length {}, expected a tuple of size 2", row->array.count);
            return false;
        }
        if (row->array.count > 2) {
            *error = TEXT("trailing comma");
            return false;
        }
    }
    return true;
}

// Writes a struct variant's name and its `style` field.
static void decoration_put_style(struct builder *b, struct slice name, enum generated_style_id style) {
    put(b, name);
    put(b, TEXT(" { style: "));
    generated_style_id_debug(b, style);
    put(b, TEXT(" }"));
}

static void decoration_put_style_reason(struct builder *b, struct slice name, enum generated_style_id style,
                                        struct slice reason) {
    put(b, name);
    put(b, TEXT(" { style: "));
    generated_style_id_debug(b, style);
    put(b, TEXT(", reason: "));
    put_text_debug(b, reason);
    put(b, TEXT(" }"));
}

static struct slice decoration_env_refusal_debug(enum env_refusal refusal) {
    switch (refusal) {
    case ENV_REFUSAL_INDEX_COUNT:
        return TEXT("IndexCount");
    case ENV_REFUSAL_INDEX_FORM:
        return TEXT("IndexForm");
    case ENV_REFUSAL_INDEX_RANGE:
        return TEXT("IndexRange");
    case ENV_REFUSAL_UNKNOWN_VARIABLE:
        return TEXT("UnknownVariable");
    case ENV_REFUSAL_UNLINKED:
        return TEXT("Unlinked");
    }
}

// The Debug text of a refused style write (`{error:?}`): error.rs:246-413, derived Debug.
static struct slice decoration_error_debug(const struct style_value_error *error) {
    struct builder b = {};
    switch (error->kind) {
    case STYLE_VALUE_ERROR_WRONG_KIND:
        put(&b, TEXT("WrongKind { style: "));
        generated_style_id_debug(&b, error->wrong_kind.style);
        put(&b, TEXT(", expected: "));
        put_text_debug(&b, error->wrong_kind.expected);
        put(&b, TEXT(" }"));
        break;
    case STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE:
        decoration_put_style(&b, TEXT("UnknownEnumValue"), error->unknown_enum_value.style);
        break;
    case STYLE_VALUE_ERROR_AUTO_NOT_ADMITTED:
        decoration_put_style(&b, TEXT("AutoNotAdmitted"), error->auto_not_admitted.style);
        break;
    case STYLE_VALUE_ERROR_OUT_OF_RANGE:
        decoration_put_style(&b, TEXT("OutOfRange"), error->out_of_range.style);
        break;
    case STYLE_VALUE_ERROR_BAD_COLOR:
        decoration_put_style(&b, TEXT("BadColor"), error->bad_color.style);
        break;
    case STYLE_VALUE_ERROR_UNSUPPORTED:
        decoration_put_style(&b, TEXT("Unsupported"), error->unsupported.style);
        break;
    case STYLE_VALUE_ERROR_BAD_GRID_TRACKS:
        decoration_put_style(&b, TEXT("BadGridTracks"), error->bad_grid_tracks.style);
        break;
    case STYLE_VALUE_ERROR_BAD_GRID_PLACEMENT:
        decoration_put_style(&b, TEXT("BadGridPlacement"), error->bad_grid_placement.style);
        break;
    case STYLE_VALUE_ERROR_BAD_ENV:
        put(&b, TEXT("BadEnv { style: "));
        generated_style_id_debug(&b, error->bad_env.style);
        put(&b, TEXT(", refusal: "));
        put(&b, decoration_env_refusal_debug(error->bad_env.refusal));
        put(&b, TEXT(" }"));
        break;
    case STYLE_VALUE_ERROR_BAD_COMPARISON:
        decoration_put_style_reason(&b, TEXT("BadComparison"), error->bad_comparison.style,
                                    error->bad_comparison.reason);
        break;
    case STYLE_VALUE_ERROR_BAD_TRANSITION:
        decoration_put_style(&b, TEXT("BadTransition"), error->bad_transition.style);
        break;
    case STYLE_VALUE_ERROR_BAD_SHAPE_OUTSIDE:
        decoration_put_style(&b, TEXT("BadShapeOutside"), error->bad_shape_outside.style);
        break;
    case STYLE_VALUE_ERROR_BAD_CLIP_PATH:
        decoration_put_style(&b, TEXT("BadClipPath"), error->bad_clip_path.style);
        break;
    case STYLE_VALUE_ERROR_BAD_ASPECT_RATIO:
        decoration_put_style(&b, TEXT("BadAspectRatio"), error->bad_aspect_ratio.style);
        break;
    case STYLE_VALUE_ERROR_BAD_BACKGROUND_IMAGE:
        decoration_put_style(&b, TEXT("BadBackgroundImage"), error->bad_background_image.style);
        break;
    case STYLE_VALUE_ERROR_BAD_TEXT_SHADOW:
        decoration_put_style(&b, TEXT("BadTextShadow"), error->bad_text_shadow.style);
        break;
    case STYLE_VALUE_ERROR_BAD_FONT_VARIATIONS:
        decoration_put_style(&b, TEXT("BadFontVariations"), error->bad_font_variations.style);
        break;
    case STYLE_VALUE_ERROR_BAD_FONT_FEATURES:
        decoration_put_style(&b, TEXT("BadFontFeatures"), error->bad_font_features.style);
        break;
    case STYLE_VALUE_ERROR_BAD_MASK_IMAGE:
        decoration_put_style(&b, TEXT("BadMaskImage"), error->bad_mask_image.style);
        break;
    case STYLE_VALUE_ERROR_BAD_CORNER_SHAPE:
        decoration_put_style(&b, TEXT("BadCornerShape"), error->bad_corner_shape.style);
        break;
    case STYLE_VALUE_ERROR_BAD_DRAG_TIMELINE:
        decoration_put_style(&b, TEXT("BadDragTimeline"), error->bad_drag_timeline.style);
        break;
    case STYLE_VALUE_ERROR_BAD_ANIMATION_TIMELINE:
        decoration_put_style(&b, TEXT("BadAnimationTimeline"), error->bad_animation_timeline.style);
        break;
    case STYLE_VALUE_ERROR_BAD_ANIMATION_RANGE:
        decoration_put_style(&b, TEXT("BadAnimationRange"), error->bad_animation_range.style);
        break;
    case STYLE_VALUE_ERROR_BAD_TIMELINE_SCOPE:
        decoration_put_style(&b, TEXT("BadTimelineScope"), error->bad_timeline_scope.style);
        break;
    case STYLE_VALUE_ERROR_BAD_TIMELINE_NAME:
        decoration_put_style(&b, TEXT("BadTimelineName"), error->bad_timeline_name.style);
        break;
    case STYLE_VALUE_ERROR_BAD_VIEW_TIMELINE_INSET:
        decoration_put_style(&b, TEXT("BadViewTimelineInset"), error->bad_view_timeline_inset.style);
        break;
    case STYLE_VALUE_ERROR_BAD_POSITION_TRY_FALLBACKS:
        decoration_put_style(&b, TEXT("BadPositionTryFallbacks"), error->bad_position_try_fallbacks.style);
        break;
    case STYLE_VALUE_ERROR_BAD_ROTATE_AXIS:
        decoration_put_style(&b, TEXT("BadRotateAxis"), error->bad_rotate_axis.style);
        break;
    case STYLE_VALUE_ERROR_BAD_SYMBOL_PALETTE:
        decoration_put_style(&b, TEXT("BadSymbolPalette"), error->bad_symbol_palette.style);
        break;
    case STYLE_VALUE_ERROR_BAD_TEXT_STROKE:
        decoration_put_style_reason(&b, TEXT("BadTextStroke"), error->bad_text_stroke.style,
                                    error->bad_text_stroke.reason);
        break;
    case STYLE_VALUE_ERROR_BAD_BOX_SHADOW:
        decoration_put_style(&b, TEXT("BadBoxShadow"), error->bad_box_shadow.style);
        break;
    case STYLE_VALUE_ERROR_BAD_BACKDROP_FILTER:
        decoration_put_style_reason(&b, TEXT("BadBackdropFilter"), error->bad_backdrop_filter.style,
                                    error->bad_backdrop_filter.reason);
        break;
    case STYLE_VALUE_ERROR_BAD_PAINT:
        decoration_put_style(&b, TEXT("BadPaint"), error->bad_paint.style);
        break;
    case STYLE_VALUE_ERROR_BAD_DASH_ARRAY:
        decoration_put_style(&b, TEXT("BadDashArray"), error->bad_dash_array.style);
        break;
    case STYLE_VALUE_ERROR_BAD_TRANSFORM:
        decoration_put_style(&b, TEXT("BadTransform"), error->bad_transform.style);
        break;
    case STYLE_VALUE_ERROR_BAD_TRANSFORM_ORIGIN:
        decoration_put_style(&b, TEXT("BadTransformOrigin"), error->bad_transform_origin.style);
        break;
    case STYLE_VALUE_ERROR_BAD_PAINT_ORDER:
        decoration_put_style(&b, TEXT("BadPaintOrder"), error->bad_paint_order.style);
        break;
    case STYLE_VALUE_ERROR_BAD_MARKER:
        decoration_put_style(&b, TEXT("BadMarker"), error->bad_marker.style);
        break;
    case STYLE_VALUE_ERROR_BAD_FILTER:
        decoration_put_style(&b, TEXT("BadFilter"), error->bad_filter.style);
        break;
    case STYLE_VALUE_ERROR_BAD_ANIMATION:
        decoration_put_style(&b, TEXT("BadAnimation"), error->bad_animation.style);
        break;
    }
    return built(&b);
}

// decoration_styles.rs:11-36
// Decode the compiler's ordered pairs of style ID and literal with the node style codecs.
bool style_table_decode(struct slice text, struct style_table *out, struct slice *error) {
    struct json root = {};
    if (!json_parse(text, &root, error))
        return false;
    const struct slice_json_map *object = json_is_object(&root);
    if (!object) {
        *error = decoration_invalid_type(&root, TEXT("a map"));
        return false;
    }
    // serde_json reads the whole table before any row is decoded.
    EACH (entry, *object)
        if (!decoration_check_rows(&entry->value, error))
            return false;
    struct slice_style_props_map styles = {};
    EACH (entry, *object) {
        struct style_props patch = {};
        EACH (row, entry->value.array) {
            // The check above made the bit a `u32`.
            uint32_t bit = (uint32_t)row->array.at[0].whole;
            struct generated_style_id_option id = generated_style_id_from_bit(bit);
            if (!id.some) {
                *error = TEXT("decoration styles: unknown row");
                return false;
            }
            const struct json *literal = &row->array.at[1];
            struct style_value value = {};
            switch (literal->kind) {
            case JSON_STRING:
                value = (struct style_value){.kind = STYLE_VALUE_TEXT, .text = literal->string};
                break;
            case JSON_UNSIGNED:
                value = (struct style_value){.kind = STYLE_VALUE_NUMBER, .number = (double)literal->whole};
                break;
            case JSON_SIGNED:
                value = (struct style_value){.kind = STYLE_VALUE_NUMBER, .number = (double)literal->negative};
                break;
            case JSON_DOUBLE:
                value = (struct style_value){.kind = STYLE_VALUE_NUMBER, .number = literal->number};
                break;
            default:
                *error = TEXT("decoration styles: expected literal");
                return false;
            }
            if (style_value_unsets(&value, id.value))
                continue;
            struct style_value_error failure = {};
            if (!style_props_set_dynamic(&patch, id.value, &value, &failure)) {
                *error = format("decoration styles: {}", decoration_error_debug(&failure));
                return false;
            }
        }
        slice_style_props_map_put(&styles, entry->key, patch);
    }
    out->value = styles;
    return true;
}

// decoration_styles.rs:39-41
// A declaration's rows. Only properties in the mask were written.
const struct style_props *style_table_get(const struct style_table *self, struct slice name) {
    return slice_style_props_map_get(self->value, name);
}
#endif
