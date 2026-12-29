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
package com.seleuco.mame4droid.views;

import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.res.Configuration;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.os.BatteryManager;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.system.Os;
import android.system.OsConstants;
import android.view.DisplayCutout;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowInsets;

import com.seleuco.mame4droid.Emulator;
import com.seleuco.mame4droid.MAME4droid;
import com.seleuco.mame4droid.R;
import com.seleuco.mame4droid.helpers.QuickActions;
import com.seleuco.mame4droid.helpers.QuickSettings;
import com.seleuco.mame4droid.input.ControlCustomizer;

import java.io.BufferedReader;
import java.io.FileReader;
import java.util.ArrayList;
import java.util.Calendar;
import java.util.List;
import java.util.Locale;

/**
 * Lies over the picture and the pad while a game is played: a small button at
 * the side that opens into a panel, and a line with information.  All other
 * touches go to what is below.
 */
public class GameOverlay extends View {

	private static final int BACK_CELL = -1, NONE = -2, BUTTON = -3, SLIDER = -4, LINE = -5, PANEL = -6;
	private static final int TEXT = 0xffdfe6f0, ACCENT = 0xffffd400, CIRCLE = 0xff8c9db5, INK = 0xff0e1c35, GREEN = 0xff7be08a;

	private static final class Cell {
		final RectF box;
		final int id;

		Cell(RectF box, int id) {
			this.box = box;
			this.id = id;
		}
	}

	private final MAME4droid mm;
	private final QuickSettings settings;
	private final QuickIcons icons = new QuickIcons();
	private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
	private final Handler handler = new Handler(Looper.getMainLooper());
	private final float dp;

	// where everything is
	private final RectF area = new RectF(), picture = new RectF(), button = new RectF(), panel = new RectF(), track = new RectF(), line = new RectF();
	private final List<Cell> cells = new ArrayList<>();
	private boolean right;

	private boolean shown, expanded, dragging;
	private int pressed = NONE;
	private float downX, downY, x, y, grabX, grabY;
	private int speed = 100;
	private long speedChanged, flash;

	// what the line says, as pairs of a name and a value
	private final List<String[]> information = new ArrayList<>();
	private int lastFrames, updates, battery, warmth;
	private long lastTime, lastWork;

	private final Runnable everySecond = new Runnable() {
		@Override
		public void run() {
			tick();
		}
	};

	public GameOverlay(MAME4droid mm) {
		super(mm);
		this.mm = mm;
		settings = new QuickSettings(mm);
		dp = getResources().getDisplayMetrics().density;
		setWillNotDraw(false);
		setFocusable(false);
		setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
		setVisibility(GONE);
	}

	/** After anything that could make it come or go, or look different. */
	public void refresh() {
		settings.read();
		boolean now = Emulator.isInGameButNotInMenu() && !ControlCustomizer.isEnabled() && !mm.getMainHelper().isAndroidTV();
		if (now && !shown) speed = Emulator.getValue(Emulator.GAME_SPEED);
		if (!now) {
			expanded = dragging = false;
			pressed = NONE;
		}
		shown = now;
		setVisibility(now && (settings.button || settings.information) ? VISIBLE : GONE);
		// the last seconds are only kept for those who can go back
		Emulator.setValue(Emulator.GO_BACK, settings.button && QuickSettings.isShown(settings.buttons, QuickSettings.BACK) ? 1 : 0);
		handler.removeCallbacks(everySecond);
		lastTime = 0;
		if (getVisibility() == VISIBLE) tick();
		invalidate();
	}

	@Override
	protected void onDetachedFromWindow() {
		handler.removeCallbacks(everySecond);
		super.onDetachedFromWindow();
	}

	@Override
	protected void onWindowVisibilityChanged(int visibility) {
		super.onWindowVisibilityChanged(visibility);
		handler.removeCallbacks(everySecond);
		if (visibility == VISIBLE && shown && getVisibility() == VISIBLE) {
			lastTime = 0;
			tick();
		}
	}

	/** For a moment the picture gets white, so that one sees that it was taken. */
	public void flash() {
		flash = SystemClock.uptimeMillis();
		invalidate();
	}

	public QuickSettings getSettings() {
		return settings;
	}

