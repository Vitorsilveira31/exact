// Build a silent WAV, silent MP3 and a short clip of black frames in a
// private scratch directory. No display, microphone, audio output or network
// device supplies data to the test pipelines.
#include <glib/gstdio.h>
#include <gst/gst.h>

extern bool test_player_ready(void), test_player_picture(void);
extern double test_player_position(void), test_player_rate(void);
extern void test_player_end(void);
static char *player_dir, *player_saved;
static int player_opens;

void test_chat_output(const char *name, const char *text) {
    CHECK(!strcmp(name, "Playlist.m3u8"));
    g_free(player_saved);
    player_saved = g_strdup(text);
}

static bool generate_media(const char *path, const char *spec) {
    GError *error = NULL;
    GstElement *pipeline = gst_parse_launch(spec, &error);
    if (error) {
        g_printerr("%s\n", error->message);
        g_error_free(error);
        gst_clear_object(&pipeline);
        return false;
    }
    GstElement *out = gst_bin_get_by_name(GST_BIN(pipeline), "out");
    g_object_set(out, "location", path, NULL);
    gst_object_unref(out);
    GstBus *bus = gst_element_get_bus(pipeline);
    gst_element_set_state(pipeline, GST_STATE_PLAYING);
    GstMessage *msg = gst_bus_timed_pop_filtered(bus, 5 * GST_SECOND, GST_MESSAGE_ERROR | GST_MESSAGE_EOS);
    bool ok = msg && GST_MESSAGE_TYPE(msg) == GST_MESSAGE_EOS;
    if (msg) gst_message_unref(msg);
    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(bus);
    gst_object_unref(pipeline);
    return ok;
}

static const char *player_names[] = {"Blank.mp3", "Silence.wav", "Clip.mp4", "Queue.m3u8"};
static const char *player_order = "Silence.wav\nClip.mp4\nBlank.mp3\n";
static const char *player_specs[] = {
    "audiotestsrc wave=silence samplesperbuffer=4410 num-buffers=80 ! "
    "audio/x-raw,rate=44100,channels=1 ! audioconvert ! lamemp3enc ! filesink name=out",
    "audiotestsrc wave=silence samplesperbuffer=800 num-buffers=160 ! "
    "audio/x-raw,rate=8000,channels=1 ! audioconvert ! wavenc ! filesink name=out",
    "videotestsrc pattern=black num-buffers=120 ! "
    "video/x-raw,width=160,height=96,framerate=10/1,format=I420 ! jpegenc ! qtmux ! filesink name=out",
};

GSList *test_player_files(void) {
    if (!player_opens++) return NULL;
    GSList *files = NULL;
    for (unsigned i = 0; i < G_N_ELEMENTS(player_names); ++i) {
        char *path = g_build_filename(player_dir, player_names[i], NULL);
        if (i == 3)
            CHECK(g_file_set_contents(path, player_opens == 2 ? "../unselected.wav\n" : player_order, -1, NULL));
        else if (player_opens == 2) CHECK(generate_media(path, player_specs[i]));
        files = g_slist_append(files, path);
    }
    return files;
}

static void await_player(bool frame) {
    modern_idle(80);
    for (int i = 0; i < 100 && (!test_player_ready() || (frame && !test_player_picture())); ++i) modern_idle(20);
    if (!test_player_ready() || (frame && !test_player_picture()))
        g_printerr("Error loading %s: %s\n", gtk_label_get_text(GTK_LABEL(find(window, "title"))),
                   gtk_label_get_text(GTK_LABEL(find(window, "status"))));
    CHECK(test_player_ready() && (!frame || test_player_picture()));
}

