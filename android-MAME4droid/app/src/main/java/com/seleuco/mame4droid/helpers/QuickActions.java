/*
 * This file is part of MAME4droid.
 *
 * Copyright (C) 2026 the contributors of this version
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <http://www.gnu.org/licenses>.
 */
package com.seleuco.mame4droid.helpers;

import android.app.AlertDialog;
import android.content.ContentResolver;
import android.content.ContentValues;
import android.graphics.Bitmap;
import android.graphics.Rect;
import android.net.Uri;
import android.os.Environment;
import android.os.Handler;
import android.os.Looper;
import android.provider.MediaStore;
import android.view.PixelCopy;
import android.view.SurfaceView;
import android.view.View;
import android.widget.Toast;

import com.seleuco.mame4droid.Emulator;
import com.seleuco.mame4droid.MAME4droid;
import com.seleuco.mame4droid.R;
import com.seleuco.mame4droid.input.InputHandler;

import java.io.OutputStream;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

/** What the floating buttons do. */
public final class QuickActions {

	public static void run(final MAME4droid mm, final int id) {
		switch (id) {
			case QuickSettings.SCREENSHOT:
				takePicture(mm);
				break;
			case QuickSettings.EXIT:
				ask(mm, R.string.quick_exit_question, () -> {
					// as the button of the pad
					Emulator.setValue(Emulator.EXIT_GAME, 1);
					new Handler(Looper.getMainLooper()).postDelayed(() -> Emulator.setValue(Emulator.EXIT_GAME, 0), InputHandler.PRESS_WAIT);
				});
				break;
			case QuickSettings.RESTART:
				ask(mm, R.string.quick_restart_question, () -> Emulator.setValue(Emulator.QUICK_COMMAND, id));
				break;
			default:
				Emulator.setValue(Emulator.QUICK_COMMAND, id);
				break;
		}
	}

	private static void ask(final MAME4droid mm, int question, final Runnable yes) {
		Emulator.pause();
		final AlertDialog dialog = new AlertDialog.Builder(mm).setMessage(question)
			.setPositiveButton(R.string.yes, (d, which) -> new Handler(Looper.getMainLooper()).post(yes))
			.setNegativeButton(R.string.no, null).create();
		dialog.setOnDismissListener(d -> Emulator.resume());
		dialog.show();
	}

	/** The page where the floating button or the information can be set up. */
	public static void showPage(final MAME4droid mm, boolean button) {
		Emulator.pause();
		QuickDialog.show(mm, button, () -> {
			if (mm.getGameOverlay() != null) mm.getGameOverlay().refresh();
		}, () -> Emulator.resume());
	}

	private static void say(final MAME4droid mm, final int text) {
		mm.runOnUiThread(() -> Toast.makeText(mm, text, Toast.LENGTH_SHORT).show());
	}

	/** What is to be seen, with filters and in the size of the screen, for the pictures of the phone. */
	private static void takePicture(final MAME4droid mm) {
		View view = mm.getEmuView();
		if (!(view instanceof SurfaceView)) return;
		final SurfaceView surface = (SurfaceView) view;
		Rect all = surface.getHolder().getSurfaceFrame();
		int[] edges = new int[4];
		for (int i = 0; i < 4; i++) edges[i] = Math.round(Emulator.getValue(Emulator.PICTURE_BOX, i) * (i % 2 == 0 ? all.width() : all.height()) / 10000f);
		final Rect part = new Rect(edges[0], edges[1], edges[2], edges[3]);
		if (part.width() < 8 || part.height() < 8) return;
		try {
			final Bitmap bitmap = Bitmap.createBitmap(part.width(), part.height(), Bitmap.Config.ARGB_8888);
			PixelCopy.request(surface, part, bitmap, result -> {
				if (result != PixelCopy.SUCCESS) {
					say(mm, R.string.quick_screenshot_failed);
					return;
				}
				if (mm.getGameOverlay() != null) mm.getGameOverlay().flash();
				new Thread(() -> say(mm, save(mm, bitmap) ? R.string.quick_screenshot_done : R.string.quick_screenshot_failed), "screenshot").start();
			}, new Handler(Looper.getMainLooper()));
		} catch (IllegalArgumentException | OutOfMemoryError e) {
			say(mm, R.string.quick_screenshot_failed);
		}
	}

	private static boolean save(MAME4droid mm, Bitmap bitmap) {
		String game = Emulator.getValueStr(Emulator.GAME_SELECTED);
		String name = (game == null || game.isEmpty() ? "MAME4droid" : game.replaceAll("[^A-Za-z0-9_-]", "_")) + "_" + new SimpleDateFormat("yyyyMMdd_HHmmss", Locale.US).format(new Date()) + ".png";
		ContentResolver resolver = mm.getContentResolver();
		ContentValues values = new ContentValues();
		values.put(MediaStore.Images.Media.DISPLAY_NAME, name);
		values.put(MediaStore.Images.Media.MIME_TYPE, "image/png");
		values.put(MediaStore.Images.Media.RELATIVE_PATH, Environment.DIRECTORY_PICTURES + "/MAME4droid");
		values.put(MediaStore.Images.Media.IS_PENDING, 1);
		Uri file = null;
		try {
			file = resolver.insert(MediaStore.Images.Media.EXTERNAL_CONTENT_URI, values);
			if (file == null) return false;
			try (OutputStream out = resolver.openOutputStream(file)) {
				if (out == null || !bitmap.compress(Bitmap.CompressFormat.PNG, 100, out)) throw new java.io.IOException();
			}
			values.clear();
			values.put(MediaStore.Images.Media.IS_PENDING, 0);
			resolver.update(file, values, null, null);
			return true;
		} catch (Exception e) {
			if (file != null) {
				try {
					resolver.delete(file, null, null);
				} catch (Exception ignored) {
					// nothing more can be done
				}
			}
			return false;
		}
	}

	private QuickActions() {
	}
}
