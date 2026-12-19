package com.ozora.ozoramail;

import android.Manifest;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.os.Build;
import android.widget.RemoteViews;

/** Posts the "new mail" system notification. Called from the native mail workers through OzoraMailActivity.notifyMail(). */
final class MailNotifier {
    static final String CHANNEL_MAIL = "mail";
    static final String CHANNEL_WATCH = "watch";

    private MailNotifier() {}

    static void ensureChannels(Context c) {
        NotificationManager nm = (NotificationManager) c.getSystemService(Context.NOTIFICATION_SERVICE);
        if (nm == null) return;
        if (nm.getNotificationChannel(CHANNEL_MAIL) == null) {
            NotificationChannel ch = new NotificationChannel(CHANNEL_MAIL, "New mail", NotificationManager.IMPORTANCE_HIGH);
            ch.setDescription("A message arrived in one of your Ozora mailboxes");
            nm.createNotificationChannel(ch);
        }
        if (nm.getNotificationChannel(CHANNEL_WATCH) == null) {
            NotificationChannel ch = new NotificationChannel(CHANNEL_WATCH, "Watching for mail", NotificationManager.IMPORTANCE_LOW);
            ch.setDescription("Shown while Ozora Mail keeps running in the background to check for new mail");
            ch.setShowBadge(false);
            nm.createNotificationChannel(ch);
        }
    }

    static PendingIntent openApp(Context c) {
        Intent i = c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());
        if (i == null) i = new Intent();
        i.addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP | Intent.FLAG_ACTIVITY_CLEAR_TOP);
        return PendingIntent.getActivity(c, 0, i, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
    }

    /** Gives a notification the app's menu look: one picture drawn by NotificationCard. Falls back to the plain text if drawing fails. */
    static Notification.Builder styled(Notification.Builder b, Context c, String label, String sender, String subject) {
        try {
            RemoteViews rv = new RemoteViews(c.getPackageName(), R.layout.notification_card);
            rv.setImageViewBitmap(R.id.card, NotificationCard.render(c, label, sender, subject));
            b.setCustomContentView(rv).setStyle(new Notification.DecoratedCustomViewStyle());
        } catch (Throwable t) {
            b.setStyle(new Notification.BigTextStyle().bigText(subject));
        }
        return b;
    }

    /** label: "NEW MAIL" / "3 NEW MAILS"; sender and subject are the two text lines (also the plain title / text for accessibility). */
    static void post(Context c, String label, String sender, String subject, int id) {
        if (Build.VERSION.SDK_INT >= 33 && c.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED) return;
        NotificationManager nm = (NotificationManager) c.getSystemService(Context.NOTIFICATION_SERVICE);
        if (nm == null) return;
        ensureChannels(c);
        Notification.Builder b = new Notification.Builder(c, CHANNEL_MAIL)
                .setSmallIcon(R.drawable.ic_stat_mail)
                .setContentTitle(sender)
                .setContentText(subject)
                .setContentIntent(openApp(c))
                .setAutoCancel(true)
                .setCategory(Notification.CATEGORY_EMAIL)
                .setColor(0xFF2F6FD6);
        nm.notify(id, styled(b, c, label, sender, subject).build());
    }
}
