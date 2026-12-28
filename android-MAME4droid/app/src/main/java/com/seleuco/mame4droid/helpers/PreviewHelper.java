/*
 * This file is part of MAME4droid.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
package com.seleuco.mame4droid.helpers;

import android.app.ActivityManager;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.os.IBinder;
import android.os.SystemClock;
import android.util.Log;

import com.seleuco.mame4droid.MAME4droid;
import com.seleuco.mame4droid.PreviewService;

/**
 * Keeps the preview process around while the list of games can use it.
 */
public class PreviewHelper implements ServiceConnection {

	private static final long LINGER = 8000;	// ms after it was wanted last
	private static final long LEAVE = 500;		// ms after a game was started: that needs the memory more
	private static final long RETRY = 1000;		// ms between attempts
	private static final long LEAST_MEMORY = 2500L << 20;

	private final MAME4droid mm;
	private final boolean possible;

	// written by the UI thread, read by the emulator's for every frame
	private volatile boolean bound = false;
	private volatile boolean paused = false;
	private volatile boolean pending = false;
	private long lastWanted = 0;
	private long lastAttempt = 0;

	public PreviewHelper(MAME4droid mm) {
		this.mm = mm;
		boolean enough = false;
		try {
			ActivityManager manager = (ActivityManager) mm.getSystemService(Context.ACTIVITY_SERVICE);
			ActivityManager.MemoryInfo info = new ActivityManager.MemoryInfo();
			manager.getMemoryInfo(info);
			enough = !manager.isLowRamDevice() && info.totalMem >= LEAST_MEMORY;
		} catch (Exception e) {
			// then it does without
		}
		possible = enough;
	}

	/** Is there enough memory for a second emulator? */
	public boolean isPossible() {
		return possible;
	}

	/** Called for every frame by the emulator. */
	public void update(boolean wanted, boolean inMenu) {
		if (!possible || pending)
			return;
		long now = SystemClock.elapsedRealtime();
		if (wanted)
			lastWanted = now;
		if (wanted && !bound && !paused && now - lastAttempt > RETRY) {
			lastAttempt = now;
			pending = true;
			mm.runOnUiThread(this::bind);
		} else if (!wanted && bound && now - lastWanted > (inMenu ? LINGER : LEAVE)) {
			pending = true;
			mm.runOnUiThread(this::unbind);
		}
	}

	public void pause() {
		paused = true;
		unbind();
	}

	public void resume() {
		paused = false;
	}

	private void bind() {
		if (!bound && !paused) {
			try {
				PreviewService.configure(mm);
				bound = mm.bindService(new Intent(mm, PreviewService.class), this, Context.BIND_AUTO_CREATE);
			} catch (Exception e) {
				Log.w("PreviewHelper", "No preview", e);
			}
			if (!bound)
				release();
		}
		pending = false;
	}

	private void unbind() {
		if (bound) {
			bound = false;
			release();
		}
		pending = false;
	}

	private void release() {
		try {
			mm.unbindService(this);
		} catch (IllegalArgumentException e) {
			// it wasn't there
		}
	}

	@Override
	public void onServiceConnected(ComponentName name, IBinder service) {
	}

	@Override
	public void onServiceDisconnected(ComponentName name) {
		// it has crashed, or was stopped as it didn't answer: bind again when it's
		// wanted, that is faster than the system would restart it
		unbind();
	}

	@Override
	public void onBindingDied(ComponentName name) {
		unbind();
	}
}
