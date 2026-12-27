// Linux directory capabilities for Files. Only the folder chooser returns
// a path. All subsequent operations use a descriptor and single directory
// entry names enumerated by this process. The Contract receives opaque IDs.
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <glib/gstdio.h>
#include <webp/decode.h>

enum { FILES_TEXT = 12 * 1024, FILES_PICTURE = 8 * 1024 * 1024, FILES_JSON = 1024 * 1024 };

typedef struct FileEntry {
    struct FileEntry *parent;
    char *name, *id;
    dev_t device;
    ino_t inode;
    bool folder, file;
} FileEntry;

static struct {
    int fd;
    FileEntry root;
    GHashTable *entries, *names;
    char *photo_id, *text, *focus;
    GdkPixbuf *photo;
    guint pending, focusing, viewport;
    int attempts, width, height, revision;
    GtkWindow *window;
    GtkWidget *popover;
    bool choosing;
} files = {.fd = -1};

static void free_entry(gpointer data) {
    FileEntry *entry = data;
    g_free(entry->name);
    g_free(entry->id);
    g_free(entry);
}

static FileEntry *files_lookup(const char *id) {
    if (files.fd < 0 || !id) return NULL;
    return *id ? g_hash_table_lookup(files.entries, id) : &files.root;
}

static FileEntry *files_remember(FileEntry *parent, const char *name, const struct stat *info) {
    char *key = g_strconcat(parent->id, "/", name, NULL);
    FileEntry *entry = g_hash_table_lookup(files.names, key);
    if (entry && entry->device == info->st_dev && entry->inode == info->st_ino) {
        g_free(key);
        return entry;
    }
    if (g_hash_table_size(files.entries) >= 65536) { g_free(key); return NULL; }
    entry = g_new0(FileEntry, 1);
    entry->name = g_strdup(name);
    entry->parent = parent;
    entry->id = g_uuid_string_random();
    entry->device = info->st_dev;
    entry->inode = info->st_ino;
    entry->file = S_ISREG(info->st_mode);
    entry->folder = S_ISDIR(info->st_mode);
    g_hash_table_insert(files.entries, entry->id, entry);
    g_hash_table_replace(files.names, key, entry);
    return entry;
}

static int files_open(FileEntry *entry) {
    if (!entry || (!entry->folder && !entry->file)) return -1;
    FileEntry *path[128];
    int n = 0;
    while (entry->parent) {
        if (n == (int)G_N_ELEMENTS(path)) return -1;
        path[n++] = entry;
        entry = entry->parent;
    }
    int flags = O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK;
    int fd = openat(files.fd, ".", flags | O_DIRECTORY);
    while (fd >= 0 && n > 0) {
        entry = path[--n];
        int next = openat(fd, entry->name, flags | (entry->folder ? O_DIRECTORY : 0));
        close(fd);
        fd = next;
        struct stat st;
        if (fd >= 0 && (fstat(fd, &st) || st.st_dev != entry->device || st.st_ino != entry->inode ||
                        (entry->file ? !S_ISREG(st.st_mode) : !S_ISDIR(st.st_mode)))) {
            close(fd);
            return -1;
        }
    }
    return fd;
}

static char *files_read(FileEntry *entry, int limit, int *length) {
    if (!entry || !entry->file) return NULL;
    int fd = files_open(entry);
    if (fd < 0) return NULL;
    struct stat st;
    char *bytes = NULL;
    if (!fstat(fd, &st) && st.st_size >= 0 && st.st_size <= limit) {
        bytes = g_malloc(st.st_size + 1);
        int size = 0;
        while (size <= st.st_size) {
            ssize_t r = read(fd, bytes + size, st.st_size + 1 - size);
            if (r < 0 && errno == EINTR) continue;
            if (r < 0) size = -1;
            if (r <= 0) break;
            size += (int)r;
        }
        if (size == st.st_size) {
            bytes[size] = 0;
            *length = size;
        } else g_clear_pointer(&bytes, g_free);
    }
    close(fd);
    return bytes;
}

