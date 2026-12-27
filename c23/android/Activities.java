package dev.exact.c23;

import android.app.Activity;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.service.notification.StatusBarNotification;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.UUID;

import static android.Manifest.permission.POST_NOTIFICATIONS;
import static android.content.pm.PackageManager.PERMISSION_GRANTED;
import static dev.exact.c23.Native.decode;

// The Contract maps "departure" to an Android ongoing notification.
// Follow the original reader's grouping, confirmation and dismissal rules.
final class Activities {
    static final int REQUEST = 0x455b;
    static final int ID = 0x61637476;
    private static final int SUMMARY = ID + 1;
    private static final long KEEP = 4 * 60 * 60 * 1000L;
    private static final String CHANNEL = "exact.activities";
    private static final String KIND = "dev.exact.activity.kind";
    private static final String STARTED = "dev.exact.activity.started";
    private static final String ENDED = "dev.exact.activity.ended";
    private static final String POST = "dev.exact.activity.post";
    private static final String SAVED = "exact.activity.";
    private final Activity activity;
    private final Runnable refresh;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final NotificationManager manager;
    private final Runnable expire = this::reconcile;
    private String current;
    private long mark;
    private int tries;
    private boolean asking, resumed;

    Activities(Activity activity, Runnable refresh, Bundle saved) {
        this.activity = activity;
        this.refresh = refresh;
        manager = activity.getSystemService(NotificationManager.class);
        Native.clock();
        Native.activityEnable(System.currentTimeMillis() - Native.nowMs());
        if (saved != null && Native.activityToken() > 0) {
            asking = saved.getBoolean(SAVED + "asking");
            current = saved.getString(SAVED + "id");
            mark = saved.getLong(POST);
        }
    }

    void save(Bundle state) {
        state.putBoolean(SAVED + "asking", asking);
        state.putString(SAVED + "id", current);
        state.putLong(POST, mark);
    }

    void resume() {
        resumed = true;
        if (current != null) settle();
        else if (asking) answered();
        else {
            reconcile();
            sync();
        }
    }

    void pause() {
        resumed = false;
        main.removeCallbacksAndMessages(null);
    }

    void destroy() { pause(); }

    void answered() {
        asking = false;
        sync();
    }

    private void cancel(String id) {
        manager.cancel(id, SUMMARY);
        manager.cancel(id, ID);
    }

    private Notification find(String id) {
        for (StatusBarNotification item : manager.getActiveNotifications()) {
            if (item.getId() == ID && id.equals(item.getTag())) return item.getNotification();
        }
        return null;
    }

    // Rebuild the list from the notification shade after an Activity or
    // process restart, or after a user dismisses one of its entries.
    void reconcile() {
        if (!resumed || manager == null || Native.activityReset() == 0) return;
        var shown = new ArrayList<StatusBarNotification>();
        var groups = new ArrayList<String>();
        long now = System.currentTimeMillis(), deadline = Long.MAX_VALUE;
        for (StatusBarNotification item : manager.getActiveNotifications()) {
            String tag = item.getTag();
            if (tag == null) continue;
            if (item.getId() == SUMMARY && tag.equals(item.getNotification().getGroup())) groups.add(tag);
            if (item.getId() != ID) continue;
            Bundle extras = item.getNotification().extras;
            if (!"departure".equals(extras.getString(KIND))) continue;
            long end = extras.getLong(ENDED);
            if (end > 0 && end <= now) {
                cancel(tag);
                continue;
            }
            if (end > 0) deadline = Math.min(deadline, end);
            shown.add(item);
        }
        shown.sort(Comparator.comparingLong(item -> item.getNotification().extras.getLong(STARTED)));
        for (StatusBarNotification item : shown) {
            groups.remove(item.getTag());
            boolean ended = item.getNotification().extras.getLong(ENDED) > 0;
            Native.activityRestore(item.getTag(), ended ? 1 : 0, 0);
        }
        for (String id : groups) manager.cancel(id, SUMMARY);
        main.removeCallbacks(expire);
        if (deadline != Long.MAX_VALUE) main.postDelayed(expire, deadline - now + 1);
        refresh.run();
    }

    private void reply(String id) {
        int token = Native.activityToken();
        current = null;
        tries = 0;
        if (Native.activityAck(token, id, 0) != 0) {
            if (manager == null) refresh.run();
            else reconcile();
        }
    }

