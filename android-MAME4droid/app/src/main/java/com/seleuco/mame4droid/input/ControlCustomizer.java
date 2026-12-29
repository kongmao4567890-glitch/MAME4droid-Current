/*
 * This file is part of MAME4droid.
 *
 * Copyright (C) 2026 David Valdeita (Seleuco)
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
 *
 * Linking MAME4droid statically or dynamically with other modules is
 * making a combined work based on MAME4droid. Thus, the terms and
 * conditions of the GNU General Public License cover the whole
 * combination.
 *
 * In addition, as a special exception, the copyright holders of MAME4droid
 * give you permission to combine MAME4droid with free software programs
 * or libraries that are released under the GNU LGPL and with code included
 * in the standard release of MAME under the MAME License (or modified
 * versions of such code, with unchanged license). You may copy and
 * distribute such a system following the terms of the GNU GPL for MAME4droid
 * and the licenses of the other code concerned, provided that you include
 * the source code of that other code when and as the GNU GPL requires
 * distribution of source code.
 *
 * Note that people who make modified versions of MAME4idroid are not
 * obligated to grant this special exception for their modified versions; it
 * is their choice whether to do so. The GNU General Public License
 * gives permission to release a modified version without this exception;
 * this exception also makes it possible to release a modified version
 * which carries forward this exception.
 *
 * MAME4droid is dual-licensed: Alternatively, you can license MAME4droid
 * under a MAME license, as set out in http://mamedev.org/
 */

package com.seleuco.mame4droid.input;

import java.util.ArrayList;
import android.content.res.Configuration;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.os.Handler;
import android.os.Looper;
import android.view.MotionEvent;

import com.seleuco.mame4droid.Emulator;
import com.seleuco.mame4droid.MAME4droid;
import com.seleuco.mame4droid.R;
import com.seleuco.mame4droid.helpers.PrefsHelper;

/**
 * Moves the buttons and the stick to wherever the player wants them, and makes them larger or smaller.
 * The layout is kept for each way to hold the phone. A card with what can be done lies over it all; it
 * can be dragged out of the way.
 */
public class ControlCustomizer {

	private static boolean enabled = false;

	// a size is kept like the place of a control, with this added to its type
	private static final int SIZE = 100;

	protected MAME4droid mm = null;

	public static void setEnabled(boolean enabled) {
		ControlCustomizer.enabled = enabled;
	}

	public static boolean isEnabled() {
		return enabled;
	}

	public void setMAME4droid(MAME4droid value) {
		mm = value;
	}

	//---------------------------------------------------------------- what is kept

	private boolean isUpright() {
		return mm.getMainHelper().getscrOrientation() != Configuration.ORIENTATION_LANDSCAPE;
	}

	private String getSaved() {
		return !isUpright() ? mm.getPrefsHelper().getDefinedControlLayoutLand()
			: Emulator.isPortraitFull() ? mm.getPrefsHelper().getDefinedControlLayoutPortrait() : mm.getPrefsHelper().getDefinedControlLayoutPanel();
	}

	private void save() {
		StringBuilder text = new StringBuilder();
		for (InputValue iv : values()) {
			if (iv.getXoff() != 0 || iv.getYoff() != 0)
				append(text, iv.getType(), iv.getValue(), iv.getXoff(), iv.getYoff());
			if (iv.getScale() != 100)
				append(text, SIZE + iv.getType(), iv.getValue(), iv.getScale(), 0);
		}
		if (!isUpright()) mm.getPrefsHelper().setDefinedControlLayoutLand(text.toString());
		else if (Emulator.isPortraitFull()) mm.getPrefsHelper().setDefinedControlLayoutPortrait(text.toString());
		else mm.getPrefsHelper().setDefinedControlLayoutPanel(text.toString());
	}

	private static void append(StringBuilder text, int type, int value, int x, int y) {
		if (text.length() != 0) text.append(',');
		text.append(type).append(',').append(value).append(',').append(x).append(',').append(y);
	}

