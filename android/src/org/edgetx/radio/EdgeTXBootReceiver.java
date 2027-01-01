/*
 * Copyright (C) EdgeTX
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 */

package org.edgetx.radio;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;

/** Starts the app with the radio. */
public class EdgeTXBootReceiver extends BroadcastReceiver {
    @Override
    public void onReceive(Context context, Intent intent) {
        context.startActivity(new Intent(context, EdgeTXActivity.class)
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
    }
}