static bool files_document(const char *name) {
    const char *dot = strrchr(name, '.');
    return dot && (!g_ascii_strcasecmp(dot, ".txt") || !g_ascii_strcasecmp(dot, ".md"));
}

static char *files_content(FileEntry *entry) {
    if (!entry || !files_document(entry->name)) return NULL;
    int length = 0;
    char *text = files_read(entry, FILES_TEXT, &length);
    if (text && !g_utf8_validate(text, length, NULL)) g_clear_pointer(&text, g_free);
    if (text && g_str_has_prefix(text, "\xef\xbb\xbf")) memmove(text, text + 3, length - 2);
    return text;
}

// Keep quoted UTF-8 and control characters intact across the JSON transport.
static void files_quote(GString *json, const char *text) {
    g_string_append_c(json, '"');
    for (const char *s = text; *s; ++s) {
        if ((guchar)*s < 32) g_string_append_printf(json, "\\u%04x", (guchar)*s);
        else {
            if (*s == '"' || *s == '\\') g_string_append_c(json, '\\');
            g_string_append_c(json, *s);
        }
    }
    g_string_append_c(json, '"');
}

static int files_match(FileEntry *entry, const char *needle, char **excerpt) {
    char *content = files_content(entry);
    if (!content) return -1;
    int hit = 0, line = 1;
    for (char *p = content; *p && !hit; ++line) {
        char *end = p + strcspn(p, "\r\n");
        char *next = end + ((*end == '\r' && end[1] == '\n') ? 2 : !!*end);
        *end = 0;
        char *lower = g_utf8_strdown(p, -1);
        char *at = strstr(lower, needle);
        if (at) {
            long index = g_utf8_pointer_to_offset(lower, at);
            long offset = CLAMP(index - 24, 0, g_utf8_strlen(p, -1));
            *excerpt = g_utf8_substring(p, offset, MIN(offset + 160, g_utf8_strlen(p, -1)));
            hit = line;
        }
        g_free(lower);
        p = next;
    }
    g_free(content);
    return hit;
}

static GString *files_directory(FileEntry *where, const Json *args) {
    if (!where || !where->folder) return NULL;
    int fd = files_open(where);
    if (fd < 0) return NULL;
    DIR *dir = fdopendir(fd);
    if (!dir) { close(fd); return NULL; }
    bool search = json_num(json_member(args, "inText")) != 0;
    char *term = g_utf8_strdown(json_text(json_member(args, "term")), -1);
    GString *json = g_string_new("{\"location\":");
    files_quote(json, where->name);
    g_string_append(json, ",\"up\":");
    files_quote(json, where->parent ? where->parent->id : "");
    g_string_append(json, ",\"entries\":[");
    int seen = 0, count = 0, skipped = 0;
    bool ok = true;
    while (ok) {
        errno = 0;
        struct dirent *next = readdir(dir);
        if (!next) { ok = !errno; break; }
        const char *name = next->d_name;
        if (!strcmp(name, ".") || !strcmp(name, "..")) continue;
        if (++seen > 1024) { ok = false; break; }
        if (!g_utf8_validate(name, -1, NULL) || strpbrk(name, "\r\n")) { ++skipped; continue; }
        struct stat st;
        if (fstatat(fd, name, &st, AT_SYMLINK_NOFOLLOW)) { ++skipped; continue; }
        FileEntry *entry = files_remember(where, name, &st);
        if (!entry) { ok = false; break; }
        int line = 0;
        char *excerpt = NULL;
        if (search) {
            if (!files_document(name) || !entry->file) continue;
            line = files_match(entry, term, &excerpt);
            if (line < 0) ++skipped;
            if (line < 1) continue;
        }
        g_string_append(json, count++ ? ",{\"id\":" : "{\"id\":");
        files_quote(json, entry->id);
        g_string_append(json, ",\"name\":");
        files_quote(json, name);
        g_string_append_printf(json, ",\"file\":%s,\"folder\":%s,\"size\":%" G_GINT64_FORMAT
            ",\"modified\":%" G_GINT64_FORMAT ",\"line\":%d,\"excerpt\":",
            entry->file ? "true" : "false", entry->folder ? "true" : "false",
            entry->file ? (gint64)st.st_size : 0,
            (gint64)st.st_mtim.tv_sec * 1000 + st.st_mtim.tv_nsec / 1000000, line);
        files_quote(json, excerpt ? excerpt : "");
        g_free(excerpt);
        g_string_append_c(json, '}');
        if (json->len > FILES_JSON) ok = false;
    }
    closedir(dir);
    g_free(term);
    g_string_append_printf(json, "],\"skipped\":%d}", skipped);
    if (!ok || json->len > FILES_JSON) { g_string_free(json, TRUE); return NULL; }
    ++files.revision;
    return json;
}