	// ---- the information ----

	private void tick() {
		handler.removeCallbacks(everySecond);
		if (!shown || getVisibility() != VISIBLE || getWindowVisibility() != VISIBLE) return;
		if (settings.information) measure();
		if (expanded && pressed != SLIDER && SystemClock.uptimeMillis() - speedChanged > 500) speed = Emulator.getValue(Emulator.GAME_SPEED);
		if (settings.information || expanded) {
			invalidate();
			handler.postDelayed(everySecond, 1000);
		}
	}

	private static String firstLine(String file) {
		try (BufferedReader reader = new BufferedReader(new FileReader(file))) {
			String text = reader.readLine();
			return text == null ? "" : text;
		} catch (Exception e) {
			return "";
		}
	}

	/** Processor time this app has used, in milliseconds. */
	private static long work() {
		String text = firstLine("/proc/self/stat");
		String[] parts = text.substring(text.lastIndexOf(')') + 1).trim().split(" ");
		try {
			return parts.length < 13 ? -1 : (Long.parseLong(parts[11]) + Long.parseLong(parts[12])) * 1000 / Math.max(1, Os.sysconf(OsConstants._SC_CLK_TCK));
		} catch (NumberFormatException e) {
			return -1;
		}
	}

	private static long memory() {
		String[] parts = firstLine("/proc/self/statm").split(" ");
		try {
			return parts.length < 2 ? 0 : (Long.parseLong(parts[1]) * Os.sysconf(OsConstants._SC_PAGESIZE)) >> 20;
		} catch (NumberFormatException e) {
			return 0;
		}
	}

	private void measure() {
		long now = SystemClock.uptimeMillis(), worked = work();
		int frames = Emulator.getFrames();
		boolean first = lastTime == 0 || now <= lastTime;
		float seconds = (now - lastTime) / 1000f;
		int perSecond = first ? 0 : Math.round((frames - lastFrames) / seconds);
		int load = first || worked < 0 ? 0 : Math.max(0, Math.min(100, Math.round((worked - lastWork) / (10f * seconds * Math.max(1, Runtime.getRuntime().availableProcessors())))));
		lastTime = now;
		lastFrames = frames;
		lastWork = worked;
		if (updates++ % 5 == 0) { // changes slowly
			Intent state = mm.registerReceiver(null, new IntentFilter(Intent.ACTION_BATTERY_CHANGED));
			if (state != null) {
				battery = Math.round(100f * state.getIntExtra(BatteryManager.EXTRA_LEVEL, 0) / Math.max(1, state.getIntExtra(BatteryManager.EXTRA_SCALE, 100)));
				warmth = Math.round(state.getIntExtra(BatteryManager.EXTRA_TEMPERATURE, 0) / 10f);
			}
		}
		information.clear();
		for (QuickSettings.Item item : settings.informations) {
			if (!item.shown) continue;
			switch (item.id) {
				case QuickSettings.TIME:
					Calendar time = Calendar.getInstance();
					information.add(new String[] { "", String.format(Locale.US, "%02d:%02d:%02d", time.get(Calendar.HOUR_OF_DAY), time.get(Calendar.MINUTE), time.get(Calendar.SECOND)) });
					break;
				case QuickSettings.MEMORY:
					information.add(new String[] { mm.getString(R.string.info_memory_short), memory() + "MB" });
					break;
				case QuickSettings.BATTERY:
					information.add(new String[] { mm.getString(R.string.info_battery_short), battery + "%", "" });
					break;
				case QuickSettings.FPS:
					int reached = Emulator.getValue(Emulator.GAME_SPEED_NOW);
					information.add(new String[] { mm.getString(R.string.info_fps_short), (first ? "--" : String.valueOf(perSecond)) + (reached == 100 ? "" : " (" + QuickSettings.speedText(reached) + ")") });
					break;
				case QuickSettings.CPU:
					information.add(new String[] { "CPU", (first ? "--" : String.valueOf(load)) + "%" });
					break;
				default:
					information.add(new String[] { "", warmth + "°C" });
					break;
			}
		}
	}

	// ---- places ----

	private boolean isUpright() {
		return getResources().getConfiguration().orientation != Configuration.ORIENTATION_LANDSCAPE;
	}

