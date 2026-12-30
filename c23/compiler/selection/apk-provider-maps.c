// modules/packages/maps/src/schema.rs
#include "apk-provider-schema.h"

static const char map_contract[] = {
#embed "../../../modules/schema/src/local/install/maps/module.contract"
};

static struct type_ref number(double min, double max) {
    return (struct type_ref){.kind = TYPE_REF_FLOAT, .float_ = {{true, min}, {true, max}}};
}

static struct type_ref list(struct type_ref item) {
    return (struct type_ref){.kind = TYPE_REF_LIST, .list = {.item = BOX(item)}};
}

static struct bundle_contribution map_sources(enum level level, enum modules_target target) {
    struct slice_list paths;
    if (target == MODULES_TARGET_ANDROID) {
        paths = TEXTS(TEXT("android/MapProvider.kt"), TEXT("android/MapLayers.kt"), TEXT("android/MapPoints.kt"));
        paths.count = apk_map_source_count(level);
    } else {
        paths = TEXTS(TEXT("swift/MapProvider.swift"), TEXT("swift/MapLayers.swift"));
        paths.count = 1 + (level != LEVEL_CAMERA);
    }
    return apk_sources(target, paths);
}

static void map_markers(struct module_schema *schema, struct modules_shape_decl *marker) {
    struct type_ref any = {.kind = TYPE_REF_FLOAT};
    PUSH(&marker->fields, APK_FIELD("title", MAPS_TEXT, true,
        "The name for assistive technology. The default is the label."));
    PUSH(&marker->fields, APK_FIELD("image", MAPS_TEXT, true,
        "A PNG, JPEG or WebP file under assets/, or on iOS and macOS `symbol:sf/<name>`, in place of the pin and its label."));
    PUSH(&marker->fields, APK_FIELD("anchor", apk_named(TEXT("MapAnchor")), true,
        "The part of the image at the coordinate. The default is `center`."));
    PUSH(&marker->fields, APK_FIELD("offsetX", any, true, "Logical pixels to the right of the coordinate."));
    PUSH(&marker->fields, APK_FIELD("offsetY", any, true, "Logical pixels below the coordinate."));
    PUSH(&marker->fields, APK_FIELD("collisionPriority", number(0, 999), true,
        "The map hides the marker while one with a higher priority, or with none, covers it."));
    PUSH(&schema->enums, ((struct modules_enum_decl){
        TEXT("MapAnchor"), TEXTS(TEXT("center"), TEXT("bottom")), TEXT("A point of a marker image."),
    }));
}

static void map_points(struct module_schema *schema, struct view_decl *view) {
    struct modules_shape_decl filter = {
        .name = TEXT("MapFilter"),
        .doc = TEXT("Shows the points whose text property has one of the values."),
    };
    PUSH(&filter.fields, APK_FIELD("property", MAPS_TEXT, false, ""));
    PUSH(&filter.fields, APK_FIELD("values", list(MAPS_TEXT), false, ""));
    PUSH(&schema->shapes, filter);
    struct modules_shape_decl points = {
        .name = TEXT("MapPoints"),
        .doc = TEXT("The points of a GeoJSON file, on Android and the web."),
    };
    PUSH(&points.fields, APK_FIELD("src", MAPS_TEXT, false, ""));
    PUSH(&points.fields, APK_FIELD("cluster", ((struct type_ref){.kind = TYPE_REF_BOOL}), true,
        "Draws near points as one circle with their number."));
    PUSH(&points.fields, APK_FIELD("color", MAPS_TEXT, true,
        "`AccentColor`, the default, a hex color or a `light-dark()` of two."));
    PUSH(&points.fields, APK_FIELD("filter", apk_named(TEXT("MapFilter")), true,
        "The points to show. The default is all of them."));
    PUSH(&schema->shapes, points);
    PUSH(&view->props, APK_FIELD("points", apk_optional(list(apk_named(TEXT("MapPoints")))), true,
        "Files of points, on Android and the web."));
    PUSH(&view->events, ((struct view_event_decl){
        TEXT("pointpress"), MAPS_TEXT, TEXT("Sends the ID of a pressed point."),
    }));
}