	/** Puts everything where the player had it. */
	public void readDefinedControlLayout() {
		items.clear();
		ArrayList<InputValue> values = values();
		String saved = getSaved();
		if (saved != null && !saved.isEmpty()) {
			String[] tokens = saved.split(",");
			for (int i = 0; i + 3 < tokens.length; i += 4) {
				try {
					int type = Integer.parseInt(tokens[i].trim()), value = Integer.parseInt(tokens[i + 1].trim());
					int x = Integer.parseInt(tokens[i + 2].trim()), y = Integer.parseInt(tokens[i + 3].trim());
					for (InputValue iv : values) {
						if (iv.getValue() != value) continue;
						if (iv.getType() == type) iv.setOffset(x, y);
						else if (iv.getType() + SIZE == type) iv.setScale(x, isStick(iv) ? stick(values) : null);
					}
				} catch (NumberFormatException e) {
					e.printStackTrace();
				}
			}
		}
		placeStick();
		mm.getInputView().invalidate();
	}

	private ArrayList<InputValue> values() {
		ArrayList<InputValue> values = mm.getInputHandler().getTouchController().getAllInputData();
		return (values != null) ? values : new ArrayList<InputValue>();
	}

	private static boolean isStick(InputValue iv) {
		return iv.getType() == TouchController.TYPE_STICK_RECT || iv.getType() == TouchController.TYPE_STICK_IMG || iv.getType() == TouchController.TYPE_ANALOG_RECT;
	}

	// all that belongs to the stick is sized about the middle of this
	private static InputValue stick(ArrayList<InputValue> values) {
		for (InputValue iv : values) {
			if (iv.getType() == TouchController.TYPE_ANALOG_RECT) return iv;
		}
		return null;
	}

	private void placeStick() {
		InputValue stick = stick(values());
		if (stick != null) mm.getInputHandler().getTouchStick().setStickArea(stick.getRect());
	}

	//---------------------------------------------------------------- what can be moved

	private static class Item {
		InputValue shown;                                       // what is seen of it
		final ArrayList<InputValue> parts = new ArrayList<>();  // and all that goes with it
		String name;
		boolean number;                                         // one of the numbered buttons
	}

	private final ArrayList<Item> items = new ArrayList<>();
	private final ArrayList<int[]> undos = new ArrayList<>();
	private int[] before = null;
	private Item selected = null, dragged = null;

	private ArrayList<Item> items() {
		if (!items.isEmpty()) return items;
		ArrayList<InputValue> values = values();
		boolean cross = mm.getPrefsHelper().getControllerType() == PrefsHelper.PREF_DIGITAL_DPAD;
		Item stick = new Item();
		stick.name = mm.getString(R.string.pad_stick);
		for (InputValue iv : values) {
			if (isStick(iv)) {
				stick.parts.add(iv);
				if (iv.getType() == (cross ? TouchController.TYPE_STICK_IMG : TouchController.TYPE_ANALOG_RECT)) stick.shown = iv;
			} else if (iv.getType() == TouchController.TYPE_BUTTON_IMG && iv.getRect().width() > 0) {
				Item item = new Item();
				item.shown = iv;
				item.parts.add(iv);
				for (InputValue other : values) {
					if (other.getType() == TouchController.TYPE_BUTTON_RECT && other.getValue() == iv.getValue()) item.parts.add(other);
				}
				int button = iv.getValue();
				item.number = button != IController.BTN_EXIT && button != IController.BTN_OPTION && button != IController.BTN_COIN && button != IController.BTN_START;
				item.name = mm.getInputView().getButtonName(button);
				items.add(item);
			}
		}
		if (stick.shown != null) items.add(stick);
		selected = dragged = null;
		undos.clear();
		before = state();
		return items;
	}

	private int[] state() {
		ArrayList<InputValue> values = values();
		int[] state = new int[3 * values.size()];
		int n = 0;
		for (InputValue iv : values) {
			state[n++] = iv.getXoff();
			state[n++] = iv.getYoff();
			state[n++] = iv.getScale();
		}
		return state;
	}

	private void restore(int[] state) {
		ArrayList<InputValue> values = values();
		if (state == null || state.length != 3 * values.size()) return;
		InputValue stick = stick(values);
		int n = 0;
		for (InputValue iv : values) {
			iv.setOffset(state[n], state[n + 1]);
			iv.setScale(state[n + 2], isStick(iv) ? stick : null);
			n += 3;
		}
		placeStick();
	}

	private void remember() {
		undos.add(state());
		if (undos.size() > 100) undos.remove(0);
	}