	private void findArea() {
		int[] here = new int[2], there = new int[2];
		getLocationInWindow(here);
		area.set(0, 0, getWidth(), getHeight());
		WindowInsets insets = getRootWindowInsets();
		DisplayCutout cutout = insets == null ? null : insets.getDisplayCutout();
		if (cutout != null) {
			area.left = Math.max(0, cutout.getSafeInsetLeft() - here[0]);
			area.top = Math.max(0, cutout.getSafeInsetTop() - here[1]);
			area.right -= cutout.getSafeInsetRight();
			area.bottom -= cutout.getSafeInsetBottom();
		}
		picture.set(area);
		View view = mm.getEmuView();
		if (view != null && view.getWidth() > 0) {
			view.getLocationInWindow(there);
			float left = there[0] - here[0], top = there[1] - here[1];
			picture.set(left + view.getWidth() * Emulator.getValue(Emulator.PICTURE_BOX, 0) / 10000f, top + view.getHeight() * Emulator.getValue(Emulator.PICTURE_BOX, 1) / 10000f,
				left + view.getWidth() * Emulator.getValue(Emulator.PICTURE_BOX, 2) / 10000f, top + view.getHeight() * Emulator.getValue(Emulator.PICTURE_BOX, 3) / 10000f);
		}
	}

	private static float within(float value, float low, float high) {
		return Math.max(low, Math.min(value, Math.max(low, high)));
	}

	private String label(int id) {
		if (id == QuickSettings.SPEED) return mm.getString(speed < 100 ? R.string.quick_slower : R.string.quick_speed) + ":" + (speed == 100 ? mm.getString(R.string.quick_off) : QuickSettings.speedText(speed));
		if (id == QuickSettings.SOUND) return mm.getString(R.string.quick_sound) + ":" + mm.getString(Emulator.getValue(Emulator.GAME_SILENT) == 1 ? R.string.quick_off : R.string.quick_on);
		if (id == QuickSettings.INFORMATION) return mm.getString(R.string.quick_information) + ":" + mm.getString(settings.information ? R.string.quick_on : R.string.quick_off);
		return mm.getString(QuickSettings.buttonName(id));
	}

	private void layoutButton() {
		float width = 34 * dp, height = 48 * dp;
		int[] place = settings.place(true, isUpright());
		float left, middle;
		if (dragging && pressed == BUTTON) {
			left = x - grabX - width / 2;
			middle = y - grabY;
			right = x > area.centerX();
		} else if (place != null) {
			left = area.left + area.width() * place[0] / 1000 - width / 2;
			middle = area.top + area.height() * place[1] / 1000;
			right = place[0] > 500;
		} else {
			// by itself it is at the left side of the picture, away from the pad
			left = area.left;
			middle = isUpright() ? picture.top + picture.height() * .6f : area.top + area.height() * .53f;
			right = false;
		}
		left = within(left, area.left, area.right - width);
		middle = within(middle, area.top + height / 2, area.bottom - height / 2);
		button.set(left, middle - height / 2, left + width, middle + height / 2);
	}

	private void layoutPanel() {
		cells.clear();
		List<Integer> ids = new ArrayList<>();
		for (QuickSettings.Item item : settings.buttons) if (item.shown) ids.add(item.id);
		boolean slider = ids.contains(QuickSettings.SPEED);
		int columns = Math.max(slider ? 3 : 1, Math.min(isUpright() ? 4 : 6, ids.size())), rows = Math.max(1, (ids.size() + columns - 1) / columns);
		float space = 6 * dp, cellWidth = 64 * dp, bar = slider ? 46 * dp : 0;
		text(13);
		for (int id : ids) cellWidth = Math.max(cellWidth, paint.measureText(label(id)) + 8 * dp);
		cellWidth = Math.min(cellWidth, (area.width() - 2 * space - 8 * dp) / (columns + 1));
		float cellHeight = Math.min(78 * dp, (area.height() - 2 * space - bar - 8 * dp) / rows);
		float width = (columns + 1) * cellWidth + 2 * space, height = rows * cellHeight + bar + 2 * space;
		float left = within(right ? button.right - width : button.left, area.left + 4 * dp, area.right - 4 * dp - width);
		float top = within(button.centerY() - cellHeight / 2 - space, area.top + 4 * dp, area.bottom - 4 * dp - height);
		panel.set(left, top, left + width, top + height);
		int back = right ? columns : 0;
		cells.add(new Cell(cell(back, 0, cellWidth, cellHeight, space), BACK_CELL));
		for (int i = 0; i < ids.size(); i++) {
			int column = i % columns;
			cells.add(new Cell(cell(right ? column : column + 1, i / columns, cellWidth, cellHeight, space), ids.get(i)));
		}
		track.setEmpty();
		if (slider) track.set(left + 62 * dp, panel.bottom - space - bar, panel.right - 22 * dp, panel.bottom - space);
	}

