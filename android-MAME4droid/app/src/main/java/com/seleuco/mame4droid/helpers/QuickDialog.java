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

import android.annotation.SuppressLint;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.LinearLayout;
import android.widget.RadioButton;
import android.widget.RadioGroup;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.Switch;
import android.widget.TextView;

import com.seleuco.mame4droid.R;
import com.seleuco.mame4droid.views.QuickIcons;

import java.util.List;

/** The pages for the floating button and for the information on the picture. */
public final class QuickDialog {

	private final Activity activity;
	private final QuickSettings settings;
	private final Runnable changed;
	private final float dp;
	private final int accent, bright, dim;
	private LinearLayout page, list;

	/** A small drawing before a name, or the handle to drag a line with (without an icon). */
	private static final class Sign extends View {
		private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
		private final QuickIcons icons = new QuickIcons();
		private final String icon;
		private final int color;

		Sign(Context context, String icon, int color) {
			super(context);
			this.icon = icon;
			this.color = color;
		}

		@Override
		protected void onDraw(Canvas canvas) {
			float unit = getResources().getDisplayMetrics().density, x = getWidth() / 2f, y = getHeight() / 2f;
			paint.setColor(color);
			if (icon != null) {
				icons.draw(canvas, icon, x, y, 21 * unit, paint);
				return;
			}
			for (int i = -1; i < 2; i++) canvas.drawRoundRect(x - 9 * unit, y + (i * 5.5f - 1) * unit, x + 9 * unit, y + (i * 5.5f + 1) * unit, unit, unit, paint);
		}
	}

	/** changed is called after every change, and closed when the player is done. */
	public static void show(Activity activity, boolean button, Runnable changed, final Runnable closed) {
		QuickDialog dialog = new QuickDialog(activity, changed);
		dialog.fill(button);
		ScrollView scroll = new ScrollView(activity);
		scroll.addView(dialog.page);
		AlertDialog window = new AlertDialog.Builder(activity)
			.setTitle(button ? R.string.quick_page_button : R.string.quick_page_information)
			.setView(scroll)
			.setPositiveButton(R.string.pad_edit_done, null)
			.create();
		window.setOnDismissListener(d -> {
			if (closed != null) closed.run();
		});
		window.show();
	}

	private QuickDialog(Activity activity, Runnable changed) {
		this.activity = activity;
		this.changed = changed;
		settings = new QuickSettings(activity);
		dp = activity.getResources().getDisplayMetrics().density;
		accent = activity.getColor(R.color.ui_accent);
		bright = activity.getColor(R.color.ui_text);
		dim = activity.getColor(R.color.ui_dim);
	}

	private int px(float value) {
		return Math.round(value * dp);
	}

	private void write() {
		settings.write();
		if (changed != null) changed.run();
	}

	private TextView text(int text, float size, int color) {
		TextView view = new TextView(activity);
		view.setText(text);
		view.setTextSize(size);
		view.setTextColor(color);
		return view;
	}

	private void add(View view, float above) {
		LinearLayout.LayoutParams place = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
		place.topMargin = px(above);
		page.addView(view, place);
	}