static void files_image_size(GdkPixbufLoader *loader, int width, int height, gpointer data) {
    if (width <= 0 || height <= 0 || (gint64)width * height > 16000000) {
        *(bool *)data = false;
        gdk_pixbuf_loader_set_size(loader, 1, 1);
    }
}

static GdkPixbuf *files_image(FileEntry *entry) {
    if (!entry || !entry->file) return NULL;
    const char *ext = strrchr(entry->name, '.');
    if (!ext) return NULL;
    const char *type = NULL;
    if (!g_ascii_strcasecmp(ext, ".jpg") || !g_ascii_strcasecmp(ext, ".jpeg")) type = "jpeg";
    if (!g_ascii_strcasecmp(ext, ".png")) type = "png";
    if (!g_ascii_strcasecmp(ext, ".webp")) type = "webp";
    if (!g_ascii_strcasecmp(ext, ".avif")) type = "avif";
    if (!g_ascii_strcasecmp(ext, ".heic")) type = "heif";
    if (!type) return NULL;
    int n = 0;
    guchar *bytes = (guchar *)files_read(entry, FILES_PICTURE, &n);
    if (!bytes) return NULL;
    GdkPixbuf *picture = NULL;
    if (!strcmp(type, "webp")) {
        int width, height;
        if (WebPGetInfo(bytes, n, &width, &height) && (gint64)width * height <= 16000000) {
            picture = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, width, height);
            if (picture && !WebPDecodeRGBAInto(bytes, n, gdk_pixbuf_get_pixels(picture),
                    gdk_pixbuf_get_byte_length(picture), gdk_pixbuf_get_rowstride(picture)))
                g_clear_object(&picture);
        }
    } else {
        GdkPixbufLoader *loader = gdk_pixbuf_loader_new_with_type(type, NULL);
        if (loader) {
            bool valid = true;
            g_signal_connect(loader, "size-prepared", G_CALLBACK(files_image_size), &valid);
            bool accepted = n && gdk_pixbuf_loader_write(loader, bytes, n, NULL);
            if (gdk_pixbuf_loader_close(loader, NULL) && accepted && valid) {
                GdkPixbuf *raw = gdk_pixbuf_loader_get_pixbuf(loader);
                if (raw) picture = gdk_pixbuf_apply_embedded_orientation(raw);
            }
            g_object_unref(loader);
        }
    }
    g_free(bytes);
    return picture;
}

static void files_answer(int slot, int token, GString *json) {
    bool ok = json && json->len <= FILES_JSON;
    bool changed = ex_files_reply(slot, token, ok ? json->str : NULL, ok ? (int)json->len : 0);
    if (json) g_string_free(json, TRUE);
    if (changed) refresh();
}

static void files_schedule(void);

