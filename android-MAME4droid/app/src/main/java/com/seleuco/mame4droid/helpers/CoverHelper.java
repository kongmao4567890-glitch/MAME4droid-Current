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
import android.os.SystemClock;
import android.util.Log;

import com.seleuco.mame4droid.Emulator;
import com.seleuco.mame4droid.MAME4droid;
import com.seleuco.mame4droid.R;
import com.seleuco.mame4droid.widgets.WarnWidget;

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
import java.util.HashSet;
import java.util.List;
import java.util.Set;

/**
 * Looks for the flyers of the games, or their title screens, for the wall of covers. Only when it
 * was switched on, since the names of the games are sent to the servers. What is on the display
 * comes first, then all others. Not while a game is played, and none is looked for twice.
 */
public class CoverHelper {

	private static final String TAG = "COVERS";
	private static final String USER_AGENT = "Mozilla/5.0 (Android)";
	private static final int TIMEOUT = 12000;
	private static final int WIDTH = 420;
	private static final int THREADS = 3;
	private static final int FAILURES = 3, REST = 45000;    // in a row, until a server is left alone for a while
	private static final String FOLDER = "flyers", MISSING = "scrape/no_covers2.txt";

	// two places with the same pictures, by the full name of a game, and one that goes by the short one
	private static final int GITHUB = 0, LIBRETRO = 1, ARCADE_DATABASE = 2;
	private static final String[] SERVERS = {
			"https://raw.githubusercontent.com/libretro-thumbnails/MAME/master/",
			"https://thumbnails.libretro.com/MAME/",
			"https://adb.arcadeitalia.net/media/mame/machines/" };
	private static final int[] failures = new int[SERVERS.length];
	private static final long[] restsUntil = new long[SERVERS.length];

	private static class Game {
		String name, title, parent, parentTitle;
	}

	private static List<Thread> threads = new ArrayList<>();
	private static volatile int run;        // changes when it's stopped

	private final MAME4droid mm;
	private String dir;
	private final Set<String> have = new HashSet<>(), missing = new HashSet<>(), begun = new HashSet<>();
	private List<Game> all = new ArrayList<>();
	private int revision = -1, position, done, total, found;

	public CoverHelper(MAME4droid mm) {
		this.mm = mm;
	}

	/** From the menu of the list: on or off. */
	public synchronized void toggle() {
		boolean on = !mm.getPrefsHelper().isDownloadingCovers();
		mm.getPrefsHelper().setDownloadingCovers(on);
		stop();
		if (on) {
			new WarnWidget.WarnWidgetHelper(mm, mm.getString(R.string.covers_started), 6, android.graphics.Color.GREEN, false);
			// ask for those again that weren't found
			new File(mm.getPrefsHelper().getInstallationDIR() + MISSING).delete();
			start();
		}
	}

	/** When the list starts, if it is switched on. */
	public synchronized void start() {
		boolean on = mm.getPrefsHelper().isDownloadingCovers();
		Emulator.setValue(Emulator.COVERS_PROGRESS, 4, on ? 1 : 0);
		if (!on || !threads.isEmpty())
			return;
		final int number = ++run;
		have.clear();
		missing.clear();
		begun.clear();
		all = new ArrayList<>();
		revision = -1;
		position = done = total = found = 0;
		for (int i = 0; i < SERVERS.length; i++) {
			failures[i] = 0;
			restsUntil[i] = 0;
		}
		for (int i = 0; i < THREADS; i++) {
			final boolean first = i == 0;
			Thread thread = new Thread(() -> {
				if (!first || prepare())
					work(number, first);
			}, "covers" + i);
			thread.setPriority(Thread.MIN_PRIORITY);
			threads.add(thread);
			thread.start();
		}
	}

	/** Back from the options of the app, where it can be switched, too. */
	public synchronized void resume() {
		if (!Emulator.isEmulating())
			return;
		if (mm.getPrefsHelper().isDownloadingCovers())
			start();
		else if (!threads.isEmpty())
			stop();
	}

	public synchronized void stop() {
		run++;
		for (Thread thread : threads)
			thread.interrupt();
		threads = new ArrayList<>();
		for (int i = 0; i < 5; i++)
			Emulator.setValue(Emulator.COVERS_PROGRESS, i, 0);
	}

