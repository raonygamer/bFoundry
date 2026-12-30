package dev.raony.brunner;

import android.Manifest;
import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.hardware.display.DisplayManager;
import android.hardware.display.VirtualDisplay;
import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioPlaybackCaptureConfiguration;
import android.media.AudioRecord;
import android.media.projection.MediaProjection;
import android.media.projection.MediaProjectionManager;
import android.os.Handler;
import android.os.Looper;
import android.view.Surface;

import java.nio.ByteBuffer;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicReference;

// One foreground grant per explicit picker invocation. No token or capture source survives process death.
final class ProjectionRequest {
    private static final int WAITING = 0;
    private static final int VIDEO = 1;
    private static final int PLAYBACK = 2;
    private static final int CLOSED = 3;
    private static final int FAILED = 4;
    private static final AtomicReference<ProjectionRequest> current = new AtomicReference<>();
    private static final AtomicInteger serial = new AtomicInteger();

    private final Activity owner;
    private final int id = serial.incrementAndGet();
    private final int code = 0x6000 | (id & 0xfff);
    private volatile int state = WAITING;
    private boolean playback;
    private boolean awaitingPermission;
    private volatile boolean picking;
    private Intent grant;
    private ProjectionService service;
    private MediaProjection projection;
    private VirtualDisplay display;
    private AudioRecord audio;

    private ProjectionRequest(Activity activity, boolean includeAudio) {
        owner = activity;
        playback = includeAudio;
    }

    static ProjectionRequest open(Activity activity, boolean includeAudio) {
        ProjectionRequest request = new ProjectionRequest(activity, includeAudio);
        if (!current.compareAndSet(null, request)) {
            return null;
        }
        try {
            activity.runOnUiThread(request::begin);
            return request;
        } catch (RuntimeException unavailable) {
            request.close();
            return null;
        }
    }

    static ProjectionRequest active(int id) {
        ProjectionRequest request = current.get();
        return request != null && request.id == id ? request : null;
    }

    static void destroy(Activity activity) {
        ProjectionRequest request = current.get();
        if (request != null && request.owner == activity) {
            request.close();
        }
    }

    private synchronized void begin() {
        if (state != WAITING || owner.isDestroyed() || owner.isFinishing()) {
            close();
            return;
        }
        try {
            if (playback && owner.checkSelfPermission(Manifest.permission.RECORD_AUDIO) != PackageManager.PERMISSION_GRANTED) {
                awaitingPermission = true;
                owner.requestPermissions(new String[] {Manifest.permission.RECORD_AUDIO}, code);
            } else {
                pick();
            }
        } catch (RuntimeException error) {
            fail();
        }
    }

    static boolean permission(Activity activity, int code, int[] results) {
        ProjectionRequest request = current.get();
        if (request == null || request.code != code || request.owner != activity || !request.awaitingPermission) {
            return false;
        }
        synchronized (request) {
            request.awaitingPermission = false;
            request.playback = results.length > 0 && results[0] == PackageManager.PERMISSION_GRANTED;
            request.pick();
        }
        return true;
    }

    private synchronized void pick() {
        if (state != WAITING) {
            return;
        }
        try {
            MediaProjectionManager manager = owner.getSystemService(MediaProjectionManager.class);
            picking = true;
            owner.startActivityForResult(manager.createScreenCaptureIntent(), code);
        } catch (RuntimeException error) {
            fail();
        }
    }

    static boolean result(Activity activity, int code, int result, Intent data) {
        ProjectionRequest request = current.get();
        if (request == null || request.code != code || request.owner != activity || !request.picking) {
            return false;
        }
        request.picking = false;
        if (result == Activity.RESULT_OK && data != null) {
            request.authorize(data);
        } else {
            request.close();
        }
        return true;
    }

    private synchronized void authorize(Intent data) {
        if (state != WAITING) {
            return;
        }
        grant = data;
        try {
            owner.startForegroundService(new Intent(owner, ProjectionService.class).putExtra("request", id));
        } catch (RuntimeException error) {
            fail();
        }
    }

