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

import android.graphics.BlurMaskFilter;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RadialGradient;
import android.graphics.RectF;
import android.graphics.Shader;
import android.graphics.Typeface;

import java.util.Random;

/**
 * Draws the pad on the screen: its buttons, the stick, the cross and what they lie on. There are no
 * pictures, so all of it is sharp at any size, and a skin is just a line of colours in the list below.
 */
public final class PadPainter {

	// what buttons are made of
	private static final int DOME = 0, CONSOLE = 1, NEON = 2, LINE = 3, GLASS = 4, CANDY = 5, METAL = 6, PIXEL = 7, FLAT = 8, PLASTIC = 9;
	// and the panel
	private static final int PLAIN = 0, GLOW = 1, WOOD = 2, BRUSHED = 3, DOTS = 4, PAPER = 5, STRIPES = 6, SCAN = 7, PETALS = 8, CARBON = 9, PLATE = 10, HALVES = 11;
	// the cross in one piece, in four, or on a disc
	private static final int WHOLE = 0, PARTS = 1, DISC = 2;

	private static final class Skin {
		final String name, english;
		final int kind, panel, top, bottom, accent;
		final int ring, ink, pill, pillInk, line, ball, gate, arrow, cross;
		final int[] caps;

		Skin(String name, String english, int kind, int panel, int top, int bottom, int accent, int ring, int ink, int pill, int pillInk, int line, int ball, int gate, int arrow, int cross, int... caps) {
			this.name = name;
			this.english = english;
			this.kind = kind;
			this.panel = panel;
			this.top = opaque(top);
			this.bottom = opaque(bottom);
			this.accent = opaque(accent);
			this.ring = opaque(ring);
			this.ink = opaque(ink);
			this.pill = opaque(pill);
			this.pillInk = opaque(pillInk);
			this.line = opaque(line);
			this.ball = opaque(ball);
			this.gate = opaque(gate);
			this.arrow = opaque(arrow);
			this.cross = opaque(cross);
			this.caps = caps;
		}

		// what only some have: the letters and signs of their buttons, and shapes of their own
		String[] labels = null, englishLabels = null;
		int[] inks = null;
		float[] sizes = null;
		int crossShape = WHOLE;
		boolean socket = false, octagon = false, thumb = false, beans = false;

		Skin labels(String... labels) {
			this.labels = labels;
			return this;
		}

		Skin inEnglish(String... labels) {
			this.englishLabels = labels;
			return this;
		}

		Skin inks(int... inks) {
			this.inks = inks;
			return this;
		}

		Skin sizes(float... sizes) {
			this.sizes = sizes;
			return this;
		}

		Skin cross(int shape) {
			this.crossShape = shape;
			return this;
		}

		/** Buttons in a square frame. */
		Skin socket() {
			this.socket = true;
			return this;
		}

		/** A stick that moves between eight corners. */
		Skin octagon() {
			this.octagon = true;
			return this;
		}

		/** A flat stick for the thumb in place of a ball. */
		Skin thumb() {
			this.thumb = true;
			return this;
		}

		/** The third and the fourth button bend around the first one. */
		Skin beans() {
			this.beans = true;
			return this;
		}
	}

