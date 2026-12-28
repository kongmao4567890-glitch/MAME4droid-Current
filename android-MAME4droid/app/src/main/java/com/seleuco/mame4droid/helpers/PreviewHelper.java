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
import android.app.Service;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.os.IBinder;
import android.os.PowerManager;
import android.os.SystemClock;
import android.util.Log;

import com.seleuco.mame4droid.MAME4droid;
import com.seleuco.mame4droid.PicturesService;
import com.seleuco.mame4droid.PreviewService;

/**
 * Keeps the services for previews running while the list wants them: one shows
 * the selected game, the other makes pictures of the ones around it.
 */
public class PreviewHelper {

	private static final int SHOW = 1;			// what the list wants, see Emulator.PREVIEW_WANTED
	private static final int MAKE_PICTURES = 2;

	private static final long LINGER = 8000;	// ms after it was wanted last
	private static final long LEAVE = 500;		// ms after a game was started: that needs the memory more
	private static final long RETRY = 1000;		// ms between attempts
	private static final long RETRY_BUSY = 15000;	// the same if the phone had better rest
	private static final long LEAST_MEMORY = 2500L << 20;
	private static final long LEAST_MEMORY_PICTURES = 5000L << 20;

	private final MAME4droid mm;
	private final Line show;
	private final Line pictures;

	// written by the UI thread, read by the emulator's for every frame
	private volatile boolean paused = false;

	public PreviewHelper(MAME4droid mm) {
		this.mm = mm;
		long memory = 0;
		try {
			ActivityManager manager = (ActivityManager) mm.getSystemService(Context.ACTIVITY_SERVICE);
			ActivityManager.MemoryInfo info = new ActivityManager.MemoryInfo();
			manager.getMemoryInfo(info);
			if (!manager.isLowRamDevice())
				memory = info.totalMem;
		} catch (Exception e) {
			// then it does without
		}
		show = new Line(PreviewService.class, memory >= LEAST_MEMORY, false);
		pictures = new Line(PicturesService.class, memory >= LEAST_MEMORY_PICTURES, true);
	}

	/** Is there enough memory for a second emulator? */
	public boolean isPossible() {
		return show.possible;
	}

	/** Called for every frame by the emulator. */
	public void update(int wanted, boolean inMenu) {
		show.update((wanted & SHOW) != 0, inMenu);
		pictures.update((wanted & MAKE_PICTURES) != 0, inMenu);
	}

	public void pause() {
		paused = true;
		show.unbind();
		pictures.unbind();
	}

	public void resume() {
		paused = false;
	}

	/** Is it a bad moment for something that isn't urgent? */
	private boolean isBusy() {
		try {
			PowerManager manager = (PowerManager) mm.getSystemService(Context.POWER_SERVICE);
			return manager.isPowerSaveMode() || manager.getCurrentThermalStatus() >= PowerManager.THERMAL_STATUS_MODERATE;
		} catch (Exception e) {
			return false;
		}
	}

	private class Line implements ServiceConnection {

		private final Class<? extends Service> service;
		private final boolean possible;
		private final boolean patient;

		private volatile boolean bound = false;
		private volatile boolean pending = false;
		private long lastWanted = 0;
		private long nextAttempt = 0;

		Line(Class<? extends Service> service, boolean possible, boolean patient) {
			this.service = service;
			this.possible = possible;
			this.patient = patient;
		}

		void update(boolean wanted, boolean inMenu) {
			if (!possible || pending)
				return;
			long now = SystemClock.elapsedRealtime();
			if (wanted)
				lastWanted = now;
			if (wanted && !bound && !paused && now >= nextAttempt) {
				if (patient && isBusy()) {
					nextAttempt = now + RETRY_BUSY;
					return;
				}
				nextAttempt = now + RETRY;
				pending = true;
				mm.runOnUiThread(this::bind);
			} else if (!wanted && bound && now - lastWanted > (inMenu ? LINGER : LEAVE)) {
				pending = true;
				mm.runOnUiThread(this::unbind);
			}
		}

		void bind() {
			if (!bound && !paused) {
				try {
					PreviewService.configure(mm);
					bound = mm.bindService(new Intent(mm, service), this, Context.BIND_AUTO_CREATE);
				} catch (Exception e) {
					Log.w("PreviewHelper", "No preview", e);
				}
				if (!bound)
					release();
			}
			pending = false;
		}

		void unbind() {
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
}