	private void moveTo(Item item, int x, int y) {
		// all of it stays on the display
		Rect r = item.shown.getRect();
		int width = mm.getInputView().getWidth(), height = mm.getInputView().getHeight();
		x = Math.max(r.width() / 2, Math.min(width - r.width() / 2, x));
		y = Math.max(r.height() / 2, Math.min(height - r.height() / 2, y));
		int dx = x - r.centerX(), dy = y - r.centerY();
		if (dx == 0 && dy == 0) return;
		for (InputValue part : item.parts) part.setOffset(part.getXoff() + dx, part.getYoff() + dy);
		if (isStick(item.shown)) placeStick();
	}

	/** All of it together, as far as nothing leaves the display. */
	private void moveAll(int dx, int dy) {
		int width = mm.getInputView().getWidth(), height = mm.getInputView().getHeight();
		for (Item item : items()) {
			Rect r = item.shown.getRect();
			dx = Math.max(-r.left, Math.min(width - r.right, dx));
			dy = Math.max(-r.top, Math.min(height - r.bottom, dy));
		}
		for (Item item : items()) {
			for (InputValue part : item.parts) part.setOffset(part.getXoff() + dx, part.getYoff() + dy);
		}
		placeStick();
	}

	private void resize(int step) {
		remember();
		InputValue stick = stick(values());
		for (Item item : items()) {
			if (selected != null ? item != selected : !item.number) continue;
			int size = Math.max(50, Math.min(200, item.shown.getScale() + step));
			for (InputValue part : item.parts) part.setScale(size, isStick(part) ? stick : null);
			Rect r = item.shown.getRect();
			moveTo(item, r.centerX(), r.centerY());
			if (isStick(item.shown)) placeStick();
		}
	}

	/** The display has another size now, or was turned: nothing may be out of reach. */
	public void sizeChanged() {
		int width = mm.getInputView().getWidth(), height = mm.getInputView().getHeight();
		if (width <= 0 || height <= 0) return;
		InputValue stick = stick(values());
		for (InputValue iv : values()) {
			if (iv.getXoff() == 0 && iv.getYoff() == 0 || iv.getType() != TouchController.TYPE_BUTTON_IMG && iv != stick) continue;
			Rect r = iv.getRect();
			int x = r.centerX(), y = r.centerY(), dx = Math.max(0, Math.min(width, x)) - x, dy = Math.max(0, Math.min(height, y)) - y;
			if (dx == 0 && dy == 0) continue;
			for (InputValue part : values()) {
				if (iv == stick ? isStick(part) : (!isStick(part) && part.getValue() == iv.getValue() && (part.getType() == TouchController.TYPE_BUTTON_IMG || part.getType() == TouchController.TYPE_BUTTON_RECT)))
					part.setOffset(part.getXoff() + dx, part.getYoff() + dy);
			}
		}
		placeStick();
		cardSet = false;
	}

	//---------------------------------------------------------------- lines that hold on to what is dragged near them

	private boolean snap = true;
	private int guideX = -1, guideY = -1;

	private void drag(Item item, int x, int y) {
		guideX = guideY = -1;
		if (snap) {
			Rect r = item.shown.getRect();
			int reach = px(7), bestX = reach + 1, bestY = reach + 1, toX = x, toY = y;
			int halfWidth = r.width() / 2, halfHeight = r.height() / 2, middle = mm.getInputView().getWidth() / 2;
			if (Math.abs(x - middle) < bestX) {
				bestX = Math.abs(x - middle);
				toX = guideX = middle;
			}
			for (Item other : items()) {
				if (other == item) continue;
				Rect o = other.shown.getRect();
				int[] linesX = { o.centerX(), o.left, o.right }, partsX = { 0, -halfWidth, halfWidth };
				int[] linesY = { o.centerY(), o.top, o.bottom }, partsY = { 0, -halfHeight, halfHeight };
				for (int i = 0; i < 3; i++) {
					int far = Math.abs(x + partsX[i] - linesX[i]);
					if (far < bestX) {
						bestX = far;
						toX = linesX[i] - partsX[i];
						guideX = linesX[i];
					}
					far = Math.abs(y + partsY[i] - linesY[i]);
					if (far < bestY) {
						bestY = far;
						toY = linesY[i] - partsY[i];
						guideY = linesY[i];
					}
				}
			}
			x = toX;
			y = toY;
		}
		moveTo(item, x, y);
	}

	//---------------------------------------------------------------- the card