static void files_grant(const char *path, int token) {
    files.choosing = false;
    if (token != ex_files_token(0)) { files_schedule(); return; }
    if (path && g_path_is_absolute(path))
        files.fd = g_open(path, O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW, 0);
    if (files.fd < 0) {
        files_answer(0, token, NULL);
        return;
    }
    files.root = (FileEntry){.name = g_filename_display_basename(path), .id = "", .folder = true};
    files.entries = g_hash_table_new_full(g_str_hash, g_str_equal, NULL, free_entry);
    files.names = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    refresh();
}

#ifdef EX_GTK_TEST
extern const char *test_files_directory(void);
#else
static void files_chosen(GtkNativeDialog *dialog, gint response, gpointer data) {
    char *path = response == GTK_RESPONSE_ACCEPT ? gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog)) : NULL;
    if (gtk_native_dialog_get_transient_for(dialog)) files_grant(path, GPOINTER_TO_INT(data));
    g_free(path);
    g_object_unref(dialog);
}
#endif

static void files_choose(int token) {
    files.choosing = true;
#ifdef EX_GTK_TEST
    files_grant(test_files_directory(), token);
#else
    GtkFileChooserNative *open = gtk_file_chooser_native_new("Choose a folder", files.window,
        GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER, "_Open", "_Cancel");
    gtk_file_chooser_set_local_only(GTK_FILE_CHOOSER(open), TRUE);
    gtk_file_chooser_set_create_folders(GTK_FILE_CHOOSER(open), FALSE);
    g_signal_connect(open, "response", G_CALLBACK(files_chosen), GINT_TO_POINTER(token));
    gtk_native_dialog_set_modal(GTK_NATIVE_DIALOG(open), TRUE);
    gtk_native_dialog_show(GTK_NATIVE_DIALOG(open));
#endif
}

static gboolean files_work(gpointer data) {
    (void)data;
    files.pending = 0;
    for (int slot = 0; slot < 3; ++slot) {
        int token = ex_files_token(slot);
        if (token <= 0) continue;
        if (files.fd < 0 && !slot) {
            files_choose(token);
            return G_SOURCE_REMOVE;
        }
        static Document doc;
        const char *raw = ex_files_args(slot);
        const Json *args = json_read(&doc, raw, strlen(raw));
        const Json *id = json_member(args, "id");
        FileEntry *entry = id && id->kind == J_STRING ? files_lookup(json_text(id)) : NULL;
        GString *json = NULL;
        if (!slot) {
            json = files_directory(entry, args);
        } else if (slot == 1) {
            g_free(files.text);
            files.text = files_content(entry);
            if (files.text) {
                json = g_string_new(NULL);
                files_quote(json, files.text);
            }
        } else {
            g_clear_object(&files.photo);
            g_clear_pointer(&files.photo_id, g_free);
            files.photo = files_image(entry);
            if (files.photo) {
                files.photo_id = g_strdup(entry->id);
                json = g_string_new(NULL);
                g_string_append_printf(json, "{\"source\":\"%s\",\"width\":%d,\"height\":%d}",
                    entry->id, gdk_pixbuf_get_width(files.photo), gdk_pixbuf_get_height(files.photo));
            }
        }
        files_answer(slot, token, json);
        return G_SOURCE_REMOVE;
    }
    return G_SOURCE_REMOVE;
}

static void files_schedule(void) {
    if (files.pending || files.choosing) return;
    for (int slot = 0; slot < 3; ++slot) {
        if (ex_files_token(slot) <= 0) continue;
        files.pending = g_idle_add(files_work, NULL);
        break;
    }
}

static void files_close(void) {
    if (files.pending) g_source_remove(files.pending);
    if (files.viewport) g_source_remove(files.viewport);
    if (files.focusing) g_source_remove(files.focusing);
    if (files.fd >= 0) close(files.fd);
    g_clear_pointer(&files.entries, g_hash_table_unref);
    g_clear_pointer(&files.names, g_hash_table_unref);
    g_clear_object(&files.photo);
    g_free(files.photo_id);
    g_free(files.root.name);
    g_free(files.text);
    g_free(files.focus);
}
