// The chooser owns every file capability. The contract receives opaque
// IDs and display metadata. Playback uses those held descriptors only.
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <glib/gstdio.h>
#include <gst/gst.h>
#include <gst/app/gstappsink.h>
#include <gst/video/video.h>

enum { TRACK_LIMIT = 32 };
typedef struct {
    char *id, *name, *title;
    const char *format;
    int fd;
} LocalTrack;

static struct {
    LocalTrack tracks[TRACK_LIMIT];
    int count, current, node, playback;
    bool choosing, initialized, paused, failed, seeking, ended;
    double duration, position, rate;
    guint timer, focusing, held;
    char *focus;
    int attempts;
    GstElement *play, *sink;
    GstBus *bus;
    cairo_surface_t *frame;
} media = {.node = -1, .current = -1};

static void conversation_scroll(const Json *args);
static void player_drag(GtkWidget *button);

static void player_release(void) {
    if (media.play) gst_element_set_state(media.play, GST_STATE_NULL);
    gst_clear_object(&media.bus);
    gst_clear_object(&media.play);
    gst_clear_object(&media.sink);
    g_clear_pointer(&media.frame, cairo_surface_destroy);
    media.current = -1;
    media.node = -1;
}

static void playlist_clear(void) {
    for (int i = 0; i < media.count; ++i) {
        LocalTrack *track = &media.tracks[i];
        close(track->fd);
        g_free(track->id);
        g_free(track->name);
        g_free(track->title);
        *track = (LocalTrack){0};
    }
    media.count = 0;
}

static void stop_player(void) {
    if (media.timer) g_source_remove(media.timer);
    if (media.focusing) g_source_remove(media.focusing);
    g_clear_pointer(&media.focus, g_free);
    player_release();
    playlist_clear();
}

static bool plain_name(const char *name) {
    size_t n = strlen(name);
    return n && n <= 255 && !g_ascii_isspace(*name) && !g_ascii_isspace(name[n - 1]) &&
           *name != '#' && strcmp(name, ".") && strcmp(name, "..") && !strpbrk(name, "\\/:");
}

static void media_string(GString *out, const char *s) {
    g_string_append_c(out, '"');
    for (; *s; ++s) {
        if (*s == '"' || *s == '\\') g_string_append_c(out, '\\');
        g_string_append_c(out, *s);
    }
    g_string_append_c(out, '"');
}

static int local_media(const char *path, off_t limit) {
    int fd = g_open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0);
    if (fd < 0) return -1;
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size <= 0 || st.st_size > limit) {
        close(fd);
        return -1;
    }
    return fd;
}

static bool add_track(const char *path, const char *suffix) {
    if (media.count >= TRACK_LIMIT) return false;
    int fd = local_media(path, 64 << 20);
    if (fd < 0) return false;
    unsigned char head[12];
    const char *format = NULL;
    if (pread(fd, head, sizeof head, 0) == sizeof head) {
        if (!g_ascii_strcasecmp(suffix, ".wav") && !memcmp(head, "RIFF", 4) && !memcmp(head + 8, "WAVE", 4))
            format = "WAV";
        if (!g_ascii_strcasecmp(suffix, ".mp3") && (!memcmp(head, "ID3", 3) ||
            (head[0] == 255 && (head[1] & 0xe0) == 0xe0))) format = "MP3";
        if (!g_ascii_strcasecmp(suffix, ".mp4") && !memcmp(head + 4, "ftyp", 4)) format = "MP4";
    }
    if (!format) { close(fd); return false; }
    LocalTrack *track = &media.tracks[media.count++];
    track->fd = fd;
    track->id = g_uuid_string_random();
    track->name = g_filename_display_basename(path);
    track->format = format;
    track->title = g_strndup(track->name, strlen(track->name) - 4);
    for (char *s = track->title; *s; ++s) if ((unsigned char)*s < 32) *s = ' ';
    return true;
}

