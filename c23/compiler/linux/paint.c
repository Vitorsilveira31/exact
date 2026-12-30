// host/linux/src/frame.rs and paint.rs. Layout coordinates are relative to the parent.
// Snap the two edges independently so adjacent boxes share the same pixel boundary.
#include "font.h"

struct bounds {
    int32_t left, top, right, bottom;
};

static int32_t pixel(float n) {
    double rounded = (double)n + copysign(0.5, n);
    return rounded > INT32_MAX ? INT32_MAX : rounded < INT32_MIN ? INT32_MIN : (int32_t)rounded;
}

static struct bounds snap(float x, float y, float w, float h) {
    return (struct bounds){pixel(x), pixel(y), pixel(x + w), pixel(y + h)};
}

static struct bounds intersect(struct bounds a, struct bounds b) {
    return (struct bounds){
        .left = a.left > b.left ? a.left : b.left,
        .top = a.top > b.top ? a.top : b.top,
        .right = a.right < b.right ? a.right : b.right,
        .bottom = a.bottom < b.bottom ? a.bottom : b.bottom,
    };
}

struct brush {
    uint32_t *pixels;
    uint32_t stride;
    struct bounds clip;
    uint32_t rgba;
    uint32_t coverage;
};

static void fill(struct brush brush, struct bounds area) {
    uint32_t alpha = (brush.rgba & 255) * brush.coverage / 255;
    if (!alpha)
        return;
    area = intersect(brush.clip, area);
    if (area.right <= area.left)
        return;
    for (int32_t y = area.top; y < area.bottom; ++y) {
        uint32_t *row = brush.pixels + (size_t)y * brush.stride;
        for (int32_t x = area.left; x < area.right; ++x) {
            uint32_t rgb = brush.rgba >> 8;
            if (alpha != 255) {
                uint32_t mixed = 0;
                for (int shift = 0; shift <= 16; shift += 8) {
                    uint32_t over = (rgb >> shift) & 255;
                    uint32_t under = (row[x] >> shift) & 255;
                    mixed |= ((over * alpha + under * (255 - alpha) + 127) / 255) << shift;
                }
                rgb = mixed;
            }
            row[x] = 0xff000000 | rgb;
        }
    }
}

static void mark(void *context, int64_t x, int64_t y, uint32_t scale) {
    const struct brush *brush = context;
    if (x >= brush->clip.right || y >= brush->clip.bottom
        || x + scale <= brush->clip.left || y + scale <= brush->clip.top)
        return;
    fill(*brush, (struct bounds){x, y, x + scale, y + scale});
}

static uint32_t neutral(enum colour_role role, uint32_t literal) {
    const struct color_role *entry = role ? metrics_role_of((uint8_t)(role - 1)) : nullptr;
    return entry ? entry->neutral_light : literal;
}

static int32_t extent(int32_t start, int32_t end) {
    int64_t width = (int64_t)end - start;
    return width < 0 ? 0 : width > INT32_MAX ? INT32_MAX : (int32_t)width;
}

// A solid border owns whole rows at the top and bottom. Its side strips share the middle.
static void box(struct brush brush, struct bounds area, const struct scene_paint *paint,
                const struct colour_roles *roles) {
    brush.rgba = neutral(roles->background, paint->background_light);
    fill(brush, area);
    if (!(paint->top || paint->bottom || paint->left || paint->right))
        return;
    int32_t w = extent(area.left, area.right);
    int32_t h = extent(area.top, area.bottom);
    int32_t top = pixel(paint->top), bottom = pixel(paint->bottom);
    int32_t left = pixel(paint->left), right = pixel(paint->right);
    int32_t y0 = top >= h ? area.bottom : area.top + top;
    int32_t x0 = left >= w ? area.right : area.left + left;
    int32_t y1 = bottom >= extent(y0, area.bottom) ? y0 : area.bottom - bottom;
    int32_t x1 = right >= extent(x0, area.right) ? x0 : area.right - right;
    brush.rgba = neutral(roles->top, paint->top_light);
    fill(brush, (struct bounds){area.left, area.top, area.right, y0});
    brush.rgba = neutral(roles->bottom, paint->bottom_light);
    fill(brush, (struct bounds){area.left, y1, area.right, area.bottom});
    brush.rgba = neutral(roles->left, paint->left_light);
    fill(brush, (struct bounds){area.left, y0, x0, y1});
    brush.rgba = neutral(roles->right, paint->right_light);
    fill(brush, (struct bounds){x1, y0, area.right, y1});
}

