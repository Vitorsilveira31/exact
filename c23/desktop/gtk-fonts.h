// Keep font files private and alive while GTK can create new Pango layouts.
#include <errno.h>
#include <fontconfig/fontconfig.h>
#include <unistd.h>

static bool register_face(int index, char **path) {
    int file = g_file_open_tmp("exact-font-XXXXXX", path, NULL);
    if (file < 0) return false;
    int size = ex_face_size(index), copied = 0;
    const unsigned char *bytes = ex_face_data(index);
    while (bytes && copied < size) {
        ssize_t n = write(file, bytes + copied, size - copied);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        copied += n;
    }
    if (close(file) || copied != size || !FcConfigAppFontAddFile(NULL, (FcChar8 *)*path)) return false;
    pango_font_map_changed(pango_cairo_font_map_get_default());
    return true;
}

static void unregister_face(char *path) {
    if (path) {
        unlink(path);
        g_free(path);
    }
}

#if defined(EX_TYPE_TOUR_HOST) || defined(EX_CANVAS_HOST) || defined(EX_REFLOW_HOST)
static struct { char **paths, **families; } fonts;

static bool register_families(void) {
    int count = ex_face_count();
    fonts.paths = g_new0(char *, count);
    fonts.families = g_new0(char *, count);
    for (int j = 0; j < count; ++j) {
        if (!register_face(j, &fonts.paths[j])) return false;
        int first = 0;
        while (first < j && strcmp(ex_face_name(j), ex_face_name(first))) ++first;
        fonts.families[j] = g_strdup_printf("Exact Embedded %d", first);
    }
    // The Contract can alias the internal family of a TTF. Register private
    // family names to disambiguate even if a system font has the same name.
    FcFontSet *set = FcConfigGetFonts(NULL, FcSetApplication);
    for (int n = 0; set && n < set->nfont; ++n) {
        FcPattern *face = set->fonts[n];
        FcChar8 *file;
        if (FcPatternGetString(face, FC_FILE, 0, &file) != FcResultMatch) continue;
        for (int j = 0; j < count; ++j) {
            if (strcmp((char *)file, fonts.paths[j])) continue;
            FcPatternDel(face, FC_FAMILY);
            FcPatternAddString(face, FC_FAMILY, (FcChar8 *)fonts.families[j]);
            FcPatternDel(face, FC_WEIGHT);
            FcPatternAddInteger(face, FC_WEIGHT, FcWeightFromOpenType(ex_face_weight(j)));
            FcPatternDel(face, FC_SLANT);
            FcPatternAddInteger(face, FC_SLANT, ex_face_italic(j) ? FC_SLANT_ITALIC : FC_SLANT_ROMAN);
        }
    }
    pango_font_map_changed(pango_cairo_font_map_get_default());
    return true;
}

static void unregister_families(void) {
    for (int j = 0; j < ex_face_count(); ++j) {
        unregister_face(fonts.paths[j]);
        g_free(fonts.families[j]);
    }
    g_free(fonts.paths);
    g_free(fonts.families);
}
#endif
