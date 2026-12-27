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