	//                                                         panel: top     bottom    accent  | ring      ink       pill      its ink   lines   | ball      gate      arrows    cross   | buttons 1, 2, 3 ...
	private static final Skin[] SKINS = {
		new Skin("街机（默认）", "Arcade (default)", DOME, GLOW,      0x1f1236, 0x0c0719, 0xff2fa8, 0x44306b, 0xffffff, 0x2a1b4d, 0xe8defa, 0x5b4190, 0xf0434c, 0x120a24, 0xb09ad8, 0x3b2a63, 0xff2fa8, 0xff2fa8, 0x28b8e0, 0x28b8e0, 0xffc21a, 0xffc21a, 0x7d68a8, 0x7d68a8),

		// as the pads of consoles
		new Skin("红白机 FC", "Famicom", CONSOLE, PLATE,              0xd8bb7c, 0xb8935a, 0x8e1420, 0xd9d2c2, 0xfff2d8, 0x26211f, 0xf0dfb8, 0x5c4a30, 0x2b2522, 0x8f1a24, 0xe6cf9a, 0x211d1b, 0xc4161f)
			.labels("A", "B", "C", "D", "E", "F", "G", "H").socket().thumb(),
		new Skin("超任 SFC", "Super Famicom", PLASTIC, PLAIN,         0xe3e1e6, 0xc4c1cb, 0x5b4a9e, 0x8d8a96, 0xffffff, 0x6d6a78, 0xffffff, 0x8f8c9a, 0x4a4753, 0xa7a4b0, 0xf0eef5, 0x3d3b46, 0xd8262c, 0xf0b90b, 0x1c9a50, 0x2a62bd, 0x8b8896, 0x8b8896, 0xa9a6b3, 0xa9a6b3)
			.labels("A", "B", "Y", "X", "R", "L", "R2", "L2").thumb(),
		new Skin("超任美版 SNES", "Super NES", PLASTIC, PLAIN,        0xd9d7dc, 0xb9b6c0, 0x5a3f9b, 0x8a8794, 0xffffff, 0x77737f, 0xffffff, 0x8e8b98, 0x4a4753, 0xa09daa, 0xeeecf3, 0x47444f, 0x4f3f92, 0x4f3f92, 0xa79cd0, 0xa79cd0, 0x8b8896, 0x8b8896, 0xa9a6b3, 0xa9a6b3)
			.labels("A", "B", "Y", "X", "R", "L", "R2", "L2").thumb(),
		new Skin("世嘉五代 MD", "Mega Drive", PLASTIC, CARBON,        0x27272a, 0x121214, 0xd8202a, 0x000000, 0xf4f4f4, 0x34343a, 0xe6e6e6, 0x5d5d64, 0x2a2a2e, 0x17171a, 0xc4c4cc, 0x2c2c31, 0x3a3a40, 0x3a3a40, 0x3a3a40, 0x55555d, 0x55555d, 0x55555d, 0x2b2b30, 0x2b2b30)
			.labels("A", "B", "C", "X", "Y", "Z", "R", "L").inks(0xff4a4a, 0xff4a4a, 0xff4a4a, 0xf0f0f0, 0xf0f0f0, 0xf0f0f0, 0xd0d0d0, 0xd0d0d0).cross(DISC).thumb(),
		new Skin("世嘉土星 SS", "Saturn", PLASTIC, PLAIN,             0xb9bcc3, 0x90939c, 0x2f62b5, 0x5e616a, 0xffffff, 0x63666f, 0xffffff, 0x7c7f88, 0x50535c, 0x7d808a, 0xe8eaf0, 0x4b4e57, 0x1f9e58, 0xe6b012, 0x2b6cc4, 0xd4d6dc, 0xd4d6dc, 0xd4d6dc, 0x7d808a, 0x7d808a)
			.labels("A", "B", "C", "X", "Y", "Z", "R", "L").inks(0xffffff, 0xffffff, 0xffffff, 0x3c3f47, 0x3c3f47, 0x3c3f47, 0xffffff, 0xffffff).cross(DISC).thumb(),
		new Skin("世嘉 DC", "Dreamcast", PLASTIC, PLAIN,              0xf4f3f0, 0xdad8d3, 0xf07f1a, 0xb9b7b1, 0xffffff, 0xc9c7c1, 0x4a4844, 0xb5b3ad, 0xa9a7a2, 0xd5d3cd, 0x8c8a85, 0x7d7b77, 0x2b6cc4, 0xd8262c, 0xe6b012, 0x1f9e58, 0xb4b2ac, 0xb4b2ac, 0xc6c4be, 0xc6c4be)
			.labels("B", "A", "X", "Y", "R", "L", "R2", "L2").thumb(),
		new Skin("PS 手柄", "PlayStation", PLASTIC, PLAIN,           0xc3c5cd, 0x9b9da8, 0x3a5fb0, 0x6b6d78, 0xe6e7ee, 0x55575f, 0xeeeff4, 0x7b7d88, 0x3c3e46, 0x7e808b, 0xdfe1e8, 0x3a3c44, 0x33353d, 0x33353d, 0x33353d, 0x33353d, 0x5d5f69, 0x5d5f69, 0x5d5f69, 0x5d5f69)
			.labels("○", "✕", "□", "△", "R1", "L1", "R2", "L2").inks(0xff6b62, 0x8fb4ff, 0xf49ad2, 0x52d9a6, 0xeeeff4, 0xeeeff4, 0xeeeff4, 0xeeeff4).cross(PARTS).thumb(),
		new Skin("PS 黑色", "PlayStation Black", PLASTIC, CARBON,    0x24252b, 0x0f1013, 0x2f7de0, 0x000000, 0xe6e7ee, 0x2a2c33, 0xc9ccd6, 0x454853, 0x2b2d34, 0x15161a, 0x9fa3b0, 0x25272e, 0x1b1c21, 0x1b1c21, 0x1b1c21, 0x1b1c21, 0x2a2c33, 0x2a2c33, 0x2a2c33, 0x2a2c33)
			.labels("○", "✕", "□", "△", "R1", "L1", "R2", "L2").inks(0xff5c52, 0x7fa8ff, 0xf08acb, 0x3fd49a, 0xc9ccd6, 0xc9ccd6, 0xc9ccd6, 0xc9ccd6).cross(PARTS).thumb(),
		new Skin("Xbox 手柄", "Xbox", PLASTIC, GLOW,                 0x25282b, 0x0e1011, 0x3fae2a, 0x000000, 0xffffff, 0x2f3336, 0xdfe5e0, 0x4d5357, 0x33373b, 0x16191b, 0xa9b3ab, 0x2b2f32, 0x1d2022, 0x1d2022, 0x1d2022, 0x1d2022, 0x34383b, 0x34383b, 0x34383b, 0x34383b)
			.labels("B", "A", "X", "Y", "RB", "LB", "RT", "LT").inks(0xf5473b, 0x6cc644, 0x3f9bf0, 0xf7c21a, 0xe6eae6, 0xe6eae6, 0xe6eae6, 0xe6eae6).thumb(),
		new Skin("任天堂 N64", "Nintendo 64", PLASTIC, PLAIN,         0xbcbec4, 0x92959d, 0xc7202a, 0x62656d, 0xffffff, 0xc7202a, 0xffffff, 0x8e1a20, 0xd2d4da, 0x7a7d86, 0xe4e6ec, 0x5a5d66, 0x2b52b8, 0x1b9b4c, 0xf2bd16, 0xf2bd16, 0xf2bd16, 0xf2bd16, 0x7a7d86, 0x7a7d86)
			.labels("A", "B", "◀", "▲", "▶", "▼", "R", "L").inks(0xffffff, 0xffffff, 0x6b5000, 0x6b5000, 0x6b5000, 0x6b5000, 0xffffff, 0xffffff).sizes(1.06f, 1.02f, .84f, .84f, .84f, .84f, 1, 1).octagon().thumb(),
		new Skin("任天堂 NGC", "GameCube", PLASTIC, GLOW,             0x5a4f9c, 0x342c66, 0x9d8ff0, 0x2a2352, 0xffffff, 0xb9bcc8, 0x3a3d48, 0x8a8d9a, 0xb4b7c3, 0x3d3473, 0xcfc8f5, 0xa7aab7, 0x18a596, 0xd22a36, 0xb9bcc8, 0xb9bcc8, 0xb9bcc8, 0xb9bcc8, 0x6d5fd0, 0x6d5fd0)
			.labels("A", "B", "Y", "X", "R", "L", "ZR", "ZL").inks(0xffffff, 0xffffff, 0x3a3d48, 0x3a3d48, 0x3a3d48, 0x3a3d48, 0xffffff, 0xffffff).sizes(1.12f, .82f, 1, 1, 1, 1, 1, 1).octagon().thumb().beans(),
		new Skin("掌机 GB", "Game Boy", CONSOLE, STRIPES,             0xcdcac1, 0xb3afa5, 0x9b1f4b, 0xb1ada3, 0xf6dfe8, 0x8d8a83, 0xffffff, 0x827f77, 0x2b2a33, 0xa8a49b, 0x57545f, 0x2b2a33, 0x9b1f4b, 0x9b1f4b, 0x9b1f4b, 0x9b1f4b, 0x9b1f4b, 0x9b1f4b, 0x5a5766, 0x5a5766)
			.labels("A", "B", "C", "D", "E", "F", "G", "H").thumb(),
		new Skin("掌机 GBA", "Game Boy Advance", PLASTIC, GLOW,       0x5f58b8, 0x393383, 0xb9b2ff, 0x2b2668, 0x4a4696, 0x7f78d6, 0xffffff, 0xa39cf0, 0xc9c7da, 0x453f97, 0xd5d0ff, 0xc3c1d6, 0xd3d1e2, 0xd3d1e2, 0xd3d1e2, 0xd3d1e2, 0xd3d1e2, 0xd3d1e2, 0x9c98bd, 0x9c98bd)
			.labels("A", "B", "Y", "X", "R", "L", "R2", "L2").thumb(),
		new Skin("Switch 红蓝", "Switch", PLASTIC, HALVES,            0x0ab9e6, 0xff4b3e, 0xffffff, 0x1a1b1f, 0xffffff, 0x2a2b30, 0xffffff, 0x1a1b1f, 0x2c2d33, 0x15161a, 0xb9bcc6, 0x2a2b30, 0x2a2b30, 0x2a2b30, 0x2a2b30, 0x2a2b30, 0x2a2b30, 0x2a2b30, 0x3f414a, 0x3f414a)
			.labels("A", "B", "Y", "X", "R", "L", "ZR", "ZL").cross(PARTS).thumb(),
		new Skin("PC Engine", "PC Engine", PLASTIC, STRIPES,         0xf1eee6, 0xd6d2c7, 0xe8541a, 0x9f9b90, 0xffffff, 0x4c4a46, 0xffffff, 0x8e8a80, 0x3d3b38, 0xbdb9ae, 0x6f6c64, 0x34322f, 0x3a3835, 0x3a3835, 0x3a3835, 0x3a3835, 0x3a3835, 0x3a3835, 0x3a3835, 0x3a3835)
			.labels("I", "II", "III", "IV", "V", "VI", "VII", "VIII").inks(0xff8a4d).cross(DISC).thumb(),
		new Skin("NEOGEO 四色", "Neo Geo", DOME, BRUSHED,             0x2b2b2f, 0x0f0f12, 0xd8b55b, 0x6b5a2c, 0xffffff, 0x1e1e22, 0xe9cf86, 0x8f7938, 0x17171a, 0x0b0b0d, 0xd8b55b, 0x2c2c31, 0xe1251b, 0xf0b400, 0x1c9e48, 0x1f66d0, 0x8d8f99, 0x8d8f99, 0x8d8f99, 0x8d8f99)
			.labels("A", "B", "C", "D", "E", "F", "G", "H"),
		new Skin("街霸六键", "Six Button Fighter", DOME, GLOW,        0x14264f, 0x070d20, 0xffb020, 0x23407c, 0xffffff, 0x1b3266, 0xffe2a0, 0x3f64ad, 0xffc21a, 0x0a1430, 0xffcf66, 0x23407c, 0x2f8fe6, 0xf0a800, 0xe1251b, 0x2f8fe6, 0xf0a800, 0xe1251b, 0x6b7da6, 0x6b7da6)
			.labels("轻拳", "中拳", "重拳", "轻脚", "中脚", "重脚", "7", "8").inEnglish("LP", "MP", "HP", "LK", "MK", "HK", "7", "8"),

		// of other stuff
		new Skin("霓虹", "Neon", NEON, SCAN,                        0x0d0a1c, 0x05040c, 0xff2fa8, 0x120d26, 0xffffff, 0x120d26, 0xffe27a, 0xffc93c, 0x2cff7e, 0x0b0818, 0x2cff7e, 0x2cff7e, 0xff2fa8, 0x28e0ff, 0xffd400, 0x8a5bff, 0xff7a2f, 0x2cff7e, 0x8a5bff, 0x8a5bff),
		new Skin("霓虹符号", "Neon Signs", NEON, SCAN,               0x090d1f, 0x04050d, 0x2f7de0, 0x0d1226, 0xffffff, 0x0d1226, 0x9fc4ff, 0x3f8bff, 0x3fc8ff, 0x080c1a, 0x3fc8ff, 0x3f8bff, 0xff5c52, 0x4f8dff, 0xf56ac4, 0x2fe0a0, 0x8a5bff, 0x8a5bff, 0x8a5bff, 0x8a5bff)
			.labels("○", "✕", "□", "△", "R1", "L1", "R2", "L2"),
		new Skin("透明线框", "Outline", LINE, PLAIN,                  0x1b1d24, 0x0f1015, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff),
		new Skin("磨砂玻璃", "Frosted Glass", GLASS, GLOW,            0x3d4a78, 0x1c2140, 0x7ad0ff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff),
		new Skin("彩色玻璃", "Coloured Glass", GLASS, GLOW,           0x2b2450, 0x120e28, 0xb18cff, 0xffffff, 0xffffff, 0xc9b8ff, 0xffffff, 0xffffff, 0xff8fb8, 0xffffff, 0xffffff, 0xb18cff, 0xff4f6f, 0xffb02e, 0x3fd07f, 0x3f9bff, 0xb18cff, 0xb18cff, 0xffffff, 0xffffff)
			.labels("A", "B", "Y", "X", "R", "L", "R2", "L2"),
		new Skin("糖果", "Candy", CANDY, PETALS,                    0xfff1f6, 0xffdbe8, 0xff8fb8, 0xffffff, 0xffffff, 0xffcf5c, 0x8a5200, 0xffb52e, 0xff7fae, 0xfff8f0, 0xe89ab6, 0x7fd9b0, 0xff7f9f, 0x62b8ff, 0x74d3a0, 0xb18cff, 0xffb347, 0xff8fd0, 0x9fd1e8, 0x9fd1e8),
		new Skin("金属", "Metal", METAL, BRUSHED,                    0x8b9099, 0x4c5058, 0xffffff, 0x9aa0aa, 0x23262c, 0xb7bcc5, 0x23262c, 0x5b6069, 0xc4c9d1, 0x3a3e46, 0xdfe3ea, 0x8f959f, 0xc4c9d1),
		new Skin("木纹机台", "Wooden Cabinet", DOME, WOOD,            0x9a6233, 0x6b3f1d, 0xffd27a, 0x2a1a0e, 0xffffff, 0x3a2414, 0xf6dfb0, 0xc48a4a, 0xd52b1e, 0x24160b, 0xe7c08a, 0x3a2414, 0xd52b1e, 0xd52b1e, 0xf3ead8, 0xf3ead8, 0x2b67b8, 0x2b67b8, 0x2f8f4e, 0x2f8f4e),
		new Skin("像素", "Pixels", PIXEL, DOTS,                     0x2b335f, 0x1a1f3f, 0x5fcde4, 0x0e1024, 0xffffff, 0x4b5694, 0xffffff, 0x0e1024, 0xe43b44, 0x181c38, 0x8b9bd8, 0x5a6988, 0xe43b44, 0xf77622, 0x3e8948, 0x0099db, 0xfeae34, 0xb55088, 0x5a6988, 0x5a6988),
		new Skin("樱花", "Cherry Blossom", CANDY, PETALS,            0xffeef2, 0xf7cfda, 0xe8739a, 0xffffff, 0xffffff, 0xd9577a, 0xffffff, 0xf3a9bd, 0xd9577a, 0xfff7f9, 0xd9577a, 0xe88aa5, 0xe8648a, 0xe8648a, 0xf29ab2, 0xf29ab2, 0xc98bb9, 0xc98bb9, 0xd8b0bc, 0xd8b0bc),
		new Skin("绿色荧屏", "Green Screen", NEON, SCAN,             0x061208, 0x030904, 0x2fbf4b, 0x071a0b, 0x8dffa0, 0x071a0b, 0x8dffa0, 0x2fbf4b, 0x4dff70, 0x04100a, 0x4dff70, 0x4dff70, 0x4dff70),
		new Skin("羊皮纸", "Parchment", FLAT, PAPER,                0xf1e6cd, 0xdfcfab, 0xa4522a, 0xcdb98f, 0xfff7ea, 0x7a4a2b, 0xfff3de, 0x9c7a4e, 0xa4522a, 0xe6d8b6, 0x8a6b45, 0x7a4a2b, 0xa4522a, 0xa4522a, 0x6f7d3c, 0x6f7d3c, 0xc08a2d, 0xc08a2d, 0x8d7a5c, 0x8d7a5c),
		new Skin("冰晶", "Ice", GLASS, PETALS,                      0xbfe6ff, 0x6fb4e6, 0xffffff, 0xffffff, 0x0f4a78, 0xffffff, 0x0f4a78, 0xffffff, 0xe9f8ff, 0xffffff, 0x1b6aa5, 0xffffff, 0x8fd4ff),
		new Skin("熔岩", "Lava", DOME, GLOW,                        0x2a0d08, 0x0d0403, 0xff5a1f, 0x7a2a12, 0xfff1d6, 0x3a120a, 0xffc78a, 0x9c3a18, 0xff6a1f, 0x140504, 0xff9a4d, 0x5a1d0e, 0xff4a1f, 0xff4a1f, 0xff9a1f, 0xff9a1f, 0xd12a2a, 0xd12a2a, 0x7a4a3a, 0x7a4a3a),
		new Skin("黑金", "Black and Gold", METAL, CARBON,            0x1c1a17, 0x0c0b09, 0xe2b65a, 0xb98a2b, 0x2a1d06, 0xd8b055, 0x2a1d06, 0x7a5a1c, 0xe2b65a, 0x0e0d0b, 0xe2b65a, 0xc79a3e, 0xe2b65a),
		new Skin("极简黑", "Plain Black", FLAT, PLAIN,               0x101114, 0x101114, 0x5b9cf0, 0x2a2c33, 0xe8eaf0, 0x23252b, 0xc9ccd6, 0x3a3d45, 0x3b3e48, 0x1a1b20, 0x8d91a0, 0x2c2e36, 0x33363f),
		new Skin("极简白", "Plain White", FLAT, PLAIN,               0xf4f5f8, 0xf4f5f8, 0x5b9cf0, 0xd5d8e0, 0x30343e, 0xffffff, 0x4a4f5c, 0xc9cdd8, 0x9aa1b2, 0xe7e9ef, 0x8b91a1, 0xffffff, 0xffffff),
	};