	private static final Object ready = new Object();
	private boolean prepared;

	private boolean prepare() {
		dir = mm.getPrefsHelper().getInstallationDIR();
		File folder = new File(dir + FOLDER), missingFile = new File(dir + MISSING);
		boolean good = true;
		synchronized (ready) {
			try {
				Files.createDirectories(folder.toPath());
				Files.createDirectories(missingFile.getParentFile().toPath());
				if (missingFile.exists())
					missing.addAll(Files.readAllLines(missingFile.toPath(), StandardCharsets.UTF_8));
				String[] files = folder.list();
				for (String file : files != null ? files : new String[0]) {
					if (file.endsWith(".jpg") || file.endsWith(".png"))
						have.add(file.substring(0, file.length() - 4));
				}
			} catch (IOException e) {
				Log.e(TAG, e.toString());
				good = false;
			}
			prepared = good;
			ready.notifyAll();
		}
		return good;
	}

	private static List<Game> parse(String text) {
		List<Game> games = new ArrayList<>();
		if (text == null)
			return games;
		for (String line : text.split("\n")) {
			String[] parts = line.split("\t", -1);
			if (parts.length < 3 || !parts[0].matches("[a-z0-9_]+"))
				continue;
			Game game = new Game();
			game.name = parts[0];
			game.title = parts[1];
			game.parent = parts.length > 3 ? parts[2] : "";
			game.parentTitle = parts.length > 3 ? parts[3] : "";
			games.add(game);
		}
		return games;
	}

	private boolean isWanted(Game game) {
		return !have.contains(game.name) && !missing.contains(game.name) && !begun.contains(game.name);
	}

	/** Null if there is none at the moment. */
	private Game next() {
		synchronized (ready) {
			// (what the list has may change)
			int now = Emulator.getValue(Emulator.COVERS_WANTED);
			if (now != revision) {
				revision = now;
				all = parse(Emulator.getValueStr(Emulator.COVERS_WANTED, 1));
				position = 0;
				done = 0;
				total = 0;
				for (Game game : all) {
					if (isWanted(game))
						total++;
				}
			}
			Game next = null;
			for (Game game : parse(Emulator.getValueStr(Emulator.COVERS_WANTED, 0))) {
				if (isWanted(game)) {
					next = game;
					break;
				}
			}
			while (next == null && position < all.size()) {
				Game game = all.get(position++);
				if (isWanted(game))
					next = game;
			}
			if (next != null)
				begun.add(next.name);
			return next;
		}
	}

	private void work(int number, boolean first) {
		try {
			synchronized (ready) {
				while (!prepared && !first)
					ready.wait(500);
			}
			File folder = new File(dir + FOLDER);
			while (number == run) {
				// (no traffic while a game is played, that may be over the net too)
				if (Emulator.isPlaying() || Emulator.isPaused()) {
					Thread.sleep(1000);
					continue;
				}
				if (folder.getFreeSpace() < 200L * 1024 * 1024)
					break;
				if (allRest()) {
					Emulator.setValue(Emulator.COVERS_PROGRESS, 3, 1);
					Thread.sleep(1000);
					continue;
				}
				Emulator.setValue(Emulator.COVERS_PROGRESS, 3, 0);
				Game game = next();
				if (game == null) {
					showProgress(number);
					Thread.sleep(1500);
					continue;
				}
				showProgress(number);
				Boolean result = find(game, new File(folder, game.name + ".jpg"), number);
				if (number != run)
					break;
				synchronized (ready) {
					if (result == null && allRest()) {
						// there is no connection: once more later
						begun.remove(game.name);
						position = 0;
						continue;
					}
					done = Math.min(done + 1, total);
					if (result == null) {
						// one of the servers didn't answer: it is asked again the next time
						Log.d(TAG, game.name + ": not sure");
					} else if (result) {
						have.add(game.name);
						found++;
					} else {
						missing.add(game.name);
						Files.write(new File(dir + MISSING).toPath(), missing, StandardCharsets.UTF_8);
					}
				}
				showProgress(number);
				Thread.sleep(60);
			}
		} catch (InterruptedException e) {
			// stopped
		} catch (IOException e) {
			Log.e(TAG, e.toString());
		}
	}

