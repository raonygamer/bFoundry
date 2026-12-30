package dev.raony.brunner;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.os.IBinder;

// Owns the system's foreground indication. An explicit stop or process restart never reuses a grant.
public final class ProjectionService extends Service {
    private static final String CHANNEL = "screen_projection";
    private static final String STOP = "dev.raony.brunner.STOP_PROJECTION";
    private ProjectionRequest session;
    private int started;

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        started = startId;
        int id = intent == null ? 0 : intent.getIntExtra("request", 0);
        ProjectionRequest request = ProjectionRequest.active(id);
        if (intent == null || request == null || STOP.equals(intent.getAction())) {
            if (request != null && request == session) {
                request.close();
            }
            if (session == null) {
                stopSelf(startId);
            }
            return START_NOT_STICKY;
        }
        try {
            NotificationManager manager = getSystemService(NotificationManager.class);
            manager.createNotificationChannel(new NotificationChannel(CHANNEL, "Screen sharing", NotificationManager.IMPORTANCE_LOW));
            Intent stop = new Intent(this, ProjectionService.class).setAction(STOP).putExtra("request", id);
            PendingIntent action = PendingIntent.getService(this, id, stop, PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_ONE_SHOT);
            Notification notification = new Notification.Builder(this, CHANNEL)
                    .setSmallIcon(android.R.drawable.ic_menu_view)
                    .setContentTitle("bRunner is sharing your screen")
                    .setOngoing(true)
                    .setForegroundServiceBehavior(Notification.FOREGROUND_SERVICE_IMMEDIATE)
                    .addAction(new Notification.Action.Builder(null, "Stop sharing", action).build())
                    .build();
            startForeground(4351, notification, ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PROJECTION);
            session = request;
            if (!request.activate(this)) {
                finish(request);
            }
        } catch (RuntimeException failure) {
            request.fail();
            stopSelf(startId);
        }
        return START_NOT_STICKY;
    }

    void finish(ProjectionRequest request) {
        getMainExecutor().execute(() -> {
            if (session == request) {
                session = null;
                stopForeground(STOP_FOREGROUND_REMOVE);
                stopSelf(started);
            }
        });
    }

    @Override
    public void onDestroy() {
        ProjectionRequest active = session;
        session = null;
        if (active != null) {
            active.close();
        }
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }
}