    synchronized boolean activate(ProjectionService host) {
        if (state != WAITING || grant == null) {
            return false;
        }
        // The foreground service is running before the single-use result is redeemed.
        service = host;
        Intent token = grant;
        grant = null;
        try {
            MediaProjectionManager manager = owner.getSystemService(MediaProjectionManager.class);
            projection = manager.getMediaProjection(Activity.RESULT_OK, token);
            projection.registerCallback(new MediaProjection.Callback() {
                @Override
                public void onStop() {
                    close();
                }
            }, new Handler(Looper.getMainLooper()));
            state = playback ? PLAYBACK : VIDEO;
            return true;
        } catch (RuntimeException error) {
            fail();
            return false;
        }
    }

    // Called from the native capture worker. Null detaches the encoder while retaining the current grant.
    public synchronized boolean setSurface(Surface target, int width, int height) {
        if (projection == null) {
            return false;
        }
        if (display != null) {
            display.setSurface(target);
        } else if (target != null) {
            display = projection.createVirtualDisplay("bRunner", width, height, owner.getResources().getConfiguration().densityDpi,
                    DisplayManager.VIRTUAL_DISPLAY_FLAG_AUTO_MIRROR, target, null, null);
            return display != null;
        }
        return true;
    }

    // Monitor only playback that Android permits for this grant. No microphone fallback.
    public synchronized boolean setPlayback(boolean enabled) {
        if (!enabled) {
            if (audio != null) {
                try {
                    audio.release();
                } catch (RuntimeException revoked) {
                    // The system can have withdrawn the grant before the callback.
                }
                audio = null;
            }
            return true;
        }
        if (state != PLAYBACK || audio != null) {
            return audio != null;
        }
        try {
            AudioPlaybackCaptureConfiguration scope = new AudioPlaybackCaptureConfiguration.Builder(projection)
                    .addMatchingUsage(AudioAttributes.USAGE_GAME)
                    .addMatchingUsage(AudioAttributes.USAGE_MEDIA)
                    .addMatchingUsage(AudioAttributes.USAGE_UNKNOWN).build();
            AudioFormat format = new AudioFormat.Builder().setSampleRate(48000)
                    .setChannelMask(AudioFormat.CHANNEL_IN_STEREO).setEncoding(AudioFormat.ENCODING_PCM_16BIT).build();
            int minimum = AudioRecord.getMinBufferSize(48000, AudioFormat.CHANNEL_IN_STEREO, AudioFormat.ENCODING_PCM_16BIT);
            audio = new AudioRecord.Builder().setAudioFormat(format).setAudioPlaybackCaptureConfig(scope)
                    .setBufferSizeInBytes(Math.max(19200, minimum)).build();
            audio.startRecording();
            if (audio.getRecordingState() == AudioRecord.RECORDSTATE_RECORDING) {
                return true;
            }
        } catch (RuntimeException unavailable) {
            // An unavailable playback source does not end an authorized screen share.
        }
        setPlayback(false);
        return false;
    }

    public synchronized int readPlayback(ByteBuffer target) {
        return audio == null ? 0 : audio.read(target, target.capacity(), AudioRecord.READ_NON_BLOCKING);
    }

    public int getState() {
        return state;
    }

    public synchronized void close() {
        if (state >= CLOSED) {
            return;
        }
        state = CLOSED;
        grant = null;
        if (picking && !owner.isDestroyed()) {
            picking = false;
            owner.runOnUiThread(() -> {
                if (!owner.isDestroyed()) {
                    owner.finishActivity(code);
                }
            });
        }
        setPlayback(false);
        if (display != null) {
            try {
                display.release();
            } catch (RuntimeException revoked) {
                // Continue releasing the grant and its persistent notification.
            }
            display = null;
        }
        if (projection != null) {
            try {
                projection.stop();
            } catch (RuntimeException revoked) {
                // The platform may already have stopped projection.
            }
            projection = null;
        }
        if (service != null) {
            service.finish(this);
            service = null;
        }
        current.compareAndSet(this, null);
    }

    synchronized void fail() {
        close();
        state = FAILED;
    }
}
