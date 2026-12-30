// android/tool/src/native_views/maps.rs
#include "apk-stage-maps.h"
#include "apk-providers.h"
#include "apk-stage-activity.h"
#include "../core-plan/core-plan.h"

static struct slice_list property_strings(const struct plan *plan, const struct nodes_row *node,
                                          enum generated_prop_id prop) {
    struct slice_list strings = {};
    EACH (binding, sites_node_bindings(plan, node)) {
        if (!bindings_row_is_prop(*binding, prop))
            continue;
        EACH (step, bytecode_instructions(plan_code(plan, binding->expr)))
            if (step->ok && step->value.op == OPCODE_STR)
                PUSH(&strings, plan_str(plan, (struct str_id){(uint32_t)step->value.args.at[0]}));
    }
    return strings;
}

static bool check_points(const struct apk_stage_context *s, struct slice *error) {
    const struct plan *plan = s->plan;
    struct slice tag = {};
    EACH (view, plan->views) {
        if (slice_equal(plan_str(plan, view->package), MAPS_PROVIDER)) {
            tag = plan_str(plan, view->tag);
            break;
        }
    }
    EACH (node, plan->nodes) {
        struct slice_list modules = property_strings(plan, node, GENERATED_PROP_ID_NATIVE_VIEW_MODULE_NAME);
        if (!slice_list_has(modules, tag))
            continue;
        EACH (file, property_strings(plan, node, GENERATED_PROP_ID_NATIVE_VIEW_PROPS)) {
            struct slice_option extension = path_extension(*file);
            if (slice_starts(*file, TEXT("assets/")) && extension.some
                && slice_in(extension.value, "geojson", "json"))
                TRY(apk_map_packed(&s->config, *file, error));
        }
    }
    return true;
}

bool apk_stage_maps(struct apk_stage_context *s, struct slice *error) {
    enum level level = level_of(s->plan);
    bool has_points = level == LEVEL_POINTS || level == LEVEL_POINTS_AND_USER;
    if (has_points)
        TRY(check_points(s, error));
    struct slice style, quoted;
    TRY(apk_map_style(s->app, &style, error));
    TRY(apk_stage_literal(style, &quoted, error));
    struct slice alias =
        level == LEVEL_CAMERA ? TEXT("internal typealias MapSurface = MapCamera\n") : TEXT("");
    struct slice source =
        format("package exact.modules.exact_maps\n\ninternal const val STYLE = {}\n{}", quoted, alias);
    TRY(apk_stage_write(s->dir, TEXT("MapStyle.kt"), source, error));
    s->sources++;

    struct slice_list files = apk_maps_sources(level);
    static const struct slice names[] = {TEXT("MapProvider.kt"), TEXT("MapLayers.kt"), TEXT("MapPoints.kt")};
    for (uint32_t i = 0; i < files.count; i++) {
        struct slice text = files.at[i];
        if (has_points && i == 1) {
            // A map with points extends the surface that draws markers.
            struct slice closed = TEXT("internal class MapSurface(");
            uint32_t pos = slice_find(text, closed, 0);
            if (pos != NONE)
                text = format("{}internal open class MapMarkers({}", slice_to(text, pos),
                              slice_from(text, pos + closed.length));
        }
        TRY(apk_stage_write(s->dir, names[i], text, error));
        s->sources++;
    }
    return true;
}