	private RectF cell(int column, int row, float width, float height, float space) {
		float left = panel.left + space + column * width, top = panel.top + space + row * height;
		return new RectF(left, top, left + width, top + height);
	}

	private void text(float size) {
		paint.setStyle(Paint.Style.FILL);
		paint.setTypeface(Typeface.DEFAULT);
		paint.setTextAlign(Paint.Align.LEFT);
		paint.setTextSize(size * dp);
	}

	private static int faded(int color, float alpha) {
		return (Math.round((color >>> 24) * alpha) << 24) | (color & 0xffffff);
	}

	// ---- drawing ----

	@Override
	protected void onDraw(Canvas canvas) {
		if (!shown) return;
		findArea();
		if (settings.information) drawLine(canvas);
		else line.setEmpty();
		if (settings.button) {
			layoutButton();
			if (expanded) drawPanel(canvas);
			else drawButton(canvas);
		}
		long since = SystemClock.uptimeMillis() - flash;
		if (flash != 0 && since < 220) {
			paint.setStyle(Paint.Style.FILL);
			paint.setColor(faded(0xffffffff, .7f * (1 - since / 220f)));
			canvas.drawRect(picture, paint);
			postInvalidateOnAnimation();
		}
	}

	private void drawButton(Canvas canvas) {
		float alpha = settings.alpha / 100f;
		boolean held = pressed == BUTTON;
		paint.setStyle(Paint.Style.FILL);
		paint.setColor(faded(0xff030811, (held ? .85f : .45f) * alpha));
		canvas.drawRoundRect(button, 8 * dp, 8 * dp, paint);
		paint.setColor(faded(held ? ACCENT : 0xffb4c2d6, alpha));
		icons.draw(canvas, right ? QuickIcons.LEFT : QuickIcons.RIGHT, button.centerX(), button.centerY(), 22 * dp, paint);
	}

	private void drawPanel(Canvas canvas) {
		layoutPanel();
		paint.setStyle(Paint.Style.FILL);
		paint.setColor(0xe0060d1a);
		canvas.drawRoundRect(panel, 10 * dp, 10 * dp, paint);
		for (Cell cell : cells) {
			boolean held = pressed == cell.id;
			boolean on = (cell.id == QuickSettings.SPEED && speed != 100) || (cell.id == QuickSettings.INFORMATION && settings.information);
			float middle = cell.box.centerX(), top = cell.box.top + 9 * dp + 18 * dp;
			paint.setColor(held || on ? ACCENT : CIRCLE);
			canvas.drawCircle(middle, top, 18 * dp, paint);
			paint.setColor(INK);
			String icon = cell.id == BACK_CELL ? (right ? QuickIcons.RIGHT : QuickIcons.LEFT)
				: cell.id == QuickSettings.SOUND && Emulator.getValue(Emulator.GAME_SILENT) == 1 ? QuickIcons.SILENT : QuickSettings.icon(cell.id);
			icons.draw(canvas, icon, middle, top, 21 * dp, paint);
			if (cell.id == BACK_CELL) continue;
			text(13);
			paint.setTextAlign(Paint.Align.CENTER);
			String label = label(cell.id);
			float width = paint.measureText(label), room = cell.box.width() - 3 * dp;
			if (width > room) paint.setTextSize(paint.getTextSize() * room / width);
			paint.setColor(held || on ? ACCENT : TEXT);
			canvas.drawText(label, middle, top + 18 * dp + 17 * dp, paint);
		}
		if (track.isEmpty()) return;
		float y = track.centerY(), at = track.left + track.width() * QuickSettings.position(speed), usual = track.left + track.width() * QuickSettings.position(100);
		text(14);
		paint.setTypeface(Typeface.DEFAULT_BOLD);
		paint.setColor(speed == 100 ? TEXT : ACCENT);
		canvas.drawText(QuickSettings.speedText(speed), panel.left + 14 * dp, y + 5 * dp, paint);
		RectF bar = new RectF(track.left, y - 2.5f * dp, track.right, y + 2.5f * dp);
		paint.setColor(0xff34435c);
		canvas.drawRoundRect(bar, 2.5f * dp, 2.5f * dp, paint);
		bar.left = Math.min(at, usual);
		bar.right = Math.max(at, usual);
		paint.setColor(ACCENT);
		canvas.drawRect(bar, paint);
		paint.setColor(CIRCLE);
		canvas.drawRect(usual - dp, y - 8 * dp, usual + dp, y + 8 * dp, paint);
		paint.setColor(speed == 100 ? 0xffdfe6f0 : ACCENT);
		canvas.drawCircle(at, y, (pressed == SLIDER ? 12 : 9) * dp, paint);
	}

