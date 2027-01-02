// The input-side tables replayed by the UI verifier.
static struct json verify_scene_input_timing(struct transition_timing timing) {
    return OBJECT({TEXT("curve"), json_u64(timing.curve)},
                  {TEXT("duration"), json_f64(timing.duration)},
                  {TEXT("delay"), json_f64(timing.delay)},
                  {TEXT("stiffness"), json_f64(timing.stiffness)},
                  {TEXT("damping"), json_f64(timing.damping)},
                  {TEXT("mass"), json_f64(timing.mass)},
                  {TEXT("x1"), json_f64(timing.x1)},
                  {TEXT("y1"), json_f64(timing.y1)},
                  {TEXT("x2"), json_f64(timing.x2)},
                  {TEXT("y2"), json_f64(timing.y2)});
}

static void verify_scene_input_json(struct json *out, const struct scene_revision *revision) {
#if EXACT_NATIVE
    struct json_list fields = {};
    EACH (row, revision->fields) {
        struct json item =
            OBJECT({TEXT("node"), json_u64(row->node)},
                   {TEXT("capitalization"), json_u64(row->capitalization)},
                   {TEXT("keyboard"), json_u64(row->keyboard)},
                   {TEXT("returnkey"), json_u64(row->returnkey)},
                   {TEXT("content"), json_u64(row->content)},
                   {TEXT("correction_off"), json_u64(row->correction_off)},
                   {TEXT("spelling_off"), json_u64(row->spelling_off)},
                   {TEXT("multiple"), json_u64(row->multiple)},
                   {TEXT("markdown"), json_u64(row->markdown)},
                   {TEXT("editor_events"), json_u64(row->editor_events)},
                   {TEXT("content_sizing"), json_u64(row->content_sizing)},
                   {TEXT("substitutions_off"), json_u64(row->substitutions_off)},
                   {TEXT("search"), json_u64(row->search)},
                   {TEXT("secure"), json_u64(row->secure)},
                   {TEXT("coloured"), json_u64(row->coloured)},
                   {TEXT("light"), json_u64(row->light)},
                   {TEXT("dark"), json_u64(row->dark)},
                   {TEXT("scroll_margin_top"), json_f64(row->scroll_margin_top)},
                   {TEXT("scroll_margin_bottom"), json_f64(row->scroll_margin_bottom)},
                   {TEXT("placeholder_offset"), json_u64(row->placeholder_offset)},
                   {TEXT("placeholder_count"), json_u64(row->placeholder_count)});
        if (row->max_length_plus_one)
            json_set(&item, TEXT("max_length_plus_one"),
                     json_u64(row->max_length_plus_one));
        PUSH(&fields, item);
    }
    json_set(out, TEXT("fields"), json_array(fields));

    struct json_list dialogs = {};
    EACH (row, revision->dialogs) {
        struct json item =
            OBJECT({TEXT("node"), json_u64(row->node)},
                   {TEXT("kind"), json_u64(row->kind)},
                   {TEXT("commanded"), json_u64(row->commanded)},
                   {TEXT("closedby"), json_u64(row->closedby)},
                   {TEXT("has_detents"), json_u64(row->has_detents)},
                   {TEXT("grabber"), json_u64(row->grabber)},
                   {TEXT("title_or_detents_offset"),
                    json_u64(row->title_or_detents_offset)},
                   {TEXT("title_or_detents_count"),
                    json_u64(row->title_or_detents_count)});
#if EXACT_POPOVER_SIDE
        json_set(&item, TEXT("side"), json_u64(row->side));
#endif
        PUSH(&dialogs, item);
    }
    json_set(out, TEXT("dialogs"), json_array(dialogs));

    struct json_list gestures = {};
    EACH (row, revision->gestures)
        PUSH(&gestures,
             OBJECT({TEXT("node"), json_u64(row->node)},
                    {TEXT("style_mask"), json_u64(row->style_mask)},
                    {TEXT("tx"), json_f64(row->tx)},
                    {TEXT("ty"), json_f64(row->ty)},
                    {TEXT("scale"), json_f64(row->scale)},
                    {TEXT("rotate"), json_f64(row->rotate)},
                    {TEXT("opacity"), json_f64(row->opacity)},
                    {TEXT("height"), json_f64(row->height)},
                    {TEXT("target_depth"), json_u64(row->target_depth)},
                    {TEXT("spec_offset"), json_u64(row->spec_offset)},
                    {TEXT("spec_count"), json_u64(row->spec_count)}));
    json_set(out, TEXT("gestures"), json_array(gestures));

    struct json_list transforms = {};
    EACH (row, revision->transforms)
        PUSH(&transforms,
             OBJECT({TEXT("node"), json_u64(row->node)},
                    {TEXT("tx"), json_f64(row->tx)},
                    {TEXT("ty"), json_f64(row->ty)},
                    {TEXT("tx_pct"), json_f64(row->tx_pct)},
                    {TEXT("ty_pct"), json_f64(row->ty_pct)},
                    {TEXT("tz"), json_f64(row->tz)},
                    {TEXT("scale"), json_f64(row->scale)},
                    {TEXT("scale_y"), json_f64(row->scale_y)},
                    {TEXT("angle"), json_f64(row->angle)},
                    {TEXT("axis_x"), json_f64(row->axis_x)},
                    {TEXT("axis_y"), json_f64(row->axis_y)},
                    {TEXT("axis_z"), json_f64(row->axis_z)},
                    {TEXT("continuous"), json_u64(row->continuous)},
                    {TEXT("touch_action"), json_u64(row->touch_action)},
                    {TEXT("transitions"), json_u64(row->transitions)},
                    {TEXT("scale_timing"), verify_scene_input_timing(row->scale_timing)},
                    {TEXT("opacity_timing"), verify_scene_input_timing(row->opacity_timing)},
                    {TEXT("translate_timing"), verify_scene_input_timing(row->translate_timing)},
                    {TEXT("height_timing"), verify_scene_input_timing(row->height_timing)},
                    {TEXT("layout_timing"), verify_scene_input_timing(row->layout_timing)},
                    {TEXT("rotate_timing"), verify_scene_input_timing(row->rotate_timing)},
                    {TEXT("background_timing"),
                     verify_scene_input_timing(row->background_timing)}));
    json_set(out, TEXT("transforms"), json_array(transforms));
#endif

#if EXACT_NATIVE || EXACT_SHORTCUTS
    struct json_list shortcuts = {};
    EACH (row, revision->shortcuts)
        PUSH(&shortcuts,
             OBJECT({TEXT("node"), json_u64(row->node)},
                    {TEXT("chords_offset"), json_u64(row->chords_offset)},
                    {TEXT("chords_count"), json_u64(row->chords_count)}));
    json_set(out, TEXT("shortcuts"), json_array(shortcuts));
#endif

    struct json_list scroll_extents = {};
    EACH (row, revision->scroll_extents) {
        struct json item =
            OBJECT({TEXT("node"), json_u64(row->node)},
                   {TEXT("width"), json_f64(row->width)},
                   {TEXT("height"), json_f64(row->height)},
                   {TEXT("keyboard_dismissal"), json_u64(row->keyboard_dismissal)},
                   {TEXT("report_axis"), json_u64(row->report_axis)});
#if EXACT_NATIVE
        json_set(&item, TEXT("drag_start"), json_u64(row->drag_start));
        json_set(&item, TEXT("overscroll_y"), json_u64(row->overscroll_y));
#endif
        PUSH(&scroll_extents, item);
    }
    json_set(out, TEXT("scroll_extents"), json_array(scroll_extents));
}
