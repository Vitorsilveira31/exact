// Video Player uses FFmpeg for muted video. GTK owns the playhead and
// schedules one decoded RGBA frame ahead. Async callbacks from an old
// source or seek only release their buffers.
#include <errno.h>
#include <unistd.h>

enum { VIDEO_RATE = 24 };
typedef struct {
    int node, width, height;
    int view_width, view_height, pending_width, pending_height;
    guint generation, dispatch, resize, error, inflight;
    bool paused, fullscreen, closing, failed, preview, remote, ended, hover;
    gint64 origin, due, frames;
    double duration, position, offset, requested;
    char *source, *path;
    GSubprocess *child;
    GdkPixbuf *frame, *next;
    GtkWidget *window, *canvas;
    GtkCssProvider *full_css;
} Player;

static Player player;
static void decode_from(double seconds);
static void schedule_frame(void);
static void read_frame(void);

static void mark_time(void) {
    ex_set_time((g_get_monotonic_time() - player.origin) / 1000.);
}

static void media_event(int event, double value, const char *error) {
    if (player.closing) return;
    mark_time();
    if (ex_video_event(player.node, event, value, error)) refresh();
}

static void cancel_decode(void) {
    player.generation++;
    if (player.dispatch) g_source_remove(player.dispatch);
    player.dispatch = 0;
    if (player.error) g_source_remove(player.error);
    player.error = 0;
    if (player.child) {
        g_subprocess_force_exit(player.child);
        g_clear_object(&player.child);
    }
    g_clear_object(&player.next);
}

static gboolean report_failure(gpointer data) {
    player.error = 0;
    media_event(EX_MEDIA_ERROR, 0, data);
    return G_SOURCE_REMOVE;
}

static void video_failure(const char *reason) {
    cancel_decode();
    player.failed = true;
    player.error = g_idle_add(report_failure, (gpointer)reason);
}

static gboolean show_frame(gpointer data) {
    (void)data;
    player.dispatch = 0;
    if (!player.next || (player.paused && !player.preview)) return G_SOURCE_REMOVE;
    g_clear_object(&player.frame);
    player.frame = g_steal_pointer(&player.next);
    player.position = player.offset + player.frames / (double)VIDEO_RATE;
    player.frames++;
    player.preview = false;
    gtk_widget_queue_draw(player.canvas);
    gint64 now = g_get_monotonic_time();
    player.due = MAX(player.due, now - 200000) + G_USEC_PER_SEC / VIDEO_RATE;
    if (player.frames % 3 == 1) media_event(EX_TIMEUPDATE, player.position, NULL);
    read_frame();
    return G_SOURCE_REMOVE;
}

static void schedule_frame(void) {
    if (player.dispatch || !player.next || (player.paused && !player.preview)) return;
    gint64 now = g_get_monotonic_time();
    if (!player.due) player.due = now;
    guint delay = MAX(0, player.due - now) / 1000;
    player.dispatch = g_timeout_add(delay, show_frame, NULL);
}

typedef struct {
    guint generation;
    GdkPixbuf *picture;
    gsize length;
} PendingFrame;

static void frame_ready(GObject *object, GAsyncResult *result, gpointer data) {
    --player.inflight;
    PendingFrame *pending = data;
    gsize length = 0;
    bool ok = g_input_stream_read_all_finish(G_INPUT_STREAM(object), result, &length, NULL);
    if (!player.closing && pending->generation == player.generation) {
        if (ok && length == pending->length) {
            player.next = g_steal_pointer(&pending->picture);
            schedule_frame();
        } else if (ok && !length && player.frames > 0) {
            g_clear_object(&player.child);
            player.ended = true;
            media_event(EX_TIMEUPDATE, player.duration, NULL);
            if (strcmp(property(player.node, "loop"), "true")) media_event(EX_PAUSE, 0, NULL);
        } else video_failure("Video decoding failed.");
    }
    g_clear_object(&pending->picture);
    g_free(pending);
}

static void read_frame(void) {
    if (!player.child) return;
    PendingFrame *pending = g_new0(PendingFrame, 1);
    pending->generation = player.generation;
    pending->picture = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, player.width, player.height);
    pending->length = (gsize)player.width * player.height * 4;
    ++player.inflight;
    g_input_stream_read_all_async(g_subprocess_get_stdout_pipe(player.child),
                                  gdk_pixbuf_get_pixels(pending->picture), pending->length,
                                  G_PRIORITY_DEFAULT, NULL, frame_ready, pending);
}

