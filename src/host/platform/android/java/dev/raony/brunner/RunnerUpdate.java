package dev.raony.brunner;

import android.app.Activity;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageInstaller;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.provider.Settings;
import android.util.Log;
import android.widget.Toast;

import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.file.Files;

// Receives only the explicit callbacks from our own package installation session.
public final class RunnerUpdate extends BroadcastReceiver {
    private static final String ACTION = "dev.raony.brunner.INSTALL_UPDATE";

    private static Intent permissionScreen(Context context) {
        return new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                Uri.fromParts("package", context.getPackageName(), null));
    }

    // Called only for UPDATE NOW. Checking the release never asks for permission.
    static boolean prepare(Activity activity) throws IOException {
        if (activity.getPackageManager().canRequestPackageInstalls()) {
            return true;
        }
        Intent intent = permissionScreen(activity);
        if (intent.resolveActivity(activity.getPackageManager()) == null) {
            throw new IOException("Android install settings unavailable");
        }
        activity.runOnUiThread(() -> {
            try {
                activity.startActivity(intent);
            } catch (RuntimeException error) {
                Log.w("bRunner", "Cannot open installation settings", error);
            }
        });
        return false;
    }

    // The native transfer has verified the release digest. Android verifies the
    // signature and asks the player for confirmation before replacing this app.
    static void install(Activity activity, String path) throws IOException, PackageManager.NameNotFoundException {
        File apk = new File(path).getCanonicalFile();
        File staging = new File(activity.getCacheDir(), ".brunner-update").getCanonicalFile();
        if (!staging.equals(apk.getParentFile()) || !apk.isFile()) {
            throw new IOException("Unexpected update path");
        }
        PackageManager manager = activity.getPackageManager();
        PackageInfo next = manager.getPackageArchiveInfo(apk.getPath(), 0);
        String name = activity.getPackageName();
        PackageInfo installed = manager.getPackageInfo(name, 0);
        if (next == null || !name.equals(next.packageName) || next.getLongVersionCode() <= installed.getLongVersionCode()
                || !apk.getName().equals("bRunner-" + next.versionName + "-android-aarch64.apk")) {
            throw new IOException("Unexpected Android package or version");
        }
        PackageInstaller installer = manager.getPackageInstaller();
        PackageInstaller.SessionParams params = new PackageInstaller.SessionParams(
                PackageInstaller.SessionParams.MODE_FULL_INSTALL);
        params.setAppPackageName(name);
        params.setSize(apk.length());
        params.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_REQUIRED);
        int id = installer.createSession(params);
        boolean submitted = false;
        try (PackageInstaller.Session session = installer.openSession(id)) {
            try (InputStream input = Files.newInputStream(apk.toPath());
                 OutputStream output = session.openWrite("base.apk", 0, apk.length())) {
                byte[] chunk = new byte[128 * 1024];
                for (int count; (count = input.read(chunk)) != -1;) {
                    output.write(chunk, 0, count);
                }
                session.fsync(output);
            }
            Intent result = new Intent(activity, RunnerUpdate.class).setAction(ACTION);
            // Android 15 requires a mutable status receiver so PackageInstaller
            // can supply EXTRA_STATUS and the system's confirmation intent.
            PendingIntent callback = PendingIntent.getBroadcast(activity, id, result,
                    PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_MUTABLE);
            session.commit(callback.getIntentSender());
            submitted = true;
        } finally {
            if (!submitted) {
                installer.abandonSession(id);
            }
        }
    }

    @Override
    public void onReceive(Context context, Intent intent) {
        if (!ACTION.equals(intent.getAction())) {
            return;
        }
        int status = intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
        if (status == PackageInstaller.STATUS_PENDING_USER_ACTION) {
            Intent confirmation = intent.getParcelableExtra(Intent.EXTRA_INTENT);
            if (confirmation != null) {
                try {
                    context.startActivity(confirmation.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
                    return;
                } catch (RuntimeException error) {
                    Log.w("bRunner", "Cannot open installation confirmation", error);
                }
            }
        }
        if (status != PackageInstaller.STATUS_SUCCESS && status != PackageInstaller.STATUS_FAILURE_ABORTED) {
            Log.w("bRunner", "Update failed: " + intent.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE));
            Toast.makeText(context, "Could not install bRunner update", Toast.LENGTH_LONG).show();
        }
    }
}