	private void drawLine(Canvas canvas) {
		if (information.isEmpty()) {
			line.setEmpty();
			return;
		}
		String between = "  |  ";
		text(12);
		float width = 0;
		for (int i = 0; i < information.size(); i++) {
			String[] part = information.get(i);
			width += (i == 0 ? 0 : paint.measureText(between)) + paint.measureText(part[0].isEmpty() ? part[1] : part[0] + " " + part[1]);
		}
		float padding = 10 * dp, room = area.width() - 8 * dp - 2 * padding;
		if (width > room) {
			paint.setTextSize(paint.getTextSize() * room / width);
			width = room;
		}
		float height = paint.getTextSize() + 10 * dp, left, top;
		width += 2 * padding;
		int[] place = settings.place(false, isUpright());
		if (dragging && pressed == LINE) {
			left = x - grabX - width / 2;
			top = y - grabY - height / 2;
		} else if (place != null) {
			left = area.left + area.width() * place[0] / 1000 - width / 2;
			top = area.top + area.height() * place[1] / 1000 - height / 2;
		} else {
			left = settings.corner == QuickSettings.TOP_LEFT ? area.left + 8 * dp : settings.corner == QuickSettings.TOP_RIGHT ? area.right - 8 * dp - width : area.centerX() - width / 2;
			top = settings.corner == QuickSettings.BOTTOM ? Math.min(picture.bottom, area.bottom) - 8 * dp - height : area.top + 8 * dp;
		}
		left = within(left, area.left, area.right - width);
		top = within(top, area.top, area.bottom - height);
		line.set(left, top, left + width, top + height);
		paint.setColor(pressed == LINE ? 0xa6000000 : 0x66000000);
		canvas.drawRoundRect(line, 8 * dp, 8 * dp, paint);
		float at = left + padding, base = line.centerY() + paint.getTextSize() * .36f;
		for (int i = 0; i < information.size(); i++) {
			String[] part = information.get(i);
			if (i > 0) at = write(canvas, between, at, base, 0x99ffffff);
			if (!part[0].isEmpty()) at = write(canvas, part[0] + " ", at, base, 0xffffffff);
			at = write(canvas, part[1], at, base, part.length > 2 ? GREEN : 0xffffffff);
		}
	}

	/** With a dark edge, to be read over any picture. */
	private float write(Canvas canvas, String text, float x, float y, int color) {
		paint.setStyle(Paint.Style.STROKE);
		paint.setStrokeWidth(2 * dp);
		paint.setColor(0xb3000000);
		canvas.drawText(text, x, y, paint);
		paint.setStyle(Paint.Style.FILL);
		paint.setColor(color);
		canvas.drawText(text, x, y, paint);
		return x + paint.measureText(text);
	}

	// ---- touches ----