// Pass arguments directly, with no shell. A local movie can access files
// only. A remote choice can read HTTPS resources and no local files.
static GSubprocess *decoder_process(bool probe, double seconds) {
    const char *args[48];
    int n = 0;
    args[n++] = probe ? "ffprobe" : "ffmpeg";
    args[n++] = "-v"; args[n++] = "error";
    args[n++] = "-protocol_whitelist";
    args[n++] = player.remote ? "https,tls,tcp,crypto" : "file";
    if (player.remote) {
        args[n++] = "-rw_timeout"; args[n++] = "10000000";
        args[n++] = "-tls_verify"; args[n++] = "1";
    }
    char filter[96], offset[G_ASCII_DTOSTR_BUF_SIZE];
    const char *input = player.remote ? player.source : player.path;
    if (probe) {
        args[n++] = "-select_streams"; args[n++] = "v:0";
        args[n++] = "-show_entries"; args[n++] = "stream=width,height:format=duration";
        args[n++] = "-of"; args[n++] = "default=nw=1";
        args[n++] = input;
    } else {
        g_ascii_formatd(offset, sizeof offset, "%.6f", seconds);
        g_snprintf(filter, sizeof filter, "fps=%d,scale=%d:%d:flags=bilinear",
                   VIDEO_RATE, player.width, player.height);
        args[n++] = "-nostdin"; args[n++] = "-threads"; args[n++] = "1";
        if (seconds > 0) { args[n++] = "-ss"; args[n++] = offset; }
        args[n++] = "-i"; args[n++] = input;
        args[n++] = "-map"; args[n++] = "0:v:0";
        args[n++] = "-an"; args[n++] = "-vf"; args[n++] = filter;
        args[n++] = "-pix_fmt"; args[n++] = "rgba";
        args[n++] = "-threads"; args[n++] = "1";
        args[n++] = "-f"; args[n++] = "rawvideo"; args[n++] = "pipe:1";
    }
    args[n] = NULL;
    GSubprocessFlags flags = G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE;
    return g_subprocess_newv(args, flags, NULL);
}

static void decode_from(double seconds) {
    cancel_decode();
    player.offset = CLAMP(seconds, 0, MAX(0, player.duration - 1. / VIDEO_RATE));
    player.child = decoder_process(false, player.offset);
    if (!player.child) {
        video_failure("Could not start ffmpeg.");
        return;
    }
    player.due = 0;
    player.frames = 0;
    player.preview = true;
    player.ended = false;
    read_frame();
}

static void probed(GObject *object, GAsyncResult *result, gpointer data) {
    --player.inflight;
    char *response = NULL;
    bool ok = g_subprocess_communicate_utf8_finish(G_SUBPROCESS(object), result, &response, NULL, NULL);
    if (player.closing || GPOINTER_TO_UINT(data) != player.generation) {
        g_free(response);
        return;
    }
    ok = ok && g_subprocess_get_successful(player.child);
    g_clear_object(&player.child);
    double width = 0, height = 0, duration = 0;
    if (ok && response) {
        char **lines = g_strsplit(response, "\n", -1);
        for (char **p = lines; *p; ++p) {
            if (g_str_has_prefix(*p, "width=")) width = number(*p + 6, 0);
            if (g_str_has_prefix(*p, "height=")) height = number(*p + 7, 0);
            if (g_str_has_prefix(*p, "duration=")) duration = number(*p + 9, 0);
        }
        g_strfreev(lines);
    }
    g_free(response);
    if (width <= 0 || width > 8192 || height <= 0 || height > 8192 || duration <= 0 || duration > 86400) {
        video_failure("Could not open this video.");
        return;
    }
    double scale = MIN(1., 1080. / MAX(width, height));
    player.width = MAX(1, (int)round(width * scale));
    player.height = MAX(1, (int)round(height * scale));
    player.duration = duration;
    media_event(EX_DURATIONCHANGE, duration, NULL);
    decode_from(player.requested);
}

static bool materialize_video(int i) {
    int fd = g_file_open_tmp("exact-video-XXXXXX", &player.path, NULL);
    if (fd < 0) return false;
    int size = ex_asset_size(i), written = 0;
    const unsigned char *bytes = ex_asset_data(i);
    while (written < size) {
        ssize_t n = write(fd, bytes + written, size - written);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        written += n;
    }
    return close(fd) == 0 && written == size;
}

