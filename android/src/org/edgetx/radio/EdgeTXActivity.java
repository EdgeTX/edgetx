/*
 * Copyright (C) EdgeTX
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 */

package org.edgetx.radio;

import android.Manifest;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.PackageManager;
import android.os.Bundle;
import android.os.Process;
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