	private final Skin skin;
	private final Paint paint = new Paint();
	private final RectF box = new RectF();
	private final Path path = new Path();
	private final boolean numbers, chinese;

	/** With numbers on its buttons, or what the skin has there. */
	public PadPainter(int index, boolean numbers, boolean chinese) {
		skin = SKINS[(0 <= index && index < SKINS.length) ? index : 0];
		this.numbers = numbers;
		this.chinese = chinese;
	}

	/** What is on a button, 1 to 8. */
	public String getLabel(int number) {
		String[] labels = (!chinese && skin.englishLabels != null) ? skin.englishLabels : skin.labels;
		return (numbers || labels == null) ? String.valueOf(number) : labels[(number - 1) % labels.length];
	}

	public static int count() {
		return SKINS.length;
	}

	public static String name(int index, boolean chinese) {
		Skin skin = SKINS[(0 <= index && index < SKINS.length) ? index : 0];
		return chinese ? skin.name : skin.english;
	}

	//---------------------------------------------------------------- colours

	private static int opaque(int c) {
		return 0xff000000 | c;
	}

	private static int fade(int c, float alpha) {
		return (Math.round(255 * Math.max(0, Math.min(1, alpha))) << 24) | (c & 0xffffff);
	}

	private static int mix(int a, int b, float t) {
		int r = 0;
		for (int shift = 0; shift <= 24; shift += 8) {
			int x = (a >>> shift) & 0xff, y = (b >>> shift) & 0xff;
			r |= Math.round(x + (y - x) * t) << shift;
		}
		return r;
	}

	private static int light(int c, float t) {
		return mix(c, 0xffffffff, t);
	}

	private static int dark(int c, float t) {
		return mix(c, 0xff000000, t);
	}

	//---------------------------------------------------------------- brushes