	private static final int LEFT = 0, RIGHT = 1, UP = 2, DOWN = 3, SMALLER = 4, LARGER = 5, SNAP = 6, UNDO = 7, RESET = 8, CANCEL = 9, DONE = 10, ACTIONS = 11;

	private final RectF card = new RectF();
	private final RectF[] places = new RectF[ACTIONS];
	private boolean cardSet = false;
	private float cardX, cardY;

	private int px(float dp) {
		return Math.round(dp * mm.getResources().getDisplayMetrics().density);
	}

	private void placeCard() {
		int width = mm.getInputView().getWidth(), height = mm.getInputView().getHeight();
		float w = Math.min(width - px(16), px(344)), h = px(168);
		if (!cardSet) {
			// above the buttons, where the picture is
			cardSet = true;
			cardX = (width - w) / 2;
			cardY = isUpright() ? height * .14f : (height - h) / 2;
		}
		cardX = Math.max(0, Math.min(width - w, cardX));
		cardY = Math.max(0, Math.min(height - h, cardY));
		card.set(cardX, cardY, cardX + w, cardY + h);
		float pad = px(14), left = card.left + pad, right = card.right - pad, size = px(42), top = card.top + px(62), gap = (right - left - 6 * size) / 7;
		for (int i = 0; i < 6; i++) {
			float x = left + i * (size + gap) + (i > 3 ? 2 * gap : 0);
			place(i, x, top, x + size, top + size);
		}
		float chip = px(34), space = px(7), each = (right - left - 4 * space) / 5;
		top = card.bottom - pad - chip;
		for (int i = SNAP; i <= DONE; i++) {
			float x = left + (i - SNAP) * (each + space);
			place(i, x, top, x + each, top + chip);
		}
	}

	private void place(int action, float l, float t, float r, float b) {
		if (places[action] == null) places[action] = new RectF();
		places[action].set(l, t, r, b);
	}

	/** So far in a lower corner that phones may take it for the hand that holds them. */
	private boolean isInCorner(Item item) {
		Rect r = item.shown.getRect();
		return r.bottom > mm.getInputView().getHeight() - px(30) && (r.right > mm.getInputView().getWidth() - px(12) || r.left < px(12));
	}

	private boolean can(int action) {
		return action != UNDO || !undos.isEmpty();
	}

	private void act(int action) {
		if (!can(action)) return;
		switch (action) {
			case LEFT: case RIGHT: case UP: case DOWN: {
				int step = Math.max(1, px(1));
				int dx = action == LEFT ? -step : action == RIGHT ? step : 0, dy = action == UP ? -step : action == DOWN ? step : 0;
				if (selected == null) {
					moveAll(dx, dy);
				} else {
					Rect r = selected.shown.getRect();
					moveTo(selected, r.centerX() + dx, r.centerY() + dy);
				}
				break;
			}
			case SMALLER: resize(-10); break;
			case LARGER: resize(10); break;
			case SNAP: snap = !snap; break;
			case UNDO: restore(undos.remove(undos.size() - 1)); break;
			case RESET: {
				remember();
				selected = null;
				InputValue stick = stick(values());
				for (InputValue iv : values()) {
					iv.setOffset(0, 0);
					iv.setScale(100, isStick(iv) ? stick : null);
				}
				placeStick();
				break;
			}
			case CANCEL: finish(false); break;
			case DONE: finish(true); break;
		}
		mm.getInputView().invalidate();
	}

	/** Back to the game. */
	public void finish(boolean keep) {
		if (!enabled) return;
		handler.removeCallbacks(again);
		if (keep) save();
		else restore(before);
		enabled = false;
		selected = dragged = null;
		items.clear();
		undos.clear();
		mm.getInputHandler().resetInput(true);
		mm.getMainHelper().updateMAME4droid();
		mm.getEmuView().requestFocus();
		Emulator.resume();
	}

	/** From the menu, while a game is on or not. */
	public void start() {
		mm.getInputHandler().resetInput(true);
		items.clear();
		cardSet = false;
		enabled = true;
		Emulator.pause();
		mm.getMainHelper().updateMAME4droid();
	}

	//---------------------------------------------------------------- fingers

	private final Handler handler = new Handler(Looper.getMainLooper());
	private int finger = -1, held = -1, downX, downY, fromX, fromY;
	private boolean cardDragged = false, allDragged = false, moved = false;

