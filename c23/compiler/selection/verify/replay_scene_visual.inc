// Serde field spellings follow scene/images/generator/build.rs; table fields follow
// scene/tables/scene.json and the generated Revision in target/debug/build/exact-scene/out.
static void verify_scene_visual_json(struct json *out, const struct scene_revision *revision) {
    struct json_list fonts = {};
    EACH (row, revision->fonts)
        PUSH(&fonts, OBJECT({TEXT("node"), json_u64(row->node)},
                            {TEXT("size"), json_f64(row->size)}));
    json_set(out, TEXT("fonts"), json_array(fonts));

    struct json_list sites = {};
    EACH (row, revision->sites) {
        struct json value = OBJECT({TEXT("node"), json_u64(row->node)},
                                   {TEXT("site"), json_u64(row->site)});
#if EXACT_NATIVE
        json_set(&value, TEXT("grouped_edges"), json_u64(row->grouped_edges));
#endif
#if EXACT_GEOMETRY_OBSERVERS && EXACT_NATIVE
        json_set(&value, TEXT("resize"), json_u64(row->resize));
        json_set(&value, TEXT("intersect"), json_u64(row->intersect));
        json_set(&value, TEXT("observer_root"), json_u64(row->observer_root));
        json_set(&value, TEXT("margin_percent"), json_u64(row->margin_percent));
        struct json_list margin = {};
        for (uint32_t i = 0; i < 4; i++)
            PUSH(&margin, json_f64(row->margin.at[i]));
        json_set(&value, TEXT("margin"), json_array(margin));
        json_set(&value, TEXT("content_x"), json_f64(row->content_x));
        json_set(&value, TEXT("content_y"), json_f64(row->content_y));
        json_set(&value, TEXT("content_width"), json_f64(row->content_width));
        json_set(&value, TEXT("content_height"), json_f64(row->content_height));
#endif
        PUSH(&sites, value);
    }
    json_set(out, TEXT("sites"), json_array(sites));

    struct json_list paints = {};
    EACH (row, revision->paints)
        PUSH(&paints, OBJECT({TEXT("node"), json_u64(row->node)},
                            {TEXT("background_light"), json_u64(row->background_light)},
                            {TEXT("background_dark"), json_u64(row->background_dark)},
                            {TEXT("top"), json_f64(row->top)},
                            {TEXT("top_light"), json_u64(row->top_light)},
                            {TEXT("top_dark"), json_u64(row->top_dark)},
                            {TEXT("right"), json_f64(row->right)},
                            {TEXT("right_light"), json_u64(row->right_light)},
                            {TEXT("right_dark"), json_u64(row->right_dark)},
                            {TEXT("bottom"), json_f64(row->bottom)},
                            {TEXT("bottom_light"), json_u64(row->bottom_light)},
                            {TEXT("bottom_dark"), json_u64(row->bottom_dark)},
                            {TEXT("left"), json_f64(row->left)},
                            {TEXT("left_light"), json_u64(row->left_light)},
                            {TEXT("left_dark"), json_u64(row->left_dark)},
                            {TEXT("top_left_x"), json_f64(row->top_left_x)},
                            {TEXT("top_left_y"), json_f64(row->top_left_y)},
                            {TEXT("top_right_x"), json_f64(row->top_right_x)},
                            {TEXT("top_right_y"), json_f64(row->top_right_y)},
                            {TEXT("bottom_right_x"), json_f64(row->bottom_right_x)},
                            {TEXT("bottom_right_y"), json_f64(row->bottom_right_y)},
                            {TEXT("bottom_left_x"), json_f64(row->bottom_left_x)},
                            {TEXT("bottom_left_y"), json_f64(row->bottom_left_y)}));
    json_set(out, TEXT("paints"), json_array(paints));

    struct json_list stacking = {};
    EACH (row, revision->stacking)
        PUSH(&stacking, OBJECT({TEXT("node"), json_u64(row->node)},
                               {TEXT("rank"), json_i64(row->rank)},
                               {TEXT("isolated"), json_u64(row->isolated)},
                               {TEXT("policy"), json_u64(row->policy)}));
    json_set(out, TEXT("stacking"), json_array(stacking));

    struct json_list clips = {};
    EACH (row, revision->clips)
        PUSH(&clips, OBJECT({TEXT("node"), json_u64(row->node)},
                            {TEXT("x"), json_f64(row->x)},
                            {TEXT("y"), json_f64(row->y)},
                            {TEXT("width"), json_f64(row->width)},
                            {TEXT("height"), json_f64(row->height)}));
    json_set(out, TEXT("clips"), json_array(clips));

    struct json_list typography = {};
    EACH (row, revision->typography) {
        struct json value = OBJECT({TEXT("node"), json_u64(row->node)},
                                   {TEXT("weight"), json_u64(row->weight)},
                                   {TEXT("alignment"), json_u64(row->alignment)},
                                   {TEXT("own_weight"), json_u64(row->own_weight)});
#if EXACT_TYPOGRAPHY
        json_set(&value, TEXT("line_height_set"), json_u64(row->line_height_set));
        json_set(&value, TEXT("line_height"), json_f64(row->line_height));
        json_set(&value, TEXT("baseline"), json_f64(row->baseline));
        json_set(&value, TEXT("clamp"), json_u64(row->clamp));
        json_set(&value, TEXT("overflow"), json_u64(row->overflow));
        json_set(&value, TEXT("whitespace"), json_u64(row->whitespace));
        json_set(&value, TEXT("spacing"), json_f64(row->spacing));
        json_set(&value, TEXT("slant"), json_u64(row->slant));
        json_set(&value, TEXT("numeric"), json_u64(row->numeric));
        json_set(&value, TEXT("decoration"), json_u64(row->decoration));
        json_set(&value, TEXT("direction"), json_u64(row->direction));
        json_set(&value, TEXT("family"), json_u64(row->family));
        json_set(&value, TEXT("hyphens"), json_u64(row->hyphens));
        json_set(&value, TEXT("trim"), json_u64(row->trim));
        json_set(&value, TEXT("edge"), json_u64(row->edge));
#endif
        PUSH(&typography, value);
    }
    json_set(out, TEXT("typography"), json_array(typography));

#if EXACT_CANVAS_IMAGES
    struct json_list images = {};
    EACH (row, revision->images)
        PUSH(&images, OBJECT({TEXT("node"), json_u64(row->node)},
                             {TEXT("kind"), json_u64(row->kind)},
                             {TEXT("source_offset"), json_u64(row->source_offset)},
                             {TEXT("source_count"), json_u64(row->source_count)}));
    json_set(out, TEXT("images"), json_array(images));

    struct json_list imagery = {};
    EACH (row, revision->imagery)
        PUSH(&imagery, OBJECT({TEXT("node"), json_u64(row->node)},
                              {TEXT("fit"), json_u64(row->fit)},
                              {TEXT("extend"), json_u64(row->extend)},
                              {TEXT("tint"), json_u64(row->tint)},
                              {TEXT("light"), json_u64(row->light)},
                              {TEXT("dark"), json_u64(row->dark)},
                              {TEXT("symbol_ink"), json_u64(row->symbol_ink)},
                              {TEXT("symbol_rendering"), json_u64(row->symbol_rendering)},
                              {TEXT("palette_count"), json_u64(row->palette_count)},
                              {TEXT("palette_1_light"), json_u64(row->palette_1_light)},
                              {TEXT("palette_1_dark"), json_u64(row->palette_1_dark)},
                              {TEXT("palette_1_role"), json_u64(row->palette_1_role)},
                              {TEXT("palette_2_light"), json_u64(row->palette_2_light)},
                              {TEXT("palette_2_dark"), json_u64(row->palette_2_dark)},
                              {TEXT("palette_2_role"), json_u64(row->palette_2_role)},
                              {TEXT("palette_3_light"), json_u64(row->palette_3_light)},
                              {TEXT("palette_3_dark"), json_u64(row->palette_3_dark)},
                              {TEXT("palette_3_role"), json_u64(row->palette_3_role)}));
    json_set(out, TEXT("imagery"), json_array(imagery));
#endif

    struct json_list border_patterns = {};
    EACH (row, revision->border_patterns)
        PUSH(&border_patterns, OBJECT({TEXT("node"), json_u64(row->node)},
                                      {TEXT("styles"), json_u64(row->styles)}));
    json_set(out, TEXT("border_patterns"), json_array(border_patterns));
}
