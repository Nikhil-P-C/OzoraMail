package com.ozora.ozoramail;

import android.app.Notification;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.os.Build;
import android.os.IBinder;

/**
 * "Watching for new mail". A foreground service that owns the native mail watcher (see core/Watcher.cpp): it reads the saved
 * accounts, listens to each Inbox (IMAP IDLE push, polling only as a fallback) and posts a notification through MailNotifier. It runs with or without the app's
 * screen, so mail is noticed after the app has been swiped away. Android requires the visible "watching" notification.
 */
public class MailService extends Service {
    private static final int ID = 7001;

    static {
        System.loadLibrary("SDL3");
        System.loadLibrary("main");
    }

    private static native void nativeStart(Context ctx, String filesDir);
    private static native void nativeStop();

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        MailNotifier.ensureChannels(this);
        Notification.Builder nb = new Notification.Builder(this, MailNotifier.CHANNEL_WATCH)
                .setSmallIcon(R.drawable.ic_stat_mail)
                .setContentTitle("Ozora Mail")
                .setContentText("Watching for new mail")
                .setContentIntent(MailNotifier.openApp(this))
                .setOngoing(true)
                .setCategory(Notification.CATEGORY_SERVICE)
                .setColor(0xFF2F6FD6);
        Notification n = MailNotifier.styled(nb, this, "OZORA MAIL", "WATCHING FOR NEW MAIL", "Listening for new mail").build();
        if (Build.VERSION.SDK_INT >= 34) startForeground(ID, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE);
        else startForeground(ID, n);
        nativeStart(getApplicationContext(), getFilesDir().getAbsolutePath());   // also re-reads the accounts when the app changed them
        return START_STICKY;                                                      // the system restarts it if the process is killed
    }

    @Override
    public void onDestroy() {
        nativeStop();
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) { return null; }
}