static void discard_source(void) {
    cancel_decode();
    if (player.path) unlink(player.path);
    g_clear_pointer(&player.path, g_free);
    g_clear_pointer(&player.source, g_free);
    g_clear_object(&player.frame);
}

static void open_video(int i) {
    discard_source();
    player.source = g_strdup(ex_text(i));
    player.duration = player.position = 0;
    player.failed = player.ended = false;
    player.remote = !ex_asset_data(i);
    gtk_widget_queue_draw(player.canvas);
    if (!player.remote) {
        if (!materialize_video(i)) {
            video_failure("Could not open the bundled video.");
            return;
        }
    } else {
#ifdef EX_GTK_TEST
        // Never contact either sample server from a fixture drive.
        video_failure("Offline test.");
        return;
#else
        bool declared = false;
        for (int j = 0; j < ex_count(); ++j)
            if (!strcmp(ex_tag(j), "option") && !strcmp(ex_option(j), player.source)) declared = true;
        if (!declared || !g_str_has_prefix(player.source, "https://")) {
            video_failure("Unknown video source.");
            return;
        }
#endif
    }
    player.child = decoder_process(true, 0);
    if (!player.child) {
        video_failure("Could not start ffprobe.");
        return;
    }
    ++player.inflight;
    g_subprocess_communicate_utf8_async(player.child, NULL, NULL, probed, GUINT_TO_POINTER(player.generation));
}

static gboolean draw_video(GtkWidget *w, cairo_t *cr, gpointer data) {
    (void)data;
    double width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    rounded(cr, width, height, player.fullscreen ? 0 : pixels(property(player.node, "border-radius")));
    cairo_clip(cr);
    cairo_set_source_rgb(cr, 0, 0, 0);
    cairo_paint(cr);
    if (player.frame) {
        cairo_save(cr);
        double fw = gdk_pixbuf_get_width(player.frame), fh = gdk_pixbuf_get_height(player.frame);
        bool cover = !strcmp(property(player.node, "object-fit"), "cover");
        double scale = cover ? MAX(width / fw, height / fh) : MIN(width / fw, height / fh);
        cairo_translate(cr, (width - fw * scale) / 2, (height - fh * scale) / 2);
        cairo_scale(cr, scale, scale);
        gdk_cairo_set_source_pixbuf(cr, player.frame, 0, 0);
        cairo_rectangle(cr, 0, 0, fw, fh);
        cairo_fill(cr);
        cairo_restore(cr);
    }
    if (player.hover && width > 100 && height > 50) {
        double mid = height - 20;
        cairo_set_source_rgba(cr, 0, 0, 0, .65);
        cairo_rectangle(cr, 0, height - 40, width, 40);
        cairo_fill(cr);
        cairo_set_source_rgb(cr, 1, 1, 1);
        if (player.paused) {
            cairo_move_to(cr, 15, mid - 8);
            cairo_line_to(cr, 27, mid);
            cairo_line_to(cr, 15, mid + 8);
        } else {
            cairo_rectangle(cr, 15, mid - 8, 4, 16);
            cairo_rectangle(cr, 23, mid - 8, 4, 16);
        }
        cairo_fill(cr);
        cairo_rectangle(cr, width - 29, mid - 6, 16, 12);
        cairo_set_line_width(cr, 2);
        cairo_stroke(cr);
        cairo_set_source_rgba(cr, 1, 1, 1, .45);
        cairo_rectangle(cr, 42, mid - 2, width - 84, 4);
        cairo_fill(cr);
        if (player.duration > 0) {
            cairo_set_source_rgb(cr, 1, 1, 1);
            cairo_rectangle(cr, 42, mid - 2, (width - 84) * player.position / player.duration, 4);
            cairo_fill(cr);
        }
    }
    return TRUE;
}

static gboolean video_hover(GtkWidget *w, GdkEventCrossing *event, gpointer data) {
    (void)data;
    player.hover = event->type == GDK_ENTER_NOTIFY && !strcmp(property(player.node, "controls"), "true");
    gtk_widget_queue_draw(w);
    return FALSE;
}

