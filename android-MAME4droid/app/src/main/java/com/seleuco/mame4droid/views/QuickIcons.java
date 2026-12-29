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

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;

/** Small line drawings for the floating buttons, on a field of 24 by 24. */
public final class QuickIcons {

	// M and L are followed by a point, O by center and radius of a circle,
	// A by center, radius, first angle and sweep, Z closes the line
	public static final String LEFT = "M 15 5 L 8 12 L 15 19", RIGHT = "M 9 5 L 16 12 L 9 19";
	public static final String CHEATS = "M 6 14 L 6 4 A 8 4 2 180 180 L 10 11 M 10 9 A 12 9 2 180 180 L 14 11 M 14 10 A 16 10 2 180 180 L 18 12 M 18 11 A 20 11 2 180 180 L 22 15 A 14 15 8 0 90 L 11 23 L 7 20.5 L 2.5 15.5 A 4 14 2 135 140 L 6 14.5";
	public static final String SAVE = "M 3 4 L 21 4 L 21 20 L 3 20 Z M 3 8 L 21 8 M 12 11 L 12 17 M 9.3 14.5 L 12 17.2 L 14.7 14.5";
	public static final String LOAD = "M 3 4 L 21 4 L 21 20 L 3 20 Z M 3 8 L 21 8 M 12 17.2 L 12 11.2 M 9.3 13.7 L 12 11 L 14.7 13.7";
	public static final String BACK = "M 6 5 L 6 19 M 18 5.5 L 11 12 L 18 18.5";
	public static final String SPEED = "M 13 2 L 4 14 L 12 14 L 11 22 L 20 10 L 12 10 Z";
	public static final String SCREENSHOT = "M 7 1.5 L 7 17 L 22.5 17 M 1.5 7 L 17 7 L 17 22.5";
	public static final String SETTINGS = "M 21 3 L 3 10.5 L 11 13 L 13.5 21 Z";
	public static final String QUICK_SAVE = "M 4 3.5 L 16 3.5 L 20.5 8 L 20.5 20.5 L 3.5 20.5 L 3.5 3.5 Z M 7.5 20 L 7.5 13.5 L 16.5 13.5 L 16.5 20 M 8 4 L 8 8 L 14.5 8";
	public static final String QUICK_LOAD = "M 3.5 5 L 3.5 9.5 L 8 9.5 M 3.9 9 A 12 12 8.6 200 -310 M 12 7.5 L 12 12.3 L 15.3 14.3";
	public static final String RAPID_FIRE = "M 3.5 6 L 9 12 L 3.5 18 M 9.5 6 L 15 12 L 9.5 18 M 15.5 6 L 21 12 L 15.5 18";
	public static final String SOUND = "M 11 4.5 L 6 8.8 L 2.5 8.8 L 2.5 15.2 L 6 15.2 L 11 19.5 Z M 14.6 9 A 12 12 4 -48 96 M 17.9 5.6 A 12 12 8.7 -47 94";
	public static final String SILENT = "M 11 4.5 L 6 8.8 L 2.5 8.8 L 2.5 15.2 L 6 15.2 L 11 19.5 Z M 15.5 9 L 21.5 15 M 21.5 9 L 15.5 15";
	public static final String PICTURE = "M 3 8.5 L 3 3.5 L 8 3.5 M 16 3.5 L 21 3.5 L 21 8.5 M 21 15.5 L 21 20.5 L 16 20.5 M 8 20.5 L 3 20.5 L 3 15.5";
	public static final String FILTER = "O 12 8 5 O 7.8 15 5 O 16.2 15 5";
	public static final String RESTART = "M 20.5 4 L 20.5 9 L 15.5 9 M 20 9 A 12 12 8.6 -20 -140 M 3.5 20 L 3.5 15 L 8.5 15 M 4 15 A 12 12 8.6 160 -140";
	public static final String MENU = "M 4 4 L 10 4 L 10 10 L 4 10 Z M 14 4 L 20 4 L 20 10 L 14 10 Z M 4 14 L 10 14 L 10 20 L 4 20 Z M 14 14 L 20 14 L 20 20 L 14 20 Z";
	public static final String EXIT = "M 12 2.5 L 12 12 M 7 5.9 A 12 13 8.7 -125 -290";
	public static final String INFORMATION = "O 12 12 9 M 12 11 L 12 16.5 M 12 7.5 L 12 7.6";

	private final Path path = new Path();
	private final RectF box = new RectF();

	/** Drawn with the paint's color, round ends and lines as thick as they should be for that size. */
	public void draw(Canvas canvas, String icon, float x, float y, float size, Paint paint) {
		float unit = size / 24f, left = x - size / 2, top = y - size / 2;
		path.reset();
		String[] parts = icon.split(" ");
		for (int i = 0; i < parts.length; ) {
			char what = parts[i++].charAt(0);
			if (what == 'Z') {
				path.close();
				continue;
			}
			float a = left + Float.parseFloat(parts[i++]) * unit, b = top + Float.parseFloat(parts[i++]) * unit;
			if (what == 'M') {
				path.moveTo(a, b);
			} else if (what == 'L') {
				path.lineTo(a, b);
			} else {
				float radius = Float.parseFloat(parts[i++]) * unit;
				box.set(a - radius, b - radius, a + radius, b + radius);
				if (what == 'O') {
					path.addOval(box, Path.Direction.CW);
				} else {
					path.arcTo(box, Float.parseFloat(parts[i]), Float.parseFloat(parts[i + 1]), false);
					i += 2;
				}
			}
		}
		paint.setStyle(Paint.Style.STROKE);
		paint.setStrokeWidth(1.9f * unit);
		paint.setStrokeCap(Paint.Cap.ROUND);
		paint.setStrokeJoin(Paint.Join.ROUND);
		canvas.drawPath(path, paint);
		paint.setStyle(Paint.Style.FILL);
	}
}