	// an arrow goes on as long as it is held
	private final Runnable again = new Runnable() {
		@Override
		public void run() {
			if (held < 0 || held > DOWN || !enabled) return;
			act(held);
			handler.postDelayed(this, 45);
		}
	};

	private Item itemAt(int x, int y) {
		Item found = null;
		double best = 0;
		for (Item item : items()) {
			Rect r = item.shown.getRect();
			if (!r.contains(x, y)) continue;
			double far = Math.hypot(x - r.centerX(), y - r.centerY()) / r.width();
			if (found == null || far < best) {
				found = item;
				best = far;
			}
		}
		return found;
	}

	public void handleMotion(MotionEvent event) {
		switch (event.getActionMasked()) {
			case MotionEvent.ACTION_DOWN: {
				finger = event.getPointerId(0);
				int x = downX = (int) event.getX(0), y = downY = (int) event.getY(0);
				moved = cardDragged = allDragged = false;
				held = -1;
				dragged = null;
				items();
				placeCard();
				if (card.contains(x, y)) {
					for (int i = 0; i < ACTIONS; i++) {
						if (places[i].contains(x, y)) held = i;
					}
					if (held < 0) {
						cardDragged = true;
						fromX = Math.round(cardX);
						fromY = Math.round(cardY);
					} else if (held <= DOWN && can(held)) {
						remember();
						act(held);
						handler.postDelayed(again, 350);
					}
				} else {
					selected = dragged = itemAt(x, y);
					if (dragged != null) {
						Rect r = dragged.shown.getRect();
						fromX = r.centerX();
						fromY = r.centerY();
					} else {
						// between them: all of it goes along
						allDragged = true;
						fromX = x;
						fromY = y;
					}
				}
				mm.getInputView().invalidate();
				break;
			}

			case MotionEvent.ACTION_MOVE: {
				int index = event.findPointerIndex(finger);
				if (index < 0) break;
				int dx = (int) event.getX(index) - downX, dy = (int) event.getY(index) - downY;
				if (!moved && Math.abs(dx) + Math.abs(dy) < px(5)) break; // a tap to choose it
				if (dragged != null) {
					if (!moved) remember();
					moved = true;
					drag(dragged, fromX + dx, fromY + dy);
				} else if (allDragged) {
					if (!moved) remember();
					moved = true;
					moveAll(downX + dx - fromX, downY + dy - fromY);
					fromX = downX + dx;
					fromY = downY + dy;
				} else if (cardDragged) {
					moved = true;
					cardX = fromX + dx;
					cardY = fromY + dy;
				} else {
					break;
				}
				mm.getInputView().invalidate();
				break;
			}

			case MotionEvent.ACTION_POINTER_UP:
				if (event.getPointerId(event.getActionIndex()) != finger) break;
				release(-1, -1);
				break;

			case MotionEvent.ACTION_UP:
				release((int) event.getX(0), (int) event.getY(0));
				break;

			case MotionEvent.ACTION_CANCEL:
				release(-1, -1);
				break;
		}
	}

	private void release(int x, int y) {
		handler.removeCallbacks(again);
		int action = held;
		finger = held = -1;
		dragged = null;
		cardDragged = allDragged = false;
		guideX = guideY = -1;
		if (action > DOWN && places[action].contains(x, y)) act(action);
		mm.getInputView().invalidate();
	}

	//---------------------------------------------------------------- how it looks

	private static final int TEXT = 0xffe8defa, SOFT = 0xffa996cc, YELLOW = 0xffffd400, CHIP = 0x1affffff;

	private final Paint paint = new Paint();
	private final RectF box = new RectF();
	private final Path path = new Path();

	private Paint fill(int color) {
		paint.reset();
		paint.setAntiAlias(true);
		paint.setColor(color);
		return paint;
	}

	private Paint line(int color, float width) {
		fill(color);
		paint.setStyle(Paint.Style.STROKE);
		paint.setStrokeWidth(Math.max(1, width));
		paint.setStrokeCap(Paint.Cap.ROUND);
		paint.setStrokeJoin(Paint.Join.ROUND);
		return paint;
	}

	private void text(Canvas canvas, String text, float x, float y, float size, float room, int color, boolean bold, boolean middle) {
		fill(color);
		paint.setTypeface(bold ? Typeface.DEFAULT_BOLD : Typeface.DEFAULT);
		paint.setTextAlign(middle ? Paint.Align.CENTER : Paint.Align.LEFT);
		paint.setTextSize(size);
		float width = paint.measureText(text);
		if (width > room) paint.setTextSize(size * room / width);
		canvas.drawText(text, x, y - (paint.ascent() + paint.descent()) / 2, paint);
	}

