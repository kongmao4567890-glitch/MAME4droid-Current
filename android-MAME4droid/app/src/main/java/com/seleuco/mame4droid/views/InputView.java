/*
 * This file is part of MAME4droid.
 *
 * Copyright (C) 2025 David Valdeita (Seleuco)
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

package com.seleuco.mame4droid.views;

import java.util.ArrayList;

import android.content.Context;
import android.content.res.Configuration;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Paint.Style;
import android.graphics.Rect;
import android.graphics.RectF;
import android.animation.ValueAnimator;
import android.view.View;
import android.graphics.drawable.BitmapDrawable;
import android.graphics.drawable.Drawable;
import android.util.AttributeSet;
import android.widget.ImageView;

import com.seleuco.mame4droid.Emulator;
import com.seleuco.mame4droid.MAME4droid;
import com.seleuco.mame4droid.R;
import com.seleuco.mame4droid.helpers.PrefsHelper;
import com.seleuco.mame4droid.input.ControlCustomizer;
import com.seleuco.mame4droid.input.IController;
import com.seleuco.mame4droid.input.InputHandler;
import com.seleuco.mame4droid.input.InputValue;
import com.seleuco.mame4droid.input.TiltSensor;
import com.seleuco.mame4droid.input.TouchController;

/**
 * InputView is a custom View responsible for rendering the on-screen virtual controller
 * (D-pad, buttons, etc.) and displaying their current state (e.g., pressed or unpressed).
 * It extends ImageView to potentially support a background image for the controller area.
 */
public class InputView extends ImageView {

	// A reference to the main application class for accessing global helpers and state.
	protected MAME4droid mm = null;
	// The background bitmap for the view, if any.
	protected Bitmap bmp = null;
	// A reusable Paint object for drawing operations (e.g., debug borders).
	protected Paint pnt = new Paint();
	// Reusable Rect objects to avoid memory allocation during drawing.
	protected Rect rsrc = new Rect();
	protected Rect rdst = new Rect();
	protected Rect rclip = new Rect();
	// Offset for positioning the controls within the view (for centering/letterboxing).
	protected int ax = 0;
	protected int ay = 0;
	// Scaling factors to map the abstract controller layout to the actual screen pixels.
	protected float dx = 1;
	protected float dy = 1;

	// What the pad looks like, and what was drawn of it so far: each part is painted once for its size.
	private PadPainter painter = null;
	private int skin = -1;
	private final Bitmap[][] buttons = new Bitmap[IController.NUM_BUTTONS][2];
	private final Bitmap[] crosses = new Bitmap[9];
	private Bitmap panel = null, gate = null, ball = null;
	private final Paint image = new Paint(Paint.FILTER_BITMAP_FLAG);

	// Upright, the pad is as high as its layout, and higher if something was moved up from there.
	private int padHeight = 0;

	/**
	 * Sets the main application context and initializes the view's resources.
	 * This is the primary setup method for the view.
	 * @param mm The main MAME4droid application instance.
	 */
	public void setMAME4droid(MAME4droid mm) {
		this.mm = mm;
		if (mm != null) updateSkin();
	}

	/** Takes the skin from the settings. */
	public void updateSkin() {
		int wanted = 2 * mm.getPrefsHelper().getPadSkin() + (mm.getPrefsHelper().isPadNumbers() ? 1 : 0);
		if (painter != null && skin == wanted) return;
		skin = wanted;
		painter = new PadPainter(skin / 2, (skin & 1) != 0, mm.getResources().getBoolean(R.bool.chinese));
		for (Bitmap[] states : buttons) states[0] = states[1] = null;
		java.util.Arrays.fill(crosses, null);
		panel = gate = ball = null;
		invalidate();
	}

	private static boolean fits(Bitmap bitmap, int width, int height) {
		return bitmap != null && bitmap.getWidth() == width && bitmap.getHeight() == height;
	}

	private interface Drawing {
		void draw(Canvas canvas, RectF place);
	}