// A selected M3U8 can reorder the selection, never expand it. A line
// must match one chosen basename exactly, with no URLs or path lookups.
static bool arrange_selection(const char *list) {
    int fd = local_media(list, 65536);
    if (fd < 0) return false;
    char bytes[65537];
    ssize_t size = read(fd, bytes, sizeof bytes);
    close(fd);
    if (size <= 0 || (size_t)size >= sizeof bytes || !g_utf8_validate(bytes, size, NULL)) return false;
    bytes[size] = 0;
    char **lines = g_strsplit(g_str_has_prefix(bytes, "\xef\xbb\xbf") ? bytes + 3 : bytes, "\n", -1);
    int count = 0;
    for (int i = 0; lines[i]; ++i) {
        char *line = lines[i];
        size_t length = strlen(line);
        if (length && line[length - 1] == '\r') line[length - 1] = 0;
        if (!*line && !lines[i + 1]) break;
        int j = count;
        while (j < media.count && strcmp(media.tracks[j].name, line)) ++j;
        if (j == media.count) { count = -1; break; }
        LocalTrack tmp = media.tracks[count];
        media.tracks[count++] = media.tracks[j];
        media.tracks[j] = tmp;
    }
    g_strfreev(lines);
    return count == media.count;
}

static void open_selection(GSList *paths) {
    media.choosing = false;
    bool valid = true, names = true;
    const char *playlist = NULL;
    for (GSList *p = paths; p && valid; p = p->next) {
        const char *path = p->data;
        const char *suffix = strrchr(path, '.');
        if (!suffix) valid = false;
        else if (!g_ascii_strcasecmp(suffix, ".m3u8")) {
            if (playlist) valid = false;
            playlist = path;
        } else valid = add_track(path, suffix);
    }
    for (int i = 0; i < media.count; ++i) {
        const char *name = media.tracks[i].name;
        if (!plain_name(name)) names = false;
        for (const char *p = name; *p; ++p) if ((unsigned char)*p < 32) names = false;
        for (int j = 0; j < i; ++j)
            if (!g_ascii_strcasecmp(name, media.tracks[j].name)) names = false;
    }
    valid = valid && media.count > 0 && (!playlist || (names && arrange_selection(playlist)));
    GString *json = g_string_new("{\"tracks\":[");
    for (int i = 0; valid && i < media.count; ++i) {
        LocalTrack *track = &media.tracks[i];
        g_string_append_printf(json, "%s{\"id\":\"%s\",\"title\":", i ? "," : "", track->id);
        media_string(json, track->title);
        g_string_append_printf(json, ",\"format\":\"%s\",\"name\":", track->format);
        media_string(json, names ? track->name : "");
        g_string_append_c(json, '}');
    }
    g_string_append_printf(json, "],\"seed\":%u}", g_random_int());
    if (!valid || json->len > 65535) playlist_clear();
    bool changed = media.count ? ex_open_document(json->str, json->len) : ex_open_document(NULL, 0);
    g_string_free(json, TRUE);
    if (changed) refresh();
}

#ifdef EX_GTK_TEST
extern GSList *test_player_files(void);
#else
static void tracks_selected(GtkNativeDialog *dialog, int response, gpointer data) {
    (void)data;
    GSList *paths = response == GTK_RESPONSE_ACCEPT ? gtk_file_chooser_get_filenames(GTK_FILE_CHOOSER(dialog)) : NULL;
    if (gtk_native_dialog_get_transient_for(dialog)) open_selection(paths);
    g_slist_free_full(paths, g_free);
    g_object_unref(dialog);
}
#endif

static gboolean player_choose(gpointer data) {
    GtkWindow *window = data;
    if (media.choosing || media.count || gtk_widget_in_destruction(GTK_WIDGET(window))) return G_SOURCE_REMOVE;
    media.choosing = true;
#ifdef EX_GTK_TEST
    GSList *paths = test_player_files();
    open_selection(paths);
    g_slist_free_full(paths, g_free);
#else
    GtkFileChooserNative *open = gtk_file_chooser_native_new("Select media files and an optional playlist",
        window, GTK_FILE_CHOOSER_ACTION_OPEN, "_Open", "_Cancel");
    gtk_file_chooser_set_select_multiple(GTK_FILE_CHOOSER(open), TRUE);
    gtk_file_chooser_set_local_only(GTK_FILE_CHOOSER(open), TRUE);
    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "WAV, MP3, MP4 and M3U8");
    const char *patterns[] = {"*.wav", "*.WAV", "*.mp3", "*.MP3", "*.mp4", "*.MP4", "*.m3u8", "*.M3U8"};
    for (unsigned i = 0; i < G_N_ELEMENTS(patterns); ++i) gtk_file_filter_add_pattern(filter, patterns[i]);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(open), filter);
    g_signal_connect(open, "response", G_CALLBACK(tracks_selected), NULL);
    gtk_native_dialog_set_modal(GTK_NATIVE_DIALOG(open), TRUE);
    gtk_native_dialog_show(GTK_NATIVE_DIALOG(open));
