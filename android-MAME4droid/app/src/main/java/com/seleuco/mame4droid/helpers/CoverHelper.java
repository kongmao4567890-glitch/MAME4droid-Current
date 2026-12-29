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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * MAME4droid is dual-licensed: Alternatively, you can license MAME4droid
 * under a MAME license, as set out in http://mamedev.org/
 */

package com.seleuco.mame4droid.helpers;

import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.util.Log;

import com.seleuco.mame4droid.Emulator;
import com.seleuco.mame4droid.MAME4droid;
import com.seleuco.mame4droid.R;
import com.seleuco.mame4droid.widgets.WarnWidget;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.net.URLEncoder;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Set;
import java.util.TreeSet;

/**
 * Looks for the flyers of the games on the Arcade Database, or their title screens, for the wall
 * of covers. Only when it was switched on, since the names of the games are sent there. One after
 * another, not while a game is played, and none is looked for twice.
 */
public class CoverHelper {

	private static final String TAG = "COVERS";
	private static final String QUERY = "https://adb.arcadeitalia.net/service_scraper.php?ajax=query_mame_media&game_name=";
	private static final String USER_AGENT = "MAME4droid/1.0";
	private static final int TIMEOUT = 12000;
	private static final int WIDTH = 420;
	private static final String FOLDER = "flyers", MISSING = "scrape/no_covers.txt";

	private static Thread thread;
	private static volatile boolean stopped;

	private final MAME4droid mm;

	public CoverHelper(MAME4droid mm) {
		this.mm = mm;
	}

	/** From the menu of the list: on or off. */
	public synchronized void toggle() {
		boolean on = !mm.getPrefsHelper().isDownloadingCovers() || !isRunning();
		mm.getPrefsHelper().setDownloadingCovers(on);
		if (on) {
			new WarnWidget.WarnWidgetHelper(mm, mm.getString(R.string.covers_started), 6, android.graphics.Color.GREEN, false);
			// ask for those again that weren't found
			new File(mm.getPrefsHelper().getInstallationDIR() + MISSING).delete();
			start();
		} else {
			stop();
		}
	}

	private static boolean isRunning() {
		return thread != null && thread.isAlive();
	}

	/** When the list starts, if it is switched on. */
	public synchronized void start() {
		if (isRunning() || !mm.getPrefsHelper().isDownloadingCovers())
			return;
		stopped = false;
		thread = new Thread(this::run, "covers");
		thread.setPriority(Thread.MIN_PRIORITY);
		thread.start();
	}

	public synchronized void stop() {
		stopped = true;
		if (thread != null)
			thread.interrupt();
		showProgress(0, 0);
	}

	private static void showProgress(int done, int total) {
		Emulator.setValue(Emulator.COVERS_PROGRESS, 0, done);
		Emulator.setValue(Emulator.COVERS_PROGRESS, 1, total);
	}

	private Set<String> games(String dir) {
		Set<String> names = new TreeSet<>();
		List<String> files = new ArrayList<>();
		String[] own = new File(dir + "roms").list();
		if (own != null)
			files.addAll(Arrays.asList(own));
		List<String> picked = mm.getSAFHelper().getRomsFileNames();
		if (picked != null)
			files.addAll(picked);
		for (String file : files) {
			String name = file.toLowerCase(Locale.ROOT);
			if ((name.endsWith(".zip") || name.endsWith(".7z")) && name.matches("[a-z0-9_]+\\.[a-z0-9]+"))
				names.add(name.substring(0, name.lastIndexOf('.')));
		}
		return names;
	}