	private static Bitmap paint(int width, int height, Drawing drawing) {
		Bitmap bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
		drawing.draw(new Canvas(bitmap), new RectF(0, 0, width, height));
		return bitmap;
	}

	private void put(Canvas canvas, Bitmap bitmap, Rect r) {
		image.setAlpha(mm.getMainHelper().getControllerAlpha());
		canvas.drawBitmap(bitmap, r.left, r.top, image);
	}

	private static final int[] NUMBERS = { 4, 3, 1, 2, 5, 6, 0, 0, 0, 0, 7, 8 }; // of IController.BTN_*

	private String label(int button) {
		return mm.getString(button == IController.BTN_EXIT ? R.string.pad_exit : button == IController.BTN_OPTION ? R.string.pad_option
			: button == IController.BTN_COIN ? R.string.pad_coin : R.string.pad_start);
	}

	public String getButtonName(int button) {
		if (NUMBERS[button] == 0) return label(button);
		String name = mm.getString(R.string.pad_button, NUMBERS[button]), sign = painter.getLabel(NUMBERS[button]);
		return sign.equals(String.valueOf(NUMBERS[button])) ? name : name + "  " + sign;
	}

	private void drawButton(Canvas canvas, final int button, final int state, Rect r) {
		int width = r.width(), height = r.height();
		if (width <= 0 || height <= 0) return;
		if (!fits(buttons[button][state], width, height)) {
			final boolean pressed = state == IController.BTN_PRESS_STATE;
			buttons[button][state] = paint(width, height, (c, place) -> {
				if (NUMBERS[button] != 0) painter.drawButton(c, place, NUMBERS[button], pressed);
				else painter.drawPill(c, place, label(button), pressed);
			});
		}
		put(canvas, buttons[button][state], r);
	}

	// up, right, down, left as bits, for IController.STICK_*
	private static final int[] DIRECTIONS = { 0, 1 | 8, 1, 1 | 2, 8, 2, 4 | 8, 4, 4 | 2 };

	private void drawCross(Canvas canvas, final int state, Rect r) {
		int width = r.width(), height = r.height();
		if (width <= 0 || height <= 0) return;
		if (!fits(crosses[state], width, height))
			crosses[state] = paint(width, height, (c, place) -> painter.drawCross(c, place, DIRECTIONS[state]));
		put(canvas, crosses[state], r);
	}

	/** The stick with what it moves in. */
	public void drawStick(Canvas canvas, Rect area, Rect place) {
		if (area.width() <= 0 || area.height() <= 0 || place.width() <= 0 || place.height() <= 0) return;
		if (!fits(gate, area.width(), area.height()))
			gate = paint(area.width(), area.height(), (c, r) -> painter.drawGate(c, r));
		if (!fits(ball, place.width(), place.height()))
			ball = paint(place.width(), place.height(), (c, r) -> painter.drawBall(c, r));
		put(canvas, gate, area);
		put(canvas, ball, place);
	}

	/** Upright with a panel below the picture, and not over it. */
	public boolean isPanel() {
		return mm.getMainHelper().getscrOrientation() == Configuration.ORIENTATION_PORTRAIT && !Emulator.isPortraitFull();
	}

	/** The height of the panel for a display that wide, which the picture leaves free. */
	public int getPanelHeight(int width) {
		if (mm == null || !isPanel()) return 0;
		Rect main = mm.getInputHandler().getTouchController().getMainRect();
		return (main == null || main.width() <= 0) ? 0 : (int) (width / ((float) main.width() / (float) main.height()));
	}

	/** The gesture to go back from the edge of the display must not take the touches of what is there. */
	public void keepGesturesAway() {
		ArrayList<Rect> places = new ArrayList<>();
		ArrayList<InputValue> data = (getVisibility() == VISIBLE) ? mm.getInputHandler().getTouchController().getAllInputData() : null;
		if (data != null) {
			int more = Math.round(12 * getResources().getDisplayMetrics().density);
			for (InputValue v : data) {
				if (v.getType() != TouchController.TYPE_BUTTON_RECT && v.getType() != TouchController.TYPE_ANALOG_RECT || v.getRect().width() <= 0) continue;
				Rect r = new Rect(v.getRect());
				r.inset(-more, -more);
				if (r.intersect(new Rect(0, 0, getWidth(), getHeight()))) places.add(r);
			}
		}
		setSystemGestureExclusionRects(places);
	}

