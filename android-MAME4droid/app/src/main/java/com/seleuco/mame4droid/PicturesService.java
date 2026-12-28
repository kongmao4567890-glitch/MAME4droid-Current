/*
 * This file is part of MAME4droid.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
package com.seleuco.mame4droid;

import android.os.Process;

/**
 * Runs the games of the list for a moment, one after the other, to have a
 * picture to show at once when they are selected.
 */
public class PicturesService extends PreviewService {

	/** What the list calls it, see preview.ipp. */
	public static final String CHANNEL = "2";

	@Override
	protected String getChannel() {
		return CHANNEL;
	}

	@Override
	protected int getPriority() {
		return Process.THREAD_PRIORITY_BACKGROUND;
	}
}