	@Override
	public boolean onTouchEvent(MotionEvent event) {
		if (!shown) return false;
		x = event.getX();
		y = event.getY();
		switch (event.getActionMasked()) {
			case MotionEvent.ACTION_DOWN:
				return down();
			case MotionEvent.ACTION_MOVE:
				move();
				return true;
			case MotionEvent.ACTION_UP:
				move();
				up(true);
				return true;
			case MotionEvent.ACTION_CANCEL:
				up(false);
				return true;
			default:
				return true;
		}
	}

	private boolean down() {
		downX = x;
		downY = y;
		dragging = false;
		pressed = NONE;
		if (settings.button && expanded) {
			if (!track.isEmpty() && y >= track.top && y < panel.bottom && x >= panel.left && x < panel.right) {
				pressed = SLIDER;
				slide();
			} else {
				for (Cell cell : cells) if (cell.box.contains(x, y)) pressed = cell.id;
				if (pressed == NONE && panel.contains(x, y)) pressed = PANEL;
				if (pressed == NONE) {
					// folds it, and is for the game or the pad below at the same time
					expanded = false;
					invalidate();
					return false;
				}
			}
		} else if (settings.button && x >= button.left - 6 * dp && x <= button.right + 6 * dp && y >= button.top && y <= button.bottom) {
			pressed = BUTTON;
			grabX = x - button.centerX();
			grabY = y - button.centerY();
		}
		if (pressed == NONE && settings.information && line.contains(x, y)) {
			pressed = LINE;
			grabX = x - line.centerX();
			grabY = y - line.centerY();
		}
		if (pressed == NONE) return false;
		invalidate();
		return true;
	}

	private void move() {
		if (pressed == SLIDER) {
			slide();
		} else if (pressed == BUTTON || pressed == LINE) {
			float far = (pressed == BUTTON ? 14 : 8) * dp;
			if (Math.abs(x - downX) > far || Math.abs(y - downY) > far) dragging = true;
			if (dragging) invalidate();
		} else if (pressed != NONE && pressed != PANEL) {
			// a finger that slips off a button doesn't mean it
			for (Cell cell : cells) if (cell.id == pressed && !cell.box.contains(x, y)) {
				pressed = PANEL;
				invalidate();
			}
		}
	}

	private void slide() {
		setSpeed(QuickSettings.speedAt((x - track.left) / track.width()));
	}

	private void setSpeed(int wanted) {
		speedChanged = SystemClock.uptimeMillis();
		if (wanted != speed) {
			speed = wanted;
			Emulator.setValue(Emulator.QUICK_COMMAND, 1000 + speed);
		}
		invalidate();
	}

	private void up(boolean meant) {
		int was = pressed;
		pressed = NONE;
		if (was == BUTTON || was == LINE) {
			if (dragging) {
				RectF box = was == BUTTON ? button : line;
				float across = box.centerX();
				// let go near a side it stays there
				if (was == BUTTON && across - area.left < 40 * dp) across = area.left;
				if (was == BUTTON && area.right - across < 40 * dp) across = area.right;
				settings.setPlace(was == BUTTON, isUpright(), Math.round((across - area.left) * 1000 / Math.max(1, area.width())), Math.round((box.centerY() - area.top) * 1000 / Math.max(1, area.height())));
			} else if (meant && was == BUTTON) {
				speed = Emulator.getValue(Emulator.GAME_SPEED);
				expanded = true;
				tick();
			} else if (meant) {
				QuickActions.showPage(mm, false);
			}
			dragging = false;
		} else if (was == SLIDER) {
			if (speed != 100) {
				settings.lastSpeed = speed;
				settings.write();
			}
		} else if (was == BACK_CELL && meant) {
			expanded = false;
		} else if (was == QuickSettings.SPEED && meant) {
			setSpeed(speed == 100 ? settings.lastSpeed : 100);
		} else if (was == QuickSettings.INFORMATION && meant) {
			settings.information = !settings.information;
			settings.write();
			lastTime = 0;
			tick();
		} else if (was > 0 && meant) {
			// going back is often done several times, and one wants to see what the sound is like
			if (was != QuickSettings.BACK && was != QuickSettings.SOUND) expanded = false;
			QuickActions.run(mm, was);
			if (was == QuickSettings.SOUND) handler.postDelayed(this::invalidate, 80);
		}
		invalidate();
	}
}