	@Override
	protected void onLayout(boolean changed, int left, int top, int right, int bottom) {
		super.onLayout(changed, left, top, right, bottom);
		if (mm == null) return;
		keepGesturesAway();
		post(this::updatePanel); // (the picture has its place then)
	}

	//------------------------------------------------------------ the panel reaches up to the picture

	private int gap = 0, gapTo = 0, room = 0;
	private ValueAnimator slide = null;

	// how much there is between the picture and where the panel usually begins
	private int getGap() {
		if (!isPanel() || getVisibility() != VISIBLE || padHeight <= 0 || !mm.getPrefsHelper().isPanelFilled() || !Emulator.isPlaying()) return 0;
		View picture = mm.getEmuView(), page = (View) getParent();
		if (picture == null || page == null || page.getHeight() <= 0 || picture.getHeight() <= 0) return 0;
		int bottom = picture.getBottom();
		if (Emulator.getValue(Emulator.PICTURE_PLACED) == 1) {
			// (menus are drawn in all of that view, also below the picture)
			if (Emulator.isInMenu() && !ControlCustomizer.isEnabled()) return 0;
			bottom = picture.getTop() + (int) ((long) picture.getHeight() * Emulator.getValue(Emulator.PICTURE_BOTTOM) / 10000);
		}
		int free = page.getHeight() - padHeight - bottom;
		return (free < 4) ? 0 : Math.min(free, page.getHeight() / 2);
	}

	/** After the picture changed, or a menu came or went. */
	public void updatePanel() {
		if (mm == null) return;
		final int wanted = getGap();
		if (wanted == gapTo) return;
		if (slide != null) slide.cancel();
		gapTo = wanted;
		room = Math.max(gap, wanted);
		requestLayout();
		slide = ValueAnimator.ofInt(gap, wanted);
		slide.setDuration(200);
		slide.addUpdateListener(animation -> {
			setGap((Integer) animation.getAnimatedValue());
			if (gap == gapTo && room != gap) {
				room = gap;
				requestLayout();
			}
		});
		slide.start();
	}

	private void setGap(int value) {
		gap = value;
		mm.getInputHandler().getTouchController().setLift(gap, Math.round(gap * .6f));
		keepGesturesAway();
		invalidate();
	}

	/** Above where the pad usually is: there it only is where something was moved to. */
	public boolean isAbovePad(float y) {
		return mm.getMainHelper().getscrOrientation() == Configuration.ORIENTATION_PORTRAIT && y < getHeight() - padHeight - gap;
	}

	/** Standard View constructor */
	public InputView(Context context) {
		super(context);
		init();
	}

	/** Standard View constructor called when inflating from XML */
	public InputView(Context context, AttributeSet attrs) {
		super(context, attrs);
		init();
	}

	/** Standard View constructor */
	public InputView(Context context, AttributeSet attrs, int defStyle) {
		super(context, attrs, defStyle);
		init();
	}

	/**
	 * Performs basic initialization for the view.
	 */
	protected void init() {
		// Configure the Paint object for drawing debug outlines.
		pnt.setARGB(255, 255, 255, 255);
		pnt.setStyle(Style.STROKE);
		pnt.setTextSize(16);

		// Make the view focusable to potentially receive key events.
		this.setFocusable(true);
		this.setFocusableInTouchMode(true);
	}

	/**
	 * Overrides the default method to get a reference to the underlying Bitmap
	 * if a background drawable is set.
	 */
	@Override
	public void setImageDrawable(Drawable drawable) {
		if (drawable != null) {
			bmp = ((BitmapDrawable) drawable).getBitmap();
		} else {
			bmp = null;
		}
		super.setImageDrawable(drawable);
	}

