/*
 * Copyright (C) EdgeTX
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 */

package org.edgetx.radio;

import android.Manifest;
import android.content.BroadcastReceiver;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Bundle;
import android.os.Process;
import android.provider.Settings;
import android.util.Log;

import org.libsdl.app.SDLActivity;

/**
 * EdgeTX UI host: SDL loads libmain.so (the EdgeTX native SDL target,
 * radio/src/targets/simu) and runs its SDL_main().
 */
public class EdgeTXActivity extends SDLActivity {
    private static final String TAG = "EdgeTX";
    private static final int SHUTDOWN_WAIT_MS = 8000;  // Android waits 10 s

    private volatile boolean shuttingDown = false;

    private final BroadcastReceiver shutdownReceiver = new BroadcastReceiver() {
        @Override
        public void onReceive(Context context, Intent intent) {
            Log.i(TAG, "shutdown");
            // SDL sets its field to null when the thread ends
            Thread thread = mSDLThread;
            if (thread == null) return;
            shuttingDown = true;
            nativeSendQuit();
            try {
                thread.join(SHUTDOWN_WAIT_MS);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
            }
            Log.i(TAG, thread.isAlive() ? "not ended in time" : "ended");
        }
    };

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        registerReceiver(shutdownReceiver, new IntentFilter(Intent.ACTION_SHUTDOWN));
        startForegroundService(new Intent(this, EdgeTXService.class));
    }

    private static final String[] STORAGE_PERMISSIONS = {
        Manifest.permission.READ_EXTERNAL_STORAGE,
        Manifest.permission.WRITE_EXTERNAL_STORAGE };

    /** The native code calls it. Android can give one without the other */
    public boolean hasStoragePermission() {
        for (String permission : STORAGE_PERMISSIONS)
            if (checkSelfPermission(permission) != PackageManager.PERMISSION_GRANTED)
                return false;
        return true;
    }

    /**
     * The native code calls it. It does not wait for the answer, because
     * onDestroy() waits for the thread that calls it. Always true.
     */
    public boolean askStoragePermission() {
        runOnUiThread(() -> requestPermissions(STORAGE_PERMISSIONS, 1));
        return true;
    }

    /** SDL calls it at the end of its thread */
    @Override
    public void finish() {
        if (!shuttingDown) super.finish();
    }

    // The native code calls these three (android_host.cpp), in its own threads

    /** Installed, and neither stopped nor disabled */
    public boolean isAppActive(String name) {
        try {
            ApplicationInfo info = getPackageManager().getApplicationInfo(name, 0);
            return info.enabled && (info.flags & ApplicationInfo.FLAG_STOPPED) == 0;
        } catch (PackageManager.NameNotFoundException e) {
            return false;
        }
    }

    public boolean openAppSettings(String name) {
        try {
            startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                Uri.fromParts("package", name, null)));
            return true;
        } catch (RuntimeException e) {  // it would end the native code
            Log.w(TAG, "settings of " + name, e);
            return false;
        }
    }

    public boolean startWithRadio(boolean on) {
        ComponentName receiver = new ComponentName(this, EdgeTXBootReceiver.class);
        PackageManager manager = getPackageManager();
        try {
            manager.setComponentEnabledSetting(receiver,
                on ? PackageManager.COMPONENT_ENABLED_STATE_ENABLED
                    : PackageManager.COMPONENT_ENABLED_STATE_DISABLED,
                PackageManager.DONT_KILL_APP);
            return true;
        } catch (RuntimeException e) {
            Log.w(TAG, "start with the radio", e);
            return false;
        }
    }

    @Override
    protected void onDestroy() {
        unregisterReceiver(shutdownReceiver);
        super.onDestroy();  // waits for the end of the SDL thread
        stopService(new Intent(this, EdgeTXService.class));
        // The native code has used static data now: the next start needs a new
        // process
        Process.killProcess(Process.myPid());
    }
}
