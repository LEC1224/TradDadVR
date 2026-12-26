/*
 * Copyright (C) 2012 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

package com.epicgames.unreal;

import android.app.Activity;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.media.AudioManager;
import java.util.concurrent.atomic.AtomicInteger;

// Project override for UE 5.9. Its native volumeChanged reads FAppTime,
// which is unavailable on the Android broadcast thread. See FrameVolume.cpp.
final class VolumeReceiver extends BroadcastReceiver {
    private static final String ACTION = "android.media.VOLUME_CHANGED_ACTION";
    private static final String STREAM = "android.media.EXTRA_VOLUME_STREAM_TYPE";
    private static final String VALUE = "android.media.EXTRA_VOLUME_STREAM_VALUE";
    private static final VolumeReceiver receiver = new VolumeReceiver();
    private static final AtomicInteger pending = new AtomicInteger(-1);
    private static boolean listening;

    public static native void volumeChanged(int volume);
    public static native void queueRefresh();

    public static void startReceiver(Activity activity) {
        Context context = activity.getApplicationContext();
        if (!listening) {
            context.registerReceiver(receiver, new IntentFilter(ACTION), Context.RECEIVER_EXPORTED);
            listening = true;
        }
        AudioManager audio = (AudioManager) context.getSystemService(Context.AUDIO_SERVICE);
        volumeChanged(audio.getStreamVolume(AudioManager.STREAM_MUSIC));
    }

    public static void stopReceiver(Activity activity) {
        if (!listening) return;
        activity.getApplicationContext().unregisterReceiver(receiver);
        listening = false;
        pending.set(-1);
    }

    // Called on Unreal's game thread. Lepton may report the speaker volume
    // from getStreamVolume while broadcasting a different headset level.
    public static void refresh() {
        int volume = pending.getAndSet(-1);
        if (listening && volume >= 0) volumeChanged(volume);
    }

    @Override public void onReceive(Context context, Intent intent) {
        if (!ACTION.equals(intent.getAction()) || intent.getIntExtra(STREAM, -1) != AudioManager.STREAM_MUSIC) return;
        int volume = intent.getIntExtra(VALUE, -1);
        if (volume >= 0 && pending.getAndSet(volume) == -1) queueRefresh();
    }
}