	public void draw(Canvas canvas) {
		if (canvas == null) return;
		items();
		placeCard();
		int width = mm.getInputView().getWidth(), height = mm.getInputView().getHeight();

		// frames around all that can be moved
		for (Item item : items) {
			Rect r = item.shown.getRect();
			box.set(r);
			boolean on = item == selected || allDragged && moved;
			if (on) canvas.drawRoundRect(box, px(10), px(10), fill(0x26ffd400));
			canvas.drawRoundRect(box, px(10), px(10), line(0x66000000, px(on ? 4 : 2)));
			canvas.drawRoundRect(box, px(10), px(10), line(on ? YELLOW : 0x8cffffff, px(on ? 2 : 1)));
		}
		if (guideX >= 0) canvas.drawLine(guideX, 0, guideX, height, line(YELLOW, px(1)));
		if (guideY >= 0) canvas.drawLine(0, guideY, width, guideY, line(YELLOW, px(1)));

		// the card
		canvas.drawRoundRect(card, px(18), px(18), fill(0xf2150c29));
		paint.setShader(new LinearGradient(0, card.top, 0, card.bottom, 0xf22d1d50, 0xf2180e2f, Shader.TileMode.CLAMP));
		canvas.drawRoundRect(card, px(18), px(18), paint);
		canvas.drawRoundRect(card, px(18), px(18), line(0xff5b4190, px(1)));
		canvas.drawRoundRect(card.centerX() - px(18), card.top + px(6), card.centerX() + px(18), card.top + px(9), px(2), px(2), fill(0x66ffffff));

		float left = card.left + px(16), room = card.width() - px(32);
		String size = "";
		if (selected != null) size = "  " + selected.shown.getScale() + "%";
		text(canvas, selected != null ? selected.name + size : mm.getString(R.string.pad_edit_title), left, card.top + px(25), px(16), room, TEXT, true, false);
		boolean corner = selected != null && isInCorner(selected);
		text(canvas, mm.getString(corner ? R.string.pad_edit_corner : selected != null ? R.string.pad_edit_chosen : R.string.pad_edit_hint), left, card.top + px(46), px(12), room, corner ? YELLOW : SOFT, false, false);

		for (int i = 0; i < ACTIONS; i++) {
			RectF r = places[i];
			boolean on = can(i), down = held == i && on;
			float radius = r.height() / 2;
			int ink = !on ? 0x59e8defa : TEXT;
			if (i == DONE) {
				canvas.drawRoundRect(r, radius, radius, fill(down ? 0xffc9a700 : YELLOW));
				ink = 0xff241a00;
			} else {
				canvas.drawRoundRect(r, radius, radius, fill(down ? 0x4dffffff : (i == SNAP && snap) ? 0x40ffd400 : CHIP));
				if (i == SNAP && snap) ink = YELLOW;
			}
			float x = r.centerX(), y = r.centerY(), s = px(6);
			if (i <= DOWN) {
				float ux = i == LEFT ? -1 : i == RIGHT ? 1 : 0, uy = i == UP ? -1 : i == DOWN ? 1 : 0;
				path.reset();
				path.moveTo(x - ux * s * .5f - uy * s, y - uy * s * .5f + ux * s);
				path.lineTo(x + ux * s * .5f, y + uy * s * .5f);
				path.lineTo(x - ux * s * .5f + uy * s, y - uy * s * .5f - ux * s);
				canvas.drawPath(path, line(ink, px(2.2f)));
			} else if (i <= LARGER) {
				canvas.drawLine(x - s, y, x + s, y, line(ink, px(2.2f)));
				if (i == LARGER) canvas.drawLine(x, y - s, x, y + s, line(ink, px(2.2f)));
			} else {
				int label = i == SNAP ? R.string.pad_edit_snap : i == UNDO ? R.string.pad_edit_undo : i == RESET ? R.string.pad_edit_reset : i == CANCEL ? R.string.pad_edit_cancel : R.string.pad_edit_done;
				text(canvas, mm.getString(label), x, y, px(13), r.width() - px(10), ink, i == DONE, true);
			}
		}
	}
}