static bool label(const struct scene_sides *sides, struct scene_node node, float x, float y,
                  struct brush brush, struct slice *error) {
    uint32_t id = node.node;
    const struct scene_text_slice_pair *text = u64_scene_text_slice_pair_map_get(sides->texts, id);
    if (!text)
        return true;
    const struct scene_font_slice_pair *font = u64_scene_font_slice_pair_map_get(sides->fonts, id);
    const struct heading_slice_pair *heading = u64_heading_slice_pair_map_get(sides->headings, id);
    const struct scene_text_style_slice_pair *style = u64_scene_text_style_slice_pair_map_get(sides->typography, id);
    struct field_insets inset = {};
#if EXACT_NATIVE
    const struct field_insets_slice_pair *edges = u64_field_insets_slice_pair_map_get(sides->field_insets, id);
    if (edges)
        inset = edges->first;
#endif
    float width = node.width - inset.left - inset.right;
    struct bounds rect = snap(x + inset.left, y + inset.top, width, node.height - inset.top - inset.bottom);
    // Width is the line offer layout used. Snapped edges alone can differ by a pixel.
    int32_t offer = text_line_offer(pixel((node.width - inset.right - inset.left) * 64));
    struct linux_label line = {
        .rect = {rect.left, rect.top, extent(rect.left, rect.right), extent(rect.top, rect.bottom)},
        .width = offer > 0 ? (uint32_t)roundf((float)offer / 64) : 0,
        .size = font ? font->first.size : heading ? heading->first.size : LINUX_FONT_SIZE,
        .alignment = style ? style->first.alignment : 0,
#if EXACT_TYPOGRAPHY
        .space = style ? style->first.whitespace : WHITE_SPACE_NORMAL,
#endif
        .text = text->second,
    };
    if (linux_label_lines(line, mark, &brush))
        return true;
    *error = TEXT("Use printable ASCII for bitmap text");
    return false;
}

struct layer {
    int64_t rank;
    uint32_t id;
    float x, y;
    struct brush ink;
};
LIST(layer_list, struct layer);

// Children are pushed in reverse reading order. Stable sorting leaves equal ranks in that order.
static int highest_first(const void *a, const void *b) {
    const struct layer *left = a, *right = b;
    return (left->rank < right->rank) - (left->rank > right->rank);
}

static bool draw(const struct snapshot_snapshot *scene, struct layer_list *stack, struct slice *error) {
    while (stack->count) {
        struct layer layer = *POP(stack);
        uint32_t id = layer.id;
        const struct scene_sides *sides = &scene->sides;
        const struct scene_authored_slice_pair *authored =
            u64_scene_authored_slice_pair_map_get(sides->roles, id);
        if (authored && (authored->first.state & DISPLAYNONE))
            continue;
        const struct scene_item *item = snapshot_snapshot_item(scene, id);
        if (!item) {
            *error = TEXT("The frame refers to a missing scene node");
            return false;
        }
        struct scene_node node = item->node;
        layer.x += node.x;
        layer.y += node.y;
        struct bounds area = snap(layer.x, layer.y, node.width, node.height);
        struct colour_roles roles = {};
#if EXACT_SCENE_COLOURS
        const struct colour_roles_slice_pair *colours =
            u64_colour_roles_slice_pair_map_get(colour_roles_of(sides), id);
        if (colours)
            roles = colours->first;
#endif
#if EXACT_NATIVE
        const struct scene_effect_slice_pair *effect = u64_scene_effect_slice_pair_map_get(sides->effects, id);
        if (effect) {
            float opacity = fminf(1.f, fmaxf(0.f, effect->first.opacity));
            layer.ink.coverage = (uint32_t)roundf((float)layer.ink.coverage * opacity);
        }
#endif
        const struct scene_paint_slice_pair *paint = u64_scene_paint_slice_pair_map_get(sides->paints, id);
        if (paint)
            box(layer.ink, area, &paint->first, &roles);
        const struct clip_rect_slice_pair *clip = u64_clip_rect_slice_pair_map_get(sides->clips, id);
        if (clip) {
            struct clip_rect port = clip->first;
            struct bounds visible = snap(layer.x + port.x, layer.y + port.y, port.width, port.height);
            layer.ink.clip = intersect(layer.ink.clip, visible);
        }
        const struct text_colour_slice_pair *colour = u64_text_colour_slice_pair_map_get(sides->colours, id);
        layer.ink.rgba = neutral(roles.text, colour ? colour->first.light : layer.ink.rgba);
        if (node.kind == SCENE_KIND_TEXT) {
            if (item->children.count) {
                *error = TEXT("Use a flat text label in the bitmap frame");
                return false;
            }
            TRY(label(sides, node, layer.x, layer.y, layer.ink, error));
        } else if (node.kind != SCENE_KIND_BOX) {
            *error = TEXT("Use boxes and text in the bitmap frame");
            return false;
        }
        uint32_t start = stack->count;
        bool ordered = true;
        for (uint32_t i = item->children.count; i; --i) {
            layer.id = item->children.at[i - 1];
            if (item->children.count > 1 && sides->stacking.count) {
                const struct scene_paint_order_slice_pair *row =
                    u64_scene_paint_order_slice_pair_map_get(sides->stacking, layer.id);
                int64_t rank = row ? row->first.rank : 0;
                if (stack->count > start && rank > layer.rank)
                    ordered = false;
                layer.rank = rank;
            }
            PUSH(stack, layer);
        }
        if (!ordered)
            sort(stack->at + start, item->children.count, sizeof *stack->at, highest_first);
    }
    return true;
}

bool linux_paint(const struct snapshot_snapshot *scene, uint32_t width, uint32_t height,
                 uint32_t *pixels, struct slice *error) {
    struct bounds canvas = {0, 0, width, height};
    uint32_t ground = neutral(COLOUR_ROLE_CANVAS, UINT32_MAX);
    fill((struct brush){pixels, width, canvas, ground, 255}, canvas);
    struct brush ink = {pixels, width, canvas, neutral(COLOUR_ROLE_CANVAS_TEXT, 255), 255};
    struct layer_list stack = {};
    for (uint32_t i = scene->roots.count; i; --i)
        PUSH(&stack, (struct layer){.id = scene->roots.at[i - 1], .ink = ink});
    bool painted = draw(scene, &stack, error);
    release(stack.at);
    return painted;
}