    private void settle() {
        if (!resumed || current == null) return;
        Notification posted = find(current);
        boolean remove = Native.activityOp() == 3;
        if (remove ? posted == null : posted != null && posted.extras.getLong(POST) == mark) {
            reply(current);
        } else if (++tries <= 40) {
            main.postDelayed(this::settle, 25);
        } else {
            if (Native.activityOp() == 1) cancel(current);
            reply("");
        }
    }

    void sync() {
        if (!resumed || asking || current != null || Native.activityToken() <= 0) return;
        int op = Native.activityOp();
        if (manager == null || !"departure".equals(decode(Native.activityKind()))) {
            reply("");
            return;
        }
        if (op == 1 && Build.VERSION.SDK_INT >= 33 &&
                activity.checkSelfPermission(POST_NOTIFICATIONS) != PERMISSION_GRANTED) {
            var history = activity.getSharedPreferences(CHANNEL, Context.MODE_PRIVATE);
            if (history.getBoolean("asked", false)) {
                reply("");
                return;
            }
            asking = true;
            history.edit().putBoolean("asked", true).apply();
            activity.requestPermissions(new String[]{POST_NOTIFICATIONS}, REQUEST);
            return;
        }
        try {
            if (manager.getNotificationChannel(CHANNEL) == null)
                manager.createNotificationChannel(new NotificationChannel(CHANNEL, "Activities",
                        NotificationManager.IMPORTANCE_DEFAULT));
            if (op != 3 && (!manager.areNotificationsEnabled()
                    || manager.getNotificationChannel(CHANNEL).getImportance() == NotificationManager.IMPORTANCE_NONE)) {
                reply("");
                return;
            }
            String id = op == 1 ? UUID.randomUUID().toString() : decode(Native.activityId());
            Notification prior = op == 1 ? null : find(id);
            if (op != 1 && (prior == null || prior.extras.getLong(ENDED) != 0)) {
                reply("");
                return;
            }
            current = id;
            if (op == 3) cancel(id);
            else post(id, prior, op == 4);
            settle();
        } catch (SecurityException | IllegalArgumentException e) {
            reply("");
        }
    }

    private Notification.Builder base(String id, String title, boolean kept) {
        PendingIntent tap = PendingIntent.getActivity(activity, 0, new Intent(activity, Main.class),
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
        var builder = new Notification.Builder(activity, CHANNEL)
                .setSmallIcon(android.R.drawable.ic_dialog_info)
                .setContentTitle(title).setContentIntent(tap).setGroup(id).setOngoing(!kept);
        if (kept) builder.setTimeoutAfter(KEEP);
        return builder;
    }

    private void post(String id, Notification prior, boolean kept) {
        long now = System.currentTimeMillis();
        Bundle data = new Bundle();
        data.putString(KIND, decode(Native.activityKind()));
        data.putLong(STARTED, prior == null ? now : prior.extras.getLong(STARTED));
        if (kept) data.putLong(ENDED, now + KEEP);
        mark = prior == null ? now : Math.max(now, prior.extras.getLong(POST) + 1);
        data.putLong(POST, mark);
        String title = decode(Native.activityTitle()), detail = decode(Native.activityDetail());
        String alert = decode(Native.activityAlert());
        double progress = Native.activityProgress();
        long when = (long) Native.activityTime();
        Notification.Builder builder = base(id, title, kept).setOnlyAlertOnce(alert.isEmpty()).addExtras(data);
        if (!detail.isEmpty()) {
            builder.setContentText(detail);
            if (progress < 0) builder.setStyle(new Notification.BigTextStyle().bigText(detail));
        }
        if (!alert.isEmpty()) builder.setTicker(alert);
        if (when >= 0) builder.setWhen(when).setShowWhen(true).setUsesChronometer(!kept && when <= now);
        if (progress >= 0) builder.setCategory(Notification.CATEGORY_PROGRESS)
                .setProgress(100, (int) Math.round(100 * Math.min(progress, 1)), false);
        manager.notify(id, ID, builder.build());
        if (prior == null || kept) {
            Notification summary = base(id, title, kept).setGroupSummary(true)
                    .setGroupAlertBehavior(Notification.GROUP_ALERT_CHILDREN).build();
            manager.notify(id, SUMMARY, summary);
        }
    }
}
