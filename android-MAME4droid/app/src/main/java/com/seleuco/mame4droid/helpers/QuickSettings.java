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

import android.content.Context;
import android.content.SharedPreferences;
import android.preference.PreferenceManager;

import com.seleuco.mame4droid.R;
import com.seleuco.mame4droid.views.QuickIcons;

import java.util.ArrayList;
import java.util.List;

/** What the floating button and the information on the picture show, and where: chosen by the player. */
public final class QuickSettings {

	// those below 20 are known to the core, see mame_ui_manager::quick_command
	public static final int CHEATS = 1, SAVE = 2, LOAD = 3, BACK = 4, SETTINGS = 5, QUICK_SAVE = 6, QUICK_LOAD = 7, RAPID_FIRE = 8, SOUND = 9, PICTURE = 10, RESTART = 11, MENU = 12, FILTER = 13;
	public static final int SPEED = 20, SCREENSHOT = 21, EXIT = 22, INFORMATION = 23;

	public static final int TIME = 1, MEMORY = 2, BATTERY = 3, FPS = 4, CPU = 5, TEMPERATURE = 6;
	public static final int TOP = 0, TOP_LEFT = 1, TOP_RIGHT = 2, BOTTOM = 3;

	public static final int SLOWEST = 25, FASTEST = 800;

	public static final class Item {
		public final int id;
		public boolean shown;

		Item(int id, boolean shown) {
			this.id = id;
			this.shown = shown;
		}
	}

	private static final String BUTTON = "PREF_FLOAT_BUTTON", BUTTON_ALPHA = "PREF_FLOAT_ALPHA", BUTTON_ITEMS = "PREF_FLOAT_ITEMS", BUTTON_PLACE = "PREF_FLOAT_PLACE", LAST_SPEED = "PREF_LAST_SPEED";
	private static final String INFO = "PREF_PICTURE_INFO", INFO_ITEMS = "PREF_PICTURE_INFO_ITEMS", INFO_CORNER = "PREF_PICTURE_INFO_CORNER", INFO_PLACE = "PREF_PICTURE_INFO_PLACE";

	private static final String USUAL_BUTTONS = "1:1,2:1,3:1,4:1,20:1,21:1,5:1,6:0,7:0,8:0,9:0,13:0,10:0,23:0,11:0,12:0,22:0";
	private static final String USUAL_INFO = "1:1,3:1,4:1,5:1,2:1,6:1";

	private final SharedPreferences settings;

	public boolean button, information;
	public int alpha, corner, lastSpeed;
	public List<Item> buttons, informations;

	public QuickSettings(Context context) {
		settings = PreferenceManager.getDefaultSharedPreferences(context);
		read();
	}

	public void read() {
		button = settings.getBoolean(BUTTON, true);
		alpha = Math.max(10, Math.min(100, settings.getInt(BUTTON_ALPHA, 80)));
		buttons = items(settings.getString(BUTTON_ITEMS, USUAL_BUTTONS), USUAL_BUTTONS);
		lastSpeed = Math.max(SLOWEST, Math.min(FASTEST, settings.getInt(LAST_SPEED, 200)));
		information = settings.getBoolean(INFO, false);
		informations = items(settings.getString(INFO_ITEMS, USUAL_INFO), USUAL_INFO);
		corner = Math.max(TOP, Math.min(BOTTOM, settings.getInt(INFO_CORNER, TOP)));
	}

	public void write() {
		settings.edit().putBoolean(BUTTON, button).putInt(BUTTON_ALPHA, alpha).putString(BUTTON_ITEMS, text(buttons)).putInt(LAST_SPEED, lastSpeed)
			.putBoolean(INFO, information).putString(INFO_ITEMS, text(informations)).putInt(INFO_CORNER, corner).apply();
	}

	public void usualButtons() {
		buttons = items(USUAL_BUTTONS, USUAL_BUTTONS);
		alpha = 80;
		movePlaces(BUTTON_PLACE);
	}

	/** Back to where it is by itself. */
	private void movePlaces(String key) {
		settings.edit().remove(key + "_P").remove(key + "_L").apply();
	}

	public void forgetInformationPlace() {
		movePlaces(INFO_PLACE);
	}

	/** Center in thousandths of width and height, or null if it wasn't moved; for upright and wide pages. */
	public int[] place(boolean ofButton, boolean upright) {
		String[] parts = settings.getString((ofButton ? BUTTON_PLACE : INFO_PLACE) + (upright ? "_P" : "_L"), "").split(",");
		try {
			return parts.length == 2 ? new int[] { Integer.parseInt(parts[0]), Integer.parseInt(parts[1]) } : null;
		} catch (NumberFormatException e) {
			return null;
		}
	}

	public void setPlace(boolean ofButton, boolean upright, int x, int y) {
		settings.edit().putString((ofButton ? BUTTON_PLACE : INFO_PLACE) + (upright ? "_P" : "_L"), Math.max(0, Math.min(1000, x)) + "," + Math.max(0, Math.min(1000, y))).apply();
	}

	private static List<Item> items(String text, String usual) {
		List<Item> found = new ArrayList<>(), all = new ArrayList<>();
		read(usual, all, null);
		read(text, found, all);
		// those that are new in this version
		for (Item item : all) if (!has(found, item.id)) found.add(item);
		return found;
	}

