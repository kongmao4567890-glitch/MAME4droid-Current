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
import android.util.AttributeSet;
import android.view.View;
import android.widget.FrameLayout;

import com.seleuco.mame4droid.R;

/** The upright page: the picture ends where the panel with the buttons begins. */
public class PanelLayout extends FrameLayout {

	public PanelLayout(Context context, AttributeSet attributes) {
		super(context, attributes);
	}

	@Override
	protected void onMeasure(int widthMeasureSpec, int heightMeasureSpec) {
		View picture = findViewById(R.id.EmulatorFrame);
		InputView pad = (InputView) findViewById(R.id.InputView);
		if (picture != null && pad != null) {
			LayoutParams place = (LayoutParams) picture.getLayoutParams();
			place.bottomMargin = (pad.getVisibility() == GONE) ? 0 : Math.min(pad.getPanelHeight(MeasureSpec.getSize(widthMeasureSpec)), MeasureSpec.getSize(heightMeasureSpec));
		}
		super.onMeasure(widthMeasureSpec, heightMeasureSpec);
	}

	@Override
	protected void onLayout(boolean changed, int left, int top, int right, int bottom) {
		super.onLayout(changed, left, top, right, bottom);
		// the picture may have another size now, and the panel reaches up to it
		final InputView pad = (InputView) findViewById(R.id.InputView);
		if (pad != null) pad.post(pad::updatePanel);
	}
}
