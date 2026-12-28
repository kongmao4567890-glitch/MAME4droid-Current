/*
 * This file is part of MAME4droid.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
package com.seleuco.mame4droid;

import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.net.Uri;
import android.os.Binder;
import android.os.IBinder;
import android.os.Process;
import android.util.Log;

import java.io.File;

/**
 * Runs the game selected in the list, for the list to show instead of a picture.
 * <p>
 * It has a process of its own (see the manifest): loading a game can't be felt
 * in the list, and if one crashes, only the preview is gone. The native side of
 * both processes shares a file, see src/frontend/mame/preview.h; there is
 * nothing to call here, the service only has to be bound.
 */
public class PreviewService extends Service {

	private static final String TAG = "PreviewService";
	private static final String SETTINGS = "preview";

	private boolean running = false;

	/**
	 * The file shared with the list, and after a | the folder for the pictures
	 * that are kept, see preview.h. The system may empty that one when there is
	 * no space left.
	 */
	public static String getSharedFile(Context context, String channel) {
		return new File(context.getFilesDir(), "preview.bin").getPath() + channel
			+ "|" + new File(context.getCacheDir(), "previews").getPath();
	}

	/** Which of the two files is it for? */
	protected String getChannel() {
		return "";
	}

	/** The list comes first. */
	protected int getPriority() {
		return 4 * Process.THREAD_PRIORITY_LESS_FAVORABLE;
	}

	/** What the service has to know; it can't be sent along when binding. */
	public static void configure(MAME4droid mm) {
		String romsDir = mm.getPrefsHelper().getROMsDIR();
		boolean saf = romsDir != null && romsDir.length() != 0;
		mm.getSharedPreferences(SETTINGS, MODE_PRIVATE).edit().clear()
			.putString("lib", mm.getMainHelper().getLibDir())
			.putString("dir", mm.getMainHelper().getInstallationDIR())
			.putString("roms", saf ? romsDir : "")
			.putString("uri", saf ? mm.getPrefsHelper().getSAF_Uri() : null)
			.commit();
	}

	@Override
	public IBinder onBind(Intent intent) {
		if (!running) {
			running = true;
			new Thread(this::run, "preview").start();
		}
		return new Binder();
	}

	private void run() {
		try {
			Process.setThreadPriority(getPriority());

			SharedPreferences settings = getSharedPreferences(SETTINGS, MODE_PRIVATE);
			String lib = settings.getString("lib", null);
			String dir = settings.getString("dir", null);
			String roms = settings.getString("roms", "");
			String uri = settings.getString("uri", null);
			if (lib == null || dir == null)
				return;
			if (roms.length() != 0) {
				if (uri == null)
					return;
				Emulator.setPreviewFiles(new PreviewFiles(this, roms, Uri.parse(uri)));
			}
			Emulator.preview(lib, dir, getSharedFile(this, getChannel()), roms);
		} catch (Throwable e) {
			Log.e(TAG, "No preview", e);
		}
	}

	@Override
	public void onDestroy() {
		super.onDestroy();
		// there is nothing to save, and a game may be running
		Process.killProcess(Process.myPid());
	}
}