	private void fill(final boolean button) {
		if (page == null) {
			page = new LinearLayout(activity);
			page.setOrientation(LinearLayout.VERTICAL);
			page.setPadding(px(22), px(6), px(14), px(10));
		} else {
			page.removeAllViews();
		}

		Switch on = new Switch(activity);
		on.setText(button ? R.string.quick_show_button : R.string.quick_show_information);
		on.setTextSize(16);
		on.setTextColor(bright);
		on.setMinHeight(px(48));
		on.setChecked(button ? settings.button : settings.information);
		on.setOnCheckedChangeListener((view, checked) -> {
			if (button) settings.button = checked;
			else settings.information = checked;
			write();
		});
		add(on, 0);
		add(text(button ? R.string.quick_button_hint : R.string.quick_information_hint, 13, dim), 0);

		if (button) {
			final TextView title = text(R.string.quick_opacity, 15, bright);
			title.setText(activity.getString(R.string.quick_opacity) + "  " + settings.alpha + "%");
			add(title, 12);
			SeekBar alpha = new SeekBar(activity);
			alpha.setMax(18);
			alpha.setProgress((settings.alpha - 10) / 5);
			alpha.setMinimumHeight(px(40));
			alpha.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
				@Override
				public void onProgressChanged(SeekBar bar, int progress, boolean byUser) {
					settings.alpha = 10 + progress * 5;
					title.setText(activity.getString(R.string.quick_opacity) + "  " + settings.alpha + "%");
				}

				@Override
				public void onStartTrackingTouch(SeekBar bar) {
				}

				@Override
				public void onStopTrackingTouch(SeekBar bar) {
					write();
				}
			});
			add(alpha, 0);
		} else {
			add(text(R.string.quick_place, 15, bright), 12);
			RadioGroup places = new RadioGroup(activity);
			int[] names = { R.string.quick_place_top, R.string.quick_place_left, R.string.quick_place_right, R.string.quick_place_bottom };
			for (int i = 0; i < names.length; i++) {
				RadioButton place = new RadioButton(activity);
				place.setId(i + 1);
				place.setText(names[i]);
				place.setTextSize(14);
				place.setTextColor(bright);
				place.setMinHeight(px(42));
				places.addView(place);
			}
			boolean moved = settings.place(false, true) != null || settings.place(false, false) != null;
			if (!moved) places.check(settings.corner + 1);
			places.setOnCheckedChangeListener((group, id) -> {
				if (id < 1) return;
				settings.corner = id - 1;
				settings.forgetInformationPlace();
				write();
			});
			add(places, 0);
		}

		add(text(R.string.quick_order, 15, bright), 12);
		list = new LinearLayout(activity);
		list.setOrientation(LinearLayout.VERTICAL);
		List<QuickSettings.Item> items = button ? settings.buttons : settings.informations;
		for (QuickSettings.Item item : items) list.addView(line(items, item, button));
		add(list, 4);

		if (button) {
			Button usual = new Button(activity, null, android.R.attr.borderlessButtonStyle);
			usual.setText(R.string.quick_usual);
			usual.setTextColor(accent);
			usual.setTextSize(15);
			usual.setOnClickListener(view -> {
				settings.usualButtons();
				write();
				fill(true);
			});
			add(usual, 4);
		}
	}

	@SuppressLint("ClickableViewAccessibility")
	private View line(final List<QuickSettings.Item> items, final QuickSettings.Item item, boolean button) {
		final LinearLayout line = new LinearLayout(activity);
		line.setGravity(Gravity.CENTER_VERTICAL);
		line.setMinimumHeight(px(46));
		line.setTag(item);
		if (button) line.addView(new Sign(activity, QuickSettings.icon(item.id), bright), new LinearLayout.LayoutParams(px(34), px(46)));
		final CheckBox shown = new CheckBox(activity);
		shown.setText(button ? QuickSettings.buttonName(item.id) : QuickSettings.informationName(item.id));
		shown.setTextSize(15);
		shown.setTextColor(bright);
		shown.setChecked(item.shown);
		shown.setOnClickListener(view -> {
			if (!shown.isChecked() && QuickSettings.shown(items) <= 1) {
				shown.setChecked(true); // one has to be left
				android.widget.Toast.makeText(activity, R.string.quick_one_left, android.widget.Toast.LENGTH_SHORT).show();
				return;
			}
			item.shown = shown.isChecked();
			write();
		});
		line.addView(shown, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 1));

		Sign handle = new Sign(activity, null, dim);
		handle.setContentDescription(activity.getString(R.string.quick_order));
		handle.setOnTouchListener((view, event) -> {
			switch (event.getActionMasked()) {
				case MotionEvent.ACTION_DOWN:
					view.getParent().requestDisallowInterceptTouchEvent(true);
					line.setBackgroundColor((accent & 0xffffff) | 0x33000000);
					break;
				case MotionEvent.ACTION_MOVE:
					// as far as the finger is beyond the middle of the next line
					float y = event.getY() + line.getTop();
					int from = list.indexOfChild(line), to = from;
					while (to > 0 && y < list.getChildAt(to - 1).getBottom() - line.getHeight() / 2f) to--;
					while (to < list.getChildCount() - 1 && y > list.getChildAt(to + 1).getTop() + line.getHeight() / 2f) to++;
					if (to != from) {
						// (the others move, as the one that is held would lose the finger)
						while (from < to) {
							View other = list.getChildAt(from + 1);
							list.removeView(other);
							list.addView(other, from++);
						}
						while (from > to) {
							View other = list.getChildAt(from - 1);
							list.removeView(other);
							list.addView(other, from--);
						}
						items.remove(item);
						items.add(to, item);
					}
					break;
				case MotionEvent.ACTION_UP:
				case MotionEvent.ACTION_CANCEL:
					line.setBackgroundColor(0);
					write();
					break;
			}
			return true;
		});
		line.addView(handle, new LinearLayout.LayoutParams(px(52), px(46)));
		return line;
	}
}