#endif
    return G_SOURCE_REMOVE;
}

static bool player_pipeline(int fd) {
    if (!media.initialized || lseek(fd, 0, SEEK_SET) < 0) return false;
    media.play = gst_element_factory_make("playbin", NULL);
    media.sink = gst_element_factory_make("appsink", NULL);
    if (!media.play || !media.sink) return false;
    gst_object_ref_sink(media.play);
    gst_object_ref_sink(media.sink);
    GstCaps *caps = gst_caps_new_simple("video/x-raw", "format", G_TYPE_STRING,
                                         G_BYTE_ORDER == G_LITTLE_ENDIAN ? "BGRx" : "xRGB", NULL);
    g_object_set(media.sink, "caps", caps, "sync", TRUE, "drop", TRUE, "max-buffers", 2u,
                 "enable-last-sample", FALSE, "wait-on-eos", FALSE, NULL);
    gst_caps_unref(caps);
    char uri[32];
    g_snprintf(uri, sizeof uri, "fd://%d", fd);
    // Enable video, audio and software volume. No subtitle lookup.
    g_object_set(media.play, "uri", uri, "flags", 19u, "video-sink", media.sink, NULL);
#ifdef EX_GTK_TEST
    GstElement *silent = gst_element_factory_make("fakesink", NULL);
    if (!silent) return false;
    gst_object_ref_sink(silent);
    g_object_set(silent, "sync", TRUE, NULL);
    g_object_set(media.play, "audio-sink", silent, NULL);
    gst_object_unref(silent);
#endif
    media.bus = gst_element_get_bus(media.play);
    return media.bus != NULL;
}

static void media_emit(int event, double value, const char *message) {
    if (media.node >= 0 && ex_video_event(media.node, event, value, message) && !rendering) refresh();
}

static bool player_seek(double position, double rate) {
    if (!media.play || media.failed || position < 0 || rate <= 0) return false;
    bool ok = gst_element_seek(media.play, rate, GST_FORMAT_TIME, GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_ACCURATE,
                               GST_SEEK_TYPE_SET, (gint64)(position * GST_SECOND), GST_SEEK_TYPE_NONE, -1);
    if (ok) {
        media.seeking = true;
        media.ended = false;
        media.rate = rate;
    }
    return ok;
}