	/**
	 * Calculates the dimensions of the view, ensuring the aspect ratio of the
	 * controller layout is maintained.
	 */
	@Override
	protected void onMeasure(int widthMeasureSpec, int heightMeasureSpec) {
		if (mm == null) {
			super.onMeasure(widthMeasureSpec, heightMeasureSpec);
			return;
		}

		int widthSize;
		int heightSize;

		// In landscape, the view typically takes up the full screen height and a portion of the width.
		if (mm.getMainHelper().getscrOrientation() == Configuration.ORIENTATION_LANDSCAPE) {
			widthSize = MeasureSpec.getSize(widthMeasureSpec);
			heightSize = MeasureSpec.getSize(heightMeasureSpec);
		} else { // In portrait, the controls are usually in a box below the game screen.
			// Get the 'native' size of the controller layout.
			int w = 1;
			int h = 1;
			if (mm.getInputHandler().getTouchController().getMainRect() != null) {
				w = mm.getInputHandler().getTouchController().getMainRect().width();
				h = mm.getInputHandler().getTouchController().getMainRect().height();
			}
			if (w == 0) w = 1;
			if (h == 0) h = 1;

			// Calculate height based on width to maintain the aspect ratio.
			float desiredAspect = (float) w / (float) h;
			widthSize = mm.getWindowManager().getDefaultDisplay().getWidth();
			padHeight = (int) (widthSize / desiredAspect);

			// All of the display while things are moved about, or up to the highest of them.
			int most = Math.max(padHeight, MeasureSpec.getMode(heightMeasureSpec) == MeasureSpec.UNSPECIFIED ? padHeight : MeasureSpec.getSize(heightMeasureSpec));
			int top = 0;
			ArrayList<InputValue> data = mm.getInputHandler().getTouchController().getAllInputData();
			if (ControlCustomizer.isEnabled()) {
				top = padHeight - most;
			} else if (data != null) {
				float scale = (float) widthSize / (float) w;
				for (InputValue v : data) {
					if (v.getType() != TouchController.TYPE_BUTTON_IMG && v.getType() != TouchController.TYPE_ANALOG_RECT && v.getType() != TouchController.TYPE_STICK_IMG) continue;
					Rect r = v.getRect(scale, (float) padHeight / (float) h, 0, 0);
					if (r.width() > 0) top = Math.min(top, r.top);
				}
			}
			heightSize = Math.min(most, padHeight + Math.max(-top, room));
		}

		// Set the final calculated dimensions for this view.
		setMeasuredDimension(widthSize, heightSize);
	}

	/**
	 * Called when the size of this view has changed. This is where we calculate the
	 * final scaling factors and offsets needed to draw the controls correctly.
	 */
	@Override
	protected void onSizeChanged(int w, int h, int oldw, int oldh) {
		super.onSizeChanged(w, h, oldw, oldh);

		// Get the 'native' size of the controller layout from the TouchController.
		int bw = 1;
		int bh = 1;
		if (mm != null && mm.getInputHandler().getTouchController().getMainRect() != null) {
			bw = mm.getInputHandler().getTouchController().getMainRect().width();
			bh = mm.getInputHandler().getTouchController().getMainRect().height();
		}
		if (bw == 0) bw = 1;
		if (bh == 0) bh = 1;

		// Calculate the aspect ratio of the controller layout.
		float desiredAspect = (float) bw / (float) bh;

		// Fit the layout within the view's new dimensions (w, h), preserving the aspect ratio.
		// This calculates letterboxing/pillarboxing offsets (ax, ay).
		int tmp = (int) ((float) w / desiredAspect);
		if (tmp <= h) { // Letterbox (space on top/bottom)
			ax = 0;
			ay = (mm != null && mm.getMainHelper().getscrOrientation() == Configuration.ORIENTATION_PORTRAIT) ? (h - tmp) : ((h - tmp) / 2); // (upright it stands on the lower edge)
			h = tmp;
		} else { // Pillarbox (space on left/right)
			tmp = (int) ((float) h * desiredAspect);
			ay = 0;
			ax = (w - tmp) / 2;
			w = tmp;
		}

		// Calculate the final scaling factors.
		dx = (float) w / (float) bw;
		dy = (float) h / (float) bh;

		if (mm == null || mm.getInputHandler() == null) return;

		// Inform the TouchController about the transformation factors so it can correctly
		// map screen touch coordinates to virtual controller coordinates.
		mm.getInputHandler().getTouchController().setFixFactor(ax, ay, dx, dy);

		mm.getInputHandler().getControlCustomizer().sizeChanged();
		invalidate();
	}