static void set_fullscreen(bool full) {
    if (player.fullscreen == full) return;
    player.fullscreen = full;
    GtkStyleContext *ctx = gtk_widget_get_style_context(widgets[0]);
    if (full) {
        player.full_css = gtk_css_provider_new();
        gtk_css_provider_load_from_data(player.full_css, "box { padding: 0; background-color: black; }", -1, NULL);
        gtk_style_context_add_provider(ctx, GTK_STYLE_PROVIDER(player.full_css), GTK_STYLE_PROVIDER_PRIORITY_USER);
        gtk_window_fullscreen(GTK_WINDOW(player.window));
        gtk_widget_grab_focus(player.canvas);
    } else {
        gtk_style_context_remove_provider(ctx, GTK_STYLE_PROVIDER(player.full_css));
        g_clear_object(&player.full_css);
        gtk_window_unfullscreen(GTK_WINDOW(player.window));
    }
    for (int i = 1; i < ex_count(); ++i)
        if (ex_parent(i) == 0 && i != player.node) gtk_widget_set_visible(widgets[i], !full && ex_visible(i));
    gtk_widget_queue_draw(player.canvas);
}

static void video_screen(bool full) {
    set_fullscreen(full);
    media_event(EX_FULLSCREENCHANGE, full, NULL);
}

static gboolean video_press(GtkWidget *w, GdkEventButton *event, gpointer data) {
    (void)data;
    if (event->button != 1) return FALSE;
    gtk_widget_grab_focus(w);
    double width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    if (event->type != GDK_BUTTON_PRESS) return TRUE;
    if (player.hover && event->y > height - 40 && event->x > width - 42)
        video_screen(!player.fullscreen);
    else if (player.hover && event->y > height - 40 && event->x >= 42 && width > 100 &&
             !player.failed && player.duration > 0)
        decode_from(player.duration * (event->x - 42) / (width - 84));
    else {
        media_event(player.paused ? EX_PLAY : EX_PAUSE, 0, NULL);
        gtk_widget_queue_draw(w);
    }
    return TRUE;
}

static gboolean video_key(GtkWidget *window, GdkEventKey *event, gpointer data) {
    (void)window;
    (void)data;
    if (event->keyval == GDK_KEY_Escape && player.fullscreen) {
        video_screen(false);
        return TRUE;
    }
    if (gtk_window_get_focus(GTK_WINDOW(player.window)) != player.canvas) return FALSE;
    switch (event->keyval) {
    case GDK_KEY_space:
        media_event(player.paused ? EX_PLAY : EX_PAUSE, 0, NULL);
        return TRUE;
    case GDK_KEY_f:
        video_screen(!player.fullscreen);
        return TRUE;
    default:
        return FALSE;
    }
}

static void video_submit(GtkEntry *w, gpointer data) {
    (void)w;
    mark_time();
    if (ex_submit(GPOINTER_TO_INT(data))) refresh();
}

static void video_selected(GtkComboBox *combo, gpointer data) {
    if (rendering) return;
    const char *choice = gtk_combo_box_get_active_id(combo);
    mark_time();
    if (choice && ex_input(GPOINTER_TO_INT(data), choice)) refresh();
}

static gboolean resize_player(gpointer data) {
    (void)data;
    player.resize = 0;
    player.view_width = player.pending_width;
    player.view_height = player.pending_height;
    mark_time();
    if (ex_viewport(player.view_width, player.view_height, 0, EX_FINE)) refresh();
    return G_SOURCE_REMOVE;
}

static void video_size(GtkWidget *w, GtkAllocation *size, gpointer data) {
    (void)w;
    (void)data;
    player.pending_width = size->width;
    player.pending_height = size->height;
    if (!player.resize && (player.view_width != size->width || player.view_height != size->height))
        player.resize = g_idle_add(resize_player, NULL);
}

// A percentage width should not raise its parent's minimum request.
static void fill_progress(GtkWidget *w, GtkAllocation *size, gpointer data) {
    (void)w;
    int i = GPOINTER_TO_INT(data);
    double percent = CLAMP(number(property(i, "width"), 0), 0., 100.);
    GtkAllocation bar = *size;
    bar.width = MAX(1, (int)round(size->width * percent / 100.));
    gtk_widget_set_opacity(widgets[i], percent ? 1 : 0);
    gtk_widget_size_allocate(widgets[i], &bar);
}