	private Paint fill(int color) {
		paint.reset();
		paint.setAntiAlias(true);
		paint.setStyle(Paint.Style.FILL);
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

	private Paint soft(Paint p, float radius) {
		p.setMaskFilter(new BlurMaskFilter(Math.max(0.5f, radius), BlurMaskFilter.Blur.NORMAL));
		return p;
	}

	private Paint down(float top, float bottom, int... colors) {
		fill(0xff000000);
		paint.setShader(new LinearGradient(0, top, 0, bottom, colors, null, Shader.TileMode.CLAMP));
		return paint;
	}

	private Paint around(float x, float y, float radius, int... colors) {
		fill(0xff000000);
		paint.setShader(new RadialGradient(x, y, Math.max(1, radius), colors, null, Shader.TileMode.CLAMP));
		return paint;
	}

	private void text(Canvas c, String text, float x, float y, float size, int color, int shadow, float drop) {
		for (int pass = (shadow == 0) ? 1 : 0; pass < 2; pass++) {
			fill(pass == 0 ? shadow : color);
			paint.setTypeface(Typeface.DEFAULT_BOLD);
			paint.setTextAlign(Paint.Align.CENTER);
			paint.setTextSize(size);
			c.drawText(text, x, y - (paint.ascent() + paint.descent()) / 2 + (pass == 0 ? drop : 0), paint);
		}
	}

	private void glowText(Canvas c, String text, float x, float y, float size, int color) {
		fill(fade(color, .9f));
		paint.setTypeface(Typeface.DEFAULT_BOLD);
		paint.setTextAlign(Paint.Align.CENTER);
		paint.setTextSize(size);
		soft(paint, size * .16f);
		c.drawText(text, x, y - (paint.ascent() + paint.descent()) / 2, paint);
		text(c, text, x, y, size, light(color, .65f), 0, 0);
	}

	/** What is on a button: a sign, or a few letters as large as they fit. */
	private void mark(Canvas c, int number, float x, float y, float s, int color, int shadow, float drop, boolean glow) {
		String label = getLabel(number);
		if (!numbers && skin.inks != null)
			color = opaque(skin.inks[(number - 1) % skin.inks.length]);
		int sign = "○✕□△◀▲▶▼".indexOf(label);
		if (label.length() != 1 || sign < 0) {
			float size = (label.length() == 1) ? .37f * s : (label.charAt(0) > 0x3000) ? .25f * s : (label.length() == 2) ? .29f * s : (label.length() == 3) ? .25f * s : .21f * s;
			if (glow) glowText(c, label, x, y, size, color);
			else text(c, label, x, y, size, color, shadow, drop);
			return;
		}
		float r = .155f * s;
		for (int pass = glow ? 0 : (shadow == 0) ? 2 : 1; pass < 3; pass++) {
			int now = (pass == 0) ? fade(color, .9f) : (pass == 1) ? (glow ? 0 : shadow) : glow ? light(color, .6f) : color;
			if (now == 0) continue;
			float at = y + (pass == 1 ? drop : 0);
			line(now, .034f * s);
			if (pass == 0) soft(paint, .035f * s);
			path.reset();
			switch (sign) {
				case 0:
					c.drawCircle(x, at, r, paint);
					break;
				case 1:
					path.moveTo(x - r * .85f, at - r * .85f);
					path.lineTo(x + r * .85f, at + r * .85f);
					path.moveTo(x + r * .85f, at - r * .85f);
					path.lineTo(x - r * .85f, at + r * .85f);
					c.drawPath(path, paint);
					break;
				case 2:
					c.drawRect(x - r * .88f, at - r * .88f, x + r * .88f, at + r * .88f, paint);
					break;
				case 3:
					path.moveTo(x, at - r * 1.12f);
					path.lineTo(x + r * 1.08f, at + r * .78f);
					path.lineTo(x - r * 1.08f, at + r * .78f);
					path.close();
					c.drawPath(path, paint);
					break;
				default: {
					// the arrows of a pad that has some for its buttons
					int way = (sign == 5) ? 0 : (sign == 6) ? 1 : (sign == 7) ? 2 : 3;
					float ux = ARROW_X[way], uy = ARROW_Y[way], a = r * .8f;
					path.moveTo(x + ux * a, at + uy * a);
					path.lineTo(x - ux * a * .7f - uy * a, at - uy * a * .7f + ux * a);
					path.lineTo(x - ux * a * .7f + uy * a, at - uy * a * .7f - ux * a);
					path.close();
					paint.setStyle(Paint.Style.FILL);
					c.drawPath(path, paint);
					break;
				}
			}
		}
	}

	private void oval(Canvas c, float x, float y, float rx, float ry, Paint p) {
		box.set(x - rx, y - ry, x + rx, y + ry);
		c.drawOval(box, p);
	}

	private void round(Canvas c, float l, float t, float r, float b, float radius, Paint p) {
		box.set(l, t, r, b);
		c.drawRoundRect(box, radius, radius, p);
	}

	//---------------------------------------------------------------- squares for the skin made of them

	/** A disc of squares, lighter above and darker below. */
	private void blocks(Canvas c, float x, float y, float radius, int n, int color, int edge, boolean pressed) {
		float step = 2 * radius / n, left = x - radius, top = y - radius;
		for (int row = 0; row < n; row++) {
			for (int column = 0; column < n; column++) {
				float dx = column + .5f - n / 2f, dy = row + .5f - n / 2f, far = (float) Math.sqrt(dx * dx + dy * dy);
				if (far > n / 2f)
					continue;
				int now = color;
				if (far > n / 2f - 1.15f)
					now = edge;
				else if (far > n / 2f - 2.3f)
					now = ((dx + dy < 0) != pressed) ? light(color, .4f) : dark(color, .35f);
				c.drawRect(left + column * step, top + row * step, left + (column + 1) * step + .6f, top + (row + 1) * step + .6f, sharp(now));
			}
		}
	}

	private Paint sharp(int color) {
		fill(color);
		paint.setAntiAlias(false);
		return paint;
	}

	private static final int[] DIGITS = { 0x2c97, 0x73e7, 0x73cf, 0x5bc9, 0x79cf, 0x79ef, 0x7249, 0x7bef };

	/** Digits of three by five squares. */
	private void digit(Canvas c, int number, float x, float y, float size, int color) {
		int bits = DIGITS[Math.max(0, Math.min(7, number - 1))];
		float step = size / 5, left = x - 1.5f * step, top = y - 2.5f * step;
		for (int i = 0; i < 15; i++) {
			if (((bits >> (14 - i)) & 1) != 0)
				c.drawRect(left + (i % 3) * step, top + (i / 3) * step, left + (i % 3 + 1) * step + .6f, top + (i / 3 + 1) * step + .6f, sharp(color));
		}
	}

	//---------------------------------------------------------------- buttons

	/** One of the numbered buttons, 1 to 8. */
	public void drawButton(Canvas c, RectF r, int number, boolean pressed) {
		float s = Math.min(r.width(), r.height()), x = r.centerX(), y = r.centerY();
		int color = opaque(skin.caps[(number - 1) % skin.caps.length]);
		if (skin.sizes != null) s *= skin.sizes[(number - 1) % skin.sizes.length] * .89f;
		switch (skin.kind) {
			case DOME: {
				c.drawCircle(x, y + .03f * s, .44f * s, soft(fill(0x90000000), .035f * s));
				c.drawCircle(x, y, .44f * s, fill(dark(skin.ring, .72f)));
				c.drawCircle(x, y, .43f * s, line(skin.ring, .02f * s));
				float cap = (pressed ? .335f : .365f) * s;
				c.drawCircle(x, y, cap, down(y - cap, y + cap, light(color, pressed ? .15f : .45f), color, dark(color, .42f)));
				c.drawCircle(x, y, cap - .006f * s, line(fade(light(color, .6f), .45f), .012f * s));
				if (!pressed)
					oval(c, x, y - .17f * s, .25f * s, .15f * s, down(y - .32f * s, y - .02f * s, 0x70ffffff, 0x00ffffff));
				boolean pale = brightness(color) > .82f;
				mark(c, number, x, y, s, pale ? 0xff3a2a1c : skin.ink, pale ? 0 : 0x50000000, .012f * s, false);
				break;
			}
			case CONSOLE: {
				if (skin.socket) {
					float half = .43f * s, bend = .07f * s;
					round(c, x - half, y - half + .025f * s, x + half, y + half + .025f * s, bend, soft(fill(0x66000000), .03f * s));
					round(c, x - half, y - half, x + half, y + half, bend, down(y - half, y + half, light(skin.ring, .3f), skin.ring, dark(skin.ring, .16f)));
					round(c, x - half + .008f * s, y - half + .008f * s, x + half - .008f * s, y + half - .008f * s, bend, line(0x66ffffff, .01f * s));
				} else {
					c.drawCircle(x, y + .025f * s, .44f * s, soft(fill(0x60000000), .03f * s));
					c.drawCircle(x, y, .44f * s, down(y - .44f * s, y + .44f * s, light(skin.ring, .35f), skin.ring, dark(skin.ring, .22f)));
				}
				c.drawCircle(x, y, .385f * s, fill(dark(skin.ring, .62f)));
				float cap = (pressed ? .345f : .362f) * s;
				int face = pressed ? dark(color, .22f) : color;
				// (hollow: the light falls on its lower half)
				c.drawCircle(x, y, cap, down(y - cap, y + cap, light(face, .22f), face, dark(face, .2f)));
				c.drawCircle(x, y, cap * .86f, down(y - cap, y + cap, dark(face, .24f), face, light(face, .2f)));
				mark(c, number, x, y, s, skin.ink, 0x66000000, -.012f * s, false);
				break;
			}
			case NEON: {
				c.drawCircle(x, y, .38f * s, fill(fade(skin.ring, .88f)));
				if (pressed)
					c.drawCircle(x, y, .38f * s, around(x, y, .38f * s, fade(color, .75f), fade(color, .25f)));
				c.drawCircle(x, y, .38f * s, soft(line(fade(color, .95f), .055f * s), .045f * s));
				c.drawCircle(x, y, .38f * s, line(light(color, .45f), .022f * s));
				mark(c, number, x, y, s, color, 0, 0, true);
				break;
			}
			case LINE: {
				c.drawCircle(x, y, .41f * s, fill(pressed ? 0x66ffffff : 0x26000000));
				c.drawCircle(x, y, .41f * s, line(0x59000000, .036f * s));
				c.drawCircle(x, y, .41f * s, line(0xf0ffffff, .018f * s));
				mark(c, number, x, y, s, 0xf5ffffff, 0x59000000, .012f * s, false);
				break;
			}
			case GLASS: {
				c.drawCircle(x, y + .02f * s, .42f * s, soft(fill(0x40000000), .035f * s));
				c.drawCircle(x, y, .42f * s, down(y - .42f * s, y + .42f * s, fade(light(color, .5f), pressed ? .8f : .52f), fade(color, pressed ? .6f : .24f), fade(light(color, .3f), pressed ? .7f : .36f)));
				oval(c, x, y - .2f * s, .29f * s, .17f * s, down(y - .37f * s, y - .03f * s, 0x8cffffff, 0x00ffffff));
				c.drawCircle(x, y, .412f * s, line(0xa6ffffff, .014f * s));
				mark(c, number, x, y, s, skin.ink, 0x33000000, .01f * s, false);
				break;
			}
			case CANDY: {
				c.drawCircle(x, y + .035f * s, .41f * s, soft(fill(fade(dark(color, .35f), .55f)), .035f * s));
				c.drawCircle(x, y, .42f * s, fill(light(color, .72f)));
				float cap = (pressed ? .355f : .38f) * s;
				c.drawCircle(x, y, cap, down(y - cap, y + cap, light(color, pressed ? 0 : .28f), color, dark(color, .1f)));
				oval(c, x, y + .24f * s, .2f * s, .08f * s, down(y + .16f * s, y + .32f * s, 0x00ffffff, 0x59ffffff));
				c.save();
				c.rotate(-28, x, y);
				oval(c, x - .02f * s, y - .265f * s, .15f * s, .06f * s, fill(pressed ? 0x66ffffff : 0xd9ffffff));
				c.restore();
				mark(c, number, x, y + .01f * s, s, skin.ink, fade(dark(color, .45f), .6f), .016f * s, false);
				break;
			}
			case METAL: {
				c.drawCircle(x, y + .03f * s, .43f * s, soft(fill(0x80000000), .035f * s));
				c.drawCircle(x, y, .435f * s, down(y - .43f * s, y + .43f * s, light(skin.ring, .75f), dark(skin.ring, .25f), light(skin.ring, .45f), dark(skin.ring, .5f)));
				c.drawCircle(x, y, .375f * s, fill(dark(skin.ring, .72f)));
				float cap = (pressed ? .345f : .36f) * s;
				int face = pressed ? dark(color, .2f) : color;
				c.drawCircle(x, y, cap, down(y - cap, y + cap, light(face, .7f), light(face, .12f), dark(face, .22f), light(face, .1f), light(face, .5f)));
				for (float dy = -cap; dy < cap; dy += Math.max(2, .018f * s)) {
					float half = (float) Math.sqrt(Math.max(0, cap * cap - dy * dy)) * .97f;
					c.drawLine(x - half, y + dy, x + half, y + dy, line(0x0f000000, 1));
				}
				mark(c, number, x, y, s, skin.ink, 0x8cffffff, .014f * s, false);
				break;
			}
			case PLASTIC: {
				// one that stands out, of a console
				boolean bean = skin.beans && (number == 3 || number == 4);
				float cap = (pressed ? .385f : .4f) * s, wide = bean ? cap * 1.06f : cap, high = bean ? cap * .66f : cap;
				int face = pressed ? dark(color, .16f) : color;
				if (bean) {
					c.save();
					c.rotate(number == 3 ? 58 : -12, x, y);
				}
				oval(c, x, y + .035f * s, wide + .02f * s, high + .02f * s, soft(fill(0x73000000), .035f * s));
				oval(c, x, y, wide + .026f * s, high + .026f * s, fill(fade(dark(skin.ring, .45f), .9f)));
				oval(c, x, y, wide, high, down(y - high, y + high, light(face, pressed ? .1f : .3f), light(face, .04f), face, dark(face, .26f)));
				oval(c, x, y, wide - .008f * s, high - .008f * s, line(fade(light(face, .65f), .4f), .012f * s));
				if (!pressed)
					oval(c, x, y - high * .5f, wide * .64f, high * .36f, down(y - high * .86f, y - high * .14f, fade(0xffffffff, brightness(color) > .75f ? .5f : .3f), 0x00ffffff));
				if (bean) c.restore();
				boolean pale = brightness(color) > .62f;
				mark(c, number, x, y, s, skin.ink, pale ? 0x40ffffff : 0x59000000, .012f * s, false);
				break;
			}
			case PIXEL: {
				blocks(c, x, y, .43f * s, 18, pressed ? dark(color, .2f) : color, skin.ring, pressed);
				digit(c, number, x + .02f * s, y + .02f * s, .3f * s, fade(skin.ring, .7f));
				digit(c, number, x, y, .3f * s, skin.ink);
				break;
			}
			default: {
				c.drawCircle(x, y + .012f * s, .41f * s, soft(fill(0x40000000), .02f * s));
				c.drawCircle(x, y, .41f * s, fill(pressed ? mix(color, skin.accent, .45f) : color));
				c.drawCircle(x, y, .403f * s, line(pressed ? light(skin.accent, .3f) : fade(skin.line, .75f), .014f * s));
				mark(c, number, x, y, s, skin.ink, 0, 0, false);
				break;
			}
		}
	}

	private static float brightness(int c) {
		return (((c >> 16) & 0xff) * .3f + ((c >> 8) & 0xff) * .59f + (c & 0xff) * .11f) / 255f;
	}

	/** Start, coin and the like. */
	public void drawPill(Canvas c, RectF r, String label, boolean pressed) {
		float w = r.width(), h = r.height(), x = r.centerX(), y = r.centerY();
		float l = r.left + .06f * w, t = r.top + .17f * h, right = r.right - .06f * w, b = r.bottom - .17f * h, radius = (b - t) / 2;
		int color = pressed ? mix(skin.pill, skin.accent, .5f) : skin.pill;
		float size = .37f * h;
		if (label.length() > 4)
			size *= .8f;
		switch (skin.kind) {
			case NEON:
				round(c, l, t, right, b, radius, fill(fade(skin.pill, .88f)));
				if (pressed)
					round(c, l, t, right, b, radius, fill(fade(skin.line, .4f)));
				round(c, l, t, right, b, radius, soft(line(fade(skin.line, .9f), .06f * h), .06f * h));
				round(c, l, t, right, b, radius, line(light(skin.line, .4f), .03f * h));
				glowText(c, label, x, y, size, skin.pillInk);
				break;
			case LINE:
				round(c, l, t, right, b, radius, fill(pressed ? 0x66ffffff : 0x26000000));
				round(c, l, t, right, b, radius, line(0x59000000, .055f * h));
				round(c, l, t, right, b, radius, line(0xf0ffffff, .028f * h));
				text(c, label, x, y, size, 0xf5ffffff, 0x59000000, .015f * h);
				break;
			case GLASS:
				round(c, l, t, right, b, radius, down(t, b, fade(skin.pill, pressed ? .75f : .46f), fade(skin.pill, pressed ? .55f : .2f)));
				round(c, l, t, right, b, radius, line(0xa6ffffff, .025f * h));
				text(c, label, x, y, size, skin.pillInk, 0x33000000, .015f * h);
				break;
			case PIXEL: {
				float step = h / 18;
				c.drawRect(l + step, t, right - step, b, sharp(skin.ring));
				c.drawRect(l, t + step, right, b - step, sharp(skin.ring));
				c.drawRect(l + step, t + step, right - step, b - step, sharp(color));
				c.drawRect(l + step, t + step, right - step, t + 2 * step, sharp(light(color, .35f)));
				c.drawRect(l + step, b - 2 * step, right - step, b - step, sharp(dark(color, .35f)));
				text(c, label, x, y, size, skin.pillInk, skin.ring, step * .8f);
				break;
			}
			case METAL:
				round(c, l, t + .04f * h, right, b + .04f * h, radius, soft(fill(0x80000000), .05f * h));
				round(c, l, t, right, b, radius, down(t, b, light(color, .65f), color, dark(color, .28f), light(color, .3f)));
				round(c, l, t, right, b, radius, line(dark(skin.line, .1f), .025f * h));
				text(c, label, x, y, size, skin.pillInk, 0x80ffffff, .02f * h);
				break;
			case FLAT:
				round(c, l, t, right, b, radius, fill(color));
				round(c, l, t, right, b, radius, line(fade(skin.line, .8f), .025f * h));
				text(c, label, x, y, size, skin.pillInk, 0, 0);
				break;
			default:
				round(c, l, t + .045f * h, right, b + .045f * h, radius, soft(fill(0x70000000), .045f * h));
				round(c, l, t, right, b, radius, down(t, b, light(color, .16f), color, dark(color, .2f)));
				round(c, l, t, right, b, radius, line(skin.line, .028f * h));
				text(c, label, x, y, size, skin.pillInk, skin.kind == CANDY ? 0 : 0x59000000, .018f * h);
				break;
		}
	}

	//---------------------------------------------------------------- the stick

	private void arrow(Canvas c, float x, float y, float size, int direction, int color, float width) {
		// up, right, down, left
		float ux = (direction == 1) ? 1 : (direction == 3) ? -1 : 0, uy = (direction == 0) ? -1 : (direction == 2) ? 1 : 0;
		path.reset();
		path.moveTo(x - ux * size * .5f - uy * size, y - uy * size * .5f + ux * size);
		path.lineTo(x + ux * size * .5f, y + uy * size * .5f);
		path.lineTo(x - ux * size * .5f + uy * size, y - uy * size * .5f - ux * size);
		c.drawPath(path, line(color, width));
	}

	private static final int[] ARROW_X = { 0, 1, 0, -1 }, ARROW_Y = { -1, 0, 1, 0 };

	private void octagon(float x, float y, float radius) {
		path.reset();
		for (int i = 0; i < 8; i++) {
			double angle = Math.PI / 8 + i * Math.PI / 4;
			float px = x + radius * (float) Math.cos(angle), py = y + radius * (float) Math.sin(angle);
			if (i == 0) path.moveTo(px, py);
			else path.lineTo(px, py);
		}
		path.close();
	}

	/** What the stick moves in. */
	public void drawGate(Canvas c, RectF r) {
		float s = Math.min(r.width(), r.height()), x = r.centerX(), y = r.centerY();
		if (skin.octagon) {
			c.drawCircle(x, y + .012f * s, .483f * s, fill(0x40000000));
			c.drawCircle(x, y, .48f * s, down(y - .48f * s, y + .48f * s, light(skin.gate, .3f), skin.gate, dark(skin.gate, .2f)));
			octagon(x, y, .375f * s);
			c.drawPath(path, around(x, y, .4f * s, dark(skin.gate, .72f), dark(skin.gate, .45f)));
			c.drawPath(path, line(dark(skin.gate, .3f), .014f * s));
			for (int i = 0; i < 4; i++)
				arrow(c, x + ARROW_X[i] * .43f * s, y + ARROW_Y[i] * .43f * s, .028f * s, i, fade(skin.arrow, .95f), .013f * s);
			return;
		}
		switch (skin.kind) {
			case NEON:
				c.drawCircle(x, y, .465f * s, fill(fade(skin.gate, .85f)));
				c.drawCircle(x, y, .465f * s, soft(line(fade(skin.accent, .9f), .03f * s), .025f * s));
				c.drawCircle(x, y, .465f * s, line(light(skin.accent, .45f), .01f * s));
				c.drawCircle(x, y, .31f * s, line(fade(skin.arrow, .35f), .006f * s));
				break;
			case LINE:
				c.drawCircle(x, y, .48f * s, fill(0x26000000));
				c.drawCircle(x, y, .48f * s, line(0x59000000, .018f * s));
				c.drawCircle(x, y, .48f * s, line(0xf0ffffff, .009f * s));
				c.drawCircle(x, y, .31f * s, line(0x66ffffff, .006f * s));
				break;
			case GLASS:
				c.drawCircle(x, y, .48f * s, down(y - .48f * s, y + .48f * s, fade(skin.gate, .34f), fade(skin.gate, .1f), fade(skin.gate, .24f)));
				c.drawCircle(x, y, .476f * s, line(0x8cffffff, .008f * s));
				c.drawCircle(x, y, .31f * s, line(0x59ffffff, .006f * s));
				break;
			case PIXEL:
				blocks(c, x, y, .485f * s, 34, skin.gate, skin.cross, true);
				break;
			case METAL:
				c.drawCircle(x, y, .485f * s, down(y - .485f * s, y + .485f * s, light(skin.ring, .7f), dark(skin.ring, .2f), light(skin.ring, .3f), dark(skin.ring, .45f)));
				c.drawCircle(x, y, .445f * s, around(x, y, .445f * s, dark(skin.gate, .5f), skin.gate));
				c.drawCircle(x, y, .31f * s, line(fade(skin.arrow, .3f), .006f * s));
				break;
			case FLAT:
				c.drawCircle(x, y, .48f * s, fill(skin.gate));
				c.drawCircle(x, y, .476f * s, line(fade(skin.line, .7f), .008f * s));
				break;
			default: {
				boolean bright = brightness(skin.gate) > .5f;
				c.drawCircle(x, y + .012f * s, .483f * s, fill(0x4d000000));
				c.drawCircle(x, y, .48f * s, around(x, y, .48f * s, dark(skin.gate, bright ? .2f : .65f), dark(skin.gate, bright ? .1f : .35f), light(skin.gate, bright ? .1f : .12f)));
				c.drawCircle(x, y, .477f * s, line(bright ? dark(skin.gate, .25f) : light(skin.ring, .12f), .008f * s));
				c.drawCircle(x, y, .31f * s, line(fade(skin.arrow, .28f), .006f * s));
				break;
			}
		}
		for (int i = 0; i < 4; i++) {
			arrow(c, x + ARROW_X[i] * .405f * s, y + ARROW_Y[i] * .405f * s, .034f * s, i, fade(skin.arrow, .95f), .014f * s);
			float dx = ((i & 1) == 0) ? -.286f : .286f, dy = (i < 2) ? -.286f : .286f;
			c.drawCircle(x + dx * s, y + dy * s, .009f * s, fill(fade(skin.arrow, .75f)));
		}
	}

	/** What the thumb is on. */
	public void drawBall(Canvas c, RectF r) {
		float s = Math.min(r.width(), r.height()), x = r.centerX(), y = r.centerY(), radius = .385f * s;
		int color = skin.ball;
		switch (skin.thumb ? CONSOLE : skin.kind) {
			case NEON:
				c.drawCircle(x, y, radius, around(x, y, radius, fade(color, .45f), fade(dark(color, .75f), .95f)));
				c.drawCircle(x, y, radius, soft(line(color, .05f * s), .04f * s));
				c.drawCircle(x, y, radius, line(light(color, .5f), .018f * s));
				c.drawCircle(x, y, .08f * s, soft(fill(light(color, .4f)), .03f * s));
				break;
			case LINE:
				c.drawCircle(x, y, radius, fill(0x40ffffff));
				c.drawCircle(x, y, radius, line(0x59000000, .028f * s));
				c.drawCircle(x, y, radius, line(0xf0ffffff, .014f * s));
				break;
			case GLASS:
				c.drawCircle(x, y + .03f * s, radius, soft(fill(0x40000000), .04f * s));
				c.drawCircle(x, y, radius, down(y - radius, y + radius, fade(color, .85f), fade(color, .35f), fade(color, .6f)));
				oval(c, x, y - .17f * s, .25f * s, .14f * s, down(y - .31f * s, y - .03f * s, 0x99ffffff, 0x00ffffff));
				c.drawCircle(x, y, radius, line(0xbfffffff, .012f * s));
				break;
			case PIXEL:
				blocks(c, x, y, .4f * s, 18, color, skin.ring, false);
				break;
			case FLAT:
				c.drawCircle(x, y + .02f * s, radius, soft(fill(0x40000000), .03f * s));
				c.drawCircle(x, y, radius, fill(color));
				c.drawCircle(x, y, radius * .62f, line(fade(skin.ink, .25f), .012f * s));
				break;
			case CONSOLE:
			case METAL: {
				// a flat one with a hollow for the thumb
				c.drawCircle(x, y + .04f * s, radius, soft(fill(0x8c000000), .05f * s));
				if (skin.kind == METAL)
					c.drawCircle(x, y, radius, down(y - radius, y + radius, light(color, .75f), color, dark(color, .35f), light(color, .15f)));
				else
					c.drawCircle(x, y, radius, down(y - radius, y + radius, light(color, .3f), color, dark(color, .3f)));
				c.drawCircle(x, y, radius * .76f, down(y - radius, y + radius, dark(color, .4f), color, light(color, .22f)));
				c.drawCircle(x, y, radius * .76f, line(fade(dark(color, .6f), .6f), .008f * s));
				if (skin.octagon) {
					c.drawCircle(x, y, radius * .54f, line(fade(dark(color, .5f), .5f), .014f * s));
					c.drawCircle(x, y, radius * .3f, line(fade(dark(color, .5f), .5f), .014f * s));
				}
				break;
			}
			default:
				c.drawCircle(x, y + .05f * s, radius, soft(fill(0x99000000), .06f * s));
				c.drawCircle(x, y, radius, around(x - .12f * s, y - .15f * s, radius * 1.55f, light(color, .48f), color, dark(color, .5f)));
				c.save();
				c.rotate(-32, x - .15f * s, y - .18f * s);
				oval(c, x - .15f * s, y - .18f * s, .125f * s, .08f * s, fill(0x85ffffff));
				c.restore();
				break;
		}
	}

	private static final int[] CROSS = { -1, -3, 1, -3, 1, -1, 3, -1, 3, 1, 1, 1, 1, 3, -1, 3, -1, 1, -3, 1, -3, -1, -1, -1 };

	private void cross(float x, float y, float arm, float reach, float bend) {
		path.reset();
		int n = CROSS.length / 2;
		for (int i = 0; i < n; i++) {
			float px = x + at(CROSS[2 * i], arm, reach), py = y + at(CROSS[2 * i + 1], arm, reach);
			int before = (i + n - 1) % n, after = (i + 1) % n;
			float bx = x + at(CROSS[2 * before], arm, reach) - px, by = y + at(CROSS[2 * before + 1], arm, reach) - py;
			float ax = x + at(CROSS[2 * after], arm, reach) - px, ay = y + at(CROSS[2 * after + 1], arm, reach) - py;
			float bl = Math.abs(bx) + Math.abs(by), al = Math.abs(ax) + Math.abs(ay);
			if (i == 0)
				path.moveTo(px + bx / bl * bend, py + by / bl * bend);
			else
				path.lineTo(px + bx / bl * bend, py + by / bl * bend);
			path.quadTo(px, py, px + ax / al * bend, py + ay / al * bend);
		}
		path.close();
	}

	/** Four keys that point to the middle. */
	private void parts(Canvas c, float x, float y, float s, int pressed) {
		int color = skin.cross;
		for (int i = 0; i < 4; i++) {
			boolean on = (pressed & (1 << i)) != 0;
			float ux = ARROW_X[i], uy = ARROW_Y[i], vx = -uy, vy = ux, w = .125f * s, near = .065f * s, neck = .17f * s, far = .4f * s, bend = .035f * s;
			path.reset();
			path.moveTo(x + ux * near, y + uy * near);
			path.lineTo(x + ux * neck + vx * w, y + uy * neck + vy * w);
			path.lineTo(x + ux * (far - bend) + vx * w, y + uy * (far - bend) + vy * w);
			path.quadTo(x + ux * far + vx * w, y + uy * far + vy * w, x + ux * far + vx * (w - bend), y + uy * far + vy * (w - bend));
			path.lineTo(x + ux * far - vx * (w - bend), y + uy * far - vy * (w - bend));
			path.quadTo(x + ux * far - vx * w, y + uy * far - vy * w, x + ux * (far - bend) - vx * w, y + uy * (far - bend) - vy * w);
			path.lineTo(x + ux * neck - vx * w, y + uy * neck - vy * w);
			path.close();
			int face = on ? mix(color, skin.accent, .75f) : color;
			c.drawPath(path, soft(fill(0x80000000), .018f * s));
			c.drawPath(path, down(y - .4f * s, y + .4f * s, light(face, .24f), face, dark(face, .22f)));
			c.drawPath(path, line(fade(light(face, .55f), .5f), .008f * s));
			arrow(c, x + ux * .3f * s, y + uy * .3f * s, .038f * s, i, on ? 0xffffffff : light(color, .62f), .016f * s);
		}
	}

	private static float at(int part, float arm, float reach) {
		return (part == 1) ? arm : (part == -1) ? -arm : (part == 3) ? reach : -reach;
	}

	/** The cross, with the directions that are pressed (bits: up, right, down, left). */
	public void drawCross(Canvas c, RectF r, int pressed) {
		float s = Math.min(r.width(), r.height()), x = r.centerX(), y = r.centerY();
		float arm = .155f * s, reach = .4f * s, bend = (skin.kind == PIXEL) ? .001f : .03f * s;
		int color = skin.cross, arrows = skin.arrow;
		boolean bare = skin.kind == LINE || skin.kind == GLASS;
		if (skin.kind == PIXEL)
			blocks(c, x, y, .485f * s, 34, skin.gate, skin.gate, true);
		else if (skin.kind == NEON)
			c.drawCircle(x, y, .48f * s, fill(fade(skin.gate, .8f)));
		else if (bare)
			c.drawCircle(x, y, .48f * s, fill(skin.kind == LINE ? 0x26000000 : 0x2effffff));
		else
			c.drawCircle(x, y, .48f * s, fill(skin.gate));
		if (skin.kind != PIXEL)
			c.drawCircle(x, y, .477f * s, line(bare ? 0x8cffffff : skin.kind == NEON ? fade(skin.accent, .8f) : fade(skin.line, .7f), .008f * s));

		if (skin.crossShape == PARTS) {
			parts(c, x, y, s, pressed);
			return;
		}
		if (skin.crossShape == DISC) {
			// raised, on a round plate that tilts
			c.drawCircle(x, y, .41f * s, down(y - .41f * s, y + .41f * s, light(color, .22f), color, dark(color, .35f)));
			c.drawCircle(x, y, .405f * s, line(fade(light(color, .5f), .5f), .008f * s));
			reach = .36f * s;
			arm = .125f * s;
		}
		cross(x, y, arm, reach, bend);
		if (skin.kind == NEON) {
			c.drawPath(path, soft(line(fade(color, .95f), .035f * s), .028f * s));
			c.drawPath(path, line(light(color, .45f), .013f * s));
		} else if (skin.kind == LINE) {
			c.drawPath(path, line(0x59000000, .022f * s));
			c.drawPath(path, line(0xf0ffffff, .011f * s));
		} else if (skin.kind == GLASS) {
			c.drawPath(path, down(y - reach, y + reach, fade(color, .55f), fade(color, .22f), fade(color, .42f)));
			c.drawPath(path, line(0xa6ffffff, .01f * s));
		} else {
			if (skin.kind != FLAT && skin.kind != PIXEL)
				c.drawPath(path, soft(fill(0x73000000), .02f * s));
			if (skin.kind == METAL)
				c.drawPath(path, down(y - reach, y + reach, light(color, .7f), color, dark(color, .3f), light(color, .3f)));
			else if (skin.kind == FLAT || skin.kind == PIXEL)
				c.drawPath(path, fill(color));
			else
				c.drawPath(path, down(y - reach, y + reach, light(color, .18f), color, dark(color, .3f)));
			c.drawPath(path, line(skin.kind == PIXEL ? skin.ring : fade(light(color, .4f), .7f), (skin.kind == PIXEL ? .02f : .008f) * s));
			if (skin.kind != FLAT)
				c.drawCircle(x, y, .055f * s, fill(fade(dark(color, .55f), .8f)));
		}
		boolean pale = !bare && skin.kind != NEON && brightness(color) > .6f;
		int ink = (skin.kind == METAL) ? dark(color, .7f) : pale ? skin.arrow : (skin.kind == NEON || bare) ? arrows : light(color, .62f);
		for (int i = 0; i < 4; i++) {
			boolean on = (pressed & (1 << i)) != 0;
			float ax = x + ARROW_X[i] * .295f * s, ay = y + ARROW_Y[i] * .295f * s;
			if (on)
				round(c, ax - .125f * s, ay - .1f * s - Math.abs(ARROW_X[i]) * .025f * s, ax + .125f * s, ay + .1f * s + Math.abs(ARROW_X[i]) * .025f * s, bend, fill(fade(bare ? 0xffffffff : light(skin.accent, .1f), bare ? .5f : .85f)));
			arrow(c, ax, ay, .042f * s, i, on ? (brightness(skin.accent) > .6f ? 0xff2a2030 : 0xffffffff) : ink, .017f * s);
		}
	}

	//---------------------------------------------------------------- what all of it lies on

	/** As high as there is room, the upper part of it for what lies on it. */
	public void drawPanel(Canvas c, float w, float h, float usual) {
		Random random = new Random(7);
		c.drawRect(0, 0, w, h, down(0, h, skin.top, skin.bottom));
		boolean bright = brightness(skin.top) > .5f;
		float unit = w / 480;
		switch (skin.panel) {
			case GLOW:
				c.drawRect(0, 0, w, h, around(.78f * w, .62f * h, .45f * w, fade(skin.accent, .24f), fade(skin.accent, .08f), fade(skin.accent, 0)));
				c.drawRect(0, 0, w, h, around(.1f * w, .1f * h, .4f * w, fade(light(skin.top, .3f), .2f), fade(skin.top, 0)));
				break;
			case WOOD:
				for (int plank = 0; plank < 4; plank++) {
					float t = plank * h / 4, b = t + h / 4;
					c.drawRect(0, t, w, b, fill(fade((plank & 1) == 0 ? 0xff000000 : 0xffffffff, .05f + .03f * random.nextFloat())));
					for (int i = 0; i < 9; i++) {
						float y = t + (i + random.nextFloat()) * h / 36, wave = (1 + 3 * random.nextFloat()) * unit, long_ = (60 + 90 * random.nextFloat()) * unit, from = 6.28f * random.nextFloat();
						path.reset();
						path.moveTo(0, y);
						for (float x = 0; x <= w + 8 * unit; x += 8 * unit)
							path.lineTo(x, y + wave * (float) Math.sin(from + x / long_));
						c.drawPath(path, line(fade(0xff2a1404, .1f + .16f * random.nextFloat()), (.5f + random.nextFloat()) * unit));
					}
					c.drawRect(0, b - 1.4f * unit, w, b, fill(0x8c1c0c02));
					c.drawRect(0, b, w, b + unit, fill(0x33ffd9a0));
				}
				break;
			case BRUSHED:
				for (float y = 0; y < h; y += Math.max(1, .7f * unit))
					c.drawRect(0, y, w, y + 1, fill(fade(random.nextBoolean() ? 0xffffffff : 0xff000000, .05f * random.nextFloat())));
				c.drawRect(0, 0, w, h, around(.5f * w, -.1f * h, .8f * w, 0x2effffff, 0x00ffffff));
				break;
			case DOTS:
				for (float y = 6 * unit; y < h; y += 12 * unit) {
					for (float x = 6 * unit; x < w; x += 12 * unit)
						c.drawRect(x, y, x + 2 * unit, y + 2 * unit, sharp(fade(skin.accent, .13f)));
				}
				break;
			case PAPER:
				for (int i = 0; i < 1400; i++) {
					float x = w * random.nextFloat(), y = h * random.nextFloat(), size = (.4f + .9f * random.nextFloat()) * unit;
					c.drawRect(x, y, x + size * (1 + 2 * random.nextFloat()), y + size, fill(fade(0xff784a1e, .1f * random.nextFloat())));
				}
				c.drawRect(0, 0, w, h, around(.5f * w, .5f * h, .75f * w, 0x006e4b1e, 0x006e4b1e, 0x336e4b1e));
				break;
			case STRIPES: {
				float y = 88 * unit;
				c.drawRect(0, y, w, y + 5 * unit, fill(skin.accent));
				c.drawRect(0, y + 7 * unit, w, y + 9 * unit, fill(0xffd8b55b));
				c.drawRect(0, h - 7 * unit, w, h, fill(skin.accent));
				break;
			}
			case PLATE: {
				// a golden plate in the red case
				float edge = 9 * unit;
				c.drawRect(0, 0, w, h, down(0, h, light(skin.accent, .1f), dark(skin.accent, .15f)));
				round(c, edge, edge, w - edge, h - edge, 12 * unit, fill(0x59000000));
				round(c, edge, edge + unit, w - edge, h - edge, 12 * unit, down(edge, h - edge, light(skin.top, .16f), skin.top, skin.bottom));
				for (float y = edge + 4 * unit; y < h - edge - 4 * unit; y += Math.max(1, .8f * unit))
					c.drawRect(edge + 3 * unit, y, w - edge - 3 * unit, y + 1, fill(fade(random.nextBoolean() ? 0xffffffff : 0xff000000, .045f * random.nextFloat())));
				c.drawRect(edge, 89 * unit, w - edge, 91 * unit, fill(fade(skin.accent, .85f)));
				break;
			}
			case HALVES:
				// one colour for each hand
				c.drawRect(0, 0, w / 2, h, down(0, h, light(skin.top, .1f), skin.top, dark(skin.top, .14f)));
				c.drawRect(w / 2, 0, w, h, down(0, h, light(skin.bottom, .1f), skin.bottom, dark(skin.bottom, .14f)));
				c.drawRect(w / 2 - 1.2f * unit, 0, w / 2 + 1.2f * unit, h, fill(0x8c1a1b1f));
				break;
			case SCAN:
				for (float y = 0; y < h; y += 3 * unit)
					c.drawRect(0, y, w, y + unit, fill(fade(skin.accent, .05f)));
				c.drawRect(0, 0, w, h, around(.5f * w, .55f * h, .6f * w, fade(skin.accent, .12f), fade(skin.accent, 0)));
				break;
			case PETALS:
				for (int i = 0; i < 26; i++) {
					float x = w * random.nextFloat(), y = h * random.nextFloat(), size = (4 + 13 * random.nextFloat()) * unit;
					c.save();
					c.rotate(360 * random.nextFloat(), x, y);
					oval(c, x, y, size, size * .62f, fill(fade(random.nextInt(3) == 0 ? skin.accent : 0xffffffff, .1f + .2f * random.nextFloat())));
					c.restore();
				}
				break;
			case CARBON: {
				float step = 5 * unit;
				for (int row = 0; row * step < h; row++) {
					for (int column = row & 1; column * step < w; column += 2)
						c.drawRect(column * step, row * step, (column + 1) * step, (row + 1) * step, down(row * step, (row + 1) * step, 0x14ffffff, 0x05000000));
				}
				break;
			}
		}
		// slots of a loudspeaker, where there is nothing else
		float foot = .6f * (h - usual);
		if (foot > 44 * unit) {
			float high = Math.min(.3f * foot, 30 * unit), y = h - .46f * foot - high / 2, step = 15 * unit;
			for (int i = -3; i <= 3; i++) {
				float x = w / 2 + i * step;
				c.save();
				c.rotate(24, x, y + high / 2);
				round(c, x - 2.8f * unit, y + unit, x + 2.8f * unit, y + high + unit, 2.8f * unit, fill(bright ? 0xa6ffffff : brightness(skin.bottom) < .13f ? 0x1affffff : 0x3dffffff));
				round(c, x - 2.8f * unit, y, x + 2.8f * unit, y + high, 2.8f * unit, fill(bright ? 0x73000000 : brightness(skin.bottom) < .13f ? 0xff2c2c33 : 0xcc000000));
				c.restore();
			}
		}

		// its upper edge
		c.drawRect(0, 0, w, Math.max(1, 1.2f * unit), fill(bright ? 0x8cffffff : fade(light(skin.line, .1f), .65f)));
	}
}