	private void run() {
		String dir = mm.getPrefsHelper().getInstallationDIR();
		File folder = new File(dir + FOLDER), missingFile = new File(dir + MISSING);
		Set<String> missing = new HashSet<>();
		try {
			Files.createDirectories(folder.toPath());
			Files.createDirectories(missingFile.getParentFile().toPath());
			if (missingFile.exists())
				missing.addAll(Files.readAllLines(missingFile.toPath(), StandardCharsets.UTF_8));
		} catch (IOException e) {
			Log.e(TAG, e.toString());
			return;
		}

		List<String> wanted = new ArrayList<>();
		for (String name : games(dir)) {
			if (!missing.contains(name) && !new File(folder, name + ".jpg").exists() && !new File(folder, name + ".png").exists())
				wanted.add(name);
		}
		int done = 0, failed = 0;
		for (String name : wanted) {
			showProgress(done, wanted.size());
			try {
				// (no traffic while a game is played, that may be over the net too)
				while (!stopped && (Emulator.isPlaying() || Emulator.isPaused()))
					Thread.sleep(1000);
				if (stopped || (folder.getFreeSpace() < 200L * 1024 * 1024))
					break;
				if (!find(name, new File(folder, name + ".jpg"))) {
					missing.add(name);
					Files.write(missingFile.toPath(), missing, StandardCharsets.UTF_8);
				}
				failed = 0;
				Thread.sleep(150);
			} catch (InterruptedException e) {
				break;
			} catch (IOException e) {
				// the net or the site is away: not for ever
				Log.d(TAG, name + ": " + e);
				if (++failed >= 5) {
					new WarnWidget.WarnWidgetHelper(mm, mm.getString(R.string.covers_no_connection), 4, android.graphics.Color.YELLOW, false);
					break;
				}
			}
			done++;
		}
		showProgress(done, stopped ? 0 : done);
	}

	/** Its own flyer, the one of the game it is a version of, or what it shows. False if there is none. */
	private static boolean find(String name, File target) throws IOException {
		JSONObject game = query(name);
		if (game == null)
			return false;
		if (load(game.optString("url_image_flyer"), target))
			return true;
		String original = game.optString("cloneof");
		if (!original.isEmpty()) {
			JSONObject parent = query(original);
			if (parent != null && load(parent.optString("url_image_flyer"), target))
				return true;
		}
		return load(game.optString("url_image_title"), target) || load(game.optString("url_image_ingame"), target);
	}

	private static JSONObject query(String name) throws IOException {
		byte[] answer = get(QUERY + URLEncoder.encode(name, "UTF-8"));
		if (answer == null)
			return null;
		try {
			JSONArray result = new JSONObject(new String(answer, StandardCharsets.UTF_8)).optJSONArray("result");
			return (result == null || result.length() == 0) ? null : result.getJSONObject(0);
		} catch (org.json.JSONException e) {
			return null;
		}
	}

	private static boolean load(String url, File target) throws IOException {
		if (!url.startsWith("https://"))
			return false;
		byte[] data = get(url);
		return data != null && save(data, target);
	}

	/** As large as it is shown, so that the list needn't read megabytes. */
	private static boolean save(byte[] data, File target) throws IOException {
		BitmapFactory.Options options = new BitmapFactory.Options();
		options.inJustDecodeBounds = true;
		BitmapFactory.decodeByteArray(data, 0, data.length, options);
		if (options.outWidth <= 0 || options.outHeight <= 0)
			return false;
		options.inJustDecodeBounds = false;
		options.inSampleSize = Math.max(1, Integer.highestOneBit(options.outWidth / WIDTH));
		Bitmap bitmap = BitmapFactory.decodeByteArray(data, 0, data.length, options);
		if (bitmap == null)
			return false;
		if (bitmap.getWidth() > WIDTH)
			bitmap = Bitmap.createScaledBitmap(bitmap, WIDTH, Math.max(1, bitmap.getHeight() * WIDTH / bitmap.getWidth()), true);
		// (under another name until it is complete)
		File part = new File(target.getPath() + ".part");
		boolean written;
		try (FileOutputStream out = new FileOutputStream(part)) {
			written = bitmap.compress(Bitmap.CompressFormat.JPEG, 90, out);
		}
		return written && part.renameTo(target);
	}

	/** Null if there is nothing at that address. */
	private static byte[] get(String address) throws IOException {
		HttpURLConnection connection = (HttpURLConnection) new URL(address).openConnection();
		try {
			connection.setRequestProperty("User-Agent", USER_AGENT);
			connection.setConnectTimeout(TIMEOUT);
			connection.setReadTimeout(TIMEOUT);
			int status = connection.getResponseCode();
			if (status == 404)
				return null;
			if (status != 200)
				throw new IOException("status " + status);
			try (InputStream in = connection.getInputStream()) {
				ByteArrayOutputStream out = new ByteArrayOutputStream();
				byte[] buffer = new byte[16384];
				int n;
				while ((n = in.read(buffer)) != -1) {
					out.write(buffer, 0, n);
					if (stopped || out.size() > 24 * 1024 * 1024)
						throw new IOException("stopped");
				}
				return out.toByteArray();
			}
		} finally {
			connection.disconnect();
		}
	}
}