	/**
	 * The main drawing method. This is called by the Android system whenever the
	 * view needs to be redrawn.
	 */
	@Override
	protected void onDraw(Canvas canvas) {
		// Draw the optional background image first.
		if (bmp != null) {
			super.onDraw(canvas);
		}

		if (mm == null) return;

		if (isPanel()) {
			// (it slides: its lower end is outside until it's all the way up)
			final int height = Math.min(padHeight + Math.max(gap, gapTo), getHeight());
			if (getWidth() > 0 && height > 0) {
				if (panel == null || panel.getWidth() != getWidth() || panel.getHeight() < height)
					panel = paint(getWidth(), height, (c, r) -> painter.drawPanel(c, r.width(), r.height(), padHeight));
				canvas.drawBitmap(panel, 0, getHeight() - padHeight - gap, null);
			}
		}

		ArrayList<InputValue> data = mm.getInputHandler().getTouchController().getAllInputData();
		if (data == null) return;

		// Iterate through all configured input elements.
		for (InputValue v : data) {
			canvas.getClipBounds(rclip); // Get the visible area of the canvas.

			// Check if this specific control is configured to be visible.
			if (!mm.getInputHandler().getTouchController().isHandledTouchItem(v)) {
				continue;
			}

			// Optimization: only process elements that are within the visible area.
			if (v.getRect() != null && rclip.intersect(v.getRect())) {
				if (v.getType() == TouchController.TYPE_STICK_IMG) {
					// Select the correct stick image based on the current input state.
					drawCross(canvas, mm.getInputHandler().getTouchController().getStick_state(), v.getRect());
				} else if (v.getType() == TouchController.TYPE_ANALOG_RECT) {
					// If it's an analog stick, delegate drawing to its own class.
					mm.getInputHandler().getTouchStick().draw(canvas);
				} else if (v.getType() == TouchController.TYPE_BUTTON_IMG) {
					// Select the correct button image (pressed or unpressed).
					drawButton(canvas, v.getValue(), mm.getInputHandler().getTouchController().getBtnStates()[v.getValue()], v.getRect());
				}
			}

		}

		// If the control customizer is active, draw its overlay on top.
		if (ControlCustomizer.isEnabled()) {
			mm.getInputHandler().getControlCustomizer().draw(canvas);
		}

		// If in debug mode, draw outlines of the touchable areas.
		if (Emulator.isDebug()) {
			ArrayList<InputValue> ids = mm.getInputHandler().getTouchController().getAllInputData();
			Paint p2 = new Paint();
			p2.setARGB(255, 255, 255, 255);
			p2.setStyle(Style.STROKE);

			for (InputValue v : ids) {
				Rect r = v.getRect();
				if (r != null) {
					// Draw rectangles for buttons and the currently active stick type.
					if (v.getType() == TouchController.TYPE_BUTTON_RECT) canvas.drawRect(r, p2);
					else if (mm.getPrefsHelper().getControllerType() == PrefsHelper.PREF_DIGITAL_DPAD && v.getType() == TouchController.TYPE_STICK_RECT) canvas.drawRect(r, p2);
					else if (mm.getPrefsHelper().getControllerType() != PrefsHelper.PREF_DIGITAL_DPAD && v.getType() == TouchController.TYPE_ANALOG_RECT) canvas.drawRect(r, p2);
				}
			}

			// Draw tilt sensor debug info if enabled.
			p2.setTextSize(30);
			if (mm.getInputHandler().getTiltSensor().isEnabled() && TiltSensor.str != null) {
				canvas.drawText(TiltSensor.str, 100, 150, p2);
			}
		}
	}
}
