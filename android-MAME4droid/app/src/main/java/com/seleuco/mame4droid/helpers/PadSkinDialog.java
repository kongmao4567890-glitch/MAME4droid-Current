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

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.os.Handler;
import android.os.Looper;
import android.preference.PreferenceManager;
import android.view.View;
import android.view.ViewGroup;
import android.widget.BaseAdapter;
import android.widget.CheckBox;
import android.widget.GridView;
import android.widget.LinearLayout;

import com.seleuco.mame4droid.R;
import com.seleuco.mame4droid.views.PadPainter;

import java.util.Arrays;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/** Lets the player choose how the buttons on the screen look, with a small picture of each skin. */
public final class PadSkinDialog {

	/** What a skin looks like, with its name below. */
	private static final class Sample extends View {
		private final Paint paint = new Paint();
		private final RectF box = new RectF();
		Bitmap picture;
		String name = "";
		boolean chosen;
		int index = -1;

		Sample(Context context) {
			super(context);
		}

		private float dp(float value) {
			return value * getResources().getDisplayMetrics().density;
		}

		@Override
		protected void onMeasure(int widthMeasureSpec, int heightMeasureSpec) {
			int width = MeasureSpec.getSize(widthMeasureSpec);
			setMeasuredDimension(width, Math.round((width - dp(12)) * .75f + dp(38)));
		}

		@Override
		protected void onDraw(Canvas canvas) {
			float edge = dp(6), right = getWidth() - edge, bottom = edge + (right - edge) * .75f;
			paint.reset();
			paint.setAntiAlias(true);
			paint.setFilterBitmap(true);
			box.set(edge, edge, right, bottom);
			if (picture != null) {
				canvas.drawBitmap(picture, null, box, paint);
			} else {
				paint.setColor(0x1affffff);
				canvas.drawRoundRect(box, dp(6), dp(6), paint);
			}
			paint.setStyle(Paint.Style.STROKE);
			paint.setStrokeWidth(dp(chosen ? 3 : 1));
			paint.setColor(chosen ? 0xffffd400 : 0x4dffffff);
			canvas.drawRoundRect(box, dp(4), dp(4), paint);
			paint.setStyle(Paint.Style.FILL);
			paint.setTypeface(chosen ? Typeface.DEFAULT_BOLD : Typeface.DEFAULT);
			paint.setTextAlign(Paint.Align.CENTER);
			paint.setTextSize(dp(14));
			paint.setColor(chosen ? 0xffffd400 : 0xffe8defa);
			canvas.drawText(name, getWidth() / 2f, bottom + dp(20), paint);
		}
	}

	// button, left, top, size as in the upright layout
	private static final int[][] BUTTONS = { { 1, 360, 195, 115 }, { 2, 250, 230, 115 }, { 3, 250, 115, 115 }, { 4, 360, 80, 115 } };
	private static final int[] PILLS = { 0, 120, 245, 360 };

	private static RectF place(float x, float y, float width, float height, float scale) {
		return new RectF(x * scale, y * scale, (x + width) * scale, (y + height) * scale);
	}

	static Bitmap picture(int skin, int width, String[] labels, boolean numbers, boolean chinese) {
		float scale = width / 480f;
		int height = Math.round(360 * scale);
		Bitmap bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
		Canvas canvas = new Canvas(bitmap);
		PadPainter painter = new PadPainter(skin, numbers, chinese);
		painter.drawPanel(canvas, width, height, height);
		for (int i = 0; i < 4; i++) painter.drawPill(canvas, place(PILLS[i], 20, 117, 58, scale), labels[i], false);
		painter.drawGate(canvas, place(25, 115, 200, 200, scale));
		painter.drawBall(canvas, place(63, 153, 124, 124, scale));
		for (int[] b : BUTTONS) painter.drawButton(canvas, place(b[1], b[2], b[3], b[3], scale), b[0], false);
		return bitmap;
	}

