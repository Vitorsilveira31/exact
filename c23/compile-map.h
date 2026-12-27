// Read only the public tile settings. In particular, Android credentials
// and unrelated package configuration are never included in generated C.
#define EX_JSON_READER
#define equal eq
static int nav_hex(unsigned char c) {
    return isxdigit(c) ? (digit(c) ? c - '0' : tolower(c) - 'a' + 10) : -1;
}
#include "json.h"
#undef equal
#undef EX_JSON_READER
static bool map_import;
static Type camera_type, marker_type;
static void import_map(void) {
    map_import = true;
    Type colors =
        imported_shape((Shape){.name = "MapBadgeColors",
                               .fields = {"backgroundColor", "color", "borderColor"},
                               .types = {STRING | OPTIONAL, STRING | OPTIONAL, STRING | OPTIONAL},
                               .count = 3});
    Type badge = imported_shape((Shape){
        .name = "MapBadge",
        .fields = {"label", "backgroundColor", "color", "borderColor", "selected"},
        .types = {STRING, STRING | OPTIONAL, STRING | OPTIONAL, STRING | OPTIONAL, colors | OPTIONAL},
        .count = 5});
    Type anchor = imported_shape(
        (Shape){.name = "MapMarkerAnchor", .fields = {"x", "y"}, .types = {NUMBER, NUMBER}, .count = 2});
    Type image =
        imported_shape((Shape){.name = "MapMarkerImage",
                               .fields = {"src", "width", "height", "anchor", "selected"},
                               .types = {STRING, NUMBER, NUMBER, anchor | OPTIONAL, STRING | OPTIONAL},
                               .count = 5});
    marker_type = imported_shape(
        (Shape){.name = "MapMarker",
                .fields = {"id", "latitude", "longitude", "title", "badge", "image", "zIndex"},
                .types = {STRING, NUMBER, NUMBER, STRING | OPTIONAL, badge | OPTIONAL, image | OPTIONAL,
                          NUMBER | OPTIONAL},
                .count = 7});
    camera_type = imported_shape((Shape){.name = "MapCamera",
                                         .fields = {"latitude", "longitude", "zoom"},
                                         .types = {NUMBER, NUMBER, NUMBER},
                                         .count = 3});
}
static void config_string(const char *s) {
    for (; *s; ++s) {
        unsigned char c = *s;
        if (c < 32) fail("control characters in map config");
        if (c == '"' || c == '\\') printf("\\134");
        printf("\\%03o", c);
    }
}
static void emit_map_config(void) {
    if (!map_import) return;
    const char *last = strrchr(path, '/');
    char *filename = format("%.*sapp.json", last ? (int)(last - path + 1) : 0, path);
    FILE *f = fopen(filename, "rb");
    if (!f) fail("cannot read map settings");
    static Document config;
    static char input[JSON_BYTES];
    int length = (int)fread(input, 1, sizeof input, f);
    if (ferror(f)) fail("cannot read app.json");
    fclose(f);
    const Json *root = json_read(&config, input, length);
    const Json *web = json_member(json_member(json_member(root, "packages"), "@exact/maps"), "web");
    const char *tiles = json_text(json_member(web, "tiles"));
    const char *credit = json_text(json_member(web, "attribution"));
    double max = json_num(json_member(web, "maxZoom"));
    if (!*tiles || max < 0 || max > 30 || max != (int)max) fail("invalid map tile settings");
    printf("#define EX_MAP 1\nstatic const char map_config[]=\"{\\\"tiles\\\":\\\"");
    config_string(tiles);
    printf("\\\",\\\"attribution\\\":\\\"");
    config_string(credit);
    printf("\\\",\\\"maxZoom\\\":%d}\";\n", max ? (int)max : 19);
}