static void video_layout(GtkWidget *w, int i) {
    if (!GTK_IS_BOX(w)) return;
    if (ex_parent(i) >= 0 && g_str_has_suffix(property(i, "width"), "%")) {
        GtkWidget *parent = widgets[ex_parent(i)];
        if (!g_object_get_data(G_OBJECT(w), "progress")) {
            g_object_set_data(G_OBJECT(w), "progress", GINT_TO_POINTER(1));
            g_signal_connect_after(parent, "size-allocate", G_CALLBACK(fill_progress), GINT_TO_POINTER(i));
        }
        gtk_widget_set_vexpand(w, FALSE);
        gtk_widget_queue_allocate(parent);
    }
    const char *direction = property(i, "flex-direction");
    if (*direction) {
        bool wide = !strcmp(direction, "row");
        gtk_orientable_set_orientation(GTK_ORIENTABLE(w), wide ? GTK_ORIENTATION_HORIZONTAL : GTK_ORIENTATION_VERTICAL);
        if (ex_parent(i + 1) == i) {
            GtkWidget *title = widgets[i + 1];
            gtk_box_set_child_packing(GTK_BOX(w), title, wide, TRUE, 0, GTK_PACK_START);
            gtk_widget_set_valign(title, wide ? GTK_ALIGN_CENTER : GTK_ALIGN_START);
            gtk_widget_set_halign(title, GTK_ALIGN_FILL);
            for (int j = i + 2; j < ex_count() && ex_parent(j) >= i; ++j) {
                GtkWidget *flow = widgets[j];
                if (ex_parent(j) != i || !GTK_IS_FLOW_BOX(flow)) continue;
                gtk_widget_set_halign(flow, GTK_ALIGN_FILL);
                gtk_widget_set_valign(flow, GTK_ALIGN_CENTER);
                GList *controls = gtk_container_get_children(GTK_CONTAINER(flow));
                guint count = g_list_length(controls);
                g_list_free(controls);
                gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(flow), wide ? count : 1);
            }
        }
    }
    if (!strcmp(property(i, "justify-content"), "flex-end"))
        gtk_widget_set_halign(w, GTK_ALIGN_END);
    else if (!strcmp(property(i, "justify-content"), "flex-start"))
        gtk_widget_set_halign(w, GTK_ALIGN_FILL);
}

static GtkWidget *video_widget(int node) {
    player.node = node;
    GtkWidget *canvas = gtk_drawing_area_new();
    player.canvas = canvas;
    gtk_widget_set_can_focus(canvas, TRUE);
    gtk_widget_set_vexpand(canvas, TRUE);
    gtk_widget_set_size_request(canvas, -1, 96);
    atk_object_set_role(gtk_widget_get_accessible(canvas), ATK_ROLE_ANIMATION);
    gtk_widget_add_events(canvas, GDK_BUTTON_PRESS_MASK | GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK);
    g_signal_connect(canvas, "enter-notify-event", G_CALLBACK(video_hover), NULL);
    g_signal_connect(canvas, "leave-notify-event", G_CALLBACK(video_hover), NULL);
    g_signal_connect(canvas, "button-press-event", G_CALLBACK(video_press), NULL);
    g_signal_connect_after(canvas, "draw", G_CALLBACK(draw_video), NULL);
    return canvas;
}

static void update_player(void) {
    int i = player.node;
    int focus = ex_take_focus_target();
    if (focus >= 0 && focus < ex_count() && widgets[focus]) gtk_widget_grab_focus(widgets[focus]);
    if (ex_take_fullscreen() == i) set_fullscreen(true);
    bool paused = !strcmp(property(i, "paused"), "true");
    bool resume = player.paused && !paused;
    player.paused = paused;
    double requested = number(property(i, "currentTime"), 0);
    bool seek = player.requested != requested;
    player.requested = requested;
    if (g_strcmp0(ex_text(i), player.source)) {
        open_video(i);
        return;
    }
    if (player.failed) return;
    if (seek && player.duration > 0) decode_from(requested);
    else if (player.ended && !paused && !strcmp(property(i, "loop"), "true"))
        decode_from(0);
    else if (resume) {
        player.due = 0;
        schedule_frame();
    }
}

static void start_player(GtkWidget *window) {
    player.origin = g_get_monotonic_time();
    player.window = window;
    gtk_window_set_default_size(GTK_WINDOW(window), 720, 820);
    gtk_window_get_default_size(GTK_WINDOW(window), &player.view_width, &player.view_height);
    ex_viewport(player.view_width, player.view_height, 0, EX_FINE);
    g_signal_connect(window, "size-allocate", G_CALLBACK(video_size), NULL);
    g_signal_connect(window, "key-press-event", G_CALLBACK(video_key), NULL);
}

static void stop_player(void) {
    player.closing = true;
    if (player.resize) g_source_remove(player.resize);
    discard_source();
    g_clear_object(&player.full_css);
    while (player.inflight) g_main_context_iteration(NULL, TRUE);
}