	private static void read(String text, List<Item> to, List<Item> known) {
		for (String part : text.split(",")) {
			String[] pair = part.split(":");
			try {
				int id = Integer.parseInt(pair[0]);
				if (pair.length == 2 && !has(to, id) && (known == null || has(known, id))) to.add(new Item(id, "1".equals(pair[1])));
			} catch (NumberFormatException e) {
				// it is added with the new ones
			}
		}
	}

	private static boolean has(List<Item> items, int id) {
		for (Item item : items) if (item.id == id) return true;
		return false;
	}

	private static String text(List<Item> items) {
		StringBuilder text = new StringBuilder();
		for (Item item : items) text.append(text.length() == 0 ? "" : ",").append(item.id).append(item.shown ? ":1" : ":0");
		return text.toString();
	}

	public static int shown(List<Item> items) {
		int count = 0;
		for (Item item : items) if (item.shown) count++;
		return count;
	}

	public static boolean isShown(List<Item> items, int id) {
		for (Item item : items) if (item.id == id) return item.shown;
		return false;
	}

	public static int buttonName(int id) {
		switch (id) {
			case CHEATS: return R.string.quick_cheats;
			case SAVE: return R.string.quick_save;
			case LOAD: return R.string.quick_load;
			case BACK: return R.string.quick_back;
			case SETTINGS: return R.string.quick_settings;
			case QUICK_SAVE: return R.string.quick_fast_save;
			case QUICK_LOAD: return R.string.quick_fast_load;
			case RAPID_FIRE: return R.string.quick_rapid;
			case SOUND: return R.string.quick_sound;
			case PICTURE: return R.string.quick_picture;
			case RESTART: return R.string.quick_restart;
			case MENU: return R.string.quick_menu;
			case FILTER: return R.string.quick_filter;
			case SPEED: return R.string.quick_speed;
			case SCREENSHOT: return R.string.quick_screenshot;
			case EXIT: return R.string.quick_exit;
			default: return R.string.quick_information;
		}
	}

	public static String icon(int id) {
		switch (id) {
			case CHEATS: return QuickIcons.CHEATS;
			case SAVE: return QuickIcons.SAVE;
			case LOAD: return QuickIcons.LOAD;
			case BACK: return QuickIcons.BACK;
			case SETTINGS: return QuickIcons.SETTINGS;
			case QUICK_SAVE: return QuickIcons.QUICK_SAVE;
			case QUICK_LOAD: return QuickIcons.QUICK_LOAD;
			case RAPID_FIRE: return QuickIcons.RAPID_FIRE;
			case SOUND: return QuickIcons.SOUND;
			case PICTURE: return QuickIcons.PICTURE;
			case RESTART: return QuickIcons.RESTART;
			case MENU: return QuickIcons.MENU;
			case FILTER: return QuickIcons.FILTER;
			case SPEED: return QuickIcons.SPEED;
			case SCREENSHOT: return QuickIcons.SCREENSHOT;
			case EXIT: return QuickIcons.EXIT;
			default: return QuickIcons.INFORMATION;
		}
	}

	public static int informationName(int id) {
		switch (id) {
			case TIME: return R.string.info_time;
			case MEMORY: return R.string.info_memory;
			case BATTERY: return R.string.info_battery;
			case FPS: return R.string.info_fps;
			case CPU: return R.string.info_cpu;
			default: return R.string.info_temperature;
		}
	}

	// ---- speeds, in percent: finer steps where they matter, as in game_rate::next of the core ----

	private static final int[] SPEEDS = speeds();
	private static final int ROOM_FOR_USUAL = 5; // so that the normal speed is easy to find

	private static int[] speeds() {
		int[] all = new int[64];
		int count = 0;
		for (int speed = SLOWEST; speed <= FASTEST; speed += speed < 100 ? 5 : speed < 200 ? 10 : speed < 400 ? 25 : 50) all[count++] = speed;
		return java.util.Arrays.copyOf(all, count);
	}

	public static int speeds(int index) {
		return SPEEDS[index];
	}

	public static int speedCount() {
		return SPEEDS.length;
	}

	/** Where a speed is on the slider, from 0 to 1. */
	public static float position(int speed) {
		float at = 0;
		for (int value : SPEEDS) {
			float room = value == 100 ? ROOM_FOR_USUAL : 1;
			if (value >= speed) return (at + room / 2 - .5f) / (SPEEDS.length + ROOM_FOR_USUAL - 2);
			at += room;
		}
		return 1;
	}

	public static int speedAt(float position) {
		float at = Math.max(0, Math.min(1, position)) * (SPEEDS.length + ROOM_FOR_USUAL - 2) + .5f;
		for (int value : SPEEDS) {
			at -= value == 100 ? ROOM_FOR_USUAL : 1;
			if (at < 0) return value;
		}
		return FASTEST;
	}

	/** 150 is 1.5×. */
	public static String speedText(int speed) {
		String text = String.format(java.util.Locale.US, "%.2f", speed / 100f);
		while (text.endsWith("0")) text = text.substring(0, text.length() - 1);
		return (text.endsWith(".") ? text.substring(0, text.length() - 1) : text) + "×";
	}
}
