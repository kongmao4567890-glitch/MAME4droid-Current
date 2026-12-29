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

package com.seleuco.mame4droid.input;

import android.content.Context;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.view.Surface;

import com.seleuco.mame4droid.Emulator;
import com.seleuco.mame4droid.MAME4droid;

/**
 * The covers of the list turn a little when the phone is tilted. How it is held is caught up with
 * slowly, so that only the change shows. The sensor only runs while covers are on the display.
 */
public class CoverTilt implements SensorEventListener {

	private static final float FULL = (float) Math.toRadians(20), TURN = (float) Math.toRadians(12);

	private final MAME4droid mm;
	private volatile boolean on;
	private boolean hasBase;
	private float baseX, baseY, yaw, pitch;

	public CoverTilt(MAME4droid mm) {
		this.mm = mm;
	}

	public boolean isOn() {
		return on;
	}

	/** On the main thread. */
	public void run(boolean wanted) {
		if (on == wanted)
			return;
		SensorManager manager = (SensorManager) mm.getSystemService(Context.SENSOR_SERVICE);
		if (manager == null)
			return;
		on = wanted;
		if (wanted) {
			Sensor sensor = manager.getDefaultSensor(Sensor.TYPE_ACCELEROMETER);
			hasBase = false;
			if (sensor != null)
				manager.registerListener(this, sensor, SensorManager.SENSOR_DELAY_GAME);
		} else {
			manager.unregisterListener(this);
			yaw = pitch = 0;
			Emulator.setAnalogData(Emulator.COVER_TILT_DATA, 0, 0, 0);
		}
	}

	private static float around(float a) {
		return a > Math.PI ? a - (float) (2 * Math.PI) : a < -Math.PI ? a + (float) (2 * Math.PI) : a;
	}

	private static float limit(float a) {
		return Math.max(-1, Math.min(1, a));
	}

	@Override
	@SuppressWarnings("deprecation")
	public void onSensorChanged(SensorEvent event) {
		float x = event.values[0], y = event.values[1], z = event.values[2];
		switch (mm.getWindowManager().getDefaultDisplay().getRotation()) {
			case Surface.ROTATION_90: { float t = x; x = -y; y = t; break; }
			case Surface.ROTATION_180: x = -x; y = -y; break;
			case Surface.ROTATION_270: { float t = x; x = y; y = -t; break; }
			default: break;
		}
		if (Math.sqrt(x * x + y * y + z * z) < 1)
			return;
		float atX = (float) Math.atan2(x, Math.hypot(y, z)), atY = (float) Math.atan2(y, z);
		if (!hasBase) {
			hasBase = true;
			baseX = atX;
			baseY = atY;
		}
		baseX += (atX - baseX) * .03f;
		baseY = around(baseY + around(atY - baseY) * .03f);
		yaw += (-limit((atX - baseX) / FULL) * TURN - yaw) * .25f;
		pitch += (limit(around(atY - baseY) / FULL) * TURN - pitch) * .25f;
		Emulator.setAnalogData(Emulator.COVER_TILT_DATA, 0, yaw, pitch);
	}

	@Override
	public void onAccuracyChanged(Sensor sensor, int accuracy) {
	}
}