static void playback_test(void) {
    text("title", "Silence");
    await_player(false);
    text("time", "0:00 / 0:16");
    GtkWidget *scale = find(window, "timeline"), *volume = find(window, "volume");
    CHECK(GTK_IS_RANGE(scale) && GTK_IS_RANGE(volume));
    if (!GTK_IS_RANGE(scale) || !GTK_IS_RANGE(volume) || !test_player_ready()) return;
    gtk_range_set_value(GTK_RANGE(volume), 30);
    text("percent", "30%");
    key(window, GDK_KEY_m, GDK_CONTROL_MASK);
    CHECK(named_widget(window, "Unmute"));
    gtk_range_set_value(GTK_RANGE(scale), 13);
    await_player(false);
    CHECK(test_player_position() >= 12.9 && test_player_position() < 13.1);
    tap("mark");
    tap("back10");
    await_player(false);
    text("time", "0:03 / 0:16");
    tap("go-to-mark");
    await_player(false);
    text("time", "0:13 / 0:16");
    key(window, GDK_KEY_k, GDK_CONTROL_MASK);
    await_player(false);
    CHECK(test_player_rate() == 1.25);
    key(window, GDK_KEY_K, GDK_CONTROL_MASK | GDK_SHIFT_MASK);
    await_player(false);
    CHECK(test_player_rate() == 1.0);
    key(window, GDK_KEY_0, 0);
    await_player(false);
    key(window, GDK_KEY_space, 0);
    modern_idle(150);
    text("status", "Now playing");
    tap("toggle");
    tap("save-playlist");
    CHECK(!g_strcmp0(player_saved, player_order));
    key(window, GDK_KEY_End, 0);
    modern_idle(40);
    CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == find(window, "play-2"));
    key(window, GDK_KEY_Up, 0);
    modern_idle(40);
    CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == find(window, "play-1"));
    GtkWidget *handle = find(window, "move-2");
    GtkGesture *drag = handle ? g_object_get_data(G_OBJECT(handle), "player-drag") : NULL;
    CHECK(drag);
    if (drag) {
        g_object_ref(drag);
        g_signal_emit_by_name(drag, "drag-end", 0., -240.);
        g_object_unref(drag);
    }
    tap("save-playlist");
    CHECK(!g_strcmp0(player_saved, "Blank.mp3\nSilence.wav\nClip.mp4\n"));
    key(window, GDK_KEY_z, GDK_CONTROL_MASK);
    tap("save-playlist");
    CHECK(!g_strcmp0(player_saved, player_order));
    tap("move-0");
    tap("down-0");
    tap("restore-order");
    tap("shuffle");
    tap("save-playlist");
    CHECK(!g_strcmp0(player_saved, "Silence.wav\nBlank.mp3\nClip.mp4\n"));
    tap("restore-order");
    key(window, GDK_KEY_Right, GDK_CONTROL_MASK);
    await_player(true);
    text("title", "Clip");
    CHECK(find(window, "video"));
    key(window, GDK_KEY_e, GDK_CONTROL_MASK);
    modern_idle(70);
    CHECK(!find(window, "queue"));
    GtkWidget *video = find(window, "video");
    CHECK(video && gtk_widget_get_allocated_height(video) > 230);
    key(window, GDK_KEY_Escape, 0);
    modern_idle(60);
    CHECK(find(window, "queue"));
    tap("play-2");
    await_player(false);
    text("title", "Blank");
    tap("stop-at-end");
    test_player_end();
    text("status", "Finished");
}

static void check_player(void) {
    modern_idle(80);
    CHECK(player_opens == 1 && named_widget(window, "Could not open your playlist"));
    player_dir = g_dir_make_tmp("exact-player-XXXXXX", NULL);
    CHECK(player_dir);
    if (!player_dir) return;
    key(window, GDK_KEY_o, GDK_CONTROL_MASK);
    modern_idle(50);
    CHECK(player_opens == 2 && named_widget(window, "Could not open your playlist"));
    key(window, GDK_KEY_o, GDK_CONTROL_MASK);
    modern_idle(100);
    CHECK(player_opens == 3 && find(window, "title"));
    if (find(window, "title")) playback_test();
    for (unsigned i = 0; i < G_N_ELEMENTS(player_names); ++i) {
        char *file = g_build_filename(player_dir, player_names[i], NULL);
        CHECK(!g_remove(file));
        g_free(file);
    }
    CHECK(!g_rmdir(player_dir));
    g_free(player_dir);
    g_free(player_saved);
}
