#define EX_JSON_READER
#define equal eq
static int nav_hex(unsigned char c) {
    return isxdigit(c) ? (digit(c) ? c - '0' : tolower(c) - 'a' + 10) : -1;
}
#include "json.h"
#undef equal
#undef EX_JSON_READER

// Use the application's declared providers regardless of import order or spelling.
static const Json *manifest;
static bool reporter_package, location_package, camera_package;
static void read_manifest(void) {
    const char *file = strrchr(path, '/');
    file = file ? file + 1 : path;
    if (!eq(file, "app.contract")) return;
    char *filename = format("%.*sapp.json", (int)(file - path), path);
    FILE *f = fopen(filename, "rb");
    if (!f && errno == ENOENT) return;
    if (!f) fail("cannot read %s", filename);
    static Document config;
    int length = (int)fread(config.bytes, 1, sizeof config.bytes, f);
    if (ferror(f)) fail("cannot read %s", filename);
    fclose(f);
    manifest = json_read(&config, config.bytes, length);
    if (!manifest || manifest->kind != J_OBJECT) fail("invalid or oversized %s", filename);
    const Json *module = json_member(json_member(manifest, "rust"), "module");
    const char *package = json_text(json_member(module, "package"));
    caltrain = eq(package, "caltrain-logic");
    duo = eq(package, "duo-lab-data");
    const Json *packages = json_member(manifest, "packages");
    if (packages && packages->kind == J_ARRAY) {
        bool code = false, entry = false;
        for (const Json *item = packages->first; item; item = item->next) {
            code |= eq(json_text(item), "local/item-code");
            entry |= eq(json_text(item), "local/item-entry");
            location_package |= eq(json_text(item),"@exact/location");
            reporter_package |= eq(json_text(item), "local/reporter");
            camera_package |= eq(json_text(item), "local/camera");
        }
        shop_app = code && entry;
    }
}