static void player_apply(void) {
    int node = -1;
    for (int i = 0; i < ex_count(); ++i) {
        if (ex_visible(i) && (!strcmp(ex_tag(i), "video") || !strcmp(ex_tag(i), "audio"))) {
            node = i;
            break;
        }
    }
    if (node < 0) return;
    int index = 0;
    while (index < media.count && strcmp(media.tracks[index].id, ex_text(node))) ++index;
    if (index == media.count) return;
    int cycle = pixels(property(node, "playback"));
    bool paused = !strcmp(property(node, "paused"), "true");
    bool reload = index != media.current || media.playback != cycle || ((media.ended || !media.play) && !paused && !media.failed);
    if (reload) {
        player_release();
        media.node = node;
        media.current = index;
        media.playback = cycle;
        media.duration = 0;
        media.position = -1;
        media.seeking = false;
        media.ended = false;
        media.rate = 1;
        media.failed = !player_pipeline(media.tracks[index].fd);
        gtk_widget_queue_draw(widgets[node]);
    }
    if (media.failed || !media.play) return;
    g_object_set(media.play, "volume", CLAMP(number(property(node, "volume"), 1), 0, 1),
                 "mute", !strcmp(property(node, "muted"), "true"), NULL);
    if (paused != media.paused || reload) {
        media.paused = paused;
        if (gst_element_set_state(media.play, paused ? GST_STATE_PAUSED : GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE)
            media.failed = true;
    }
}

static void player_frame(void) {
    if (!media.sink || strcmp(ex_tag(media.node), "video")) return;
    // Calling pull_sample before a paused preroll can consume the only
    // frame available until playback starts or the user seeks.
    GstSample *sample = gst_app_sink_try_pull_preroll(GST_APP_SINK(media.sink), 0);
    if (!sample && !media.paused) sample = gst_app_sink_try_pull_sample(GST_APP_SINK(media.sink), 0);
    if (!sample) return;
    GstVideoInfo info;
    GstVideoFrame frame;
    if (gst_video_info_from_caps(&info, gst_sample_get_caps(sample)) &&
        (gint64)info.width * info.height <= 16777216 &&
        gst_video_frame_map(&frame, &info, gst_sample_get_buffer(sample), GST_MAP_READ)) {
        if (!media.frame || cairo_image_surface_get_width(media.frame) != info.width ||
            cairo_image_surface_get_height(media.frame) != info.height) {
            g_clear_pointer(&media.frame, cairo_surface_destroy);
            media.frame = cairo_image_surface_create(CAIRO_FORMAT_RGB24, info.width, info.height);
        }
        cairo_surface_flush(media.frame);
        guint8 *dest = cairo_image_surface_get_data(media.frame);
        const guint8 *src = GST_VIDEO_FRAME_PLANE_DATA(&frame, 0);
        if (dest) for (int y = 0; y < info.height; ++y)
            memcpy(dest + y * cairo_image_surface_get_stride(media.frame),
                   src + y * GST_VIDEO_FRAME_PLANE_STRIDE(&frame, 0), info.width * 4);
        cairo_surface_mark_dirty(media.frame);
        gst_video_frame_unmap(&frame);
        gtk_widget_queue_draw(widgets[media.node]);
    }
    gst_sample_unref(sample);
}

static gboolean player_clock(gpointer data) {
    (void)data;
    if (media.node < 0) return G_SOURCE_CONTINUE;
    bool completed = false, seeked = false;
    GstMessage *msg;
    while (media.bus && (msg = gst_bus_pop(media.bus))) {
        switch (GST_MESSAGE_TYPE(msg)) {
        case GST_MESSAGE_ERROR: media.failed = true; break;
        case GST_MESSAGE_EOS: completed = true; break;
        case GST_MESSAGE_ASYNC_DONE: seeked = media.seeking; break;
        default: break;
        }
        gst_message_unref(msg);
    }
    if (media.failed) {
        int node = media.node, current = media.current;
        player_release();
        media.node = node;
        media.current = current;
        media.failed = false;
        media_emit(EX_MEDIA_ERROR, 0, "playback");
        return G_SOURCE_CONTINUE;
    }
    if (!media.play) return G_SOURCE_CONTINUE;
    player_frame();
    if (completed) {
        media.ended = true;
        media_emit(EX_ENDED, 0, "");
        return G_SOURCE_CONTINUE;
    }
    gint64 duration, position;
    if (!media.duration && gst_element_query_duration(media.play, GST_FORMAT_TIME, &duration) && duration > 0) {
        media.duration = duration / (double)GST_SECOND;
        media_emit(EX_DURATIONCHANGE, media.duration, "");
    }
    if (seeked) media.seeking = false;
    if (media.duration && !media.ended && !media.seeking &&
        gst_element_query_position(media.play, GST_FORMAT_TIME, &position) && position >= 0) {
        double seconds = position / (double)GST_SECOND;
        double rate = number(property(media.node, "playbackRate"), 1);
        if (rate != media.rate) {
            if (player_seek(seconds, rate)) media_emit(EX_RATECHANGE, rate, "");
            else media_emit(EX_MEDIA_ERROR, 0, "playbackRate");
        } else if (seeked || floor(seconds) != floor(media.position)) {
            media.position = seconds;
            media_emit(EX_TIMEUPDATE, seconds, "");
        }
    }
    return G_SOURCE_CONTINUE;
}

static gboolean player_draw(GtkWidget *w, cairo_t *cr, gpointer data) {
    (void)data;
    cairo_set_source_rgb(cr, 0, 0, 0);
    cairo_paint(cr);
    if (media.frame) {
        int width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
        int x = cairo_image_surface_get_width(media.frame), y = cairo_image_surface_get_height(media.frame);
        double scale = MIN(width / (double)x, height / (double)y);
        cairo_translate(cr, (width - x * scale) / 2, (height - y * scale) / 2);
        cairo_scale(cr, scale, scale);
        cairo_set_source_surface(cr, media.frame, 0, 0);
        cairo_paint(cr);
    }
    return TRUE;
}

static void player_value(GtkRange *scale, gpointer data) {
    if (rendering) return;
    char number[32];
    g_snprintf(number, sizeof number, "%.0f", gtk_range_get_value(scale));
    if (ex_input(GPOINTER_TO_INT(data), number)) refresh();
}

static GtkWidget *player_widget(int i) {
    if (!strcmp(ex_tag(i), "video")) {
        GtkWidget *w = gtk_drawing_area_new();
        g_signal_connect(w, "draw", G_CALLBACK(player_draw), NULL);
        return w;
    }
    if (!strcmp(ex_tag(i), "range")) {
        GtkWidget *w = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1);
        gtk_scale_set_draw_value(GTK_SCALE(w), FALSE);
        gtk_range_set_round_digits(GTK_RANGE(w), 0);
        g_signal_connect(w, "value-changed", G_CALLBACK(player_value), GINT_TO_POINTER(i));
        return w;
    }
    return NULL;
}