	private void showProgress(int number) {
		synchronized (ready) {
			if (number != run)
				return;
			boolean more = position < all.size() || done < total;
			Emulator.setValue(Emulator.COVERS_PROGRESS, 0, done);
			Emulator.setValue(Emulator.COVERS_PROGRESS, 1, more ? total : done);
			Emulator.setValue(Emulator.COVERS_PROGRESS, 2, found);
		}
	}

	private static boolean allRest() {
		synchronized (failures) {
			long now = SystemClock.elapsedRealtime();
			for (long until : restsUntil) {
				if (until <= now)
					return false;
			}
			return true;
		}
	}

	private static String titleFile(String folder, String title) throws IOException {
		return folder + URLEncoder.encode(title.replaceAll("[&*/:`<>?\\\\|\"]", "_"), "UTF-8").replace("+", "%20") + ".png";
	}

	/**
	 * Its own flyer, the one of the game it is a version of, or its title screen. False if there is
	 * none, null if a server that may have one didn't answer.
	 */
	private static Boolean find(Game game, File target, int number) throws IOException {
		boolean unsure = false;
		boolean parent = !game.parent.isEmpty();
		for (int step = 0; step < 6; step++) {
			if ((step == 1 || step == 3) && !parent)
				continue;
			Boolean result;
			switch (step) {
				case 0: result = picture(titleFile("Named_Boxarts/", game.title), target, number); break;
				case 1: result = picture(titleFile("Named_Boxarts/", game.parentTitle), target, number); break;
				case 2: result = load(ARCADE_DATABASE, game.name + "/flyer", target, number); break;
				case 3: result = load(ARCADE_DATABASE, game.parent + "/flyer", target, number); break;
				case 4: result = picture(titleFile("Named_Titles/", game.title), target, number); break;
				default: result = load(ARCADE_DATABASE, game.name + "/title", target, number); break;
			}
			if (number != run)
				return null;
			if (result == null)
				unsure = true;
			else if (result)
				return true;
		}
		return unsure ? null : Boolean.FALSE;
	}

	/** Either of the two with the same pictures. */
	private static Boolean picture(String path, File target, int number) throws IOException {
		Boolean result = load(GITHUB, path, target, number);
		return result != null ? result : load(LIBRETRO, path, target, number);
	}

	private static Boolean load(int server, String path, File target, int number) {
		synchronized (failures) {
			if (restsUntil[server] > SystemClock.elapsedRealtime())
				return null;
		}
		try {
			byte[] data = get(SERVERS[server] + path, number);
			// (a link in the repository comes as the name it points to)
			for (int hops = 0; hops < 2 && data != null && data.length > 4 && data.length < 300 && !isPicture(data); hops++) {
				String to = new String(data, StandardCharsets.UTF_8).trim();
				if (!to.endsWith(".png") || to.contains("/"))
					break;
				data = get(SERVERS[server] + path.substring(0, path.lastIndexOf('/') + 1) + URLEncoder.encode(to, "UTF-8").replace("+", "%20"), number);
			}
			// (something else than a picture: a login page of the network's)
			if (data != null && !isPicture(data))
				throw new IOException("no picture");
			synchronized (failures) {
				failures[server] = 0;
			}
			return data != null && save(data, target);
		} catch (IOException e) {
			Log.d(TAG, path + ": " + e);
			synchronized (failures) {
				if (number == run && ++failures[server] >= FAILURES) {
					failures[server] = 0;
					restsUntil[server] = SystemClock.elapsedRealtime() + REST;
				}
			}
			return null;
		}
	}

	private static boolean isPicture(byte[] data) {
		return data.length > 8 && (((data[0] & 0xff) == 0x89 && data[1] == 'P') || ((data[0] & 0xff) == 0xff && (data[1] & 0xff) == 0xd8) || (data[0] == 'R' && data[1] == 'I') || data[0] == 'G');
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
	private static byte[] get(String address, int number) throws IOException {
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
					if (number != run || out.size() > 24 * 1024 * 1024)
						throw new IOException("stopped");
				}
				return out.toByteArray();
			}
		} finally {
			connection.disconnect();
		}
	}
}