	/** Every tap is there to see at once: changed is called then, and closed when the player is done. */
	public static void show(final Activity activity, final Runnable changed, final Runnable closed) {
		final SharedPreferences settings = PreferenceManager.getDefaultSharedPreferences(activity);
		final boolean chinese = activity.getResources().getBoolean(R.bool.chinese);
		final String[] labels = { activity.getString(R.string.pad_start), activity.getString(R.string.pad_exit), activity.getString(R.string.pad_option), activity.getString(R.string.pad_coin) };
		final Bitmap[] pictures = new Bitmap[PadPainter.count()];
		final boolean[] asked = new boolean[pictures.length];
		final ExecutorService painter = Executors.newSingleThreadExecutor();
		final Handler handler = new Handler(Looper.getMainLooper());
		final float density = activity.getResources().getDisplayMetrics().density;
		final GridView grid = new GridView(activity);

		final BaseAdapter adapter = new BaseAdapter() {
			@Override
			public int getCount() {
				return pictures.length;
			}

			@Override
			public Object getItem(int position) {
				return position;
			}

			@Override
			public long getItemId(int position) {
				return position;
			}

			@Override
			public View getView(final int position, View old, ViewGroup parent) {
				Sample sample = (old instanceof Sample) ? (Sample) old : new Sample(activity);
				sample.index = position;
				sample.name = PadPainter.name(position, chinese);
				sample.chosen = settings.getInt(PrefsHelper.PREF_PAD_SKIN, 0) == position;
				sample.picture = pictures[position];
				sample.setContentDescription(sample.name);
				sample.invalidate();
				if (pictures[position] == null && !asked[position]) {
					asked[position] = true;
					final int width = Math.max(120, Math.min(400, parent.getWidth() / Math.max(1, ((GridView) parent).getNumColumns()) - Math.round(12 * density)));
					painter.execute(() -> {
						final boolean numbers = settings.getBoolean(PrefsHelper.PREF_PAD_NUMBERS, false);
						final Bitmap picture = picture(position, width, labels, numbers, chinese);
						handler.post(() -> {
							if (numbers != settings.getBoolean(PrefsHelper.PREF_PAD_NUMBERS, false)) return; // it was changed since
							pictures[position] = picture;
							for (int i = 0; i < grid.getChildCount(); i++) {
								Sample shown = (Sample) grid.getChildAt(i);
								if (shown.index == position) {
									shown.picture = picture;
									shown.invalidate();
								}
							}
						});
					});
				}
				return sample;
			}
		};
		grid.setNumColumns(activity.getResources().getConfiguration().screenWidthDp >= 560 ? 4 : 2);
		grid.setAdapter(adapter);
		grid.setSelector(android.R.color.transparent);
		grid.setPadding(Math.round(8 * density), Math.round(6 * density), Math.round(8 * density), 0);
		grid.setOnItemClickListener((parent, view, position, id) -> {
			settings.edit().putInt(PrefsHelper.PREF_PAD_SKIN, position).commit();
			adapter.notifyDataSetChanged();
			if (changed != null) changed.run();
		});
		CheckBox numbers = new CheckBox(activity);
		numbers.setText(R.string.pad_numbers);
		numbers.setTextColor(0xffe8defa);
		numbers.setTextSize(15);
		numbers.setPadding(Math.round(6 * density), Math.round(8 * density), 0, Math.round(8 * density));
		numbers.setChecked(settings.getBoolean(PrefsHelper.PREF_PAD_NUMBERS, false));
		numbers.setOnCheckedChangeListener((view, checked) -> {
			settings.edit().putBoolean(PrefsHelper.PREF_PAD_NUMBERS, checked).commit();
			Arrays.fill(pictures, null);
			Arrays.fill(asked, false);
			adapter.notifyDataSetChanged();
			if (changed != null) changed.run();
		});
		LinearLayout page = new LinearLayout(activity);
		page.setOrientation(LinearLayout.VERTICAL);
		LinearLayout.LayoutParams top = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
		top.leftMargin = top.rightMargin = Math.round(14 * density);
		page.addView(numbers, top);
		page.addView(grid, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1));

		AlertDialog dialog = new AlertDialog.Builder(activity)
			.setTitle(R.string.opt_pad_skin)
			.setView(page)
			.setPositiveButton(R.string.pad_edit_done, null)
			.create();
		dialog.setOnDismissListener(d -> {
			painter.shutdownNow();
			if (closed != null) closed.run();
		});
		dialog.show();
		grid.setSelection(Math.max(0, settings.getInt(PrefsHelper.PREF_PAD_SKIN, 0) - 1));
	}

	private PadSkinDialog() {
	}
}