static void player_update(GtkWidget *w, int i) {
    if (!ex_visible(i)) return;
    if (GTK_IS_RANGE(w)) {
        double min = number(property(i, "min"), 0), max = number(property(i, "max"), 100);
        double step = number(property(i, "step"), 1);
        gtk_range_set_range(GTK_RANGE(w), min, MAX(min + 1, max));
        gtk_range_set_increments(GTK_RANGE(w), step, step * 10);
        gtk_range_set_value(GTK_RANGE(w), number(property(i, "value"), 0));
    }
    if (ex_kind(i) == EX_ROW && GTK_IS_BOX(w)) {
        gtk_box_set_spacing(GTK_BOX(w), ex_gap(i));
        if (!strcmp(property(i, "justify-content"), "center")) gtk_widget_set_halign(w, GTK_ALIGN_CENTER);
    }
    if (ex_parent(i) >= 0 && !strcmp(property(ex_parent(i), "align-items"), "center"))
        gtk_widget_set_valign(w, GTK_ALIGN_CENTER);
    if (!strcmp(ex_tag(i), "video")) {
        GtkWidget *box = widgets[ex_parent(i)];
        gtk_widget_set_vexpand(box, ex_flex(ex_parent(i)) > 0);
    }
    if (GTK_IS_BUTTON(w) && ex_width(i)) gtk_widget_set_size_request(w, ex_width(i), ex_height(i));
}