bool apk_map_schema(enum level level, struct module_schema *out, struct slice *error) {
    struct module_schema schema = {
        .package_id = MAPS_PACKAGE_ID,
        .kind = MODULES_MODULE_KIND_FIRST_PARTY,
        .version = TEXT("0.1.0"),
        .doc = TEXT("Interactive map with a camera and visible bounds."),
    };
    struct type_ref latitude = number(-90, 90), longitude = number(-180, 180);
    struct type_ref positive = {.kind = TYPE_REF_FLOAT, .float_.min = {true, 0}};
    struct field_decl center = APK_FIELD("center", apk_named(TEXT("MapCenter")), false, "");
    struct field_decl zoom = APK_FIELD("zoom", number(0, 22), false, "");
    struct modules_shape_decl point = {.name = TEXT("MapCenter"), .doc = TEXT("Geographic coordinates in degrees.")};
    PUSH(&point.fields, APK_FIELD("latitude", latitude, false, ""));
    PUSH(&point.fields, APK_FIELD("longitude", longitude, false, ""));
    PUSH(&schema.shapes, point);
    struct modules_shape_decl bounds = {
        .name = TEXT("MapBounds"),
        .doc = TEXT("The east longitude is smaller than the west longitude across the antimeridian."),
    };
    PUSH(&bounds.fields, APK_FIELD("north", latitude, false, ""));
    PUSH(&bounds.fields, APK_FIELD("south", latitude, false, ""));
    PUSH(&bounds.fields, APK_FIELD("east", longitude, false, ""));
    PUSH(&bounds.fields, APK_FIELD("west", longitude, false, ""));
    PUSH(&schema.shapes, bounds);
    struct modules_shape_decl region = {.name = TEXT("MapRegion"), .doc = TEXT("Settled camera and visible bounds.")};
    PUSH(&region.fields, center);
    PUSH(&region.fields, zoom);
    PUSH(&region.fields, APK_FIELD("bounds", apk_named(TEXT("MapBounds")), false, ""));
    PUSH(&schema.shapes, region);
    PUSH(&schema.enums, ((struct modules_enum_decl){
        TEXT("MapType"), TEXTS(TEXT("standard"), TEXT("muted"), TEXT("satellite"), TEXT("hybrid")),
        TEXT("How the map looks."),
    }));

    // The target schema digest includes the slice's adapter paths for every platform.
    struct slice_decl core = {.name = TEXT("core"), .doc = TEXT("Map view.")};
    PUSH(&core.contributions, map_sources(level, MODULES_TARGET_IOS));
    PUSH(&core.contributions, map_sources(level, MODULES_TARGET_MACOS));
    PUSH(&core.contributions, map_sources(level, MODULES_TARGET_ANDROID));
    PUSH(&schema.slices, core);
    struct provider_decl provider = apk_provider(TEXT("maplibre"), TEXT("org.maplibre.android.maps.MapView"),
                                                 RECEIPT_CLASS_UNATTENDED);
    provider.required_config_keys = TEXTS(TEXT("styleUrl"));
    PUSH(&schema.providers, provider);

    struct view_decl view = {.name = TEXT("Map"), .slice = core.name, .doc = TEXT("A pan and zoom map.")};
    PUSH(&view.props, center);
    PUSH(&view.props, zoom);
    PUSH(&view.props, APK_FIELD("cameraPaddingBottom", apk_optional(positive), true,
        "Space above the map’s bottom safe edge in CSS pixels."));
    PUSH(&view.props, APK_FIELD("mapType", apk_named(TEXT("MapType")), true,
        "The look on iOS and macOS. The default is `standard`."));
    PUSH(&view.events, ((struct view_event_decl){
        TEXT("onregionchange"), apk_named(TEXT("MapRegion")), TEXT("Reports the viewport after a move settles."),
    }));

    struct slice source = slice_replace(APK_SOURCE(map_contract), TEXT("MapCoordinate"), TEXT("MapCenter"));
    struct local_interface_use_decl_list_pair parsed;
    TRY(parse_read(source, TEXT("local/maps"), &parsed, error));
    const struct view_decl *overlay = &parsed.first.schema.views.at[0];
    EACH (event, overlay->events)
        if (level != LEVEL_CAMERA || slice_is(event->name, "unavailable"))
            PUSH(&view.events, *event);
    if (level != LEVEL_CAMERA) {
        EACH (prop, overlay->props)
            if (prop->optional && !slice_is(prop->name, "cameraPaddingBottom"))
                PUSH(&view.props, *prop);
        EACH (shape, parsed.first.schema.shapes) {
            if (slice_is(shape->name, "MapCenter"))
                continue;
            if (slice_is(shape->name, "MapMarker"))
                map_markers(&schema, shape);
            PUSH(&schema.shapes, *shape);
        }
    }
    if (level == LEVEL_POINTS || level == LEVEL_POINTS_AND_USER)
        map_points(&schema, &view);
    if (level_has_user(level)) {
        struct modules_shape_decl user = {.name = TEXT("MapUser"), .doc = TEXT("A position supplied by the app.")};
        PUSH(&user.fields, center);
        PUSH(&user.fields, APK_FIELD("accuracy", positive, true, "The radius of the circle in meters."));
        PUSH(&user.fields, APK_FIELD("heading", number(0, 360), true, "Degrees clockwise from true north."));
        PUSH(&schema.shapes, user);
        PUSH(&view.props, APK_FIELD("users", apk_optional(list(apk_named(TEXT("MapUser")))), true,
            "Positions to draw on the web."));
    }
    PUSH(&schema.views, view);
    *out = schema;
    return true;
}
