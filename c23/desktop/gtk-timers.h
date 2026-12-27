// Start tasks after the first paint and rearm keyed deadlines on refresh.
static guint *delays;
#ifdef EX_MODERN_HOST
static int *timer_versions;
#endif

#ifdef EX_SENTRY_HOST
#include "gtk-sentry.h"
#endif

#ifdef EX_CALTRAIN_HOST
static gint64 train_epoch;
#endif

static gboolean fire_timer(gpointer data) {
#ifdef EX_CALTRAIN_HOST
    ex_set_time((g_get_monotonic_time() - train_epoch) / 1000);
#endif
#ifdef EX_SENTRY_HOST
    report_elapsed();
#endif
    int j = GPOINTER_TO_INT(data);
#ifdef EX_FLOW_HOST
    page_time();
#endif
#ifdef EX_VIDEO_HOST
    mark_time();
#endif
    int delay = ex_timer_delay(j);
    if (ex_timer_fire(j)) {
#ifdef EX_FLOW_HOST
        flow_tick();
#else
        refresh();
#endif
        // refresh() can cancel this deadline or arm the next one under a new key.
        if (g_source_is_destroyed(g_main_current_source())) return G_SOURCE_REMOVE;
        if (delay > 0 && ex_timer_delay(j) == delay) return G_SOURCE_CONTINUE;
    }
    delays[j] = 0;
    return G_SOURCE_REMOVE;
}

static void after_paint(GdkFrameClock *clock, gpointer data) {
    (void)clock;
    (void)data;
    for (int j = 0; j < ex_timer_count(); ++j) {
        int ms = ex_timer_delay(j);
#ifdef EX_MODERN_HOST
        int version = ex_timer_token(j);
        if (version != timer_versions[j]) {
            timer_versions[j] = version;
            if (delays[j]) g_source_remove(delays[j]);
            delays[j] = 0;
        }
#endif
        if (ms > 0 && !delays[j]) {
#ifdef EX_FLOW_HOST
            // Yield to GTK painting and resize while typography is changing.
            delays[j] = g_timeout_add_full(G_PRIORITY_DEFAULT_IDLE, ms, fire_timer, GINT_TO_POINTER(j), NULL);
#else
            delays[j] = g_timeout_add(ms, fire_timer, GINT_TO_POINTER(j));
#endif
        }
        if (ms <= 0 && delays[j]) {
            g_source_remove(delays[j]);
            delays[j] = 0;
        }
    }
}

static void start_timers(GtkWidget *window) {
    if (!ex_timer_count()) return;
    delays = g_new0(guint, ex_timer_count());
#ifdef EX_MODERN_HOST
    timer_versions = g_new0(int, ex_timer_count());
#endif
    GdkFrameClock *clock = gtk_widget_get_frame_clock(window);
    g_signal_connect_object(clock, "after-paint", G_CALLBACK(after_paint), window, 0);
}

static void stop_timers(void) {
    for (int j = 0; j < ex_timer_count(); ++j)
        if (delays[j]) g_source_remove(delays[j]);
#ifdef EX_MODERN_HOST
    g_clear_pointer(&timer_versions, g_free);
#endif
    g_free(delays);
    delays = NULL;
}
#if defined(EX_MODERN_HOST) && defined(EX_GTK_TEST)
guint active_timeout(int i) { return delays && i >= 0 && i < ex_timer_count() ? delays[i] : 0; }
#endif