static GtkWidget *player_find(GtkWidget *w, const char *id) {
    if (!gtk_widget_get_visible(w)) return NULL;
    if (!g_strcmp0(g_object_get_data(G_OBJECT(w), "track-id"), id)) return w;
    if (!GTK_IS_CONTAINER(w)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    GtkWidget *match = NULL;
    for (GList *p = children; p && !match; p = p->next) match = player_find(p->data, id);
    g_list_free(children);
    return match;
}

static gboolean player_focus(gpointer data) {
    (void)data;
    GtkWidget *match = player_find(widgets[0], media.focus);
    for (int i = 0; !match && i < ex_count(); ++i)
        if (widgets[i] && ex_visible(i) && !strcmp(ex_dom_id(i), media.focus)) match = widgets[i];
    if (match && gtk_widget_get_mapped(match)) gtk_widget_grab_focus(match);
    else if (++media.attempts < 100) return G_SOURCE_CONTINUE;
    g_clear_pointer(&media.focus, g_free);
    media.focusing = 0;
    return G_SOURCE_REMOVE;
}

static void player_request_focus(const char *target) {
    if (!target || !*target) return;
    g_free(media.focus);
    media.focus = g_strdup(target);
    media.attempts = 0;
    if (!media.focusing) media.focusing = g_timeout_add(5, player_focus, NULL);
}

static const char *player_key_name(guint key) {
    switch (key) {
    case GDK_KEY_Up: return "ArrowUp";
    case GDK_KEY_Down: return "ArrowDown";
    case GDK_KEY_Left: return "ArrowLeft";
    case GDK_KEY_Right: return "ArrowRight";
    case GDK_KEY_space: return "Space";
    case GDK_KEY_AudioPlay: case GDK_KEY_AudioPause: return "MediaPlayPause";
    case GDK_KEY_AudioNext: return "MediaTrackNext";
    case GDK_KEY_AudioPrev: return "MediaTrackPrevious";
    default: return gdk_keyval_name(gdk_keyval_to_lower(key));
    }
}

static bool move_track(int list, int row, int before) {
    int count = ex_list_count(list);
    if (row < 0 || row >= count || before < 0 || before > count || before == row || before == row + 1)
        return false;
    char *id = g_strdup(ex_list_key(list, row));
    char *next = g_strdup(before == count ? "" : ex_list_key(list, before));
    bool moved = ex_reorder(list, id, next, ex_dom_id(list));
    g_free(id);
    g_free(next);
    if (moved) refresh();
    return moved;
}

static gboolean player_key(GtkWindow *window, GdkEventKey *event, gpointer data) {
    (void)data;
    if (event->type == GDK_KEY_RELEASE) {
        if (media.held == event->keyval) media.held = 0;
        return FALSE;
    }
    const char *key = player_key_name(event->keyval);
    if (!key || media.choosing) return FALSE;
    int modifiers = ((event->state & GDK_SHIFT_MASK) ? 1 : 0) |
                    ((event->state & GDK_CONTROL_MASK) ? 2 : 0) |
                    ((event->state & GDK_MOD1_MASK) ? 4 : 0) |
                    ((event->state & (GDK_META_MASK | GDK_SUPER_MASK)) ? 8 : 0) |
                    ((event->keyval == media.held) ? 16 : 0);
    media.held = event->keyval;
    if (modifiers == 2 && !strcmp(key, "o") && !media.count) {
        player_choose(window);
        return TRUE;
    }
    GtkWidget *w = gtk_window_get_focus(window);
    int node = 0, list = -1;
    if (w && g_object_get_data(G_OBJECT(w), "queue-list")) {
        list = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "queue-list")) - 1;
        int row = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "queue-row")) - 1;
        if (modifiers == 2 && g_object_get_data(G_OBJECT(w), "player-drag") &&
            (!strcmp(key, "ArrowUp") || !strcmp(key, "ArrowDown"))) {
            char *grip = g_strdup(g_object_get_data(G_OBJECT(w), "track-id"));
            if (move_track(list, row, row + (!strcmp(key, "ArrowUp") ? -1 : 2))) player_request_focus(grip);
            g_free(grip);
            return TRUE;
        }
        node = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "queue-key"));
        if (!node || !ex_list_bind(list, row)) { list = -1; node = 0; }
    }
    bool handled = ex_shortcut(node, key, modifiers) && ex_prevented();
    if (list >= 0) ex_list_bind(list, -1);
    if (handled) { refresh(); return TRUE; }
    if (modifiers & (4 | 8 | 16)) return FALSE;
    char command[128];
    g_snprintf(command, sizeof command, "%s%s%s", modifiers & 2 ? "Control+" : "",
               modifiers & 1 ? "Shift+" : "", key);
    for (int i = 0; i < ex_count(); ++i) {
        if (!widgets[i] || ex_kind(i) != EX_BUTTON || !ex_visible(i) || ex_disabled(i)) continue;
        const char *keys = property(i, "aria-keyshortcuts");
        while (*keys) {
            size_t n = strcspn(keys, " ");
            if (strlen(command) == n && !g_ascii_strncasecmp(keys, command, n)) {
                if (ex_press(i)) refresh();
                return TRUE;
            }
            keys += n + !!keys[n];
        }
    }
    return FALSE;
}

static void chat_setup(GtkWindow *window) {
    gtk_window_set_default_size(window, 1000, 760);
    g_signal_connect(window, "key-press-event", G_CALLBACK(player_key), NULL);
    g_signal_connect(window, "key-release-event", G_CALLBACK(player_key), NULL);
    media.initialized = gst_init_check(NULL, NULL, NULL);
    media.timer = g_timeout_add(33, player_clock, NULL);
}

#ifdef EX_GTK_TEST
bool test_player_ready(void) { return media.play && media.duration > 0 && !media.seeking; }
bool test_player_picture(void) { return media.frame != NULL; }
double test_player_position(void) { return media.position; }
double test_player_rate(void) { return media.rate; }
void test_player_end(void) { media_emit(EX_ENDED, 0, ""); }
#endif
