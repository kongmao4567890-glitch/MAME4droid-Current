// license:various, see the comments in each
// copyright-holders:their authors, and the EX emulators in the version of the same translator
/***************************************************************************

    emu_shaders.ipp

    The display filters of the EX emulators: their shaders and the pictures
    some of them read. Generated from EmuFramework/res/shaders.

***************************************************************************/

static const struct { const char* name; const char* text; } SHADER_TEXTS[] = {
{ "aa-f", R"glsl(/* AA shader 4.o
 *
 * Copyright (C) 2005 guest(r) - guest.r@gmail.com
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your option)
 * any later version.
 *
 * As bundled with DraStic (AA.dsd); the original is in
 * libretro/common-shaders, anti-aliasing/shaders/aa-shader-4.o.cg. Ported to
 * EmuFramework's shader format: the half-texel neighbour offsets from the
 * original vertex shader are computed here, u_texture_size.xy ->
 * 1.0 / srcPixels, u_texture/texture2D -> TEX/TEXTURE. Each pixel is blended
 * with the neighbours along the direction that changes least, which rounds
 * off stair-stepped edges.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

void main()
{
    vec2 half_texel = 0.5 / srcPixels;
    vec2 dg1 = vec2(half_texel.x, half_texel.y);
    vec2 dg2 = vec2(-half_texel.x, half_texel.y);
    vec2 dx = vec2(half_texel.x, 0.0);
    vec2 dy = vec2(0.0, half_texel.y);
    vec2 uv = texUVOut;

    vec3 c00 = TEXTURE(TEX, uv - dg1).xyz;
    vec3 c10 = TEXTURE(TEX, uv - dy).xyz;
    vec3 c20 = TEXTURE(TEX, uv + dg2).xyz;
    vec3 c01 = TEXTURE(TEX, uv - dx).xyz;
    vec3 c11 = TEXTURE(TEX, uv).xyz;
    vec3 c21 = TEXTURE(TEX, uv + dx).xyz;
    vec3 c02 = TEXTURE(TEX, uv - dg2).xyz;
    vec3 c12 = TEXTURE(TEX, uv + dy).xyz;
    vec3 c22 = TEXTURE(TEX, uv + dg1).xyz;
    vec3 dt = vec3(1.0, 1.0, 1.0);
    float d1 = 1.0 / (dot(abs(c00 - c22), dt) + 0.0001);
    float d2 = 1.0 / (dot(abs(c20 - c02), dt) + 0.0001);
    float hl = 1.0 / (dot(abs(c01 - c21), dt) + 0.0001);
    float vl = 1.0 / (dot(abs(c10 - c12), dt) + 0.0001);
    FRAGCOLOR = vec4(0.3333 * ((vl * (c10 + c12) + hl * (c01 + c21) + d2 * (c20 + c02) + d1 * (c00 + c22))
        / (hl + vl + d1 + d2) + c11), 1.0);
}
)glsl" },
{ "aperture-grille-f", R"glsl(// SPDX-License-Identifier: GPL-3.0-or-later
// Aperture grille: the vertical RGB phosphor stripes of a Trinitron-style
// arcade monitor, plus a gentle scanline.
//
// The 3x render target gives exactly three output columns per source pixel, so
// one column can be handed to each phosphor with no resampling. The mask
// swallows roughly half the light, so the result is divided by the mask's own
// average to keep the picture as bright as it went in; all of that happens in
// linear light, otherwise the compensation overshoots the midtones.
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

// How much light the two unlit stripes of a triad still pass.
// How dark the two phosphors that aren't lit get. A real grille is harsher
// than this, but on an LCD a hard mask reads as coloured vertical lines rather
// than as a tube, so it is deliberately gentle.
const float MASK_FLOOR = 0.55;
// Scanline beam half-width, in source lines, at black and at white.
const float NARROW = 0.38;
const float WIDE = 0.58;
const float SQRT_TWO_PI = 2.5066283;

void main()
{
    vec3 linear = pow(TEXTURE(TEX, texUVOut).rgb, vec3(2.2));
    float lum = dot(linear, vec3(0.2126, 0.7152, 0.0722));

    // Which of the three phosphor columns this output pixel falls on.
    // The triad belongs to the display, not to the signal: a real grille's
    // pitch is a property of the tube, and the same is true of every shader
    // that gets this right (crt-lottes masks off gl_FragCoord too). Tying it
    // to source pixels made a triad 6.75 screen pixels wide on a Game Boy and
    // 1.5 on Saturn, and on most systems it lands on a fraction of a pixel, so
    // the stripes beat against the pixel grid. gl_FragCoord is the target
    // pixel, and the target is the size of the area drawn on screen.
    float column = mod(floor(gl_FragCoord.x), 3.0);
    vec3 mask = vec3(MASK_FLOOR);
    mask.r += (1.0 - MASK_FLOOR) * (1.0 - min(abs(column - 0.0), 1.0));
    mask.g += (1.0 - MASK_FLOOR) * (1.0 - min(abs(column - 1.0), 1.0));
    mask.b += (1.0 - MASK_FLOOR) * (1.0 - min(abs(column - 2.0), 1.0));
    // Average transmission of one triad, used to undo the mask's dimming.
    const float maskAverage = (1.0 + 2.0 * MASK_FLOOR) / 3.0;

    float offset = fract(texUVOut.y * srcPixels.y) - 0.5;
    float width = mix(NARROW, WIDE, lum);
    float beam = exp(-(offset * offset) / (2.0 * width * width));
    float area = min(width * SQRT_TWO_PI, 1.0);

    linear *= mask / maskAverage * (beam / area);
    FRAGCOLOR = vec4(pow(clamp(linear, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
}
)glsl" },
{ "bicubic-f", R"glsl(/*
   Bicubic multipass Shader

   Copyright (C) 2011-2022 Hyllian - sergiogdb@gmail.com

   Permission is hereby granted, free of charge, to any person obtaining a copy
   of this software and associated documentation files (the "Software"), to deal
   in the Software without restriction, including without limitation the rights
   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
   copies of the Software, and to permit persons to whom the Software is
   furnished to do so, subject to the following conditions:

   The above copyright notice and this permission notice shall be included in
   all copies or substantial portions of the Software.

   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
   FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
   LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
   THE SOFTWARE.

*/

/* Ported to EmuFramework's shader format from ReShade's interpolation/bicubic.fx.
 * The original filters along X into a screen-sized buffer, then along Y; this
 * is one pass at display resolution over the same 4x4 source neighbourhood
 * with the same separable weights, so the result is the same (except that the
 * original's 8-bit intermediate buffer clamped the horizontal result's
 * overshoot before the vertical filter). B and C come from the BICUBIC_B /
 * BICUBIC_C defines the engine passes (Mitchell-Netravali 1/3, 1/3 if unset;
 * Catmull-Rom 0, 0.5; B-Spline 1, 0; Hermite 0, 0). B_PRESCALE is 1 and
 * anti-ringing is off, as by default. NormalizedNativePixelSize is
 * 1.0 / srcPixels. The float4x4 weight matrix (row-major in HLSL) is written
 * out as one dot product per tap.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

#ifndef BICUBIC_B
#define BICUBIC_B (1.0/3.0)
#endif
#ifndef BICUBIC_C
#define BICUBIC_C (1.0/3.0)
#endif

// Weights of the taps at -1, 0, 1 and 2 for fractional position fp
vec4 bicubicWeights(float fp)
{
	const float bf = BICUBIC_B;
	const float cf = BICUBIC_C;
	vec4 t = vec4(fp*fp*fp, fp*fp, fp, 1.0);
	return vec4(
		dot(vec4(           (-bf - 6.0*cf)/6.0,         (3.0*bf + 12.0*cf)/6.0, (-3.0*bf - 6.0*cf)/6.0,             bf/6.0), t),
		dot(vec4( (12.0 - 9.0*bf - 6.0*cf)/6.0, (-18.0 + 12.0*bf + 6.0*cf)/6.0,                    0.0, (6.0 - 2.0*bf)/6.0), t),
		dot(vec4(-(12.0 - 9.0*bf - 6.0*cf)/6.0, (18.0 - 15.0*bf - 12.0*cf)/6.0,  (3.0*bf + 6.0*cf)/6.0,             bf/6.0), t),
		dot(vec4(            (bf + 6.0*cf)/6.0,                            -cf,                    0.0,                0.0), t));
}

// Horizontal pass of the original for the source row at tc
vec3 bicubicRow(vec2 tc, vec2 ps, vec4 w)
{
	vec3 C0 = TEXTURE(TEX, tc + ps*vec2(-1.0, 0.0)).rgb;
	vec3 C1 = TEXTURE(TEX, tc + ps*vec2( 0.0, 0.0)).rgb;
	vec3 C2 = TEXTURE(TEX, tc + ps*vec2( 1.0, 0.0)).rgb;
	vec3 C3 = TEXTURE(TEX, tc + ps*vec2( 2.0, 0.0)).rgb;
	return w.x*C0 + w.y*C1 + w.z*C2 + w.w*C3;
}

void main()
{
	// Both dimensions are unfiltered, so it looks for lores pixels.
	vec2 ps  = 1.0 / srcPixels;
	vec2 pos = texUVOut * srcPixels - vec2(0.5, 0.5);
	vec2 tc  = (floor(pos) + vec2(0.5)) * ps;
	vec2 fp  = fract(pos);

	vec4 wx = bicubicWeights(fp.x);
	vec4 wy = bicubicWeights(fp.y);

	vec3 color =
		wy.x * bicubicRow(tc + ps*vec2(0.0, -1.0), ps, wx) +
		wy.y * bicubicRow(tc + ps*vec2(0.0,  0.0), ps, wx) +
		wy.z * bicubicRow(tc + ps*vec2(0.0,  1.0), ps, wx) +
		wy.w * bicubicRow(tc + ps*vec2(0.0,  2.0), ps, wx);

	FRAGCOLOR = vec4(color, 1.0);
}
)glsl" },
{ "bloom-f", R"glsl(/* Bloom
 *
 * As bundled with PPSSPP (bloom.fsh) and DraStic (bloom.dsd), GPL-2.0-or-later.
 * Ported to EmuFramework's shader format: sampler0/texture2D -> TEX/TEXTURE.
 * The original steps 0.004 of the texture per tap, which is about one pixel
 * of a 256-wide image; here the step is exactly one source pixel so the glow
 * has the same reach on every system.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

const float amount = 0.60; // suitable range = 0.00 - 1.00
const float power = 0.5;   // suitable range = 0.0 - 1.0

void main()
{
    vec2 texel = 1.0 / srcPixels;
    vec3 color = TEXTURE(TEX, texUVOut).xyz;
    vec3 sum = vec3(0.0);
    for(int i = -3; i < 3; i++)
    {
        sum += TEXTURE(TEX, texUVOut + vec2(-1.0, float(i)) * texel).xyz * amount;
        sum += TEXTURE(TEX, texUVOut + vec2( 0.0, float(i)) * texel).xyz * amount;
        sum += TEXTURE(TEX, texUVOut + vec2( 1.0, float(i)) * texel).xyz * amount;
    }

    vec3 bloom;
    if(color.r < 0.3 && color.g < 0.3 && color.b < 0.3)
        bloom = sum * sum * 0.012 + color;
    else if(color.r < 0.5 && color.g < 0.5 && color.b < 0.5)
        bloom = sum * sum * 0.009 + color;
    else
        bloom = sum * sum * 0.0075 + color;

    FRAGCOLOR = vec4(mix(color, bloom, power), 1.0);
}
)glsl" },
{ "brightness-f", R"glsl(// Simple brightness
//
// Dolphin post-processing shader (simple-brightness.glsl); the source file
// has no licence header.
// Ported to EmuFramework's shader format: Sample() -> TEXTURE(TEX, texUVOut),
// HLSL types -> GLSL, saturate() -> clamp(). Scales luma (Y of YUV) and
// leaves chroma alone. The original's default BRIGHTNESS_SCALE of 1.0 does
// nothing, so this port uses 1.25 (25% brighter). Runs at the source's
// resolution.

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif

#ifndef BRIGHTNESS_SCALE
#define BRIGHTNESS_SCALE 1.25
#endif

void main()
{
  vec4 color = TEXTURE(TEX, texUVOut);
  float brightness_scale = BRIGHTNESS_SCALE;

  // rgb->yuv
  vec3 yuv;
  yuv.r = dot(color.rgb, vec3(0.299, 0.587, 0.114));
  yuv.g = dot(color.rgb, vec3(-0.14713, -0.28886, 0.436));
  yuv.b = dot(color.rgb, vec3(0.615, -0.51499, -0.10001));

  // apply brightness to y
  yuv.r = clamp(yuv.r * brightness_scale, 0.0, 1.0);

  // yuv->rgb
  color.r = dot(yuv, vec3(1.0, 0.0, 1.13983));
  color.g = dot(yuv, vec3(1.0, -0.39465, -0.58060));
  color.b = dot(yuv, vec3(1.0, 2.03211, 0.0));
  color.rgb = clamp(color.rgb, 0.0, 1.0);

  FRAGCOLOR = vec4(color.rgb, 1.0);
}
)glsl" },
{ "calibrator-f", R"glsl(/*==========================================*/
/*=======Calibrator by PavelDurov1488=======*/
/*==========It's not ready yet...===========*/
/*===I need to add blur, dynamic noise...===*/

// Dolphin post-processing shader (Cccalibrator.glsl); the source file has no
// licence header.
// Ported to EmuFramework's shader format: options fixed at their defaults
// (LUMINANCE 1.2, ORANGECYAN 1.2, MAGENTAGREEN 1.2, BLACK 10, WHITE 240,
// NOISE 10), Sample() -> TEXTURE(TEX, texUVOut), GetCoordinates() ->
// texUVOut, HLSL types -> GLSL. The unused GetTime() value and the unused
// SATURATION option are dropped. Runs at display resolution: the 1/255 dither
// is hashed from texUVOut, so it varies per screen pixel (static, not
// animated) like the original.
//
// Adjusts luma gamma and I/Q (orange-cyan, magenta-green) gain in YIQ, lifts
// black to 10/255 and lowers white to 240/255, then adds colour-dependent
// noise.

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif

#define LUMINANCE 1.2
#define ORANGECYAN 1.2
#define MAGENTAGREEN 1.2
#define BLACK 10.0
#define WHITE 240.0
#define NOISE 10.0

float pseudoNoise(vec2 co)
{
return fract(sin(dot(vec2(co.x+0.513,co.y+0.4124) ,vec2(12.9898,78.233))) * 43758.5453); //pseudo random number generator
}

void main()
{
  vec2 texcoord = texUVOut;
  vec4 color = TEXTURE(TEX, texcoord);

  // rgb->yiq
  vec3 yuv;
  yuv.r = pow(dot(color.rgb, vec3(0.299, 0.587, 0.114)),LUMINANCE);
  yuv.g = dot(color.rgb, vec3(0.595716,-0.274453,-0.321263))*ORANGECYAN;
  yuv.b = dot(color.rgb, vec3(0.211456,-0.522591, 0.311135))*MAGENTAGREEN;

  // yiq->rgb
  color.r = dot(yuv, vec3(1.0, 0.95629572, 0.62102442));
  color.g = dot(yuv, vec3(1.0,-0.27212210,-0.64738060));
  color.b = dot(yuv, vec3(1.0,-1.10698902, 1.70461500));
  color.rgb = clamp(color.rgb*WHITE/255.0+BLACK/255.0-color.rgb*BLACK/255.0+(pseudoNoise(texcoord))*1.0/255.0, 0.0, 1.0);

  color.rgb = clamp(color.rgb+(pseudoNoise(vec2(color.r+color.b,color.g+color.b))-0.5)*NOISE/255.0, 0.0, 1.0);
  FRAGCOLOR = vec4(color.rgb, 1.0);
}
)glsl" },
{ "cartoon-f", R"glsl(/* Cartoon shader
 *
 * Copyright (C) 2006 guest(r) - guest.r@gmail.com
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your option)
 * any later version.
 *
 * As bundled with PPSSPP and DraStic (cartoon.dsd). Ported to EmuFramework's
 * shader format: the 0.8 texel neighbour offsets from the original vertex
 * shader are computed here, u_texelDelta -> 1.0 / srcPixels,
 * sampler0/texture2D -> TEX/TEXTURE. Posterises the colours and darkens edges
 * into outlines.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

const float bb = 0.5; // effects black border sensitivity; from 0.0 to 1.0

void main()
{
    vec2 texel = 0.8 / srcPixels;
    vec2 dg1 = vec2(texel.x, texel.y);
    vec2 dg2 = vec2(-texel.x, texel.y);
    vec2 dx = vec2(texel.x, 0.0);
    vec2 dy = vec2(0.0, texel.y);
    vec2 uv = texUVOut;

    vec3 c00 = TEXTURE(TEX, uv - dg1).xyz;
    vec3 c10 = TEXTURE(TEX, uv - dy).xyz;
    vec3 c20 = TEXTURE(TEX, uv + dg2).xyz;
    vec3 c01 = TEXTURE(TEX, uv - dx).xyz;
    vec3 c11 = TEXTURE(TEX, uv).xyz;
    vec3 c21 = TEXTURE(TEX, uv + dx).xyz;
    vec3 c02 = TEXTURE(TEX, uv - dg2).xyz;
    vec3 c12 = TEXTURE(TEX, uv + dy).xyz;
    vec3 c22 = TEXTURE(TEX, uv + dg1).xyz;
    vec3 dt = vec3(1.0, 1.0, 1.0);

    float d1 = dot(abs(c00 - c22), dt);
    float d2 = dot(abs(c20 - c02), dt);
    float hl = dot(abs(c01 - c21), dt);
    float vl = dot(abs(c10 - c12), dt);
    float d = bb * (d1 + d2 + hl + vl) / (dot(c11, dt) + 0.15);

    float lc = 4.0 * length(c11);
    float f = fract(lc); f *= f;
    lc = 0.25 * (floor(lc) + f * f) + 0.05;
    // normalize() of black is undefined; nudge it off zero
    c11 = 4.0 * normalize(c11 + vec3(0.00001));
    vec3 frct = fract(c11); frct *= frct;
    c11 = floor(c11) + 0.05 * dt + frct * frct;
    FRAGCOLOR = vec4(0.25 * lc * (1.1 - d * sqrt(d)) * c11, 1.0);
}
)glsl" },
{ "composite-f", R"glsl(// SPDX-License-Identifier: GPL-3.0-or-later
// Composite video: sharp luma, smeared chroma.
//
// An RF or composite connection carries brightness at full bandwidth and
// colour at roughly a third of it, which is why console art of the era leans
// on colours bleeding into each other -- dithered skies reading as gradients,
// adjacent columns blending into shades the palette never had. This
// reproduces the bandwidth split rather than the modulation: luma is taken
// from the pixel itself, chroma from a weighted run of horizontal neighbours.
//
// Luma is bandwidth-limited too, just far less than chroma, so it gets a
// light three-tap smear of its own -- without it a greyscale image would come
// out pixel-identical to no filter at all.
//
// No frame counter is involved, so there is no dot crawl and no flicker; this
// is the still-frame half of the look.
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

const vec3 LUMA = vec3(0.299, 0.587, 0.114);
// How far the colour carrier is allowed to bleed, in source pixels.
const float CHROMA_TAPS = 2.0;
// Weight of each horizontal neighbour in the luma smear.
const float LUMA_BLEED = 0.14;

// Chroma is carried as the colour difference from luma, so it can be filtered
// on its own and added back without touching brightness.
vec3 chromaAt(vec2 uv)
{
    vec3 color = TEXTURE(TEX, uv).rgb;
    return color - vec3(dot(color, LUMA));
}

void main()
{
    vec2 center = (floor(texUVOut * srcPixels) + 0.5) / srcPixels;
    float stepX = 1.0 / srcPixels.x;

    vec3 own = TEXTURE(TEX, center).rgb;
    float luma = dot(own, LUMA) * (1.0 - 2.0 * LUMA_BLEED)
        + dot(TEXTURE(TEX, center - vec2(stepX, 0.0)).rgb, LUMA) * LUMA_BLEED
        + dot(TEXTURE(TEX, center + vec2(stepX, 0.0)).rgb, LUMA) * LUMA_BLEED;

    // Triangular window over +/- CHROMA_TAPS neighbours: 1,2,3,2,1.
    vec3 chroma = chromaAt(center) * 3.0;
    chroma += (chromaAt(center - vec2(stepX, 0.0)) + chromaAt(center + vec2(stepX, 0.0))) * 2.0;
    chroma += chromaAt(center - vec2(stepX * CHROMA_TAPS, 0.0))
            + chromaAt(center + vec2(stepX * CHROMA_TAPS, 0.0));
    chroma /= 9.0;

    FRAGCOLOR = vec4(clamp(vec3(luma) + chroma, 0.0, 1.0), 1.0);
}
)glsl" },
{ "crt-curved-f", R"glsl(/* CRT TV (curved glow)
 *
 * Written for EmuFramework. Modelled on photos of a 16-bit console on a
 * consumer CRT set: a curved screen with rounded, darkened corners, strong
 * scanlines whose beam swells on bright lines (so a white border is a stack
 * of thick lines with thin gaps and a dark floor is thin lines with wide
 * ones), a soft composite-like smear along each line with the red and blue
 * guns slightly out of convergence, a warm saturated picture, and a halo of
 * light around bright text and borders.
 *
 * Last pass of three: TEX is the bright-weighted blur from the two
 * crt-glow-blur-f.txt passes (the halo), ORIG the emulated frame.
 *
 * Each scanline is a gaussian beam across the line, normalised by its width
 * so a thin beam is a brighter one: the gaps between lines redistribute the
 * light instead of throwing it away, which keeps the picture about as bright
 * as without the effect. What the phosphor can't show is folded back by a
 * soft knee. Along the line the colour is a gaussian over five source
 * pixels per gun, which gives the smear and the colour fringes in one go.
 *
 * Runs at display resolution. The beam is never narrower than a screen
 * pixel, so the lines stay even at the non-integer 3-5x a phone gives.
 *
 * Variants (fragmentDefines):
 *   default          curved screen, rounded corners, vignette
 *   CRT_CURVED_FLAT  the same picture on a flat screen, square corners
 *
 * crtTuning (user settings, 1 = as designed): x scales the glow, y blends
 * from no scanlines (0) to full ones (1), z scales the curvature and corner
 * rounding.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform sampler2D ORIG;
uniform vec2 origPixels;
uniform vec2 targetPixels;
uniform vec3 crtTuning;

#ifdef CRT_CURVED_FLAT
const vec2 WARP = vec2(0.0, 0.0);
const float CORNER = 0.0;      // corner radius, fraction of the screen height
const float VIGNETTE = 0.12;   // exponent of the edge falloff, 0 = none
#else
const vec2 WARP = vec2(1.0 / 36.0, 1.0 / 26.0);
const float CORNER = 0.045;
const float VIGNETTE = 0.22;
#endif
const float BEAM_DARK = 0.19;   // beam sigma of a black line, in lines
const float BEAM_BRIGHT = 0.29; // beam sigma of a full-intensity line
const float SOFT_X = 0.62;      // smear along the line, sigma in source pixels
const float CONVERGENCE = 0.20; // red gun lands this far left, blue right
const float BLOOM = 0.60;       // halo strength around bright areas
const float HALO_SELF = 0.85;   // how much of a pixel's own light its halo leaves out
const float OUTER_GLOW = 0.35;  // halo spilling past the curved edge
const float GAIN = 1.04;
const float SATURATION = 1.08;
const vec3 TINT = vec3(1.04, 1.0, 0.92); // warm
const float KNEE = 0.78;
const float INV_SQRT_2PI = 0.39894228;
const vec3 CONV = vec3(CONVERGENCE, 0.0, -CONVERGENCE);

vec2 warp(vec2 uv, vec2 amount)
{
	vec2 p = uv * 2.0 - 1.0;
	p *= vec2(1.0 + p.y * p.y * amount.x, 1.0 + p.x * p.x * amount.y);
	return p * 0.5 + 0.5;
}

vec3 fetchLinear(vec2 pixelCentre)
{
	return pow(TEXTURE(ORIG, pixelCentre / origPixels).rgb, vec3(2.2));
}

// One scanline's colour at horizontal position x (source pixels), each gun
// sampled with its own convergence offset.
vec3 lineColor(float row, float x)
{
	float centre = floor(x) + 0.5;
	vec3 sum = vec3(0.0);
	vec3 total = vec3(0.0);
	for(int i = -2; i <= 2; i++)
	{
		float tx = centre + float(i);
		vec3 d = vec3(x) + CONV - tx;
		vec3 w = exp(-d * d * (0.5 / (SOFT_X * SOFT_X)));
		sum += w * fetchLinear(vec2(tx, row));
		total += w;
	}
	return sum / total;
}

vec3 softKnee(vec3 x)
{
	vec3 over = max(x - KNEE, 0.0);
	return min(x, vec3(KNEE)) + (1.0 - KNEE) * (1.0 - exp(-over / (1.0 - KNEE)));
}

void main()
{
	float curvature = max(crtTuning.z, 0.0);
	vec2 uv = warp(texUVOut, WARP * curvature);
	vec2 pos = uv * origPixels;
	// Screen pixels per source line: the beam can't be thinner than one
	float linePx = targetPixels.y / origPixels.y;
	float minBeam = 0.5 / linePx;

	vec3 beams = vec3(0.0);
	vec3 own = vec3(0.0);
	float nearest = floor(pos.y) + 0.5;
	for(int j = -1; j <= 1; j++)
	{
		float row = nearest + float(j);
		vec3 lin = lineColor(row, pos.x);
		if(j == 0)
			own = lin;
		vec3 sigma = max(mix(vec3(BEAM_DARK), vec3(BEAM_BRIGHT), sqrt(lin)), vec3(minBeam));
		float dy = pos.y - row;
		beams += lin * exp(-dy * dy * 0.5 / (sigma * sigma)) * (INV_SQRT_2PI / sigma);
	}

	// The halo is light thrown around bright areas: take out what the pixel
	// itself puts in (the blur is of squared light, so compare like with
	// like), so a large bright area isn't washed out by its own glow while
	// the dark surroundings of bright text and borders light up.
	vec3 halo = TEXTURE(TEX, uv).rgb;
	vec3 glow = max(halo - own * own * HALO_SELF, 0.0);
	vec3 lines = max(mix(own, beams * GAIN, crtTuning.y), 0.0);
	vec3 col = lines + glow * (BLOOM * crtTuning.x);
	float luma = dot(col, vec3(0.2126, 0.7152, 0.0722));
	col = max(mix(vec3(luma), col, SATURATION), 0.0) * TINT;

	// Screen edge: rounded corners and a vignette, measured in screen pixels
	vec2 halfSize = targetPixels * 0.5;
	vec2 fromCentre = abs(uv - 0.5) * 2.0 * halfSize;
	float radius = CORNER * min(curvature, 2.0) * targetPixels.y;
	vec2 q = fromCentre - (halfSize - radius);
	float outside = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - radius;
	float edgeSoft = max(1.0, targetPixels.y * 0.004);
	float screen = clamp(0.5 - outside / edgeSoft, 0.0, 1.0);
	vec2 inside = clamp(uv, 0.0, 1.0);
	float vig = VIGNETTE > 0.0 ?
		pow(max(16.0 * inside.x * (1.0 - inside.x) * inside.y * (1.0 - inside.y), 0.0), VIGNETTE) : 1.0;
	col *= vig;
	// Light from the picture's edge reflected in the glass just past it
	float gap = max(outside, 0.0) / targetPixels.y;
	vec3 spill = TEXTURE(TEX, inside).rgb * (OUTER_GLOW * crtTuning.x) * exp(-gap * 60.0) * vig;
	col = mix(spill, col, screen);

	FRAGCOLOR = vec4(pow(softKnee(col), vec3(1.0 / 2.2)), 1.0);
}
)glsl" },
{ "crt-geom-f", R"glsl(// CRT-interlaced
//
// Copyright (C) 2010-2012 cgwg, Themaister and DOLLS
//
// This program is free software; you can redistribute it and/or modify it
// under the terms of the GNU General Public License as published by the Free
// Software Foundation; either version 2 of the License, or (at your option)
// any later version.
//
// (cgwg gave their consent to have the original version of this shader
// distributed under the GPL in this message:
//
//     http://board.byuu.org/viewtopic.php?p=26075#p26075
//
//     "Feel free to distribute my shaders under the GPL. After all, the
//     barrel distortion code was taken from the Curvature shader, which is
//     under the GPL."
// )
//
// Taken from libretro/common-shaders, crt/shaders/crt-geom.cg. The GLSL
// translation is the one bundled with DraStic; ported here to
// EmuFramework's shader format: u_texture_size.zw -> srcPixels,
// u_target_size -> targetPixels, u_texture/texture2D -> TEX/TEXTURE,
// gl_FragColor -> FRAGCOLOR, varying -> out/in.
//
// The interlace field is not taken from a timer as the original does: this
// engine already offsets odd fields by half a line when it draws the sprite,
// so picking a field here as well would shift twice.
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Parameters
#define CRTgamma 2.4 // "CRTGeom Target Gamma" 2.4 0.1 5.0 0.1
#define monitorgamma 2.2 // "CRTGeom Monitor Gamma" 2.2 0.1 5.0 0.1
#define d 1.5 // "CRTGeom Distance" 1.5 0.1 3.0 0.1
#ifndef CURVATURE
#define CURVATURE 0.0
#endif
#define R 2.0 // "CRTGeom Curvature Radius" 2.0 0.1 10.0 0.1
#define cornersize 0.03 // "CRTGeom Corner Size" 0.03 0.001 1.0 0.005
#define cornersmooth 1000.0 // "CRTGeom Corner Smoothness" 1000.0 80.0 2000.0 100.0
#define x_tilt 0.0 // "CRTGeom Horizontal Tilt" 0.0 -0.5 0.5 0.05
#define y_tilt 0.0 // "CRTGeom Vertical Tilt" 0.0 -0.5 0.5 0.05
#define overscan_x 100.0 // "CRTGeom Horiz. Overscan %" 100.0 -125.0 125.0 1.0
#define overscan_y 100.0 // "CRTGeom Vert. Overscan %" 100.0 -125.0 125.0 1.0
#define DOTMASK 0.3 // "CRTGeom Dot Mask Toggle" 0.3 0.0 0.3 0.3
#define SHARPER 1.0 // "CRTGeom Sharpness" 1.0 1.0 3.0 1.0
#define scanline_weight 0.3 // "CRTGeom Scanline Weight" 0.3 0.1 0.5 0.05

// Comment the next line to disable interpolation in linear gamma (and
// gain speed).
#define LINEAR_PROCESSING

// Enable 3x oversampling of the beam profile; improves moire effect caused by scanlines+curvature
#define OVERSAMPLE

// Use the older, purely gaussian beam profile; uncomment for speed
//#define USEGAUSSIAN

// Use interlacing detection; may interfere with other shaders if combined
#define INTERLACED

// Enable Dot-mask emulation:
// Output pixels are alternately tinted green and magenta.
//#define DOTMASK

// Macros.
#define FIX(c) max(abs(c), 1e-5);
#define PI 3.141592653589

// aspect ratio
const vec2 aspect = vec2(1.0, 0.75);

float intersect(vec2 xy, vec2 sinangle, vec2 cosangle) {
  float A = dot(xy,xy)+d*d;
  float B = 2.0*(R*(dot(xy,sinangle)-d*cosangle.x*cosangle.y)-d*d);
  float C = d*d + 2.0*R*d*cosangle.x*cosangle.y;
  return (-B-sqrt(B*B-4.0*A*C))/(2.0*A);
}

vec2 bkwtrans(vec2 xy, vec2 sinangle, vec2 cosangle) {
  float c = intersect(xy, sinangle, cosangle);
  vec2 point = vec2(c)*xy;
  point -= vec2(-R)*sinangle;
  point /= vec2(R);
  vec2 tang = sinangle/cosangle;
  vec2 poc = point/cosangle;
  float A = dot(tang,tang)+1.0;
  float B = -2.0*dot(poc,tang);
  float C = dot(poc,poc)-1.0;
  float a = (-B+sqrt(B*B-4.0*A*C))/(2.0*A);
  vec2 uv = (point-a*sinangle)/cosangle;
  float r = FIX(R*acos(a));
  return uv*r/sin(r/R);
}

vec2 fwtrans(vec2 uv, vec2 sinangle, vec2 cosangle) {
  float r = FIX(sqrt(dot(uv,uv)));
  uv *= sin(r/R)/r;
  float x = 1.0-cos(r/R);
  float D = d/R + x*cosangle.x*cosangle.y+dot(uv,sinangle);
  return d*(uv*cosangle-x*sinangle)/D;
}

vec3 maxscale(vec2 sinangle, vec2 cosangle) {
  vec2 c = bkwtrans(-R * sinangle / (1.0 + R/d*cosangle.x*cosangle.y), sinangle, cosangle);
  vec2 a = vec2(0.5,0.5)*aspect;
  vec2 lo = vec2(fwtrans(vec2(-a.x,c.y), sinangle, cosangle).x,
    fwtrans(vec2(c.x,-a.y), sinangle, cosangle).y)/aspect;
  vec2 hi = vec2(fwtrans(vec2(+a.x,c.y), sinangle, cosangle).x,
    fwtrans(vec2(c.x,+a.y), sinangle, cosangle).y)/aspect;
  return vec3((hi+lo)*aspect*0.5,max(hi.x-lo.x,hi.y-lo.y));
}

#ifdef LINEAR_PROCESSING
#define TEX2D(c) pow(TEXTURE(TEX, (c)), vec4(CRTgamma))
#else
#define TEX2D(c) TEXTURE(TEX, (c))
#endif

// Calculate the influence of a scanline on the current pixel.
//
// 'distance' is the distance in texture coordinates from the current
// pixel to the scanline in question.
// 'color' is the colour of the scanline at the horizontal location of
// the current pixel.
vec4 scanlineWeights(float distance, vec4 color) {
  // "wid" controls the width of the scanline beam, for each RGB
  // channel The "weights" lines basically specify the formula
  // that gives you the profile of the beam, i.e. the intensity as
  // a function of distance from the vertical center of the
  // scanline. In this case, it is gaussian if width=2, and
  // becomes nongaussian for larger widths. Ideally this should
  // be normalized so that the integral across the beam is
  // independent of its width. That is, for a narrower beam
  // "weights" should have a higher peak at the center of the
  // scanline than for a wider beam.
#ifdef USEGAUSSIAN
  vec4 wid = 0.3 + 0.1 * pow(color, vec4(3.0));
  vec4 weights = vec4(distance / wid);
  return 0.4 * exp(-weights * weights) / wid;
#else
  vec4 wid = 2.0 + 2.0 * pow(color, vec4(4.0));
  vec4 weights = vec4(distance / scanline_weight);
  return 1.4 * exp(-pow(weights * inversesqrt(0.5 * wid), wid)) / (0.6 + 0.2 * wid);
#endif
}
uniform vec2 srcPixels;
uniform vec2 targetPixels;

in vec2 vTexUV;

in vec2 one;
in float mod_factor;
in vec2 ilfac;
in vec3 stretch;
in vec2 sinangle;
in vec2 cosangle;
in vec2 TextureSize;

void main() {
  // Here's a helpful diagram to keep in mind while trying to
  // understand the code:
  //
  //  |      |      |      |      |
  // -------------------------------
  //  |      |      |      |      |
  //  |  01  |  11  |  21  |  31  | <-- current scanline
  //  |      | @    |      |      |
  // -------------------------------
  //  |      |      |      |      |
  //  |  02  |  12  |  22  |  32  | <-- next scanline
  //  |      |      |      |      |
  // -------------------------------
  //  |      |      |      |      |
  //
  // Each character-cell represents a pixel on the output
  // surface, "@" represents the current pixel (always somewhere
  // in the bottom half of the current scan-line, or the top-half
  // of the next scanline). The grid of lines represents the
  // edges of the texels of the underlying texture.

  // Texture coordinates of the texel containing the active pixel.
  vec2 xy = vec2(0.0);
  if (CURVATURE > 0.5) {
    vec2 cd = vTexUV;
    cd = (cd-vec2(0.5))*aspect*stretch.z+stretch.xy;
    xy = (bkwtrans(cd, sinangle, cosangle)/vec2(overscan_x / 100.0, overscan_y / 100.0)/aspect+vec2(0.5));
  }
  else {
    xy = vTexUV;
  }

  vec2 cd2 = xy;
  cd2 = (cd2 - vec2(0.5)) * vec2(overscan_x / 100.0, overscan_y / 100.0) + vec2(0.5);
  cd2 = min(cd2, vec2(1.0)-cd2) * aspect;
  vec2 cdist = vec2(cornersize);
  cd2 = (cdist - min(cd2,cdist));
  float dist = sqrt(dot(cd2,cd2));
  float cval = clamp((cdist.x-dist)*cornersmooth,0.0, 1.0);

  vec2 xy2 = ((xy*TextureSize/srcPixels-vec2(0.5))*vec2(1.0,1.0)+vec2(0.5))*srcPixels/TextureSize;
  // Of all the pixels that are mapped onto the texel we are
  // currently rendering, which pixel are we currently rendering?
  vec2 ilfloat = vec2(0.0,ilfac.y > 1.5 ? 0.0 : 0.0);

  vec2 ratio_scale = (xy * TextureSize - vec2(0.5) + ilfloat)/ilfac;

  #ifdef OVERSAMPLE
    float filterWidth = srcPixels.y / targetPixels.y;
  #endif
    vec2 uv_ratio = fract(ratio_scale);

  // Snap to the center of the underlying texel.

  xy = (floor(ratio_scale)*ilfac + vec2(0.5) - ilfloat) / TextureSize;

  // Calculate Lanczos scaling coefficients describing the effect
  // of various neighbour texels in a scanline on the current
  // pixel.
  vec4 coeffs = PI * vec4(1.0 + uv_ratio.x, uv_ratio.x, 1.0 - uv_ratio.x, 2.0 - uv_ratio.x);

  // Prevent division by zero.
  coeffs = FIX(coeffs);

  // Lanczos2 kernel.
  coeffs = 2.0 * sin(coeffs) * sin(coeffs / 2.0) / (coeffs * coeffs);

  // Normalize.
  coeffs /= dot(coeffs, vec4(1.0));
  
  // Calculate the effective colour of the current and next
  // scanlines at the horizontal location of the current pixel,
  // using the Lanczos coefficients above.
  vec4 col = clamp(mat4(
    TEX2D(xy + vec2(-one.x, 0.0)),
    TEX2D(xy),
    TEX2D(xy + vec2(one.x, 0.0)),
    TEX2D(xy + vec2(2.0 * one.x, 0.0)))*coeffs,
    0.0, 1.0);
  vec4 col2 = clamp(mat4(
    TEX2D(xy + vec2(-one.x, one.y)),
    TEX2D(xy + vec2(0.0, one.y)),
    TEX2D(xy + one),
    TEX2D(xy + vec2(2.0 * one.x, one.y)))*coeffs,
    0.0, 1.0);

  #ifndef LINEAR_PROCESSING
    col  = pow(col , vec4(CRTgamma));
    col2 = pow(col2, vec4(CRTgamma));
  #endif

  // Calculate the influence of the current and next scanlines on
  // the current pixel.
  vec4 weights  = scanlineWeights(uv_ratio.y, col);
  vec4 weights2 = scanlineWeights(1.0 - uv_ratio.y, col2);
  #ifdef OVERSAMPLE
    uv_ratio.y =uv_ratio.y+1.0/3.0*filterWidth;
    weights = (weights+scanlineWeights(uv_ratio.y, col))/3.0;
    weights2=(weights2+scanlineWeights(abs(1.0-uv_ratio.y), col2))/3.0;
    uv_ratio.y =uv_ratio.y-2.0/3.0*filterWidth;
    weights=weights+scanlineWeights(abs(uv_ratio.y), col)/3.0;
    weights2=weights2+scanlineWeights(abs(1.0-uv_ratio.y), col2)/3.0;
  #endif
  vec3 mul_res  = (col * weights + col2 * weights2).rgb;
  mul_res *= vec3(cval);

  // dot-mask emulation:
  // Output pixels are alternately tinted green and magenta.
  vec3 dotMaskWeights = mix(
    vec3(1.0, 1.0 - DOTMASK, 1.0),
    vec3(1.0 - DOTMASK, 1.0, 1.0 - DOTMASK),
    floor(mod(mod_factor, 2.0))
  ); 
  mul_res *= dotMaskWeights;

  // Convert the image gamma for display on our output device.
  mul_res = pow(mul_res, vec3(1.0 / monitorgamma));

  // Color the texel.
  FRAGCOLOR = vec4(mul_res, 1.0);
}
)glsl" },
{ "crt-geom-v", R"glsl(// CRT-interlaced
//
// Copyright (C) 2010-2012 cgwg, Themaister and DOLLS
//
// This program is free software; you can redistribute it and/or modify it
// under the terms of the GNU General Public License as published by the Free
// Software Foundation; either version 2 of the License, or (at your option)
// any later version.
//
// (cgwg gave their consent to have the original version of this shader
// distributed under the GPL in this message:
//
//     http://board.byuu.org/viewtopic.php?p=26075#p26075
//
//     "Feel free to distribute my shaders under the GPL. After all, the
//     barrel distortion code was taken from the Curvature shader, which is
//     under the GPL."
// )
//
// Taken from libretro/common-shaders, crt/shaders/crt-geom.cg. The GLSL
// translation is the one bundled with DraStic; ported here to
// EmuFramework's shader format: u_texture_size.zw -> srcPixels,
// u_target_size -> targetPixels, u_texture/texture2D -> TEX/TEXTURE,
// gl_FragColor -> FRAGCOLOR, varying -> out/in.
//
// The interlace field is not taken from a timer as the original does: this
// engine already offsets odd fields by half a line when it draws the sprite,
// so picking a field here as well would shift twice.

// Parameters
#define CRTgamma 2.4 // "CRTGeom Target Gamma" 2.4 0.1 5.0 0.1
#define monitorgamma 2.2 // "CRTGeom Monitor Gamma" 2.2 0.1 5.0 0.1
#define d 1.5 // "CRTGeom Distance" 1.5 0.1 3.0 0.1
#ifndef CURVATURE
#define CURVATURE 0.0
#endif
#define R 2.0 // "CRTGeom Curvature Radius" 2.0 0.1 10.0 0.1
#define cornersize 0.03 // "CRTGeom Corner Size" 0.03 0.001 1.0 0.005
#define cornersmooth 1000.0 // "CRTGeom Corner Smoothness" 1000.0 80.0 2000.0 100.0
#define x_tilt 0.0 // "CRTGeom Horizontal Tilt" 0.0 -0.5 0.5 0.05
#define y_tilt 0.0 // "CRTGeom Vertical Tilt" 0.0 -0.5 0.5 0.05
#define overscan_x 100.0 // "CRTGeom Horiz. Overscan %" 100.0 -125.0 125.0 1.0
#define overscan_y 100.0 // "CRTGeom Vert. Overscan %" 100.0 -125.0 125.0 1.0
#define DOTMASK 0.3 // "CRTGeom Dot Mask Toggle" 0.3 0.0 0.3 0.3
#define SHARPER 1.0 // "CRTGeom Sharpness" 1.0 1.0 3.0 1.0
#define scanline_weight 0.3 // "CRTGeom Scanline Weight" 0.3 0.1 0.5 0.05

// Comment the next line to disable interpolation in linear gamma (and
// gain speed).
#define LINEAR_PROCESSING

// Enable 3x oversampling of the beam profile; improves moire effect caused by scanlines+curvature
#define OVERSAMPLE

// Use the older, purely gaussian beam profile; uncomment for speed
//#define USEGAUSSIAN

// Use interlacing detection; may interfere with other shaders if combined
#define INTERLACED

// Enable Dot-mask emulation:
// Output pixels are alternately tinted green and magenta.
//#define DOTMASK

// Macros.
#define FIX(c) max(abs(c), 1e-5);
#define PI 3.141592653589

// aspect ratio
const vec2 aspect = vec2(1.0, 0.75);

float intersect(vec2 xy, vec2 sinangle, vec2 cosangle) {
  float A = dot(xy,xy)+d*d;
  float B = 2.0*(R*(dot(xy,sinangle)-d*cosangle.x*cosangle.y)-d*d);
  float C = d*d + 2.0*R*d*cosangle.x*cosangle.y;
  return (-B-sqrt(B*B-4.0*A*C))/(2.0*A);
}

vec2 bkwtrans(vec2 xy, vec2 sinangle, vec2 cosangle) {
  float c = intersect(xy, sinangle, cosangle);
  vec2 point = vec2(c)*xy;
  point -= vec2(-R)*sinangle;
  point /= vec2(R);
  vec2 tang = sinangle/cosangle;
  vec2 poc = point/cosangle;
  float A = dot(tang,tang)+1.0;
  float B = -2.0*dot(poc,tang);
  float C = dot(poc,poc)-1.0;
  float a = (-B+sqrt(B*B-4.0*A*C))/(2.0*A);
  vec2 uv = (point-a*sinangle)/cosangle;
  float r = FIX(R*acos(a));
  return uv*r/sin(r/R);
}

vec2 fwtrans(vec2 uv, vec2 sinangle, vec2 cosangle) {
  float r = FIX(sqrt(dot(uv,uv)));
  uv *= sin(r/R)/r;
  float x = 1.0-cos(r/R);
  float D = d/R + x*cosangle.x*cosangle.y+dot(uv,sinangle);
  return d*(uv*cosangle-x*sinangle)/D;
}

vec3 maxscale(vec2 sinangle, vec2 cosangle) {
  vec2 c = bkwtrans(-R * sinangle / (1.0 + R/d*cosangle.x*cosangle.y), sinangle, cosangle);
  vec2 a = vec2(0.5,0.5)*aspect;
  vec2 lo = vec2(fwtrans(vec2(-a.x,c.y), sinangle, cosangle).x,
    fwtrans(vec2(c.x,-a.y), sinangle, cosangle).y)/aspect;
  vec2 hi = vec2(fwtrans(vec2(+a.x,c.y), sinangle, cosangle).x,
    fwtrans(vec2(c.x,+a.y), sinangle, cosangle).y)/aspect;
  return vec3((hi+lo)*aspect*0.5,max(hi.x-lo.x,hi.y-lo.y));
}

in vec2 texUV;

uniform vec2 srcPixels;
uniform vec2 targetPixels;

out vec2 vTexUV;

out vec2 one;
out float mod_factor;
out vec2 ilfac;
out vec3 stretch;
out vec2 sinangle;
out vec2 cosangle;
out vec2 TextureSize;

void main() {
  gl_Position = POS;
  vTexUV = texUV;
  
  sinangle = sin(vec2(x_tilt, y_tilt));
  cosangle = cos(vec2(x_tilt, y_tilt));
  stretch = maxscale(sinangle, cosangle);
  TextureSize = vec2(SHARPER * srcPixels.x, srcPixels.y);

  #ifdef INTERLACED
    ilfac = vec2(1.0,clamp(floor(srcPixels.y/200.0),1.0,2.0));
  #else
    ilfac = vec2(1.0,clamp(floor(srcPixels.y/1000.0),1.0,2.0));
  #endif

  // The size of one texel, in texture-coordinates.
  one = ilfac / TextureSize;

  // Resulting X pixel-coordinate of the pixel we're drawing.
  mod_factor = vTexUV.x * targetPixels.x;
}
)glsl" },
{ "crt-glow-blur-f", R"glsl(/* CRT glow: one direction of a wide gaussian blur
 *
 * Written for EmuFramework. The first two passes of the "CRT TV (curved
 * glow)" effect: a horizontal and then a vertical gaussian over the source,
 * at the source's own resolution so the wide kernel stays cheap. The last
 * pass (crt-curved-f.txt) adds the result on top of the scanlines as the
 * halo a CRT's glass throws around bright text and borders.
 *
 * BLUR_HORIZONTAL reads the emulated frame and weights it towards the bright
 * parts (linear light squared), so the halo comes from highlights and the
 * blacks stay black; BLUR_VERTICAL reads the first pass and only blurs.
 * Both store linear light, which the next pass filters bilinearly.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

// sigma = 2.2 source pixels, 13 taps: exp(-x*x / (2 * 2.2 * 2.2))
const float W0 = 1.0;
const float W1 = 0.9020;
const float W2 = 0.6619;
const float W3 = 0.3956;
const float W4 = 0.1924;
const float W5 = 0.0762;
const float W6 = 0.0245;

vec3 tap(vec2 centre, float offset)
{
#ifdef BLUR_HORIZONTAL
	vec3 c = TEXTURE(TEX, (centre + vec2(offset, 0.0)) / srcPixels).rgb;
	vec3 lin = pow(c, vec3(2.2));
	return lin * lin;
#else
	return TEXTURE(TEX, (centre + vec2(0.0, offset)) / srcPixels).rgb;
#endif
}

void main()
{
	vec2 centre = floor(texUVOut * srcPixels) + 0.5;
	vec3 sum = W0 * tap(centre, 0.0)
		+ W1 * (tap(centre, -1.0) + tap(centre, 1.0))
		+ W2 * (tap(centre, -2.0) + tap(centre, 2.0))
		+ W3 * (tap(centre, -3.0) + tap(centre, 3.0))
		+ W4 * (tap(centre, -4.0) + tap(centre, 4.0))
		+ W5 * (tap(centre, -5.0) + tap(centre, 5.0))
		+ W6 * (tap(centre, -6.0) + tap(centre, 6.0));
	float total = W0 + 2.0 * (W1 + W2 + W3 + W4 + W5 + W6);
	FRAGCOLOR = vec4(sum / total, 1.0);
}
)glsl" },
{ "crt-hyllian-f", R"glsl(//    Hyllian's CRT Shader

//    Copyright (C) 2011-2024 Hyllian - sergiogdb@gmail.com

//    Permission is hereby granted, free of charge, to any person obtaining a copy
//    of this software and associated documentation files (the "Software"), to deal
//    in the Software without restriction, including without limitation the rights
//    to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
//    copies of the Software, and to permit persons to whom the Software is
//    furnished to do so, subject to the following conditions:

//    The above copyright notice and this permission notice shall be included in
//    all copies or substantial portions of the Software.

//    THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
//    IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
//    FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
//    AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
//    LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
//    OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
//    THE SOFTWARE.

//    Mask code (mask_weights) by hunterk, public domain.

// Taken from Dolphin's post-processing shaders (dolphinfx/crt/CRT-HYLLIAN.glsl).
// Ported to EmuFramework's shader format: options are fixed at their defaults
// as #defines, except SCANLINES_HIRES = 0 (the original defaults to 1, which
// interpolates vertically and gives no visible scanlines on low-res emulated
// games). GetInvNativePixelSize() -> srcPixels (the cutoff test compares
// srcPixels.y against SCANLINES_CUTOFF), GetWindowSize() -> targetPixels (mask
// coordinates are texUVOut * targetPixels). Runs at display resolution.
// The mat4x4/mat4x3 horizontal cubic filter is written out as four explicit
// weights (GLSL ES 1.00 has no non-square matrices). Only phosphor layout 1
// (magenta/green aperture) is kept; the other 15 layouts need array tables
// that GLSL ES 1.00 cannot express. Vertical scanlines (VSCANLINES) and
// the alternative beam profiles are dropped since they are off by default.

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;
uniform vec2 targetPixels;

#define SCANLINES_HIRES 0.0
#define HFILTER_PROFILE 1
#define COLOR_BOOST 1.40
#define SHARPNESS_HACK 1.0
#define MASK_INTENSITY 0.65
#define BEAM_MIN_WIDTH 0.86
#define BEAM_MAX_WIDTH 1.0
#define SCANLINES_STRENGTH 0.58
#define SCANLINES_CUTOFF 390.0
#define MONITOR_SUBPIXELS 0.0
#define CRT_ANTI_RINGING 1.0
#define CRT_InputGamma 2.4
#define CRT_OutputGamma 2.2

#define GAMMA_IN(color)     pow(color, vec3(CRT_InputGamma))
#define GAMMA_OUT(color)    pow(color, vec3(1.0 / CRT_OutputGamma))

#define scanlines_strength (4.0 * SCANLINES_STRENGTH)
#define beam_min_width     BEAM_MIN_WIDTH
#define beam_max_width     BEAM_MAX_WIDTH
#define color_boost        COLOR_BOOST

// Phosphor layout 1: classic aperture for RGB panels (aka aperture_1_2_bgr)
vec3 mask_weights(vec2 coord, float mask_intensity, float monitor_subpixels)
{
    float on = 1.;
    float off = 1. - mask_intensity;
    vec3 green   = vec3(off, on,  off);
    vec3 magenta = vec3(on,  off, on );
    return mix(magenta, green, floor(mod(coord.x, 2.0)));
}

// Horizontal cubic filter.
// Some known filters use these values:

//    B = 0.5, C = 0.0        =>  A sharp almost gaussian filter.
//    B = 0.0, C = 0.0        =>  Hermite cubic filter.
//    B = 1.0, C = 0.0        =>  Cubic B-Spline filter.
//    B = 0.0, C = 0.5        =>  Catmull-Rom Spline filter.
//    B = C = 1.0/3.0         =>  Mitchell-Netravali cubic filter.
//    B = 0.3782, C = 0.3109  =>  Robidoux filter.
//    B = 0.2620, C = 0.3690  =>  Robidoux Sharp filter.

// For more info, see: http://www.imagemagick.org/Usage/img_diagrams/cubic_survey.gif

#if HFILTER_PROFILE == 1
const float bf = 1.0 / 3.0;
const float cf = 1.0 / 3.0;
#else
const float bf = 1.0;
const float cf = 0.0;
#endif

// Weights of the 4 horizontal taps: vec4(x^3, x^2, x, 1) * invX, where the
// columns of the original mat4x4 invX are the vectors below.
vec4 hfilter_weights(float x)
{
    vec4 P = vec4(x * x * x, x * x, x, 1.0);
    return vec4(
        dot(P, vec4((-bf - 6.0*cf)/6.0, (3.0*bf + 12.0*cf)/6.0, (-3.0*bf - 6.0*cf)/6.0, bf/6.0)),
        dot(P, vec4((12.0 - 9.0*bf - 6.0*cf)/6.0, (-18.0 + 12.0*bf + 6.0*cf)/6.0, 0.0, (6.0 - 2.0*bf)/6.0)),
        dot(P, vec4(-(12.0 - 9.0*bf - 6.0*cf)/6.0, (18.0 - 15.0*bf - 12.0*cf)/6.0, (3.0*bf + 6.0*cf)/6.0, bf/6.0)),
        dot(P, vec4((bf + 6.0*cf)/6.0, -cf, 0.0, 0.0)));
}

void main()
{
    vec2 vTexCoord = texUVOut;
    vec2 SourceSize = srcPixels;

    vec2 TextureSize = vec2(SourceSize.x * SHARPNESS_HACK, SourceSize.y);

    vec2 dx = vec2(1.0/TextureSize.x, 0.0);
    vec2 dy = vec2(0.0, 1.0/TextureSize.y);

    vec2 pix_coord = vTexCoord.xy*TextureSize.xy - vec2(0.5, 0.5);

    vec2 tc = ( (SCANLINES_HIRES > 0.5) ? (vec2(floor(pix_coord.x), pix_coord.y) + vec2(0.5, 0.5)) : (floor(pix_coord) + vec2(0.5, 0.5)) )/TextureSize;

    vec2 fp = fract(pix_coord);

    vec3 c00 = GAMMA_IN(TEXTURE(TEX, tc     - dx     ).xyz);
    vec3 c01 = GAMMA_IN(TEXTURE(TEX, tc              ).xyz);
    vec3 c02 = GAMMA_IN(TEXTURE(TEX, tc     + dx     ).xyz);
    vec3 c03 = GAMMA_IN(TEXTURE(TEX, tc + 2.0*dx     ).xyz);

    vec3 c10 = (SCANLINES_HIRES > 0.5) ? c00 : GAMMA_IN(TEXTURE(TEX, tc     - dx +dy ).xyz);
    vec3 c11 = (SCANLINES_HIRES > 0.5) ? c01 : GAMMA_IN(TEXTURE(TEX, tc          +dy ).xyz);
    vec3 c12 = (SCANLINES_HIRES > 0.5) ? c02 : GAMMA_IN(TEXTURE(TEX, tc     + dx +dy ).xyz);
    vec3 c13 = (SCANLINES_HIRES > 0.5) ? c03 : GAMMA_IN(TEXTURE(TEX, tc + 2.0*dx +dy ).xyz);

    vec4 invX_Px    = hfilter_weights(fp.x);
    vec3 color0     = c00*invX_Px.x + c01*invX_Px.y + c02*invX_Px.z + c03*invX_Px.w;
    vec3 color1     = c10*invX_Px.x + c11*invX_Px.y + c12*invX_Px.z + c13*invX_Px.w;

    // Get min/max samples
    vec3 min_sample0 = min(c01,c02);
    vec3 max_sample0 = max(c01,c02);
    vec3 min_sample1 = min(c11,c12);
    vec3 max_sample1 = max(c11,c12);

    // Anti-ringing
    vec3 aux = color0;
    color0 = clamp(color0, min_sample0, max_sample0);
    color0 = mix(aux, color0, CRT_ANTI_RINGING * step(0.0, (c00-c01)*(c02-c03)));
    aux = color1;
    color1 = clamp(color1, min_sample1, max_sample1);
    color1 = mix(aux, color1, CRT_ANTI_RINGING * step(0.0, (c10-c11)*(c12-c13)));

    float pos0 = fp.y;
    float pos1 = 1.0 - fp.y;

    vec3 lum0 = mix(vec3(beam_min_width), vec3(beam_max_width), color0);
    vec3 lum1 = mix(vec3(beam_min_width), vec3(beam_max_width), color1);

    vec3 d0 = scanlines_strength*pos0/(lum0*lum0+0.0000001);
    vec3 d1 = scanlines_strength*pos1/(lum1*lum1+0.0000001);

    d0 = exp(-d0*d0);
    d1 = exp(-d1*d1);

    vec3 color = (TextureSize.y <= SCANLINES_CUTOFF) ? (color0*d0+color1*d1) : GAMMA_IN(TEXTURE(TEX, vTexCoord).xyz);

    color  = color_boost*GAMMA_OUT(color);

    vec2 mask_coords = vTexCoord.xy * targetPixels;

    color.rgb*=GAMMA_OUT(mask_weights(mask_coords, MASK_INTENSITY, MONITOR_SUBPIXELS));

    FRAGCOLOR = vec4(color, 1.0);
}
)glsl" },
{ "crt-lottes-2018-f", R"glsl(//
// PUBLIC DOMAIN CRT STYLED SCAN-LINE SHADER
//
//   by Timothy Lottes
//
// This is more along the style of a really good CGA arcade monitor.
// With RGB inputs instead of NTSC.
// The shadow mask example has the mask rotated 90 degrees for less chromatic aberration.
//
// Left it unoptimized to show the theory behind the algorithm.
//
// It is an example what I personally would want as a display option for pixel art games.
// Please take and use, change, or whatever.
//

// Ported to EmuFramework's shader format from the ReShade version
// (CRTLottes2.fx, "CRT Lottes 2.0" / CrtsFilter from 2018). The UI options are
// fixed at their defaults as #defines: warp on (64/48), tone mapping on,
// contrast and saturation off, mask type 2 (aperture grille lite), thin 0.70,
// blur -2.5, mask 0.5, 4-tap filter (CRTS_2_TAP 0). INPUT_X/INPUT_Y, the
// emulated resolution, is srcPixels; ReShade::ScreenSize is targetPixels and
// SV_Position is texUVOut * targetPixels. Runs at display resolution.
// The debug split view (CRTS_DEBUG) is dropped.

#ifndef CRTS_2_TAP
#define CRTS_2_TAP 0
#endif
#ifndef CRTS_WARP
#define CRTS_WARP 1
#endif
#ifndef CRTS_TONE
#define CRTS_TONE 1
#endif
#ifndef CRTS_CONTRAST
#define CRTS_CONTRAST 0
#endif
#ifndef CRTS_SATURATION
#define CRTS_SATURATION 0
#endif
// 0 none, 1 aperture grille, 2 aperture grille (lite), 3 shadow mask
#ifndef CRTS_MASK_TYPE
#define CRTS_MASK_TYPE 2
#endif
#define CRTS_WARP_X 64.0
#define CRTS_WARP_Y 48.0
// Scanline thinness: 0.50 fused, 0.70 recommended, 1.00 too thin
#define INPUT_THIN 0.70
// Horizontal scan blur: -3.0 pixely, -2.5 default, -2.0 smooth, -1.0 too blurry
#define INPUT_BLUR (-2.5)
// Shadow mask: 0.25 too dark, 0.50 recommended, 1.00 no mask
#define INPUT_MASK 0.5

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;
uniform vec2 targetPixels;

void ToLinear(inout vec3 color)
{
	vec3 c1 = color.rgb / 12.92;
	vec3 c2 = pow((color.rgb + 0.055) / 1.055, vec3(2.4));

	color.r = (color.r <= 0.04045) ? c1.r : c2.r;
	color.g = (color.g <= 0.04045) ? c1.g : c2.g;
	color.b = (color.b <= 0.04045) ? c1.b : c2.b;
}

void ToSRGB(inout vec3 color)
{
	vec3 c1 = color.rgb * 12.92;
	vec3 c2 = 1.055 * pow(color.rgb, vec3(0.4166)) - 0.055;

	color.r = (color.r < 0.0031308) ? c1.r : c2.r;
	color.g = (color.g < 0.0031308) ? c1.g : c2.g;
	color.b = (color.b < 0.0031308) ? c1.b : c2.b;
}

vec3 CrtsFetch(vec2 uv)
{
	vec3 color = TEXTURE(TEX, uv).rgb;
	ToLinear(color);
	return color;
}

vec4 CrtsTone(float contrast, float saturation, float thin, float mask)
{
#if CRTS_MASK_TYPE <= 0
	mask = 1.0;
#elif CRTS_MASK_TYPE == 2
	mask = 0.5 + INPUT_MASK * 0.5;
#else
	mask = INPUT_MASK;
#endif
	vec4 ret;
	float midOut = 0.18 / ((1.5 - thin) * (0.5 * mask + 0.5));
	float pMidIn = pow(0.18, contrast);
	ret.x = contrast;
	ret.y = ((-pMidIn) + midOut) / ((1.0 - pMidIn) * midOut);
	ret.z = ((-pMidIn) * midOut + pMidIn) / (midOut * (-pMidIn) + midOut);
	ret.w = contrast + saturation;
	return ret;
}

vec3 CrtsMask(vec2 pos, float dark)
{
#if CRTS_MASK_TYPE <= 0
	return vec3(1.0);
#elif CRTS_MASK_TYPE == 1
	vec3 m = vec3(dark);
	float x = fract(pos.x * (1.0 / 3.0));
	if (x < (1.0 / 3.0)) m.r = 1.0;
	else if (x < (2.0 / 3.0)) m.g = 1.0;
	else m.b = 1.0;
	return m;
#elif CRTS_MASK_TYPE == 2
	vec3 m = vec3(1.0);
	float x = fract(pos.x * (1.0 / 3.0));
	if (x < (1.0 / 3.0)) m.r = dark;
	else if (x < (2.0 / 3.0)) m.g = dark;
	else m.b = dark;
	return m;
#else
	pos.x += pos.y * 3.0;
	vec3 m = vec3(dark);
	float x = fract(pos.x * (1.0 / 6.0));
	if (x < (1.0 / 3.0)) m.r = 1.0;
	else if (x < (2.0 / 3.0)) m.g = 1.0;
	else m.b = 1.0;
	return m;
#endif
}

vec3 CrtsFilter(
	vec2 ipos,                   // SV_POSITION, fragCoord.xy
	vec2 inputSizeDivOutputSize, // inputSize / outputSize (in pixels)
	vec2 halfInputSize,          // 0.5 * inputSize (in pixels)
	vec2 rcpInputSize,           // 1.0 / inputSize (in pixels)
	vec2 rcpOutputSize,          // 1.0 / outputSize (in pixels)
	vec2 twoDivOutputSize,       // 2.0 / outputSize (in pixels)
	float inputHeight,           // inputSize.y
	vec2 warp,                   // warp scanlines but not phosphor mask
	float thin,
	float blur,
	float mask,
	vec4 tone)                   // tonal curve parameters generated by CrtsTone()
{
	vec2 pos;
#if CRTS_WARP
	// Convert to {-1 to 1} range
	pos = ipos * twoDivOutputSize - vec2(1.0, 1.0);
	// Distort pushes image outside {-1 to 1} range
	pos *= vec2(1.0 + (pos.y * pos.y) * warp.x, 1.0 + (pos.x * pos.x) * warp.y);
	// TODO: Vignette needs optimization
	float vin = 1.0 - ((1.0 - clamp(pos.x * pos.x, 0.0, 1.0)) * (1.0 - clamp(pos.y * pos.y, 0.0, 1.0)));
	vin = clamp((-vin) * inputHeight + inputHeight, 0.0, 1.0);
	// Leave in {0 to inputSize}
	pos = pos * halfInputSize + halfInputSize;
#else
	pos = ipos * inputSizeDivOutputSize;
#endif

	// Snap to center of first scanline
	float y0 = floor(pos.y - 0.5) + 0.5;

#if CRTS_2_TAP == 1
	// Using Inigo's "Improved Texture Interpolation"
	// http://iquilezles.org/www/articles/texture/texture.htm
	pos.x += 0.5;
	float xi = floor(pos.x);
	float xf = pos.x - xi;
	xf = xf * xf * xf * (xf * (xf * 6.0 - 15.0) + 10.0);
	float x0 = xi + xf - 0.5;
	vec2 p = vec2(x0 * rcpInputSize.x, y0 * rcpInputSize.y);
	// Coordinate adjusted bilinear fetch from 2 nearest scanlines
	// (TEX is nearest-sampled here, so this snaps to the nearest texel)
	vec3 colA = CrtsFetch(p);
	p.y += rcpInputSize.y;
	vec3 colB = CrtsFetch(p);
#else
	// Snap to center of one of four pixels
	float x0 = floor(pos.x - 1.5) + 0.5;
	// Inital UV position
	vec2 p = vec2(x0 * rcpInputSize.x, y0 * rcpInputSize.y);
	// Fetch 4 nearest texels from 2 nearest scanlines
	vec3 colA0 = CrtsFetch(p);
	p.x += rcpInputSize.x;
	vec3 colA1 = CrtsFetch(p);
	p.x += rcpInputSize.x;
	vec3 colA2 = CrtsFetch(p);
	p.x += rcpInputSize.x;
	vec3 colA3 = CrtsFetch(p);
	p.y += rcpInputSize.y;
	vec3 colB3 = CrtsFetch(p);
	p.x -= rcpInputSize.x;
	vec3 colB2 = CrtsFetch(p);
	p.x -= rcpInputSize.x;
	vec3 colB1 = CrtsFetch(p);
	p.x -= rcpInputSize.x;
	vec3 colB0 = CrtsFetch(p);
#endif

	// Vertical filter
	// Scanline intensity is using sine wave
	// Easy filter window and integral used later in exposure
	float off = pos.y - y0;
	float pi2 = 6.28318530717958;
	float hlf = 0.5;
	float scanA = cos(min(0.5, off * thin) * pi2) * hlf + hlf;
	float scanB = cos(min(0.5, (-off) * thin + thin) * pi2) * hlf + hlf;

#if CRTS_2_TAP == 1
#if CRTS_WARP
	// Get rid of wrong pixels on edge
	scanA *= vin;
	scanB *= vin;
#endif
	// Apply vertical filter
	vec3 color = (colA * scanA) + (colB * scanB);
#else
	// Horizontal kernel is simple gaussian filter
	float off0 = pos.x - x0;
	float off1 = off0 - 1.0;
	float off2 = off0 - 2.0;
	float off3 = off0 - 3.0;
	float pix0 = exp2(blur * off0 * off0);
	float pix1 = exp2(blur * off1 * off1);
	float pix2 = exp2(blur * off2 * off2);
	float pix3 = exp2(blur * off3 * off3);
	float pixT = 1.0 / (pix0 + pix1 + pix2 + pix3);
#if CRTS_WARP
	// Get rid of wrong pixels on edge
	pixT *= vin;
#endif
	scanA *= pixT;
	scanB *= pixT;
	// Apply horizontal and vertical filters
	vec3 color =
		(colA0 * pix0 + colA1 * pix1 + colA2 * pix2 + colA3 * pix3) * scanA +
		(colB0 * pix0 + colB1 * pix1 + colB2 * pix2 + colB3 * pix3) * scanB;
#endif

	// Apply phosphor mask
	color *= CrtsMask(ipos, mask);
	// Optional color processing
#if CRTS_TONE
	// Tonal control, start by protecting from /0
	float peak = max(1.0 / (256.0 * 65536.0), max(color.r, max(color.g, color.b)));
	// Compute the ratios of {R,G,B}
	vec3 ratio = color * (1.0 / peak);
	// Apply tonal curve to peak value
#if CRTS_CONTRAST
	peak = pow(peak, tone.x);
#endif
	peak = peak * (1.0 / (peak * tone.y + tone.z));
	// Apply saturation
#if CRTS_SATURATION
	ratio = pow(ratio, vec3(tone.w));
#endif
	// Reconstruct color
	return ratio * peak;
#else
	return color;
#endif
}

void main()
{
	vec3 color = CrtsFilter(
		texUVOut * targetPixels,
		srcPixels / targetPixels,
		srcPixels * 0.5,
		1.0 / srcPixels,
		1.0 / targetPixels,
		2.0 / targetPixels,
		srcPixels.y,
		vec2(1.0 / CRTS_WARP_X, 1.0 / CRTS_WARP_Y),
		INPUT_THIN,
		INPUT_BLUR,
		INPUT_MASK,
		CrtsTone(1.0, 0.0, INPUT_THIN, INPUT_MASK));

	ToSRGB(color);
	FRAGCOLOR = vec4(color, 1.0);
}
)glsl" },
{ "crt-lottes-f", R"glsl(// PUBLIC DOMAIN CRT STYLED SCAN-LINE SHADER
//
//   by Timothy Lottes
//
// This is more along the style of a really good CGA arcade monitor.
// With RGB inputs instead of NTSC.
// The shadow mask example has the mask rotated 90 degrees for less chromatic aberration.
//
// Left it unoptimized to show the theory behind the algorithm.
//
// It is an example what I personally would want as a display option for pixel art games.
// Please take and use, change, or whatever.

// Adapted from libretro/glsl-shaders/crt/shaders/crt-lottes.glsl.
// Original algorithm: Timothy Lottes (public domain).
// EmuFramework presets use a 3x offscreen target, then the normal display scaler.

#define hardScan -8.0
#define hardPix -3.0
#define maskDark 0.5
#define maskLight 1.5
#define scaleInLinearGamma 1.0
#define shadowMask 3.0
#define brightBoost 1.0
#define hardBloomPix -1.5
#define hardBloomScan -2.0
#define bloomAmount 0.15
#define shape 2.0
#if defined(CRT_LOTTES_FAST)
#define warpX 0.0
#define warpY 0.0
#elif defined(CRT_LOTTES_FLAT_BLOOM)
// Flat screen, but keep the bloom the fast variant drops
#define warpX 0.0
#define warpY 0.0
#define DO_BLOOM
#else
#define warpX 0.031
#define warpY 0.041
#define DO_BLOOM
#endif

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

// sRGB to Linear.
// Assuming using sRGB typed textures this should not be needed.
#ifdef SIMPLE_LINEAR_GAMMA
float ToLinear1(float c)
{
    return c;
}
vec3 ToLinear(vec3 c)
{
    return c;
}
vec3 ToSrgb(vec3 c)
{
    return pow(c, vec3(1.0 / 2.2));
}
#else
float ToLinear1(float c)
{
    if (scaleInLinearGamma == 0.)
        return c;

    return(c<=0.04045) ? c/12.92 : pow((c + 0.055)/1.055, 2.4);
}

vec3 ToLinear(vec3 c)
{
    if (scaleInLinearGamma==0.)
        return c;

    return vec3(ToLinear1(c.r), ToLinear1(c.g), ToLinear1(c.b));
}

// Linear to sRGB.
// Assuming using sRGB typed textures this should not be needed.
float ToSrgb1(float c)
{
    if (scaleInLinearGamma == 0.)
        return c;

    return(c<0.0031308 ? c*12.92 : 1.055*pow(c, 0.41666) - 0.055);
}

vec3 ToSrgb(vec3 c)
{
    if (scaleInLinearGamma == 0.)
        return c;

    return vec3(ToSrgb1(c.r), ToSrgb1(c.g), ToSrgb1(c.b));
}
#endif

// Nearest emulated sample given floating point position and texel offset.
// Also zero's off screen.
vec3 Fetch(vec2 pos,vec2 off){
  pos=(floor(pos*srcPixels+off)+vec2(0.5,0.5))/srcPixels;
  if (min(pos.x, pos.y) < 0.0 || max(pos.x, pos.y) > 1.0)
      return vec3(0.0);
#ifdef SIMPLE_LINEAR_GAMMA
  return ToLinear(brightBoost * pow(TEXTURE(TEX,pos.xy).rgb, vec3(2.2)));
#else
  return ToLinear(brightBoost * TEXTURE(TEX,pos.xy).rgb);
#endif
}

// Distance in emulated pixels to nearest texel.
vec2 Dist(vec2 pos)
{
    pos = pos*srcPixels;

    return -((pos - floor(pos)) - vec2(0.5));
}

// 1D Gaussian.
float Gaus(float pos, float scale)
{
    return exp2(scale*pow(abs(pos), shape));
}

// 3-tap Gaussian filter along horz line.
vec3 Horz3(vec2 pos, float off)
{
    vec3 b    = Fetch(pos, vec2(-1.0, off));
    vec3 c    = Fetch(pos, vec2( 0.0, off));
    vec3 d    = Fetch(pos, vec2( 1.0, off));
    float dst = Dist(pos).x;

    // Convert distance to weight.
    float scale = hardPix;
    float wb = Gaus(dst-1.0,scale);
    float wc = Gaus(dst+0.0,scale);
    float wd = Gaus(dst+1.0,scale);

    // Return filtered sample.
    return (b*wb+c*wc+d*wd)/(wb+wc+wd);
}

// 5-tap Gaussian filter along horz line.
vec3 Horz5(vec2 pos,float off){
    vec3 a = Fetch(pos,vec2(-2.0, off));
    vec3 b = Fetch(pos,vec2(-1.0, off));
    vec3 c = Fetch(pos,vec2( 0.0, off));
    vec3 d = Fetch(pos,vec2( 1.0, off));
    vec3 e = Fetch(pos,vec2( 2.0, off));

    float dst = Dist(pos).x;
    // Convert distance to weight.
    float scale = hardPix;
    float wa = Gaus(dst - 2.0, scale);
    float wb = Gaus(dst - 1.0, scale);
    float wc = Gaus(dst + 0.0, scale);
    float wd = Gaus(dst + 1.0, scale);
    float we = Gaus(dst + 2.0, scale);

    // Return filtered sample.
    return (a*wa+b*wb+c*wc+d*wd+e*we)/(wa+wb+wc+wd+we);
}

// 7-tap Gaussian filter along horz line.
vec3 Horz7(vec2 pos,float off)
{
    vec3 a = Fetch(pos, vec2(-3.0, off));
    vec3 b = Fetch(pos, vec2(-2.0, off));
    vec3 c = Fetch(pos, vec2(-1.0, off));
    vec3 d = Fetch(pos, vec2( 0.0, off));
    vec3 e = Fetch(pos, vec2( 1.0, off));
    vec3 f = Fetch(pos, vec2( 2.0, off));
    vec3 g = Fetch(pos, vec2( 3.0, off));

    float dst = Dist(pos).x;
    // Convert distance to weight.
    float scale = hardBloomPix;
    float wa = Gaus(dst - 3.0, scale);
    float wb = Gaus(dst - 2.0, scale);
    float wc = Gaus(dst - 1.0, scale);
    float wd = Gaus(dst + 0.0, scale);
    float we = Gaus(dst + 1.0, scale);
    float wf = Gaus(dst + 2.0, scale);
    float wg = Gaus(dst + 3.0, scale);

    // Return filtered sample.
    return (a*wa+b*wb+c*wc+d*wd+e*we+f*wf+g*wg)/(wa+wb+wc+wd+we+wf+wg);
}

// Return scanline weight.
float Scan(vec2 pos, float off)
{
    float dst = Dist(pos).y;

    return Gaus(dst + off, hardScan);
}

// Return scanline weight for bloom.
float BloomScan(vec2 pos, float off)
{
    float dst = Dist(pos).y;

    return Gaus(dst + off, hardBloomScan);
}

// Allow nearest three lines to effect pixel.
vec3 Tri(vec2 pos)
{
    vec3 a = Horz3(pos,-1.0);
    vec3 b = Horz5(pos, 0.0);
    vec3 c = Horz3(pos, 1.0);

    float wa = Scan(pos,-1.0);
    float wb = Scan(pos, 0.0);
    float wc = Scan(pos, 1.0);

    return a*wa + b*wb + c*wc;
}

// Small bloom.
vec3 Bloom(vec2 pos)
{
    vec3 a = Horz5(pos,-2.0);
    vec3 b = Horz7(pos,-1.0);
    vec3 c = Horz7(pos, 0.0);
    vec3 d = Horz7(pos, 1.0);
    vec3 e = Horz5(pos, 2.0);

    float wa = BloomScan(pos,-2.0);
    float wb = BloomScan(pos,-1.0);
    float wc = BloomScan(pos, 0.0);
    float wd = BloomScan(pos, 1.0);
    float we = BloomScan(pos, 2.0);

    return a*wa+b*wb+c*wc+d*wd+e*we;
}

// Distortion of scanlines, and end of screen alpha.
vec2 Warp(vec2 pos)
{
    pos  = pos*2.0-1.0;
    pos *= vec2(1.0 + (pos.y*pos.y)*warpX, 1.0 + (pos.x*pos.x)*warpY);

    return pos*0.5 + 0.5;
}

// Shadow mask.
vec3 Mask(vec2 pos)
{
    vec3 mask = vec3(maskDark, maskDark, maskDark);

    // Very compressed TV style shadow mask.
    if (shadowMask == 1.0)
    {
        float line = maskLight;
        float odd = 0.0;

        if (fract(pos.x*0.166666666) < 0.5) odd = 1.0;
        if (fract((pos.y + odd) * 0.5) < 0.5) line = maskDark;

        pos.x = fract(pos.x*0.333333333);

        if      (pos.x < 0.333) mask.r = maskLight;
        else if (pos.x < 0.666) mask.g = maskLight;
        else                    mask.b = maskLight;
        mask*=line;
    }

    // Aperture-grille.
    else if (shadowMask == 2.0)
    {
        pos.x = fract(pos.x*0.333333333);

        if      (pos.x < 0.333) mask.r = maskLight;
        else if (pos.x < 0.666) mask.g = maskLight;
        else                    mask.b = maskLight;
    }

    // Stretched VGA style shadow mask (same as prior shaders).
    else if (shadowMask == 3.0)
    {
        pos.x += pos.y*3.0;
        pos.x  = fract(pos.x*0.166666666);

        if      (pos.x < 0.333) mask.r = maskLight;
        else if (pos.x < 0.666) mask.g = maskLight;
        else                    mask.b = maskLight;
    }

    // VGA style shadow mask.
    else if (shadowMask == 4.0)
    {
        pos.xy  = floor(pos.xy*vec2(1.0, 0.5));
        pos.x  += pos.y*3.0;
        pos.x   = fract(pos.x*0.166666666);

        if      (pos.x < 0.333) mask.r = maskLight;
        else if (pos.x < 0.666) mask.g = maskLight;
        else                    mask.b = maskLight;
    }

    return mask;
}

void main()
{
    vec2 pos = Warp(texUVOut);
    if (min(pos.x, pos.y) < 0.0 || max(pos.x, pos.y) > 1.0)
    {
        FRAGCOLOR = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }
    vec3 color = Tri(pos);
#ifdef DO_BLOOM
    color += Bloom(pos) * bloomAmount;
#endif
    color *= Mask(gl_FragCoord.xy * 1.000001);
    FRAGCOLOR = vec4(ToSrgb(max(color, vec3(0.0))), 1.0);
}
)glsl" },
{ "crt-scanlines-f", R"glsl(// SPDX-License-Identifier: GPL-3.0-or-later
// Static scanlines in source-pixel space; no frame-dependent flicker.
//
// The beam is a gaussian across each source line, evaluated in linear light so
// darkening does not crush midtones the way a plain sRGB multiply does, and
// normalised by the beam's own area so average brightness survives.  A bright
// line gets a wider beam, which is what makes real scanlines fade out in
// highlights instead of striping them uniformly.
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

// half-width of the beam, in source lines, at black and at white
const float NARROW = 0.30;
const float WIDE = 0.52;
const float SQRT_TWO_PI = 2.5066283;

void main()
{
    vec3 color = TEXTURE(TEX, texUVOut).rgb;
    vec3 linear = pow(color, vec3(2.2));
    float lum = dot(linear, vec3(0.2126, 0.7152, 0.0722));

    float offset = fract(texUVOut.y * srcPixels.y) - 0.5;
    float width = mix(NARROW, WIDE, lum);
    float beam = exp(-(offset * offset) / (2.0 * width * width));
    // Area of the beam over one line, capped so a wide beam cannot dim the
    // picture below unity.
    float area = min(width * SQRT_TWO_PI, 1.0);

    linear *= beam / area;
    FRAGCOLOR = vec4(pow(clamp(linear, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
}
)glsl" },
{ "crt-tv-f", R"glsl(/* CRT TV (phosphor dots)
 *
 * Written for EmuFramework. Modelled on close-up photos of a consumer CRT
 * showing 8-bit console output: every source pixel lights up as its own
 * round phosphor dot with dark gaps around it in both directions, a bright
 * dot swells until it nearly touches its neighbours while a dark one shrinks,
 * the three colour guns are a little out of convergence so white dots get
 * coloured rims, and a faint halo softens the gaps next to bright areas.
 *
 * Each dot is a disc with a soft rim. Its radius follows the pixel's
 * brightness per colour channel, so a saturated colour gets a fat bright core
 * inside a thinner rim of the weaker channels, the way the photos show it.
 * Discs from the 3x3 neighbourhood are summed, so a dot that grows past its
 * cell bleeds into the next instead of being cut off.
 *
 * Gaps take light away, so the picture is lifted before it is drawn (GAIN,
 * in linear light) and what goes over the top is folded back by a soft knee
 * rather than clipped; the halo also fills the gaps a little. A white area
 * keeps clear dots and still averages close to the brightness it had
 * without the effect.
 *
 * Runs at display resolution. The rim is never narrower than one screen
 * pixel, so the dots stay round and evenly weighted at the non-integer 3-5x a
 * phone screen gives without the cost of supersampling. Dots are kept round
 * on screen when the picture is stretched: a wide cell gets a dot that is
 * only partly widened, as a CRT's round beam spot would draw it.
 *
 * Variants (fragmentDefines):
 *   default         round dots with clear gaps, as in the photos
 *   CRT_TV_SOFT     bigger dots, narrower gaps, more glow, brighter
 *   CRT_TV_SHARP    smaller, crisper dots, wider gaps, no misconvergence
 *
 * crtTuning (user settings, 1 = as designed): x scales the glow, y blends
 * from the plain picture (0) to the full dot pattern (1); z is unused here.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;
uniform vec2 targetPixels;
uniform vec3 crtTuning;

#if defined(CRT_TV_SOFT)
const float DOT_DARK = 0.30;   // dot radius of a near-black pixel, in cells
const float DOT_BRIGHT = 0.50; // dot radius of a full-intensity pixel
const float RIM = 0.20;        // width of the soft rim, in cells
const float GAIN = 1.45;       // linear-light lift to make up for the gaps
const float GLOW = 0.16;       // share of the halo in the result
const float CONVERGENCE = 0.08;
#elif defined(CRT_TV_SHARP)
const float DOT_DARK = 0.24;
const float DOT_BRIGHT = 0.42;
const float RIM = 0.10;
const float GAIN = 1.35;
const float GLOW = 0.06;
const float CONVERGENCE = 0.0;
#else
const float DOT_DARK = 0.26;
const float DOT_BRIGHT = 0.48;
const float RIM = 0.17;
const float GAIN = 1.4;
const float GLOW = 0.12;
const float CONVERGENCE = 0.07;
#endif
// Red gun lands a little right and up, blue a little left and down.
const vec3 CONV_X = vec3(-CONVERGENCE, 0.0, CONVERGENCE);
const vec3 CONV_Y = vec3(CONVERGENCE * 0.5, 0.0, -CONVERGENCE * 0.5);
// Halo: a wide gaussian (sigma ~0.9 cells) over the same neighbours.
const float GLOW_FALLOFF = 0.62;
// Linear brightness where the phosphor starts to saturate.
const float KNEE = 0.75;
const float GAMMA_IN = 2.2;
const float GAMMA_OUT = 1.0 / 2.2;

vec3 fetchLinear(vec2 pixelCentre)
{
	vec3 c = TEXTURE(TEX, pixelCentre / srcPixels).rgb;
	return pow(c, vec3(GAMMA_IN));
}

vec3 softKnee(vec3 x)
{
	vec3 over = max(x - KNEE, 0.0);
	return min(x, vec3(KNEE)) + (1.0 - KNEE) * (1.0 - exp(-over / (1.0 - KNEE)));
}

void main()
{
	vec2 pos = texUVOut * srcPixels;
	vec2 base = floor(pos) + 0.5;
	// Screen pixels per cell, and how wide a cell is against its height
	vec2 cellPx = targetPixels / srcPixels;
	float aspect = cellPx.x / cellPx.y;
	// Distances are measured in cell heights, with a wide cell's dot widened
	// only by the square root of its aspect so it stays roughly round.
	float xScale = sqrt(max(aspect, 0.25));
	// Rim: never sharper than a screen pixel
	float rim = max(RIM, 1.0 / cellPx.y);

	vec3 dots = vec3(0.0);
	vec3 own = vec3(0.0);
	vec3 glow = vec3(0.0);
	float glowTotal = 0.0;
	for(int j = -1; j <= 1; j++)
	{
		for(int i = -1; i <= 1; i++)
		{
			vec2 n = base + vec2(float(i), float(j));
			vec3 lin = fetchLinear(n);
			if(i == 0 && j == 0)
				own = lin;
			vec2 d = pos - n;
			vec3 dx = (d.x + CONV_X) * xScale;
			vec3 dy = d.y + CONV_Y;
			vec3 dist = sqrt(dx * dx + dy * dy);
			// brighter channel = bigger dot
			vec3 radius = mix(vec3(DOT_DARK), vec3(DOT_BRIGHT), sqrt(lin));
			vec3 cover = smoothstep(radius + rim * 0.5, radius - rim * 0.5, dist);
			dots += lin * cover;
			float g = exp(-dot(d, d) * GLOW_FALLOFF);
			glow += lin * g;
			glowTotal += g;
		}
	}
	glow /= glowTotal;
	float glowShare = clamp(GLOW * crtTuning.x, 0.0, 0.6);
	vec3 dotted = mix(dots, glow, glowShare) * GAIN;
	vec3 plain = mix(own, glow, glowShare);
	vec3 col = softKnee(mix(plain, dotted, crtTuning.y));
	FRAGCOLOR = vec4(pow(col, vec3(GAMMA_OUT)), 1.0);
}
)glsl" },
{ "daltonize-f", R"glsl(/**
 * Daltonization algorithm by daltonize.org
 * http://www.daltonize.org/2010/05/lms-daltonization-algorithm.html
 * Originally ported to ReShade by IDDQD, modified for ReShade 3.0 by crosire
 */

/* Ported to EmuFramework's shader format from ReShade's Daltonize.fx. The
 * Type combo is the DALTONIZE_TYPE define the engine passes: 0 protanopia,
 * 1 deuteranopia, 2 tritanopia. `input` is a reserved word in GLSL, so the
 * input colour is called inColor. Runs at the source's resolution.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif

#ifndef DALTONIZE_TYPE
#define DALTONIZE_TYPE 0
#endif

void main()
{
	vec3 inColor = TEXTURE(TEX, texUVOut).rgb;

	// RGB to LMS matrix conversion
	float OnizeL = (17.8824 * inColor.r) + (43.5161 * inColor.g) + (4.11935 * inColor.b);
	float OnizeM = (3.45565 * inColor.r) + (27.1554 * inColor.g) + (3.86714 * inColor.b);
	float OnizeS = (0.0299566 * inColor.r) + (0.184309 * inColor.g) + (1.46709 * inColor.b);

	// Simulate color blindness
	float Daltl, Daltm, Dalts;

#if DALTONIZE_TYPE == 0 // Protanopia - reds are greatly reduced (1% men)
	Daltl = 0.0 * OnizeL + 2.02344 * OnizeM + -2.52581 * OnizeS;
	Daltm = 0.0 * OnizeL + 1.0 * OnizeM + 0.0 * OnizeS;
	Dalts = 0.0 * OnizeL + 0.0 * OnizeM + 1.0 * OnizeS;
#elif DALTONIZE_TYPE == 1 // Deuteranopia - greens are greatly reduced (1% men)
	Daltl = 1.0 * OnizeL + 0.0 * OnizeM + 0.0 * OnizeS;
	Daltm = 0.494207 * OnizeL + 0.0 * OnizeM + 1.24827 * OnizeS;
	Dalts = 0.0 * OnizeL + 0.0 * OnizeM + 1.0 * OnizeS;
#else // Tritanopia - blues are greatly reduced (0.003% population)
	Daltl = 1.0 * OnizeL + 0.0 * OnizeM + 0.0 * OnizeS;
	Daltm = 0.0 * OnizeL + 1.0 * OnizeM + 0.0 * OnizeS;
	Dalts = -0.395913 * OnizeL + 0.801109 * OnizeM + 0.0 * OnizeS;
#endif

	// LMS to RGB matrix conversion
	vec3 error;
	error.r = (0.0809444479 * Daltl) + (-0.130504409 * Daltm) + (0.116721066 * Dalts);
	error.g = (-0.0102485335 * Daltl) + (0.0540193266 * Daltm) + (-0.113614708 * Dalts);
	error.b = (-0.000365296938 * Daltl) + (-0.00412161469 * Daltm) + (0.693511405 * Dalts);

	// Isolate invisible colors to color vision deficiency (calculate error matrix)
	error = (inColor - error);

	// Shift colors towards visible spectrum (apply error modifications)
	vec3 correction;
	correction.r = 0.0; // (error.r * 0.0) + (error.g * 0.0) + (error.b * 0.0);
	correction.g = (error.r * 0.7) + (error.g * 1.0); // + (error.b * 0.0);
	correction.b = (error.r * 0.7) + (error.b * 1.0); // + (error.g * 0.0);

	// Add compensation to original values
	correction = inColor + correction;

	FRAGCOLOR = vec4(correction, 1.0);
}
)glsl" },
{ "ddt-f", R"glsl(//    Hyllian's DDT Shader

//    Copyright (C) 2011-2024 Hyllian - sergiogdb@gmail.com

//    Permission is hereby granted, free of charge, to any person obtaining a copy
//    of this software and associated documentation files (the "Software"), to deal
//    in the Software without restriction, including without limitation the rights
//    to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
//    copies of the Software, and to permit persons to whom the Software is
//    furnished to do so, subject to the following conditions:

//    The above copyright notice and this permission notice shall be included in
//    all copies or substantial portions of the Software.

//    THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
//    IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
//    FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
//    AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
//    LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
//    OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
//    THE SOFTWARE.

// Taken from Dolphin's post-processing shaders (dolphinfx/edge-smoothing/DDT.glsl).
// Ported to EmuFramework's shader format: BIL_FALLBACK fixed at its default
// (0.6), GetInvNativePixelSize() -> 1.0/srcPixels, SampleLocation() ->
// TEXTURE(TEX, ...). Runs at display resolution.

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

#define BIL_FALLBACK 0.6

const vec3 Y = vec3(0.2126729, 0.7151522, 0.0721750);

float luma(vec3 color)
{
    return dot(color, Y);
}

vec3 bilinear(float p, float q, vec3 A, vec3 B, vec3 C, vec3 D)
{
    return ((1.0-p)*(1.0-q)*A + p*(1.0-q)*B + (1.0-p)*q*C + p*q*D);
}

void main()
{
    vec2 texCoord = texUVOut;
    vec2 nativeSize = srcPixels;

    vec2 loc = texCoord*nativeSize;
    vec2 pos = fract(loc) - vec2(0.5, 0.5); // pos = pixel position
    vec2 dir = sign(pos); // dir = pixel direction

    vec2 dx = vec2(1.0/nativeSize.x, 0.0);
    vec2 dy = vec2(0.0, 1.0/nativeSize.y);

    vec2 g1 = dir*dx;
    vec2 g2 = dir*dy;

    vec2 tc = (floor(loc)+vec2(0.5,0.5))/nativeSize;

    vec3 A = TEXTURE(TEX, tc       ).rgb;
    vec3 B = TEXTURE(TEX, tc +g1   ).rgb;
    vec3 C = TEXTURE(TEX, tc    +g2).rgb;
    vec3 D = TEXTURE(TEX, tc +g1+g2).rgb;

    float a = luma(A);
    float b = luma(B);
    float c = luma(C);
    float d = luma(D);

    float p = abs(pos.x);
    float q = abs(pos.y);

    float k = distance(pos,g1);
    float l = distance(pos,g2);

    float wd1 = abs(a-d);
    float wd2 = abs(b-c);

    vec3 color = bilinear(p, q, A, B, C, D);

    if ( wd1 < wd2 )
    {
        if (k < l)
        {
            C = A + D - B;
        }
        else
        {
            B = A + D - C;
        }
    }
    else if (wd1 > wd2)
    {
        D = B + C - A;
    }

    vec3 ddt = bilinear(p, q, A, B, C, D);

    color = mix(color, ddt, smoothstep(0.0, BIL_FALLBACK, abs(wd2-wd1)));

    FRAGCOLOR = vec4(color, 1.0);
}
)glsl" },
{ "deband-f", R"glsl(/**
 * Deband shader by haasn
 * https://github.com/haasn/gentoo-conf/blob/xor/home/nand/.mpv/shaders/deband-pre.glsl
 *
 * Copyright (c) 2015 Niklas Haas
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 *
 * Modified and optimized for ReShade by JPulowski
 * https://reshade.me/forum/shader-presentation/768-deband
 *
 * Do not distribute without giving credit to the original author(s).
 *
 * 1.0  - Initial release
 * 1.1  - Replaced the algorithm with the one from MPV
 * 1.1a - Minor optimizations
 *      - Removed unnecessary lines and replaced them with ReShadeFX intrinsic counterparts
 * 2.0  - Replaced "grain" with CeeJay.dk's ordered dithering algorithm and enabled it by default
 *      - The configuration is now more simpler and straightforward
 *      - Some minor code changes and optimizations
 *      - Improved the algorithm and made it more robust by adding some of the madshi's
 *        improvements to flash3kyuu_deband which should cause an increase in quality. Higher
 *        iterations/ranges should now yield higher quality debanding without too much decrease
 *        in quality.
 *      - Changed licensing text and original source code URL
 * 3.0  - Replaced the entire banding detection algorithm with modified standard deviation and
 *        Weber ratio analyses which give more accurate and error-free results compared to the
 *        previous algorithm
 *      - Added banding map debug view
 *      - Added and redefined UI categories
 *      - Added depth detection (credits to spiro) which should be useful when banding only
 *        occurs in the sky texture for example
 *      - Fixed a bug in random number generation which was causing artifacts on the upper left
 *        side of the screen
 *      - Dithering is now applied only when debanding a pixel as it should be which should
 *        reduce the overall noise in the final texture
 *      - Minor code optimizations
 * 3.1  - Switched to chroma-based analysis from luma-based analysis which was causing artifacts
 *        under some scenarios
 *      - Changed parts of the code which was causing compatibility issues on some renderers
 */

/* Ported to EmuFramework's shader format from ReShade's Deband.fx. Options are
 * fixed at their defaults: Weber ratio and standard deviation analysis on,
 * depth detection off (there is no depth buffer), t1 0.007, t2 0.04, radius
 * 24, 1 iteration, no debug view. BUFFER_PIXEL_SIZE is 1.0 / targetPixels and
 * BUFFER_SCREEN_SIZE targetPixels (runs at display resolution, so the radius
 * is in screen pixels as in the original); BUFFER_COLOR_BIT_DEPTH is 8.
 * ReShade's per-frame `random` uniform (0..32767) is replaced by a hash of
 * frameCount, (frameCount mod 2048) * 7919 mod 32768, kept below 2^24 so it is
 * exact in float. The ref[4] array is unrolled, pow(x, 2) is x * x (pow of a
 * negative base is undefined in GLSL), `%` is mod, and the bool3 banding map
 * and the final per-channel select are done component-wise.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 targetPixels;
uniform float frameCount;

#define ENABLE_WEBER 1
#define ENABLE_SDEVIATION 1
// Standard deviations lower than this threshold are flagged as flat regions
const float t1 = 0.007;
// Weber ratios lower than this threshold are flagged as flat regions
const float t2 = 0.04;
// The radius increases linearly for each iteration
const float range = 24.0;
// The number of debanding steps to perform per sample
#define ITERATIONS 1
#define BUFFER_COLOR_BIT_DEPTH 8.0

float rand(float x)
{
	return fract(x / 41.0);
}

float permute(float x)
{
	return mod((34.0 * x + 1.0) * x, 289.0);
}

void main()
{
	vec2 texcoord = texUVOut;
	vec3 ori = TEXTURE(TEX, texcoord).rgb;

	// stands in for ReShade's `random` uniform
	float drandom = mod(mod(frameCount, 2048.0) * 7919.0, 32768.0);

	// Initialize the PRNG by hashing the position + a random uniform
	vec3 m = vec3(texcoord + 1.0, (drandom / 32767.0) + 1.0);
	float h = permute(permute(permute(m.x) + m.y) + m.z);

	// Compute a random angle
	float dir = rand(permute(h)) * 6.2831853;
	vec2 o = vec2(cos(dir), sin(dir));

	// Distance calculations
	vec2 pt = vec2(0.0);
	float dist;

	for (int i = 1; i <= ITERATIONS; ++i) {
		dist = rand(h) * range * float(i);
		pt = dist / targetPixels;

		h = permute(h);
	}

	// Sample at quarter-turn intervals around the source pixel
	vec3 ref0 = TEXTURE(TEX, pt * o + texcoord).rgb;                  // SE
	vec3 ref1 = TEXTURE(TEX, pt * -o + texcoord).rgb;                 // NW
	vec3 ref2 = TEXTURE(TEX, pt * vec2(-o.y,  o.x) + texcoord).rgb;   // NE
	vec3 ref3 = TEXTURE(TEX, pt * vec2( o.y, -o.x) + texcoord).rgb;   // SW

	// Calculate weber ratio
	vec3 mean = (ori + ref0 + ref1 + ref2 + ref3) * 0.2;
	vec3 k = abs(ori - mean);
	k += abs(ref0 - mean);
	k += abs(ref1 - mean);
	k += abs(ref2 - mean);
	k += abs(ref3 - mean);

	k = k * 0.2 / mean;

	// Calculate std. deviation
	vec3 d0 = ref0 - ori;
	vec3 d1 = ref1 - ori;
	vec3 d2 = ref2 - ori;
	vec3 d3 = ref3 - ori;
	vec3 sd = d0 * d0 + d1 * d1 + d2 * d2 + d3 * d3;

	sd = sqrt(sd * 0.25);

	// Generate final output
	vec3 outColor = (ref0 + ref1 + ref2 + ref3) * 0.25;

	// Generate a binary banding map, 1.0 per channel where it is flagged
	vec3 banding_map = vec3(1.0);
#if ENABLE_WEBER
	banding_map *= vec3(lessThanEqual(k, vec3(t2 * float(ITERATIONS))));
#endif
#if ENABLE_SDEVIATION
	banding_map *= vec3(lessThanEqual(sd, vec3(t1 * float(ITERATIONS))));
#endif

	/*------------------------.
	| :: Ordered Dithering :: |
	'------------------------*/
	//Calculate grid position
	float grid_position = fract(dot(texcoord, (targetPixels * vec2(1.0 / 16.0, 10.0 / 36.0)) + 0.25));

	//Calculate how big the shift should be
	float dither_shift = 0.25 * (1.0 / (pow(2.0, BUFFER_COLOR_BIT_DEPTH) - 1.0));

	//Shift the individual colors differently, thus making it even harder to see the dithering pattern
	vec3 dither_shift_RGB = vec3(dither_shift, -dither_shift, dither_shift); //subpixel dithering

	//modify shift acording to grid position.
	dither_shift_RGB = mix(2.0 * dither_shift_RGB, -2.0 * dither_shift_RGB, grid_position); //shift acording to grid position.

	// per-channel select, as HLSL's bool3 ? float3 : float3
	FRAGCOLOR = vec4(mix(ori, outColor + dither_shift_RGB, banding_map), 1.0);
}
)glsl" },
{ "direct-f", R"glsl(in lowp vec2 texUVOut;

void main()
{
	FRAGCOLOR = TEXTURE(TEX, texUVOut);
}
)glsl" },
{ "direct-v", R"glsl(in vec2 texUV;
out vec2 texUVOut;

void main()
{
	texUVOut = texUV;
	gl_Position = POS;
}
)glsl" },
{ "dot-clear-f", R"glsl(/* Phosphor Dot shader v3.3 / Dot-clear by Roc-Y (脑浆油条).
 * Copyright (C) 2022-2023 Roc-Y - rocky02009@163.com
 * Source: author's PhosphorDot/v3.3.zip, January 2024 version.
 * Adapted for EmuFramework: fold the default color-adjust pass into sampling,
 * use a 3x target and omit the identity RGB-offset pass at this integer scale.
 * The dot edges are anti-aliased over one screen pixel (targetPixels): the
 * original's fixed edge width assumes three output pixels per source pixel,
 * which is exact at 3x but leaves ragged dots at a phone's 3.6x-4.2x.
 *
 * Original author's notice (applies to the dot-shading core below):
 * The following core algorithms are original, and anyone is prohibited from
 * using them to obtain commercial benefits without the formal permission
 * of the author.
 * 以下核心算法为独创，任何人未经书面允许，不得用于获取商业利益。
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;
uniform vec2 targetPixels;

// Dot-clear.glslp overrides: gamma 2.2, dot scale 1.1, opacity 0.7.
// Remaining defaults: black level 2 IRE, exposure 1, temperature +1000 K,
// no linear interpolation, multi-sample mode, pitch 1, no bloom/curvature.
vec3 adjustedColor(vec2 uv)
{
    // LINEAR_X/Y are zero: sample the original pixel center. This also avoids
    // the original texture_blur division by zero for the zero-blur preset.
    vec2 center = (floor(uv * srcPixels) + 0.5) / srcPixels;
    vec3 color = clamp((TEXTURE(TEX, center).rgb - 0.02) / 0.98, 0.0, 1.0);
    // colorTemperatureToRGB(6500 + 1000), with luminance preservation.
    const vec3 temperature = vec3(1745.0425298314172, 1216.6168361476490, -8257.7997278925690)
        / (vec3(7500.0) + vec3(-2666.3474220535695, -2173.1012343082230, 2575.2827530017594))
        + vec3(0.55995389139931482, 0.70381203140554553, 1.8993753891711275);
    const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
    vec3 tinted = color * clamp(temperature, 0.0, 1.0);
    tinted *= dot(color, luma) / max(dot(tinted, luma), 0.00001);
    // The original first pass uses an 8-bit sRGB framebuffer. Quantize the
    // encoded value and decode it again to reproduce that pass without an FBO.
    vec3 linear = pow(tinted, vec3(2.2));
    vec3 encoded = mix(12.92 * linear, 1.055 * pow(linear, vec3(1.0 / 2.4)) - 0.055,
        step(vec3(0.0031308), linear));
    encoded = floor(clamp(encoded, 0.0, 1.0) * 255.0 + 0.5) / 255.0;
    return mix(encoded / 12.92, pow((encoded + 0.055) / 1.055, vec3(2.4)),
        step(vec3(0.04045), encoded));
}

float toDisplay(float value)
{
    return value < 0.00313 ? value * 12.9232102 : 1.055 * pow(value, 0.4166) - 0.055;
}

void main()
{
    vec3 texColor = adjustedColor(texUVOut);
    vec3 amplitude = sqrt(texColor);
    // The fixed 3x intermediate has a three-pixel pitch and centered dots.
    vec3 radius = (amplitude * 0.7 + 0.3) * 1.5 * 1.1;
    vec2 withinDot = mod(texUVOut * srcPixels * 3.0, 3.0) - 1.5;
    float distance = length(withinDot);
    // edge width: one screen pixel, in the 3-per-pixel units used above
    vec2 footprint = 3.0 * srcPixels / targetPixels;
    float aa = max(max(footprint.x, footprint.y), 0.0001);
    vec3 coverage;
    if(distance > 0.1)
        coverage = clamp((radius - distance) / aa + 0.5, 0.0, 1.0);
    else
        coverage = clamp((radius * 2.0 - clamp(radius * 2.0 - 1.0, 0.0, 1.0)) * 2.0 * radius, 0.0, 1.0);
    vec3 dots = coverage * pow(amplitude / (amplitude * 0.7 + 0.3), vec3(2.0));
    vec3 result = mix(texColor, dots, 0.7);
    FRAGCOLOR = vec4(toDisplay(result.r), toDisplay(result.g), toDisplay(result.b), 1.0);
}
)glsl" },
{ "dot-f", R"glsl(/* Dot 'n bloom
 *
 * Author: Themaister
 * License: Public domain
 *
 * Taken from libretro/common-shaders, handheld/shaders/dot.cg (the GLSL
 * translation is the one bundled with DraStic as dot.dsd / dot_d4.dsd /
 * dot_hv4.dsd). Ported to EmuFramework's shader format: u_texture/texture2D
 * -> TEX/TEXTURE, u_texture_size -> srcPixels, gl_FragColor -> FRAGCOLOR.
 *
 * Every source pixel becomes a soft round dot whose glow spills into its
 * neighbours, so it reads as an LCD/phosphor dot pattern without the hard
 * edges that alias at the 3-5x a phone screen gives.
 *
 * The three DraStic variants differ only in which neighbours contribute and
 * how fast the dots fall off:
 *   default        all 8 neighbours, gamma 2.4         (dot.dsd)
 *   DOT_DIAGONAL   the 4 diagonal neighbours, gamma 2.0 (dot_d4.dsd)
 *   DOT_CROSS      the 4 edge neighbours, gamma 2.0     (dot_hv4.dsd)
 *
 * The original builds its 3x3 neighbourhood in the vertex shader from the
 * quad's texture coordinate. Here the shader runs at display resolution
 * (scaleToDisplay), so the neighbourhood is taken around the source pixel
 * the fragment falls in, which is the same set of texels.
 *
 * Mipmapped pattern tile: the original evaluates the dots per screen pixel,
 * and a phone puts 3.6-4.8 screen pixels on a source pixel, so neighbouring
 * dots land at different phases of the screen grid and come out visibly
 * different (one bright pixel here, two medium ones there). The dot shape is
 * now a texture tile (tools/gen-filter-masks.py) sampled with REPEAT and
 * trilinear mipmaps, which averages it over each screen pixel's footprint
 * the way the overlay LCD grid is drawn, so every dot looks the same:
 *   R = weight of the pixel's own colour (its dot, already mixed with the
 *       original's 1.2x "mid" term),
 *   G = total weight of the neighbours' glow.
 * The glow's colour is still the neighbours' own, weighted exactly as the
 * original weights them; only the total amount comes from the tile, which
 * makes a flat area identical to the original averaged over each pixel. The
 * colour-dependent "shine" (+-5% on the falloff) can't be baked into a tile
 * and is left out.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;
// dot-mask.png / dot-diagonal-mask.png / dot-cross-mask.png, values halved
uniform sampler2D IMAGE;
const float MASK_SCALE = 2.0;
// The GPU's own level of detail, as the overlay LCD grid is drawn: every
// cell comes out the same (a few levels apart at 4.8 screen pixels per
// cell). A negative bias would keep more contrast but brings the
// cell-to-cell beat back (-0.5 lets it reach a quarter of per-pixel
// sampling, -1.0 all of the plain area average's).
const float MASK_LOD_BIAS = 0.0;

#if defined(DOT_DIAGONAL) || defined(DOT_CROSS)
const float gamma = 2.0;
#else
const float gamma = 2.4;
#endif

vec3 texel(vec2 base, vec2 offset)
{
    return TEXTURE(TEX, (base + offset) / srcPixels).rgb;
}

void main()
{
    vec2 pixel_no = texUVOut * srcPixels;
    // centre of the source pixel this fragment lies in
    vec2 base = floor(pixel_no) + 0.5;
    vec2 pos = pixel_no - base;

    vec2 weights = TEXTURE(IMAGE, pixel_no, MASK_LOD_BIAS).rg * MASK_SCALE;

    // The neighbours' colours, weighted by the original's falloff and
    // normalised: the tile says how much glow, this says which colour.
    vec3 glow = vec3(0.0);
    float total = 0.0;
#ifndef DOT_CROSS
    for (int i = 0; i < 4; i++)
    {
        vec2 n = vec2(i == 0 || i == 2 ? -1.0 : 1.0, i < 2 ? -1.0 : 1.0);
        float w = exp(-gamma * length(pos - n));
        glow += w * texel(base, n);
        total += w;
    }
#endif
#ifndef DOT_DIAGONAL
    for (int i = 0; i < 4; i++)
    {
        vec2 n = i < 2 ? vec2(i == 0 ? -1.0 : 1.0, 0.0) : vec2(0.0, i == 2 ? -1.0 : 1.0);
        float w = exp(-gamma * length(pos - n));
        glow += w * texel(base, n);
        total += w;
    }
#endif
    glow /= total;

    FRAGCOLOR = vec4(weights.r * texel(base, vec2(0.0)) + weights.g * glow, 1.0);
}
)glsl" },
{ "fallback-hq2x-f", R"glsl(uniform lowp vec2 srcTexelHalfDelta;
in lowp vec2 texUVOut;

void main()
{
	#ifdef GL_FRAGMENT_PRECISION_HIGH
	precision highp float;
	#else
	precision mediump float;
	#endif

	const float mx = 0.325;
	const float k = -0.250;
	const float maxW = 0.25;
	const float minW =-0.05;
	const float lumAdd = 0.25;
	const vec3 dt = vec3(1.0, 1.0, 1.0);
	
	vec2 offsetDiag = vec2(srcTexelHalfDelta.x, srcTexelHalfDelta.y);
	vec2 offsetDiagNegX = vec2(-srcTexelHalfDelta.x, srcTexelHalfDelta.y);
	vec2 offsetX = vec2(srcTexelHalfDelta.x, 0.0);
	vec2 offsetY = vec2(0.0, srcTexelHalfDelta.y);
	vec3 c00 = TEXTURE(TEX, texUVOut - offsetDiag).rgb;
	vec3 c10 = TEXTURE(TEX, texUVOut - offsetY).rgb;
	vec3 c20 = TEXTURE(TEX, texUVOut - offsetDiagNegX).rgb;
	vec3 c01 = TEXTURE(TEX, texUVOut - offsetX).rgb;
	vec3 c11 = TEXTURE(TEX, texUVOut).rgb;
	vec3 c21 = TEXTURE(TEX, texUVOut + offsetX).rgb;
	vec3 c02 = TEXTURE(TEX, texUVOut + offsetDiagNegX).rgb;
	vec3 c12 = TEXTURE(TEX, texUVOut + offsetY).rgb;
	vec3 c22 = TEXTURE(TEX, texUVOut + offsetDiag).rgb;

	float md1 = dot(abs(c00 - c22), dt);
	float md2 = dot(abs(c02 - c20), dt);

	float w1 = dot(abs(c22 - c11), dt) * md2;
	float w2 = dot(abs(c02 - c11), dt) * md1;
	float w3 = dot(abs(c00 - c11), dt) * md2;
	float w4 = dot(abs(c20 - c11), dt) * md1;

	float t1 = w1 + w3;
	float t2 = w2 + w4;
	float ww = max(t1, t2) + 0.001;

	c11 = (w1 * c00 + w2 * c20 + w3 * c22 + w4 * c02 + ww * c11) / (t1 + t2 + ww);

	float lc1 = k / (0.12 * dot(c10 + c12 + c11, dt) + lumAdd);
	float lc2 = k / (0.12 * dot(c01 + c21 + c11, dt) + lumAdd);

	w1 = clamp(lc1 * dot(abs(c11 - c10), dt) + mx, minW, maxW);
	w2 = clamp(lc2 * dot(abs(c11 - c21), dt) + mx, minW, maxW);
	w3 = clamp(lc1 * dot(abs(c11 - c12), dt) + mx, minW, maxW);
	w4 = clamp(lc2 * dot(abs(c11 - c01), dt) + mx, minW, maxW);

	FRAGCOLOR = vec4(w1 * c10 + w2 * c21 + w3 * c12 + w4 * c01 + (1.0 - w1 - w2 - w3 - w4) * c11, 1.0);
}
)glsl" },
{ "fallback-hq2x-v", R"glsl(in vec2 texUV;
out vec2 texUVOut;

void main()
{
	texUVOut = texUV;
	gl_Position = POS;
}
)glsl" },
{ "fallback-scale2x-f", R"glsl(uniform lowp vec2 srcTexelDelta;
in lowp vec2 texUVOut;
in mediump vec2 texelPosOut;

void main()
{
	precision lowp float;

	vec2 offsetX = vec2(srcTexelDelta.x, 0.0);
	vec2 offsetY = vec2(0.0, srcTexelDelta.y);
	vec4 E = TEXTURE(TEX, texUVOut);
	vec4 D = TEXTURE(TEX, texUVOut - offsetX);
	vec4 F = TEXTURE(TEX, texUVOut + offsetX);
	vec4 H = TEXTURE(TEX, texUVOut + offsetY);
	vec4 B = TEXTURE(TEX, texUVOut - offsetY);
	vec2 subTexel = fract(texelPosOut);
	
	if(subTexel.y >= 0.5)
	{
		// adjust to E2 (swap B and H)
		vec4 tmp = B; B = H; H = tmp;
	}
	if(subTexel.x >= 0.5)
	{
		// adjust to E1 or E3 (swap D and F)
		vec4 tmp2 = F; F = D; D = tmp2;
	}

	if(D == B && B != H && D != F)
 		E = D;

	FRAGCOLOR = E;
}
)glsl" },
{ "fallback-scale2x-v", R"glsl(uniform vec2 srcPixels;
in vec2 texUV;
out vec2 texUVOut;
out vec2 texelPosOut;

void main()
{
	texUVOut = texUV;
	texelPosOut = texUV * srcPixels;
	gl_Position = POS;
}
)glsl" },
{ "film-grain-f", R"glsl(/**
 * Film Grain post-process shader v1.1
 * Martins Upitis (martinsh) devlog-martinsh.blogspot.com 2013
 *
 * This work is licensed under a Creative Commons Attribution 3.0 Unported License.
 * So you are free to share, modify and adapt it for your needs, and even use it for commercial use.
 *
 * Uses perlin noise shader by toneburst from http://machinesdontcare.wordpress.com/2009/06/25/3d-perlin-noise-sphere-vertex-shader-sourcecode/
 */

/* Ported to EmuFramework's shader format from ReShade's FilmGrain2.fx. Options
 * are fixed at their defaults (amount 0.05, color amount 0.6, luminance amount
 * 1.0, grain size 1.6). BUFFER_SCREEN_SIZE is targetPixels and
 * BUFFER_ASPECT_RATIO targetPixels.x / targetPixels.y (runs at display
 * resolution, so the grain is sized in screen pixels as in the original).
 * ReShade's `timer` (ms) is frameCount * 1000 / 60; it is only used as a
 * rotation angle in radians, so it is wrapped to [0, 2pi) (after wrapping
 * frameCount to a minute) to keep sin()/cos() precise as frameCount grows.
 * smoothstep(0.2, 0.0, x), undefined in GLSL with edge0 > edge1, is written as
 * 1.0 - smoothstep(0.0, 0.2, x), which is the same curve.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 targetPixels;
uniform float frameCount;

const float grainamount = 0.05; // Amount, 0.0 - 0.2
const float coloramount = 0.6;  // Color Amount, 0.0 - 1.0
const float lumamount = 1.0;    // Luminance Amount, 0.0 - 1.0
const float grainsize = 1.6;    // Grain Particle Size, 1.5 - 2.5

vec4 rnm(vec2 tc)
{
	// A random texture generator, but you can also use a pre-computed perturbation texture
	float noise = sin(dot(tc, vec2(12.9898, 78.233))) * 43758.5453;

	float noiseR = fract(noise) * 2.0 - 1.0;
	float noiseG = fract(noise * 1.2154) * 2.0 - 1.0;
	float noiseB = fract(noise * 1.3453) * 2.0 - 1.0;
	float noiseA = fract(noise * 1.3647) * 2.0 - 1.0;

	return vec4(noiseR, noiseG, noiseB, noiseA);
}

float pnoise3D(vec3 p)
{
	// Perm texture texel-size
	const float permTexUnit = 1.0 / 256.0;
	// Half perm texture texel-size
	const float permTexUnitHalf = 0.5 / 256.0;

	// Integer part
	// Scaled so +1 moves permTexUnit texel and offset 1/2 texel to sample texel centers
	vec3 pi = permTexUnit * floor(p) + permTexUnitHalf;
	// Fractional part for interpolation
	vec3 pf = fract(p);

	// Noise contributions from (x=0, y=0), z=0 and z=1
	float perm00 = rnm(pi.xy).a;
	vec3 grad000 = rnm(vec2(perm00, pi.z)).rgb * 4.0 - 1.0;
	float n000 = dot(grad000, pf);
	vec3 grad001 = rnm(vec2(perm00, pi.z + permTexUnit)).rgb * 4.0 - 1.0;
	float n001 = dot(grad001, pf - vec3(0.0, 0.0, 1.0));

	// Noise contributions from (x=0, y=1), z=0 and z=1
	float perm01 = rnm(pi.xy + vec2(0.0, permTexUnit)).a;
	vec3 grad010 = rnm(vec2(perm01, pi.z)).rgb * 4.0 - 1.0;
	float n010 = dot(grad010, pf - vec3(0.0, 1.0, 0.0));
	vec3 grad011 = rnm(vec2(perm01, pi.z + permTexUnit)).rgb * 4.0 - 1.0;
	float n011 = dot(grad011, pf - vec3(0.0, 1.0, 1.0));

	// Noise contributions from (x=1, y=0), z=0 and z=1
	float perm10 = rnm(pi.xy + vec2(permTexUnit, 0.0)).a;
	vec3 grad100 = rnm(vec2(perm10, pi.z)).rgb * 4.0 - 1.0;
	float n100 = dot(grad100, pf - vec3(1.0, 0.0, 0.0));
	vec3 grad101 = rnm(vec2(perm10, pi.z + permTexUnit)).rgb * 4.0 - 1.0;
	float n101 = dot(grad101, pf - vec3(1.0, 0.0, 1.0));

	// Noise contributions from (x=1, y=1), z=0 and z=1
	float perm11 = rnm(pi.xy + vec2(permTexUnit, permTexUnit)).a;
	vec3 grad110 = rnm(vec2(perm11, pi.z)).rgb * 4.0 - 1.0;
	float n110 = dot(grad110, pf - vec3(1.0, 1.0, 0.0));
	vec3 grad111 = rnm(vec2(perm11, pi.z + permTexUnit)).rgb * 4.0 - 1.0;
	float n111 = dot(grad111, pf - vec3(1.0, 1.0, 1.0));

	// Blend contributions along x
	float fade_x = pf.x * pf.x * pf.x * (pf.x * (pf.x * 6.0 - 15.0) + 10.0);
	vec4 n_x = mix(vec4(n000, n001, n010, n011), vec4(n100, n101, n110, n111), fade_x);

	// Blend contributions along y
	float fade_y = pf.y * pf.y * pf.y * (pf.y * (pf.y * 6.0 - 15.0) + 10.0);
	vec2 n_xy = mix(n_x.xy, n_x.zw, fade_y);

	// Blend contributions along z
	float fade_z = pf.z * pf.z * pf.z * (pf.z * (pf.z * 6.0 - 15.0) + 10.0);
	float n_xyz = mix(n_xy.x, n_xy.y, fade_z);

	// We're done, return the final noise value.
	return n_xyz;
}

vec2 coordRot(vec2 tc, float angle, float aspect)
{
	float rotX = ((tc.x * 2.0 - 1.0) * aspect * cos(angle)) - ((tc.y * 2.0 - 1.0) * sin(angle));
	float rotY = ((tc.y * 2.0 - 1.0) * cos(angle)) + ((tc.x * 2.0 - 1.0) * aspect * sin(angle));
	rotX = ((rotX / aspect) * 0.5 + 0.5);
	rotY = rotY * 0.5 + 0.5;

	return vec2(rotX, rotY);
}

void main()
{
	vec2 texCoord = texUVOut;
	float aspect = targetPixels.x / targetPixels.y;
	// timer in ms, wrapped to one turn
	float timer = mod(mod(frameCount, 3600.0) * (1000.0 / 60.0), 6.2831853);

	vec3 rotOffset = vec3(1.425, 3.892, 5.835); // Rotation offset values
	vec2 rotCoordsR = coordRot(texCoord, timer + rotOffset.x, aspect);
	vec3 noise = vec3(pnoise3D(vec3(rotCoordsR * targetPixels / grainsize, 0.0)));

	if (coloramount > 0.0)
	{
		vec2 rotCoordsG = coordRot(texCoord, timer + rotOffset.y, aspect);
		vec2 rotCoordsB = coordRot(texCoord, timer + rotOffset.z, aspect);
		noise.g = mix(noise.r, pnoise3D(vec3(rotCoordsG * targetPixels / grainsize, 1.0)), coloramount);
		noise.b = mix(noise.r, pnoise3D(vec3(rotCoordsB * targetPixels / grainsize, 2.0)), coloramount);
	}

	vec3 col = TEXTURE(TEX, texCoord).rgb;

	const vec3 lumcoeff = vec3(0.299, 0.587, 0.114);
	float luminance = mix(0.0, dot(col, lumcoeff), lumamount);
	float lum = 1.0 - smoothstep(0.0, 0.2, luminance);
	lum += luminance;

	noise = mix(noise, vec3(0.0), pow(lum, 4.0));
	col = col + noise * grainamount;

	FRAGCOLOR = vec4(col, 1.0);
}
)glsl" },
{ "filter-v", R"glsl(// Shared vertex shader for the built-in display filters.
in vec2 texUV;
out highp vec2 texUVOut;

void main()
{
    texUVOut = texUV;
    gl_Position = POS;
}
)glsl" },
{ "flip-f", R"glsl(// Simple flip
//
// Dolphin post-processing shader (simple-flip.glsl); the source file has no
// licence header.
// Ported to EmuFramework's shader format: options fixed at their defaults
// (G_FLIP_HORZ 1, G_FLIP_VERT 0, i.e. a horizontal mirror; define
// G_FLIP_VERT 1 for a vertical flip as well), SampleLocation() ->
// TEXTURE(TEX, ...), saturate() -> clamp(). Runs at the source's resolution.

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif

#ifndef G_FLIP_HORZ
#define G_FLIP_HORZ 1
#endif
#ifndef G_FLIP_VERT
#define G_FLIP_VERT 0
#endif

void main()
{
  vec2 pos = texUVOut;

#if G_FLIP_HORZ == 1
  pos.x = 1.0 - pos.x;
#endif

#if G_FLIP_VERT == 1
  pos.y = 1.0 - pos.y;
#endif

  vec4 sum = TEXTURE(TEX, pos);

  FRAGCOLOR = vec4(clamp(sum.rgb, 0.0, 1.0), 1.0);
}
)glsl" },
{ "fxaa-f", R"glsl(/**
 * @license
 * Copyright (c) 2011 NVIDIA Corporation. All rights reserved.
 *
 * TO  THE MAXIMUM  EXTENT PERMITTED  BY APPLICABLE  LAW, THIS SOFTWARE  IS PROVIDED
 * *AS IS*  AND NVIDIA AND  ITS SUPPLIERS DISCLAIM  ALL WARRANTIES,  EITHER  EXPRESS
 * OR IMPLIED, INCLUDING, BUT NOT LIMITED  TO, NONINFRINGEMENT,IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE.  IN NO EVENT SHALL  NVIDIA
 * OR ITS SUPPLIERS BE  LIABLE  FOR  ANY  DIRECT, SPECIAL,  INCIDENTAL,  INDIRECT,  OR
 * CONSEQUENTIAL DAMAGES WHATSOEVER (INCLUDING, WITHOUT LIMITATION,  DAMAGES FOR LOSS
 * OF BUSINESS PROFITS, BUSINESS INTERRUPTION, LOSS OF BUSINESS INFORMATION, OR ANY
 * OTHER PECUNIARY LOSS) ARISING OUT OF THE  USE OF OR INABILITY  TO USE THIS SOFTWARE,
 * EVEN IF NVIDIA HAS BEEN ADVISED OF THE POSSIBILITY OF SUCH DAMAGES.
 */

/*
FXAA_PRESET - Choose compile-in knob preset 0-5.
------------------------------------------------------------------------------
FXAA_EDGE_THRESHOLD - The minimum amount of local contrast required
                      to apply algorithm.
                      1.0/3.0  - too little
                      1.0/4.0  - good start
                      1.0/8.0  - applies to more edges
                      1.0/16.0 - overkill
------------------------------------------------------------------------------
FXAA_EDGE_THRESHOLD_MIN - Trims the algorithm from processing darks.
                          Perf optimization.
                          1.0/32.0 - visible limit (smaller isn't visible)
                          1.0/16.0 - good compromise
                          1.0/12.0 - upper limit (seeing artifacts)
------------------------------------------------------------------------------
FXAA_SEARCH_STEPS - Maximum number of search steps for end of span.
------------------------------------------------------------------------------
FXAA_SEARCH_THRESHOLD - Controls when to stop searching.
                        1.0/4.0 - seems to be the best quality wise
------------------------------------------------------------------------------
FXAA_SUBPIX_TRIM - Controls sub-pixel aliasing removal.
                   1.0/2.0 - low removal
                   1.0/3.0 - medium removal
                   1.0/4.0 - default removal
                   1.0/8.0 - high removal
                   0.0 - complete removal
------------------------------------------------------------------------------
FXAA_SUBPIX_CAP - Insures fine detail is not completely removed.
                  This is important for the transition of sub-pixel detail,
                  like fences and wires.
                  3.0/4.0 - default (medium amount of filtering)
                  7.0/8.0 - high amount of filtering
                  1.0 - no capping of sub-pixel aliasing removal
*/

/* Ported to EmuFramework's shader format from ReShade's anti-aliasing/fxaa.fx
 * (FXAA 1/2 style), with FXAA_PRESET 6's values fixed. rcpFrame is
 * 1.0 / srcPixels; the pass runs at the source's resolution. TEX is
 * nearest-sampled while the original reads a bilinear sampler, so the
 * fractional-offset fetches are filtered by hand: the span-end search taps
 * sit half a texel off the edge, which is the average of the two texels on
 * either side (fetched at their centres), and the final sub-pixel fetch uses
 * a manual bilinear helper. The 5/9-tap neighbourhood fetches are at texel
 * centres and need no filtering. The search loop keeps its 32-step constant
 * bound.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

// FXAA_PRESET 6
#define FXAA_EDGE_THRESHOLD      (1.0/8.0)
#define FXAA_EDGE_THRESHOLD_MIN  (1.0/24.0)
#define FXAA_SEARCH_STEPS        32
#define FXAA_SEARCH_THRESHOLD    (1.0/4.0)
#define FXAA_SUBPIX_CAP          (1.0)
#define FXAA_SUBPIX_TRIM         (0.0)

#define FXAA_SUBPIX_TRIM_SCALE (1.0/(1.0 - FXAA_SUBPIX_TRIM))

// Return the luma, the estimation of luminance from rgb inputs.
// This approximates luma using one FMA instruction,
// skipping normalization and tossing out blue.
// FxaaLuma() will range 0.0 to 2.963210702.
float FxaaLuma(vec3 rgb) {
	return rgb.y * (0.587/0.299) + rgb.x;
}

vec3 FxaaLerp3(vec3 a, vec3 b, float amountOfA) {
	return (-vec3(amountOfA) * b) + ((a * vec3(amountOfA)) + b);
}

vec3 FxaaTexOff(vec2 pos, vec2 off, vec2 rcpFrame) {
	return TEXTURE(TEX, pos + off * rcpFrame).xyz;
}

// Bilinear fetch from the nearest-sampled TEX
vec3 FxaaTexLinear(vec2 pos) {
	vec2 p = pos * srcPixels - 0.5;
	vec2 f = fract(p);
	vec2 t = (floor(p) + 0.5) / srcPixels;
	vec2 d = 1.0 / srcPixels;
	vec3 a = TEXTURE(TEX, t).xyz;
	vec3 b = TEXTURE(TEX, t + vec2(d.x, 0.0)).xyz;
	vec3 c = TEXTURE(TEX, t + vec2(0.0, d.y)).xyz;
	vec3 e = TEXTURE(TEX, t + d).xyz;
	return mix(mix(a, b, f.x), mix(c, e, f.x), f.y);
}

// pos is the output of FxaaVertexShader interpolated across screen.
// xy -> actual texture position {0.0 to 1.0}
// rcpFrame should be a uniform equal to  {1.0/frameWidth, 1.0/frameHeight}
vec3 FxaaPixelShader(vec2 pos, vec2 rcpFrame)
{
	vec3 rgbN = FxaaTexOff(pos.xy, vec2( 0.0,-1.0), rcpFrame);
	vec3 rgbW = FxaaTexOff(pos.xy, vec2(-1.0, 0.0), rcpFrame);
	vec3 rgbM = FxaaTexOff(pos.xy, vec2( 0.0, 0.0), rcpFrame);
	vec3 rgbE = FxaaTexOff(pos.xy, vec2( 1.0, 0.0), rcpFrame);
	vec3 rgbS = FxaaTexOff(pos.xy, vec2( 0.0, 1.0), rcpFrame);

	float lumaN = FxaaLuma(rgbN);
	float lumaW = FxaaLuma(rgbW);
	float lumaM = FxaaLuma(rgbM);
	float lumaE = FxaaLuma(rgbE);
	float lumaS = FxaaLuma(rgbS);
	float rangeMin = min(lumaM, min(min(lumaN, lumaW), min(lumaS, lumaE)));
	float rangeMax = max(lumaM, max(max(lumaN, lumaW), max(lumaS, lumaE)));

	float range = rangeMax - rangeMin;
	if(range < max(FXAA_EDGE_THRESHOLD_MIN, rangeMax * FXAA_EDGE_THRESHOLD))
	{
		return rgbM;
	}

	vec3 rgbL = rgbN + rgbW + rgbM + rgbE + rgbS;

	float lumaL = (lumaN + lumaW + lumaE + lumaS) * 0.25;
	float rangeL = abs(lumaL - lumaM);
	float blendL = max(0.0, (rangeL / range) - FXAA_SUBPIX_TRIM) * FXAA_SUBPIX_TRIM_SCALE;
	blendL = min(FXAA_SUBPIX_CAP, blendL);

	vec3 rgbNW = FxaaTexOff(pos.xy, vec2(-1.0,-1.0), rcpFrame);
	vec3 rgbNE = FxaaTexOff(pos.xy, vec2( 1.0,-1.0), rcpFrame);
	vec3 rgbSW = FxaaTexOff(pos.xy, vec2(-1.0, 1.0), rcpFrame);
	vec3 rgbSE = FxaaTexOff(pos.xy, vec2( 1.0, 1.0), rcpFrame);
	rgbL += (rgbNW + rgbNE + rgbSW + rgbSE);
	rgbL *= (1.0/vec3(9.0, 9.0, 9.0));

	float lumaNW = FxaaLuma(rgbNW);
	float lumaNE = FxaaLuma(rgbNE);
	float lumaSW = FxaaLuma(rgbSW);
	float lumaSE = FxaaLuma(rgbSE);

	float edgeVert =
		abs((0.25 * lumaNW) + (-0.5 * lumaN) + (0.25 * lumaNE)) +
		abs((0.50 * lumaW ) + (-1.0 * lumaM) + (0.50 * lumaE )) +
		abs((0.25 * lumaSW) + (-0.5 * lumaS) + (0.25 * lumaSE));
	float edgeHorz =
		abs((0.25 * lumaNW) + (-0.5 * lumaW) + (0.25 * lumaSW)) +
		abs((0.50 * lumaN ) + (-1.0 * lumaM) + (0.50 * lumaS )) +
		abs((0.25 * lumaNE) + (-0.5 * lumaE) + (0.25 * lumaSE));

	bool horzSpan = edgeHorz >= edgeVert;
	float lengthSign = horzSpan ? -rcpFrame.y : -rcpFrame.x;

	if(!horzSpan)
	{
		lumaN = lumaW;
		lumaS = lumaE;
	}

	float gradientN = abs(lumaN - lumaM);
	float gradientS = abs(lumaS - lumaM);
	lumaN = (lumaN + lumaM) * 0.5;
	lumaS = (lumaS + lumaM) * 0.5;

	if (gradientN < gradientS)
	{
		lumaN = lumaS;
		gradientN = gradientS;
		lengthSign *= -1.0;
	}

	vec2 posN;
	posN.x = pos.x + (horzSpan ? 0.0 : lengthSign * 0.5);
	posN.y = pos.y + (horzSpan ? lengthSign * 0.5 : 0.0);

	gradientN *= FXAA_SEARCH_THRESHOLD;

	vec2 posP = posN;
	vec2 offNP = horzSpan ? vec2(rcpFrame.x, 0.0) : vec2(0.0, rcpFrame.y);
	// posN/posP lie half a texel across the edge: a bilinear tap there is the
	// mean of the texel centres this far either side
	vec2 offAcross = horzSpan ? vec2(0.0, 0.5 * rcpFrame.y) : vec2(0.5 * rcpFrame.x, 0.0);
	float lumaEndN = lumaN;
	float lumaEndP = lumaN;
	bool doneN = false;
	bool doneP = false;
	posN += offNP * vec2(-1.0, -1.0);
	posP += offNP * vec2( 1.0,  1.0);

	for(int i = 0; i < FXAA_SEARCH_STEPS; i++) {
		if(!doneN)
		{
			lumaEndN = FxaaLuma(0.5 * (TEXTURE(TEX, posN - offAcross).xyz + TEXTURE(TEX, posN + offAcross).xyz));
		}
		if(!doneP)
		{
			lumaEndP = FxaaLuma(0.5 * (TEXTURE(TEX, posP - offAcross).xyz + TEXTURE(TEX, posP + offAcross).xyz));
		}

		doneN = doneN || (abs(lumaEndN - lumaN) >= gradientN);
		doneP = doneP || (abs(lumaEndP - lumaN) >= gradientN);

		if(doneN && doneP)
		{
			break;
		}
		if(!doneN)
		{
			posN -= offNP;
		}
		if(!doneP)
		{
			posP += offNP;
		}
	}

	float dstN = horzSpan ? pos.x - posN.x : pos.y - posN.y;
	float dstP = horzSpan ? posP.x - pos.x : posP.y - pos.y;
	bool directionN = dstN < dstP;
	lumaEndN = directionN ? lumaEndN : lumaEndP;

	if(((lumaM - lumaN) < 0.0) == ((lumaEndN - lumaN) < 0.0))
	{
		lengthSign = 0.0;
	}

	float spanLength = (dstP + dstN);
	dstN = directionN ? dstN : dstP;
	float subPixelOffset = (0.5 + (dstN * (-1.0/spanLength))) * lengthSign;
	vec3 rgbF = FxaaTexLinear(vec2(
		pos.x + (horzSpan ? 0.0 : subPixelOffset),
		pos.y + (horzSpan ? subPixelOffset : 0.0)));
	return FxaaLerp3(rgbL, rgbF, blendL);
}

void main()
{
	vec3 color = FxaaPixelShader(texUVOut, 1.0 / srcPixels);
	FRAGCOLOR = vec4(color, 1.0);
}
)glsl" },
{ "gamma-f", R"glsl(// Simple gamma
//
// Dolphin post-processing shader (simple-gamma.glsl); the source file has no
// licence header.
// Ported to EmuFramework's shader format: Sample() -> TEXTURE(TEX, texUVOut),
// HLSL types -> GLSL, saturate() -> clamp(). The original's defaults
// (GAMMA_IN 2.2, GAMMA_OUT 2.2) cancel out, so this port uses GAMMA_OUT 2.6:
// the net curve is x^(2.2/2.6) ~= x^0.85, which lifts dark areas while
// keeping black and white fixed. Runs at the source's resolution.

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif

#ifndef GAMMA_IN
#define GAMMA_IN 2.2
#endif
#ifndef GAMMA_OUT
#define GAMMA_OUT 2.6
#endif

void main()
{
  vec4 color = TEXTURE(TEX, texUVOut);
  float gamma_in = GAMMA_IN;
  float gamma_out = 1.0 / GAMMA_OUT;

  color.rgb = pow(color.rgb, vec3(gamma_in, gamma_in, gamma_in));
  color.rgb = pow(color.rgb, vec3(gamma_out, gamma_out, gamma_out));

  FRAGCOLOR = vec4(clamp(color.rgb, 0.0, 1.0), 1.0);
}
)glsl" },
{ "hq2x-f", R"glsl(in lowp vec2 texUVOut[9];

void main()
{
	#ifdef GL_FRAGMENT_PRECISION_HIGH
	precision highp float;
	#else
	precision mediump float;
	#endif

	const float mx = 0.325;
	const float k = -0.250;
	const float maxW = 0.25;
	const float minW =-0.05;
	const float lumAdd = 0.25;
	const vec3 dt = vec3(1.0, 1.0, 1.0);

	vec3 c00 = TEXTURE(TEX, texUVOut[0]).rgb;
	vec3 c10 = TEXTURE(TEX, texUVOut[1]).rgb;
	vec3 c20 = TEXTURE(TEX, texUVOut[2]).rgb;
	vec3 c01 = TEXTURE(TEX, texUVOut[3]).rgb;
	vec3 c11 = TEXTURE(TEX, texUVOut[4]).rgb;
	vec3 c21 = TEXTURE(TEX, texUVOut[5]).rgb;
	vec3 c02 = TEXTURE(TEX, texUVOut[6]).rgb;
	vec3 c12 = TEXTURE(TEX, texUVOut[7]).rgb;
	vec3 c22 = TEXTURE(TEX, texUVOut[8]).rgb;

	float md1 = dot(abs(c00 - c22), dt);
	float md2 = dot(abs(c02 - c20), dt);

	float w1 = dot(abs(c22 - c11), dt) * md2;
	float w2 = dot(abs(c02 - c11), dt) * md1;
	float w3 = dot(abs(c00 - c11), dt) * md2;
	float w4 = dot(abs(c20 - c11), dt) * md1;

	float t1 = w1 + w3;
	float t2 = w2 + w4;
	float ww = max(t1, t2) + 0.001;

	c11 = (w1 * c00 + w2 * c20 + w3 * c22 + w4 * c02 + ww * c11) / (t1 + t2 + ww);

	float lc1 = k / (0.12 * dot(c10 + c12 + c11, dt) + lumAdd);
	float lc2 = k / (0.12 * dot(c01 + c21 + c11, dt) + lumAdd);

	w1 = clamp(lc1 * dot(abs(c11 - c10), dt) + mx, minW, maxW);
	w2 = clamp(lc2 * dot(abs(c11 - c21), dt) + mx, minW, maxW);
	w3 = clamp(lc1 * dot(abs(c11 - c12), dt) + mx, minW, maxW);
	w4 = clamp(lc2 * dot(abs(c11 - c01), dt) + mx, minW, maxW);

	FRAGCOLOR = vec4(w1 * c10 + w2 * c21 + w3 * c12 + w4 * c01 + (1.0 - w1 - w2 - w3 - w4) * c11, 1.0);
}
)glsl" },
{ "hq2x-v", R"glsl(uniform vec2 srcTexelHalfDelta;
in vec2 texUV;
out vec2 texUVOut[9];

void main()
{
	vec2 offsetDiag = vec2(srcTexelHalfDelta.x, srcTexelHalfDelta.y);
	vec2 offsetDiagNegX = vec2(-srcTexelHalfDelta.x, srcTexelHalfDelta.y);
	vec2 offsetX = vec2(srcTexelHalfDelta.x, 0.0);
	vec2 offsetY = vec2(0.0, srcTexelHalfDelta.y);
	texUVOut[0] = texUV - offsetDiag;
	texUVOut[1] = texUV - offsetY;
	texUVOut[2] = texUV - offsetDiagNegX;
	texUVOut[3] = texUV - offsetX;
	texUVOut[4] = texUV;
	texUVOut[5] = texUV + offsetX;
	texUVOut[6] = texUV + offsetDiagNegX;
	texUVOut[7] = texUV + offsetY;
	texUVOut[8] = texUV + offsetDiag;
	gl_Position = POS;
}
)glsl" },
{ "hq4x-f", R"glsl(/* 4xGLSL HqFilter
 *
 * Copyright (C) 2005 guest(r) - guest.r@gmail.com
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your option)
 * any later version.
 *
 * As bundled with PPSSPP (4xHqGLSL) and DraStic (hq4x.dsd). Ported to
 * EmuFramework's shader format: the neighbour offsets the original sets up in
 * its vertex shader (0.8 texel diagonals and their halves) are computed here,
 * u_texelDelta -> 1.0 / srcPixels, sampler0/texture2D -> TEX/TEXTURE.
 * Despite the name this is not the lookup-table hq4x: it is an edge-weighted
 * smoothing filter, run at display resolution so every screen pixel gets its
 * own blend.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

const float mx = 0.325;    // start smoothing factor
const float k = -0.250;    // smoothing decrease factor
const float max_w = 0.25;  // max. smoothing weigth
const float min_w = -0.05; // min smoothing/sharpening weigth

void main()
{
    vec2 texel = 0.8 / srcPixels;
    vec2 dg1 = vec2(texel.x, texel.y);
    vec2 dg2 = vec2(-texel.x, texel.y);
    vec2 sd1 = dg1 * 0.5;
    vec2 sd2 = dg2 * 0.5;
    vec2 uv = texUVOut;

    vec3 c  = TEXTURE(TEX, uv).xyz;
    vec3 i1 = TEXTURE(TEX, uv - sd1).xyz;
    vec3 i2 = TEXTURE(TEX, uv - sd2).xyz;
    vec3 i3 = TEXTURE(TEX, uv + sd1).xyz;
    vec3 i4 = TEXTURE(TEX, uv + sd2).xyz;
    vec3 o1 = TEXTURE(TEX, uv - dg1).xyz;
    vec3 o3 = TEXTURE(TEX, uv + dg1).xyz;
    vec3 o2 = TEXTURE(TEX, uv - dg2).xyz;
    vec3 o4 = TEXTURE(TEX, uv + dg2).xyz;

    vec3 dt = vec3(1.0, 1.0, 1.0);

    float ko1 = dot(abs(o1 - c), dt);
    float ko2 = dot(abs(o2 - c), dt);
    float ko3 = dot(abs(o3 - c), dt);
    float ko4 = dot(abs(o4 - c), dt);

    float s1 = dot(abs(i1 - i3), dt);
    float s2 = dot(abs(i2 - i4), dt);

    float w1 = step(ko1, ko3) * s2;
    float w2 = step(ko2, ko4) * s1;
    float w3 = step(ko3, ko1) * s2;
    float w4 = step(ko4, ko2) * s1;

    c = (w1 * o1 + w2 * o2 + w3 * o3 + w4 * o4 + 0.1 * c) / (w1 + w2 + w3 + w4 + 0.1);

    float lc = c.r + c.g + c.b + 0.2;

    w1 = (i1.r + i1.g + i1.b + lc) * 0.2;
    w1 = clamp(k * dot(abs(c - i1), dt) / w1 + mx, min_w, max_w);

    w2 = (i2.r + i2.g + i2.b + lc) * 0.2;
    w2 = clamp(k * dot(abs(c - i2), dt) / w2 + mx, min_w, max_w);

    w3 = (i3.r + i3.g + i3.b + lc) * 0.2;
    w3 = clamp(k * dot(abs(c - i3), dt) / w3 + mx, min_w, max_w);

    w4 = (i4.r + i4.g + i4.b + lc) * 0.2;
    w4 = clamp(k * dot(abs(c - i4), dt) / w4 + mx, min_w, max_w);

    FRAGCOLOR = vec4(w1 * i1 + w2 * i2 + w3 * i3 + w4 * i4 + (1.0 - w1 - w2 - w3 - w4) * c, 1.0);
}
)glsl" },
{ "lcd-grid-f", R"glsl(// SPDX-License-Identifier: GPL-3.0-or-later
// Handheld LCD: square cells separated by a dark grid, with the cell interior
// falling off slightly towards its edges the way an LCD aperture does.
//
// Aimed at Game Boy / GBA / WonderSwan / Neo Geo Pocket content, where a CRT
// mask is the wrong look entirely. Sampling snaps to the source pixel center
// so the cells stay square regardless of the source sampler, and the grid is
// applied in linear light with the loss compensated so the picture does not
// just get darker.
//
// This effect uses a 4x render target, not the 3x the other filters use: at 3x
// the sample positions inside a cell are 1/6, 1/2 and 5/6, so the nearest one
// sits 1/6 of a cell from the edge and a border thin enough to read as a grid
// line is never sampled at all. 4x puts samples at 1/8, 3/8, 5/8 and 7/8,
// which leaves a one-pixel border around a 2x2 lit core.
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

// How much light the grid lines between cells still pass.
const float GRID_FLOOR = 0.52;
// Border thickness as a fraction of a cell; 0.25 is one output pixel at 4x.
const float GRID_WIDTH = 0.25;
// Extra falloff from the cell center to its edge.
const float CELL_FALLOFF = 0.10;

void main()
{
    vec2 cell = texUVOut * srcPixels;
    vec2 center = (floor(cell) + 0.5) / srcPixels;
    vec3 linear = pow(TEXTURE(TEX, center).rgb, vec3(2.2));

    // Distance to the nearest cell edge, 0 at the edge and 0.5 at the center.
    vec2 within = abs(fract(cell) - 0.5);
    vec2 toEdge = vec2(0.5) - within;
    float edge = min(toEdge.x, toEdge.y);
    float grid = mix(GRID_FLOOR, 1.0, step(GRID_WIDTH, edge));
    // Gentle dome across the cell interior.
    float dome = 1.0 - CELL_FALLOFF * (within.x + within.y);

    // Mean transmission of the grid over one cell, to undo its dimming.
    const float lit = 1.0 - 2.0 * GRID_WIDTH;
    const float meanGrid = lit * lit + (1.0 - lit * lit) * GRID_FLOOR;

    linear *= grid * dome / meanGrid;
    FRAGCOLOR = vec4(pow(clamp(linear, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
}
)glsl" },
{ "lcd1x-f", R"glsl(/* lcd1x - Simple LCD 'scanline' shader, based on lcd3x
 *
 * Original code by Gigaherz, released into the public domain.
 * 'Ported' to DraStic format by jdgleaver (GPL-2.0-or-later).
 *
 * Ported to EmuFramework's shader format: the DraStic version divides by the
 * NDS screen's scale factor to find native pixels; here the source is always
 * native, so pixel coordinates are simply texUVOut * srcPixels. Runs at
 * display resolution so the sine grid is evaluated per screen pixel.
 *
 * The pattern comes from a mipmapped texture tile (tools/gen-filter-masks.py)
 * instead of being evaluated per screen pixel. A phone puts 3.6-4.8 screen
 * pixels on a source pixel; point-sampling a per-source-pixel pattern there
 * lands neighbouring cells at different phases and they come out visibly
 * different. Trilinear filtering averages the tile over each screen pixel's
 * footprint, as with the overlay LCD grid, so every cell looks the same.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;
// Pattern tile, one per source pixel, sampled with REPEAT and trilinear
// mipmaps; values are stored halved (tools/gen-filter-masks.py, MASK_SCALE)
uniform sampler2D IMAGE;
const float MASK_SCALE = 2.0;
// The GPU's own level of detail, as the overlay LCD grid is drawn: every
// cell comes out the same (a few levels apart at 4.8 screen pixels per
// cell). A negative bias would keep more contrast but brings the
// cell-to-cell beat back (-0.5 lets it reach a quarter of per-pixel
// sampling, -1.0 all of the plain area average's).
const float MASK_LOD_BIAS = 0.0;

void main()
{
    float mask = TEXTURE(IMAGE, texUVOut * srcPixels, MASK_LOD_BIAS).r * MASK_SCALE;
    FRAGCOLOR = vec4(TEXTURE(TEX, texUVOut).rgb * mask, 1.0);
}
)glsl" },
{ "lut-f", R"glsl(//    Multi-LUT Shader

//    A simple shader that can load 2 LUTs.
//    Can turn LUT off too.

/* Ported to EmuFramework's shader format from ReShade's misc/multi-LUT.fx
 * (RSRetroArch). The LUT selector is gone: the engine binds one LUT as IMAGE
 * (lut-trinitron-rgb.png = grade-rgb.png, RGB Trinitron colours, or
 * lut-trinitron-composite.png = grade-composite.png, composite Trinitron
 * colours), 1024x32, 32 tiles of 32x32, linearly filtered. LUT_Size is 32.
 * The original divides by blue2 - blue1, which is 0 when blue * 31 is a whole
 * number (pure black or full blue) and gives NaN; the mix factor is 0 there,
 * as both taps are the same texel. Runs at the source's resolution.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform sampler2D IMAGE;

// This shouldn't be necessary but it seems some undefined values can
// creep in and each GPU vendor handles that differently. This keeps
// all values within a safe range
vec4 mixfix(vec4 a, vec4 b, float c)
{
	return (a.z < 1.0) ? mix(a, b, c) : a;
}

void main()
{
	vec4 imgColor = TEXTURE(TEX, texUVOut);

	const float LUT_Size = 32.0;
	float red = (imgColor.r * (LUT_Size - 1.0) + 0.4999) / (LUT_Size * LUT_Size);
	float green = (imgColor.g * (LUT_Size - 1.0) + 0.4999) / LUT_Size;
	float blue1 = (floor(imgColor.b * (LUT_Size - 1.0)) / LUT_Size) + red;
	float blue2 = (ceil(imgColor.b * (LUT_Size - 1.0)) / LUT_Size) + red;
	float blueSpan = blue2 - blue1;
	float mixer = blueSpan > 0.0 ? clamp(max((imgColor.b - blue1) / blueSpan, 0.0), 0.0, 32.0) : 0.0;

	vec4 color1 = TEXTURE(IMAGE, vec2(blue1, green));
	vec4 color2 = TEXTURE(IMAGE, vec2(blue2, green));
	imgColor = mixfix(color1, color2, mixer);

	FRAGCOLOR = vec4(imgColor.rgb, 1.0);
}
)glsl" },
{ "natural-vision-f", R"glsl(// // natural_vision - Applies 'Natural Vision' colour enhancement
// //
// // - Original 'natural_vision' code written by ShadX, modified by
// //   Hyllian and Sp00kyFox, released into the public domain
// //
// // 'Ported' (i.e. copy/paste) to DraStic format by jdgleaver
// //
// // This program is free software; you can redistribute it and/or modify it
// // under the terms of the GNU General Public License as published by the Free
// // Software Foundation; either version 2 of the License, or (at your option)
// // any later version.
// =============================================
// Ported to EmuFramework's shader format: uniforms and vertex attributes
// renamed to the engine's equivalents.
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif
// Configuration, from the original .dfx's fragment header.
#define NATVIS_GIN 1.91
#define NATVIS_GOUT 1.91
#define NATVIS_Y 1.1
#define NATVIS_I 1.1
#define NATVIS_Q 1.1
#ifndef NATVIS_GIN
#define NATVIS_GIN 1.91
#endif
#ifndef NATVIS_GOUT
#define NATVIS_GOUT 1.91
#endif
#ifndef NATVIS_Y
#define NATVIS_Y 1.1
#endif
#ifndef NATVIS_I
#define NATVIS_I 1.1
#endif
#ifndef NATVIS_Q
#define NATVIS_Q 1.1
#endif


in vec2 vTexUV;

// Natural Vision helpers
const mat3 RGBtoYIQ = mat3(0.299,  0.595716,  0.211456, 
									0.587, -0.274453, -0.522591, 
									0.114, -0.321263,  0.311135);

const mat3 YIQtoRGB = mat3(1.0, 1.0, 1.0,
									0.95629572,-0.27212210,-1.10698902,
									0.62102442,-0.64738060, 1.70461500);

const vec3 YIQ_lo = vec3(0.0, -0.595716, -0.522591);
const vec3 YIQ_hi = vec3(1.0,  0.595716,  0.522591);

void main()
{
	// Get colour sample and apply colour enhancement
	vec3 colour = pow(TEXTURE(TEX, vTexUV.xy).rgb, vec3(NATVIS_GIN));
	colour = RGBtoYIQ * colour;
	colour = vec3(pow(colour.x, NATVIS_Y), colour.y * NATVIS_I, colour.z * NATVIS_Q);
	colour = clamp(colour, YIQ_lo, YIQ_hi);
	colour = YIQtoRGB * colour;
	// (the matrix can leave a channel a little below zero, where pow() is undefined)
	colour = pow(max(colour, 0.0), vec3(1.0 / NATVIS_GOUT));
	
	FRAGCOLOR = vec4(colour.rgb, 1.0);
}
)glsl" },
{ "natural-vision-v", R"glsl(// // natural_vision - Applies 'Natural Vision' colour enhancement
// //
// // - Original 'natural_vision' code written by ShadX, modified by
// //   Hyllian and Sp00kyFox, released into the public domain
// //
// // 'Ported' (i.e. copy/paste) to DraStic format by jdgleaver
// //
// // This program is free software; you can redistribute it and/or modify it
// // under the terms of the GNU General Public License as published by the Free
// // Software Foundation; either version 2 of the License, or (at your option)
// // any later version.
// =============================================
// Ported to EmuFramework's shader format: uniforms and vertex attributes
// renamed to the engine's equivalents.
in vec2 texUV;

out vec2 vTexUV;

void main()
{
	vTexUV = texUV;
	gl_Position = POS;
}
)glsl" },
{ "newpixie-accum-f", R"glsl(// newpixie CRT
// by Mattias Gustavsson
// adapted for slang by hunterk

/*
------------------------------------------------------------------------------
This software is available under 2 licenses - you may choose the one you like.
------------------------------------------------------------------------------
ALTERNATIVE A - MIT License
Copyright (c) 2016 Mattias Gustavsson
Permission is hereby granted, free of charge, to any person obtaining a copy of 
this software and associated documentation files (the "Software"), to deal in 
the Software without restriction, including without limitation the rights to 
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies 
of the Software, and to permit persons to whom the Software is furnished to do 
so, subject to the following conditions:
The above copyright notice and this permission notice shall be included in all 
copies or substantial portions of the Software.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR 
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, 
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE 
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER 
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, 
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE 
SOFTWARE.
------------------------------------------------------------------------------
ALTERNATIVE B - Public Domain (www.unlicense.org)
This is free and unencumbered software released into the public domain.
Anyone is free to copy, modify, publish, use, compile, sell, or distribute this 
software, either in source code form or as a compiled binary, for any purpose, 
commercial or non-commercial, and by any means.
In jurisdictions that recognize copyright laws, the author or authors of this 
software dedicate any and all copyright interest in the software to the public 
domain. We make this dedication for the benefit of the public at large and to 
the detriment of our heirs and successors. We intend this dedication to be an 
overt act of relinquishment in perpetuity of all present and future rights to 
this software under copyright law.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR 
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, 
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE 
AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN 
ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION 
WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
------------------------------------------------------------------------------
*/

// Ported to EmuFramework's shader format: pass 1 of 3 (PS_NewPixie_Accum).
// Runs at the source's own resolution; the operation is per pixel, so this
// gives the same result as the original's screen-sized buffer. FEEDBACK (this
// pass's output from the previous frame) replaces sAccTex: the engine's
// feedback double buffer does what the original's separate SaveBuffer copy
// pass did. acc_modulate is fixed at its default.

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform sampler2D FEEDBACK;

#define acc_modulate 0.65

void main()
{
	vec3 a = TEXTURE(FEEDBACK, texUVOut).rgb * acc_modulate;
	vec3 b = TEXTURE(TEX, texUVOut).rgb;
	FRAGCOLOR = vec4(max(a, b * 0.96), 1.0);
}
)glsl" },
{ "newpixie-blur-f", R"glsl(// newpixie CRT
// by Mattias Gustavsson
// adapted for slang by hunterk

/*
------------------------------------------------------------------------------
This software is available under 2 licenses - you may choose the one you like.
------------------------------------------------------------------------------
ALTERNATIVE A - MIT License
Copyright (c) 2016 Mattias Gustavsson
Permission is hereby granted, free of charge, to any person obtaining a copy of 
this software and associated documentation files (the "Software"), to deal in 
the Software without restriction, including without limitation the rights to 
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies 
of the Software, and to permit persons to whom the Software is furnished to do 
so, subject to the following conditions:
The above copyright notice and this permission notice shall be included in all 
copies or substantial portions of the Software.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR 
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, 
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE 
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER 
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, 
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE 
SOFTWARE.
------------------------------------------------------------------------------
ALTERNATIVE B - Public Domain (www.unlicense.org)
This is free and unencumbered software released into the public domain.
Anyone is free to copy, modify, publish, use, compile, sell, or distribute this 
software, either in source code form or as a compiled binary, for any purpose, 
commercial or non-commercial, and by any means.
In jurisdictions that recognize copyright laws, the author or authors of this 
software dedicate any and all copyright interest in the software to the public 
domain. We make this dedication for the benefit of the public at large and to 
the detriment of our heirs and successors. We intend this dedication to be an 
overt act of relinquishment in perpetuity of all present and future rights to 
this software under copyright law.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR 
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, 
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE 
AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN 
ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION 
WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
------------------------------------------------------------------------------
*/

// Ported to EmuFramework's shader format: pass 2 of 3 (PS_NewPixie_Blur), the
// diagonal 9-tap blur used for the ghosting. Renders at display resolution;
// TEX is pass 1's accumulated image at source resolution, sampled nearest, so
// stepping one screen pixel (1/targetPixels, ReShade::PixelSize) through it
// reads exactly what the original read from its screen-sized back buffer.
// blur_x and blur_y are fixed at their defaults.

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 targetPixels;

#define blur_x 1.0
#define blur_y 1.0

void main()
{
	vec2 blur = vec2(blur_x, blur_y) / targetPixels;
	vec2 uv = texUVOut;
	vec3 sum = TEXTURE(TEX, uv).rgb * 0.2270270270;
	sum += TEXTURE(TEX, uv - 4.0 * blur).rgb * 0.0162162162;
	sum += TEXTURE(TEX, uv - 3.0 * blur).rgb * 0.0540540541;
	sum += TEXTURE(TEX, uv - 2.0 * blur).rgb * 0.1216216216;
	sum += TEXTURE(TEX, uv - 1.0 * blur).rgb * 0.1945945946;
	sum += TEXTURE(TEX, uv + 1.0 * blur).rgb * 0.1945945946;
	sum += TEXTURE(TEX, uv + 2.0 * blur).rgb * 0.1216216216;
	sum += TEXTURE(TEX, uv + 3.0 * blur).rgb * 0.0540540541;
	sum += TEXTURE(TEX, uv + 4.0 * blur).rgb * 0.0162162162;
	FRAGCOLOR = vec4(sum, 1.0);
}
)glsl" },
{ "newpixie-f", R"glsl(// newpixie CRT
// by Mattias Gustavsson
// adapted for slang by hunterk

/*
------------------------------------------------------------------------------
This software is available under 2 licenses - you may choose the one you like.
------------------------------------------------------------------------------
ALTERNATIVE A - MIT License
Copyright (c) 2016 Mattias Gustavsson
Permission is hereby granted, free of charge, to any person obtaining a copy of 
this software and associated documentation files (the "Software"), to deal in 
the Software without restriction, including without limitation the rights to 
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies 
of the Software, and to permit persons to whom the Software is furnished to do 
so, subject to the following conditions:
The above copyright notice and this permission notice shall be included in all 
copies or substantial portions of the Software.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR 
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, 
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE 
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER 
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, 
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE 
SOFTWARE.
------------------------------------------------------------------------------
ALTERNATIVE B - Public Domain (www.unlicense.org)
This is free and unencumbered software released into the public domain.
Anyone is free to copy, modify, publish, use, compile, sell, or distribute this 
software, either in source code form or as a compiled binary, for any purpose, 
commercial or non-commercial, and by any means.
In jurisdictions that recognize copyright laws, the author or authors of this 
software dedicate any and all copyright interest in the software to the public 
domain. We make this dedication for the benefit of the public at large and to 
the detriment of our heirs and successors. We intend this dedication to be an 
overt act of relinquishment in perpetuity of all present and future rights to 
this software under copyright law.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR 
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, 
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE 
AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN 
ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION 
WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
------------------------------------------------------------------------------
*/

// Ported to EmuFramework's shader format: pass 3 of 3 (PS_NewPixie_Final).
// Renders at display resolution. TEX is the blurred image from pass 2
// (GaussianBlurSampler, linearly filtered); PASS0 is the accumulated image
// from pass 1, read where the original reads ReShade::BackBuffer.
// resolution (ReShade::ScreenSize) -> targetPixels, FCount -> frameCount,
// BufferViewportRatio -> 1. Options are fixed at their defaults (curvature 2.0,
// interference off, rolling scanlines on); USE_FRAME turns on use_frame, with
// the bezel crtframe.png read from IMAGE.
// Deviations:
// - The original reads a screen-sized back buffer with linear filtering; PASS0
//   is the source-sized image, nearest-sampled. accumSample() rebuilds what
//   the back buffer lookup returned (solid source pixels with a one screen
//   pixel linear step between them), so the small sub-pixel offsets of the
//   colour bleed still show as thin fringes.
// - The shadow mask and the per-line horizontal jitter use the pixel position
//   (gl_FragCoord in Mattias Gustavsson's original) instead of the ReShade
//   port's texcoord, which turned the mask into a fixed left-to-right
//   darkening.

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 targetPixels;
uniform sampler2D PASS0;
uniform vec2 pass0Pixels;
uniform float frameCount;
#ifdef USE_FRAME
uniform sampler2D IMAGE;
#endif

#define curvature 2.0
#define scanroll 1.0
#define resolution targetPixels

vec3 accumSample(vec2 uv)
{
	vec2 t = uv * pass0Pixels - 0.5;
	vec2 i = floor(t);
	vec2 w = clamp((t - i - 0.5) * (targetPixels / pass0Pixels) + 0.5, 0.0, 1.0);
	vec2 d = 1.0 / pass0Pixels;
	vec2 p = (i + 0.5) * d;
	vec3 c00 = TEXTURE(PASS0, p).rgb;
	vec3 c10 = TEXTURE(PASS0, p + vec2(d.x, 0.0)).rgb;
	vec3 c01 = TEXTURE(PASS0, p + vec2(0.0, d.y)).rgb;
	vec3 c11 = TEXTURE(PASS0, p + d).rgb;
	return mix(mix(c00, c10, w.x), mix(c01, c11, w.x), w.y);
}

vec2 tsampleUV(vec2 tc)
{
	tc = tc * vec2(1.025, 0.92) + vec2(-0.0125, 0.04);
	return vec2(tc.x, 1.0 - tc.y);
}

vec3 tsampleAccum(vec2 tc)
{
	return pow(abs(accumSample(tsampleUV(tc))), vec3(2.2)) * 1.25;
}

vec3 tsampleBlur(vec2 tc)
{
	return pow(abs(TEXTURE(TEX, tsampleUV(tc)).rgb), vec3(2.2)) * 1.25;
}

vec3 filmic(vec3 LinearColor)
{
	vec3 x = max(vec3(0.0), LinearColor - 0.004);
	return (x * (6.2 * x + 0.5)) / (x * (6.2 * x + 1.7) + 0.06);
}

vec2 curve(vec2 uv)
{
	uv = (uv - 0.5);
	uv *= vec2(0.925, 1.095);
	uv *= curvature;
	uv.x *= 1.0 + pow((abs(uv.y) / 4.0), 2.0);
	uv.y *= 1.0 + pow((abs(uv.x) / 3.0), 2.0);
	uv /= curvature;
	uv += 0.5;
	uv = uv * 0.92 + 0.04;
	return uv;
}

float rand(vec2 co) { return fract(sin(dot(co.xy, vec2(12.9898, 78.233))) * 43758.5453); }

void main()
{
	vec2 fragPos = texUVOut * targetPixels;
	vec2 uv = texUVOut;
	uv.y = 1.0 - texUVOut.y;
	/* Curve */
	vec2 curved_uv = mix(curve(uv), uv, 0.4);
	float scale = -0.101;
	vec2 scuv = curved_uv * (1.0 - scale) + scale / 2.0 + vec2(0.003, -0.001);

	/* Main color, Bleed */
	vec3 col;
	float x = sin(fragPos.y * 1.5) / resolution.x * 0.25;
	float time = mod(frameCount, 640.0);
	col.r = tsampleAccum(vec2(x + scuv.x + 0.0009, scuv.y + 0.0009)).x + 0.02;
	col.g = tsampleAccum(vec2(x + scuv.x + 0.0000, scuv.y - 0.0011)).y + 0.02;
	col.b = tsampleAccum(vec2(x + scuv.x - 0.0015, scuv.y + 0.0000)).z + 0.02;
	float i = clamp(col.r * 0.299 + col.g * 0.587 + col.b * 0.114, 0.0, 1.0);
	i = pow(1.0 - pow(i, 2.0), 1.0);
	i = (1.0 - i) * 0.85 + 0.15;

	/* Ghosting */
	float ghs = 0.15;
	vec3 r = tsampleBlur(vec2(x - 0.014 * 1.0, -0.027) * 0.85 + 0.007 * vec2(0.35 * sin(1.0 / 7.0 + 15.0 * curved_uv.y + 0.9 * time),
		0.35 * sin(2.0 / 7.0 + 10.0 * curved_uv.y + 1.37 * time)) + vec2(scuv.x + 0.001, scuv.y + 0.001)) * vec3(0.5, 0.25, 0.25);
	vec3 g = tsampleBlur(vec2(x - 0.019 * 1.0, -0.020) * 0.85 + 0.007 * vec2(0.35 * cos(1.0 / 9.0 + 15.0 * curved_uv.y + 0.5 * time),
		0.35 * sin(2.0 / 9.0 + 10.0 * curved_uv.y + 1.50 * time)) + vec2(scuv.x + 0.000, scuv.y - 0.002)) * vec3(0.25, 0.5, 0.25);
	vec3 b = tsampleBlur(vec2(x - 0.017 * 1.0, -0.003) * 0.85 + 0.007 * vec2(0.35 * sin(2.0 / 3.0 + 15.0 * curved_uv.y + 0.7 * time),
		0.35 * cos(2.0 / 3.0 + 10.0 * curved_uv.y + 1.63 * time)) + vec2(scuv.x - 0.002, scuv.y + 0.000)) * vec3(0.25, 0.25, 0.5);

	col += vec3(ghs * (1.0 - 0.299)) * pow(clamp(3.0 * r, 0.0, 1.0), vec3(2.0)) * i;
	col += vec3(ghs * (1.0 - 0.587)) * pow(clamp(3.0 * g, 0.0, 1.0), vec3(2.0)) * i;
	col += vec3(ghs * (1.0 - 0.114)) * pow(clamp(3.0 * b, 0.0, 1.0), vec3(2.0)) * i;

	/* Level adjustment (curves) */
	col *= vec3(0.95, 1.05, 0.95);
	col = clamp(col * 1.3 + 0.75 * col * col + 1.25 * col * col * col * col * col, 0.0, 10.0);

	/* Vignette */
	float vig = (0.1 + 1.0 * 16.0 * curved_uv.x * curved_uv.y * (1.0 - curved_uv.x) * (1.0 - curved_uv.y));
	vig = 1.3 * pow(max(vig, 0.0), 0.5);
	col *= vig;

	time *= scanroll;

	/* Scanlines */
	float scans = clamp(0.35 + 0.18 * sin(6.0 * time - curved_uv.y * resolution.y * 1.5), 0.0, 1.0);
	float s = pow(scans, 0.9);
	col = col * s;

	/* Vertical lines (shadow mask) */
	col *= 1.0 - 0.23 * (clamp((mod(fragPos.x, 3.0)) / 2.0, 0.0, 1.0));

	/* Tone map */
	col = filmic(col);

	/* Noise */
	vec2 seed = curved_uv * resolution.xy;
	col -= 0.015 * pow(vec3(rand(seed + time), rand(seed + time * 2.0), rand(seed + time * 3.0)), vec3(1.5));

	/* Flicker */
	col *= (1.0 - 0.004 * (sin(50.0 * time + curved_uv.y * 2.0) * 0.5 + 0.5));

#ifdef USE_FRAME
	/* Frame */
	uv = curved_uv;
	uv = vec2(uv.x, 1.0 - uv.y);
	vec4 f = TEXTURE(IMAGE, texUVOut);
	f.xyz = mix(f.xyz, vec3(0.5), 0.5);
	float fvig = clamp(-0.00 + 512.0 * uv.x * uv.y * (1.0 - uv.x) * (1.0 - uv.y), 0.2, 0.8);
	col = mix(max(col, 0.0), pow(abs(f.xyz), vec3(1.4)) * fvig, f.w * f.w);
#endif

	FRAGCOLOR = vec4(col, 1.0);
}
)glsl" },
{ "ntsc-adaptive-p0-f", R"glsl(// NTSC-Adaptive-Lite  -  Faster for 2-Phase games (only 15 taps!)
// based on Themaister's NTSC shader

// Ported to EmuFramework's shader format: pass 1 of 2 (PS_NTSC_ADAPTIVE_P0
// and its vertex shader). Renders at 4x the source width and 1x its height,
// as libretro's ntsc-adaptive does; pix_no is the position in this target
// (texUVOut * targetPixels, libretro's meaning; the ReShade port used the
// screen size) and OriginalSize is the source width. NTSC_QUALITY, set by the
// engine, is the preset as the original's Quality (quality - 1): 0.0 S-Video,
// 1.0 composite, 2.0 RF. Other options at their defaults: ntsc_fields off,
// ntsc_phase auto, ntsc_scale 1, saturation 1, brightness 1.
// Changes:
// - The merged second field uses mod(FrameCount, 2) and the first
//   mod(FrameCount + 1, 2), as in libretro; the ReShade port used FrameCount + 1
//   for both, which made the merge a no-op.
// - ntsc_artifacting_rainbow is 0, so the edge detection that only scaled it
//   (blend = hori * vert * rainbow) is always 0 and is left out.
// - pix_no.x is reduced modulo the carrier period before multiplying by
//   CHROMA_MOD_FREQ; same phase, but stays accurate on large targets.
// - The YIQ output is packed into RGBA8 (see below) instead of an RGBA16F target.

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;
uniform vec2 targetPixels;
uniform float frameCount;

#define PI 3.14159265
#define BRIGHTNESS 1.0
#define SATURATION 1.0
// Quality * 0.5 * (res + 1.0) with res = 1
#define ARTIFACTING NTSC_QUALITY
#define FRINGING NTSC_QUALITY

// Pass 1 stores YIQ, which runs outside [0,1], in an RGBA8 target: Y as 16
// bits over [Y_MIN, Y_MIN + Y_RANGE] (R high byte, G low byte), I in B and Q
// in A as 8 bits each, scaled to the worst case of the preset (found over the
// RGB cube and all carrier phases) with 0 on an exact code so grey stays
// grey. Decoding is linear in the stored channels, so pass 2's bilinear
// lookups still interpolate the signal itself.
#define Y_MIN -1.0
#define Y_RANGE 3.0
// S-Video: |I| <= 1.19, |Q| <= 1.05; composite: I in [-1.89, 1.53],
// Q in [-1.63, 1.46]; RF: I in [-2.59, 2.41], Q in [-2.39, 2.00]
#define I_MAX (NTSC_QUALITY < 0.5 ? 1.2 : (NTSC_QUALITY < 1.5 ? 1.9 : 2.6))
#define Q_MAX (NTSC_QUALITY < 0.5 ? 1.05 : (NTSC_QUALITY < 1.5 ? 1.65 : 2.4))

vec3 rgb2yiq(vec3 col)
{
	return vec3(dot(vec3(0.2989, 0.5870, 0.1140), col),
		dot(vec3(0.5959, -0.2744, -0.3216), col),
		dot(vec3(0.2115, -0.5229, 0.3114), col));
}

// Modulate, cross-talk (mix_mat), demodulate
vec3 ntscSignal(vec3 yiq, float mod_phase)
{
	float i_mod = cos(mod_phase);
	float q_mod = sin(mod_phase);
	yiq.yz *= vec2(i_mod, q_mod); // Modulate.
	yiq = vec3(BRIGHTNESS * yiq.x + FRINGING * yiq.y + FRINGING * yiq.z,
		ARTIFACTING * yiq.x + 2.0 * SATURATION * yiq.y,
		ARTIFACTING * yiq.x + 2.0 * SATURATION * yiq.z); // Cross-talk.
	yiq.yz *= vec2(i_mod, q_mod); // Demodulate.
	return yiq;
}

float chroma8(float v, float vMax)
{
	return clamp(floor(v * (127.0 / vMax) + 128.5), 0.0, 255.0) * (1.0 / 255.0);
}

void main()
{
	vec2 pix_no = texUVOut * targetPixels;
	float OriginalSize = srcPixels.x;
	float phase = (OriginalSize > 300.0) ? 2.0 : 3.0;
	float CHROMA_MOD_FREQ = (phase < 2.5) ? (4.0 * PI / 15.0) : (PI / 3.0);
	// 15 pixels are 2 carrier periods at 4pi/15, 6 pixels one at pi/3
	float carrier = mod(pix_no.x, (phase < 2.5) ? 15.0 : 6.0) * CHROMA_MOD_FREQ;
	float MERGE = (NTSC_QUALITY > 1.5 || phase < 2.5) ? 0.0 : 1.0;

	vec3 yiq = rgb2yiq(TEXTURE(TEX, texUVOut).rgb);

	float chroma_phase = (phase < 2.5) ? PI * (mod(pix_no.y, 2.0) + mod(frameCount + 1.0, 2.0)) :
		0.6667 * PI * (mod(pix_no.y, 3.0) + mod(frameCount + 1.0, 2.0));
	vec3 signal = ntscSignal(yiq, chroma_phase + carrier);
	if(MERGE > 0.5)
	{
		float chroma_phase2 = (phase < 2.5) ? PI * (mod(pix_no.y, 2.0) + mod(frameCount, 2.0)) :
			0.6667 * PI * (mod(pix_no.y, 3.0) + mod(frameCount, 2.0));
		signal = 0.5 * (signal + ntscSignal(yiq, chroma_phase2 + carrier));
	}

	float y16 = floor(clamp((signal.x - Y_MIN) / Y_RANGE, 0.0, 1.0) * 65535.0 + 0.5);
	float yHi = floor(y16 / 256.0);
	FRAGCOLOR = vec4(yHi, y16 - yHi * 256.0, 0.0, 0.0) * (1.0 / 255.0)
		+ vec4(0.0, 0.0, chroma8(signal.y, I_MAX), chroma8(signal.z, Q_MAX));
}
)glsl" },
{ "ntsc-adaptive-p1-f", R"glsl(// NTSC-Adaptive-Lite  -  Faster for 2-Phase games (only 15 taps!)
// based on Themaister's NTSC shader

// Ported to EmuFramework's shader format: pass 2 of 2 (PS_NTSC_ADAPTIVE_P1),
// the luma/chroma low-pass filters, at display resolution. TEX is pass 1's
// output (4x the source width), linearly filtered; one_x steps one of its
// pixels (srcPixels here is pass 1's size, the original's BufferWidth), and the
// 2/3-phase decision uses the source width (origPixels.x). NTSC_QUALITY is
// set by the engine; other options at their defaults (ntsc_phase auto,
// ntsc_scale 1, chroma_scale 1, linearize off). GLSL ES 1.00 has no constant
// arrays, so the filters are unrolled with their coefficients inline; the
// 3-phase path reads luma and chroma with one lookup since chroma_scale is 1
// there. Pass 1 packs YIQ into RGBA8; decodeYIQ() unpacks it.

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;
uniform vec2 origPixels;

#define ntsc_scale 1.0
#define chroma_scale 1.0

// Pass 1 stores YIQ, which runs outside [0,1], in an RGBA8 target: Y as 16
// bits over [Y_MIN, Y_MIN + Y_RANGE] (R high byte, G low byte), I in B and Q
// in A as 8 bits each, scaled to the worst case of the preset (found over the
// RGB cube and all carrier phases) with 0 on an exact code so grey stays
// grey. Decoding is linear in the stored channels, so pass 2's bilinear
// lookups still interpolate the signal itself.
#define Y_MIN -1.0
#define Y_RANGE 3.0
// S-Video: |I| <= 1.19, |Q| <= 1.05; composite: I in [-1.89, 1.53],
// Q in [-1.63, 1.46]; RF: I in [-2.59, 2.41], Q in [-2.39, 2.00]
#define I_MAX (NTSC_QUALITY < 0.5 ? 1.2 : (NTSC_QUALITY < 1.5 ? 1.9 : 2.6))
#define Q_MAX (NTSC_QUALITY < 0.5 ? 1.05 : (NTSC_QUALITY < 1.5 ? 1.65 : 2.4))

vec2 one_x;

vec3 decodeYIQ(vec4 c)
{
	return vec3(Y_MIN + Y_RANGE * (c.r * 256.0 + c.g) * (1.0 / 257.0),
		(c.b * 255.0 - 128.0) * (I_MAX / 127.0),
		(c.a * 255.0 - 128.0) * (Q_MAX / 127.0));
}

vec3 yiqAt(float offset)
{
	return decodeYIQ(TEXTURE(TEX, texUVOut + vec2(offset * one_x.x, 0.0)));
}

// Luma and chroma at their own spacing
vec3 fetch_offset(float offset)
{
	return vec3(yiqAt(offset).x,
		decodeYIQ(TEXTURE(TEX, texUVOut + vec2(offset * one_x.y, 0.0))).yz);
}

vec3 yiq2rgb(vec3 yiq)
{
	return vec3(dot(vec3(1.0, 0.956, 0.6210), yiq),
		dot(vec3(1.0, -0.2720, -0.6474), yiq),
		dot(vec3(1.0, -1.1060, 1.7046), yiq));
}

void main()
{
	float res = ntsc_scale;
	float OriginalSize = origPixels.x;
	vec3 signal = vec3(0.0);
	float phase = (OriginalSize > 300.0) ? 2.0 : 3.0;

	float chromaScale = phase > 2.5 ? min(chroma_scale, 2.2) : chroma_scale / 2.0;
	one_x = (1.0 / srcPixels.x / res) * vec2(1.0, 1.0 / chromaScale);

	if(phase < 2.5)
	{
		signal += (fetch_offset(-15.0) + fetch_offset(15.0)) * vec3(0.00134372867555492, 0.00406084767413046, 0.00406084767413046);
		signal += (fetch_offset(-14.0) + fetch_offset(14.0)) * vec3(0.00294231678339247, 0.00578573638571078, 0.00578573638571078);
		signal += (fetch_offset(-13.0) + fetch_offset(13.0)) * vec3(0.00399617683765551, 0.00804447474387669, 0.00804447474387669);
		signal += (fetch_offset(-12.0) + fetch_offset(12.0)) * vec3(0.00303632635732925, 0.0109152541019797, 0.0109152541019797);
		signal += (fetch_offset(-11.0) + fetch_offset(11.0)) * vec3(-0.00110556727614119, 0.0144533032717188, 0.0144533032717188);
		signal += (fetch_offset(-10.0) + fetch_offset(10.0)) * vec3(-0.00839970341605087, 0.0186765858322351, 0.0186765858322351);
		signal += (fetch_offset(-9.0) + fetch_offset(9.0)) * vec3(-0.0169515379999301, 0.0235518468184291, 0.0235518468184291);
		signal += (fetch_offset(-8.0) + fetch_offset(8.0)) * vec3(-0.0229874881474188, 0.0289834149989225, 0.0289834149989225);
		signal += (fetch_offset(-7.0) + fetch_offset(7.0)) * vec3(-0.0217113019865528, 0.034807373222651, 0.034807373222651);
		signal += (fetch_offset(-6.0) + fetch_offset(6.0)) * vec3(-0.00889151239892142, 0.0407934139180355, 0.0407934139180355);
		signal += (fetch_offset(-5.0) + fetch_offset(5.0)) * vec3(0.0173269874254282, 0.0466558344725586, 0.0466558344725586);
		signal += (fetch_offset(-4.0) + fetch_offset(4.0)) * vec3(0.0550969075027442, 0.0520737649339226, 0.0520737649339226);
		signal += (fetch_offset(-3.0) + fetch_offset(3.0)) * vec3(0.098655909675851, 0.0567190701585739, 0.0567190701585739);
		signal += (fetch_offset(-2.0) + fetch_offset(2.0)) * vec3(0.139487291941771, 0.0602887575746322, 0.0602887575746322);
		signal += (fetch_offset(-1.0) + fetch_offset(1.0)) * vec3(0.168591277052964, 0.0625375226221969, 0.0625375226221969);
		signal += yiqAt(0.0) * vec3(0.17914037794465, 0.0633055985408521, 0.0633055985408521);
	}
	else
	{
		signal += (yiqAt(-24.0) + yiqAt(24.0)) * vec3(-0.0000120203033684164, -0.000135741056915795, -0.000135741056915795);
		signal += (yiqAt(-23.0) + yiqAt(23.0)) * vec3(-0.0000221465589348544, -0.000568115749081878, -0.000568115749081878);
		signal += (yiqAt(-22.0) + yiqAt(22.0)) * vec3(-0.0000131553320142694, -0.00130605691082327, -0.00130605691082327);
		signal += (yiqAt(-21.0) + yiqAt(21.0)) * vec3(-0.0000120203033684164, -0.00231369942971182, -0.00231369942971182);
		signal += (yiqAt(-20.0) + yiqAt(20.0)) * vec3(-0.0000499802614018372, -0.00350569685928248, -0.00350569685928248);
		signal += (yiqAt(-19.0) + yiqAt(19.0)) * vec3(-0.000113942875690297, -0.00474731062446688, -0.00474731062446688);
		signal += (yiqAt(-18.0) + yiqAt(18.0)) * vec3(-0.000122153082899506, -0.00585980203774502, -0.00585980203774502);
		signal += (yiqAt(-17.0) + yiqAt(17.0)) * vec3(-5.61214e-06, -0.00663114046295865, -0.00663114046295865);
		signal += (yiqAt(-16.0) + yiqAt(16.0)) * vec3(0.000170520303591422, -0.00683148404964774, -0.00683148404964774);
		signal += (yiqAt(-15.0) + yiqAt(15.0)) * vec3(0.000237204986579451, -0.00623234997205773, -0.00623234997205773);
		signal += (yiqAt(-14.0) + yiqAt(14.0)) * vec3(0.000169644281482376, -0.00462792764511295, -0.00462792764511295);
		signal += (yiqAt(-13.0) + yiqAt(13.0)) * vec3(0.000285695210375719, -0.00185665431957684, -0.00185665431957684);
		signal += (yiqAt(-12.0) + yiqAt(12.0)) * vec3(0.000984598849305758, 0.00217899013894782, 0.00217899013894782);
		signal += (yiqAt(-11.0) + yiqAt(11.0)) * vec3(0.0020187339488074, 0.00749647783836479, 0.00749647783836479);
		signal += (yiqAt(-10.0) + yiqAt(10.0)) * vec3(0.00200232553469184, 0.0140227874371299, 0.0140227874371299);
		signal += (yiqAt(-9.0) + yiqAt(9.0)) * vec3(-0.000909904964181485, 0.021590863169257, 0.021590863169257);
		signal += (yiqAt(-8.0) + yiqAt(8.0)) * vec3(-0.00704925890919635, 0.0299437436530477, 0.0299437436530477);
		signal += (yiqAt(-7.0) + yiqAt(7.0)) * vec3(-0.0132231937269633, 0.0387464461271303, 0.0387464461271303);
		signal += (yiqAt(-6.0) + yiqAt(6.0)) * vec3(-0.0126072491817548, 0.0476049759842373, 0.0476049759842373);
		signal += (yiqAt(-5.0) + yiqAt(5.0)) * vec3(0.00246092210875218, 0.0560911497485196, 0.0560911497485196);
		signal += (yiqAt(-4.0) + yiqAt(4.0)) * vec3(0.0358691302651096, 0.0637713405314321, 0.0637713405314321);
		signal += (yiqAt(-3.0) + yiqAt(3.0)) * vec3(0.0840185734607569, 0.0702368383153846, 0.0702368383153846);
		signal += (yiqAt(-2.0) + yiqAt(2.0)) * vec3(0.135566921437963, 0.0751333078160781, 0.0751333078160781);
		signal += (yiqAt(-1.0) + yiqAt(1.0)) * vec3(0.175265691355518, 0.0781868487834974, 0.0781868487834974);
		signal += yiqAt(0.0) * vec3(0.190181351796957, 0.0792244191487085, 0.0792244191487085);
	}

	FRAGCOLOR = vec4(yiq2rgb(signal), 1.0);
}
)glsl" },
{ "pixel-grid-f", R"glsl(// SPDX-License-Identifier: GPL-3.0-or-later
// Pixel grid: nearest-neighbour pixels with a thin separator on the right and
// bottom edge of each one.
//
// Deliberately the quietest filter here -- no phosphor mask, no scanline, no
// colour shift. It only draws the pixel lattice, which keeps sprite work
// readable at large scales without pretending to be a CRT. The separator sits
// on two edges rather than all four so a run of lit pixels reads as a row of
// tiles instead of a set of isolated dots.
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

// How much light the separator still passes.
const float LINE_FLOOR = 0.72;
// Separator thickness as a fraction of a pixel (1/3 = one output pixel at 3x).
const float LINE_WIDTH = 0.34;

void main()
{
    vec2 cell = texUVOut * srcPixels;
    vec2 center = (floor(cell) + 0.5) / srcPixels;
    vec3 linear = pow(TEXTURE(TEX, center).rgb, vec3(2.2));

    // Separator occupies the last slice of the cell on each axis.
    vec2 within = fract(cell);
    float onLine = max(step(1.0 - LINE_WIDTH, within.x), step(1.0 - LINE_WIDTH, within.y));
    float line = mix(1.0, LINE_FLOOR, onLine);

    // Mean transmission over one cell, to undo the dimming.
    float clear = 1.0 - LINE_WIDTH;
    float meanLine = clear * clear + (1.0 - clear * clear) * LINE_FLOOR;

    linear *= line / meanLine;
    FRAGCOLOR = vec4(pow(clamp(linear, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
}
)glsl" },
{ "pixellate-f", R"glsl(//    Pixellate Shader
//    Copyright (c) 2011, 2012 Fes
//    Permission to use, copy, modify, and/or distribute this software for any
//    purpose with or without fee is hereby granted, provided that the above
//    copyright notice and this permission notice appear in all copies.
//    THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
//    WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
//    MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY
//    SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
//   WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
//    ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR
//    IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
//    (Fes gave their permission to have this shader distributed under this
//    licence in this forum post:
//        http://board.byuu.org/viewtopic.php?p=57295#p57295

// Taken from Dolphin's post-processing shaders (dolphinfx/pixel-art/PIXELLATE.glsl).
// Ported to EmuFramework's shader format: INTERPOLATE_IN_LINEAR_GAMMA fixed
// at its default (1), GetInvNativePixelSize() -> 1.0/srcPixels,
// GetWindowSize() (OutputSize) -> targetPixels, round(x) -> floor(x + 0.5)
// (GLSL ES 1.00 has no round()). Runs at display resolution: each screen
// pixel is the area-weighted average of the source pixels it covers, so
// non-integer scales stay sharp without uneven pixel widths.

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;
uniform vec2 targetPixels;

#define INTERPOLATE_IN_LINEAR_GAMMA 1

#if INTERPOLATE_IN_LINEAR_GAMMA
#define TO_LINEAR(c) pow(c, vec3(2.2))
#define FROM_LINEAR(c) pow(c, vec3(1.0 / 2.2))
#else
#define TO_LINEAR(c) (c)
#define FROM_LINEAR(c) (c)
#endif

void main()
{
   vec2 vTexCoord  = texUVOut;
   vec2 SourceSize = srcPixels;
   vec2 texelSize  = 1.0 / SourceSize.xy;
   vec2 OutputSize = targetPixels;

   vec2 range = vec2(abs(SourceSize.x / (OutputSize.x * SourceSize.x)), abs(SourceSize.y / (OutputSize.y * SourceSize.y)));
   range = range / 2.0 * 0.999;

   float left   = vTexCoord.x - range.x;
   float top    = vTexCoord.y + range.y;
   float right  = vTexCoord.x + range.x;
   float bottom = vTexCoord.y - range.y;

   vec3 topLeftColor     = TO_LINEAR(TEXTURE(TEX, (floor(vec2(left, top)     / texelSize) + vec2(0.5)) * texelSize).rgb);
   vec3 bottomRightColor = TO_LINEAR(TEXTURE(TEX, (floor(vec2(right, bottom) / texelSize) + vec2(0.5)) * texelSize).rgb);
   vec3 bottomLeftColor  = TO_LINEAR(TEXTURE(TEX, (floor(vec2(left, bottom)  / texelSize) + vec2(0.5)) * texelSize).rgb);
   vec3 topRightColor    = TO_LINEAR(TEXTURE(TEX, (floor(vec2(right, top)    / texelSize) + vec2(0.5)) * texelSize).rgb);

   vec2 border = clamp(floor(vTexCoord / texelSize + 0.5) * texelSize, vec2(left, bottom), vec2(right, top));

   float totalArea = 4.0 * range.x * range.y;

   vec3 averageColor;
   averageColor  = ((border.x - left)  * (top - border.y)    / totalArea) * topLeftColor;
   averageColor += ((right - border.x) * (border.y - bottom) / totalArea) * bottomRightColor;
   averageColor += ((border.x - left)  * (border.y - bottom) / totalArea) * bottomLeftColor;
   averageColor += ((right - border.x) * (top - border.y)    / totalArea) * topRightColor;

   FRAGCOLOR = vec4(FROM_LINEAR(averageColor), 1.0);
}
)glsl" },
{ "quilez-f", R"glsl(/* Quilez -- "improved texture interpolation"
 *
 * Fragment shader based on Iñigo Quilez's article
 * (https://iquilezles.org/articles/texture/): the fractional position inside
 * a texel goes through a quintic smoothstep before the bilinear lookup, so
 * pixels stay mostly solid with soft, narrow transitions. Taken from
 * libretro/common-shaders interpolation/shaders/quilez.cg via DraStic's
 * quilez.dsd.
 *
 * The original relies on a bilinear texture sampler. The effect input here is
 * point-sampled, so the bilinear lookup is done by hand from four texels.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

vec3 texelAt(vec2 pixel)
{
    return TEXTURE(TEX, (pixel + 0.5) / srcPixels).rgb;
}

void main()
{
    vec2 p = texUVOut * srcPixels + vec2(0.5);
    vec2 i = floor(p);
    vec2 f = p - i;
    f = f * f * f * (f * (f * 6.0 - vec2(15.0)) + vec2(10.0));
    // bilinear between the four texels around the smoothed position
    vec2 base = i - 1.0;
    vec3 top = mix(texelAt(base), texelAt(base + vec2(1.0, 0.0)), f.x);
    vec3 bottom = mix(texelAt(base + vec2(0.0, 1.0)), texelAt(base + vec2(1.0, 1.0)), f.x);
    FRAGCOLOR = vec4(mix(top, bottom, f.y), 1.0);
}
)glsl" },
{ "sabr-f", R"glsl(// SABR v3.0 Shader
// Joshua Street
// Portions of this algorithm were taken from Hyllian's 5xBR v3.7c
// shader.
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
// ------------------by Try791023 to Drastic-------NDS模擬器吧-------------------------------------------
// Ported to EmuFramework's shader format: uniforms and vertex attributes
// renamed to the engine's equivalents.
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif
const vec4 Ai  = vec4( 1.0, -1.0, -1.0,  1.0);
const vec4 B45 = vec4( 1.0,  1.0, -1.0, -1.0);
const vec4 C45 = vec4( 1.5,  0.5, -0.5,  0.5);
const vec4 B30 = vec4( 0.5,  2.0, -0.5, -2.0);
const vec4 C30 = vec4( 1.0,  1.0, -0.5,  0.0);
const vec4 B60 = vec4( 2.0,  0.5, -2.0, -0.5);
const vec4 C60 = vec4( 2.0,  0.0, -1.0,  0.5);

const vec4 M45 = vec4(0.4, 0.4, 0.4, 0.4);
const vec4 M30 = vec4(0.2, 0.4, 0.2, 0.4);
const vec4 M60 = M30.yxwz;
const vec4 Mshift = vec4(0.2, 0.2, 0.2, 0.2);

const float coef = 2.0;

const vec4 threshold = vec4(0.32, 0.32, 0.32, 0.32);

const vec3 lum = vec3(0.21, 0.72, 0.07);

vec4 _not_(vec4 A)
{
	return vec4(1.0) - A;
}
vec4 _and_(vec4 A, vec4 B)
{
	return A * B;
}
vec4 _or_(vec4 A, vec4 B)
{
	return max(A, B);
}
vec4 _ne_(vec4 A, vec4 B)
{
	return abs(sign(A - B));
}
vec4 _lte_(vec4 A, vec4 B)
{
	return step(A, B);
}
vec4 _gte_(vec4 A, vec4 B)
{
	return _lte_(B, A);
}
vec4 _lt_(vec4 A, vec4 B)
{
	return _not_(_gte_(A, B));
}

vec4 lum_to(vec3 v0, vec3 v1, vec3 v2, vec3 v3) {
	return vec4(dot(lum, v0), dot(lum, v1), dot(lum, v2), dot(lum, v3));
}

vec4 lum_df(vec4 A, vec4 B) {
	return abs(A - B);
}

vec4 lum_eq(vec4 A, vec4 B) {
	return _lt_(lum_df(A, B), threshold);
}

vec4 lum_wd(vec4 a, vec4 b, vec4 c, vec4 d, vec4 e, vec4 f, vec4 g, vec4 h) {
	return lum_df(a, b) + lum_df(a, c) + lum_df(d, e) + lum_df(d, f) + 4.0 * lum_df(g, h);
}

float c_df(vec3 c1, vec3 c2) {
	vec3 df = abs(c1 - c2);
	return df.r + df.g + df.b;
}

in vec2 vTexUV;
in vec4 vTexUV_1_2_3;
in vec4 vTexUV_5_10_15;
in vec4 vTexUV_16_17_18_7_8;
in vec4 vTexUV_9_14_19;
in vec4 vTexUV_11_12_13;
in vec4 vTexUV_16_17_18;
in vec4 vTexUV_5_10_151_22_23;
uniform vec2 srcPixels;

void main()
{

//	           掩模算法
//	+-----+-----+-----+-----+-----+
//	|     |  1  |  2  |  3  |     |
//	+-----+-----+-----+-----+-----+
//	|  5  |  6  |  7  |  8  |  9  |
//	+-----+-----+-----+-----+-----+
//	| 10  | 11  | 12  | 13  | 14  |
//	+-----+-----+-----+-----+-----+
//	| 15  | 16  | 17  | 18  | 19  |
//	+-----+-----+-----+-----+-----+
//	|     | 21  | 22  | 23  |     |
//	+-----+-----+-----+-----+-----+
//              掩模值

	vec3 P1  = TEXTURE(TEX, vTexUV_1_2_3.xw).rgb;
	vec3 P2  = TEXTURE(TEX, vTexUV_1_2_3.yw).rgb;
	vec3 P3  = TEXTURE(TEX, vTexUV_1_2_3.zw).rgb;
	
	vec3 P6  = TEXTURE(TEX, vTexUV_16_17_18_7_8.xw).rgb;
	vec3 P7  = TEXTURE(TEX, vTexUV_16_17_18_7_8.yw).rgb;
	vec3 P8  = TEXTURE(TEX, vTexUV_16_17_18_7_8.zw).rgb;
	
	vec3 P11 = TEXTURE(TEX, vTexUV_11_12_13.xw).rgb;
	vec3 P12 = TEXTURE(TEX, vTexUV_11_12_13.yw).rgb;
	vec3 P13 = TEXTURE(TEX, vTexUV_11_12_13.zw).rgb;
	
	vec3 P16 = TEXTURE(TEX, vTexUV_16_17_18.xw).rgb;
	vec3 P17 = TEXTURE(TEX, vTexUV_16_17_18.yw).rgb;
	vec3 P18 = TEXTURE(TEX, vTexUV_16_17_18.zw).rgb;
	
	vec3 P21 = TEXTURE(TEX, vTexUV_5_10_151_22_23.xw).rgb;
	vec3 P22 = TEXTURE(TEX, vTexUV_5_10_151_22_23.yw).rgb;
	vec3 P23 = TEXTURE(TEX, vTexUV_5_10_151_22_23.zw).rgb;
	
	vec3 P5  = TEXTURE(TEX, vTexUV_5_10_15.xy ).rgb;
	vec3 P10 = TEXTURE(TEX, vTexUV_5_10_15.xz ).rgb;
	vec3 P15 = TEXTURE(TEX, vTexUV_5_10_15.xw ).rgb;
	
	vec3 P9  = TEXTURE(TEX, vTexUV_9_14_19.xy  ).rgb;
	vec3 P14 = TEXTURE(TEX, vTexUV_9_14_19.xz  ).rgb;
	vec3 P19 = TEXTURE(TEX, vTexUV_9_14_19.xw  ).rgb;

	// 存儲每個點的亮度值
	vec4 p7  = lum_to(P7,  P11, P17, P13);
	vec4 p8  = lum_to(P8,  P6,  P16, P18);
	vec4 p11 = p7.yzwx;                      // P11, P17, P13, P7
	vec4 p12 = lum_to(P12, P12, P12, P12);
	vec4 p13 = p7.wxyz;                      // P13, P7,  P11, P17
	vec4 p14 = lum_to(P14, P2,  P10, P22);
	vec4 p16 = p8.zwxy;                      // P16, P18, P8,  P6
	vec4 p17 = p7.zwxy;                      // P11, P17, P13, P7
	vec4 p18 = p8.wxyz;                      // P18, P8,  P6,  P16
	vec4 p19 = lum_to(P19, P3,  P5,  P21);
	vec4 p22 = p14.wxyz;                     // P22, P14, P2,  P10
	vec4 p23 = lum_to(P23, P9,  P1,  P15);
	
	vec2 fp = fract(vTexUV * srcPixels);
	
	vec4 ma45 = smoothstep(C45 - M45, C45 + M45, Ai * fp.y + B45 * fp.x);
	vec4 ma30 = smoothstep(C30 - M30, C30 + M30, Ai * fp.y + B30 * fp.x);
	vec4 ma60 = smoothstep(C60 - M60, C60 + M60, Ai * fp.y + B60 * fp.x);
	vec4 marn = smoothstep(C45 - M45 + Mshift, C45 + M45 + Mshift, Ai * fp.y + B45 * fp.x);
	
	vec4 e45   = lum_wd(p12, p8, p16, p18, p22, p14, p17, p13);
	vec4 econt = lum_wd(p17, p11, p23, p13, p7, p19, p12, p18);
	vec4 e30   = lum_df(p13, p16);
	vec4 e60   = lum_df(p8, p17);
	
	vec4 r45 = _and_(
	    _and_(_ne_(p12, p13), _ne_(p12, p17)),
	    _or_(
			_or_(
			    _and_(_not_(lum_eq(p13, p7)), _not_(lum_eq(p13, p8))),
				_and_(_not_(lum_eq(p17, p11)), _not_(lum_eq(p17, p16)))),
			_or_(
				_and_(
				    lum_eq(p12, p18),
				    _or_(
				        _and_(_not_(lum_eq(p13, p14)), _not_(lum_eq(p13, p19))),
					    _and_(_not_(lum_eq(p17, p22)), _not_(lum_eq(p17, p23))))),
			    _or_(lum_eq(p12, p16), lum_eq(p12, p8)))));
	vec4 r30 = _and_(_ne_(p12, p16), _ne_(p11, p16));
	vec4 r60 = _and_(_ne_(p12, p8), _ne_(p7, p8));
	
	// 結合邊緣規則
	vec4 edr45 = _and_(_lt_(e45, econt), r45);
	vec4 edrrn = _lte_(e45, econt);
	vec4 edr30 = _and_(_lte_(e30, coef * e60), r30);
	vec4 edr60 = _and_(_lte_(e60, coef * e30), r60);
	// 完成插補規則
	vec4 final45 = _and_(_and_(_not_(edr30), _not_(edr60)), edr45);
	vec4 final30 = _and_(_and_(edr45, edr30), _not_(edr60));
	vec4 final60 = _and_(_and_(edr45, edr60), _not_(edr30));
	vec4 final36 = _and_(_and_(edr45, edr30), edr60);
	vec4 finalrn = _and_(_not_(edr45), edrrn);
	// 確定與混合每個角落的顏色
	vec4 px = step(lum_df(p12, p17), lum_df(p12, p13));
	// 通過合併最終規則的結果，相應確定混合量
	// 混合量在每個角落的規則
	vec4 mac = final36 * max(ma30, ma60) + final30 * ma30 + final60 * ma60 + final45 * ma45 + finalrn * marn;
	
	vec3 res1 = P12;
	res1 = mix(res1, mix(P13, P17, px.x), mac.x);
	res1 = mix(res1, mix(P7 , P13, px.y), mac.y);
	res1 = mix(res1, mix(P11, P7 , px.z), mac.z);
	res1 = mix(res1, mix(P17, P11, px.w), mac.w);
	
	vec3 res2 = P12;
	res2 = mix(res2, mix(P17, P11, px.w), mac.w);
	res2 = mix(res2, mix(P11, P7 , px.z), mac.z);
	res2 = mix(res2, mix(P7 , P13, px.y), mac.y);
	res2 = mix(res2, mix(P13, P17, px.x), mac.x);
	
	FRAGCOLOR = vec4(mix(res1, res2, step(c_df(P12, res1), c_df(P12, res2))), 1.0);
}
)glsl" },
{ "sabr-v", R"glsl(// SABR v3.0 Shader
// Joshua Street
// Portions of this algorithm were taken from Hyllian's 5xBR v3.7c
// shader.
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
// ------------------by Try791023 to Drastic-------NDS模擬器吧-------------------------------------------
// Ported to EmuFramework's shader format: uniforms and vertex attributes
// renamed to the engine's equivalents.
in vec2 texUV;
uniform vec2 srcTexelDelta;
out vec2 vTexUV;
out vec4 vTexUV_1_2_3;
out vec4 vTexUV_5_10_15;
out vec4 vTexUV_16_17_18_7_8;
out vec4 vTexUV_9_14_19;
out vec4 vTexUV_11_12_13;
out vec4 vTexUV_16_17_18;
out vec4 vTexUV_5_10_151_22_23;

void main()
{
	gl_Position = POS;
	vTexUV = texUV.xy;
	float x = srcTexelDelta.x;
	float y = srcTexelDelta.y;
	vTexUV_1_2_3           = texUV.xxxy + vec4(      -x, 0.0,   x, -2.0 * y);
	vTexUV_16_17_18_7_8    = texUV.xxxy + vec4(      -x, 0.0,   x,       -y);
	vTexUV_11_12_13        = texUV.xxxy + vec4(      -x, 0.0,   x,      0.0);
	vTexUV_16_17_18        = texUV.xxxy + vec4(      -x, 0.0,   x,        y);
	vTexUV_5_10_151_22_23  = texUV.xxxy + vec4(      -x, 0.0,   x,  2.0 * y);
	vTexUV_5_10_15         = texUV.xyyy + vec4(-2.0 * x,  -y, 0.0,        y);
	vTexUV_9_14_19         = texUV.xyyy + vec4( 2.0 * x,  -y, 0.0,        y);
}
)glsl" },
{ "scale2x-f", R"glsl(in lowp vec2 texUVOut[5];
in mediump vec2 texelPosOut;

void main()
{
	precision lowp float;

	vec4 E = TEXTURE(TEX, texUVOut[2]);
	vec4 D = TEXTURE(TEX, texUVOut[1]);
	vec4 F = TEXTURE(TEX, texUVOut[3]);
	vec4 H = TEXTURE(TEX, texUVOut[4]);
	vec4 B = TEXTURE(TEX, texUVOut[0]);
	vec2 subTexel = fract(texelPosOut);
	
	if(subTexel.y >= 0.5)
	{
		// adjust to E2 (swap B and H)
		vec4 tmp = B; B = H; H = tmp;
	}
	if(subTexel.x >= 0.5)
	{
		// adjust to E1 or E3 (swap D and F)
		vec4 tmp2 = F; F = D; D = tmp2;
	}

	if(D == B && B != H && D != F)
 		E = D;

	FRAGCOLOR = E;
}
)glsl" },
{ "scale2x-v", R"glsl(uniform vec2 srcTexelDelta;
uniform vec2 srcPixels;
in vec2 texUV;
out vec2 texUVOut[5];
out vec2 texelPosOut;

void main()
{
	vec2 offsetX = vec2(srcTexelDelta.x, 0.0);
	vec2 offsetY = vec2(0.0, srcTexelDelta.y);
	texUVOut[0] = texUV - offsetY;
	texUVOut[1] = texUV - offsetX;
	texUVOut[2] = texUV;
	texUVOut[3] = texUV + offsetX;
	texUVOut[4] = texUV + offsetY;
	texelPosOut = texUV * srcPixels;
	gl_Position = POS;
}
)glsl" },
{ "scanlines-abs-f", R"glsl(/*
    Scanlines Sine Absolute Value
    An ultra light scanline shader
    by RiskyJumps
	license: public domain
 *
 * The pattern comes from a mipmapped texture tile (tools/gen-filter-masks.py)
 * instead of being evaluated per screen pixel. A phone puts 3.6-4.8 screen
 * pixels on a source pixel; point-sampling a per-source-pixel pattern there
 * lands neighbouring cells at different phases and they come out visibly
 * different. Trilinear filtering averages the tile over each screen pixel's
 * footprint, as with the overlay LCD grid, so every cell looks the same.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;
// Pattern tile, one per source pixel, sampled with REPEAT and trilinear
// mipmaps; values are stored halved (tools/gen-filter-masks.py, MASK_SCALE)
uniform sampler2D IMAGE;
const float MASK_SCALE = 2.0;
// The GPU's own level of detail, as the overlay LCD grid is drawn: every
// cell comes out the same (a few levels apart at 4.8 screen pixels per
// cell). A negative bias would keep more contrast but brings the
// cell-to-cell beat back (-0.5 lets it reach a quarter of per-pixel
// sampling, -1.0 all of the plain area average's).
const float MASK_LOD_BIAS = 0.0;

void main()
{
    // |sin(pi * line)| * amp, amp 1.25: dark between lines, a little gain on them
    float lines = TEXTURE(IMAGE, texUVOut * srcPixels, MASK_LOD_BIAS).r * MASK_SCALE;
    FRAGCOLOR = vec4(TEXTURE(TEX, texUVOut).rgb * lines, 1.0);
}
)glsl" },
{ "scanlines-dolphin-f", R"glsl(// Scanlines
//
// Taken from Dolphin's post-processing shaders (dolphinfx/scanlines.glsl);
// the source file has no copyright header.
// Ported to EmuFramework's shader format: options fixed at their defaults
// (BRIGHTEN 1.1, DARKEN 0.5, THICKNESS 0.5, SPACING 0.25), GetFragCoord() ->
// texUVOut * targetPixels, Sample() -> TEXTURE(TEX, texUVOut), HLSL types ->
// GLSL. Runs at display resolution: with SPACING 0.25 every 4 screen rows are
// 2 brightened and 2 darkened (luma only).

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 targetPixels;

#define BRIGHTEN 1.1
#define DARKEN 0.5
#define THICKNESS 0.5
#define SPACING 0.25

vec3 RGBToYUV(vec3 rgb)
{
  return vec3(dot(rgb.rgb, vec3(0.299, 0.587, 0.114)),
              dot(rgb.rgb, vec3(-0.14713, -0.28886, 0.436)),
              dot(rgb.rgb, vec3(0.615, -0.51499, -0.10001)));
}

vec3 YUVToRGB(vec3 yuv)
{
  return vec3(dot(yuv, vec3(1.0, 0.0, 1.13983)),
              dot(yuv, vec3(1.0, -0.39465, -0.58060)),
              dot(yuv, vec3(1.0, 2.03211, 0.0)));
}

void main()
{
  vec2 pos = texUVOut * targetPixels;
  vec4 color = TEXTURE(TEX, texUVOut);
  vec3 yuv = RGBToYUV(color.rgb);

  float thickness = THICKNESS;
  float spacing = SPACING;
  yuv.r *= (fract(pos.y * spacing) > thickness) ? (1.0 - DARKEN) : BRIGHTEN;

  color.rgb = YUVToRGB(yuv);
  FRAGCOLOR = vec4(color.rgb, 1.0);
}
)glsl" },
{ "sharp-bilinear-f", R"glsl(// SPDX-License-Identifier: GPL-3.0-or-later
// Four-tap sharp bilinear resampling. Samples texel centers explicitly so
// interpolation does not depend on the source texture's nearest sampler.
//
// The ramp width is a compromise forced by the fixed 3x render target. At 3x
// the sample positions inside a texel are 1/6, 1/2 and 5/6, so a ramp of
// exactly 3 (one output pixel) quantises to weights 0 and 1 -- pure nearest,
// which is what PRESCALE3X already does. 2.0 keeps a two-pixel transition
// across a texel edge: crisper than the 1.5 this used to use, while still
// anti-aliasing the edge before the final scale to the screen.
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

const float RAMP = 2.0;

void main()
{
    vec2 pixel = texUVOut * srcPixels - 0.5;
    vec2 base = floor(pixel);
    vec2 weight = clamp((fract(pixel) - 0.5) * RAMP + 0.5, 0.0, 1.0);
    vec2 uv = (base + 0.5) / srcPixels;
    vec2 stepUV = 1.0 / srcPixels;
    vec4 top = mix(TEXTURE(TEX, uv), TEXTURE(TEX, uv + vec2(stepUV.x, 0.0)), weight.x);
    vec4 bottom = mix(TEXTURE(TEX, uv + vec2(0.0, stepUV.y)), TEXTURE(TEX, uv + stepUV), weight.x);
    FRAGCOLOR = mix(top, bottom, weight.y);
}
)glsl" },
{ "sharpen-f", R"glsl(// Simple sharpen
//
// Dolphin post-processing shader (simple-sharpen.glsl); the source file has
// no licence header.
// Ported to EmuFramework's shader format: GetInvResolution() ->
// 1.0/srcPixels, SampleLocation() -> TEXTURE(TEX, ...), saturate() ->
// clamp(). A 5-tap (cross) unsharp kernel: 5x centre minus the 4 edge
// neighbours. Runs at the source's resolution, so the kernel works on
// whole source pixels.

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

void main()
{
  vec2 uv = texUVOut;
  vec2 ts = 1.0 / srcPixels;

  vec4 sum = vec4(0.0, 0.0, 0.0, 0.0);
  sum += TEXTURE(TEX, uv + vec2(-1.0, 0.0) * ts) * -1.0;
  sum += TEXTURE(TEX, uv + vec2(0.0, -1.0) * ts) * -1.0;
  sum += TEXTURE(TEX, uv) * 5.0;
  sum += TEXTURE(TEX, uv + vec2(0.0, 1.0) * ts) * -1.0;
  sum += TEXTURE(TEX, uv + vec2(1.0, 0.0) * ts) * -1.0;

  FRAGCOLOR = vec4(clamp(sum.rgb, 0.0, 1.0), 1.0);
}
)glsl" },
{ "slot-mask-f", R"glsl(// SPDX-License-Identifier: GPL-3.0-or-later
// Slot mask: the staggered phosphor triads of a consumer CRT television.
//
// Same three-columns-per-source-pixel trick as the aperture grille, but every
// other source line shifts the triad by half a slot, which is what turns the
// straight stripes into the familiar brick pattern. A dark gap between the
// slots is added on the row boundary so the vertical structure reads too.
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

// See aperture-grille-f.txt: gentle enough that an LCD reads it as a tube
// rather than as coloured stripes.
const float MASK_FLOOR = 0.55;
// How dark the horizontal gap between two slots gets.
const float SLOT_GAP = 0.68;
const float NARROW = 0.40;
const float WIDE = 0.60;
const float SQRT_TWO_PI = 2.5066283;

// Distance from a (possibly fractional) column to a phosphor, wrapping around
// the triad. Without the wrap a column staggered to 2.5 is 2.5 away from the
// red phosphor and so never lights it, which leaves the picture short of red.
float phosphorDistance(float column, float index)
{
    float d = abs(column - index);
    return min(d, 3.0 - d);
}

void main()
{
    vec3 linear = pow(TEXTURE(TEX, texUVOut).rgb, vec3(2.2));
    float lum = dot(linear, vec3(0.2126, 0.7152, 0.0722));

    // Stagger alternate source lines by half a triad.
    float line = floor(texUVOut.y * srcPixels.y);
    float stagger = mod(line, 2.0) * 1.5;
    // Triad pitch follows the display, like a real mask; the stagger still
    // follows the emulated scanlines, which is what makes it a slot mask.
    float column = mod(floor(gl_FragCoord.x) + stagger, 3.0);
    vec3 mask = vec3(MASK_FLOOR);
    mask.r += (1.0 - MASK_FLOOR) * (1.0 - min(phosphorDistance(column, 0.0), 1.0));
    mask.g += (1.0 - MASK_FLOOR) * (1.0 - min(phosphorDistance(column, 1.0), 1.0));
    mask.b += (1.0 - MASK_FLOOR) * (1.0 - min(phosphorDistance(column, 2.0), 1.0));
    const float maskAverage = (1.0 + 2.0 * MASK_FLOOR) / 3.0;

    // Dark gap on the seam between two slots, one output pixel tall.
    float withinLine = fract(texUVOut.y * srcPixels.y);
    float seam = min(withinLine, 1.0 - withinLine) * 3.0;
    float gap = mix(SLOT_GAP, 1.0, clamp(seam, 0.0, 1.0));

    float offset = withinLine - 0.5;
    float width = mix(NARROW, WIDE, lum);
    float beam = exp(-(offset * offset) / (2.0 * width * width));
    float area = min(width * SQRT_TWO_PI, 1.0);

    linear *= mask / maskAverage * (beam / area) * gap;
    FRAGCOLOR = vec4(pow(clamp(linear, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
}
)glsl" },
{ "super-xbr-jinc2-f", R"glsl(/*
  *******  Super XBR Shader  *******
   
  Copyright (c) 2015-2024 Hyllian - sergiogdb@gmail.com

  Permission is hereby granted, free of charge, to any person obtaining a copy
  of this software and associated documentation files (the "Software"), to deal
  in the Software without restriction, including without limitation the rights
  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
  copies of the Software, and to permit persons to whom the Software is
  furnished to do so, subject to the following conditions:

  The above copyright notice and this permission notice shall be included in
  all copies or substantial portions of the Software.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
  THE SOFTWARE.

*/

// Ported to EmuFramework's shader format. The ReShade version runs every pass
// at screen size and addresses native pixels through
// NormalizedNativePixelSize; this one uses the libretro layout instead:
//   pass 1 (super-xbr-p0) at the source size, pass 2 (super-xbr-p1) at 2x,
//   pass 3 (super-xbr-p2) at 2x, pass 4 (super-xbr-jinc2) at display size.
// Each pass therefore works on its own input's pixels, and every lookup is
// made at a texel centre (the inputs are nearest-sampled). The BackBufferY
// pass is dropped: luma is computed from the source where it's needed, and
// the xBR passes carry it in alpha as the original does. Options are fixed at
// their defaults; float4x3/float4x4 products are written out as sums.
//
// This file: PS_Jinc2 at display size; TEX is pass 3's 2x output, ps = one
// of its pixels.

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

#define JINC2_WINDOW_SINC 0.5
#define JINC2_SINC 0.88
#define JINC2_AR_STRENGTH 0.5

#define halfpi  1.5707963267948966192313216916398
#define pi    3.1415926535897932384626433832795
#define wa    (JINC2_WINDOW_SINC*pi)
#define wb    (JINC2_SINC*pi)

// Calculates the distance between two points
float dst(vec2 pt1, vec2 pt2)
{
    vec2 v = pt2 - pt1;
    return sqrt(dot(v,v));
}

float resampler(float x)
{
    return (x==0.0) ?  (wa*wb)  :  sin(x*wa)*sin(x*wb)/(x*x);
}

vec3 min4(vec3 a, vec3 b, vec3 c, vec3 d)
{
    return min(a, min(b, min(c, d)));
}

vec3 max4(vec3 a, vec3 b, vec3 c, vec3 d)
{
    return max(a, max(b, max(c, d)));
}

void main()
{
    vec2 ps = 1.0 / srcPixels;

    vec3 color;

    vec2 pc = texUVOut * srcPixels;

    vec2 tc = (floor(pc-vec2(0.5,0.5))+vec2(0.5,0.5));

    float w00 = resampler(dst(pc, tc + vec2(-1.0, -1.0)));
    float w10 = resampler(dst(pc, tc + vec2(0.0, -1.0)));
    float w20 = resampler(dst(pc, tc + vec2(1.0, -1.0)));
    float w30 = resampler(dst(pc, tc + vec2(2.0, -1.0)));
    float w01 = resampler(dst(pc, tc + vec2(-1.0, 0.0)));
    float w11 = resampler(dst(pc, tc + vec2(0.0, 0.0)));
    float w21 = resampler(dst(pc, tc + vec2(1.0, 0.0)));
    float w31 = resampler(dst(pc, tc + vec2(2.0, 0.0)));
    float w02 = resampler(dst(pc, tc + vec2(-1.0, 1.0)));
    float w12 = resampler(dst(pc, tc + vec2(0.0, 1.0)));
    float w22 = resampler(dst(pc, tc + vec2(1.0, 1.0)));
    float w32 = resampler(dst(pc, tc + vec2(2.0, 1.0)));
    float w03 = resampler(dst(pc, tc + vec2(-1.0, 2.0)));
    float w13 = resampler(dst(pc, tc + vec2(0.0, 2.0)));
    float w23 = resampler(dst(pc, tc + vec2(1.0, 2.0)));
    float w33 = resampler(dst(pc, tc + vec2(2.0, 2.0)));

    // reading the texels

    vec3 c00 = TEXTURE(TEX, (tc + vec2(-1.0, -1.0)) * ps).rgb;
    vec3 c10 = TEXTURE(TEX, (tc + vec2(0.0, -1.0)) * ps).rgb;
    vec3 c20 = TEXTURE(TEX, (tc + vec2(1.0, -1.0)) * ps).rgb;
    vec3 c30 = TEXTURE(TEX, (tc + vec2(2.0, -1.0)) * ps).rgb;
    vec3 c01 = TEXTURE(TEX, (tc + vec2(-1.0, 0.0)) * ps).rgb;
    vec3 c11 = TEXTURE(TEX, (tc + vec2(0.0, 0.0)) * ps).rgb;
    vec3 c21 = TEXTURE(TEX, (tc + vec2(1.0, 0.0)) * ps).rgb;
    vec3 c31 = TEXTURE(TEX, (tc + vec2(2.0, 0.0)) * ps).rgb;
    vec3 c02 = TEXTURE(TEX, (tc + vec2(-1.0, 1.0)) * ps).rgb;
    vec3 c12 = TEXTURE(TEX, (tc + vec2(0.0, 1.0)) * ps).rgb;
    vec3 c22 = TEXTURE(TEX, (tc + vec2(1.0, 1.0)) * ps).rgb;
    vec3 c32 = TEXTURE(TEX, (tc + vec2(2.0, 1.0)) * ps).rgb;
    vec3 c03 = TEXTURE(TEX, (tc + vec2(-1.0, 2.0)) * ps).rgb;
    vec3 c13 = TEXTURE(TEX, (tc + vec2(0.0, 2.0)) * ps).rgb;
    vec3 c23 = TEXTURE(TEX, (tc + vec2(1.0, 2.0)) * ps).rgb;
    vec3 c33 = TEXTURE(TEX, (tc + vec2(2.0, 2.0)) * ps).rgb;

    color  = w00*c00 + w10*c10 + w20*c20 + w30*c30;
    color += w01*c01 + w11*c11 + w21*c21 + w31*c31;
    color += w02*c02 + w12*c12 + w22*c22 + w32*c32;
    color += w03*c03 + w13*c13 + w23*c23 + w33*c33;
    float wsum = w00 + w10 + w20 + w30
        + w01 + w11 + w21 + w31
        + w02 + w12 + w22 + w32
        + w03 + w13 + w23 + w33;
    color = color/wsum;

    // Anti-ringing
    //  Get min/max samples
    vec3 min_sample = min4(c11, c21, c12, c22);
    vec3 max_sample = max4(c11, c21, c12, c22);

    vec3 aux = color;

    color = clamp(color, min_sample, max_sample);
    color = mix(aux, color, JINC2_AR_STRENGTH);

    FRAGCOLOR = vec4(color, 1.0);
}
)glsl" },
{ "super-xbr-p0-f", R"glsl(/*
  *******  Super XBR Shader  *******
   
  Copyright (c) 2015-2024 Hyllian - sergiogdb@gmail.com

  Permission is hereby granted, free of charge, to any person obtaining a copy
  of this software and associated documentation files (the "Software"), to deal
  in the Software without restriction, including without limitation the rights
  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
  copies of the Software, and to permit persons to whom the Software is
  furnished to do so, subject to the following conditions:

  The above copyright notice and this permission notice shall be included in
  all copies or substantial portions of the Software.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
  THE SOFTWARE.

*/

// Ported to EmuFramework's shader format. The ReShade version runs every pass
// at screen size and addresses native pixels through
// NormalizedNativePixelSize; this one uses the libretro layout instead:
//   pass 1 (super-xbr-p0) at the source size, pass 2 (super-xbr-p1) at 2x,
//   pass 3 (super-xbr-p2) at 2x, pass 4 (super-xbr-jinc2) at display size.
// Each pass therefore works on its own input's pixels, and every lookup is
// made at a texel centre (the inputs are nearest-sampled). The BackBufferY
// pass is dropped: luma is computed from the source where it's needed, and
// the xBR passes carry it in alpha as the original does. Options are fixed at
// their defaults; float4x3/float4x4 products are written out as sums.
//
// This file: PS_Super_xBR_P0, once per source pixel; TEX is the source.
// Output: the diagonal sample between this pixel and the one down-right,
// luma in alpha.

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

#define XBR_EDGE_STR_P0 5.0
#define XBR_WEIGHT 1.0

#define weight1 (XBR_WEIGHT*1.29633/10.0)
#define weight2 (XBR_WEIGHT*1.75068/10.0/2.0)
#define limits  (XBR_EDGE_STR_P0+0.000001)

// The weight set of this pass (wp0 in the original)
#define WP0 2.0
#define WP1 1.0
#define WP2 -1.0
#define WP3 4.0
#define WP4 -1.0
#define WP5 1.0

const vec3 Y = vec3(.2126, .7152, .0722);

float luma(vec3 color)
{
    return dot(color, Y);
}

float df(float A, float B)
{
    return abs(A-B);
}

/*
                             P1
     |P0|B |C |P1|         C     F4          |a0|b1|c2|d3|
     |D |E |F |F4|      B     F     I4       |b0|c1|d2|e3|   |e1|i1|i2|e2|
     |G |H |I |I4|   P0    E  A  I     P3    |c0|d1|e2|f3|   |e3|i3|i4|e4|
     |P2|H5|I5|P3|      D     H     I5       |d0|e1|f2|g3|
                          G     H5
                             P2
*/

float d_wd(float b0, float b1, float c0, float c1, float c2, float d0, float d1, float d2, float d3, float e1, float e2, float e3, float f2, float f3)
{
    return (WP0*(df(c1,c2) + df(c1,c0) + df(e2,e1) + df(e2,e3)) + WP1*(df(d2,d3) + df(d0,d1)) + WP2*(df(d1,d3) + df(d0,d2)) + WP3*df(d1,d2) + WP4*(df(c0,c2) + df(e1,e3)) + WP5*(df(b0,b1) + df(f2,f3)));
}

float hv_wd(float i1, float i2, float i3, float i4, float e1, float e2, float e3, float e4)
{
    return ( WP3*(df(i1,i2)+df(i3,i4)) + WP0*(df(i1,e1)+df(i2,e2)+df(i3,e3)+df(i4,e4)) + WP2*(df(i1,e2)+df(i3,e4)+df(e1,i2)+df(e3,i4)));
}

vec3 min4(vec3 a, vec3 b, vec3 c, vec3 d)
{
    return min(a, min(b, min(c, d)));
}

vec3 max4(vec3 a, vec3 b, vec3 c, vec3 d)
{
    return max(a, max(b, max(c, d)));
}

vec3 super_xbr(vec4 P0, vec4 B, vec4 C, vec4 P1, vec4 D, vec4 E, vec4 F, vec4 F4, vec4 G, vec4 H, vec4 I, vec4 I4, vec4 P2, vec4 H5, vec4 I5, vec4 P3)
{
    float b  =  B.a; float  c =  C.a; float  d =  D.a; float  e =  E.a;
    float f  =  F.a; float  g =  G.a; float  h =  H.a; float  i =  I.a;
    float i4 = I4.a; float p0 = P0.a; float i5 = I5.a; float p1 = P1.a;
    float h5 = H5.a; float p2 = P2.a; float f4 = F4.a; float p3 = P3.a;

    /* Calc edgeness in diagonal directions. */
    float d_edge  = (d_wd( d, b, g, e, c, p2, h, f, p1, h5, i, f4, i5, i4 ) - d_wd( c, f4, b, f, i4, p0, e, i, p3, d, h, i5, g, h5 ));

    /* Calc edgeness in horizontal/vertical directions. */
    float hv_edge = (hv_wd(f, i, e, h, c, i5, b, h5) - hv_wd(e, f, h, i, d, f4, g, i4));

    float edge_strength = smoothstep(0.0, limits, abs(d_edge));

    /* Filter weights. Two taps only. */
    vec4 w1 = vec4(-weight1, weight1+0.50, weight1+0.50, -weight1);
    vec4 w2 = vec4(-weight2, weight2+0.25, weight2+0.25, -weight2);
    vec3 c3 = w2.x*(D.rgb+G.rgb) + w2.y*(E.rgb+H.rgb) + w2.z*(F.rgb+I.rgb) + w2.w*(F4.rgb+I4.rgb);
    vec3 c4 = w2.x*(C.rgb+B.rgb) + w2.y*(F.rgb+E.rgb) + w2.z*(I.rgb+H.rgb) + w2.w*(I5.rgb+H5.rgb);

    /* Filtering and normalization in four direction generating four colors. */
    vec3 c1 = w1.x*P2.rgb + w1.y*H.rgb + w1.z*F.rgb + w1.w*P1.rgb;
    vec3 c2 = w1.x*P0.rgb + w1.y*E.rgb + w1.z*I.rgb + w1.w*P3.rgb;

    /* Smoothly blends the two strongest directions (one in diagonal and the other in vert/horiz direction). */
    vec3 color =  mix(mix(c1, c2, step(0.0, d_edge)), mix(c3, c4, step(0.0, hv_edge)), 1. - edge_strength);

    /* Anti-ringing code. */
    vec3 min_sample = min4( E.rgb, F.rgb, H.rgb, I.rgb );
    vec3 max_sample = max4( E.rgb, F.rgb, H.rgb, I.rgb );
    color = clamp(color, min_sample, max_sample);

    return color;
}

vec4 sampleY(vec2 ps, float x, float y)
{
    vec3 color = TEXTURE(TEX, texUVOut + ps*vec2(x, y)).rgb;
    return vec4(color, luma(color));
}

void main()
{
    vec2 ps = 1.0 / srcPixels;

    vec4 P0 = sampleY(ps, -1.0, -1.0);
    vec4  B = sampleY(ps,  0.0, -1.0);
    vec4  C = sampleY(ps,  1.0, -1.0);
    vec4 P1 = sampleY(ps,  2.0, -1.0);

    vec4  D = sampleY(ps, -1.0,  0.0);
    vec4  E = sampleY(ps,  0.0,  0.0);
    vec4  F = sampleY(ps,  1.0,  0.0);
    vec4 F4 = sampleY(ps,  2.0,  0.0);

    vec4  G = sampleY(ps, -1.0,  1.0);
    vec4  H = sampleY(ps,  0.0,  1.0);
    vec4  I = sampleY(ps,  1.0,  1.0);
    vec4 I4 = sampleY(ps,  2.0,  1.0);

    vec4 P2 = sampleY(ps, -1.0,  2.0);
    vec4 H5 = sampleY(ps,  0.0,  2.0);
    vec4 I5 = sampleY(ps,  1.0,  2.0);
    vec4 P3 = sampleY(ps,  2.0,  2.0);

    vec3 color = super_xbr(P0,  B,  C, P1,  D,  E,  F, F4,  G,  H,  I, I4, P2, H5, I5, P3);

    FRAGCOLOR = vec4(color, luma(color));
}
)glsl" },
{ "super-xbr-p1-f", R"glsl(/*
  *******  Super XBR Shader  *******
   
  Copyright (c) 2015-2024 Hyllian - sergiogdb@gmail.com

  Permission is hereby granted, free of charge, to any person obtaining a copy
  of this software and associated documentation files (the "Software"), to deal
  in the Software without restriction, including without limitation the rights
  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
  copies of the Software, and to permit persons to whom the Software is
  furnished to do so, subject to the following conditions:

  The above copyright notice and this permission notice shall be included in
  all copies or substantial portions of the Software.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
  THE SOFTWARE.

*/

// Ported to EmuFramework's shader format. The ReShade version runs every pass
// at screen size and addresses native pixels through
// NormalizedNativePixelSize; this one uses the libretro layout instead:
//   pass 1 (super-xbr-p0) at the source size, pass 2 (super-xbr-p1) at 2x,
//   pass 3 (super-xbr-p2) at 2x, pass 4 (super-xbr-jinc2) at display size.
// Each pass therefore works on its own input's pixels, and every lookup is
// made at a texel centre (the inputs are nearest-sampled). The BackBufferY
// pass is dropped: luma is computed from the source where it's needed, and
// the xBR passes carry it in alpha as the original does. Options are fixed at
// their defaults; float4x3/float4x4 products are written out as sums.
//
// This file: PS_Super_xBR_P1 at 2x. Each output pixel is one quadrant of a
// source pixel: top-left is the source pixel itself (ORIG), bottom-right the
// diagonal sample pass 1 computed for it (TEX, source-sized), and the other
// two are interpolated here from both. Offsets are counted in 2x pixels (half
// a source pixel, the original's 0.5*ps) and each lookup goes to the centre
// of the source-sized texel that 2x position falls in.

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;
uniform vec2 targetPixels;
uniform sampler2D ORIG;
uniform vec2 origPixels;

#define XBR_EDGE_STR_P0 5.0
#define XBR_WEIGHT 1.0

#define weight1 (XBR_WEIGHT*1.29633/10.0)
#define weight2 (XBR_WEIGHT*1.75068/10.0/2.0)
#define limits  (XBR_EDGE_STR_P0+0.000001)

// The weight set of this pass (wp1 in the original)
#define WP0 1.0
#define WP1 0.0
#define WP2 0.0
#define WP3 0.0
#define WP4 0.0
#define WP5 0.0

const vec3 Y = vec3(.2126, .7152, .0722);

float luma(vec3 color)
{
    return dot(color, Y);
}

float df(float A, float B)
{
    return abs(A-B);
}

/*
                             P1
     |P0|B |C |P1|         C     F4          |a0|b1|c2|d3|
     |D |E |F |F4|      B     F     I4       |b0|c1|d2|e3|   |e1|i1|i2|e2|
     |G |H |I |I4|   P0    E  A  I     P3    |c0|d1|e2|f3|   |e3|i3|i4|e4|
     |P2|H5|I5|P3|      D     H     I5       |d0|e1|f2|g3|
                          G     H5
                             P2
*/

float d_wd(float b0, float b1, float c0, float c1, float c2, float d0, float d1, float d2, float d3, float e1, float e2, float e3, float f2, float f3)
{
    return (WP0*(df(c1,c2) + df(c1,c0) + df(e2,e1) + df(e2,e3)) + WP1*(df(d2,d3) + df(d0,d1)) + WP2*(df(d1,d3) + df(d0,d2)) + WP3*df(d1,d2) + WP4*(df(c0,c2) + df(e1,e3)) + WP5*(df(b0,b1) + df(f2,f3)));
}

float hv_wd(float i1, float i2, float i3, float i4, float e1, float e2, float e3, float e4)
{
    return ( WP3*(df(i1,i2)+df(i3,i4)) + WP0*(df(i1,e1)+df(i2,e2)+df(i3,e3)+df(i4,e4)) + WP2*(df(i1,e2)+df(i3,e4)+df(e1,i2)+df(e3,i4)));
}

vec3 min4(vec3 a, vec3 b, vec3 c, vec3 d)
{
    return min(a, min(b, min(c, d)));
}

vec3 max4(vec3 a, vec3 b, vec3 c, vec3 d)
{
    return max(a, max(b, max(c, d)));
}

vec3 super_xbr(vec4 P0, vec4 B, vec4 C, vec4 P1, vec4 D, vec4 E, vec4 F, vec4 F4, vec4 G, vec4 H, vec4 I, vec4 I4, vec4 P2, vec4 H5, vec4 I5, vec4 P3)
{
    float b  =  B.a; float  c =  C.a; float  d =  D.a; float  e =  E.a;
    float f  =  F.a; float  g =  G.a; float  h =  H.a; float  i =  I.a;
    float i4 = I4.a; float p0 = P0.a; float i5 = I5.a; float p1 = P1.a;
    float h5 = H5.a; float p2 = P2.a; float f4 = F4.a; float p3 = P3.a;

    /* Calc edgeness in diagonal directions. */
    float d_edge  = (d_wd( d, b, g, e, c, p2, h, f, p1, h5, i, f4, i5, i4 ) - d_wd( c, f4, b, f, i4, p0, e, i, p3, d, h, i5, g, h5 ));

    /* Calc edgeness in horizontal/vertical directions. */
    float hv_edge = (hv_wd(f, i, e, h, c, i5, b, h5) - hv_wd(e, f, h, i, d, f4, g, i4));

    float edge_strength = smoothstep(0.0, limits, abs(d_edge));

    /* Filter weights. Two taps only. */
    vec4 w1 = vec4(-weight1, weight1+0.50, weight1+0.50, -weight1);
    vec4 w2 = vec4(-weight2, weight2+0.25, weight2+0.25, -weight2);
    vec3 c3 = w2.x*(D.rgb+G.rgb) + w2.y*(E.rgb+H.rgb) + w2.z*(F.rgb+I.rgb) + w2.w*(F4.rgb+I4.rgb);
    vec3 c4 = w2.x*(C.rgb+B.rgb) + w2.y*(F.rgb+E.rgb) + w2.z*(I.rgb+H.rgb) + w2.w*(I5.rgb+H5.rgb);

    /* Filtering and normalization in four direction generating four colors. */
    vec3 c1 = w1.x*P2.rgb + w1.y*H.rgb + w1.z*F.rgb + w1.w*P1.rgb;
    vec3 c2 = w1.x*P0.rgb + w1.y*E.rgb + w1.z*I.rgb + w1.w*P3.rgb;

    /* Smoothly blends the two strongest directions (one in diagonal and the other in vert/horiz direction). */
    vec3 color =  mix(mix(c1, c2, step(0.0, d_edge)), mix(c3, c4, step(0.0, hv_edge)), 1. - edge_strength);

    /* Anti-ringing code. */
    vec3 min_sample = min4( E.rgb, F.rgb, H.rgb, I.rgb );
    vec3 max_sample = max4( E.rgb, F.rgb, H.rgb, I.rgb );
    color = clamp(color, min_sample, max_sample);

    return color;
}

// The source pixel at 2x position p, with its luma (the BackBufferY lookups)
vec4 orig2x(vec2 p)
{
    vec3 color = TEXTURE(ORIG, (floor(p*0.5) + 0.5) / origPixels).rgb;
    return vec4(color, luma(color));
}

// Pass 1's diagonal sample for the source pixel at 2x position p
vec4 p0At2x(vec2 p)
{
    return TEXTURE(TEX, (floor(p*0.5) + 0.5) / srcPixels);
}

void main()
{
    vec2 pos = floor(texUVOut * targetPixels);

    //Skip pixels on wrong grid
    vec2 fp  = fract(texUVOut * origPixels);
    vec2 dir = fp - vec2(0.5,0.5);

    if ((dir.x*dir.y)>0.0)
    {
        FRAGCOLOR = (dir.x > 0.0) ? p0At2x(pos) : orig2x(pos);
    }
    else
    {
        vec2 g1 = (fp.x>0.5) ? vec2(1.0, 0.0) : vec2(0.0, 1.0);
        vec2 g2 = (fp.x>0.5) ? vec2(0.0, 1.0) : vec2(1.0, 0.0);

        vec4 P0 = orig2x(pos -3.0*g1        );
        vec4 P1 = p0At2x(pos         -3.0*g2);
        vec4 P2 = p0At2x(pos         +3.0*g2);
        vec4 P3 = orig2x(pos +3.0*g1        );

        vec4  B = p0At2x(pos -2.0*g1     -g2);
        vec4  C = orig2x(pos     -g1 -2.0*g2);
        vec4  D = p0At2x(pos -2.0*g1     +g2);
        vec4  E = orig2x(pos     -g1        );
        vec4  F = p0At2x(pos             -g2);
        vec4  G = orig2x(pos     -g1 +2.0*g2);
        vec4  H = p0At2x(pos             +g2);
        vec4  I = orig2x(pos     +g1        );

        vec4 F4 = orig2x(pos     +g1 -2.0*g2);
        vec4 I4 = p0At2x(pos +2.0*g1     -g2);
        vec4 H5 = orig2x(pos     +g1 +2.0*g2);
        vec4 I5 = p0At2x(pos +2.0*g1     +g2);

        vec3 color = super_xbr(P0,  B,  C, P1,  D,  E,  F, F4,  G,  H,  I, I4, P2, H5, I5, P3);

        FRAGCOLOR = vec4(color, luma(color));
    }
}
)glsl" },
{ "super-xbr-p2-f", R"glsl(/*
  *******  Super XBR Shader  *******
   
  Copyright (c) 2015-2024 Hyllian - sergiogdb@gmail.com

  Permission is hereby granted, free of charge, to any person obtaining a copy
  of this software and associated documentation files (the "Software"), to deal
  in the Software without restriction, including without limitation the rights
  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
  copies of the Software, and to permit persons to whom the Software is
  furnished to do so, subject to the following conditions:

  The above copyright notice and this permission notice shall be included in
  all copies or substantial portions of the Software.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
  THE SOFTWARE.

*/

// Ported to EmuFramework's shader format. The ReShade version runs every pass
// at screen size and addresses native pixels through
// NormalizedNativePixelSize; this one uses the libretro layout instead:
//   pass 1 (super-xbr-p0) at the source size, pass 2 (super-xbr-p1) at 2x,
//   pass 3 (super-xbr-p2) at 2x, pass 4 (super-xbr-jinc2) at display size.
// Each pass therefore works on its own input's pixels, and every lookup is
// made at a texel centre (the inputs are nearest-sampled). The BackBufferY
// pass is dropped: luma is computed from the source where it's needed, and
// the xBR passes carry it in alpha as the original does. Options are fixed at
// their defaults; float4x3/float4x4 products are written out as sums.
//
// This file: PS_Super_xBR_P2 at 2x; TEX is pass 2's output with luma in
// alpha, ps = one 2x pixel (the original's 0.5*NormalizedNativePixelSize).

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;

#define XBR_EDGE_STR_P0 5.0
#define XBR_WEIGHT 1.0

#define weight1 (XBR_WEIGHT*1.29633/10.0)
#define weight2 (XBR_WEIGHT*1.75068/10.0/2.0)
#define limits  (XBR_EDGE_STR_P0+0.000001)

// The weight set of this pass (wp2 in the original)
#define WP0 0.0
#define WP1 0.0
#define WP2 0.0
#define WP3 1.0
#define WP4 0.0
#define WP5 0.0

const vec3 Y = vec3(.2126, .7152, .0722);

float luma(vec3 color)
{
    return dot(color, Y);
}

float df(float A, float B)
{
    return abs(A-B);
}

/*
                             P1
     |P0|B |C |P1|         C     F4          |a0|b1|c2|d3|
     |D |E |F |F4|      B     F     I4       |b0|c1|d2|e3|   |e1|i1|i2|e2|
     |G |H |I |I4|   P0    E  A  I     P3    |c0|d1|e2|f3|   |e3|i3|i4|e4|
     |P2|H5|I5|P3|      D     H     I5       |d0|e1|f2|g3|
                          G     H5
                             P2
*/

float d_wd(float b0, float b1, float c0, float c1, float c2, float d0, float d1, float d2, float d3, float e1, float e2, float e3, float f2, float f3)
{
    return (WP0*(df(c1,c2) + df(c1,c0) + df(e2,e1) + df(e2,e3)) + WP1*(df(d2,d3) + df(d0,d1)) + WP2*(df(d1,d3) + df(d0,d2)) + WP3*df(d1,d2) + WP4*(df(c0,c2) + df(e1,e3)) + WP5*(df(b0,b1) + df(f2,f3)));
}

float hv_wd(float i1, float i2, float i3, float i4, float e1, float e2, float e3, float e4)
{
    return ( WP3*(df(i1,i2)+df(i3,i4)) + WP0*(df(i1,e1)+df(i2,e2)+df(i3,e3)+df(i4,e4)) + WP2*(df(i1,e2)+df(i3,e4)+df(e1,i2)+df(e3,i4)));
}

vec3 min4(vec3 a, vec3 b, vec3 c, vec3 d)
{
    return min(a, min(b, min(c, d)));
}

vec3 max4(vec3 a, vec3 b, vec3 c, vec3 d)
{
    return max(a, max(b, max(c, d)));
}

vec3 super_xbr(vec4 P0, vec4 B, vec4 C, vec4 P1, vec4 D, vec4 E, vec4 F, vec4 F4, vec4 G, vec4 H, vec4 I, vec4 I4, vec4 P2, vec4 H5, vec4 I5, vec4 P3)
{
    float b  =  B.a; float  c =  C.a; float  d =  D.a; float  e =  E.a;
    float f  =  F.a; float  g =  G.a; float  h =  H.a; float  i =  I.a;
    float i4 = I4.a; float p0 = P0.a; float i5 = I5.a; float p1 = P1.a;
    float h5 = H5.a; float p2 = P2.a; float f4 = F4.a; float p3 = P3.a;

    /* Calc edgeness in diagonal directions. */
    float d_edge  = (d_wd( d, b, g, e, c, p2, h, f, p1, h5, i, f4, i5, i4 ) - d_wd( c, f4, b, f, i4, p0, e, i, p3, d, h, i5, g, h5 ));

    /* Calc edgeness in horizontal/vertical directions. */
    float hv_edge = (hv_wd(f, i, e, h, c, i5, b, h5) - hv_wd(e, f, h, i, d, f4, g, i4));

    float edge_strength = smoothstep(0.0, limits, abs(d_edge));

    /* Filter weights. Two taps only. */
    vec4 w1 = vec4(-weight1, weight1+0.50, weight1+0.50, -weight1);
    vec4 w2 = vec4(-weight2, weight2+0.25, weight2+0.25, -weight2);
    vec3 c3 = w2.x*(D.rgb+G.rgb) + w2.y*(E.rgb+H.rgb) + w2.z*(F.rgb+I.rgb) + w2.w*(F4.rgb+I4.rgb);
    vec3 c4 = w2.x*(C.rgb+B.rgb) + w2.y*(F.rgb+E.rgb) + w2.z*(I.rgb+H.rgb) + w2.w*(I5.rgb+H5.rgb);

    /* Filtering and normalization in four direction generating four colors. */
    vec3 c1 = w1.x*P2.rgb + w1.y*H.rgb + w1.z*F.rgb + w1.w*P1.rgb;
    vec3 c2 = w1.x*P0.rgb + w1.y*E.rgb + w1.z*I.rgb + w1.w*P3.rgb;

    /* Smoothly blends the two strongest directions (one in diagonal and the other in vert/horiz direction). */
    vec3 color =  mix(mix(c1, c2, step(0.0, d_edge)), mix(c3, c4, step(0.0, hv_edge)), 1. - edge_strength);

    /* Anti-ringing code. */
    vec3 min_sample = min4( E.rgb, F.rgb, H.rgb, I.rgb );
    vec3 max_sample = max4( E.rgb, F.rgb, H.rgb, I.rgb );
    color = clamp(color, min_sample, max_sample);

    return color;
}

void main()
{
    vec2 ps = 1.0 / srcPixels;

    vec4 P0 = TEXTURE(TEX, texUVOut + ps*vec2(-2.0, -2.0));
    vec4  B = TEXTURE(TEX, texUVOut + ps*vec2(-1.0, -2.0));
    vec4  C = TEXTURE(TEX, texUVOut + ps*vec2( 0.0, -2.0));
    vec4 P1 = TEXTURE(TEX, texUVOut + ps*vec2( 1.0, -2.0));

    vec4  D = TEXTURE(TEX, texUVOut + ps*vec2(-2.0, -1.0));
    vec4  E = TEXTURE(TEX, texUVOut + ps*vec2(-1.0, -1.0));
    vec4  F = TEXTURE(TEX, texUVOut + ps*vec2( 0.0, -1.0));
    vec4 F4 = TEXTURE(TEX, texUVOut + ps*vec2( 1.0, -1.0));

    vec4  G = TEXTURE(TEX, texUVOut + ps*vec2(-2.0,  0.0));
    vec4  H = TEXTURE(TEX, texUVOut + ps*vec2(-1.0,  0.0));
    vec4  I = TEXTURE(TEX, texUVOut + ps*vec2( 0.0,  0.0));
    vec4 I4 = TEXTURE(TEX, texUVOut + ps*vec2( 1.0,  0.0));

    vec4 P2 = TEXTURE(TEX, texUVOut + ps*vec2(-2.0,  1.0));
    vec4 H5 = TEXTURE(TEX, texUVOut + ps*vec2(-1.0,  1.0));
    vec4 I5 = TEXTURE(TEX, texUVOut + ps*vec2( 0.0,  1.0));
    vec4 P3 = TEXTURE(TEX, texUVOut + ps*vec2( 1.0,  1.0));

    vec3 color = super_xbr(P0,  B,  C, P1,  D,  E,  F, F4,  G,  H,  I, I4, P2, H5, I5, P3);

    FRAGCOLOR = vec4(color, 1.0);
}
)glsl" },
{ "xbr-f", R"glsl(// Copyright (C) 2011/2017 Hyllian/Jararaca - sergiogdb@gmail.com
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
// ------------------by Try791023 to Drastic-------NDS模擬器吧-----------------
// Ported to EmuFramework's shader format: the uniforms and vertex
// attributes are renamed to the engine's, and v_texture_coordinate is cut
// from vec4 to vec2 (only .xy was ever read) so the eight varyings fit the
// eight vectors GLES2 guarantees.
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif
uniform vec2 srcPixels;
in vec2 vTexUV;
in vec4 vTexUV_1;
in vec4 vTexUV_2;
in vec4 vTexUV_3;
in vec4 vTexUV_4;
in vec4 vTexUV_5;
in vec4 vTexUV_6;
in vec4 vTexUV_7;

    const float coef = 2.0;
    const float y_weight = 48.0;
    const float u_weight = 7.0;
    const float v_weight = 6.0;

    const mat3 yuv = mat3(0.299, 0.587, 0.114, -0.169, -0.331, 0.499, 0.499, -0.418, -0.0813);
    const mat3 yuv_weighted = mat3(y_weight * yuv[0], u_weight * yuv[1], v_weight * yuv[2]);

    vec4 RGBtoYUV(vec3 v0, vec3 v1, vec3 v2, vec3 v3) {
      float a = yuv_weighted[0].x * v0.x + yuv_weighted[0].y * v0.y + yuv_weighted[0].z * v0.z;
      float b = yuv_weighted[0].x * v1.x + yuv_weighted[0].y * v1.y + yuv_weighted[0].z * v1.z;
      float c = yuv_weighted[0].x * v2.x + yuv_weighted[0].y * v2.y + yuv_weighted[0].z * v2.z;
      float d = yuv_weighted[0].x * v3.x + yuv_weighted[0].y * v3.y + yuv_weighted[0].z * v3.z;

      return vec4(a, b, c, d);
    }

    bvec4 _and_(bvec4 A, bvec4 B) {
      return bvec4(A.x && B.x, A.y && B.y, A.z && B.z, A.w && B.w);
    }

    bvec4 _or_(bvec4 A, bvec4 B) {
      return bvec4(A.x || B.x, A.y || B.y, A.z || B.z, A.w || B.w);
    } 

    vec4 df(vec4 A, vec4 B) {
      return vec4(abs(A - B));
    }

    float c_df(vec3 c1, vec3 c2) {
                        vec3 df = abs(c1 - c2);
                        return df.r + df.g + df.b;
                }
    vec4 weighted_distance(vec4 a, vec4 b, vec4 c, vec4 d, vec4 e, vec4 f, vec4 g, vec4 h) {
      return (df(a, b) + df(a, c) + df(d, e) + df(d, f) + 4.0 * df(g, h));
    }
	

    void main() {
      vec2 fp = fract(vTexUV * srcPixels);

      vec3 A1 = TEXTURE(TEX, vTexUV_1.xw).rgb;
      vec3 B1 = TEXTURE(TEX, vTexUV_1.yw).rgb;
      vec3 C1 = TEXTURE(TEX, vTexUV_1.zw).rgb;

      vec3 A  = TEXTURE(TEX, vTexUV_2.xw).rgb;
      vec3 B  = TEXTURE(TEX, vTexUV_2.yw).rgb;
      vec3 C  = TEXTURE(TEX, vTexUV_2.zw).rgb;

      vec3 D  = TEXTURE(TEX, vTexUV_3.xw).rgb;
      vec3 E  = TEXTURE(TEX, vTexUV_3.yw).rgb;
      vec3 F  = TEXTURE(TEX, vTexUV_3.zw).rgb;

      vec3 G  = TEXTURE(TEX, vTexUV_4.xw).rgb;
      vec3 H  = TEXTURE(TEX, vTexUV_4.yw).rgb;
      vec3 I  = TEXTURE(TEX, vTexUV_4.zw).rgb;

      vec3 G5 = TEXTURE(TEX, vTexUV_5.xw).rgb;
      vec3 H5 = TEXTURE(TEX, vTexUV_5.yw).rgb;
      vec3 I5 = TEXTURE(TEX, vTexUV_5.zw).rgb;

      vec3 A0 = TEXTURE(TEX, vTexUV_6.xy).rgb;
      vec3 D0 = TEXTURE(TEX, vTexUV_6.xz).rgb;
      vec3 G0 = TEXTURE(TEX, vTexUV_6.xw).rgb;

      vec3 C4 = TEXTURE(TEX, vTexUV_7.xy).rgb;
      vec3 F4 = TEXTURE(TEX, vTexUV_7.xz).rgb;
      vec3 I4 = TEXTURE(TEX, vTexUV_7.xw).rgb;

      vec4 b = RGBtoYUV(B, D, H, F);
      vec4 c = RGBtoYUV(C, A, G, I);
      vec4 e = RGBtoYUV(E, E, E, E);
      vec4 d = b.yzwx;
      vec4 f = b.wxyz;
      vec4 g = c.zwxy;
      vec4 h = b.zwxy;
      vec4 i = c.wxyz;

      vec4 i4 = RGBtoYUV(I4, C1, A0, G5);
      vec4 i5 = RGBtoYUV(I5, C4, A1, G0);
      vec4 h5 = RGBtoYUV(H5, F4, B1, D0);
      vec4 f4 = h5.yzwx;

      vec4 Ao = vec4( 1.0, -1.0, -1.0,  1.0 );
      vec4 Bo = vec4( 1.0,  1.0, -1.0, -1.0 );
      vec4 Co = vec4( 1.5,  0.5, -0.5,  0.5 );
      vec4 Ax = vec4( 1.0, -1.0, -1.0,  1.0 );
      vec4 Bx = vec4( 0.5,  2.0, -0.5, -2.0 );
      vec4 Cx = vec4( 1.0,  1.0, -0.5,  0.0 );
      vec4 Ay = vec4( 1.0, -1.0, -1.0,  1.0 );
      vec4 By = vec4( 2.0,  0.5, -2.0, -0.5 );
      vec4 Cy = vec4( 2.0,  0.0, -1.0,  0.5 );

      // These inequations define the line below which interpolation occurs
      bvec4 fx      = greaterThan(Ao * fp.y + Bo * fp.x, Co); 
      bvec4 fx_left = greaterThan(Ax * fp.y + Bx * fp.x, Cx);
      bvec4 fx_up   = greaterThan(Ay * fp.y + By * fp.x, Cy);

      bvec4 interp_restriction_lv1      = _and_( notEqual(e, f), notEqual(e, h) );
      bvec4 interp_restriction_lv2_left = _and_( notEqual(e, g), notEqual(d, g) );
      bvec4 interp_restriction_lv2_up   = _and_( notEqual(e, c), notEqual(b, c) );

      bvec4 edr      = _and_( lessThan(weighted_distance(e, c, g, i, h5, f4, h, f), 
                                       weighted_distance(h, d, i5, f, i4, b, e, i)), interp_restriction_lv1 );
      bvec4 edr_left = _and_( lessThanEqual(coef * df(f, g), df(h, c)), interp_restriction_lv2_left );
      bvec4 edr_up   = _and_( greaterThanEqual(df(f, g), coef * df(h, c)), interp_restriction_lv2_up );

      bvec4 nc = _and_( edr, _or_( _or_( fx, _and_(edr_left, fx_left) ), _and_(edr_up, fx_up) ) );

      bvec4 px = lessThanEqual(df(e, f), df(e, h));

      vec3 res1 = nc.x ? px.x ? F : H : nc.y ? px.y ? B : F : nc.z ? px.z ? D : B : nc.w ? px.w ? H : D : E;
      vec3 res2 = nc.w ? px.w ? H : D : nc.z ? px.z ? D : B : nc.y ? px.y ? B : F : nc.x ? px.x ? F : H : E;
      vec3 res = mix(res1, res2, step(c_df(E, res1), c_df(E, res2)));
      FRAGCOLOR = vec4(res, 1.0);
    }
)glsl" },
{ "xbr-lv2-f", R"glsl(//    Hyllian's xBR-lv2-standalone Shader

//    Copyright (C) 2011-2024 Hyllian - sergiogdb@gmail.com

//    Permission is hereby granted, free of charge, to any person obtaining a copy
//    of this software and associated documentation files (the "Software"), to deal
//    in the Software without restriction, including without limitation the rights
//    to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
//    copies of the Software, and to permit persons to whom the Software is
//    furnished to do so, subject to the following conditions:

//    The above copyright notice and this permission notice shall be included in
//    all copies or substantial portions of the Software.

//    THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
//    IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
//    FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
//    AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
//    LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
//    OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
//    THE SOFTWARE.

// Taken from Dolphin's post-processing shaders (dolphinfx/edge-smoothing/XBR.glsl).
// Ported to EmuFramework's shader format: options fixed at their defaults
// (XBR_EQ_THRESHOLD 0.32, XBR_LV2_COEFFICIENT 0.3, XBR_BLENDING 1, CORNER_C),
// GetInvNativePixelSize() -> 1.0/srcPixels, GetWindowSize() -> targetPixels
// (for the anti-aliasing width), SampleLocation() -> TEXTURE(TEX, ...).
// Runs at display resolution. GLSL ES 1.00 has no mat4x3, so each group of
// four colours is a small struct (px4) and the matrix products are written
// out as dot products. The original reads G0 from (-2,-1), the same texel as
// A0; per the pixel diagram G0 is (-2,+1), which is used here.

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;
uniform vec2 targetPixels;

#define XBR_EQ_THRESHOLD 0.32
#define XBR_LV2_COEFFICIENT 0.3
#define XBR_BLENDING 1

// Uncomment just one of the three params below to choose the corner detection
//#define CORNER_A
//#define CORNER_B
#define CORNER_C

#define lv2_cf (XBR_LV2_COEFFICIENT+2.0)
#define P(x,y) (vec2(x,y)*vec2(dx,dy))

const  vec4 Ao = vec4( 1.0, -1.0, -1.0, 1.0 );
const  vec4 Bo = vec4( 1.0,  1.0, -1.0,-1.0 );
const  vec4 Co = vec4( 1.5,  0.5, -0.5, 0.5 );
const  vec4 Ax = vec4( 1.0, -1.0, -1.0, 1.0 );
const  vec4 Bx = vec4( 0.5,  2.0, -0.5,-2.0 );
const  vec4 Cx = vec4( 1.0,  1.0, -0.5, 0.0 );
const  vec4 Ay = vec4( 1.0, -1.0, -1.0, 1.0 );
const  vec4 By = vec4( 2.0,  0.5, -2.0,-0.5 );
const  vec4 Cy = vec4( 2.0,  0.0, -1.0, 0.5 );
const  vec4 Ci = vec4(0.25, 0.25, 0.25, 0.25);

const vec3 v2f = vec3( 65536.0, 256.0, 1.0); // vec to float encode
const vec3 Y = vec3(0.2627, 0.6780, 0.0593);

// Four colours, one per rotation (stands in for the original mat4x3)
struct px4
{
    vec3 c0, c1, c2, c3;
};

// v2f * mat4x3
vec4 encode(px4 A)
{
    return vec4(dot(v2f, A.c0), dot(v2f, A.c1), dot(v2f, A.c2), dot(v2f, A.c3));
}

// Return if A components are less than or equal B ones.
vec4 LTE(vec4 A, vec4 B)
{
    return step(A, B);
}

// Return if A components are less than B ones.
vec4 LT(vec4 A, vec4 B)
{
    return vec4(lessThan(A, B));
}

// Return logically inverted vector components. BEWARE: Only works with 0.0 or 1.0 components.
vec4 NOT(vec4 A)
{
    return (vec4(1.0) - A);
}

// Compare two vectors and return their components are different.
vec4 diff(vec4 A, vec4 B)
{
    return vec4(notEqual(A, B));
}

float dist(vec3 A, vec3 B)
{
    return dot(abs(A-B), Y);
}

// Calculate color distance between two vectors of four pixels
vec4 dist4(px4 A, px4 B)
{
    return vec4(dist(A.c0,B.c0), dist(A.c1,B.c1), dist(A.c2,B.c2), dist(A.c3,B.c3));
}

// Tests if color components are under a threshold. In this case they are considered 'equal'.
vec4 eq(px4 A, px4 B)
{
    return (step(dist4(A, B), vec4(XBR_EQ_THRESHOLD)));
}

// Determine if two vector components are NOT equal based on a threshold.
vec4 neq(px4 A, px4 B)
{
    return (vec4(1.0, 1.0, 1.0, 1.0) - eq(A, B));
}

// Calculate weighted distance among pixels in some directions.
vec4 weighted_distance(px4 a, px4 b, px4 c, px4 d, px4 e, px4 f, px4 g, px4 h)
{
    return (dist4(a,b) + dist4(a,c) + dist4(d,e) + dist4(d,f) + 4.0*dist4(g,h));
}

void main()
{
    vec2 texCoord = texUVOut;
    vec2 SourceSize = srcPixels;
    float aa_factor = 2.0* (1.0/targetPixels.x) * SourceSize.x;

    vec4 edri, edr, edr_l, edr_u, px; // px = pixel, edr = edge detection rule
    vec4 irlv0, irlv1, irlv2l, irlv2u;
    vec4 fx, fx_l, fx_u; // inequations of straight lines.
    vec3 res1, res2;
    vec4 fx45i, fx45, fx30, fx60;

    float dx = 1.0/SourceSize.x;
    float dy = 1.0/SourceSize.y;

    vec2 loc = texCoord*SourceSize.xy;

    vec2 fp  = fract(loc);

    vec2 tc = (floor(loc)+vec2(0.5,0.5))/SourceSize;

   //    A1 B1 C1
   // A0  A  B  C C4
   // D0  D  E  F F4
   // G0  G  H  I I4
   //    G5 H5 I5

    vec3 A1 = TEXTURE(TEX, tc+P(-1.0,-2.0)).xyz;
    vec3 B1 = TEXTURE(TEX, tc+P( 0.0,-2.0)).xyz;
    vec3 C1 = TEXTURE(TEX, tc+P( 1.0,-2.0)).xyz;
    vec3 A  = TEXTURE(TEX, tc+P(-1.0,-1.0)).xyz;
    vec3 B  = TEXTURE(TEX, tc+P( 0.0,-1.0)).xyz;
    vec3 C  = TEXTURE(TEX, tc+P( 1.0,-1.0)).xyz;
    vec3 D  = TEXTURE(TEX, tc+P(-1.0, 0.0)).xyz;
    vec3 E  = TEXTURE(TEX, tc+P( 0.0, 0.0)).xyz;
    vec3 F  = TEXTURE(TEX, tc+P( 1.0, 0.0)).xyz;
    vec3 G  = TEXTURE(TEX, tc+P(-1.0, 1.0)).xyz;
    vec3 H  = TEXTURE(TEX, tc+P( 0.0, 1.0)).xyz;
    vec3 I  = TEXTURE(TEX, tc+P( 1.0, 1.0)).xyz;
    vec3 G5 = TEXTURE(TEX, tc+P(-1.0, 2.0)).xyz;
    vec3 H5 = TEXTURE(TEX, tc+P( 0.0, 2.0)).xyz;
    vec3 I5 = TEXTURE(TEX, tc+P( 1.0, 2.0)).xyz;
    vec3 A0 = TEXTURE(TEX, tc+P(-2.0,-1.0)).xyz;
    vec3 D0 = TEXTURE(TEX, tc+P(-2.0, 0.0)).xyz;
    vec3 G0 = TEXTURE(TEX, tc+P(-2.0, 1.0)).xyz;
    vec3 C4 = TEXTURE(TEX, tc+P( 2.0,-1.0)).xyz;
    vec3 F4 = TEXTURE(TEX, tc+P( 2.0, 0.0)).xyz;
    vec3 I4 = TEXTURE(TEX, tc+P( 2.0, 1.0)).xyz;

    px4 b  = px4(B, D, H, F);
    px4 c  = px4(C, A, G, I);
    px4 d  = px4(D, H, F, B);
    px4 e  = px4(E, E, E, E);
    px4 f  = px4(F, B, D, H);
    px4 g  = px4(G, I, C, A);
    px4 h  = px4(H, F, B, D);
    px4 i  = px4(I, C, A, G);

    px4 i4 = px4(I4, C1, A0, G5);
    px4 i5 = px4(I5, C4, A1, G0);
    px4 h5 = px4(H5, F4, B1, D0);
    px4 f4 = px4(F4, B1, D0, H5);

    vec4 b_   = encode(b);
    vec4 c_   = encode(c);
    vec4 d_   = b_.yzwx;
    vec4 e_   = encode(e);
    vec4 f_   = b_.wxyz;
    vec4 g_   = c_.zwxy;
    vec4 h_   = b_.zwxy;
    vec4 i_   = c_.wxyz;

    // These inequations define the line below which interpolation occurs.
    fx    = ( Ao*fp.y + Bo*fp.x );
    fx_l  = ( Ax*fp.y + Bx*fp.x );
    fx_u  = ( Ay*fp.y + By*fp.x );

    irlv0 = diff(e_,f_) * diff(e_,h_);
    irlv1 = irlv0;

#ifdef CORNER_B
    irlv1      = clamp(irlv0 * ( neq(f,b) * neq(h,d) + eq(e,i) * neq(f,i4) * neq(h,i5) + eq(e,g) + eq(e,c) ), 0.0, 1.0);
#endif
#ifdef CORNER_C
    irlv1     = clamp(irlv0  * ( neq(f,b) * neq(f,c) + neq(h,d) * neq(h,g) + eq(e,i) * (neq(f,f4) * neq(f,i4) + neq(h,h5) * neq(h,i5)) + eq(e,g) + eq(e,c)), 0.0, 1.0);
#endif

    irlv2l = diff(e_,g_) * diff( d_, g_);
    irlv2u = diff(e_,c_) * diff( b_, c_);

#if XBR_BLENDING == 1
    vec4 delta  = vec4(aa_factor);
    vec4 deltaL = vec4(0.5, 1.0, 0.5, 1.0) * aa_factor;
    vec4 deltaU = deltaL.yxwz;

    fx45i = clamp( 0.5 + (fx   - Co - Ci) / delta , 0.0, 1.0);
    fx45  = clamp( 0.5 + (fx   - Co     ) / delta , 0.0, 1.0);
    fx30  = clamp( 0.5 + (fx_l - Cx     ) / deltaL, 0.0, 1.0);
    fx60  = clamp( 0.5 + (fx_u - Cy     ) / deltaU, 0.0, 1.0);
#else
    fx45i = LT( Co + Ci, fx   );
    fx45  = LT(      Co, fx   );
    fx30  = LT(      Cx, fx_l );
    fx60  = LT(      Cy, fx_u );
#endif

    vec4 wd1 = weighted_distance( e, c,  g, i, h5, f4, h, f);
    vec4 wd2 = weighted_distance( h, d, i5, f, i4,  b, e, i);

    vec4 d_fg = dist4(f, g);
    vec4 d_hc = dist4(h, c);

    edri      = LTE(wd1, wd2) * irlv0;
    edr       = LT( wd1, wd2) * irlv1 * NOT(edri.yzwx * edri.wxyz);
    edr_l     = LTE( lv2_cf * d_fg, d_hc ) * irlv2l * edr * (NOT(edri.yzwx) * eq(e, c));
    edr_u     = LTE( lv2_cf * d_hc, d_fg ) * irlv2u * edr * (NOT(edri.wxyz) * eq(e, g));

    fx45i = edri   * fx45i;
    fx45  = edr    * fx45;
    fx30  = edr_l  * fx30;
    fx60  = edr_u  * fx60;

    px = LTE(dist4(e,f), dist4(e,h));

    vec4 maximos = max(max(fx30, fx60), max(fx45, fx45i));

    res1 = mix(E, mix(H, F, px.x), maximos.x);
    res2 = mix(E, mix(B, D, px.z), maximos.z);

    vec3 res1a = mix(res1, res2, step(dist(E, res1), dist(E, res2)));

    res1 = mix(E, mix(F, B, px.y), maximos.y);
    res2 = mix(E, mix(D, H, px.w), maximos.w);

    vec3 res1b = mix(res1, res2, step(dist(E, res1), dist(E, res2)));

    vec3 res = mix(res1a, res1b, step(dist(E, res1a), dist(E, res1b)));

    FRAGCOLOR = vec4(res, 1.0);
}
)glsl" },
{ "xbr-v", R"glsl(// Copyright (C) 2011/2017 Hyllian/Jararaca - sergiogdb@gmail.com
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
// ------------------by Try791023 to Drastic-------NDS模擬器吧-----------------
// Ported to EmuFramework's shader format: the uniforms and vertex
// attributes are renamed to the engine's, and v_texture_coordinate is cut
// from vec4 to vec2 (only .xy was ever read) so the eight varyings fit the
// eight vectors GLES2 guarantees.
in vec2 texUV;
	
uniform vec2 srcTexelDelta;
out vec2 vTexUV;
out vec4 vTexUV_1;
out vec4 vTexUV_2;
out vec4 vTexUV_3;
out vec4 vTexUV_4;
out vec4 vTexUV_5;
out vec4 vTexUV_6;
out vec4 vTexUV_7;
void main() {
      float dx = srcTexelDelta.x;
      float dy = srcTexelDelta.y;

      //     A1 B1 C1
      //  A0  A  B  C C4
      //  D0  D  E  F F4
      //  G0  G  H  I I4
      //     G5 H5 I5

      gl_Position = POS;
      vTexUV = texUV;
      vTexUV_1 = texUV.xxxy + vec4(    -dx, 0.0,  dx, -2.0*dy);  //  A1 B1 C1
      vTexUV_2 = texUV.xxxy + vec4(    -dx, 0.0,  dx,     -dy);  //   A  B  C
      vTexUV_3 = texUV.xxxy + vec4(    -dx, 0.0,  dx,     0.0);  //   D  E  F
      vTexUV_4 = texUV.xxxy + vec4(    -dx, 0.0,  dx,      dy);  //   G  H  I
      vTexUV_5 = texUV.xxxy + vec4(    -dx, 0.0,  dx,  2.0*dy);  //  G5 H5 I5
      vTexUV_6 = texUV.xyyy + vec4(-2.0*dx, -dy, 0.0,      dy);  //  A0 D0 G0
      vTexUV_7 = texUV.xyyy + vec4( 2.0*dx, -dy, 0.0,      dy);  //  C4 F4 I4 
    }
)glsl" },
{ "zfast-lcd-f", R"glsl(/* zfast_lcd - A very simple LCD shader
 *
 * Original code copyright (C) 2017 Greg Hogan (SoltanGris42)
 * 'Ported' to DraStic format by jdgleaver
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your option)
 * any later version.
 *
 * Ported to EmuFramework's shader format: the DraStic version divides by the
 * NDS screen's scale factor to find native pixels; here the source is always
 * native, so pixel coordinates are simply texUVOut * srcPixels. Runs at
 * display resolution so the borders between pixels are drawn on screen pixels.
 *
 * The pattern comes from a mipmapped texture tile (tools/gen-filter-masks.py)
 * instead of being evaluated per screen pixel. A phone puts 3.6-4.8 screen
 * pixels on a source pixel; point-sampling a per-source-pixel pattern there
 * lands neighbouring cells at different phases and they come out visibly
 * different. Trilinear filtering averages the tile over each screen pixel's
 * footprint, as with the overlay LCD grid, so every cell looks the same.
 */
#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

// Full precision where the GPU has it: at mediump (fp16 on many mobile GPUs)
// a coordinate across a 1440-pixel target is only good to about a third of a
// screen pixel, enough to make a per-source-pixel pattern visibly uneven.
#if defined(GL_ES) && !defined(GL_FRAGMENT_PRECISION_HIGH)
in mediump vec2 texUVOut;
#else
in highp vec2 texUVOut;
#endif
uniform vec2 srcPixels;
// Pattern tile, one per source pixel, sampled with REPEAT and trilinear
// mipmaps; values are stored halved (tools/gen-filter-masks.py, MASK_SCALE)
uniform sampler2D IMAGE;
const float MASK_SCALE = 2.0;
// The GPU's own level of detail, as the overlay LCD grid is drawn: every
// cell comes out the same (a few levels apart at 4.8 screen pixels per
// cell). A negative bias would keep more contrast but brings the
// cell-to-cell beat back (-0.5 lets it reach a quarter of per-pixel
// sampling, -1.0 all of the plain area average's).
const float MASK_LOD_BIAS = 0.0;

void main()
{
    // 1 - BORDERMULT * (Y^4 - 2.7 Y^6), Y = Chebyshev distance to the centre
    float lineWeight = TEXTURE(IMAGE, texUVOut * srcPixels, MASK_LOD_BIAS).r * MASK_SCALE;
    FRAGCOLOR = vec4(TEXTURE(TEX, texUVOut).rgb * lineWeight, 1.0);
}
)glsl" },
};

static const unsigned char SHADER_PICTURE_0[] = {
137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,2,0,0,0,2,0,8,6,0,0,0,244,120,212,250,0,0,167,105,73,68,65,
84,120,218,237,253,217,143,44,91,150,230,135,173,61,152,123,196,57,231,14,153,55,111,78,157,149,53,101,87,87,81,205,70,147,69,170,209,32,68,9,
130,68,80,128,0,241,133,122,208,155,160,151,254,35,82,15,253,127,8,130,32,189,234,69,47,2,4,65,18,90,45,146,18,213,164,154,173,166,168,102,
179,88,45,86,49,107,200,202,225,230,61,39,78,184,155,237,189,245,224,123,89,124,246,197,182,184,195,9,191,53,228,247,3,2,17,225,110,110,102,110,
211,154,215,10,223,248,198,55,126,113,58,157,14,41,37,11,33,88,173,213,98,140,214,90,179,214,154,153,153,197,24,45,132,96,102,102,173,181,245,111,
254,223,63,239,159,241,191,67,8,235,186,66,8,155,255,113,29,184,93,255,188,255,237,159,241,109,225,126,242,54,252,179,184,159,190,111,173,53,75,41,
173,235,226,207,248,178,8,239,187,191,230,235,240,125,225,245,149,82,30,125,103,255,219,63,83,74,121,244,29,113,159,253,187,250,58,25,62,230,190,46,
220,22,238,7,126,23,255,28,126,38,231,188,249,206,124,190,249,184,226,118,25,92,47,110,223,183,141,199,210,191,63,158,3,62,31,120,206,252,53,252,
174,184,207,120,124,74,41,22,99,92,143,31,159,7,254,142,252,125,248,190,224,243,226,247,206,178,44,155,229,113,27,124,254,241,123,155,217,186,143,120,
47,249,186,91,107,235,126,242,254,248,186,115,206,86,74,89,247,165,148,242,232,252,166,148,214,255,253,243,124,125,251,178,203,178,108,238,9,252,172,223,
67,184,188,191,231,159,243,239,226,215,183,31,215,148,146,45,203,50,188,230,241,56,241,189,229,251,231,127,243,115,134,159,31,190,252,178,44,235,49,231,
107,196,191,7,222,91,184,15,126,12,253,179,190,172,127,47,190,191,248,156,226,181,132,199,193,151,155,166,105,221,15,223,78,173,213,74,41,150,115,222,
92,43,252,188,243,125,57,159,207,102,102,150,115,222,236,43,62,127,82,74,235,245,229,219,242,251,28,143,175,127,39,223,167,105,154,54,203,224,250,240,
58,196,107,19,207,49,30,75,220,15,62,199,252,204,74,41,109,214,139,231,142,159,41,252,44,196,115,200,114,9,191,3,94,43,79,173,11,255,199,235,
153,143,31,95,175,123,178,15,101,5,94,67,252,44,194,229,240,56,226,119,195,207,207,243,188,190,95,107,93,143,161,159,7,126,158,181,214,236,112,56,
156,195,123,239,189,119,114,5,192,15,70,206,249,209,198,248,128,236,9,169,145,16,243,3,194,130,114,36,160,253,225,193,66,11,79,38,254,143,15,61,
22,0,44,68,88,161,193,229,112,31,71,223,151,133,44,175,27,31,64,190,79,120,28,70,15,39,254,94,123,66,22,21,162,145,18,128,235,231,115,230,
159,197,27,15,183,137,199,218,65,5,201,143,49,159,47,220,55,223,6,111,135,133,119,74,105,93,198,47,82,23,92,254,57,22,224,248,157,253,187,225,
177,197,109,242,57,228,243,53,218,127,63,135,172,168,225,77,52,18,16,120,188,249,92,251,235,254,0,101,1,239,251,227,175,241,117,207,138,24,95,219,
40,244,88,24,251,67,214,151,159,231,217,98,140,235,113,198,237,248,223,252,48,198,7,187,11,11,126,240,162,178,137,231,25,175,25,190,206,249,254,196,
103,142,11,13,124,208,227,243,130,141,144,101,89,12,141,22,252,155,5,133,191,143,231,27,247,1,63,135,247,23,43,93,168,232,177,194,138,231,30,31,
204,120,221,224,53,206,247,49,110,107,164,244,248,249,102,33,204,247,201,200,120,193,125,198,237,250,250,92,121,224,227,134,215,204,72,57,231,239,143,215,
32,43,6,188,63,163,231,32,26,130,124,79,243,243,4,63,203,202,28,62,171,216,184,28,41,0,35,163,129,141,62,191,134,240,89,200,251,201,159,71,
33,205,50,19,149,29,95,39,43,197,108,132,155,217,122,143,240,179,134,21,86,191,7,93,9,24,41,57,135,195,225,28,62,252,240,195,251,243,249,124,
100,193,131,39,147,5,145,95,20,124,176,71,26,223,200,130,222,179,188,252,179,126,225,225,178,120,19,227,178,35,75,223,45,152,209,67,255,41,97,128,
251,138,223,143,173,85,84,34,80,32,160,6,191,103,209,143,142,5,30,87,22,68,124,225,179,197,139,23,35,123,76,240,24,162,231,131,151,97,139,218,
31,198,184,12,158,115,180,188,112,27,44,48,241,97,136,202,5,62,196,80,160,141,142,17,239,71,8,193,166,105,122,116,173,226,118,248,56,248,186,253,
186,194,135,20,63,40,252,7,183,203,138,1,31,3,126,24,251,141,234,22,30,63,184,208,235,51,242,106,236,89,32,35,229,197,149,42,223,47,252,238,
49,70,59,159,207,235,50,123,158,19,244,140,177,128,196,107,156,189,67,35,133,109,100,249,143,150,193,239,63,122,248,225,131,218,175,149,145,135,142,61,
1,120,223,226,253,195,207,34,254,30,124,255,141,60,111,120,238,209,51,51,186,134,240,185,224,159,197,231,35,42,39,243,60,111,132,20,42,90,165,20,
59,30,143,22,66,176,211,233,244,232,62,195,235,19,143,167,95,235,248,92,246,227,51,77,211,122,79,163,55,96,158,103,203,57,111,20,90,55,102,112,
155,108,136,140,188,98,168,76,161,245,141,138,53,223,3,190,47,120,76,249,185,176,103,229,179,34,197,202,192,72,41,192,245,240,179,114,239,26,195,239,
129,207,7,86,150,71,247,7,42,250,159,199,83,140,207,27,86,212,221,219,136,247,14,190,182,44,203,198,192,240,255,113,159,142,199,227,41,29,14,135,
31,150,82,178,63,32,217,186,98,87,10,91,157,252,128,98,205,119,164,225,161,69,200,22,35,107,59,35,55,29,91,122,108,29,60,181,143,236,234,229,
139,108,116,225,176,21,50,90,39,187,146,56,164,178,183,159,168,172,224,133,129,219,29,29,83,118,137,226,254,160,139,206,31,254,236,150,230,239,61,10,
149,140,132,197,158,7,104,180,12,239,187,31,19,116,97,225,57,240,7,13,107,237,120,222,81,137,25,221,100,248,157,241,56,162,245,195,231,130,93,242,
254,0,69,55,60,43,49,124,110,80,209,96,15,10,186,230,88,169,230,112,210,232,92,225,53,137,22,128,31,15,124,120,177,91,114,244,61,121,189,172,
128,177,215,132,5,63,135,5,71,159,193,117,162,112,198,227,58,77,211,230,24,243,125,129,10,226,200,99,199,86,188,63,195,240,251,225,245,195,110,114,
126,62,241,241,225,125,25,25,69,254,208,61,30,143,27,69,9,207,209,94,168,3,45,54,188,70,121,63,80,224,250,61,194,215,0,30,11,246,30,249,
242,163,231,135,95,63,57,103,59,28,14,155,123,117,164,32,185,144,99,151,61,90,195,254,62,174,11,239,23,60,126,254,157,217,184,99,99,3,159,1,
252,61,80,233,244,109,143,228,210,40,180,199,247,3,174,155,215,143,247,11,126,71,124,222,242,126,142,194,191,124,255,143,206,59,63,79,209,96,65,239,
2,26,64,163,240,60,43,181,184,63,57,231,146,94,188,120,241,195,121,158,51,158,64,62,97,123,43,247,11,29,99,140,163,184,224,72,211,195,131,201,
219,27,9,240,209,205,63,18,172,120,64,93,27,195,135,1,11,20,62,81,252,64,231,239,197,251,200,255,163,251,22,247,119,20,191,27,9,36,188,97,
249,129,138,199,208,255,198,135,1,94,136,248,57,60,39,44,68,249,194,227,117,240,77,195,199,111,164,84,177,82,192,194,5,31,104,254,80,198,239,129,
223,199,247,7,247,11,191,203,232,65,206,55,219,232,225,206,223,153,63,199,223,125,180,14,180,2,249,60,142,60,5,252,157,120,123,163,7,30,95,39,
252,157,248,179,126,205,163,199,135,143,129,11,9,118,157,250,195,123,79,208,242,254,241,62,250,67,209,21,119,22,92,28,190,65,107,209,247,129,227,162,
163,208,25,43,232,184,255,163,251,114,100,89,225,61,197,94,30,86,198,70,215,129,191,183,44,203,106,56,185,85,205,174,89,252,156,31,95,244,112,176,
160,96,1,137,251,133,199,207,127,187,181,239,199,179,148,178,201,179,64,65,229,175,113,232,205,159,91,248,157,89,89,194,231,52,123,137,217,0,194,207,
177,247,112,116,29,225,243,104,164,224,140,174,245,105,154,30,157,191,207,50,2,240,152,142,132,53,239,255,72,174,225,121,228,103,26,190,143,30,64,252,
46,190,126,87,128,89,214,160,1,198,185,75,35,227,144,115,7,70,97,13,148,225,112,221,148,116,60,30,127,216,90,203,35,235,20,227,19,124,81,242,
197,57,210,162,246,30,102,180,19,187,218,26,174,19,133,38,159,80,222,231,81,94,1,107,115,163,196,32,62,201,120,145,240,133,142,15,98,214,18,71,
241,45,126,136,243,131,124,148,8,137,90,223,232,38,24,89,46,28,203,28,197,199,216,165,197,223,3,247,31,227,131,156,152,180,231,130,28,105,197,163,
80,12,47,255,84,104,102,116,61,141,242,36,70,214,193,40,185,143,143,55,42,33,24,194,25,61,156,57,63,130,31,70,163,164,181,81,188,153,149,30,
22,214,30,231,70,101,111,116,204,89,208,140,238,141,167,30,200,35,225,55,178,104,70,215,199,40,127,128,227,238,123,9,172,44,212,241,58,227,80,6,
43,51,172,188,238,121,160,248,123,160,215,129,99,177,124,190,71,30,172,209,195,149,147,138,71,203,140,142,19,42,193,163,123,16,221,226,252,204,24,121,
100,81,233,228,109,177,87,16,159,11,252,124,117,151,49,122,108,252,58,196,112,192,200,152,98,195,135,173,106,126,190,61,101,88,249,246,247,146,182,71,
138,49,123,175,249,188,241,231,80,144,63,37,119,70,207,2,95,23,11,127,190,222,241,158,70,165,231,41,99,140,175,121,60,6,248,25,206,251,26,229,
184,176,130,0,30,184,146,110,111,111,127,88,74,201,35,203,27,191,216,158,224,222,115,209,141,18,206,70,150,233,232,130,225,7,33,158,12,118,151,251,
126,140,66,16,163,188,1,182,98,71,150,194,94,230,250,104,127,71,97,2,190,40,209,245,184,247,32,29,101,222,243,5,195,239,113,92,110,47,91,126,
20,118,216,11,39,140,30,162,108,233,143,18,142,248,156,239,185,244,70,202,207,200,53,55,58,22,35,107,120,164,12,240,245,197,94,7,188,137,80,193,
101,151,27,62,220,81,129,66,171,133,175,129,189,132,63,244,12,96,184,99,228,162,31,185,129,247,114,0,70,33,45,86,148,81,185,25,229,148,140,42,
119,216,42,27,85,219,96,110,5,38,191,142,92,240,35,165,97,228,34,29,229,10,160,208,195,12,121,78,204,66,33,190,23,211,31,229,27,140,242,106,
70,110,100,188,151,57,199,100,100,228,160,187,30,31,216,252,92,60,28,14,155,76,125,204,17,193,107,196,45,116,63,206,252,44,97,151,252,232,217,201,
113,249,81,2,43,42,30,248,93,208,235,193,138,11,158,19,246,86,162,231,139,21,125,116,217,179,133,140,215,139,231,45,140,188,148,163,227,142,130,113,
228,41,102,47,28,122,197,92,153,199,107,138,175,173,145,145,56,242,234,114,146,40,203,141,145,1,133,222,180,81,245,209,83,73,228,120,205,115,8,213,
19,147,225,252,150,60,138,135,115,210,21,187,197,246,52,120,214,94,71,235,28,149,176,241,58,49,219,22,195,12,124,16,208,123,48,42,19,26,9,249,
207,83,242,193,66,131,19,150,70,15,107,22,142,120,241,113,236,102,79,248,115,28,19,75,119,80,32,162,86,135,73,117,163,44,82,142,93,115,38,47,
91,64,152,56,194,239,63,101,61,178,48,96,13,116,164,141,98,102,54,198,35,71,185,27,252,0,29,101,65,227,141,141,223,19,143,227,72,9,28,133,
85,120,189,126,47,184,0,26,37,163,113,57,24,11,146,145,123,116,148,251,194,215,32,91,148,190,143,232,174,231,247,249,158,96,175,6,123,131,70,137,
174,124,253,162,240,225,36,38,76,78,98,235,150,147,30,241,152,185,64,229,235,23,61,51,236,86,231,123,140,143,57,122,100,70,30,31,183,112,89,88,
236,89,100,152,165,61,242,60,161,82,176,167,196,113,24,8,45,108,72,202,178,243,249,188,201,39,24,121,14,248,251,160,149,137,207,45,220,167,145,181,
62,74,212,244,253,62,30,143,155,251,17,239,165,158,65,254,200,147,21,99,180,195,225,176,81,16,70,101,177,163,178,89,246,240,97,118,189,111,115,148,
132,58,74,6,247,243,238,57,13,123,213,103,168,28,115,245,7,43,203,248,28,27,221,223,120,111,160,113,193,74,46,95,71,28,94,97,69,12,21,1,
206,153,26,85,172,224,243,151,143,205,72,145,72,55,55,55,63,108,173,229,189,132,149,81,156,108,100,25,242,197,197,55,233,200,189,198,2,148,173,4,
180,202,246,44,241,145,119,129,203,39,208,226,197,135,13,239,215,94,114,9,11,145,81,157,54,31,151,145,203,127,47,230,207,30,15,246,190,140,4,214,
83,214,40,107,208,168,40,141,180,213,81,105,207,72,137,219,75,150,218,115,201,62,149,221,62,242,74,112,213,197,83,177,91,222,46,91,187,252,240,231,
155,154,227,169,220,255,130,31,162,252,0,216,83,130,247,122,85,240,245,134,137,60,35,129,189,87,2,200,125,50,70,225,141,145,183,106,47,214,190,151,
236,58,18,92,44,116,71,231,119,47,158,250,84,233,234,40,172,232,66,213,179,214,71,153,245,236,138,69,75,19,61,149,163,36,45,206,91,224,4,178,
145,39,139,123,53,176,149,205,89,248,236,125,65,165,8,175,1,220,174,111,239,112,56,88,206,249,209,123,232,134,231,152,249,200,213,204,113,108,60,127,
88,41,128,174,118,223,127,255,223,203,89,57,63,3,143,55,26,0,88,62,232,159,29,61,191,189,154,103,47,25,16,247,121,228,217,114,1,143,223,145,
19,34,71,198,10,27,109,24,98,193,123,21,175,193,81,162,240,232,249,55,202,237,225,235,15,189,138,35,79,236,40,148,140,159,101,69,5,239,101,206,
35,224,251,15,75,2,167,105,42,121,154,166,77,249,0,55,124,224,6,20,108,77,162,182,198,194,151,19,93,246,178,244,241,1,205,153,186,35,237,119,
148,120,55,138,93,143,92,202,120,209,143,146,124,216,74,229,88,209,200,229,139,89,236,163,242,198,167,50,214,71,90,225,200,109,57,138,47,97,25,222,
168,78,157,133,6,95,204,123,229,109,163,125,27,85,15,140,132,0,111,107,100,97,239,229,48,96,217,210,232,102,194,120,29,43,150,120,225,227,57,99,
235,193,27,99,184,75,17,247,149,191,43,11,115,86,34,70,177,224,167,106,155,247,44,123,254,174,163,234,12,174,150,192,253,70,215,39,159,27,182,224,
217,35,199,10,40,123,10,230,121,126,100,45,241,67,217,45,159,145,130,189,87,91,62,218,71,78,90,194,76,102,190,110,57,227,222,75,233,70,214,15,
30,35,252,62,152,137,143,251,207,15,115,52,106,252,103,84,38,200,241,89,126,14,225,243,149,207,241,94,5,194,40,225,149,147,87,241,187,226,253,55,
74,196,197,38,79,44,196,71,161,153,167,12,29,244,6,241,185,62,28,14,143,188,47,28,243,103,3,102,20,78,246,60,152,145,80,245,36,70,14,17,
237,229,3,140,26,242,96,78,200,40,148,48,10,175,236,133,156,71,141,194,70,229,148,35,47,27,63,87,240,26,241,239,58,207,243,186,14,244,212,226,
115,17,19,81,89,241,225,106,162,82,138,165,151,47,95,254,112,89,150,188,87,46,199,150,198,94,233,20,63,48,49,169,100,148,168,196,49,194,81,121,
200,40,35,127,164,205,241,195,100,175,66,96,84,162,50,138,213,238,197,252,247,26,53,140,74,252,158,202,37,96,109,31,181,213,81,102,56,63,140,240,
97,253,148,181,199,46,36,214,136,247,26,107,140,180,205,81,140,105,175,100,114,228,38,27,53,101,26,101,114,143,154,29,141,174,143,81,76,122,212,24,
101,164,228,177,50,138,215,40,30,35,124,176,160,2,201,22,32,255,102,47,3,247,62,24,121,174,208,50,227,220,128,209,245,61,122,176,161,192,67,247,
235,200,83,196,165,141,156,91,194,231,109,148,52,203,161,184,61,97,230,215,224,94,222,8,246,118,24,37,95,62,117,93,140,148,179,61,37,106,148,172,
56,202,144,231,48,5,187,210,71,94,58,12,79,140,114,37,120,157,124,61,96,51,23,60,175,163,46,160,24,6,25,133,124,246,20,28,12,113,141,234,
217,71,157,84,57,76,135,158,179,61,111,34,39,28,143,42,113,56,198,62,42,129,246,253,228,28,141,81,79,139,145,183,106,207,243,200,229,138,104,68,
177,210,205,161,70,12,187,97,14,4,231,107,140,26,72,113,206,3,191,207,207,83,188,175,176,4,19,159,157,88,219,143,125,104,248,185,224,175,61,74,
2,124,249,242,229,15,107,173,153,179,221,217,237,204,201,61,35,11,122,84,171,59,18,230,123,53,217,123,101,36,123,194,124,111,185,167,106,94,159,114,
5,141,172,223,81,242,200,94,98,227,40,177,137,133,59,91,12,28,54,224,7,215,40,155,127,47,107,244,169,210,37,244,50,140,186,151,125,158,164,200,
81,19,36,174,81,197,7,35,39,24,141,202,230,62,171,2,132,5,52,62,252,70,221,27,185,221,243,40,118,204,46,185,145,34,192,141,66,184,98,2,
31,250,163,82,202,65,103,195,134,15,250,189,115,48,202,228,101,97,240,84,152,133,5,212,83,225,150,61,55,61,231,128,176,251,24,31,40,32,132,195,
72,105,226,135,234,168,218,101,148,67,129,9,75,163,48,198,94,184,142,173,81,204,65,24,229,165,236,245,57,225,220,12,190,14,216,171,194,150,27,30,
67,188,127,209,66,125,42,115,155,45,213,145,18,50,202,133,114,33,129,221,248,98,140,118,60,30,31,109,195,63,135,49,121,126,230,115,151,58,78,32,
228,70,96,163,68,79,52,66,246,42,85,70,247,60,87,124,112,217,160,43,142,232,233,192,144,195,40,100,234,223,155,13,26,150,65,163,10,22,238,5,
193,134,37,230,186,176,44,98,15,8,135,57,56,4,131,30,79,238,156,201,158,177,81,67,60,86,60,89,81,237,235,47,153,221,89,188,19,156,133,200,
46,145,145,210,176,23,175,99,151,150,187,119,208,117,51,234,142,54,186,248,252,130,117,203,97,148,168,199,49,89,238,32,197,90,20,215,82,142,226,58,
44,140,49,142,59,242,80,140,202,223,70,221,167,176,193,11,11,179,81,183,50,140,161,225,141,190,167,68,141,178,245,241,124,115,194,10,54,57,97,65,
204,110,95,172,231,231,86,149,57,231,117,61,222,150,118,212,80,134,31,130,236,138,231,190,236,159,21,239,134,227,221,48,102,142,121,14,35,37,114,160,
208,5,88,79,96,239,6,183,3,70,215,40,185,171,3,94,55,232,190,100,161,50,234,9,62,178,246,246,148,69,22,214,163,7,10,222,87,163,14,117,
211,52,173,238,242,81,162,29,182,11,31,9,28,22,100,163,146,84,46,57,99,165,10,172,208,134,10,208,168,164,137,42,45,194,168,102,26,207,215,200,
218,199,107,109,228,122,31,181,32,71,203,125,175,250,228,41,15,23,231,214,240,125,143,185,7,220,60,12,159,131,40,108,241,249,48,42,67,228,90,122,
110,95,60,186,231,89,104,249,246,185,163,230,104,30,201,168,66,129,61,86,232,41,112,247,244,168,111,198,94,21,203,40,230,238,207,34,63,38,190,191,
254,28,226,42,1,79,58,223,235,29,49,202,147,241,109,96,66,43,39,62,239,181,49,30,181,84,230,115,132,115,21,176,154,195,149,24,127,111,212,29,
17,239,73,246,138,174,114,244,163,143,62,186,95,150,229,200,150,38,63,212,216,173,132,110,51,252,34,163,56,56,119,121,219,171,32,112,173,127,207,197,
245,84,91,207,189,86,156,156,192,197,117,223,79,205,48,216,115,55,115,133,1,183,123,228,204,123,212,52,71,177,207,145,139,18,31,24,120,97,142,170,
39,248,38,216,115,89,238,37,144,177,66,195,154,227,94,34,206,232,33,186,151,51,192,3,102,208,67,0,199,176,13,20,153,192,86,249,168,23,3,135,
100,70,30,169,145,37,204,195,80,70,55,44,223,96,156,196,7,215,134,43,27,53,198,216,106,173,53,132,208,204,172,45,203,82,99,140,237,162,7,180,
114,121,235,242,153,24,99,25,120,99,98,23,100,110,89,183,90,107,136,49,166,90,107,131,107,44,132,254,207,72,136,208,181,209,232,190,106,164,56,132,
254,127,67,161,128,231,162,95,39,238,205,8,151,221,143,45,132,16,205,44,248,79,87,156,66,107,205,255,94,63,63,178,174,249,58,67,161,141,15,109,
182,182,209,227,50,170,94,226,140,247,81,200,203,13,17,87,106,250,67,189,113,226,26,54,240,161,103,89,192,36,56,78,208,98,69,136,7,128,121,2,
34,42,226,79,37,57,231,156,109,158,231,117,89,124,86,112,188,28,19,191,88,113,67,197,146,103,5,160,242,130,86,53,87,134,141,102,67,176,119,99,
148,239,224,249,24,28,250,244,231,196,178,44,118,115,115,179,155,35,229,127,179,215,130,43,78,216,21,207,74,23,123,39,71,51,49,248,217,60,207,243,
234,157,114,227,134,195,147,92,122,203,222,82,220,95,60,182,152,112,137,2,28,219,147,163,242,119,58,157,54,6,18,230,28,160,50,203,74,101,255,14,
167,60,210,114,208,90,96,55,238,40,123,124,52,144,103,212,132,99,84,183,60,234,103,207,237,37,217,242,67,69,128,123,254,115,127,244,81,2,225,168,
140,104,111,122,32,186,119,70,9,121,163,196,18,188,121,208,138,222,43,151,228,99,203,177,57,124,192,161,197,232,15,174,209,52,46,46,73,227,137,120,
120,129,250,141,200,153,190,123,61,245,253,1,137,223,31,215,207,110,75,246,220,128,70,30,72,217,11,60,205,12,30,72,141,19,168,114,206,205,204,26,
220,44,13,20,149,26,66,168,93,88,214,139,110,81,107,191,174,75,223,167,210,111,134,165,159,135,165,148,82,91,107,75,107,173,180,214,90,8,161,116,
197,164,134,16,252,160,182,190,238,10,15,138,165,191,94,250,178,75,140,113,41,165,44,102,86,250,235,37,132,176,148,82,74,191,46,107,107,173,244,123,
168,193,117,133,130,63,180,214,82,23,172,214,90,139,33,132,212,151,13,240,16,137,28,78,35,107,179,121,24,226,113,33,67,179,174,152,184,98,81,125,
127,72,241,139,125,59,1,158,13,201,204,252,245,28,66,8,49,198,220,247,63,95,254,141,185,31,155,84,107,77,244,144,117,5,38,186,210,80,107,109,
49,198,16,66,200,253,239,228,159,77,41,197,16,66,238,205,203,114,107,45,182,214,162,153,165,82,74,236,138,72,44,165,132,156,115,116,225,28,66,136,
112,205,198,209,44,139,90,107,128,123,56,140,166,168,113,232,8,45,124,78,60,3,23,111,99,193,51,106,119,221,31,214,129,155,128,141,158,95,163,18,
56,142,129,143,146,173,217,211,199,101,183,172,156,161,167,10,149,168,156,179,157,207,231,71,134,212,200,83,195,2,21,7,57,249,243,220,141,156,211,233,
100,41,165,77,78,8,10,74,206,213,192,76,253,145,226,195,237,184,217,69,206,10,17,27,7,163,129,87,232,73,99,175,40,134,2,216,64,24,149,254,
178,194,134,251,196,19,39,121,127,216,107,58,242,2,140,188,37,190,141,105,154,44,179,85,197,37,54,79,101,225,239,37,35,249,78,224,184,203,81,86,
242,94,67,156,209,73,231,126,212,152,249,203,177,35,212,68,249,59,96,217,213,40,121,108,228,154,27,105,186,248,93,49,49,100,47,225,113,164,28,141,
226,141,35,23,239,168,70,148,107,220,247,42,35,80,11,231,50,37,95,148,19,194,70,15,153,82,74,64,197,163,214,26,56,87,100,84,111,204,158,131,
65,34,84,189,156,234,82,204,236,92,74,57,133,16,78,181,214,179,153,249,239,185,11,226,5,206,77,61,159,207,133,92,253,75,223,135,98,102,40,200,
23,51,91,250,107,197,204,106,140,113,169,181,54,51,91,90,107,181,148,82,82,74,165,11,237,210,5,122,117,193,109,102,190,173,122,217,133,218,204,172,
197,24,107,189,124,201,86,107,45,49,198,210,255,159,83,74,46,236,125,251,190,158,214,21,3,23,202,165,175,215,186,160,143,102,22,210,54,3,201,133,
220,250,127,74,41,246,215,63,139,6,235,94,13,232,126,238,91,41,165,217,23,195,247,209,247,47,197,24,93,17,200,221,75,17,205,44,185,242,146,82,
202,253,26,10,240,249,205,62,245,247,252,59,249,114,217,149,1,51,75,253,119,54,179,41,165,148,187,210,49,245,215,167,214,90,74,151,152,129,47,159,
186,130,145,251,126,88,87,24,34,88,238,113,154,166,212,175,163,156,82,138,173,181,41,132,144,90,107,41,132,48,245,239,148,187,130,145,91,107,169,43,
33,201,247,187,148,18,47,58,84,8,181,214,48,77,147,43,109,129,67,132,220,156,135,19,70,201,88,104,124,255,143,188,144,165,148,128,86,62,231,76,
184,112,221,203,15,122,170,233,19,55,85,194,140,116,174,132,26,37,23,142,148,30,158,251,129,198,220,200,122,223,243,220,141,194,89,220,160,10,61,45,
40,152,121,210,234,104,154,40,26,155,35,175,213,168,60,16,59,40,142,42,51,120,170,32,91,231,163,190,40,248,188,199,112,234,158,183,19,191,35,122,
5,54,61,44,70,238,231,81,183,56,110,79,203,138,192,168,246,146,107,186,113,221,126,1,237,205,233,30,37,226,97,73,23,206,30,31,133,21,246,38,
243,225,132,180,81,98,17,199,232,71,51,169,185,87,193,222,196,38,20,128,156,95,192,202,208,72,107,102,205,118,84,98,231,110,221,61,109,27,99,217,
28,23,238,55,108,120,170,97,9,221,116,181,214,90,250,79,237,22,237,220,5,223,210,5,112,117,203,122,167,33,81,13,33,148,101,89,102,51,59,199,
24,223,214,90,239,106,173,111,106,173,119,165,148,55,173,181,55,173,181,251,214,218,91,51,155,93,9,64,97,233,2,184,255,84,23,114,41,165,185,148,
82,221,234,238,130,119,1,37,195,133,109,65,129,76,2,218,151,153,189,124,22,133,38,8,213,66,86,245,210,143,93,233,10,65,117,133,1,246,177,145,
53,62,178,204,221,178,119,33,216,64,9,88,255,119,203,223,190,56,141,214,241,69,4,127,35,165,36,152,89,128,125,245,215,86,229,160,135,64,92,65,
104,180,174,52,248,14,46,176,91,255,237,202,70,234,255,39,80,2,38,51,243,159,220,149,142,156,82,74,165,148,156,82,10,253,189,85,113,105,173,197,
30,198,240,245,6,247,34,116,79,196,212,189,11,57,231,156,91,107,83,140,113,234,2,127,234,10,199,161,43,9,185,239,195,161,181,150,67,8,57,198,
152,67,8,249,116,58,229,16,66,42,165,164,190,206,232,30,145,90,171,127,7,223,70,78,151,155,49,181,214,98,173,53,246,191,67,8,33,160,53,59,
18,126,28,26,225,216,125,207,231,104,232,18,30,52,128,11,248,220,70,43,22,91,18,251,61,61,207,243,166,33,16,10,29,44,185,230,24,61,123,66,
57,161,20,159,23,152,39,198,33,76,22,160,30,15,223,171,150,97,131,208,13,212,209,224,40,44,63,28,77,196,197,166,68,236,129,65,163,144,115,99,
70,121,53,163,49,209,163,18,115,12,231,160,194,52,242,42,63,213,201,118,83,9,193,86,229,83,229,128,163,88,44,55,97,225,172,114,214,40,185,189,
240,40,28,192,46,126,126,221,93,82,199,227,241,209,12,241,81,221,54,39,222,112,95,108,22,244,163,90,244,145,165,62,74,18,228,57,214,35,183,15,
223,40,180,124,227,196,31,216,175,48,56,55,97,212,155,254,137,22,191,237,226,185,110,213,204,202,249,124,94,186,21,187,132,16,106,8,97,169,181,206,
33,132,249,124,62,207,93,8,158,91,107,167,82,202,57,132,112,42,165,156,106,173,167,24,163,91,236,103,51,59,119,107,122,169,15,102,127,27,120,2,
220,37,126,191,44,203,201,204,222,132,16,238,106,173,175,75,41,175,205,236,141,153,221,153,217,201,183,13,194,185,130,165,108,3,1,188,186,245,65,224,
142,4,111,251,12,183,248,159,55,123,251,84,76,108,20,133,174,120,68,82,62,66,175,74,136,253,119,130,227,26,205,44,46,203,18,240,127,80,90,226,
64,209,88,189,14,102,150,83,74,7,51,59,244,215,14,49,198,3,42,33,49,198,169,148,50,117,239,192,186,158,238,209,201,61,52,146,205,236,208,149,
137,41,165,116,12,33,28,204,236,104,102,135,148,210,33,132,112,12,33,28,98,140,135,82,202,212,61,17,174,144,28,82,74,30,2,73,125,91,174,60,
132,174,108,4,15,171,245,231,82,64,129,59,234,46,71,97,192,198,157,40,193,219,23,92,224,178,183,193,159,59,30,159,198,68,209,243,249,188,10,80,
236,201,224,198,28,238,207,40,127,106,148,253,206,9,153,248,124,197,80,50,122,48,57,244,50,50,36,81,238,160,245,63,106,104,53,74,162,231,176,3,
86,45,96,206,21,247,218,192,4,63,78,164,63,28,14,118,62,159,31,201,223,81,31,23,174,240,64,207,131,239,103,30,197,180,184,86,121,228,10,199,
146,174,209,144,130,81,217,194,168,20,8,203,162,48,78,53,154,30,134,66,117,84,110,179,231,121,224,58,86,46,209,225,196,13,110,59,59,82,4,184,
132,135,167,38,114,185,154,187,169,71,147,251,60,33,172,111,59,176,114,68,49,186,234,2,60,132,80,221,157,237,150,107,41,165,228,156,215,120,115,79,
56,155,107,173,231,214,218,220,90,59,183,214,206,49,198,185,181,118,174,181,158,250,239,115,107,237,108,102,231,16,194,185,181,118,191,44,203,185,181,118,
50,179,83,107,237,190,214,122,159,82,58,153,217,105,158,231,123,51,187,239,110,123,87,20,150,254,59,244,191,219,142,229,89,187,128,119,203,222,133,125,
25,9,245,175,90,168,124,133,2,253,175,148,48,254,115,80,142,240,122,250,42,149,14,12,81,164,254,63,43,14,248,19,143,199,99,122,243,230,205,234,
197,152,166,105,106,173,77,61,108,113,232,66,255,216,149,137,99,140,241,166,181,118,236,130,254,208,149,5,255,57,182,214,14,41,165,67,107,205,149,135,
213,35,210,61,17,30,22,201,57,231,212,21,18,87,34,166,190,157,28,66,152,60,92,18,99,204,49,198,212,67,32,33,198,24,248,217,139,6,6,181,
44,111,108,156,120,78,131,63,215,231,121,94,5,169,231,2,112,182,58,134,3,208,227,48,114,179,115,156,30,149,155,213,218,32,197,130,61,209,163,234,
14,108,35,61,74,4,29,149,144,238,141,238,117,47,201,104,170,46,87,177,140,194,194,152,152,204,93,73,71,29,255,216,104,116,111,247,94,85,70,248,
230,55,191,121,127,58,157,142,163,246,159,163,49,143,123,93,1,185,131,32,199,167,71,90,202,83,239,161,219,127,148,201,205,39,97,20,74,240,170,2,
92,158,147,239,70,3,110,70,19,4,209,42,167,207,180,39,74,255,194,94,221,51,55,89,113,203,185,11,237,217,204,206,181,214,115,173,117,54,179,37,
132,112,95,107,157,91,107,167,90,171,255,204,102,118,15,130,125,9,33,204,165,148,185,181,54,119,75,254,220,215,55,187,229,222,45,246,123,95,79,41,
101,206,57,159,67,8,231,101,89,78,203,178,156,65,56,159,193,10,63,119,1,189,144,176,126,110,75,58,72,248,138,191,96,138,72,187,226,254,134,65,
152,3,189,14,30,222,56,152,217,33,231,124,232,33,135,201,204,142,16,130,56,164,148,114,140,241,208,189,1,83,247,64,184,224,119,143,131,43,18,55,
49,198,99,140,241,198,204,142,57,231,155,16,194,77,74,233,166,181,118,152,166,233,104,102,55,190,188,153,77,49,70,15,117,172,30,135,156,115,224,103,
248,168,92,188,191,223,48,131,31,148,136,128,134,31,198,175,247,250,152,112,158,211,104,18,227,72,86,177,71,97,52,7,96,47,81,27,147,177,185,83,
223,104,46,196,94,41,182,199,249,177,13,49,135,74,184,28,117,158,231,213,67,224,222,23,47,153,68,57,138,198,238,60,207,143,218,142,67,30,216,41,
239,117,242,27,53,156,64,65,201,158,2,174,251,31,149,31,140,90,37,114,255,106,255,114,163,114,18,127,205,227,51,152,73,138,217,156,79,141,117,29,
185,222,49,153,15,47,82,78,138,140,49,6,92,103,95,54,112,54,41,43,42,181,214,146,82,90,90,107,165,91,203,167,46,220,223,46,203,114,111,102,
111,75,41,119,173,181,59,255,187,148,114,111,102,111,67,8,167,121,158,239,75,41,247,33,132,211,178,44,247,61,73,238,228,9,115,165,20,79,148,115,
75,124,238,49,118,183,200,209,66,95,200,218,94,122,108,176,62,163,139,57,188,227,3,86,66,91,252,101,82,248,222,229,122,71,47,198,242,121,62,232,
150,179,135,47,192,3,17,231,121,78,164,76,36,12,95,116,37,98,234,191,143,41,165,27,255,221,90,187,153,166,233,38,132,112,219,90,187,137,49,30,
83,74,55,33,132,155,16,194,77,206,249,182,43,11,183,49,198,155,148,210,109,8,225,152,82,186,237,235,56,198,24,111,106,173,238,185,72,189,146,35,
231,156,99,207,9,8,254,76,197,50,191,105,154,70,35,139,27,11,101,127,230,242,243,25,133,30,87,38,160,119,152,7,80,113,136,214,221,241,40,35,
184,194,1,61,23,24,78,224,114,225,209,236,16,148,173,156,192,205,227,223,71,211,36,217,234,231,62,62,92,245,192,165,167,92,46,157,89,16,115,22,
250,200,98,222,43,49,193,47,199,157,229,120,122,152,123,13,70,205,23,110,111,111,87,77,198,59,88,97,83,14,236,229,206,115,8,120,36,237,160,33,
72,27,132,6,2,121,59,194,94,19,35,143,161,247,88,253,82,107,93,106,173,243,253,253,189,199,206,207,165,148,251,214,218,185,11,236,83,107,205,133,
252,219,101,89,238,107,173,119,102,118,215,5,253,167,173,181,55,158,8,23,66,184,43,165,188,13,33,220,117,75,252,158,220,229,51,9,241,186,19,239,
190,230,67,173,253,5,124,8,11,241,87,65,233,8,95,96,91,245,29,195,31,171,242,80,74,73,102,150,231,121,118,143,195,17,126,31,115,206,183,173,
181,27,51,187,77,41,221,246,240,196,139,156,243,139,214,218,77,8,225,182,43,15,47,66,8,183,102,118,147,115,190,237,74,194,109,140,241,38,198,120,
107,102,55,49,198,99,247,68,28,123,245,136,135,39,82,47,215,92,67,44,236,238,102,65,222,5,91,27,140,166,14,152,232,205,77,178,176,108,147,59,
20,114,111,26,246,36,112,51,54,127,141,243,17,252,243,104,161,243,204,10,46,155,116,99,22,219,11,191,120,241,194,142,199,227,176,55,13,135,167,185,
116,116,47,33,125,245,66,127,227,27,223,184,63,159,207,71,108,11,201,37,24,156,225,207,141,105,184,188,204,173,120,204,202,228,172,118,63,89,163,46,
115,156,148,194,245,205,163,113,150,176,223,141,92,61,97,111,186,32,29,248,234,101,92,189,124,108,49,51,119,173,207,30,31,175,181,190,117,215,121,119,
163,223,151,82,238,151,101,185,111,173,189,237,217,235,119,173,53,143,155,191,105,173,221,151,82,222,130,224,127,107,151,68,183,183,253,231,30,4,252,98,
15,89,234,237,202,15,19,9,107,33,126,57,195,31,95,182,244,211,189,11,238,69,240,159,27,51,187,205,57,223,116,69,225,69,74,233,69,140,241,182,
181,118,27,99,116,101,224,166,123,17,110,66,8,183,221,107,112,219,67,17,71,187,228,63,28,91,107,199,148,210,109,206,249,216,90,243,68,75,15,97,
172,33,8,235,253,47,184,245,54,186,209,189,147,36,198,213,115,206,1,189,217,104,152,114,86,126,107,205,206,231,243,42,243,56,209,218,101,21,231,196,
213,90,87,129,143,67,122,216,101,207,22,251,168,188,241,246,246,214,110,111,111,237,112,56,108,154,252,160,203,223,183,129,235,68,25,201,237,182,167,105,
58,101,212,138,184,188,130,123,49,143,134,110,96,98,222,225,112,216,88,230,60,224,194,221,87,238,130,193,152,15,39,228,61,106,89,8,203,248,103,61,
169,142,202,220,194,78,155,221,101,158,231,213,5,222,147,220,238,205,236,109,173,245,173,153,221,187,27,190,181,118,63,207,243,189,11,121,23,224,33,132,
83,255,220,219,16,194,219,94,182,246,214,204,238,67,8,247,33,132,183,61,57,206,45,118,140,165,115,236,252,26,22,129,132,187,16,242,68,92,195,227,
215,224,217,53,119,163,101,47,60,225,61,43,48,244,112,28,252,220,244,240,193,77,140,241,166,148,114,147,82,186,233,10,192,141,43,19,221,227,128,10,
196,139,148,210,109,74,233,133,123,36,250,239,99,95,151,87,99,228,16,66,90,150,37,240,140,24,238,7,227,189,48,176,234,204,27,94,97,227,156,251,
251,251,97,46,2,231,42,120,108,158,7,66,113,25,35,26,209,108,160,226,58,207,231,243,163,50,62,44,245,28,205,108,192,38,116,236,205,95,203,0,
121,42,19,106,54,108,41,143,194,2,190,209,195,225,176,182,236,68,129,207,73,22,232,130,240,29,199,152,12,123,29,168,211,160,199,230,3,118,142,235,
219,108,221,114,63,181,214,230,82,138,187,218,223,182,214,238,150,101,121,91,107,125,83,74,121,99,102,175,151,101,241,122,243,215,181,214,187,101,89,222,
132,16,222,244,207,184,203,222,45,115,23,234,88,154,134,49,117,116,195,191,235,77,215,36,196,133,16,127,129,149,135,240,25,235,240,231,225,220,61,156,
187,235,233,161,135,53,4,81,107,117,207,194,116,62,159,143,211,52,29,151,101,185,73,41,189,88,150,229,22,60,10,47,90,107,47,123,200,225,69,107,
237,165,153,189,8,33,188,236,138,193,139,16,194,203,16,194,75,95,62,198,248,34,132,112,240,164,201,158,32,25,189,250,10,61,199,152,75,208,45,240,
246,222,123,239,153,153,217,235,215,175,215,156,48,23,244,92,209,198,249,2,44,79,209,18,199,222,57,156,132,136,158,12,47,171,188,189,189,29,78,11,
229,144,0,143,72,198,57,36,107,191,2,118,57,112,38,61,187,248,71,83,234,166,105,178,105,154,54,181,146,220,27,0,179,47,71,153,151,163,191,225,
192,180,243,249,188,182,71,157,231,185,117,65,127,87,74,121,93,74,249,180,148,242,73,41,229,147,90,235,235,214,218,167,173,181,79,187,251,253,117,173,
245,181,153,121,141,249,167,221,253,254,166,255,188,181,109,156,157,27,196,60,135,80,223,187,193,36,220,133,16,127,85,149,133,207,227,85,120,50,241,209,
147,242,230,121,198,240,67,250,224,131,15,142,203,178,28,166,105,186,89,150,229,182,181,246,34,198,248,162,214,250,210,127,98,140,47,91,107,47,83,74,
47,75,41,47,107,173,174,52,188,108,173,189,106,173,189,44,165,220,154,217,139,24,227,11,187,132,31,14,30,114,88,150,37,183,214,82,206,57,126,250,
233,167,225,207,254,236,207,108,212,30,250,124,62,183,46,171,194,168,68,16,203,255,184,197,250,104,156,253,83,211,82,75,41,118,62,159,237,120,60,62,
202,95,224,142,175,60,27,4,141,107,223,135,71,173,128,209,229,49,234,12,56,26,118,51,26,0,132,25,146,40,216,71,173,116,241,11,224,23,61,157,
78,237,254,254,62,44,203,18,122,137,220,47,74,41,63,43,165,252,216,204,254,216,204,254,172,255,252,212,204,126,110,102,191,232,63,159,130,192,103,1,
143,77,101,36,212,133,16,226,47,174,87,193,215,227,94,133,197,204,236,147,79,62,185,219,89,135,87,61,28,204,236,112,115,115,115,59,207,243,109,107,
237,69,74,233,101,140,241,101,140,241,85,107,237,197,178,44,175,92,49,168,181,190,236,201,139,47,122,168,193,61,11,183,243,60,191,240,48,67,173,245,
54,231,124,27,66,56,212,90,143,33,132,100,102,193,141,223,46,63,155,79,164,228,81,226,163,65,68,123,195,247,208,146,199,220,60,111,3,60,26,120,
52,26,8,199,225,4,76,130,92,115,0,112,3,60,215,121,212,199,222,19,254,158,26,231,138,214,62,122,0,48,38,129,238,127,255,114,247,247,247,171,
224,239,53,236,127,106,102,255,165,153,253,190,153,253,97,255,249,227,254,250,207,186,208,127,99,219,154,245,246,37,47,58,9,117,33,132,248,203,165,44,
160,71,97,233,70,159,221,223,223,179,55,1,251,43,28,237,146,188,120,99,102,55,221,91,224,222,128,23,61,204,240,162,148,242,194,204,94,134,16,94,
77,211,228,97,135,15,166,105,250,218,60,207,239,199,24,191,102,102,31,244,144,195,209,46,161,13,171,181,182,82,74,56,159,207,171,188,244,80,57,135,
188,249,239,81,147,33,20,224,203,178,216,241,120,124,212,18,24,243,3,48,23,143,171,227,214,182,250,163,17,153,35,151,63,143,121,117,119,195,83,99,
20,185,85,48,238,36,42,25,62,5,234,238,238,206,238,239,239,91,111,239,89,186,144,255,79,205,236,31,155,217,127,102,102,255,194,204,126,212,45,254,
215,221,170,111,239,32,224,37,216,133,16,226,175,150,178,240,148,199,22,21,132,79,121,129,82,74,234,249,8,94,233,112,99,102,135,101,89,110,167,105,
122,213,90,123,185,44,203,43,51,251,208,204,222,51,179,143,204,236,235,102,246,113,140,241,227,24,227,119,115,206,223,203,57,127,120,56,28,166,24,163,
29,14,135,118,58,157,194,249,124,182,82,138,29,14,135,71,99,163,121,20,54,55,141,67,33,238,213,117,211,52,89,206,121,109,137,143,131,143,80,182,
98,130,32,134,225,215,16,0,119,33,226,6,10,236,5,64,237,197,199,54,186,182,193,141,13,88,131,97,141,167,181,102,111,222,188,177,79,63,253,212,
51,49,67,63,49,255,145,153,253,123,102,246,255,52,179,127,110,102,127,212,45,253,242,25,39,91,2,94,8,33,164,32,124,25,47,2,86,105,189,237,
50,7,61,8,30,102,240,74,134,15,186,2,240,205,90,235,183,106,173,223,93,150,229,251,102,246,27,57,231,223,156,166,233,175,229,156,143,125,104,82,
91,150,37,156,78,39,171,181,218,225,112,120,36,31,121,124,240,104,218,159,11,114,30,148,196,13,147,184,107,239,168,181,113,198,133,63,143,245,143,2,
220,187,55,97,21,1,106,43,163,47,132,238,255,101,89,236,103,63,251,25,186,105,130,153,253,255,204,236,255,96,102,255,103,51,251,79,236,226,238,127,
99,143,71,154,54,9,121,33,132,16,127,78,94,132,55,118,241,70,255,190,93,114,14,94,153,217,183,204,236,87,204,236,55,151,101,249,193,178,44,191,
147,82,250,157,105,154,126,165,15,109,106,181,214,224,109,125,221,141,63,146,195,216,49,144,13,103,135,219,47,143,70,42,179,252,198,124,133,181,155,15,
103,7,114,242,30,15,197,153,166,201,14,135,195,102,135,121,39,121,134,53,238,224,233,116,178,159,253,236,103,54,207,179,91,253,205,204,254,145,153,253,
111,205,236,31,152,217,127,110,102,159,216,118,78,250,95,212,233,109,66,8,33,126,57,21,132,102,151,220,179,159,246,159,223,51,179,127,106,102,191,97,
102,255,172,148,242,207,75,41,255,170,153,253,173,24,227,251,88,187,127,127,127,111,55,55,55,155,110,184,172,12,12,154,214,109,44,122,148,177,163,106,
3,158,165,128,149,6,25,55,202,109,5,253,53,108,28,192,179,230,49,198,128,2,222,99,21,220,94,49,198,104,119,119,119,214,75,42,92,248,87,51,
251,191,152,217,255,218,204,254,125,51,251,3,187,196,247,191,168,91,71,8,33,132,248,243,80,16,92,26,159,237,146,171,246,39,246,144,188,254,35,51,
251,211,214,218,223,49,179,191,134,225,244,251,251,123,123,241,226,197,70,70,98,142,221,102,3,224,89,71,185,203,198,55,119,3,68,37,1,195,241,25,
63,128,237,128,113,40,1,143,88,116,129,238,165,4,24,107,112,37,0,251,0,224,72,195,121,158,237,167,63,253,169,11,127,179,75,188,229,127,111,102,
255,43,51,251,127,216,37,241,79,115,207,133,16,66,252,101,85,10,60,145,253,71,102,246,99,51,251,175,205,236,199,173,181,63,51,179,255,78,8,225,
175,91,159,22,235,74,192,241,120,220,36,199,243,4,63,140,235,99,247,63,110,105,60,202,41,96,143,193,90,238,207,227,106,121,232,15,183,232,101,77,
196,189,0,110,241,243,178,92,53,240,147,159,252,100,179,156,153,253,31,205,236,127,209,133,255,159,202,210,23,66,8,241,87,68,25,8,118,233,136,248,
255,177,75,175,154,159,219,37,185,112,54,179,127,201,151,241,132,62,28,86,52,202,234,231,70,68,92,137,231,229,127,40,195,205,108,211,173,16,91,250,
103,140,71,96,226,1,247,240,231,225,64,232,122,240,22,192,220,78,216,27,1,249,122,127,242,147,159,120,194,159,187,254,255,175,18,254,66,8,33,126,
9,188,2,63,178,75,114,251,185,181,86,251,212,195,223,113,121,232,131,131,184,53,62,39,243,185,76,245,62,58,216,218,23,21,3,151,195,104,180,59,
46,171,51,118,254,227,141,176,21,111,102,155,158,199,168,93,96,230,191,127,198,219,3,123,191,228,79,63,253,20,133,255,127,106,102,255,75,51,251,15,
36,252,133,16,66,252,21,39,116,15,192,63,236,255,123,51,162,223,176,203,152,249,224,179,113,184,172,15,19,255,208,83,143,22,189,79,225,197,248,63,
134,17,208,43,176,122,0,92,227,64,109,3,5,185,191,134,25,253,236,170,136,49,174,253,0,124,125,56,36,193,204,236,103,63,251,25,214,249,255,169,
153,253,111,186,7,224,143,37,252,133,16,66,252,18,120,3,130,93,170,219,254,97,31,127,252,170,148,242,129,93,26,10,181,101,89,130,119,216,29,213,
240,99,25,61,38,231,99,119,65,238,10,136,225,4,15,17,192,220,128,184,25,249,139,61,134,121,56,16,255,239,45,126,125,7,188,47,128,107,25,158,
36,184,44,139,189,125,251,214,191,252,217,204,254,119,118,169,245,255,67,251,98,61,249,133,16,66,136,191,244,74,192,205,205,205,63,60,30,143,255,192,
46,94,240,123,187,36,5,54,159,168,139,165,123,92,13,224,74,1,38,236,243,184,97,247,212,187,18,128,249,1,171,177,142,174,6,204,28,116,173,193,
5,61,90,251,30,171,24,197,23,120,130,160,153,217,221,221,29,38,254,253,71,93,1,248,231,118,73,132,16,66,8,33,126,169,148,128,55,111,222,252,
169,153,253,223,204,236,155,102,246,93,51,251,87,204,46,33,117,30,198,199,117,252,92,149,199,25,254,254,154,87,241,113,24,192,127,162,175,192,181,2,
108,3,204,61,252,205,236,81,98,31,43,0,158,152,128,59,118,119,119,231,90,207,143,187,240,255,127,217,165,139,82,208,181,32,132,16,226,151,80,9,
48,187,244,8,248,191,247,159,31,187,23,192,75,233,29,204,220,119,33,143,147,6,93,6,243,220,0,30,4,132,147,9,205,46,243,149,31,185,21,112,
133,60,87,24,19,5,89,248,231,156,31,149,36,220,221,221,217,233,116,50,187,184,250,255,61,187,116,249,251,19,58,8,66,8,33,196,47,19,222,43,
224,159,216,165,18,238,31,247,255,67,41,165,161,140,69,67,157,45,121,116,237,243,50,88,25,128,178,122,149,209,216,41,8,147,249,70,189,136,253,117,
92,177,199,254,189,15,128,43,12,238,5,120,251,246,109,171,181,6,187,148,64,252,159,204,236,159,249,151,212,249,23,66,8,241,75,236,5,240,202,128,
127,212,127,126,228,2,26,179,249,209,19,224,130,28,243,4,56,119,15,115,7,184,143,128,135,4,54,30,0,108,58,224,137,5,108,229,163,27,130,53,
13,174,12,48,187,204,98,62,159,207,222,234,247,31,153,217,127,104,151,12,72,89,255,66,8,33,196,133,255,210,204,254,99,187,148,199,23,51,11,163,
94,0,152,120,143,175,143,122,255,187,194,128,97,0,244,2,172,10,0,182,253,245,12,68,116,47,184,139,129,19,255,80,232,231,156,237,230,230,102,19,
99,120,251,246,109,123,251,246,173,217,37,182,241,31,152,217,127,209,149,1,89,255,66,8,33,228,5,184,200,195,123,51,251,127,219,37,12,240,227,46,
151,155,123,2,216,32,103,163,28,91,3,251,123,56,168,143,27,5,173,57,123,46,200,93,17,224,169,127,220,24,8,221,9,88,147,232,125,254,49,57,
176,55,37,104,118,113,251,255,199,221,213,33,235,95,8,33,132,216,242,7,118,153,34,248,95,92,196,239,182,39,15,182,250,197,201,189,40,240,209,56,
247,122,127,92,134,21,129,200,31,244,13,249,70,221,242,119,171,30,181,12,183,252,143,199,227,70,41,232,229,130,109,158,231,96,151,108,255,255,196,46,
227,125,101,253,11,33,132,16,143,189,0,111,205,236,255,107,151,185,1,175,237,210,30,184,185,108,245,208,60,119,233,245,255,177,34,0,189,250,104,204,
243,228,223,236,111,120,210,158,215,235,143,26,16,112,89,32,38,10,226,74,205,204,78,167,147,103,255,255,81,87,0,254,84,231,89,8,33,132,216,229,
95,216,197,99,254,71,102,246,30,123,0,70,165,249,14,38,233,251,44,30,182,248,89,9,88,115,0,208,178,231,58,127,222,24,255,143,35,7,83,74,
150,115,182,121,158,195,249,124,110,118,73,110,248,103,118,137,113,184,182,35,132,16,66,136,173,92,252,185,93,154,228,253,87,238,25,224,82,124,172,241,
247,202,59,204,199,67,183,63,38,237,99,25,255,178,44,151,144,61,10,117,255,16,42,3,248,155,71,20,30,14,135,117,163,180,115,173,199,31,238,250,
151,249,3,223,140,206,179,16,66,8,241,8,239,11,240,251,102,246,123,102,246,166,27,215,13,133,57,202,236,105,154,54,175,121,220,127,158,231,213,3,
224,33,2,44,33,132,4,255,184,153,44,228,26,2,150,20,184,133,239,225,1,238,5,128,213,2,254,217,254,153,159,116,5,224,199,58,183,66,8,33,
196,103,242,39,118,9,5,252,20,95,28,133,223,125,192,207,222,188,30,204,1,192,112,130,123,234,35,247,24,198,100,63,212,44,80,33,240,101,125,102,
0,118,255,235,9,128,161,255,255,71,93,147,121,75,110,14,33,132,16,66,60,224,242,241,19,187,132,0,254,184,203,230,128,114,120,84,18,136,99,129,
93,192,251,236,30,15,15,112,174,94,107,237,146,4,200,77,2,176,159,63,10,121,238,4,232,147,254,60,219,144,90,5,151,254,37,254,208,30,178,28,
165,0,8,33,132,16,251,156,237,18,54,255,145,93,42,231,34,134,217,57,211,159,219,243,163,181,239,33,1,244,14,248,50,61,161,48,110,146,7,252,
3,88,247,207,203,240,56,96,108,86,16,99,108,221,131,240,218,204,254,224,246,246,246,207,116,62,133,16,66,136,207,196,173,253,63,177,75,37,192,219,
46,176,27,134,0,246,90,254,178,181,207,205,251,92,113,112,153,29,185,81,128,91,250,168,113,184,98,192,83,135,48,201,192,153,166,201,204,204,230,121,
254,196,204,254,240,253,247,223,255,185,206,169,16,66,8,241,185,249,89,247,0,124,138,237,245,209,32,71,129,142,114,152,195,3,60,42,24,223,143,152,
89,200,9,4,168,101,224,6,253,253,195,225,176,73,64,64,111,64,41,229,231,102,246,163,191,247,247,254,158,226,255,66,8,33,196,103,227,114,242,117,
247,0,252,4,93,250,216,11,0,189,246,238,185,199,132,126,126,109,117,49,192,144,191,232,147,252,54,47,118,13,99,52,6,24,99,16,158,40,136,153,
136,94,49,80,74,249,83,51,251,227,191,255,247,255,126,213,57,21,66,8,33,62,55,39,187,84,207,253,20,43,243,220,0,231,156,0,148,209,102,182,
9,219,187,167,30,149,3,51,187,84,1,112,143,127,255,48,187,16,112,68,240,38,134,16,163,29,14,7,79,20,108,49,198,16,99,156,67,8,63,182,
75,25,160,153,234,255,133,16,66,136,207,131,79,208,253,169,153,253,172,93,8,104,193,155,109,71,253,122,198,255,238,10,105,158,128,123,16,162,103,249,
251,74,124,33,84,10,176,10,0,227,7,93,131,120,88,217,67,47,226,251,214,218,159,218,195,240,31,33,132,16,66,124,126,126,110,102,63,137,49,222,
119,75,191,185,208,231,158,0,254,58,191,135,201,129,220,11,192,204,30,250,0,184,101,143,189,255,209,101,192,37,4,216,98,112,208,148,224,109,41,229,
167,102,118,167,115,40,132,16,66,124,97,126,97,151,16,192,9,155,236,185,204,246,112,187,187,255,209,3,48,154,228,235,175,175,194,223,103,1,120,235,
95,119,35,240,202,208,117,128,121,0,254,255,96,227,111,90,107,63,177,135,254,255,66,8,33,132,248,252,220,153,217,207,67,8,111,89,248,99,233,61,
54,0,194,193,63,62,39,192,123,255,163,12,95,67,1,56,50,16,203,9,216,93,128,213,0,220,95,24,187,6,246,14,129,119,221,125,113,118,157,64,
231,82,8,33,132,248,220,188,237,30,128,123,156,2,200,137,126,152,148,111,246,80,141,231,114,155,27,8,109,58,250,114,31,0,108,249,139,141,127,240,
117,158,41,140,191,187,118,241,73,107,237,231,102,182,232,28,10,33,132,16,159,27,55,152,207,102,246,139,214,218,107,150,187,174,8,120,126,158,191,238,
249,120,173,181,53,71,143,149,2,28,234,23,241,13,20,252,28,67,64,139,127,148,80,0,35,129,91,41,229,117,140,241,117,255,95,21,0,66,8,33,
196,23,163,216,165,31,192,235,209,155,46,171,241,239,16,194,58,180,207,236,113,63,0,52,236,67,8,150,93,160,231,156,55,125,131,209,125,192,195,130,
112,52,176,107,20,93,17,8,57,231,186,44,203,235,82,202,27,157,63,33,132,16,226,75,81,205,236,83,51,187,231,142,187,142,119,228,117,89,140,243,
1,208,168,199,247,55,61,4,220,218,199,36,1,22,252,190,34,108,52,144,82,90,103,17,83,72,160,44,203,114,183,44,203,91,157,63,33,132,16,226,
11,227,158,243,147,153,189,241,94,0,216,142,127,47,17,208,101,49,230,239,161,242,224,175,47,203,178,29,6,132,31,246,223,163,176,128,217,67,229,128,
199,18,90,107,45,132,96,231,243,121,158,231,249,46,198,120,210,57,20,66,8,33,190,52,119,173,181,215,49,198,194,22,61,150,240,227,172,128,209,132,
64,52,226,55,205,131,48,174,207,73,125,190,66,119,25,96,163,32,143,53,240,6,75,41,181,148,114,119,58,157,84,2,40,132,16,66,124,121,238,205,
236,84,107,45,93,198,54,204,191,27,181,236,119,139,127,175,114,0,219,10,71,214,20,80,224,99,189,127,206,217,204,182,77,129,114,206,232,1,240,13,
205,173,181,59,51,155,117,238,132,16,66,136,47,205,185,181,118,87,74,41,60,209,15,133,61,150,230,187,60,198,10,62,30,35,188,42,8,60,86,208,
63,236,19,134,124,97,116,249,99,233,32,55,24,72,41,157,107,173,111,165,0,8,33,132,16,239,196,201,204,238,83,74,5,13,112,132,67,1,216,25,
208,151,247,42,61,246,30,100,180,228,71,99,129,231,121,182,148,210,218,230,23,195,3,94,110,128,218,197,233,116,90,150,101,185,55,245,0,16,66,8,
33,222,133,217,46,179,117,150,81,47,127,204,221,115,35,157,21,5,44,255,115,214,38,66,232,250,199,132,64,20,244,165,148,181,169,192,104,18,81,206,
217,230,121,118,173,227,108,151,184,69,209,185,19,66,8,33,190,52,75,151,167,139,11,110,44,241,115,15,188,27,241,104,144,179,28,199,10,191,181,235,
47,186,17,252,3,211,52,173,61,1,48,235,144,55,238,175,47,203,98,57,103,119,53,44,165,148,147,20,0,33,132,16,226,89,20,128,25,67,241,40,
212,93,246,62,234,243,223,167,4,186,188,198,207,173,70,191,199,7,112,16,80,173,213,114,206,155,86,130,174,81,96,168,0,115,1,92,11,169,181,206,
167,211,233,100,151,38,6,102,154,3,32,132,16,66,124,89,5,224,212,90,155,185,220,15,67,2,104,176,179,23,0,151,71,227,221,204,46,10,0,102,
14,250,194,216,93,200,63,228,26,7,47,107,102,168,64,204,173,53,121,0,132,16,66,136,119,163,218,101,38,192,178,150,238,65,51,32,179,75,136,30,
75,242,93,25,96,15,62,247,1,48,51,203,190,66,212,40,112,188,47,10,126,15,17,96,141,33,38,6,246,164,193,185,214,58,203,242,23,66,8,33,
222,137,98,151,62,0,11,39,0,162,96,119,25,141,178,27,61,250,248,89,236,15,16,49,177,143,135,0,161,198,48,26,43,136,90,134,255,95,74,153,
67,8,103,123,8,1,8,33,132,16,226,243,211,192,3,48,247,159,141,75,223,127,99,249,31,203,231,77,194,31,24,234,238,197,143,184,66,238,51,140,
238,2,142,253,227,111,108,15,28,99,156,107,173,103,87,82,116,30,133,16,66,136,47,173,8,172,10,128,203,91,246,214,115,140,127,117,31,148,109,36,
158,155,9,101,158,254,199,137,126,220,31,0,251,1,76,211,180,190,158,82,10,61,76,48,151,82,206,58,111,66,8,33,196,179,40,0,11,11,113,179,
135,156,60,151,213,236,33,192,233,128,232,205,247,105,190,17,235,249,89,131,192,24,255,225,112,216,44,151,82,122,228,90,184,188,213,230,82,138,186,0,
10,33,132,16,239,70,53,179,185,181,54,163,199,29,93,251,216,184,143,189,243,60,66,152,199,5,71,79,238,227,133,177,237,47,254,96,124,129,179,17,
207,231,179,149,82,206,61,7,64,8,33,132,16,239,230,1,56,123,25,32,27,233,156,183,135,50,25,61,247,94,62,200,202,65,196,30,255,152,68,128,
173,3,91,107,118,62,159,55,179,2,112,229,62,77,48,132,80,205,108,94,188,71,176,16,66,8,33,190,12,238,235,95,66,8,5,7,249,176,43,31,
115,2,56,97,31,13,121,244,226,215,90,31,90,1,123,102,32,106,20,92,114,128,157,134,124,133,57,231,117,39,166,105,170,49,198,243,60,207,82,0,
132,16,66,136,119,103,54,179,185,247,218,9,88,218,231,114,122,205,234,239,50,122,89,150,71,222,1,78,226,55,179,135,86,192,190,50,236,254,135,113,
5,142,55,96,211,129,214,90,235,27,110,203,178,108,50,22,133,16,66,8,241,165,89,124,24,16,183,243,117,57,237,3,251,188,129,31,26,236,102,219,
230,65,62,233,119,85,0,120,202,31,10,125,124,125,212,136,192,151,239,27,43,93,248,171,11,160,16,66,8,241,12,10,128,93,18,1,155,203,91,30,
234,195,49,127,4,149,6,108,230,151,82,122,240,0,184,187,192,53,3,215,42,188,197,47,90,253,102,182,121,29,74,7,155,93,218,22,202,3,32,132,
16,66,60,131,2,16,99,156,47,98,186,110,194,245,46,200,177,31,0,11,126,110,14,132,6,127,196,33,64,211,52,173,174,4,74,238,219,88,253,152,
7,224,97,131,238,90,104,189,13,176,186,0,10,33,132,16,239,78,169,181,46,173,181,202,137,250,102,54,156,220,203,191,81,17,112,5,98,157,6,232,
117,254,190,144,91,255,57,103,59,159,207,171,197,239,26,4,14,16,34,15,66,89,150,229,108,208,180,64,8,33,132,16,95,154,217,46,149,0,109,148,
3,224,96,204,223,101,57,38,2,186,156,246,101,75,41,151,42,0,180,230,93,51,112,205,194,63,228,29,0,93,97,224,100,193,190,210,218,90,91,76,
57,0,66,8,33,196,115,80,91,107,75,41,165,117,227,187,129,209,189,134,227,205,108,77,2,228,176,61,143,14,94,150,229,34,211,125,69,94,231,143,
154,3,247,17,230,230,3,156,132,80,74,41,61,4,32,5,64,8,33,132,120,119,22,187,132,1,214,28,0,22,248,152,155,231,175,179,220,70,69,192,
95,143,46,192,93,176,251,66,190,2,44,41,192,90,67,95,54,231,188,190,150,115,46,221,3,160,28,0,33,132,16,226,221,41,102,118,142,49,174,85,
0,152,0,136,70,57,78,252,195,73,189,46,211,121,138,96,196,23,80,176,99,60,1,27,9,224,204,97,87,8,60,95,160,181,86,123,19,32,41,0,
66,8,33,196,243,40,0,165,181,86,205,204,114,206,171,208,247,4,124,110,242,147,115,222,120,244,81,150,99,120,32,142,146,10,92,168,99,169,31,187,
255,81,251,112,101,96,158,231,18,66,88,236,97,150,177,16,66,8,33,190,60,213,204,150,148,82,115,153,59,146,219,220,234,215,225,214,192,168,64,68,
44,33,192,133,185,133,32,199,253,93,240,163,86,145,82,170,125,14,128,60,0,66,8,33,196,51,41,0,173,181,138,158,120,148,191,216,18,216,133,59,
206,9,96,3,223,189,4,145,51,250,177,201,0,86,3,96,198,191,187,23,120,34,224,225,112,40,41,37,41,0,66,8,33,196,243,80,186,2,80,56,
81,31,13,117,14,213,99,34,32,134,244,93,190,119,185,30,31,53,12,224,56,1,107,15,216,1,208,55,178,44,139,221,221,221,85,133,0,132,16,66,
136,103,245,0,148,16,66,243,60,61,156,212,235,160,113,238,66,223,127,227,0,32,76,22,204,184,18,127,3,219,6,186,171,128,53,15,236,69,156,82,
178,105,154,204,204,218,178,44,69,10,128,16,66,8,241,108,10,192,210,90,171,56,155,199,229,177,231,236,161,60,198,144,62,254,54,51,155,166,201,150,
101,185,228,248,97,91,65,79,14,64,183,62,10,124,87,10,80,3,113,229,160,123,17,150,214,26,182,2,150,34,32,132,16,66,124,121,154,93,122,1,
44,156,175,135,165,251,232,21,112,121,142,249,124,216,193,119,13,225,227,7,81,248,187,123,31,107,14,49,92,128,9,7,80,5,80,107,173,197,148,3,
32,132,16,66,60,7,94,6,216,80,78,99,59,126,28,251,235,242,24,115,244,124,121,92,174,148,98,17,19,5,124,69,222,48,0,5,254,178,44,235,
10,185,235,144,187,21,82,74,101,158,103,133,0,132,16,66,136,103,244,0,132,16,170,203,104,78,0,196,220,0,30,21,140,120,105,255,218,200,15,167,
255,161,251,128,243,0,240,61,172,41,52,187,36,0,206,243,108,181,86,239,3,32,132,16,66,136,119,167,90,111,7,204,114,218,65,131,157,149,3,152,
213,179,42,5,30,30,136,232,46,224,56,130,127,24,27,2,225,202,80,113,232,59,81,75,41,85,30,0,33,132,16,226,217,60,0,197,251,0,160,208,
231,198,64,44,248,71,141,129,220,176,207,57,91,198,228,63,206,38,228,184,1,150,15,240,28,128,254,153,37,132,128,73,128,66,8,33,132,120,71,15,
128,135,0,80,1,112,185,204,201,249,216,176,15,149,2,92,174,181,118,233,4,232,2,222,133,63,106,15,88,243,239,154,131,153,61,242,26,244,198,2,
165,214,170,16,128,16,66,8,241,140,10,128,207,2,64,43,158,195,242,236,185,199,81,193,156,35,96,214,251,0,148,82,108,154,166,71,73,5,184,33,
87,16,204,30,50,13,49,28,208,147,4,139,93,98,21,10,1,8,33,132,16,207,195,210,90,91,120,80,31,122,0,216,237,143,185,0,174,16,108,70,
1,199,120,25,7,140,93,0,221,125,224,229,5,24,14,240,15,162,50,224,147,0,167,105,178,16,194,34,15,128,16,66,8,241,206,184,80,46,102,182,
196,24,11,202,104,238,215,195,222,1,111,247,139,203,112,78,64,118,75,30,45,122,207,5,112,60,71,192,223,243,210,65,208,60,66,247,36,44,203,178,
204,190,143,242,4,8,33,132,16,239,238,1,232,30,246,85,246,178,251,31,133,63,54,254,25,121,11,32,196,31,55,77,5,112,133,92,71,136,61,134,
185,1,65,223,232,172,50,64,33,132,16,226,89,241,102,64,27,129,142,201,250,110,233,251,111,14,229,115,120,127,158,231,75,18,96,140,209,93,248,155,
113,130,172,8,224,120,65,223,104,206,217,147,13,154,153,45,11,119,22,18,66,8,33,196,151,197,171,0,22,44,213,199,88,63,135,0,80,232,143,132,
255,26,2,240,127,74,41,150,115,54,175,10,96,183,2,142,31,116,47,128,43,4,165,20,43,165,212,121,158,23,187,36,1,10,33,132,16,226,221,105,
102,54,155,89,225,186,127,204,223,195,222,60,156,219,135,178,28,195,254,145,92,248,155,173,142,70,1,187,197,239,9,6,80,70,216,204,108,150,7,64,
8,33,132,120,86,15,64,241,28,128,61,3,157,101,53,90,252,24,230,71,57,31,177,198,31,173,127,76,22,192,141,242,6,125,71,82,74,181,107,41,
82,0,132,16,66,136,231,99,137,49,46,108,164,163,69,207,175,173,205,126,200,237,239,225,252,24,227,69,1,112,60,31,128,51,10,81,171,88,150,197,
74,41,107,147,129,148,82,235,202,66,237,93,0,139,206,149,16,66,8,241,206,184,48,158,91,107,101,148,236,135,194,29,115,4,120,178,175,135,237,93,
214,151,82,46,73,128,30,15,152,166,105,117,21,140,186,2,154,61,116,11,244,207,65,243,160,54,207,179,60,0,66,8,33,196,243,82,236,226,97,183,
16,66,224,182,190,104,229,187,87,31,187,245,162,167,127,211,12,136,59,7,241,80,160,81,75,65,92,30,6,2,181,82,138,20,0,33,132,16,226,249,
21,128,37,132,208,92,176,99,187,126,255,31,173,126,12,3,248,178,104,240,135,16,44,122,11,96,236,245,239,31,196,190,0,216,85,200,149,0,28,4,
212,90,243,81,192,10,1,8,33,132,16,207,199,92,107,93,90,107,205,123,247,176,44,198,222,60,238,169,119,151,63,38,249,163,103,63,179,91,192,241,
13,96,43,65,116,51,120,34,1,132,10,90,239,2,40,5,64,8,33,132,120,70,15,128,79,218,13,33,196,205,27,144,188,239,178,123,158,231,117,98,
47,150,4,98,7,193,214,218,131,2,224,90,2,38,23,112,131,1,76,46,192,122,196,190,76,237,57,0,82,0,132,16,66,136,231,195,123,236,52,110,
237,203,158,0,108,229,207,13,252,220,160,95,203,3,125,37,236,82,240,133,208,19,192,109,130,205,204,142,199,163,77,211,100,102,86,91,107,139,93,106,
22,133,16,66,8,241,76,30,128,90,235,92,187,224,141,49,54,151,213,92,9,128,2,30,141,119,44,255,115,249,157,185,91,16,214,255,179,118,193,127,
135,16,108,89,150,53,7,32,198,56,75,1,16,66,8,33,158,149,217,46,165,128,205,243,244,70,178,27,147,2,71,109,128,177,221,127,55,240,227,218,
217,15,133,60,174,24,219,0,99,242,31,14,11,170,181,182,101,89,138,41,4,32,132,16,66,60,39,213,46,173,128,27,202,107,204,225,27,85,233,97,
51,32,246,10,44,203,98,209,87,192,13,6,120,225,156,243,58,22,216,21,1,28,25,92,107,45,10,1,8,33,132,16,207,239,1,104,173,205,165,148,
138,195,248,48,87,15,61,2,220,226,159,227,255,254,90,70,129,206,30,0,158,29,140,203,186,118,49,77,147,107,33,165,148,178,216,101,38,128,16,66,
8,33,158,135,98,151,36,192,138,35,129,81,240,99,15,31,84,18,176,74,0,189,246,41,165,139,2,128,238,3,255,31,27,11,96,8,0,155,14,248,
134,123,41,160,247,1,144,7,64,8,33,132,120,70,5,32,132,48,199,24,43,198,251,81,208,163,252,246,31,159,205,231,147,2,209,59,208,229,123,92,
123,5,243,176,0,244,8,96,107,96,44,1,4,109,164,214,90,229,1,16,66,8,33,158,151,218,90,155,123,168,221,184,131,47,15,235,195,210,63,244,
16,160,97,223,149,135,135,113,129,254,27,173,124,223,192,58,63,184,127,112,89,150,245,245,62,88,160,245,113,133,242,0,8,33,132,16,207,235,1,88,
90,107,213,101,50,206,227,97,235,127,158,231,77,230,191,231,240,97,82,127,173,245,97,24,16,186,6,112,34,160,255,158,231,121,163,105,96,25,66,74,
201,150,101,241,36,64,121,0,132,16,66,136,103,244,0,132,16,230,16,66,113,67,156,75,1,185,123,47,42,5,62,233,23,67,253,41,37,139,156,253,
143,110,2,212,40,112,3,174,81,76,211,132,113,136,210,61,0,174,0,72,17,16,66,8,33,158,65,1,232,33,246,130,73,125,248,123,175,67,224,104,
26,160,55,4,138,184,0,107,13,104,225,187,240,247,216,130,207,19,246,101,107,173,69,33,0,33,132,16,226,217,241,113,192,5,39,254,185,156,230,214,
252,152,244,231,50,27,141,248,77,25,160,175,204,23,64,141,130,27,0,141,148,5,51,179,219,219,219,122,56,28,102,89,254,66,8,33,196,243,122,0,
236,210,11,160,162,87,30,195,247,152,28,200,125,2,208,27,224,30,132,214,218,37,4,176,142,6,132,70,63,203,178,172,109,126,81,41,64,55,2,42,
13,165,148,37,231,172,28,0,33,132,16,226,249,61,0,139,153,45,30,166,199,68,64,255,27,27,1,161,181,207,242,123,245,20,184,0,119,23,130,175,
196,221,254,24,91,192,196,3,172,26,168,181,218,233,116,90,222,188,121,35,5,64,8,33,132,120,94,154,153,205,33,132,138,57,121,232,161,79,41,109,
66,1,102,219,156,62,47,229,199,124,191,200,93,132,124,197,88,246,231,11,179,22,145,115,94,27,13,228,156,23,159,87,172,115,37,132,16,66,60,139,
224,95,21,0,51,91,216,202,231,22,191,104,160,163,92,231,81,192,171,2,224,29,131,124,202,144,191,233,27,217,107,21,236,158,131,30,50,88,106,173,
179,206,151,16,66,8,241,236,138,192,82,74,89,176,26,207,45,123,180,248,241,61,156,0,136,205,128,214,82,66,23,230,190,16,151,1,162,55,192,95,
207,57,175,154,135,123,5,230,121,46,167,211,105,209,121,18,66,8,33,158,93,1,40,49,198,226,2,30,59,241,186,124,118,176,63,128,187,254,71,161,
254,232,11,231,156,87,77,2,99,255,60,8,200,149,4,220,80,127,207,67,0,102,102,65,231,75,8,33,132,120,62,15,64,255,49,108,224,231,9,128,
216,197,183,148,178,134,231,89,86,99,78,192,58,12,8,39,4,97,98,1,110,8,151,109,173,185,39,32,244,22,131,179,239,156,16,66,8,33,158,141,
106,151,28,128,58,146,201,92,26,136,85,0,102,182,153,12,136,159,205,254,98,74,105,253,141,94,1,30,39,200,37,5,221,83,208,74,41,203,178,44,
69,231,73,8,33,132,120,118,15,64,105,173,21,244,200,99,181,30,78,254,115,75,31,251,249,160,146,176,230,252,161,107,224,230,230,102,109,239,203,13,
4,184,225,0,214,32,218,165,79,241,34,15,128,16,66,8,113,21,150,222,109,247,209,80,31,204,3,64,15,190,27,235,216,35,192,204,108,154,166,135,
105,128,236,62,240,248,0,103,20,226,220,128,105,154,48,169,160,214,90,207,33,4,121,0,132,16,66,136,43,121,1,252,31,207,199,99,131,29,67,0,
152,180,143,172,9,253,110,213,99,153,64,206,121,93,57,78,6,116,165,0,123,4,244,141,182,46,252,229,1,16,66,8,33,158,95,248,47,60,209,15,
195,242,152,228,231,114,125,158,231,181,10,192,229,185,135,10,214,36,64,51,219,116,246,219,235,53,60,207,243,42,248,15,135,131,149,82,90,184,208,202,
165,203,128,154,0,9,33,132,16,215,81,2,170,203,99,247,2,112,197,30,134,6,66,8,54,207,243,38,68,224,21,3,165,148,135,89,0,102,151,184,
128,91,249,216,99,120,52,50,120,158,103,84,14,90,41,101,153,231,89,30,0,33,132,16,226,10,10,64,107,173,116,121,28,92,38,99,231,63,84,14,
252,125,127,175,148,98,231,243,121,35,207,35,54,253,225,46,65,168,101,96,56,160,214,106,247,247,247,150,115,182,195,225,96,118,73,2,44,166,57,0,
66,8,33,196,115,226,117,123,75,8,161,161,197,143,243,0,92,168,227,251,254,183,87,247,249,188,0,127,47,227,86,48,235,223,204,30,105,21,174,4,
164,148,44,231,108,243,60,251,70,67,119,77,40,9,80,8,33,132,184,142,11,160,210,255,155,36,125,180,248,49,140,143,109,254,67,8,118,62,159,47,
50,158,227,5,168,53,240,107,174,57,160,235,193,203,0,123,121,130,114,0,132,16,66,136,235,240,72,198,226,56,96,52,226,113,104,16,42,6,168,52,
68,252,167,214,106,203,178,108,20,0,92,145,123,9,6,61,1,218,114,73,45,148,2,32,132,16,66,60,63,101,96,124,155,153,109,70,253,114,251,126,
148,213,232,41,232,201,128,113,83,210,135,93,132,112,54,0,214,22,174,131,4,30,146,11,106,31,82,160,28,0,33,132,16,226,58,10,64,67,47,189,
43,4,216,156,207,141,116,44,237,71,79,193,166,69,48,54,248,193,134,1,60,70,112,175,163,144,107,26,165,148,106,234,3,32,132,16,66,92,133,90,
107,197,41,188,104,229,99,127,30,255,27,101,181,27,246,174,16,196,24,47,33,0,108,20,192,73,5,238,5,64,45,3,151,237,158,128,210,90,83,2,
160,16,66,8,113,37,98,140,45,132,176,74,117,246,4,224,235,174,4,112,23,95,84,26,34,106,5,254,38,106,17,254,255,218,58,48,95,10,7,188,
172,160,107,25,161,55,2,146,18,32,132,16,66,92,193,1,208,127,26,10,247,141,64,239,86,191,27,233,220,22,152,189,2,17,27,9,160,54,193,67,
127,92,123,192,101,64,163,168,33,4,37,0,10,33,132,16,215,83,0,26,246,237,65,129,111,102,155,184,63,123,241,121,182,79,140,241,210,8,8,179,
253,61,206,143,255,99,102,33,106,23,240,190,207,2,144,7,64,8,33,132,184,134,6,80,107,29,185,250,209,48,231,68,125,76,236,231,54,255,113,84,
31,232,238,125,255,155,115,2,112,227,57,103,107,173,149,121,158,37,252,133,16,66,136,235,208,98,140,181,214,218,80,240,179,23,192,236,33,161,191,148,
178,26,244,136,183,5,142,46,208,61,179,208,221,5,172,89,184,151,192,251,4,184,82,48,207,179,213,203,155,242,0,8,33,132,16,215,97,105,29,127,
129,103,1,176,135,158,61,5,56,231,199,204,46,33,0,110,244,131,127,251,194,174,28,164,148,86,141,3,103,3,244,50,64,33,132,16,66,92,135,106,
125,54,0,151,1,186,66,128,225,121,172,6,224,153,62,49,198,75,21,128,11,247,77,131,0,200,22,196,210,63,255,31,223,239,77,128,60,67,81,8,
33,132,16,87,80,0,122,190,221,106,152,187,139,31,91,245,99,34,160,51,77,211,102,30,64,8,225,65,1,224,146,63,14,3,184,246,192,33,1,104,
42,48,75,1,16,66,8,33,174,66,233,9,0,1,95,196,36,63,23,254,88,34,136,176,92,143,46,204,217,109,128,13,130,112,60,48,231,9,244,190,
0,75,173,181,217,195,216,66,33,132,16,66,60,163,245,223,155,238,185,207,191,113,200,30,21,2,246,4,96,191,159,77,35,32,142,23,96,166,63,86,
0,120,19,32,124,189,175,52,244,105,128,74,2,20,66,8,33,158,159,102,189,18,0,75,249,216,250,231,154,127,52,222,167,105,90,95,203,57,111,21,
0,118,37,224,74,177,34,96,208,48,168,86,84,69,132,16,66,8,241,156,20,51,171,173,181,192,109,251,217,234,199,68,63,108,227,255,200,91,224,174,
126,143,253,227,66,56,24,200,204,134,205,5,186,118,161,41,128,66,8,33,196,117,89,90,107,21,19,0,177,193,15,202,115,110,253,139,165,130,181,86,
91,150,229,210,7,0,51,3,89,99,192,4,192,156,243,176,27,96,127,109,49,37,1,10,33,132,16,87,241,0,116,35,188,113,75,126,30,246,227,178,
153,219,255,250,235,171,1,143,238,0,252,219,123,0,160,197,207,61,3,64,235,40,10,1,8,33,132,16,87,163,154,89,9,23,214,124,61,206,205,195,
124,62,183,252,113,192,159,203,240,148,146,101,215,30,112,104,192,70,67,128,223,56,35,0,219,11,182,75,18,64,177,75,146,130,16,66,8,33,158,153,
16,66,241,16,64,119,9,108,50,251,89,248,163,124,231,198,64,181,86,139,104,229,243,36,64,95,185,191,134,153,135,168,129,116,173,68,10,128,16,66,
8,113,29,150,24,99,229,233,126,236,234,247,223,158,211,135,101,254,216,40,40,132,96,153,39,253,97,162,128,175,104,89,22,78,250,91,151,159,231,217,
150,101,41,165,148,6,10,128,20,1,33,132,16,226,25,29,0,221,211,94,177,100,159,133,62,183,3,70,79,0,231,8,100,92,8,19,252,176,1,16,
82,107,181,105,154,86,247,67,95,182,213,90,23,9,126,33,132,16,226,42,148,214,90,53,179,134,178,26,221,250,46,151,49,44,192,29,124,55,29,3,
125,205,152,32,128,137,2,24,30,240,184,191,175,28,92,17,37,132,80,165,0,8,33,132,16,87,161,154,217,210,189,237,107,25,32,118,234,245,215,113,
112,31,90,255,168,40,196,24,47,33,0,51,179,121,158,55,201,1,232,17,112,208,221,224,202,64,119,55,212,82,138,60,0,66,8,33,196,117,240,48,
123,117,161,238,134,57,142,250,117,57,141,113,127,127,173,181,102,203,178,60,132,252,93,136,99,214,32,38,10,96,101,0,135,8,192,181,80,66,8,82,
0,132,16,66,136,43,122,0,66,8,205,141,117,151,207,110,160,167,148,54,253,123,220,210,55,51,91,150,101,211,37,112,77,2,228,78,66,232,254,199,
108,127,78,42,128,88,66,41,151,173,73,1,16,66,8,33,174,163,0,52,187,12,5,218,132,226,93,142,175,174,130,65,194,31,122,237,125,153,136,47,
238,37,22,160,119,0,147,2,125,104,80,74,105,145,7,64,8,33,132,184,186,7,96,21,230,216,155,7,27,245,177,151,222,229,117,41,197,150,101,89,
147,1,35,183,16,244,223,222,97,136,59,255,97,163,32,72,48,40,165,148,217,23,211,121,18,66,8,33,158,149,112,49,232,107,65,33,143,242,25,7,
250,213,90,215,228,64,247,22,228,156,55,9,130,155,89,0,216,46,208,87,130,30,2,212,50,124,185,90,171,205,243,188,20,108,13,40,132,16,66,136,
231,164,88,119,255,187,124,198,62,62,254,186,135,4,70,121,125,57,231,77,14,64,196,56,63,102,253,163,240,231,153,0,57,231,181,214,176,107,24,165,
87,1,8,33,132,16,226,249,241,10,128,202,45,125,81,126,187,108,230,17,192,88,42,56,207,243,165,132,16,123,4,175,106,70,23,252,168,73,96,60,
193,5,127,140,49,116,69,97,49,51,41,0,66,8,33,196,245,20,128,205,44,0,23,254,254,247,168,37,48,38,253,249,251,30,226,143,28,55,112,161,
143,110,2,111,7,140,101,129,80,98,208,90,107,203,178,44,10,1,8,33,132,16,215,83,0,22,235,157,0,49,39,15,67,243,156,184,207,9,254,235,
202,90,187,40,0,238,30,224,42,128,101,89,54,43,241,177,131,168,32,196,24,91,74,105,177,75,124,66,8,33,132,16,215,81,0,188,239,206,106,241,
163,133,63,18,250,60,228,207,171,8,186,39,63,174,31,64,77,130,203,11,176,252,207,19,9,204,204,74,41,173,91,255,10,1,8,33,132,16,215,161,
218,101,34,96,112,153,61,250,205,229,128,110,224,163,103,192,255,223,140,3,118,87,127,173,117,181,246,57,217,0,243,0,122,252,191,150,82,202,52,77,
234,1,32,132,16,66,92,87,9,168,152,167,7,57,121,171,224,31,205,0,112,133,192,101,252,102,28,48,15,11,192,248,191,51,218,64,255,236,50,207,
179,60,0,66,8,33,196,117,88,171,0,88,22,115,151,63,172,202,71,111,254,35,153,206,165,3,222,40,0,23,198,208,0,36,13,250,72,194,22,99,
84,252,95,8,33,132,184,174,2,80,74,41,213,133,189,15,2,66,247,62,150,242,187,130,176,105,255,219,255,47,165,60,140,3,230,185,193,184,34,119,
47,128,219,127,147,80,16,66,240,236,68,33,132,16,66,92,137,16,66,193,24,63,214,250,179,23,31,21,1,110,23,188,201,1,24,105,10,232,42,192,
18,65,204,54,108,23,138,169,5,176,16,66,8,113,45,106,55,180,87,89,139,37,252,248,26,102,251,163,66,128,125,2,214,50,64,142,251,227,12,97,
92,184,214,186,41,13,236,177,135,90,74,89,103,20,11,33,132,16,226,217,104,240,187,152,89,193,28,0,119,235,251,223,232,161,31,13,243,195,207,102,
110,1,188,44,203,163,182,192,174,16,96,57,32,184,23,66,79,50,80,30,128,16,66,8,113,61,69,160,94,196,238,182,254,159,107,253,49,68,48,42,
229,95,115,254,252,31,156,2,136,43,242,190,255,24,38,64,141,163,247,4,144,245,47,132,16,66,92,151,181,21,48,150,246,185,188,70,249,141,184,194,
64,173,252,31,146,0,17,116,25,184,240,247,216,1,54,10,234,43,105,141,183,38,132,16,66,136,231,246,0,152,13,194,237,49,198,141,240,199,41,191,
60,235,7,155,2,101,92,137,207,9,70,175,0,214,19,142,250,2,204,243,220,186,114,160,36,64,33,132,16,226,122,10,192,130,22,62,103,250,163,145,
238,239,131,177,254,184,10,0,107,5,177,76,192,95,207,57,111,92,13,238,74,128,49,132,13,119,76,8,33,132,16,207,78,176,203,40,224,85,214,122,
206,158,203,99,108,250,227,50,219,171,247,48,57,208,151,137,152,24,128,173,126,241,131,104,245,63,218,163,16,66,207,1,80,24,64,8,33,132,184,158,
7,160,133,16,154,203,109,151,209,12,90,251,216,213,247,81,56,0,155,4,96,137,128,175,96,221,114,255,224,52,77,171,39,0,50,14,37,252,133,16,
66,136,235,42,0,139,27,235,216,3,0,67,245,216,7,128,189,1,46,227,87,153,143,29,253,124,101,102,151,28,0,119,25,184,55,160,181,102,243,60,
179,7,192,90,107,242,0,8,33,132,16,215,214,2,96,28,48,180,230,223,244,242,65,207,62,55,0,66,239,64,102,97,238,43,114,208,67,128,150,191,
43,4,181,214,26,99,148,240,23,66,8,33,174,235,1,104,33,132,234,178,24,115,248,176,156,159,187,248,98,94,31,54,254,203,232,70,240,149,122,9,
1,55,23,240,247,72,27,105,189,59,160,148,0,33,132,16,226,122,10,192,38,4,128,114,218,101,53,207,244,201,57,111,242,1,48,81,48,122,18,129,
107,4,28,227,71,141,194,21,3,119,33,244,141,135,30,2,80,39,64,33,132,16,226,250,94,128,85,46,163,101,143,138,0,78,250,69,229,192,195,251,
33,132,139,2,0,37,125,143,226,7,184,66,215,60,48,79,160,181,214,66,8,18,254,66,8,33,196,245,112,9,95,221,146,71,207,253,186,16,37,255,
177,252,222,36,251,47,203,178,113,23,184,229,143,153,132,56,73,8,195,0,125,227,158,0,168,70,64,66,8,33,196,21,61,0,173,181,230,22,60,39,
241,163,208,199,242,63,124,111,154,166,53,135,111,45,3,244,23,56,137,128,19,11,112,163,174,24,40,4,32,132,16,66,92,213,250,223,76,221,101,79,
61,203,103,44,251,195,238,127,94,221,151,82,178,60,154,34,228,202,0,100,250,111,6,0,185,82,224,131,130,202,37,200,160,36,64,33,132,16,226,138,
30,0,23,236,46,163,93,232,243,232,223,145,236,238,9,251,171,18,16,81,59,24,213,15,242,235,30,115,88,150,197,19,10,36,252,133,16,66,136,175,
64,1,224,62,255,28,2,224,164,64,244,8,112,121,96,70,87,129,39,21,184,171,0,39,0,178,139,1,67,6,41,165,98,10,1,8,33,132,16,87,
17,252,252,55,38,228,187,92,54,123,40,251,227,247,60,1,112,158,231,135,206,191,174,33,240,212,63,110,26,192,26,5,104,27,117,89,22,9,127,33,
132,16,226,202,138,128,207,2,192,177,190,174,16,112,71,95,247,240,99,123,127,244,6,100,23,228,40,228,113,174,48,106,16,110,249,227,0,130,214,154,
132,191,16,66,8,241,21,128,29,123,33,17,127,227,197,199,100,63,84,2,248,255,200,177,129,81,99,1,212,30,124,252,160,191,31,66,8,165,148,197,
52,14,88,8,33,132,184,174,11,160,181,230,13,125,112,30,192,218,220,7,4,60,134,2,220,128,247,247,75,41,219,89,0,168,97,112,99,1,156,62,
228,10,3,52,2,82,18,160,16,66,8,113,101,124,246,14,246,238,113,143,0,143,251,5,165,97,83,10,184,118,246,69,141,193,127,231,156,31,197,253,
241,127,244,26,104,18,160,16,66,8,241,213,224,198,56,215,253,143,132,62,102,253,227,231,215,240,0,15,15,192,31,223,128,191,143,43,70,79,64,111,
5,172,92,0,33,132,16,226,138,160,37,207,127,163,203,31,149,0,238,17,0,35,132,227,154,216,135,177,126,255,48,182,254,69,235,31,74,0,173,226,
22,133,16,66,8,113,21,216,234,199,36,64,23,244,158,15,224,66,159,155,250,185,18,16,71,43,115,225,143,86,63,102,254,99,216,160,214,218,36,255,
133,16,66,136,235,201,125,55,234,205,30,247,230,193,89,61,232,37,112,153,141,51,127,176,84,48,122,60,192,173,249,145,86,193,243,133,253,195,173,53,
155,231,89,57,0,66,8,33,196,245,105,102,214,92,46,251,104,95,206,1,96,195,30,61,2,184,124,68,235,30,27,9,248,235,163,110,128,168,73,164,
148,90,207,74,148,27,64,8,33,132,184,50,88,254,55,106,249,235,225,0,127,29,95,195,174,129,145,63,140,49,2,172,0,64,215,130,175,48,231,108,
57,231,80,107,149,7,64,8,33,132,184,178,7,160,179,49,214,121,22,0,39,234,179,34,176,150,14,162,117,143,163,3,49,195,16,19,1,177,107,96,
119,65,168,15,128,16,66,8,241,21,40,0,24,243,31,89,249,152,171,135,191,209,155,239,203,69,20,242,152,221,143,218,3,215,18,250,36,64,255,193,
57,2,66,8,33,132,184,14,49,198,0,238,128,71,242,153,61,3,56,187,199,101,53,40,16,113,211,84,192,227,254,232,21,224,222,195,190,50,51,179,
105,154,86,239,128,16,66,8,33,174,231,1,40,165,84,28,210,199,153,255,14,134,2,54,3,128,114,126,240,4,224,252,96,183,238,209,149,64,147,255,
204,251,6,248,123,178,254,133,16,66,136,175,78,9,64,33,143,161,123,20,252,123,37,129,155,144,63,126,0,155,9,108,182,6,205,127,120,133,10,1,
8,33,132,16,95,25,181,203,224,128,67,250,114,206,143,12,117,199,173,126,148,247,33,132,199,101,128,220,10,24,189,3,163,177,130,66,8,33,132,248,
74,40,62,13,16,141,113,254,155,115,250,48,103,111,83,46,136,110,1,111,22,224,11,112,243,0,182,246,75,41,143,52,13,33,132,16,66,92,133,102,
189,18,96,79,232,187,65,143,178,218,223,243,159,117,22,0,151,0,114,195,31,236,37,236,10,193,198,23,161,16,128,16,66,8,241,149,121,1,46,178,
127,219,214,151,43,248,70,191,91,107,155,146,254,236,127,212,90,109,154,166,213,178,119,165,0,223,63,30,143,235,255,152,43,32,15,128,16,66,8,113,
125,122,223,157,86,107,13,110,176,123,245,158,123,234,87,119,1,77,246,245,215,214,138,0,204,248,103,45,194,255,199,172,127,244,14,160,146,32,132,16,
66,136,171,178,236,9,116,80,16,54,67,128,112,185,24,227,106,224,151,82,30,114,0,120,69,163,154,194,81,158,128,66,0,66,8,33,196,87,66,181,
75,8,32,160,160,199,208,61,202,111,46,17,244,220,190,213,139,143,31,230,191,189,105,0,151,255,181,214,44,231,44,215,191,16,66,8,241,213,17,186,
2,176,90,221,216,179,7,123,1,96,18,63,55,2,114,175,126,246,154,65,44,237,195,15,185,182,128,218,6,142,20,228,164,64,33,132,16,66,92,205,
3,176,17,246,46,147,113,70,0,151,241,179,17,239,138,67,118,55,62,174,128,107,11,217,133,224,127,207,243,188,105,27,44,132,16,66,136,171,81,12,
58,1,186,181,207,120,213,158,217,37,214,143,21,124,40,203,35,38,241,165,148,30,181,13,196,215,80,219,200,57,63,212,18,42,17,80,8,33,132,184,
58,173,11,100,30,249,59,154,6,232,57,0,94,225,135,10,65,107,237,146,3,128,3,2,252,127,116,251,163,155,31,75,3,49,163,80,8,33,132,16,
95,141,14,128,158,249,209,236,30,238,218,203,189,125,250,231,226,198,149,224,43,197,73,66,232,17,240,215,151,101,177,101,89,116,42,132,16,66,136,175,
80,1,192,248,62,231,228,177,71,222,223,199,252,62,247,4,68,207,232,247,21,120,76,159,45,127,92,153,119,12,244,182,131,66,8,33,132,248,106,132,
191,81,59,96,111,4,196,229,128,254,55,26,245,155,18,65,215,4,92,224,167,148,236,112,56,108,226,8,156,3,96,246,48,64,72,74,128,16,66,8,
241,149,16,80,176,99,91,95,55,204,185,83,47,38,3,162,236,142,49,94,60,0,172,29,112,55,64,220,128,183,26,244,228,64,79,40,16,66,8,33,
196,117,233,97,250,224,74,0,186,246,49,132,143,97,2,12,11,224,220,159,204,73,1,163,216,191,175,20,61,5,243,60,63,90,177,16,66,8,33,174,
71,173,53,30,14,135,85,94,151,82,44,231,252,168,28,208,229,181,203,104,108,22,180,54,5,226,198,63,160,97,172,90,2,198,21,70,154,70,173,181,
233,180,8,33,132,16,215,7,221,252,238,153,103,249,61,106,19,236,6,254,58,240,207,23,224,57,194,163,97,63,88,99,232,159,137,49,54,163,198,4,
66,8,33,132,184,10,17,19,246,81,200,115,56,31,179,255,93,89,88,150,229,33,52,224,11,98,89,95,74,105,35,236,71,115,134,113,37,66,8,33,
132,184,58,9,189,0,56,14,24,101,55,246,8,96,54,125,0,176,172,15,19,7,112,22,128,175,24,103,3,76,211,196,21,2,26,10,32,132,16,66,
92,209,250,15,33,196,24,99,192,222,255,44,216,189,167,143,203,118,127,205,95,247,229,35,102,9,98,73,129,11,119,142,49,224,74,250,242,181,231,0,
200,29,32,132,16,66,92,143,102,102,161,181,22,49,31,143,189,2,216,38,24,187,247,186,34,224,125,3,34,186,10,80,232,243,104,65,127,63,132,96,
211,52,173,229,128,93,89,168,82,0,132,16,66,136,171,18,236,18,6,216,204,3,120,10,30,216,183,73,2,196,228,63,212,28,92,147,40,165,172,238,
127,14,17,128,11,66,141,0,132,16,66,136,43,43,0,104,156,163,92,118,161,142,185,1,24,226,119,227,30,155,248,101,118,25,160,71,0,67,2,190,
50,51,91,147,5,251,103,11,104,38,66,8,33,132,184,14,41,116,92,240,187,44,246,191,81,224,187,124,231,153,63,107,248,192,221,1,41,165,225,232,
95,142,47,224,228,192,238,33,168,221,29,161,82,64,33,132,16,226,122,52,187,148,239,7,247,222,187,140,118,249,237,179,1,120,162,239,168,47,64,196,
15,110,252,12,208,53,104,244,90,173,213,114,206,238,78,40,166,28,0,33,132,16,226,154,68,110,215,143,6,58,202,108,12,11,96,105,160,203,241,101,
89,30,58,1,98,201,0,134,4,60,251,31,231,10,251,239,174,77,212,170,134,0,66,8,33,196,87,65,192,238,189,40,171,185,123,47,150,1,98,56,
0,218,4,199,245,69,116,31,172,46,130,7,65,191,209,44,66,8,118,62,159,61,7,64,33,0,33,132,16,226,43,80,0,160,2,239,81,163,190,156,
243,166,244,15,199,1,163,1,31,99,180,236,90,194,60,207,195,132,130,213,239,0,46,4,175,14,112,239,65,173,117,1,5,64,138,128,16,66,8,113,
29,243,127,21,240,158,213,207,70,60,203,112,244,24,96,130,224,38,158,128,46,126,174,12,112,97,239,201,130,144,80,80,74,41,205,84,5,32,132,16,
66,124,37,140,170,247,220,56,247,247,221,160,199,207,160,87,63,122,50,0,182,255,77,41,89,206,121,211,48,0,55,232,138,66,183,254,91,74,73,141,
128,132,16,66,136,175,200,11,128,30,123,23,236,236,29,192,60,1,14,21,164,148,46,173,128,61,155,223,113,5,192,87,224,137,128,174,101,96,102,161,
153,53,53,2,18,66,8,33,190,26,225,207,237,125,253,239,145,235,31,179,255,189,108,112,173,228,195,58,127,255,224,60,207,27,133,192,151,241,184,127,
206,25,91,11,42,9,80,8,33,132,248,138,192,26,127,156,209,147,82,90,51,252,205,108,19,18,24,17,217,157,224,110,254,101,89,214,21,249,15,78,
4,44,165,216,178,44,158,117,184,72,1,16,66,8,33,174,47,252,177,21,48,122,4,80,216,243,64,32,247,230,99,213,126,244,15,64,93,224,163,13,
97,243,31,238,9,0,73,128,66,8,33,132,184,30,193,250,60,128,145,160,199,209,191,254,26,123,13,252,245,214,218,197,3,128,163,126,177,7,128,47,
180,110,25,26,6,65,59,224,34,235,95,8,33,132,184,62,94,133,199,125,121,188,36,16,5,63,247,245,65,37,32,165,116,153,6,136,245,131,88,38,
128,147,131,80,195,240,48,64,247,2,132,222,7,64,85,0,66,8,33,196,245,136,96,221,55,20,244,163,57,62,40,244,81,182,175,211,0,125,97,183,
232,185,99,144,187,19,48,233,0,99,8,33,4,31,6,20,228,9,16,66,8,33,174,67,206,57,196,24,3,122,227,185,105,31,119,230,199,14,191,88,
193,183,105,5,140,130,30,203,9,184,229,32,106,26,49,70,91,150,165,152,154,0,9,33,132,16,215,86,0,108,154,166,141,129,238,222,120,180,246,71,
249,123,152,0,184,230,241,185,59,0,103,4,135,16,108,89,150,245,131,164,49,172,173,7,193,229,80,192,11,32,132,16,66,136,103,102,158,231,96,125,
24,144,11,114,55,222,189,82,207,223,227,73,128,248,254,218,7,0,123,250,163,102,224,37,3,94,250,135,157,2,177,34,160,127,78,115,0,132,16,66,
136,43,195,99,125,93,168,187,76,230,22,192,152,36,136,30,3,51,179,232,214,188,131,29,131,92,248,227,138,124,25,239,5,80,107,109,33,4,9,126,
33,132,16,226,250,4,78,250,227,208,60,118,253,67,129,143,127,155,217,165,10,128,75,6,56,169,0,43,5,216,75,16,66,104,203,178,72,1,16,66,
8,33,174,72,41,197,206,231,115,64,131,28,101,50,39,235,227,220,30,30,242,215,90,187,148,20,96,99,31,111,8,228,181,131,30,63,224,149,65,30,
64,243,10,2,33,132,16,66,92,143,81,23,192,209,184,95,238,229,195,203,196,24,45,226,138,125,8,16,134,4,184,117,160,247,28,246,166,65,221,3,
160,179,34,132,16,66,92,151,104,61,4,192,67,127,92,134,99,173,63,203,109,255,92,206,249,162,60,240,72,65,23,246,243,60,111,42,3,220,19,224,
94,1,252,204,83,195,6,132,16,66,8,241,238,184,128,103,247,63,10,122,110,247,235,147,125,113,100,176,127,46,251,135,92,176,227,135,209,205,128,127,
115,189,161,16,66,8,33,190,2,23,0,185,252,253,53,156,235,131,94,123,31,218,135,115,126,214,144,190,11,123,156,20,196,49,6,196,43,0,124,249,
16,66,192,209,193,66,8,33,132,120,86,90,23,238,177,214,26,184,109,63,247,241,225,36,64,151,217,107,236,191,127,46,251,2,35,87,2,106,27,222,
47,0,251,1,244,191,213,252,71,8,33,132,248,42,53,2,106,213,239,175,241,212,63,148,233,46,203,215,4,66,116,33,240,224,31,143,29,112,123,65,
95,190,43,14,193,212,1,80,8,33,132,248,202,4,63,206,229,25,217,225,24,38,240,220,129,77,9,96,140,151,36,64,174,15,196,206,66,152,57,232,
26,4,186,17,98,140,168,0,72,17,16,66,8,33,174,172,4,96,46,158,123,234,177,11,32,203,118,204,225,51,51,247,234,199,71,29,132,112,133,104,
237,99,169,1,174,220,108,91,78,40,132,16,66,136,231,199,147,253,176,219,31,15,254,65,207,0,207,13,192,156,191,56,74,244,67,141,193,63,128,127,
115,99,32,123,8,3,168,36,64,8,33,132,184,158,245,31,176,29,63,150,225,187,112,199,196,124,204,254,127,20,2,64,5,192,171,0,56,169,0,53,
14,87,6,32,55,32,169,10,64,8,33,132,184,62,49,198,224,22,60,11,246,209,148,64,156,239,131,202,192,154,3,128,26,1,187,13,184,180,0,135,
10,244,13,68,105,0,66,8,33,196,87,230,5,216,132,230,221,80,231,73,128,110,168,215,90,109,89,150,117,153,53,188,239,22,63,103,8,238,189,134,
201,4,254,222,178,44,201,148,7,32,132,16,66,92,93,248,115,232,126,111,88,223,168,44,208,187,247,214,90,47,10,128,127,104,148,228,135,140,6,14,
152,153,38,1,9,33,132,16,95,17,104,217,187,144,247,254,254,216,20,200,229,118,41,229,209,128,191,16,130,69,156,228,199,238,125,44,255,195,230,1,
184,242,190,178,108,74,0,20,66,8,33,190,50,15,128,203,97,84,4,82,74,150,82,122,148,184,15,85,123,15,19,128,185,215,191,255,246,21,98,31,
97,108,49,8,59,19,237,226,254,87,8,64,8,33,132,184,174,245,191,250,254,57,87,207,243,248,220,96,199,114,64,159,224,139,94,132,136,194,28,133,
252,104,6,128,43,4,254,127,95,94,241,127,33,132,16,226,122,172,205,246,90,107,171,112,222,36,244,13,134,249,249,50,248,218,166,247,143,183,252,125,
241,226,197,35,141,1,91,8,242,198,96,68,112,232,33,0,117,1,20,66,8,33,174,140,91,242,88,238,135,195,252,208,83,239,125,123,208,19,176,134,
0,208,194,71,141,1,135,254,248,36,33,116,51,64,18,96,50,205,3,16,66,8,33,190,18,79,128,123,226,113,80,159,191,230,121,125,56,245,15,195,
247,152,207,151,99,140,54,207,179,157,78,167,71,201,5,232,70,0,151,191,153,61,196,24,114,206,33,198,152,164,0,8,33,132,16,87,37,186,112,119,
239,188,27,228,216,18,152,27,246,185,97,143,10,66,107,237,146,3,0,163,125,31,197,17,220,213,192,9,128,135,195,193,106,173,118,62,159,61,17,80,
3,129,132,16,66,136,231,199,93,244,1,147,246,177,175,63,203,104,204,252,71,249,142,221,126,35,91,249,24,231,247,215,252,55,87,9,164,148,44,231,
156,250,6,85,6,40,132,16,66,92,145,90,107,192,225,63,208,149,247,81,11,96,170,216,219,132,250,215,50,64,22,246,110,241,163,246,176,38,13,128,
203,161,111,88,22,191,16,66,8,113,125,130,245,48,0,54,235,243,230,125,232,189,71,131,29,229,186,135,15,114,206,15,30,0,76,22,88,150,101,237,
27,188,44,203,102,5,152,64,0,19,1,179,169,20,80,8,33,132,184,170,2,16,47,211,128,86,183,191,11,127,23,246,212,164,111,21,248,46,191,145,
141,38,129,90,4,119,26,194,54,193,254,222,52,77,22,99,76,148,3,32,132,16,66,136,231,39,155,89,27,133,238,71,141,252,240,127,92,222,127,71,
140,249,99,242,192,225,112,216,104,14,60,101,8,26,3,133,148,146,226,255,66,8,33,196,21,173,127,248,217,76,2,68,139,31,13,118,46,225,119,3,
126,245,14,120,140,31,63,180,110,109,167,148,192,95,247,54,193,178,254,133,16,66,136,175,198,11,128,114,152,75,246,81,17,64,89,142,213,0,176,108,
220,8,117,204,30,244,12,67,30,255,75,255,171,9,144,16,66,8,113,125,15,64,182,75,30,192,35,175,60,122,242,253,135,199,4,179,193,31,185,238,
223,71,10,242,136,65,215,42,112,99,56,73,80,8,33,132,16,87,35,94,68,111,119,187,131,81,142,49,127,14,3,212,90,215,46,129,30,214,223,180,
2,30,185,11,208,141,192,179,0,184,254,144,63,47,132,16,66,136,103,165,217,165,245,126,242,208,188,203,101,23,236,163,193,64,248,30,135,249,35,106,
9,94,90,128,127,123,187,65,44,47,192,100,193,24,163,149,82,20,2,16,66,8,33,174,235,1,112,47,192,69,35,232,114,25,135,3,113,59,224,141,
6,65,114,60,242,244,32,95,25,198,23,56,15,0,179,10,123,249,96,48,117,2,20,66,8,33,174,170,4,132,16,18,26,226,102,246,40,135,15,229,
181,43,1,62,52,200,223,139,49,62,52,239,225,1,64,110,221,99,35,32,140,255,163,6,34,132,16,66,136,171,178,38,1,98,54,63,182,240,207,57,
63,26,254,227,127,231,156,31,37,249,103,212,30,80,139,192,248,63,10,121,28,48,192,241,4,33,132,16,66,92,141,100,102,25,133,191,39,245,249,255,
94,33,128,121,2,104,188,123,238,222,58,12,8,107,4,89,208,179,103,192,87,234,97,2,41,1,66,8,33,196,85,45,127,179,75,252,63,185,32,199,
228,123,148,215,158,15,128,149,123,168,0,108,228,60,54,251,65,97,238,11,97,239,96,14,7,240,103,132,16,66,8,113,85,101,32,162,23,158,147,244,
209,88,199,120,191,203,117,175,8,136,49,94,92,9,152,252,135,110,3,142,243,187,192,103,183,130,16,66,8,33,174,74,52,179,124,153,5,244,144,201,
239,66,30,93,251,8,78,242,69,133,32,132,240,48,12,104,164,61,32,152,23,224,127,131,245,223,76,221,0,133,16,66,136,107,90,255,161,181,150,216,
165,207,173,129,113,78,128,47,227,115,1,124,249,181,17,144,91,247,46,220,185,188,96,179,7,224,1,160,57,0,114,7,8,33,132,16,215,161,217,197,
253,31,209,250,223,51,216,93,174,115,184,30,115,2,54,10,0,246,255,103,197,128,219,0,67,57,65,232,117,137,106,7,40,132,16,66,92,135,212,127,
26,203,102,76,252,27,129,125,125,48,132,31,177,161,143,11,119,95,25,106,11,163,97,64,57,103,220,160,66,0,66,8,33,196,245,136,33,132,60,114,
245,187,108,230,33,65,188,12,26,241,17,27,3,96,146,31,122,4,176,57,16,111,0,255,23,66,8,33,196,85,8,221,3,240,40,17,31,91,0,123,
251,126,124,223,204,214,28,0,44,5,140,35,77,193,19,6,124,37,92,243,143,195,128,112,99,66,8,33,132,184,142,245,111,151,28,128,181,21,48,90,
246,40,191,177,60,16,251,3,160,146,224,238,132,117,237,152,28,128,248,40,65,95,49,254,96,190,128,16,66,8,33,174,227,1,136,49,230,81,255,29,
172,226,107,173,13,123,246,140,154,2,109,98,9,220,62,208,251,7,115,57,129,91,253,106,2,36,132,16,66,124,53,30,128,90,107,12,33,68,150,219,
40,232,185,82,207,13,119,244,226,123,56,32,162,245,207,31,196,44,67,92,6,189,5,253,61,105,2,66,8,33,196,21,61,0,102,150,106,173,137,243,
238,48,33,208,193,201,128,44,199,87,121,239,111,240,194,232,78,240,191,49,174,0,53,136,33,198,40,5,64,8,33,132,184,30,9,173,127,207,195,195,
248,190,135,235,209,96,127,212,255,31,203,0,49,139,159,39,255,161,224,71,173,98,224,1,16,66,8,33,196,245,104,102,150,226,165,23,240,42,159,93,
46,163,50,96,102,235,111,52,220,81,174,155,65,243,30,23,244,57,231,85,192,123,87,64,95,49,46,139,189,2,106,173,210,2,132,16,66,136,43,122,
0,98,140,201,46,185,0,171,23,96,175,10,160,148,178,49,216,71,73,252,17,99,7,156,4,232,175,97,70,33,90,252,253,253,214,67,0,73,231,71,
8,33,132,184,10,193,204,82,107,45,184,80,71,15,128,191,198,239,177,213,239,239,151,82,46,33,0,238,246,231,43,195,41,129,254,191,43,3,190,161,
90,235,186,67,66,8,33,132,184,142,7,192,46,165,251,1,61,245,24,235,71,97,143,97,2,180,254,189,233,95,140,113,219,8,168,148,242,168,78,16,
181,11,108,250,179,174,224,242,66,48,13,3,18,66,8,33,174,234,1,48,179,128,37,125,156,172,143,9,253,46,167,177,9,16,122,1,178,47,128,181,
254,123,163,129,113,178,16,181,0,14,166,82,64,33,132,16,226,106,30,128,90,107,190,136,230,176,105,219,207,249,0,60,27,128,203,247,31,77,3,116,
1,239,22,63,10,253,209,12,0,12,23,244,214,132,74,4,20,66,8,33,174,131,183,2,14,163,1,125,40,236,93,41,192,198,63,24,46,88,243,253,
80,139,224,92,128,82,202,250,65,84,2,40,17,48,246,36,64,121,0,132,16,66,136,43,121,0,82,74,41,116,169,62,42,217,71,171,223,225,144,190,
203,244,181,17,80,74,233,145,219,223,147,255,80,91,96,79,65,79,8,84,35,32,33,132,16,226,186,132,214,90,246,102,64,24,227,71,97,63,10,3,
80,243,190,7,89,238,153,253,163,177,192,44,240,221,165,176,44,11,106,17,205,107,19,117,126,132,16,66,136,235,120,0,80,206,98,175,30,12,7,184,
204,94,155,253,144,146,144,115,182,156,243,69,129,112,15,128,15,253,193,100,64,212,30,56,60,0,217,133,169,181,230,149,0,66,8,33,132,184,130,7,
160,203,219,208,67,247,129,43,245,48,254,143,134,187,203,242,156,243,38,180,159,221,197,239,47,224,202,60,238,239,225,128,82,202,38,235,176,175,60,200,
250,23,66,8,33,174,74,182,222,10,152,91,248,143,188,0,46,203,49,57,208,167,249,174,57,0,220,29,8,19,6,80,208,243,12,0,95,110,158,231,
208,61,0,234,4,40,132,16,66,92,201,3,208,203,0,31,13,231,115,176,69,63,118,245,197,48,0,122,250,179,103,251,167,148,30,125,120,89,150,77,
3,1,238,52,212,87,236,253,137,133,16,66,8,113,37,15,64,79,0,12,104,249,99,249,190,153,173,158,122,156,22,200,37,128,165,148,117,133,155,45,
112,252,31,63,236,26,5,53,13,106,33,4,37,1,10,33,132,16,215,35,182,214,50,198,254,71,45,128,93,25,112,229,0,67,5,46,248,221,224,207,
236,230,247,24,1,11,122,174,12,0,183,66,80,30,128,16,66,8,113,85,82,55,182,3,246,243,247,28,61,175,232,115,227,29,21,4,151,237,152,192,
223,90,179,56,207,243,106,221,123,53,0,91,255,220,252,199,233,229,131,81,194,95,8,33,132,184,174,7,160,39,0,6,140,227,155,217,163,36,126,238,
6,136,114,220,195,251,33,132,75,8,0,173,123,87,4,124,69,216,1,144,103,2,64,120,64,33,0,33,132,16,226,138,30,128,110,112,63,202,246,71,
80,150,187,203,63,132,176,26,247,27,111,0,39,8,120,185,159,127,136,219,10,250,10,54,42,201,197,61,32,5,64,8,33,132,184,146,2,208,127,140,
171,247,220,104,199,156,128,189,198,64,190,76,8,193,50,206,9,102,193,143,240,112,160,82,138,107,17,33,112,114,128,16,66,8,33,158,131,198,10,64,
127,45,160,188,230,129,63,46,175,93,174,187,204,54,123,40,23,140,94,230,231,11,120,217,0,130,157,133,120,86,64,223,17,149,1,10,33,132,16,215,
35,134,16,210,94,195,31,159,221,131,242,27,195,248,46,248,55,211,0,89,208,187,181,207,237,127,71,26,4,37,7,78,58,63,66,8,33,196,85,72,
33,132,117,130,175,199,242,87,55,193,67,105,254,163,134,126,254,62,42,1,33,132,203,48,32,44,247,67,143,0,39,19,112,191,97,215,27,188,49,129,
16,66,8,33,158,157,96,102,57,198,248,200,3,128,165,126,172,12,184,225,142,50,123,35,199,253,5,76,12,96,109,2,203,10,6,45,129,67,175,77,
108,58,71,66,8,33,196,85,136,181,214,132,205,124,70,238,125,20,254,60,11,192,115,2,86,165,96,79,176,187,182,224,137,5,216,28,136,93,15,66,
8,33,132,184,174,7,192,46,97,128,77,135,94,179,199,225,123,86,4,184,162,207,123,1,100,255,7,135,6,120,55,33,116,49,184,34,128,27,146,34,
32,132,16,66,124,37,10,64,114,5,96,117,9,80,98,190,203,104,148,203,88,221,231,158,2,255,108,228,30,255,46,212,209,242,199,118,192,190,60,196,
17,188,28,65,121,0,66,8,33,196,149,20,128,16,66,68,97,142,2,31,13,116,92,102,52,47,96,51,13,208,45,124,127,17,75,5,92,91,104,173,
89,206,121,147,32,232,57,0,58,55,66,8,33,196,85,89,21,0,44,215,247,169,189,46,179,177,83,175,131,221,255,48,60,144,49,59,16,181,7,28,
45,136,141,130,188,17,80,140,209,149,131,32,15,128,16,66,8,113,61,15,64,140,49,181,214,18,135,236,201,35,191,25,249,203,213,123,236,5,136,156,
212,135,238,2,79,252,195,132,64,215,34,104,229,82,0,132,16,66,136,235,16,173,151,1,162,23,222,179,251,81,134,163,156,246,229,70,201,130,102,151,
172,194,71,86,63,246,6,192,31,212,30,112,3,118,41,1,212,44,0,33,132,16,226,25,45,255,46,95,67,173,53,181,214,210,200,213,143,86,63,118,
246,229,248,191,47,255,168,19,32,10,124,215,38,56,195,31,149,0,247,14,8,33,132,16,226,234,30,128,100,102,1,133,248,72,14,163,156,222,43,21,
92,147,0,241,13,183,252,177,76,0,189,1,254,186,231,2,192,198,228,254,23,66,8,33,174,231,9,72,33,132,232,178,215,43,244,188,204,207,101,118,
8,97,77,12,196,42,191,81,247,192,136,217,129,140,191,62,234,10,232,43,233,255,75,1,16,66,8,33,174,167,0,228,24,99,228,86,192,220,252,199,
43,246,220,88,231,101,92,118,119,133,33,110,70,7,114,188,0,178,253,55,19,1,105,163,237,112,56,232,20,9,33,132,16,87,242,0,180,214,162,203,
106,247,2,112,103,64,55,234,177,183,15,122,249,81,17,200,60,61,200,23,218,155,56,228,138,129,47,7,59,39,132,16,66,136,231,199,115,0,34,91,
243,94,169,231,225,0,151,207,44,211,241,247,250,89,94,192,87,232,241,3,212,52,112,82,32,36,30,132,16,66,56,159,207,58,69,66,8,33,196,21,
60,0,49,198,228,50,27,179,251,125,192,15,90,250,32,156,31,121,245,83,74,171,188,95,115,0,60,102,224,31,194,88,63,186,14,124,131,48,84,160,
201,3,32,132,16,66,92,79,1,232,30,128,224,130,28,19,243,81,192,115,182,63,90,252,156,174,151,241,69,236,40,228,130,158,155,14,224,104,65,159,
40,84,107,141,82,2,132,16,66,136,171,16,187,7,32,225,108,30,55,206,209,218,71,57,141,138,1,134,251,215,78,130,92,26,128,137,128,235,204,96,
40,7,196,124,129,156,243,154,132,48,77,83,214,57,18,66,8,33,158,95,1,232,77,128,34,26,230,56,19,192,241,134,64,238,234,199,105,128,211,52,
109,114,3,54,66,155,199,10,186,22,129,153,255,160,28,132,121,158,13,44,255,166,115,36,132,16,66,60,191,2,80,107,93,67,0,152,221,143,150,254,
178,44,27,175,189,27,232,174,24,96,185,160,153,93,102,1,184,139,0,27,6,140,250,8,163,38,1,110,136,208,119,76,8,33,132,16,207,207,218,8,
136,61,245,108,188,99,40,0,123,249,184,156,247,223,93,129,136,27,225,143,153,133,184,114,78,10,12,33,88,206,217,181,12,229,0,8,33,132,16,215,
33,197,24,167,16,66,172,181,174,150,62,230,2,56,44,236,57,108,143,101,132,107,18,32,38,20,96,140,193,255,247,247,189,205,160,191,7,138,129,114,
0,132,16,66,136,231,39,218,37,15,32,160,44,70,161,207,249,124,92,5,80,107,181,30,182,95,101,126,196,70,63,88,234,135,37,127,168,97,120,155,
193,16,130,55,29,136,173,53,89,255,66,8,33,196,245,20,128,220,90,11,108,245,187,247,222,61,248,152,233,207,163,130,217,91,16,49,190,143,165,2,
248,227,26,3,14,9,130,81,131,173,239,152,70,3,10,33,132,16,207,79,178,75,231,222,181,19,224,83,53,255,152,219,199,175,33,25,107,8,83,74,
235,20,33,172,4,216,115,45,244,247,66,140,209,155,20,8,33,132,16,226,153,21,128,16,194,58,14,120,212,241,143,7,247,161,146,192,222,253,181,221,
255,52,77,235,10,124,190,48,247,20,118,220,234,199,121,196,118,169,36,88,203,19,132,16,66,8,241,236,30,128,212,141,237,77,153,62,90,255,152,245,
143,222,1,94,206,101,124,44,165,60,154,21,140,90,133,255,198,149,249,178,62,31,32,132,16,115,206,242,0,8,33,132,16,207,79,52,179,169,231,220,
93,6,240,64,172,31,7,248,161,23,0,39,249,162,60,207,57,95,18,252,71,77,3,48,121,0,21,131,24,227,90,1,0,27,13,49,198,184,44,139,
60,0,66,8,33,196,243,147,251,79,24,245,234,193,198,64,168,8,32,88,54,232,242,62,226,132,63,119,251,143,26,1,121,75,65,156,1,96,102,205,
75,0,83,74,42,3,20,66,8,33,174,224,1,136,49,230,16,66,112,247,61,10,122,108,213,239,165,250,232,250,71,89,142,115,2,54,101,128,190,128,
143,22,228,15,249,6,189,153,128,191,95,74,145,251,95,8,33,132,184,146,7,160,181,150,188,218,206,93,251,232,238,119,35,29,91,3,251,50,163,248,
191,89,111,5,140,67,125,240,3,216,112,0,135,2,225,123,30,6,200,57,79,190,61,157,43,33,132,16,226,217,240,73,128,129,203,245,209,24,119,249,
237,184,188,198,193,64,216,51,32,250,66,216,55,24,219,252,226,232,95,143,27,60,114,35,196,168,62,0,66,8,33,196,149,20,128,24,99,198,118,253,
40,232,49,60,191,25,247,11,57,1,211,52,173,61,124,60,116,176,54,21,112,215,65,140,113,21,242,216,234,151,67,1,232,41,176,222,165,72,231,72,
8,33,132,120,126,5,0,251,0,96,110,158,247,238,65,193,239,46,126,87,2,176,114,111,51,204,15,255,161,22,191,155,89,195,107,239,96,104,13,236,
203,155,89,58,28,14,234,5,32,132,16,66,60,63,185,214,186,26,217,152,241,159,82,218,184,245,209,128,119,67,29,115,253,188,247,79,107,237,18,2,
224,41,127,252,195,73,5,174,85,64,141,97,108,173,73,1,16,66,8,33,158,15,247,243,167,46,99,45,132,208,54,86,60,228,230,97,204,31,67,4,
152,39,128,147,125,35,54,249,89,150,197,150,101,121,148,252,199,93,135,252,247,60,207,174,137,100,187,36,41,72,1,16,66,8,33,158,151,20,66,72,
220,150,159,229,180,255,239,225,0,84,18,74,41,107,168,127,109,28,228,31,64,23,2,143,0,246,215,49,254,191,44,203,26,34,232,218,70,148,2,32,
132,16,66,60,43,193,46,57,118,137,155,255,120,200,30,91,247,175,37,126,144,48,136,127,251,255,107,8,192,108,219,67,216,255,247,217,0,131,1,64,
54,77,147,229,156,45,231,108,190,115,82,0,132,16,66,136,231,247,0,120,21,0,26,226,48,149,247,145,144,71,153,62,207,243,230,53,179,158,3,192,
237,126,93,187,64,119,191,217,67,223,127,116,61,120,63,225,90,107,234,97,0,41,0,66,8,33,196,243,123,0,54,6,187,203,98,116,247,251,223,163,
241,191,238,25,240,126,0,221,19,16,31,245,20,70,247,63,183,9,70,47,192,178,44,235,68,192,214,154,202,0,133,16,66,136,231,37,90,111,4,180,
183,0,122,5,216,152,239,130,126,35,207,215,138,62,22,254,94,218,135,113,127,214,32,252,111,240,14,196,148,82,0,15,128,60,1,66,8,33,196,243,
224,125,0,12,189,0,104,160,99,211,62,254,9,33,172,141,128,92,182,151,82,44,227,32,1,207,20,68,247,2,214,22,62,138,31,60,40,9,10,1,
8,33,132,16,207,207,38,4,128,137,250,104,213,243,111,244,12,96,223,128,205,108,31,215,36,124,97,78,6,68,45,2,99,11,174,65,184,118,162,42,
0,33,132,16,226,58,10,64,8,33,187,188,230,222,61,216,230,119,84,30,200,83,3,157,232,214,61,54,8,240,198,2,56,27,0,251,5,96,91,193,
174,28,132,214,218,100,144,164,32,132,16,66,136,119,18,252,102,15,57,0,17,133,62,202,98,31,255,203,149,0,163,234,128,77,168,31,251,7,227,10,
115,206,155,215,209,67,128,202,194,241,120,180,156,115,136,49,6,121,0,132,16,66,136,103,87,4,124,26,224,198,141,239,114,153,243,245,70,101,253,46,
252,55,33,0,108,245,139,45,5,57,235,223,93,254,88,94,0,181,136,62,12,72,30,0,33,132,16,226,121,21,128,108,102,209,189,245,104,209,163,224,
71,25,238,239,161,192,231,238,190,145,75,7,208,253,143,25,131,184,130,101,89,54,90,197,52,77,169,181,22,236,161,111,177,16,66,8,33,222,157,216,
147,236,55,125,123,216,189,239,125,122,82,74,171,139,31,19,0,221,131,143,161,252,85,1,112,97,238,27,224,50,64,175,14,64,175,192,178,44,54,207,
179,181,214,44,95,90,2,202,3,32,132,16,66,60,179,7,192,103,1,112,50,31,54,233,115,25,206,249,123,152,200,143,229,252,121,212,86,16,103,2,
248,6,176,68,208,87,10,109,130,83,173,53,74,1,16,66,8,33,158,215,3,80,107,77,33,132,216,221,1,27,43,126,89,150,71,73,126,163,252,0,
87,28,80,1,136,152,244,135,153,133,158,85,200,43,198,223,224,138,8,189,73,129,146,0,133,16,66,136,103,246,0,88,207,1,224,248,190,27,235,216,
190,223,251,246,160,156,198,208,193,170,72,248,27,24,39,192,21,187,75,1,53,143,65,98,65,136,49,62,217,170,80,8,33,132,16,95,220,3,16,99,
204,238,1,64,67,220,21,2,46,231,119,43,31,171,252,208,107,176,150,1,162,203,128,103,13,99,172,129,181,12,236,14,88,107,77,173,53,9,127,33,
132,16,226,153,21,128,46,95,19,247,229,137,49,110,4,191,217,195,144,62,7,101,187,247,0,216,84,1,96,162,0,118,14,66,173,129,59,8,225,6,
186,247,64,57,0,66,8,33,196,51,43,0,102,150,107,173,17,61,240,156,232,231,194,222,59,3,162,2,128,179,126,112,0,96,68,87,190,91,244,222,
3,192,75,2,113,69,158,109,72,163,130,99,111,5,44,132,16,66,136,103,86,0,66,8,17,67,245,110,124,195,104,223,141,23,223,45,126,247,16,148,
82,214,9,190,46,199,51,182,248,117,43,127,154,166,77,108,1,171,3,48,55,128,6,9,105,22,128,16,66,8,241,188,36,51,155,90,107,17,43,243,
112,180,239,83,221,1,185,124,127,211,71,192,255,112,65,238,218,130,175,4,7,0,109,246,168,215,30,246,56,68,232,30,0,229,1,8,33,132,16,207,
168,0,196,24,19,39,1,162,240,71,107,223,203,245,81,49,192,92,62,84,2,34,90,254,28,91,24,105,18,248,26,184,25,124,80,129,58,1,10,33,
132,16,207,71,180,75,207,158,192,45,125,29,108,244,227,238,125,12,229,95,250,244,173,242,250,161,67,32,186,3,120,120,192,158,155,193,55,8,180,62,
12,72,8,33,132,16,207,232,1,168,181,230,75,181,125,28,54,244,193,196,125,246,16,184,60,199,215,214,210,126,20,252,28,67,192,100,1,238,65,140,
45,131,187,7,65,33,0,33,132,16,226,153,21,128,148,82,54,179,128,222,119,110,1,236,174,127,236,219,195,229,253,190,204,170,12,240,192,0,119,21,
240,216,192,65,247,63,75,41,249,44,128,216,21,0,85,2,8,33,132,16,207,71,238,63,171,105,143,237,251,145,145,240,95,71,255,246,240,192,166,39,
0,186,248,125,1,119,47,96,47,0,110,18,228,27,59,28,14,86,107,13,18,254,66,8,33,196,179,179,150,1,118,57,28,220,24,231,246,190,220,15,
192,95,227,182,192,46,211,51,10,117,42,235,219,172,12,147,12,70,37,5,125,24,144,146,0,133,16,66,136,103,246,0,244,153,59,198,63,60,29,208,
61,3,236,254,199,36,127,151,239,113,164,33,112,30,0,190,231,127,187,146,208,255,111,221,91,144,117,174,132,16,66,136,103,35,133,16,114,107,45,112,
104,222,61,247,28,239,199,220,128,214,218,170,16,120,222,128,55,4,90,135,1,225,74,60,190,143,13,129,184,89,208,178,44,107,252,161,148,18,91,107,
10,3,8,33,132,16,207,172,0,152,217,20,66,8,163,9,128,220,191,7,155,5,225,228,63,172,226,91,95,103,55,191,247,11,246,215,120,226,208,52,
77,235,107,64,232,59,169,16,128,16,66,8,241,124,228,46,95,35,134,225,185,71,15,10,120,175,210,115,235,31,189,1,104,236,103,94,33,148,245,61,
138,33,184,230,192,93,1,115,206,77,101,128,66,8,33,196,243,43,0,41,165,52,146,201,40,240,221,234,119,119,191,191,79,198,250,131,91,33,165,135,
97,64,222,214,23,135,1,97,162,129,135,4,184,11,96,223,80,76,41,217,225,112,80,8,64,8,33,132,120,70,5,160,148,146,113,232,15,54,4,194,
94,255,216,175,199,13,118,254,237,203,212,90,47,30,0,110,243,203,253,133,253,183,151,6,98,104,0,154,15,228,243,249,172,16,128,16,66,8,241,124,
36,123,72,176,111,165,148,224,241,253,90,235,26,178,71,225,63,154,228,139,205,251,214,18,127,76,28,64,107,31,231,6,243,52,33,255,189,44,139,193,
52,193,56,225,16,98,33,132,16,66,124,89,220,160,206,33,132,204,174,124,20,228,216,0,136,187,247,98,110,0,42,4,102,221,117,239,44,203,242,104,
180,160,91,248,56,97,8,38,1,134,174,48,196,222,7,64,8,33,132,16,207,67,48,179,201,46,165,128,143,132,57,102,249,187,50,128,37,130,40,236,
125,121,247,228,167,148,46,110,133,24,163,149,82,134,83,255,114,206,155,6,2,158,31,64,238,133,48,77,83,50,37,1,10,33,132,16,207,169,0,228,
62,113,119,21,226,220,143,103,148,24,136,127,115,110,192,250,89,23,232,57,231,213,117,128,99,5,247,42,1,176,6,113,89,22,47,3,148,2,32,132,
16,66,60,163,2,16,99,156,48,134,143,137,248,216,16,104,52,204,15,203,251,177,172,127,89,22,203,28,215,199,21,96,201,159,255,246,149,184,18,48,
207,179,197,24,67,140,49,183,214,164,0,8,33,132,16,207,167,0,76,102,54,177,165,239,114,153,75,1,81,94,187,194,128,83,0,55,227,130,205,108,
51,0,8,251,2,120,204,223,53,14,95,14,123,6,116,207,65,104,173,229,236,233,136,66,8,33,132,120,87,98,87,0,86,217,202,137,125,152,168,143,
255,179,50,224,101,132,181,214,135,4,126,92,209,83,173,3,57,145,192,195,5,93,179,136,93,248,203,3,32,132,16,66,188,187,229,143,10,64,194,150,
252,102,23,111,188,27,233,171,182,64,101,250,46,195,57,164,191,190,142,194,157,99,9,163,105,128,220,55,0,194,1,169,181,38,15,128,16,66,8,241,
124,30,128,67,8,33,185,160,199,100,125,124,205,103,244,224,107,184,60,54,252,91,13,125,94,0,255,246,38,3,24,6,0,171,223,151,111,93,129,152,
192,3,160,134,64,66,8,33,196,243,40,0,217,108,91,239,207,22,63,190,206,213,124,104,200,227,103,34,118,14,242,13,112,50,32,198,24,220,245,143,
33,130,190,241,156,82,82,35,32,33,132,16,226,153,20,128,24,227,100,118,233,218,139,245,253,40,224,75,41,182,44,203,198,27,192,9,131,110,200,123,
117,64,8,225,82,5,224,43,241,204,126,156,8,136,165,7,94,250,199,229,6,189,140,208,203,0,131,60,0,66,8,33,196,59,147,186,7,32,185,112,
231,154,126,110,0,132,93,125,93,94,251,223,158,232,191,26,254,60,78,16,91,9,178,7,192,193,48,1,228,15,164,24,163,114,0,132,16,66,136,231,
33,183,214,14,214,171,0,48,95,207,229,48,118,233,229,252,60,148,227,44,235,251,103,226,234,14,192,102,1,123,43,36,161,143,253,2,178,61,204,45,
22,66,8,33,196,187,17,205,236,88,107,205,88,239,207,158,123,175,245,119,55,191,135,4,92,65,192,28,191,77,213,0,198,246,99,140,182,44,203,42,
240,125,133,211,52,61,218,128,43,0,80,250,159,90,107,147,61,148,47,8,33,132,16,226,29,60,0,49,198,67,140,49,161,240,31,54,245,1,87,63,
38,238,115,62,192,166,148,208,87,234,43,195,108,127,140,243,187,240,119,197,96,154,166,141,7,32,198,56,245,100,5,41,0,66,8,33,196,187,115,48,
179,41,132,176,86,236,185,156,118,99,157,251,245,96,30,0,142,5,70,207,253,90,221,199,173,126,71,224,192,1,92,25,186,34,74,41,158,3,32,5,
64,8,33,132,120,6,15,64,8,225,104,84,178,111,102,171,247,29,13,118,151,201,238,209,199,178,65,84,8,214,174,191,252,1,78,240,227,30,1,168,
48,224,123,49,198,76,30,0,41,2,66,8,33,196,59,40,0,221,11,16,205,236,145,53,239,174,126,30,16,228,21,123,254,211,141,244,181,130,96,85,
12,80,115,96,109,193,193,105,66,232,98,240,186,195,190,124,238,57,0,81,231,76,8,33,132,120,103,142,253,39,117,11,62,184,55,222,123,251,99,11,
127,55,204,93,216,99,165,128,131,137,255,209,63,192,113,127,94,49,183,254,229,57,196,173,181,216,67,0,82,0,132,16,66,136,119,199,251,0,132,81,
123,126,182,236,93,110,99,101,31,229,234,109,66,247,27,15,128,107,7,46,232,177,187,144,87,1,112,70,33,244,24,78,189,20,80,10,128,16,66,8,
241,238,28,82,74,135,16,194,35,99,29,7,242,97,179,190,121,158,55,214,63,231,249,97,103,223,56,114,239,163,118,225,31,228,81,131,174,48,120,238,
64,140,209,39,2,74,1,16,66,8,33,158,65,1,168,181,78,156,151,135,205,250,246,38,247,250,242,104,184,123,229,0,40,13,91,121,237,238,4,255,
16,119,7,196,18,3,51,67,215,67,232,211,0,149,252,39,132,16,66,188,59,147,153,29,186,48,111,40,163,93,246,66,47,158,205,192,31,204,252,119,
217,237,6,251,154,3,224,26,132,175,8,63,140,214,191,127,24,21,3,79,44,232,251,229,101,128,234,4,40,132,16,66,124,121,220,5,127,8,33,76,
92,133,231,178,217,21,2,206,203,227,86,253,232,25,192,80,64,116,109,194,87,132,90,3,39,28,120,135,33,158,8,216,255,143,173,181,100,10,1,8,
33,132,16,239,74,176,75,5,192,129,221,252,216,186,159,13,117,76,206,199,100,64,7,95,91,133,181,187,19,48,163,16,221,8,30,22,112,225,143,26,
73,87,16,112,26,160,16,66,8,33,222,77,1,200,49,198,41,165,244,168,55,143,203,105,255,223,151,65,129,239,94,122,238,239,3,157,2,227,198,165,
192,238,127,94,9,43,8,232,57,72,41,41,9,80,8,33,132,120,119,162,93,66,0,25,27,246,161,172,198,73,128,92,37,224,134,58,26,236,173,53,
155,231,121,253,59,162,219,96,228,242,71,119,195,250,161,174,36,96,191,225,214,90,108,173,5,121,0,132,16,66,136,231,81,0,106,173,107,150,223,168,
19,224,104,118,15,11,125,151,219,28,66,136,88,78,128,3,127,124,229,254,27,87,226,59,66,189,135,67,239,3,160,36,64,33,132,16,226,203,17,64,
1,200,49,198,196,134,58,246,2,192,132,124,108,8,100,102,143,42,4,92,222,251,168,224,117,28,48,91,253,60,69,136,221,15,254,58,132,3,162,93,
250,22,203,3,32,132,16,66,60,131,7,160,181,150,177,253,47,150,225,47,203,178,42,4,46,175,81,70,99,35,63,47,29,220,140,13,222,180,5,132,
137,127,156,92,128,138,0,215,22,250,202,82,74,174,4,8,33,132,16,226,29,21,128,62,103,103,35,127,177,98,207,203,0,177,28,144,21,129,46,159,
45,165,180,233,243,19,71,29,132,60,198,239,27,92,150,101,243,154,107,18,232,126,8,33,196,214,154,18,0,133,16,66,136,119,39,153,217,20,99,76,
46,204,177,188,15,133,186,217,197,221,207,249,0,28,198,231,210,193,232,157,129,80,91,192,154,67,116,43,160,6,194,211,3,47,31,87,14,128,16,66,
8,241,28,30,128,24,227,212,90,75,60,161,23,75,243,81,208,35,222,250,215,149,1,159,224,235,225,252,148,210,195,48,32,95,137,215,18,242,104,96,
76,46,112,69,128,70,14,134,158,7,160,28,0,33,132,16,226,221,200,181,214,131,153,37,239,221,239,214,190,199,242,205,30,134,1,113,27,96,44,233,
103,37,192,115,2,178,107,19,163,81,129,248,30,230,4,96,54,34,108,36,64,51,32,33,132,16,66,188,131,7,32,132,48,133,16,50,10,123,180,248,
57,44,239,66,126,175,21,176,203,243,181,155,239,251,239,191,111,239,191,255,254,163,15,113,95,97,118,49,212,90,237,112,56,88,206,57,116,79,64,8,
33,76,211,52,73,1,16,66,8,33,222,209,3,96,102,199,222,99,103,104,148,83,37,222,70,216,251,111,76,234,207,57,175,249,3,173,53,139,111,222,
188,177,55,111,222,108,154,4,112,19,32,246,12,140,218,17,150,82,66,140,49,205,243,44,5,64,8,33,132,120,119,5,96,234,9,246,27,153,140,97,
120,51,219,84,234,241,64,63,84,12,80,25,8,33,88,156,231,121,77,12,96,13,3,226,251,155,166,63,33,4,155,166,105,19,123,200,57,71,37,1,
10,33,132,16,207,163,0,244,36,192,224,66,27,173,123,20,248,94,214,135,10,2,118,253,195,105,191,203,178,60,132,18,88,51,64,15,0,150,14,184,
150,113,60,30,173,214,106,243,60,111,18,18,204,44,148,82,166,140,173,135,132,16,66,8,241,101,72,102,118,48,179,228,22,61,118,238,229,132,191,189,
209,191,220,186,31,203,9,35,246,247,103,69,96,51,55,184,191,239,25,132,56,84,160,215,31,134,105,154,178,169,17,144,16,66,8,241,206,30,0,51,
59,250,196,190,90,235,198,19,224,96,23,64,108,4,132,153,255,24,66,216,228,13,236,213,249,131,101,191,201,250,199,242,3,170,10,8,61,1,80,10,
128,16,66,8,241,110,76,253,39,178,229,110,182,237,215,131,202,0,246,243,217,243,12,120,255,159,136,150,191,127,40,231,188,198,11,120,200,0,10,125,
28,23,220,95,203,125,36,176,153,89,211,249,19,66,8,33,190,20,135,24,227,193,236,97,102,15,130,6,58,190,230,205,127,176,60,112,148,199,215,90,
123,232,3,128,174,1,236,11,224,194,30,221,7,188,35,102,214,14,135,67,48,179,9,20,0,33,132,16,66,124,121,15,192,161,181,22,209,218,31,53,
231,195,4,64,47,243,243,65,64,248,57,236,23,96,102,150,221,194,231,184,2,10,122,28,65,152,82,178,121,158,31,37,25,244,255,179,93,146,22,132,
16,66,8,241,14,30,128,238,5,88,95,112,225,238,158,122,23,238,44,147,113,89,172,232,243,207,172,57,0,57,231,53,166,143,127,251,138,208,250,47,
165,172,83,136,176,238,208,127,247,146,133,108,80,93,32,132,16,66,136,207,141,187,216,143,110,80,215,90,27,207,230,217,88,242,61,108,143,70,57,190,
239,203,99,126,223,154,4,232,49,252,243,249,252,168,28,16,53,10,28,72,224,159,193,132,192,24,99,246,152,133,206,161,16,66,8,241,78,30,128,27,
148,189,174,4,248,28,158,117,172,47,148,3,186,155,31,219,4,163,18,48,207,243,195,242,28,235,71,119,255,170,142,244,112,128,143,255,229,228,2,215,
64,14,135,131,20,0,33,132,16,226,221,136,102,118,155,82,154,80,6,187,50,224,50,27,147,248,93,232,187,151,30,189,4,56,20,8,101,123,196,172,
126,140,15,160,229,255,242,229,203,53,246,239,43,199,110,67,222,93,104,89,150,67,140,113,178,135,137,128,154,12,40,132,16,66,124,9,5,192,46,179,
0,30,37,239,185,240,199,164,64,175,218,227,25,62,46,211,185,87,64,173,213,242,104,90,144,217,197,197,127,56,28,86,45,130,167,15,241,152,65,79,
2,204,57,31,229,1,16,66,8,33,190,48,193,46,57,0,217,46,238,255,3,10,114,23,224,168,12,120,56,222,101,53,87,234,249,231,114,206,155,106,
190,16,194,118,28,48,106,13,24,59,56,157,78,86,107,93,67,0,190,209,65,99,130,41,132,112,52,53,3,18,66,8,33,190,44,217,204,94,180,214,
14,88,150,15,178,118,99,128,187,133,239,203,250,160,160,16,194,218,23,192,171,248,188,155,175,153,89,68,109,1,155,5,120,44,129,19,1,61,241,192,
119,130,38,4,230,148,210,209,52,16,72,8,33,132,120,23,5,224,54,132,112,64,97,63,106,206,231,255,59,163,215,56,129,208,7,0,70,124,3,51,
9,81,147,192,21,248,107,232,78,240,140,196,214,218,20,66,184,149,7,64,8,33,132,248,210,76,102,246,178,181,118,228,201,126,46,115,177,2,15,189,
2,100,148,63,146,235,152,204,31,221,202,199,41,67,190,32,122,1,56,123,112,228,29,72,41,29,115,206,183,125,231,133,16,66,8,241,197,57,154,217,
139,222,91,103,35,119,205,30,122,246,96,21,31,214,249,163,55,223,101,180,27,234,62,7,160,127,54,110,178,8,49,23,32,165,100,135,195,97,19,95,
240,223,27,45,162,43,10,181,214,148,82,122,97,151,236,69,33,132,16,66,124,113,94,132,16,222,179,158,80,239,238,126,24,226,179,201,201,99,37,128,
219,251,99,25,255,198,219,239,66,191,148,178,25,0,228,11,186,214,192,110,6,215,74,176,59,96,206,121,138,49,190,103,106,7,44,132,16,66,124,89,
94,118,89,58,117,3,61,160,220,197,178,62,151,217,152,203,231,109,128,93,102,187,135,159,243,7,54,125,0,48,185,15,21,1,215,28,92,251,240,21,
185,245,31,99,12,221,45,145,15,135,195,251,102,246,74,231,79,8,33,132,120,39,15,64,118,97,205,83,253,176,98,15,243,243,70,67,253,176,227,239,
178,44,15,141,131,184,235,31,54,9,192,161,2,232,238,71,247,131,175,188,239,64,58,30,143,175,82,74,31,244,213,105,36,176,16,66,8,241,249,112,
153,249,65,107,237,195,110,249,55,151,185,216,227,31,59,247,162,140,230,196,125,159,12,136,73,130,171,60,231,150,191,88,219,143,94,1,84,20,48,31,
192,61,6,102,214,122,98,194,7,135,195,225,3,83,41,160,16,66,8,241,69,201,102,246,97,107,237,61,108,183,143,86,60,116,223,221,180,253,101,227,
29,43,252,176,161,144,135,237,35,215,12,206,243,188,90,253,46,220,121,0,129,175,24,39,2,194,207,251,55,55,55,31,217,37,139,209,76,237,128,133,
16,66,136,207,194,101,229,193,204,62,234,33,128,71,109,247,83,74,235,15,134,4,216,72,71,111,61,39,250,251,228,192,8,22,252,186,48,38,246,161,
219,31,255,63,28,14,118,56,28,108,89,150,77,199,161,16,194,123,135,195,225,235,166,74,0,33,132,16,226,139,114,107,102,223,76,41,189,114,139,30,
107,250,61,126,239,66,30,19,244,209,35,224,198,185,255,198,4,64,87,44,34,90,255,168,53,224,255,28,6,240,152,194,249,124,222,228,15,44,203,98,
199,227,241,189,227,241,248,45,51,123,79,231,81,8,33,132,248,66,124,96,102,31,135,16,110,201,187,190,73,4,100,107,159,227,255,216,203,7,231,249,
120,181,95,173,213,162,187,17,92,163,64,55,191,107,14,174,61,140,70,11,226,50,157,155,105,154,190,121,123,123,251,13,157,71,33,132,16,226,11,241,
245,24,227,199,49,198,53,140,142,110,126,116,255,227,140,30,78,6,156,231,121,51,229,215,101,55,246,4,136,232,90,240,152,190,175,220,133,187,175,0,
107,13,145,174,0,132,148,82,203,57,31,143,199,227,183,110,110,110,190,105,15,147,141,132,16,66,8,177,143,203,202,143,205,236,59,173,181,100,102,141,
7,1,161,69,207,249,1,248,131,85,0,238,21,224,185,2,145,166,249,109,58,5,161,198,192,150,62,79,28,242,229,114,206,246,234,213,171,111,221,220,
220,124,215,30,242,0,148,8,40,132,16,66,60,205,209,204,190,19,99,252,216,229,172,153,109,230,238,240,0,63,244,216,251,107,216,183,7,133,190,79,
6,116,111,66,196,184,2,54,254,65,45,194,63,132,238,5,220,137,117,101,49,218,52,77,246,242,229,203,143,95,189,122,245,125,51,251,80,231,83,8,
33,132,120,18,55,146,223,51,179,95,13,33,124,141,59,252,185,65,238,191,57,243,127,212,7,128,135,248,161,18,177,153,5,224,96,46,0,10,119,212,
44,60,36,128,130,191,181,102,231,243,217,90,107,118,123,123,251,225,123,239,189,247,171,31,124,240,193,183,116,94,133,16,66,136,207,197,55,66,8,191,
158,82,122,207,195,242,104,177,187,124,198,185,0,44,159,177,77,191,87,233,161,18,176,233,5,224,2,221,123,7,123,155,64,116,27,224,164,64,158,30,
72,173,7,195,60,207,118,123,123,123,243,245,175,127,253,251,47,94,188,248,190,93,26,2,41,15,64,8,33,132,24,227,50,242,123,102,246,171,102,118,
232,50,56,96,245,157,153,109,134,250,96,75,96,52,202,49,116,128,178,154,13,254,77,14,0,102,24,162,182,224,27,117,215,131,199,18,92,33,192,157,
200,57,183,101,89,236,189,247,222,251,222,199,31,127,252,155,118,41,105,64,23,135,16,66,8,33,182,220,152,217,111,228,156,191,215,133,121,115,185,60,
250,141,229,250,88,170,63,2,135,251,97,88,33,162,38,129,49,3,95,49,230,8,160,7,0,53,10,223,153,195,225,96,55,55,55,118,115,115,99,239,
191,255,254,55,63,250,232,163,223,252,218,215,190,246,93,157,87,33,132,16,98,44,159,251,239,143,204,236,111,228,156,63,118,139,222,127,99,238,29,26,
223,221,232,222,200,237,213,186,239,239,141,66,0,171,252,30,105,10,102,182,89,153,135,7,48,243,16,53,13,106,48,16,14,135,131,125,248,225,135,175,
190,247,189,239,253,245,143,63,254,248,7,118,233,109,172,48,128,16,66,8,177,197,101,227,247,99,140,191,19,66,120,213,229,234,58,2,152,199,255,98,
211,62,78,242,219,172,24,202,248,61,28,128,33,132,136,153,134,107,109,32,196,9,220,197,207,147,1,221,67,192,217,133,181,86,203,57,183,15,62,248,
32,126,247,187,223,253,193,119,190,243,157,223,190,189,189,253,38,105,58,66,8,33,132,172,255,11,55,102,246,59,211,52,253,166,153,5,116,255,163,197,
142,157,123,93,6,187,17,206,138,0,78,14,68,197,193,215,17,99,124,152,5,208,39,249,109,146,11,124,163,152,100,192,27,195,4,193,156,179,221,222,
222,174,229,128,31,125,244,209,183,191,255,253,239,255,55,190,253,237,111,255,166,132,191,16,66,8,49,228,91,33,132,191,109,102,127,109,36,188,93,176,
163,27,159,91,4,179,82,128,201,131,46,195,185,127,64,100,183,1,215,14,162,246,128,147,1,121,7,124,186,208,52,77,246,254,251,239,135,155,155,155,
246,245,175,127,253,246,215,126,237,215,254,165,239,124,231,59,127,211,46,61,1,154,20,1,33,132,16,226,34,90,237,82,41,247,55,114,206,255,74,74,
233,165,203,73,142,235,99,8,0,61,3,152,136,143,175,99,69,31,26,247,110,172,175,30,128,90,171,205,243,252,104,200,0,91,254,14,90,253,254,222,
178,44,150,82,178,219,219,91,59,30,143,54,77,147,29,143,71,251,214,183,190,245,155,191,246,107,191,246,183,191,251,221,239,254,182,132,191,16,66,8,
113,17,159,253,247,215,205,236,95,75,41,253,54,10,107,76,2,196,215,88,246,114,217,31,90,249,88,189,135,191,253,115,17,51,250,113,210,144,239,136,
199,249,125,130,16,14,7,194,249,196,88,1,240,242,229,75,187,189,189,13,165,148,246,234,213,171,15,190,255,253,239,255,237,111,125,235,91,191,251,242,
229,203,143,229,5,16,66,8,33,86,235,255,183,114,206,255,70,140,241,235,46,31,217,16,95,63,0,9,129,232,218,247,46,190,232,41,64,185,206,73,
132,222,221,55,62,210,8,250,202,48,206,143,35,129,253,239,82,202,70,187,152,166,201,110,111,111,237,189,247,222,179,87,175,94,217,52,77,235,58,62,
254,248,227,223,254,213,95,253,213,127,253,253,247,223,255,219,102,54,73,9,16,66,8,33,235,223,190,110,102,127,119,154,166,223,141,49,70,76,234,243,
31,111,212,231,33,1,204,215,195,112,61,90,255,190,14,95,31,118,237,221,200,123,252,144,91,249,88,115,136,137,7,60,105,8,187,12,185,39,224,229,
203,151,118,56,28,60,39,32,156,207,231,118,56,28,222,255,246,183,191,253,175,127,235,91,223,250,187,47,95,190,252,45,157,123,33,132,16,191,228,214,
255,193,46,153,255,255,253,156,243,55,67,8,45,132,16,176,210,206,101,43,202,98,247,192,123,43,96,108,11,204,149,0,156,244,231,198,253,90,186,207,
43,230,15,98,44,2,75,16,56,254,224,49,255,195,225,96,135,195,97,117,51,204,243,108,175,95,191,182,23,47,94,252,245,111,127,251,219,127,247,199,
63,254,241,143,90,107,63,189,187,187,251,35,211,184,96,33,132,16,191,156,30,128,239,134,16,254,123,135,195,225,239,184,44,228,156,59,30,231,155,115,
94,19,251,48,241,143,147,5,113,92,176,217,67,249,62,78,3,108,173,93,170,0,92,123,192,154,127,28,63,56,207,243,234,82,64,101,1,51,12,111,
110,110,236,197,139,23,118,123,123,187,110,236,116,58,217,221,221,93,248,249,207,127,222,230,121,206,31,125,244,209,127,243,227,143,63,254,55,143,199,227,
127,171,187,62,20,10,16,66,8,241,203,198,7,102,246,119,14,135,195,255,40,231,252,65,74,169,133,11,171,149,238,134,55,182,230,95,91,248,14,74,
250,216,205,143,6,189,191,231,77,253,252,245,140,214,252,35,21,5,26,252,248,70,121,80,144,199,40,110,111,111,237,229,203,151,118,115,115,99,173,53,
251,244,211,79,237,116,58,217,235,215,175,237,245,235,215,225,237,219,183,45,132,240,181,143,63,254,248,223,124,243,230,205,167,243,60,159,94,191,126,253,
15,204,236,231,186,22,132,16,66,252,146,240,194,204,254,229,155,155,155,255,241,241,120,252,155,221,245,191,113,225,187,188,117,225,141,242,151,147,2,49,
12,224,110,254,189,4,66,95,135,151,237,103,23,240,104,221,99,131,31,116,59,156,207,231,117,35,190,188,39,37,164,148,236,230,230,198,204,204,206,231,
179,157,207,103,123,251,246,173,221,223,223,175,158,128,211,233,212,94,188,120,241,253,239,124,231,59,255,221,101,89,230,148,82,252,228,147,79,254,125,51,
251,19,112,139,40,36,32,132,16,226,175,34,71,51,251,65,74,233,223,185,185,185,249,183,115,206,177,214,218,66,8,1,199,254,162,149,143,202,129,217,
182,27,47,43,6,184,60,123,243,209,176,95,187,246,114,115,1,222,137,148,146,205,243,188,113,31,184,246,128,74,128,187,255,207,231,243,58,86,248,245,
235,215,246,233,167,159,174,115,137,207,231,115,88,150,165,77,211,244,91,223,252,230,55,91,206,121,10,33,188,186,187,187,251,15,207,231,243,239,155,217,
89,138,128,16,66,136,191,130,28,204,236,55,14,135,195,255,240,197,139,23,255,147,195,225,240,34,132,208,82,74,33,198,184,134,218,217,35,239,22,189,
135,233,61,100,239,198,186,15,7,114,195,220,227,252,232,61,112,47,190,203,238,213,184,79,41,61,74,254,67,33,239,222,1,23,248,56,13,208,119,230,
120,60,218,205,205,141,29,14,7,139,49,218,253,253,189,189,125,251,214,94,191,126,109,111,222,188,177,183,111,223,218,249,124,118,205,35,204,243,108,55,
55,55,127,227,131,15,62,184,169,181,126,152,115,254,198,207,126,246,179,127,92,74,249,207,204,236,199,102,134,13,143,241,104,72,41,16,66,8,241,151,
141,27,51,251,141,24,227,191,253,222,123,239,253,207,114,206,223,238,253,254,3,26,215,104,201,99,63,30,255,223,101,52,79,254,115,129,142,177,254,243,
249,252,40,137,208,229,183,43,16,217,181,4,238,254,199,253,131,93,81,240,223,174,52,44,203,98,211,52,217,52,77,102,102,238,238,183,215,175,95,219,
221,221,157,157,78,167,245,199,195,10,243,60,91,41,37,152,217,175,189,120,241,226,131,24,227,119,91,107,191,122,119,119,247,91,231,243,249,159,149,82,
126,223,204,254,204,204,238,118,132,254,103,37,14,74,81,16,66,8,241,231,5,122,177,223,179,75,179,159,255,193,7,31,124,240,63,61,30,143,191,177,
44,75,13,33,172,125,120,230,121,182,101,89,54,3,127,208,195,158,82,90,223,119,25,140,117,254,232,37,192,166,63,190,30,238,7,224,159,201,46,244,
125,165,40,248,71,201,7,222,43,192,95,119,15,128,127,246,238,238,206,222,188,121,179,122,1,78,167,147,157,207,103,187,191,191,183,121,158,215,92,2,
51,179,243,249,220,90,107,95,75,41,253,27,239,191,255,254,247,143,199,227,111,189,121,243,230,63,95,150,229,95,204,243,252,7,181,214,31,45,203,242,
99,51,251,153,153,189,181,75,136,160,188,131,128,255,60,21,7,82,30,132,16,66,188,139,208,111,118,201,177,251,166,153,253,203,183,183,183,255,214,237,
237,237,191,123,60,30,127,165,181,86,67,8,17,115,239,80,56,99,188,223,108,219,159,199,101,174,11,112,182,240,189,165,255,42,204,192,218,199,225,64,
254,247,163,62,0,158,240,231,201,127,24,115,112,106,173,54,77,211,186,83,63,248,193,15,172,148,178,90,254,238,250,255,228,147,79,236,124,62,175,218,
205,253,253,189,157,207,231,117,93,167,211,41,180,214,218,241,120,204,55,55,55,191,222,90,251,110,140,241,119,90,107,255,85,41,229,71,119,119,119,127,
180,44,203,159,149,82,126,188,44,203,207,205,236,211,82,202,167,221,51,112,103,102,167,254,51,155,217,210,127,74,255,169,240,243,28,194,93,202,131,16,
66,136,176,243,220,247,223,217,46,195,239,126,61,198,248,175,189,122,245,234,223,186,185,185,249,111,231,156,191,86,74,105,46,252,93,104,243,128,61,76,
254,115,203,62,231,188,201,17,224,198,124,46,236,49,135,143,21,139,101,89,86,101,192,149,135,140,13,127,112,238,48,90,249,56,5,48,165,180,198,43,
82,74,246,246,237,91,251,240,195,15,45,198,104,127,242,39,127,98,159,126,250,169,253,226,23,191,176,55,111,222,216,221,221,157,221,223,223,175,74,197,
253,253,189,149,82,86,143,65,111,32,20,250,250,91,8,225,56,77,211,175,153,217,247,115,206,175,99,140,63,171,181,254,244,124,62,255,188,181,246,243,
82,202,39,181,214,215,173,181,183,181,214,187,254,251,20,66,184,55,179,83,173,245,84,107,61,155,217,169,148,114,238,30,3,252,65,101,97,164,52,160,
242,208,224,247,87,161,60,72,145,16,66,136,175,94,128,127,209,103,241,232,181,108,151,242,190,143,204,236,123,211,52,253,206,225,112,248,87,111,110,110,
254,110,206,249,183,205,236,16,66,104,49,198,224,158,240,156,243,38,129,15,127,187,225,237,158,121,108,189,207,205,127,92,62,163,71,129,115,245,80,209,
192,252,130,236,177,133,90,171,189,122,245,106,141,215,163,86,225,74,1,38,12,250,23,56,157,78,246,79,255,233,63,181,223,253,221,223,181,187,187,59,
251,228,147,79,236,238,238,110,181,250,253,247,178,44,107,53,0,214,41,154,153,189,121,243,198,66,8,161,151,38,180,148,82,60,159,207,239,31,14,135,
247,91,107,191,58,77,83,93,150,229,84,74,185,15,33,220,215,90,239,205,236,62,132,112,106,173,157,74,41,167,214,218,185,43,3,39,51,59,207,243,
124,142,49,158,107,173,231,214,218,57,165,116,174,181,158,231,121,62,197,24,231,16,130,255,127,62,28,14,231,82,202,92,107,61,117,69,97,6,5,194,
149,134,185,255,191,192,207,25,148,134,133,188,14,207,165,60,124,145,11,86,138,131,16,226,151,89,96,127,158,103,225,151,121,78,70,248,201,118,201,232,
191,49,179,91,51,251,48,165,244,113,107,237,219,135,195,225,87,82,74,63,56,30,143,127,51,231,252,131,105,154,62,236,66,189,213,90,3,103,244,187,
108,229,146,61,23,216,56,218,215,236,18,14,240,229,112,29,232,69,96,33,143,101,133,190,188,203,253,236,59,20,66,176,55,111,222,172,97,0,116,23,
96,152,0,251,9,187,114,240,123,191,247,123,246,222,123,239,217,167,159,126,106,159,124,242,137,221,223,223,175,46,255,82,138,157,207,231,85,169,224,161,
5,247,247,247,235,14,245,117,251,28,228,214,227,29,97,89,150,24,99,188,77,41,221,98,178,98,255,210,45,231,220,82,74,165,181,86,90,107,53,165,
84,150,101,169,173,181,197,204,230,101,89,230,16,194,220,90,155,95,188,120,49,155,217,92,107,61,199,24,207,173,181,185,181,54,215,90,231,101,89,230,
24,227,201,204,206,181,214,115,173,213,63,119,170,181,206,93,201,56,155,217,57,132,112,238,235,57,149,82,102,51,155,251,107,39,51,59,245,191,207,203,
178,204,160,64,44,244,227,222,6,252,205,175,181,103,20,236,82,36,132,16,127,89,4,245,115,60,143,98,223,175,72,63,169,255,160,80,79,244,123,50,
179,41,231,124,48,179,99,107,237,96,102,183,49,198,151,49,198,87,49,198,87,173,181,247,14,135,195,71,49,198,111,133,16,190,57,77,211,119,90,107,
223,13,33,188,159,82,90,5,126,41,37,160,155,31,5,62,214,245,243,176,30,20,230,222,111,199,63,203,10,2,246,238,225,153,62,190,12,43,14,153,
135,253,120,131,0,175,255,199,201,67,190,242,245,172,244,229,63,253,244,83,251,39,255,228,159,216,215,191,254,117,59,159,207,246,250,245,107,171,181,218,
233,116,242,250,255,77,248,128,61,12,94,3,73,61,9,2,186,68,186,247,161,193,65,11,93,73,9,41,165,16,66,136,181,214,201,215,59,77,211,154,
171,224,109,137,185,103,114,8,161,134,16,106,41,165,134,16,234,178,44,53,165,84,115,206,165,214,186,44,23,181,235,28,66,88,106,173,75,41,197,255,
119,197,193,189,0,231,90,235,18,66,56,149,82,86,229,96,89,150,115,173,245,220,189,13,235,242,181,214,165,43,12,75,41,101,9,33,44,221,235,176,
128,18,113,238,138,196,253,178,44,248,26,122,34,56,108,225,138,67,35,229,225,185,60,17,207,117,211,75,201,16,226,175,134,112,126,174,123,58,208,79,
4,225,29,72,112,179,208,30,9,238,67,206,121,234,66,251,96,102,57,165,52,153,217,161,191,54,77,211,52,181,214,178,153,229,24,99,238,127,79,102,
54,133,16,166,24,227,148,82,58,132,16,14,102,118,147,115,62,180,214,94,196,24,111,205,236,69,8,225,229,52,77,31,148,82,222,139,49,190,72,41,
189,104,173,101,239,155,19,99,108,96,208,62,154,159,131,86,57,87,226,113,79,30,23,254,35,55,63,122,13,96,204,175,185,252,228,185,0,152,76,152,
125,69,232,9,192,216,2,39,43,184,182,226,159,241,247,126,241,139,95,172,73,10,111,222,188,89,55,124,127,127,255,200,181,225,97,0,236,115,140,202,
133,191,54,207,179,165,148,236,246,246,214,21,132,85,41,192,113,137,248,90,173,181,161,135,98,148,5,25,99,12,253,64,197,203,215,140,171,123,5,123,
48,79,211,180,238,39,55,80,104,173,181,82,74,53,179,22,66,168,173,181,218,90,243,80,192,226,127,215,90,139,109,67,7,179,153,45,165,148,165,181,
182,196,24,93,144,207,33,132,101,89,150,185,181,118,10,33,204,165,148,83,15,119,156,92,185,240,48,133,135,48,106,173,231,148,210,82,74,113,133,98,
238,194,127,54,51,87,46,206,93,153,57,193,190,120,248,130,61,18,123,10,196,158,34,209,254,2,61,176,164,108,136,191,12,130,248,90,51,80,218,21,
239,129,48,16,212,110,97,27,9,235,68,194,154,5,116,6,65,157,187,149,157,91,107,185,148,50,165,148,114,23,216,185,148,146,99,140,169,47,155,98,
140,217,127,106,173,185,11,234,156,115,206,243,60,79,49,198,195,52,77,83,41,229,96,151,184,251,33,198,56,133,16,114,140,241,144,82,202,33,132,169,
127,54,167,148,82,140,49,47,203,146,251,123,169,27,198,83,107,109,10,33,172,251,59,77,211,84,107,245,207,198,190,206,141,32,94,150,165,117,185,20,
90,107,1,5,174,123,213,49,172,238,114,18,13,93,15,183,227,156,30,156,216,203,74,2,202,58,172,34,64,225,207,229,253,235,250,176,135,48,54,17,
88,150,101,77,222,115,48,126,129,225,1,175,79,156,231,121,253,162,238,110,192,178,4,23,232,254,5,240,61,116,87,184,183,0,127,251,103,253,128,131,
107,101,77,144,232,95,50,224,62,207,243,188,118,50,220,155,118,8,83,14,155,43,19,28,246,64,229,103,89,150,112,113,70,132,196,90,29,42,80,216,
200,97,245,71,193,201,92,150,165,245,215,90,8,161,154,89,73,41,213,46,180,75,140,113,41,165,204,49,198,185,231,55,120,110,194,18,66,56,245,252,
134,197,189,11,190,124,15,133,44,174,0,212,90,231,174,32,248,122,206,238,85,232,239,99,238,195,18,66,224,112,197,28,66,40,203,178,212,156,243,178,
44,75,237,175,135,174,104,184,114,128,222,136,5,21,17,219,230,74,52,219,230,73,140,66,29,237,47,240,3,92,202,199,95,108,133,239,171,18,170,239,
178,190,118,229,99,25,6,2,57,14,4,49,10,231,85,104,79,211,20,231,121,118,171,103,130,223,193,5,180,127,214,255,111,173,173,235,138,49,174,130,
51,198,120,104,173,229,24,163,91,224,185,11,229,67,23,182,110,157,103,255,92,41,37,118,11,124,93,111,206,57,181,214,82,183,236,147,111,211,133,246,
171,87,175,178,153,29,166,105,202,203,178,228,24,227,42,208,47,17,229,152,90,107,241,34,243,99,236,219,176,195,225,16,188,105,14,90,231,56,152,7,
147,236,208,232,244,80,117,151,57,161,11,254,85,38,162,48,70,25,224,74,131,203,91,55,62,83,74,54,77,211,198,181,207,202,129,151,209,187,204,115,
89,131,222,116,127,13,173,127,76,56,92,171,254,208,213,128,49,8,20,196,174,185,184,240,246,21,161,80,244,47,138,109,8,67,8,118,115,115,179,238,
16,11,64,95,135,151,6,250,151,224,131,238,138,2,42,31,190,172,239,147,55,34,242,3,223,90,179,105,154,44,231,188,122,33,252,51,168,137,97,182,
229,249,124,14,163,248,10,55,81,224,198,10,126,50,74,41,141,79,10,151,121,44,203,18,160,79,179,255,29,106,173,177,223,0,155,129,75,168,13,98,
31,134,148,210,42,68,107,173,173,181,86,66,8,237,178,217,230,194,117,233,161,141,37,132,176,196,24,23,87,26,186,176,63,117,97,63,123,30,67,173,
117,233,10,199,170,64,148,139,134,228,39,177,180,214,74,173,181,196,24,107,223,94,169,181,182,24,99,105,173,205,102,86,106,173,115,173,181,244,228,203,
185,214,186,230,66,244,60,138,245,255,82,74,201,57,151,238,165,88,72,129,224,36,203,5,148,141,186,163,80,184,70,135,10,134,209,223,248,64,102,139,
236,169,176,137,4,250,95,14,65,123,109,69,133,127,55,178,140,145,184,99,49,91,23,162,46,164,189,118,220,224,189,8,235,206,176,140,255,31,167,105,
202,243,60,175,86,114,23,144,83,23,206,135,46,116,39,187,244,161,63,196,24,221,53,62,117,235,218,93,224,83,140,49,213,90,99,140,49,29,143,199,
232,255,119,65,234,86,111,170,181,198,148,210,20,66,72,93,160,199,46,148,83,8,33,247,159,148,82,154,74,41,83,8,33,231,156,115,8,33,215,90,
253,51,217,45,127,51,75,173,181,116,56,28,226,178,44,126,76,66,23,220,193,61,181,173,181,216,90,11,241,194,154,188,94,107,181,183,111,223,174,50,
6,187,215,162,197,203,6,44,10,249,158,79,182,26,167,108,184,129,12,9,224,178,223,24,156,56,75,7,229,34,151,210,243,126,178,236,67,37,1,101,
129,123,1,208,226,71,48,191,14,243,12,220,163,205,165,132,153,107,16,209,253,143,94,1,20,118,252,62,10,68,92,185,127,113,108,43,236,95,168,148,
178,198,233,89,233,64,229,192,151,199,74,2,210,192,30,253,140,74,33,248,55,187,98,88,249,193,117,96,104,130,99,57,254,189,250,231,3,30,112,247,
94,248,186,93,153,226,4,13,60,86,189,78,116,179,125,247,96,224,3,167,135,67,82,107,45,249,197,133,51,27,240,188,30,14,135,77,34,9,148,96,
182,30,194,104,93,145,168,102,214,82,74,117,89,150,218,5,124,233,175,215,46,252,173,214,234,202,70,245,188,12,23,196,158,47,209,21,9,87,32,60,
228,224,97,142,83,8,161,184,240,111,173,45,221,59,81,186,39,195,149,150,141,240,239,138,75,89,150,165,214,90,231,238,57,113,5,165,244,112,139,135,
93,150,129,55,194,232,111,179,253,92,137,153,150,199,48,137,135,114,112,255,202,78,8,197,143,29,11,134,242,25,194,47,144,224,248,60,2,115,93,246,
123,223,251,158,253,225,31,254,225,23,217,222,87,73,4,1,136,194,147,221,201,137,142,67,2,193,135,150,238,151,113,169,227,62,52,178,150,141,133,108,
206,25,99,205,214,5,168,145,48,199,207,251,51,35,130,224,94,19,207,90,107,185,191,151,250,223,169,148,18,186,107,59,244,33,49,217,159,73,165,148,
212,99,149,177,11,249,216,90,203,181,214,100,102,249,246,246,54,135,16,166,110,237,78,238,198,78,41,29,67,8,185,187,179,15,93,200,79,102,54,117,
151,119,174,181,166,110,133,231,158,123,149,251,51,48,154,89,232,150,114,236,207,183,20,66,72,181,214,208,149,130,208,133,127,8,33,196,254,156,137,254,
249,30,110,13,61,87,107,35,99,82,74,118,56,28,214,68,112,127,118,77,211,180,62,39,71,66,14,173,116,120,173,141,228,144,111,7,194,196,129,101,
141,63,19,221,123,236,185,99,254,183,27,188,216,128,135,71,238,98,104,220,45,120,52,38,49,211,223,229,18,30,15,12,35,96,39,64,92,15,126,63,
12,31,112,91,96,236,26,200,223,21,189,28,203,178,88,248,245,95,255,245,251,211,233,116,4,43,246,145,166,194,174,12,20,50,232,5,192,47,236,86,
57,186,232,209,107,224,59,136,214,54,151,52,112,126,128,159,8,20,204,156,4,193,174,125,214,242,80,184,227,231,240,68,97,166,37,42,25,248,29,120,
130,34,231,29,224,126,239,133,30,240,164,224,126,177,86,200,219,220,83,78,98,140,13,215,137,223,31,53,194,126,129,6,191,232,252,92,96,158,195,40,
99,149,21,11,60,71,184,30,248,206,205,111,78,247,76,244,46,88,165,43,28,37,132,80,99,140,181,94,158,40,174,132,212,16,66,233,10,65,233,127,
175,159,243,223,102,182,76,211,84,223,188,121,83,160,10,100,233,110,185,165,148,82,99,140,235,182,250,111,107,173,181,195,225,80,75,41,237,124,62,183,
126,188,253,46,90,186,71,165,117,143,73,141,49,46,173,53,87,52,150,94,29,178,116,175,198,210,189,37,30,154,41,165,148,37,165,84,204,172,150,82,
26,40,81,235,185,74,41,181,243,249,204,222,136,245,26,115,193,135,247,14,254,253,20,126,31,211,67,203,149,59,12,121,217,225,112,216,228,243,240,126,
240,235,159,181,189,17,190,223,176,204,70,177,233,15,229,4,66,120,181,108,75,41,17,92,202,232,166,14,241,98,66,186,50,28,217,186,26,89,91,24,
111,117,97,224,174,219,46,100,125,255,82,143,243,78,221,59,151,98,140,169,91,181,169,11,181,216,90,243,207,184,37,232,225,65,143,255,166,24,99,235,
86,109,10,125,5,238,241,11,33,164,156,115,234,73,204,169,223,123,57,231,28,122,34,118,188,28,226,228,130,53,245,125,207,96,153,187,33,224,127,199,
190,93,183,238,35,44,27,220,138,78,41,5,60,86,126,143,123,82,154,27,12,254,191,123,89,71,214,49,62,247,124,29,3,67,167,161,225,133,181,240,
152,193,78,9,114,27,11,219,27,208,205,243,188,10,105,12,181,226,118,81,9,224,231,26,134,172,89,112,250,119,117,163,138,93,255,190,29,204,226,71,
239,183,135,206,221,211,236,10,13,183,242,197,125,227,231,173,27,140,35,111,132,203,65,20,242,190,223,126,60,240,183,159,51,14,77,31,143,199,83,246,
47,128,153,136,24,243,102,203,159,15,40,190,143,154,14,158,80,94,198,119,20,93,25,236,133,56,28,14,143,4,38,186,81,88,11,228,234,4,204,89,
224,11,2,181,38,246,62,96,37,4,127,6,251,31,224,69,176,209,168,64,27,28,121,80,80,120,227,114,184,143,163,209,142,236,129,192,49,205,80,193,
17,248,225,143,74,149,87,68,248,185,240,11,9,21,172,126,161,55,247,186,240,113,197,115,69,110,177,245,134,233,15,138,224,73,155,49,70,111,246,148,
240,252,161,2,197,223,145,31,76,124,19,250,254,28,143,71,251,248,227,143,219,39,159,124,210,238,238,238,90,206,185,246,33,27,173,214,90,189,122,4,
66,3,1,19,103,94,188,120,81,47,147,56,55,138,91,233,223,11,21,150,210,5,125,9,33,44,61,236,177,38,114,246,18,209,18,66,240,252,139,122,
9,51,150,234,10,70,41,165,117,133,100,77,6,227,118,219,224,25,11,253,56,180,126,173,132,90,107,132,125,95,133,76,63,54,238,205,241,107,200,147,
83,55,231,23,143,245,225,112,216,88,56,60,54,20,207,1,42,125,248,27,239,47,22,186,35,229,32,60,92,80,45,132,16,217,61,30,99,76,253,58,
206,189,87,186,199,148,147,199,123,251,185,234,30,229,48,244,92,226,179,201,133,6,60,23,66,167,117,193,24,192,42,141,173,181,84,107,13,93,112,134,
238,30,119,23,184,47,239,150,114,131,231,86,232,203,112,60,57,116,171,223,191,191,223,27,161,11,233,214,63,23,124,25,124,246,184,7,143,159,11,163,
252,45,76,244,66,171,148,151,67,131,160,43,169,67,133,15,207,173,11,87,30,70,3,201,224,129,115,168,232,30,14,156,188,134,134,34,42,16,163,237,
184,32,99,11,216,255,199,80,50,134,173,71,235,70,1,201,50,1,199,229,250,235,94,17,199,83,246,80,94,56,190,31,190,47,94,5,199,57,6,123,
137,121,108,204,250,241,65,67,140,239,85,44,239,195,102,66,254,28,103,79,253,234,17,246,131,197,43,229,121,195,124,226,240,34,27,185,32,208,98,31,
89,47,40,56,217,154,199,97,7,248,69,240,102,71,165,5,45,87,220,87,142,155,160,197,140,39,31,15,52,150,82,224,119,102,203,28,5,48,94,80,
60,203,153,149,35,60,248,40,56,241,4,113,14,128,175,239,112,56,172,205,149,88,193,226,228,14,204,26,197,30,209,163,4,21,174,27,237,15,38,227,
124,4,23,80,120,29,248,181,195,199,203,47,70,14,171,184,80,227,122,84,14,195,248,69,139,163,167,41,147,54,192,49,11,80,33,146,56,255,2,143,
51,107,193,236,37,217,179,200,249,58,115,133,202,15,189,231,65,116,15,197,42,124,115,206,165,95,187,190,191,238,170,244,101,31,245,215,232,251,146,248,
1,140,94,27,247,88,208,126,7,82,88,27,221,11,158,179,177,121,24,178,162,140,231,146,255,199,123,159,203,150,240,220,113,174,14,60,35,98,206,57,
248,118,93,17,234,239,187,159,217,92,96,66,210,86,232,222,0,87,126,134,77,202,56,188,231,231,8,247,195,5,42,62,171,240,217,192,74,60,134,206,
184,17,26,222,227,254,12,229,103,16,62,208,253,125,111,237,138,138,153,95,95,236,141,244,123,164,231,217,236,198,120,177,117,59,63,27,187,203,126,125,
38,248,245,214,143,219,163,227,137,223,157,61,129,174,56,242,125,118,60,30,55,150,46,123,6,124,29,199,227,113,35,112,241,186,199,124,47,220,23,204,
219,66,33,142,251,138,199,14,250,202,60,122,222,142,66,193,188,207,252,252,230,220,46,188,207,112,255,241,121,137,138,7,222,43,152,167,54,10,111,96,
166,63,94,187,35,165,7,151,195,247,48,164,192,251,176,217,222,175,252,202,175,220,215,90,143,94,247,143,15,61,214,170,49,68,128,66,31,45,57,140,
53,179,86,197,214,34,103,204,251,235,24,34,216,43,231,243,190,1,120,194,253,164,239,61,200,208,125,131,225,4,252,14,40,76,217,45,227,235,119,151,
14,190,134,94,15,22,110,120,114,89,224,141,142,51,127,175,81,165,4,91,105,28,82,216,139,151,241,48,8,180,64,247,46,20,110,61,201,253,170,81,
235,199,234,13,86,76,48,103,130,21,71,180,40,241,66,71,143,137,63,224,48,140,132,249,15,120,92,189,84,147,111,74,188,105,48,193,149,195,78,92,
10,203,30,49,126,112,178,101,252,100,22,25,41,215,156,120,202,15,77,190,62,49,28,52,178,216,249,125,14,71,141,30,30,163,135,34,10,0,126,96,
237,25,0,108,36,236,121,20,70,33,174,81,184,138,21,55,216,183,70,199,51,140,90,162,142,190,95,87,208,134,74,57,123,17,208,130,102,197,145,207,
231,232,186,225,48,167,123,10,70,247,43,215,106,187,162,226,61,76,240,186,29,157,31,238,231,194,10,47,95,119,203,178,172,219,64,143,31,122,9,248,
123,97,88,214,239,57,183,80,111,111,111,215,230,111,254,252,199,118,183,120,173,163,59,219,133,30,135,121,81,0,163,7,16,173,90,148,25,236,125,224,
240,4,62,39,48,4,134,121,89,104,108,128,226,181,81,156,70,247,1,15,241,113,5,108,228,181,28,61,187,71,207,93,84,240,240,126,192,170,54,44,
35,244,227,135,30,5,255,159,243,213,66,8,118,60,30,79,233,131,15,62,248,97,41,37,251,73,227,29,100,55,201,83,55,250,104,40,1,11,33,22,
96,40,28,240,226,230,36,189,209,252,99,252,226,126,17,62,21,158,64,205,140,179,48,249,70,221,100,74,66,57,36,222,124,30,10,128,24,252,198,242,
113,165,196,183,133,203,31,14,7,203,57,175,23,62,150,128,248,107,190,109,188,72,240,194,193,155,17,247,129,181,70,62,230,28,203,31,41,74,104,45,
121,140,152,31,40,163,144,16,119,146,228,7,228,232,26,192,115,113,115,115,243,72,211,231,235,106,228,206,228,135,168,123,50,192,93,27,106,173,97,154,
166,245,111,119,5,247,172,226,192,203,123,60,215,221,237,254,183,153,133,195,225,16,252,129,194,221,187,208,66,31,221,248,20,182,121,20,62,227,27,149,
195,90,188,45,254,225,196,32,180,12,240,61,30,30,50,186,143,71,251,63,186,135,89,73,96,87,227,168,185,201,19,110,207,128,215,0,43,245,30,115,
183,199,53,233,187,10,5,37,108,173,231,180,143,37,95,207,189,215,111,251,249,198,215,240,26,234,30,168,205,123,120,205,244,132,185,208,19,250,60,222,
30,220,18,247,239,238,94,71,62,14,126,174,189,28,27,135,178,141,26,186,236,101,172,243,177,29,61,231,70,117,233,124,126,246,18,201,40,148,240,40,
241,154,67,191,46,244,209,85,141,66,204,239,39,92,23,26,41,84,182,253,200,104,163,60,154,141,7,122,71,25,219,142,199,237,214,55,26,20,124,13,
99,162,30,150,166,243,241,29,229,87,176,193,201,231,0,243,25,208,139,129,202,40,238,63,231,185,161,178,196,134,203,32,207,167,100,76,108,192,19,130,
23,17,199,195,217,42,29,9,104,204,156,220,107,127,136,49,66,188,152,70,218,63,30,44,78,134,67,215,48,187,172,209,101,57,18,72,123,214,145,175,
147,133,43,30,116,46,13,100,55,34,91,213,172,9,242,49,69,173,17,221,139,120,225,224,3,28,21,19,84,182,56,84,193,23,177,95,232,120,14,248,
184,113,238,198,200,99,193,57,34,126,110,253,184,121,220,140,5,255,232,70,246,245,188,125,251,118,232,118,102,173,253,116,58,109,174,43,46,3,29,89,
76,24,150,192,80,19,46,55,202,170,229,114,80,172,184,216,19,240,94,17,50,178,14,246,188,35,120,220,249,190,228,235,116,212,80,4,215,139,223,149,
61,79,232,50,228,7,16,11,139,81,40,140,147,98,217,35,200,86,17,95,163,163,50,89,246,52,112,136,134,61,10,168,192,142,148,76,112,125,15,143,
243,40,231,97,148,117,142,94,62,127,230,156,207,231,205,61,203,37,103,28,251,70,252,158,197,248,244,139,23,47,54,21,78,120,156,240,24,239,237,231,
72,32,115,120,96,100,181,178,55,128,19,177,121,127,220,189,143,149,68,184,109,118,81,179,21,203,247,18,134,212,70,222,149,209,253,130,225,223,81,226,
57,123,46,240,250,217,187,31,57,92,202,9,140,35,47,43,90,227,28,38,228,234,2,148,137,152,199,133,19,255,70,97,99,20,218,248,157,241,122,236,
229,235,27,217,136,121,15,120,44,6,249,56,150,190,241,141,111,252,16,26,62,236,186,166,241,1,194,15,111,78,66,25,197,188,217,189,202,15,151,81,
70,252,200,3,48,170,211,231,7,225,158,171,146,173,72,76,172,24,101,234,143,18,28,121,159,70,218,38,223,244,236,194,100,129,57,10,167,176,85,206,
110,244,145,101,132,138,6,30,107,206,96,245,117,76,211,180,81,2,252,162,69,197,10,151,245,245,248,141,130,150,135,47,139,86,10,31,115,214,136,247,
20,130,189,106,14,188,41,240,166,225,228,77,44,59,229,152,38,62,172,88,168,142,18,172,48,1,113,88,75,70,15,150,81,243,167,189,176,10,11,124,
142,185,142,70,126,178,171,151,31,252,123,130,147,19,143,248,225,195,194,144,133,203,232,123,143,226,145,124,175,140,98,203,120,79,240,253,51,242,84,141,
60,72,163,76,234,209,68,211,61,101,227,81,77,37,13,78,97,101,158,159,109,126,142,61,19,157,151,225,208,210,222,181,48,58,63,156,55,69,9,140,
143,92,195,24,243,29,121,232,70,33,37,190,110,70,251,199,161,93,188,166,81,9,224,123,156,13,196,81,168,146,115,159,70,74,251,232,90,231,115,135,
207,169,145,50,192,194,31,21,0,46,183,222,83,186,241,185,133,10,25,63,203,249,90,194,240,196,104,159,56,140,195,74,249,83,6,54,43,131,92,129,
197,178,123,180,159,41,165,146,62,252,240,195,31,46,203,146,89,235,69,193,140,7,139,221,193,163,18,185,145,117,197,154,237,72,91,29,185,66,88,73,
64,23,12,39,109,112,102,39,150,142,176,11,127,164,25,114,156,28,99,94,184,78,188,248,57,33,133,53,204,81,178,199,40,7,2,27,72,60,21,191,
199,135,20,102,133,142,226,128,123,222,0,206,196,231,142,81,252,0,70,239,7,94,11,152,12,201,130,21,111,38,63,94,174,92,240,123,24,58,193,228,
198,81,155,104,246,176,248,122,252,28,99,130,23,63,116,158,154,105,49,178,254,80,147,30,37,228,140,220,225,236,138,231,240,211,168,233,214,40,135,100,
228,126,29,133,13,56,195,155,5,30,86,220,140,178,134,71,158,48,182,18,71,215,225,222,247,27,41,204,252,96,198,48,217,94,216,109,180,141,209,177,
225,7,251,40,155,125,116,142,70,10,241,232,97,59,82,180,246,70,175,162,112,115,79,24,43,79,248,236,196,184,173,127,55,28,194,198,9,193,156,179,
52,18,104,28,118,197,100,63,244,124,113,136,133,149,226,189,100,187,81,18,55,39,206,49,88,125,132,214,246,232,156,243,181,200,134,4,43,178,123,61,
2,246,194,63,79,41,208,123,202,204,83,130,151,19,254,246,60,31,35,131,15,149,28,246,188,114,101,16,230,105,140,114,185,246,146,28,71,173,252,193,
67,81,210,123,239,189,247,195,222,54,113,227,130,30,37,99,177,59,100,212,236,96,79,171,230,176,194,200,226,26,61,44,71,22,7,119,30,68,119,223,
232,193,195,138,205,158,85,49,114,177,162,219,156,19,41,70,15,134,167,18,31,217,186,29,101,221,238,149,54,142,188,32,35,109,123,180,46,60,87,124,
209,177,87,2,99,146,156,79,128,97,151,209,195,136,173,50,30,69,57,178,144,61,79,130,31,36,236,85,224,60,11,20,104,156,75,129,202,132,47,139,
223,27,195,18,248,25,223,23,87,40,252,61,95,222,215,195,158,44,207,65,193,239,51,82,100,240,97,206,253,189,217,242,226,234,7,62,46,123,9,160,
108,221,140,18,66,89,129,27,133,0,248,161,202,97,139,81,28,115,228,57,24,189,191,231,194,30,61,168,71,225,23,78,236,226,109,99,198,62,122,169,
184,140,216,99,235,124,157,142,44,64,14,95,142,146,147,89,177,193,235,137,13,16,126,54,160,32,254,44,235,143,141,132,189,164,78,14,35,176,32,103,
175,28,43,123,232,101,99,133,28,191,11,10,52,190,230,176,34,140,13,134,209,121,31,117,237,219,11,55,239,133,114,89,48,226,249,102,153,194,21,48,
252,89,78,190,229,202,45,62,182,248,157,241,59,113,88,99,36,51,70,249,62,35,15,200,158,82,193,215,43,246,115,96,227,99,85,0,62,248,224,131,
31,246,158,201,143,154,219,176,16,29,125,97,86,0,240,115,123,201,34,252,247,40,118,182,103,149,141,20,134,189,210,142,145,11,142,27,23,141,226,128,
163,139,114,84,11,63,178,40,70,30,20,86,56,88,153,225,155,129,221,143,163,11,129,45,168,81,108,111,148,100,182,215,45,145,75,188,240,161,133,15,
54,142,71,141,60,25,124,45,224,3,153,207,13,126,151,81,114,15,11,123,14,39,241,245,138,15,200,81,152,6,75,108,216,130,112,65,14,157,193,30,
221,212,248,240,66,197,4,67,47,184,44,94,23,168,84,224,239,156,243,230,61,124,29,191,31,110,7,93,208,88,62,134,61,197,113,146,216,200,171,130,
10,21,42,50,248,26,118,242,100,65,128,66,110,84,81,195,77,181,112,121,124,46,176,242,54,170,24,192,239,204,199,9,189,76,172,36,113,94,196,200,
21,59,138,177,143,50,194,217,219,198,157,81,217,187,194,219,222,19,214,28,155,69,5,132,147,173,247,146,124,89,193,66,97,199,202,187,247,154,96,165,
128,179,220,89,241,99,111,3,62,79,185,26,132,149,36,190,238,71,138,7,87,36,141,26,162,141,66,204,252,12,24,37,251,141,188,20,108,104,226,115,
5,189,216,35,133,152,51,252,71,229,204,123,138,33,123,224,208,240,70,111,2,31,31,206,21,224,132,68,255,159,155,254,236,133,189,114,206,37,189,122,
245,234,135,173,181,140,86,46,118,127,26,149,57,236,197,61,121,39,241,1,192,201,125,120,3,142,92,25,156,140,200,39,157,7,19,177,208,228,47,61,
202,41,24,105,141,163,147,201,177,235,209,197,51,154,237,60,138,179,177,128,30,53,189,24,229,79,112,12,154,115,39,70,21,21,232,45,25,157,31,127,
223,19,218,240,97,130,141,138,246,188,40,172,20,240,3,96,164,153,142,242,37,216,107,193,94,13,140,83,143,42,34,70,161,142,81,146,28,43,43,220,
136,232,169,44,118,78,216,28,213,226,162,34,131,15,96,152,223,240,40,143,131,173,64,182,126,70,89,221,236,73,97,75,119,52,160,138,247,19,5,10,
110,135,203,221,48,244,135,215,33,10,126,22,180,184,47,124,156,70,202,60,102,43,99,221,55,11,24,14,37,224,241,98,235,116,116,61,176,21,205,57,
54,163,6,85,123,241,244,145,48,65,101,123,212,77,149,183,135,201,92,124,31,140,44,79,60,79,44,36,71,215,11,27,110,163,227,192,86,47,30,55,
188,134,89,136,177,167,3,207,223,40,89,148,159,113,174,108,124,30,65,139,138,136,135,179,184,34,98,148,191,194,134,211,40,31,100,175,231,199,200,27,
189,231,157,242,235,215,149,111,188,175,248,185,143,222,71,62,158,35,249,129,9,132,35,47,9,174,223,75,227,247,140,223,161,2,240,193,7,31,252,112,
158,231,60,234,230,55,74,228,96,23,200,200,13,201,49,27,30,80,128,23,45,187,189,246,92,83,104,173,243,246,217,181,53,114,145,140,178,135,57,191,
129,155,215,160,21,205,15,66,190,104,71,223,131,61,14,123,202,9,187,216,71,137,36,123,10,194,72,115,230,101,80,171,29,185,249,246,98,97,35,151,
19,63,64,248,216,238,105,246,172,56,141,30,168,236,54,28,105,254,236,206,27,197,60,247,92,210,108,121,176,32,29,89,122,35,5,112,212,217,145,189,
51,108,73,177,119,10,175,31,84,146,247,220,208,35,235,113,148,201,188,231,198,231,156,22,118,125,238,245,31,24,229,118,160,133,130,223,21,143,9,10,
119,46,85,227,207,142,250,33,236,221,75,163,97,98,44,40,247,242,24,246,154,244,112,14,12,123,238,240,60,141,114,159,176,201,216,200,5,207,214,63,
39,76,143,4,216,72,65,227,207,140,146,208,70,9,167,35,111,8,91,135,28,86,96,175,214,104,59,123,153,247,123,222,137,189,36,115,238,46,58,138,
133,243,235,172,84,140,58,37,142,148,1,54,106,71,158,229,189,115,230,29,37,247,146,225,57,143,137,123,255,227,241,24,53,166,227,182,196,163,10,47,
54,76,216,0,228,125,231,240,253,35,5,224,163,143,62,250,225,249,124,206,123,3,125,176,221,236,200,10,225,164,27,119,101,142,154,224,140,26,237,140,
220,248,156,120,197,94,130,189,172,217,81,255,129,189,12,85,182,224,185,140,130,75,136,246,132,10,31,143,189,1,68,163,126,249,92,35,202,158,141,189,
16,192,158,5,189,167,4,112,187,73,214,206,217,189,56,242,110,140,92,243,35,75,137,75,37,185,130,100,148,216,52,138,121,242,236,3,214,100,125,189,
252,224,194,230,24,35,97,242,89,225,160,145,229,200,33,167,189,12,247,209,141,198,214,219,72,217,218,107,175,141,86,226,72,169,28,121,129,62,75,80,
142,98,237,172,32,62,149,240,180,215,95,0,223,103,239,15,231,120,140,66,54,220,8,140,175,109,110,5,205,110,239,81,72,108,148,12,54,10,185,141,
226,213,123,201,186,104,145,122,55,63,102,212,72,109,100,109,242,115,142,221,234,232,25,217,27,204,134,157,10,247,4,51,55,212,226,107,15,195,98,156,
244,203,30,0,30,176,131,247,57,214,173,243,125,57,50,10,62,75,225,27,157,215,209,253,189,167,0,143,250,16,112,86,62,158,95,14,107,142,238,119,
54,184,56,180,193,207,16,14,161,236,181,3,222,187,78,240,90,228,109,187,187,159,149,214,81,135,197,209,189,157,115,46,233,107,95,251,218,15,231,121,
206,79,53,2,25,149,34,141,74,248,120,39,80,32,142,134,198,112,226,11,174,7,79,210,83,237,15,49,35,159,181,252,189,154,123,60,176,168,192,140,
220,85,35,165,103,36,140,80,131,29,109,219,53,190,207,74,216,121,170,78,122,84,131,205,150,236,94,89,202,168,174,117,175,99,214,72,56,241,141,192,
55,47,126,150,167,103,241,100,170,81,220,18,149,60,172,242,192,86,169,163,68,160,81,63,237,189,50,27,158,81,129,55,202,168,22,152,227,145,156,64,
55,202,101,24,41,87,163,76,243,81,25,227,94,125,63,91,238,163,50,205,157,70,72,187,9,127,163,135,26,87,37,236,93,139,220,59,130,5,54,186,
143,185,34,104,175,199,3,207,89,31,149,29,126,150,34,179,87,174,203,231,251,41,229,115,207,51,52,74,166,100,55,236,40,110,206,30,198,81,41,40,
11,214,145,81,193,137,140,28,226,27,101,141,227,179,106,79,185,67,197,128,133,215,94,50,228,200,26,29,149,15,242,241,29,117,84,220,107,211,61,50,
254,120,224,16,203,30,30,38,199,247,244,94,85,203,158,7,243,169,196,116,15,157,142,102,222,140,66,119,236,197,225,28,58,188,126,121,230,192,40,207,
105,207,219,133,247,46,118,118,28,121,97,114,206,37,189,124,249,114,237,4,56,170,147,30,53,33,225,122,252,209,195,99,47,94,129,125,144,185,161,14,
55,98,25,197,97,253,111,239,24,133,201,99,35,161,196,97,9,46,15,26,237,247,72,1,120,234,1,48,114,227,143,188,20,236,81,24,149,216,236,117,
95,27,181,98,229,120,233,168,249,15,11,237,81,227,14,116,211,142,26,160,140,70,62,239,185,96,71,77,88,70,243,25,70,174,192,81,61,59,238,203,
72,224,141,44,231,81,29,254,200,82,192,41,94,92,163,60,42,69,99,1,191,167,32,140,172,218,145,21,186,23,115,68,101,25,31,48,124,127,142,250,
248,179,245,49,186,103,185,45,54,150,19,178,59,147,21,13,182,82,57,33,105,116,29,114,67,174,209,104,83,110,224,180,119,45,227,249,29,121,235,70,
241,94,126,16,143,74,123,71,61,246,159,122,6,98,19,32,86,218,112,220,57,91,111,124,76,158,186,166,71,199,125,79,49,27,89,255,163,68,206,81,
24,196,255,231,234,24,206,173,216,123,254,143,114,128,112,189,220,150,154,221,253,152,251,49,234,108,137,194,140,219,32,143,12,160,81,210,43,27,78,163,
228,244,189,107,141,67,15,236,209,28,37,116,238,149,43,239,149,78,142,90,96,179,162,52,242,226,114,226,55,62,23,158,106,13,239,115,74,214,62,0,
35,13,123,212,62,244,41,55,225,232,34,197,135,56,11,159,209,151,27,185,66,70,194,152,31,232,216,153,109,244,32,122,170,105,9,187,191,240,228,126,
150,197,53,178,138,88,99,229,245,62,149,20,53,122,64,142,92,68,35,23,221,83,163,134,71,137,39,35,109,158,19,10,185,115,21,95,84,123,205,116,
70,57,34,163,7,201,94,173,246,232,65,52,242,158,176,32,25,37,4,242,126,141,122,115,143,206,237,168,11,30,11,45,22,60,163,100,51,180,176,184,
44,138,239,147,81,60,155,179,125,71,222,19,62,111,216,219,157,175,171,81,210,25,183,226,230,80,207,200,74,243,152,232,83,247,213,168,153,204,200,130,
30,149,133,241,246,62,79,190,9,43,203,44,40,80,233,217,75,62,102,43,112,212,207,99,47,124,176,215,160,105,212,220,11,175,139,189,124,165,189,242,
225,209,115,5,175,177,207,154,18,56,170,98,98,79,22,42,56,236,49,29,133,141,80,161,222,43,129,38,23,244,35,99,8,239,91,12,131,140,186,119,
142,148,137,81,151,82,54,2,89,104,114,167,199,209,243,130,67,40,163,48,222,83,225,80,78,84,31,221,27,163,144,33,247,1,225,4,86,52,94,48,
239,230,169,254,41,96,168,61,36,1,114,67,24,118,3,238,61,188,185,33,15,63,172,185,110,127,36,8,246,154,178,112,194,224,94,147,160,81,118,255,
168,157,241,200,149,55,178,74,246,92,225,163,147,184,215,247,156,223,227,1,37,163,145,203,123,181,177,28,251,225,155,98,79,49,121,42,166,207,15,1,
86,32,70,55,236,168,249,210,94,143,248,81,236,105,116,145,115,111,235,81,22,48,187,31,71,13,55,246,90,175,62,85,158,200,177,178,209,141,207,215,
11,15,50,218,179,142,241,58,113,97,207,174,63,254,236,94,111,126,60,246,35,239,0,102,240,143,122,13,236,149,228,113,153,219,72,145,27,245,190,224,
125,194,135,14,183,173,222,179,110,57,14,188,231,113,225,80,204,232,122,29,41,124,123,157,23,57,113,120,148,55,195,247,1,111,107,116,175,176,176,249,
172,42,148,81,115,169,209,204,121,20,122,163,208,205,222,181,61,202,121,25,185,157,71,243,81,70,241,233,81,5,23,39,147,162,103,100,148,112,205,57,
7,35,229,100,20,130,227,231,45,119,9,196,57,4,35,207,231,168,252,112,148,209,191,55,60,14,21,27,206,103,25,149,197,243,249,226,38,94,123,201,
203,35,47,200,40,81,126,84,209,54,26,41,60,106,107,62,204,1,88,150,37,99,210,17,31,188,81,34,212,40,25,103,207,130,227,3,204,177,207,145,
171,118,244,218,168,204,7,79,18,107,252,35,215,251,103,117,11,227,7,223,104,12,228,72,121,25,197,194,57,182,185,119,130,80,0,141,90,69,238,229,
8,140,30,88,123,137,149,35,151,42,183,62,221,251,94,123,83,2,185,85,233,40,206,59,202,84,231,100,211,209,124,121,142,31,143,220,117,236,165,192,
239,128,202,5,195,194,108,84,119,203,153,211,44,108,246,170,87,184,69,246,103,181,193,102,1,182,215,253,141,99,179,124,131,143,26,95,177,183,135,221,
225,124,95,176,251,18,133,218,168,188,244,179,98,164,236,138,230,112,224,168,238,155,75,195,246,60,116,216,167,126,207,115,200,215,212,232,62,27,237,255,
168,175,193,168,121,209,168,239,7,239,239,168,236,150,247,123,175,85,244,222,115,103,148,187,48,154,233,194,10,38,183,125,222,243,198,142,58,79,114,210,
226,222,115,118,164,152,112,143,134,209,113,96,229,135,61,110,124,255,140,142,147,47,195,237,205,185,236,16,239,109,244,86,140,58,34,98,219,241,189,222,
17,108,100,178,242,194,202,194,40,57,16,231,7,236,85,196,140,146,150,247,114,170,176,2,225,73,5,224,59,223,249,206,255,188,214,154,176,84,97,20,
187,226,118,162,172,253,237,101,139,115,60,130,31,42,44,120,247,102,0,176,101,128,201,46,92,230,241,84,11,213,189,184,62,55,5,98,183,55,215,249,
142,90,175,242,126,240,126,239,125,102,228,226,228,46,78,104,73,142,30,60,156,37,140,130,110,212,59,156,199,70,162,167,130,151,231,27,30,45,90,95,
15,187,207,70,251,191,231,185,225,237,127,86,223,235,81,126,193,40,30,198,150,230,231,153,50,57,82,226,70,37,94,108,221,140,188,24,156,252,133,215,
193,40,254,191,151,91,195,141,163,70,202,43,62,188,88,193,65,101,30,235,137,113,122,24,62,56,185,68,116,175,156,146,199,183,142,30,72,156,233,206,
251,206,137,79,163,210,199,81,247,51,190,71,70,10,13,39,132,141,18,215,120,159,49,235,154,227,168,92,182,197,30,133,167,66,97,24,46,242,41,127,
163,125,67,129,51,234,189,241,84,137,39,63,3,57,201,122,228,113,99,37,133,45,120,54,14,70,115,37,70,165,211,35,107,150,195,95,156,163,181,103,
108,240,185,229,105,119,123,10,250,72,121,225,107,16,203,244,70,94,146,81,211,180,189,42,132,209,28,154,209,200,230,145,119,113,84,109,230,237,205,71,
221,62,177,2,96,84,69,199,178,102,196,241,120,172,225,111,253,173,191,245,139,79,63,253,244,224,95,0,39,184,157,78,167,205,73,56,30,143,155,105,
111,35,33,54,42,253,122,170,33,6,106,127,62,101,139,75,63,184,28,234,169,17,182,163,198,66,79,213,162,239,77,197,226,12,127,44,149,217,203,103,
24,89,120,123,137,99,123,109,127,247,186,242,237,9,45,252,206,56,18,25,227,185,62,247,155,19,61,71,55,44,38,86,141,220,79,44,152,220,45,198,
214,252,168,234,128,171,48,70,189,27,246,26,184,112,98,224,168,10,128,45,54,14,33,149,82,214,227,192,150,53,63,32,80,240,250,190,142,226,244,211,
52,173,165,96,163,1,77,104,185,120,226,42,186,132,221,10,25,121,67,208,203,130,66,26,155,13,161,235,211,255,231,254,2,236,201,96,133,198,183,135,
223,101,100,209,141,98,171,236,217,195,174,129,156,231,192,150,22,199,143,57,172,128,113,232,81,34,30,135,59,240,56,224,245,132,74,234,222,100,208,81,
169,241,232,185,53,234,30,183,215,174,149,171,138,184,231,195,104,116,246,232,25,48,202,15,26,185,131,71,199,104,148,244,57,74,114,196,185,28,167,211,
233,209,247,241,188,2,204,124,199,89,243,220,175,0,189,131,88,34,142,249,90,216,126,156,219,242,226,53,198,97,190,145,194,225,207,232,81,143,149,81,
23,214,209,117,197,73,146,156,64,200,198,6,14,6,98,131,150,67,87,40,63,70,66,155,243,2,252,51,216,213,143,189,70,126,252,177,237,47,42,56,
56,99,130,243,55,114,206,118,115,115,115,254,255,3,72,249,240,136,132,50,193,147,0,0,0,0,73,69,78,68,174,66,96,130,
};

static const unsigned char SHADER_PICTURE_1[] = {
137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,64,0,0,0,64,8,6,0,0,0,170,105,113,222,0,0,6,111,73,68,65,
84,120,218,229,91,91,150,227,184,14,35,213,90,201,221,192,221,255,222,102,132,249,152,74,34,81,0,69,57,221,95,147,115,124,28,187,82,85,6,8,
62,68,42,254,191,255,27,220,205,204,204,124,58,204,204,220,195,245,235,8,159,183,112,207,200,125,11,247,213,11,241,26,235,125,144,251,243,61,132,207,
130,124,118,254,124,103,224,223,15,15,65,2,254,125,179,125,214,62,247,223,96,193,129,187,0,238,228,26,243,25,59,73,145,57,159,47,161,137,118,55,
235,12,252,102,113,118,15,171,74,44,222,15,100,156,172,239,241,225,230,247,88,73,88,64,34,0,190,120,193,204,186,23,128,74,87,152,30,32,18,97,
145,140,11,23,240,240,158,157,1,98,237,196,250,16,255,187,87,44,239,2,36,37,130,185,65,145,132,35,120,236,10,160,224,113,254,251,148,0,229,14,
85,53,108,241,32,18,224,121,12,240,233,98,11,122,81,1,4,120,6,94,145,208,163,31,122,133,4,91,21,65,93,195,180,75,84,99,0,149,62,1,
13,220,251,254,71,1,30,64,221,28,236,247,88,138,44,250,191,153,72,121,51,9,216,21,240,248,229,47,23,240,4,80,56,218,41,107,128,171,226,41,
1,21,217,207,199,40,2,231,65,48,81,67,123,160,144,19,1,174,138,31,35,69,14,57,216,171,157,136,8,15,209,43,190,223,190,81,68,49,19,32,
33,0,15,44,222,10,106,120,215,1,75,16,44,196,132,246,32,62,84,98,1,18,2,224,185,197,25,25,46,172,63,7,82,158,6,39,18,90,6,30,
117,215,248,154,0,36,10,112,110,245,229,218,69,26,140,22,183,162,229,27,238,85,161,220,224,36,255,76,250,237,135,156,33,72,240,172,16,122,173,5,
236,50,21,206,224,219,151,36,216,67,240,49,216,181,137,4,21,107,22,50,60,100,1,182,188,165,164,16,240,79,72,216,194,184,63,3,63,91,124,94,
165,90,168,64,89,153,189,166,65,95,235,121,37,255,234,153,185,73,36,57,154,95,165,189,225,251,207,102,240,234,204,226,14,66,143,162,95,149,193,5,
82,148,123,156,220,32,205,247,51,57,206,193,202,242,59,33,98,9,130,22,84,96,73,80,108,130,132,134,220,53,82,5,132,2,103,152,176,58,118,18,
92,16,65,215,20,179,59,120,177,16,242,2,9,13,129,140,130,10,20,1,243,3,191,64,141,217,114,19,9,17,124,86,129,50,21,116,159,178,128,37,
245,128,34,129,201,190,29,98,67,197,5,6,169,11,108,182,248,20,201,70,86,130,187,80,195,207,253,206,214,236,113,61,95,85,68,19,4,40,87,152,
75,178,40,253,205,234,225,53,138,107,16,204,239,9,25,93,249,187,37,141,142,199,36,64,184,1,130,244,125,141,226,67,52,53,84,9,14,95,239,129,
188,127,157,123,180,188,137,96,149,21,69,77,148,204,77,4,199,72,194,150,235,167,22,220,32,160,219,76,156,243,231,2,81,130,17,37,116,22,249,43,
192,79,10,136,193,49,222,103,41,105,147,63,62,238,209,170,10,40,16,225,177,45,174,202,70,255,34,67,68,240,191,72,64,180,164,13,102,193,202,183,
192,51,34,192,250,1,86,200,211,25,57,89,101,248,75,196,6,39,157,31,230,239,77,156,43,169,213,50,87,136,149,224,252,233,44,224,101,121,54,46,
149,231,35,18,161,162,186,145,209,22,107,192,218,69,71,27,206,103,7,253,102,104,97,135,10,49,43,129,25,9,78,124,58,42,98,254,125,60,88,97,
178,103,95,26,34,118,234,162,8,247,200,44,97,135,212,248,43,168,96,100,25,33,113,209,211,51,100,224,101,12,80,36,120,178,128,207,130,167,34,163,
7,2,254,18,160,149,159,123,50,238,241,2,248,45,6,20,187,200,53,185,33,183,214,172,4,214,190,162,22,69,254,143,175,159,113,250,191,255,233,87,
73,1,56,92,43,189,65,52,58,71,72,119,67,44,126,150,254,191,255,230,103,156,9,192,169,121,168,254,160,175,131,76,19,195,139,232,219,254,227,243,
45,16,48,68,31,128,13,67,50,98,112,65,80,175,140,144,77,76,106,164,181,4,232,152,234,6,81,69,70,198,237,51,84,136,233,170,89,120,51,187,
83,169,75,165,51,246,160,10,120,236,15,32,81,217,173,59,47,89,128,205,231,79,255,240,52,201,25,208,213,29,35,68,170,192,53,96,88,173,157,62,
3,68,22,3,80,80,66,102,117,118,102,191,203,98,204,152,206,127,135,107,118,174,12,75,45,113,209,45,6,32,169,200,110,142,97,107,147,149,173,248,
178,229,240,162,0,215,110,113,115,168,56,208,1,190,11,227,9,17,113,36,53,72,74,116,178,240,81,254,254,2,143,67,124,168,2,103,123,13,63,46,
128,220,21,36,104,95,43,63,144,8,15,255,204,240,212,242,117,139,31,137,228,103,117,220,0,159,187,202,239,209,152,218,135,227,172,77,237,122,74,139,
100,45,63,79,100,170,77,81,216,78,66,73,1,100,196,150,5,237,190,117,99,160,73,48,171,131,143,62,222,152,255,251,185,45,62,68,134,184,113,1,
16,203,99,169,3,144,111,70,148,51,187,9,105,3,143,3,70,58,179,126,153,93,64,128,151,131,35,1,61,147,209,237,80,89,89,82,214,182,184,73,
1,187,213,241,27,70,99,35,9,142,248,34,67,188,179,192,251,249,113,222,159,151,142,168,127,148,48,14,3,138,219,225,40,179,60,236,76,130,137,200,
255,138,57,239,44,80,85,129,21,70,212,203,46,242,155,241,184,213,198,227,213,162,168,154,30,251,188,177,216,19,192,149,121,252,102,117,255,51,27,36,
78,100,28,215,13,248,148,215,29,162,89,24,191,168,96,211,124,254,245,179,108,68,125,220,34,227,247,139,44,156,164,239,58,16,154,115,133,245,121,241,
163,86,76,241,253,248,241,117,123,10,94,148,194,79,73,192,161,40,202,22,71,61,110,52,246,132,128,49,55,49,252,211,251,183,75,240,143,182,201,101,
68,248,221,178,121,86,70,63,237,183,31,161,113,184,92,123,2,252,15,108,148,188,86,69,82,15,188,93,32,214,251,108,93,137,100,138,163,186,170,49,
0,42,249,91,209,13,172,8,186,90,20,109,165,112,246,26,9,208,113,24,72,254,201,205,210,55,106,208,133,80,177,149,58,78,22,183,251,221,226,213,
150,155,85,252,185,10,28,171,59,245,202,215,76,170,22,159,87,118,78,198,221,223,126,97,226,157,195,191,108,142,188,255,6,203,2,87,47,215,10,128,
253,222,111,140,88,8,134,102,231,141,212,21,34,250,245,48,33,1,29,239,177,157,89,149,32,152,125,105,138,186,131,223,145,97,180,20,182,194,23,16,
157,143,179,55,224,133,175,205,165,195,11,23,42,64,33,46,28,154,54,52,13,158,70,200,204,234,27,112,223,27,159,110,201,55,62,139,125,123,11,224,
44,88,218,20,9,68,13,140,180,142,211,40,249,4,222,19,233,251,29,120,73,2,1,59,47,105,101,205,224,154,40,220,212,1,89,161,179,181,211,189,
102,249,211,236,17,225,127,73,55,240,11,247,80,13,17,247,100,248,201,172,47,118,32,168,205,201,150,204,2,142,67,76,8,55,0,81,4,180,10,76,
44,139,255,1,144,249,223,48,27,209,214,204,0,0,0,0,73,69,78,68,174,66,96,130,
};

static const unsigned char SHADER_PICTURE_2[] = {
137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,64,0,0,0,64,8,6,0,0,0,170,105,113,222,0,0,6,220,73,68,65,
84,120,218,229,91,203,146,36,55,8,4,141,62,195,39,255,255,39,174,11,31,182,213,141,80,38,160,217,245,94,60,17,29,53,245,152,26,145,36,41,
4,106,253,251,47,49,21,17,49,17,149,215,199,68,68,250,231,235,111,215,181,227,248,122,222,95,103,63,230,79,244,115,14,143,175,251,239,107,55,231,
175,223,39,50,222,15,94,221,61,33,247,55,48,194,179,204,112,37,134,171,63,127,253,47,211,215,81,62,199,247,67,26,94,226,158,101,247,69,68,204,
68,84,69,38,50,62,26,27,61,141,206,15,16,236,52,52,243,62,25,231,207,223,109,7,65,100,55,82,181,6,133,129,48,187,198,51,102,108,161,65,
140,239,130,0,141,39,32,108,64,184,63,138,231,235,69,235,111,227,63,153,55,198,51,38,176,240,184,5,129,26,239,65,144,157,230,222,243,21,19,16,
8,243,214,120,21,76,123,196,8,6,0,211,0,5,154,224,143,230,60,108,186,191,203,162,128,54,65,152,219,160,58,198,147,107,66,192,97,162,152,106,
0,16,189,131,250,118,170,252,97,112,2,194,250,153,212,176,11,227,51,102,48,65,76,117,192,62,64,28,222,247,64,116,12,46,132,112,222,26,63,36,
153,53,164,158,37,90,0,56,32,76,62,177,109,2,104,31,152,240,92,130,48,187,198,15,233,107,67,149,31,8,154,243,73,252,155,163,173,69,6,0,
227,198,2,162,9,194,148,95,52,126,200,189,38,100,137,16,2,192,64,204,111,30,7,198,141,6,8,159,76,144,76,109,109,64,46,102,140,106,26,100,
0,24,74,23,157,199,145,215,149,132,131,185,140,113,210,164,134,196,124,52,126,52,67,226,119,0,96,32,238,31,225,94,31,64,19,44,0,51,59,73,
14,50,126,116,89,209,8,131,138,254,232,179,12,29,33,20,34,8,158,225,75,80,5,229,1,169,23,141,120,93,68,70,165,7,25,8,129,210,109,227,
23,245,77,228,137,222,14,30,62,0,183,125,149,57,171,133,77,70,237,1,194,100,20,51,131,22,107,96,19,44,118,135,241,235,119,7,2,2,88,21,
164,217,238,250,204,22,54,72,237,7,49,126,72,2,6,73,147,17,14,230,232,234,227,220,2,67,30,231,245,5,194,8,215,223,73,152,158,107,140,183,
6,136,225,36,38,21,181,196,120,22,30,90,228,4,144,254,134,11,31,155,241,175,99,52,52,22,100,84,113,189,97,102,133,12,198,10,228,229,17,1,
1,207,181,25,16,189,254,82,253,199,189,103,51,222,137,159,55,52,91,78,175,49,76,249,134,231,17,213,71,8,143,81,104,66,6,128,31,248,50,240,
9,226,37,209,120,159,132,105,82,161,10,225,48,179,245,123,245,25,132,246,163,208,134,78,8,60,32,47,144,87,172,123,70,121,32,232,98,140,213,23,
60,3,36,201,223,59,137,206,8,198,83,93,40,0,120,220,224,30,180,86,120,221,124,178,169,246,21,10,222,80,22,10,179,107,124,201,138,96,124,6,
130,18,0,34,245,37,0,33,97,26,99,99,89,134,118,64,152,89,1,211,151,180,59,158,103,225,145,233,129,144,185,94,1,11,54,22,57,77,96,32,
68,38,8,0,97,178,216,151,11,45,160,98,152,0,129,82,97,68,255,117,127,128,5,93,231,99,193,142,83,3,72,237,190,181,230,39,207,32,195,191,
0,19,208,42,213,10,129,60,254,183,54,198,167,160,156,30,235,1,210,152,167,51,86,140,228,248,69,152,160,32,254,31,96,252,32,199,206,212,42,128,
1,30,136,73,59,55,157,106,176,229,83,39,99,193,8,148,142,83,25,203,11,216,220,238,147,31,198,2,84,69,150,173,32,114,81,179,171,114,133,145,
128,241,21,88,16,169,45,196,232,145,196,254,237,216,61,11,166,20,245,122,33,225,209,21,207,81,48,193,123,63,155,17,190,51,134,204,120,137,169,112,
5,66,183,175,151,149,200,61,8,51,0,240,131,24,205,226,188,59,30,102,252,161,1,114,241,66,69,165,220,11,198,120,38,108,229,172,75,143,10,88,
247,223,134,243,144,255,249,207,108,2,124,158,107,205,2,35,133,206,39,76,119,15,89,252,88,143,104,199,42,81,186,127,183,0,168,90,234,213,11,141,
76,93,104,133,183,104,253,35,104,192,19,128,176,228,125,55,227,145,162,249,50,171,134,106,199,163,66,6,104,130,87,109,18,22,60,6,64,64,96,220,
142,161,3,204,68,61,249,118,239,46,41,92,106,50,157,161,129,50,195,99,125,192,18,150,221,134,243,54,11,24,104,81,175,154,28,165,181,126,10,152,
213,170,142,49,35,94,123,26,96,108,78,208,70,57,93,57,8,19,237,204,168,152,144,121,29,29,217,186,63,94,127,220,241,159,112,142,142,180,89,90,
132,239,174,1,78,205,15,32,18,22,88,242,204,147,84,125,84,200,142,176,96,96,135,9,89,255,32,62,3,117,64,157,6,196,13,8,218,236,210,192,
78,45,89,211,91,96,71,150,254,90,48,60,5,162,208,135,76,60,231,138,163,181,1,233,8,5,23,231,212,104,253,116,150,12,40,60,91,194,102,97,
245,36,148,127,228,103,113,180,18,70,81,78,253,165,11,31,6,56,16,142,237,40,225,30,163,218,99,120,45,239,233,223,45,138,166,12,208,218,235,199,
46,81,96,188,69,17,172,64,232,50,1,117,127,7,137,255,170,44,126,0,160,141,48,104,26,191,51,64,248,142,44,150,153,197,222,188,189,6,40,160,
80,98,151,141,17,168,7,138,167,204,174,22,112,13,8,57,190,25,201,176,156,226,199,46,237,230,245,215,115,131,80,255,182,53,182,104,143,196,241,208,
8,237,49,99,99,192,209,61,9,162,24,41,244,88,104,81,199,13,10,78,60,21,48,160,221,28,117,172,170,196,241,33,6,50,234,219,155,1,32,155,
19,146,229,69,150,160,46,237,230,101,253,102,123,92,120,123,156,38,69,23,158,183,152,7,196,105,12,133,195,97,172,190,250,242,161,57,137,106,240,170,
197,6,9,185,219,32,113,128,161,73,166,168,60,141,183,45,4,156,177,10,152,128,68,196,131,112,116,105,209,7,236,219,241,23,110,182,200,160,240,104,
207,6,234,67,0,20,57,140,20,63,226,6,133,5,194,234,11,62,114,185,73,74,241,10,173,13,130,38,171,69,237,165,198,211,226,220,173,251,158,60,
31,47,75,252,98,111,126,221,251,99,219,228,136,62,88,150,40,41,120,103,166,1,235,196,123,59,130,176,53,52,244,191,223,40,89,121,151,178,66,11,
13,208,32,120,177,118,28,87,80,143,157,253,254,152,250,153,252,222,173,178,34,124,171,108,10,12,154,1,148,36,66,176,208,9,188,238,159,123,136,216,
169,213,115,127,123,179,116,103,233,171,253,80,216,19,33,214,49,32,94,31,228,57,67,138,255,171,219,229,129,106,195,180,188,160,61,101,67,212,128,10,
4,177,224,113,61,191,51,32,97,254,55,249,198,23,38,64,246,70,117,65,191,121,45,230,1,55,32,48,157,80,144,4,249,233,78,155,149,75,148,182,
118,53,225,198,248,163,53,102,151,32,88,96,66,12,5,3,107,140,142,8,86,37,239,74,217,43,227,133,229,1,218,4,193,80,181,215,133,131,73,253,
181,185,170,121,145,214,254,181,110,194,100,198,167,26,80,129,224,203,100,7,24,186,127,191,79,73,33,244,166,203,148,105,2,242,190,92,24,79,53,128,
129,96,126,49,19,206,55,234,131,229,116,179,157,200,65,72,4,49,206,18,210,52,254,189,28,54,107,10,33,97,2,252,198,167,3,129,189,170,163,1,
217,90,94,136,231,133,228,254,135,118,188,203,226,13,16,124,198,152,130,18,65,144,61,155,212,162,149,245,167,191,62,255,47,105,4,107,44,69,238,30,
253,0,0,0,0,73,69,78,68,174,66,96,130,
};

static const unsigned char SHADER_PICTURE_3[] = {
137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,64,0,0,0,64,8,6,0,0,0,170,105,113,222,0,0,6,251,73,68,65,
84,120,218,229,91,91,146,227,54,12,4,56,204,37,114,143,220,255,96,169,33,242,177,150,12,130,221,0,228,157,253,138,171,92,182,52,26,91,221,104,
60,73,235,223,255,136,137,136,232,235,41,246,126,175,242,235,177,189,55,114,30,189,234,251,88,194,223,217,195,208,177,189,207,163,215,237,189,146,243,215,
177,238,127,155,30,136,26,7,204,64,167,100,88,31,120,188,206,220,177,129,215,46,131,22,141,96,239,47,49,17,153,12,252,113,236,129,218,3,18,228,
57,9,22,136,64,224,225,123,77,8,113,160,213,125,193,60,192,26,7,28,129,126,66,66,70,132,1,21,180,193,59,247,53,244,69,238,31,60,9,83,
30,128,103,174,209,142,9,9,9,6,238,151,201,63,190,23,23,111,12,124,232,246,217,238,156,152,119,129,2,96,165,132,72,90,36,164,114,1,77,92,
224,6,172,192,234,238,126,51,203,155,226,239,159,138,252,218,56,112,116,62,35,35,83,65,21,199,162,244,205,118,171,171,139,252,150,249,210,149,73,244,
157,233,182,24,16,45,81,130,103,132,36,153,227,83,2,36,164,48,141,105,141,1,70,126,21,148,163,119,26,52,2,238,161,18,84,122,113,129,165,60,
33,192,111,208,22,174,213,34,138,178,148,226,20,49,41,16,0,126,52,85,128,138,170,42,37,90,66,128,47,94,182,167,115,9,115,215,44,107,146,32,
36,8,34,11,103,224,7,57,223,77,139,165,244,45,0,127,129,93,68,238,3,145,64,30,19,250,191,213,224,71,65,134,36,193,178,235,255,222,170,151,
27,44,119,209,136,100,100,36,132,10,240,173,128,34,181,85,74,24,31,196,132,204,5,54,2,236,172,227,71,112,131,11,228,0,242,215,162,202,220,235,
0,227,150,171,98,2,82,195,40,26,42,104,253,164,145,89,158,16,103,245,129,64,155,107,196,130,229,143,52,136,228,47,196,162,131,129,7,74,24,73,
241,68,21,96,160,131,83,112,206,94,224,245,36,97,56,119,80,13,150,7,110,48,169,252,173,118,131,65,148,48,170,58,161,227,255,193,13,84,68,22,
176,60,34,225,248,30,68,6,202,2,79,98,128,7,159,169,97,36,165,50,114,1,40,125,175,144,96,65,68,130,42,79,187,49,57,76,105,212,245,17,
8,4,143,148,80,52,84,7,1,32,221,169,35,225,186,70,94,106,24,128,132,235,123,151,147,188,1,245,81,23,144,78,93,16,9,9,224,163,43,12,
105,18,0,34,188,47,132,196,201,95,236,23,9,27,224,162,254,136,157,229,49,17,74,73,48,28,20,163,11,140,74,13,77,2,46,64,151,37,151,187,
185,155,4,71,138,190,164,175,206,231,53,153,42,109,19,33,145,186,150,103,150,60,200,176,157,24,72,128,97,57,162,194,71,125,197,103,59,9,30,180,
10,86,131,21,106,152,66,102,121,157,78,240,0,11,192,143,36,85,30,214,55,103,125,13,165,110,50,57,185,98,133,186,44,176,145,173,175,121,129,158,
106,152,213,12,15,41,98,16,53,68,208,95,196,29,40,1,254,230,46,162,149,115,224,191,55,118,143,26,84,192,92,97,94,236,72,50,243,19,203,131,
227,8,1,47,130,71,46,193,8,88,137,236,175,195,17,162,59,4,12,212,112,140,215,148,40,32,83,129,22,233,49,186,195,87,66,128,18,235,35,3,
196,50,249,250,62,35,177,0,89,31,43,128,244,232,143,70,96,150,16,81,144,128,172,175,40,64,70,224,1,244,86,183,104,237,6,18,211,96,119,112,
89,213,6,131,164,201,175,240,234,201,188,138,158,37,34,223,76,25,175,98,135,41,165,74,177,108,156,62,219,214,7,36,177,20,202,50,193,151,136,124,
133,10,82,92,209,163,97,1,3,61,59,237,181,74,237,14,91,37,216,125,60,173,26,17,248,47,175,2,79,192,203,250,126,110,207,92,67,139,123,121,
130,103,202,3,249,75,232,231,187,131,211,131,8,71,130,120,240,14,244,64,192,163,127,251,198,167,24,132,72,22,3,42,18,50,249,183,99,133,237,36,
204,64,128,120,224,36,144,85,198,209,6,14,203,102,130,149,229,159,172,238,102,100,92,68,252,245,186,230,95,86,102,255,240,189,160,199,144,255,249,163,
84,128,61,252,64,43,90,220,43,168,173,151,229,197,29,163,107,127,242,94,90,4,216,131,69,11,105,246,245,119,158,183,61,224,197,32,120,19,161,53,
25,82,220,147,53,9,153,21,120,72,130,186,197,10,5,43,52,134,45,174,33,218,163,52,184,50,69,40,62,246,19,101,105,146,117,19,96,242,108,209,
210,178,1,166,240,252,253,237,194,176,145,58,96,137,200,183,54,136,40,238,229,137,139,204,108,77,158,73,176,34,97,101,17,93,67,229,7,74,225,69,
158,21,120,121,120,255,183,11,36,107,135,181,111,35,224,250,158,221,163,166,103,200,62,178,138,174,2,129,107,79,17,93,249,91,21,3,88,32,187,166,
178,40,192,105,32,66,200,231,173,164,29,94,13,5,160,64,41,44,78,20,193,113,102,123,112,82,171,7,43,31,192,93,217,197,26,26,54,16,57,158,
154,16,145,128,182,70,252,154,98,124,35,210,77,132,130,37,234,112,35,215,100,105,145,218,147,89,159,77,132,205,129,255,14,224,47,66,82,208,160,171,
60,98,134,17,5,48,235,111,75,212,128,172,149,172,246,168,225,118,150,18,160,253,96,184,226,226,201,131,224,61,133,204,202,236,106,75,193,18,245,61,
189,141,221,5,217,198,105,242,30,102,116,199,226,139,185,132,158,199,150,185,130,158,91,104,183,32,120,236,196,2,171,40,254,166,70,18,11,152,236,227,
124,94,181,183,48,130,220,97,21,190,191,136,236,89,10,157,146,140,141,143,77,200,70,64,187,254,221,231,250,225,138,30,251,100,105,204,249,124,148,58,
74,147,153,18,88,193,52,25,120,246,15,72,13,151,43,140,16,31,238,109,109,246,217,218,160,223,8,129,212,192,172,254,164,106,156,44,64,104,240,249,
13,240,181,57,193,237,213,89,122,78,139,80,209,243,59,203,227,62,56,90,104,158,178,244,152,5,198,201,98,24,140,158,47,208,3,144,16,243,63,90,
155,219,174,233,110,144,240,192,144,34,244,60,238,168,224,86,0,155,151,91,8,102,226,20,129,72,240,51,60,211,15,183,200,8,223,34,179,146,84,89,
130,87,78,194,225,2,247,66,34,32,227,94,150,70,36,16,176,126,183,198,111,111,146,202,98,131,230,213,97,76,179,167,11,56,233,198,115,22,223,3,
18,212,249,58,42,122,170,159,210,180,218,108,150,246,52,185,78,243,126,97,122,169,107,53,73,113,77,207,8,199,219,74,109,92,184,252,129,141,146,194,
34,190,246,251,2,228,94,147,1,245,233,224,178,180,255,155,183,250,112,31,0,55,39,104,111,164,222,73,191,89,92,56,42,201,68,9,48,11,100,243,
101,68,194,182,69,69,206,89,254,31,223,44,221,5,159,60,167,85,171,135,64,254,7,88,182,53,86,127,102,187,252,147,152,96,15,98,194,187,20,110,
253,34,41,185,99,176,35,83,65,119,249,187,63,152,48,109,204,40,164,9,94,201,80,212,58,235,73,129,8,3,150,55,249,217,95,140,72,22,208,180,
79,200,49,20,133,105,176,97,121,147,115,131,2,106,119,163,160,158,46,104,160,60,46,141,232,142,200,192,105,144,45,34,34,185,199,31,31,178,121,162,
98,249,91,51,8,118,84,32,25,64,41,54,91,111,49,0,20,59,177,25,58,44,31,201,0,117,127,246,115,215,178,222,120,0,94,26,74,96,231,68,
47,5,248,242,183,178,60,240,125,246,222,136,11,216,67,23,104,147,160,9,41,138,143,39,237,1,178,187,213,207,192,63,93,181,249,84,9,89,230,136,
100,76,90,1,198,88,208,88,120,67,179,69,244,107,240,167,171,203,127,242,231,243,255,1,224,214,86,55,173,37,217,5,0,0,0,0,73,69,78,68,
174,66,96,130,
};

static const unsigned char SHADER_PICTURE_4[] = {
137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,64,0,0,0,64,8,6,0,0,0,170,105,113,222,0,0,3,251,73,68,65,
84,120,218,229,153,97,142,221,32,12,132,109,202,209,122,255,27,117,221,63,187,210,107,22,227,111,76,242,42,181,72,209,102,243,2,24,60,51,54,142,
255,52,11,251,108,190,184,198,231,245,122,255,227,229,126,36,207,175,125,175,215,170,197,226,250,248,188,94,239,127,189,220,127,36,207,175,125,175,215,87,
27,118,83,243,102,31,127,211,92,89,27,170,177,222,52,146,246,245,164,239,19,54,150,27,224,135,30,241,205,51,47,158,117,198,238,188,55,78,97,229,
77,52,116,222,185,139,10,78,16,224,192,3,14,32,232,7,26,224,0,222,14,80,226,21,2,28,76,66,22,78,52,160,162,128,50,214,238,25,157,127,
168,30,80,96,232,130,168,121,67,208,28,160,170,234,63,42,14,82,10,84,177,126,229,129,221,51,131,99,119,40,224,29,10,116,13,120,10,1,119,56,
192,204,108,122,83,101,137,1,149,183,175,89,96,246,172,235,128,175,223,227,148,2,14,22,78,117,132,108,214,137,3,86,255,239,16,56,93,80,106,63,
68,0,17,211,88,220,43,8,240,139,215,125,129,174,215,255,167,42,130,213,78,87,240,87,40,224,201,38,80,36,190,246,143,132,22,115,39,130,94,36,
56,196,171,14,208,149,157,12,61,225,48,217,136,235,226,87,8,136,215,60,128,230,220,21,180,137,183,93,224,233,9,181,72,120,156,187,112,71,83,220,
74,71,72,136,218,41,120,119,254,216,208,205,104,24,36,139,35,233,169,170,1,25,5,8,2,51,65,92,109,250,84,120,213,165,1,61,192,4,164,0,
181,55,138,8,179,68,128,26,250,186,33,146,36,93,33,198,120,26,18,255,56,12,145,243,56,49,128,70,10,229,44,64,40,168,56,106,153,8,153,105,
161,170,170,228,208,40,64,40,16,133,48,147,204,177,10,131,147,132,138,138,127,36,23,232,80,128,228,0,149,14,69,33,132,131,122,182,139,128,78,214,
72,199,162,8,216,189,55,42,47,58,16,64,122,44,166,137,16,29,171,234,235,160,239,32,25,96,117,78,168,52,128,168,55,169,51,58,180,129,158,42,
189,83,21,238,148,168,20,168,118,203,228,221,53,12,90,184,180,135,60,240,4,2,43,49,79,171,194,74,89,203,4,142,158,82,192,154,54,16,180,180,
190,13,58,128,170,82,155,239,244,241,131,241,45,163,192,105,59,209,17,191,121,14,188,1,254,166,137,254,102,67,81,224,127,109,35,54,37,169,127,165,
237,214,56,222,49,17,121,47,110,158,227,81,17,140,228,47,121,183,51,254,169,13,229,6,84,19,133,232,161,204,168,236,183,88,252,78,126,59,177,57,
86,8,8,176,0,234,129,128,28,36,26,20,130,247,171,13,140,140,2,119,112,48,32,156,3,46,56,110,152,191,122,111,60,225,129,216,192,185,67,129,
213,120,119,33,112,116,57,24,2,71,3,44,56,4,106,16,7,80,13,26,39,16,36,8,216,25,23,201,51,58,150,66,173,236,189,25,150,23,40,29,
24,90,33,32,108,255,97,98,183,216,16,16,80,109,108,134,166,105,182,255,130,234,135,8,200,170,178,149,128,133,168,1,4,1,171,77,153,87,143,175,
254,15,192,179,29,228,119,159,167,171,48,28,32,76,71,161,33,59,129,156,213,231,163,106,35,172,88,184,29,80,192,4,7,168,27,177,68,192,213,59,
20,1,1,120,220,161,192,110,188,16,17,144,189,59,99,115,102,206,16,64,140,120,130,2,116,243,149,76,115,238,188,224,197,224,86,136,160,23,70,120,
33,120,113,56,63,73,206,6,9,21,118,8,127,146,92,209,40,160,34,176,58,73,162,48,24,34,175,42,10,84,70,41,185,133,26,41,228,48,184,122,
78,179,187,140,2,68,3,186,89,35,169,43,124,59,12,85,187,164,40,109,7,170,93,106,41,161,47,179,105,152,192,83,19,149,214,128,49,213,166,147,
194,139,146,43,224,179,128,37,169,176,138,0,63,160,64,7,1,106,253,96,144,170,73,215,128,16,212,57,196,178,150,114,114,220,209,27,81,224,41,3,
72,188,63,117,0,18,65,202,223,78,137,234,41,4,24,60,126,223,70,129,42,220,132,184,32,162,212,36,25,83,78,128,91,10,216,33,5,72,202,170,
84,133,73,138,219,165,192,81,85,184,83,137,237,82,224,142,185,203,170,240,29,19,132,200,209,59,202,224,119,125,74,27,202,174,197,193,196,33,120,53,
14,22,27,34,50,166,221,212,226,77,125,78,250,173,218,111,193,88,3,25,123,66,102,43,0,0,0,0,73,69,78,68,174,66,96,130,
};

static const unsigned char SHADER_PICTURE_5[] = {
137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,4,0,0,0,0,32,8,2,0,0,0,3,156,157,241,0,0,115,67,73,68,65,
84,120,218,149,253,107,179,36,201,146,36,134,169,90,100,158,204,83,213,125,231,206,99,129,217,93,128,251,24,193,255,255,55,4,1,82,72,10,133,164,
144,160,112,49,178,139,221,190,117,50,220,20,31,236,225,22,89,117,73,65,207,76,79,117,213,41,207,72,15,127,152,169,169,170,241,241,113,187,3,15,
224,65,60,137,111,228,147,248,78,62,201,111,198,79,242,65,124,51,62,141,79,242,211,236,73,62,141,15,242,51,126,51,127,109,79,227,167,241,97,246,
105,124,24,63,205,12,0,240,251,255,254,127,122,2,15,224,147,120,16,15,248,167,225,55,218,147,248,102,248,36,62,141,61,230,147,248,102,246,191,109,
252,255,254,63,61,132,7,245,13,30,95,225,147,248,164,127,35,191,25,62,201,79,195,147,122,16,79,139,241,99,156,253,17,245,11,139,143,251,52,123,
24,191,25,9,2,248,253,191,127,1,252,29,248,134,245,220,227,175,79,226,211,240,157,246,52,124,114,61,136,167,225,73,124,51,61,45,39,237,97,246,
52,237,15,234,105,60,108,140,79,128,191,65,223,200,79,224,65,255,70,125,198,167,152,127,82,159,196,55,59,62,77,15,174,7,241,205,240,48,60,137,
167,169,158,31,79,227,167,225,211,248,97,124,18,79,179,239,7,25,243,243,127,248,6,224,9,252,134,245,141,124,2,159,196,119,174,79,171,239,98,248,
228,153,47,215,240,228,249,204,241,241,52,60,232,79,195,167,217,167,241,211,240,48,124,26,31,134,39,25,159,240,251,255,240,39,0,0,255,14,248,6,
61,233,223,160,239,228,55,195,147,235,27,241,48,124,203,201,57,159,134,79,30,53,254,235,211,240,160,158,57,172,190,153,61,44,62,151,79,226,32,0,
252,254,63,254,87,49,254,223,64,223,225,159,196,39,244,59,25,111,225,155,233,73,124,82,15,227,103,60,42,245,48,124,18,79,195,103,206,149,158,246,
245,52,125,218,163,62,235,235,105,56,98,126,254,143,255,26,0,224,159,224,159,161,111,196,55,224,27,215,55,224,73,125,55,126,82,159,92,53,14,191,
209,99,254,63,77,53,126,140,137,167,253,120,154,30,196,183,227,241,105,48,252,0,240,251,255,233,191,69,254,99,255,21,206,239,228,247,252,20,125,114,
125,2,159,166,239,198,7,245,228,122,26,98,198,158,166,39,245,109,143,255,250,140,223,52,60,120,255,60,254,242,105,150,207,255,127,254,55,0,160,5,
224,111,201,223,129,223,136,239,88,159,192,55,234,51,190,75,206,82,140,176,242,229,82,207,250,34,245,252,175,79,211,7,241,121,224,105,247,27,254,2,
216,239,255,151,127,139,253,207,250,87,192,111,208,159,104,223,169,79,172,39,240,141,250,70,61,233,15,234,211,244,205,248,160,62,205,159,212,167,225,35,
23,146,158,134,111,249,114,245,105,95,15,195,13,0,62,126,255,191,254,55,128,226,21,0,248,23,208,159,136,191,1,127,163,127,66,223,136,39,244,73,
125,34,6,212,167,241,73,60,120,126,26,191,153,30,166,39,241,48,175,241,213,239,253,22,243,243,127,251,111,33,7,0,8,196,111,192,63,96,253,25,
248,70,253,6,251,164,190,97,197,162,122,228,94,91,177,38,63,201,79,59,159,198,167,41,127,199,244,48,213,183,192,141,53,126,12,158,255,139,255,29,
240,55,212,119,172,223,128,79,234,27,248,141,248,196,122,18,159,208,167,233,73,61,99,107,27,30,198,220,113,245,240,79,211,147,248,126,192,8,0,127,
250,191,255,219,120,185,64,28,24,250,151,240,191,5,126,131,126,163,190,1,223,176,190,147,159,212,3,248,140,151,66,61,77,159,134,39,87,108,177,79,
99,190,250,26,255,243,200,231,255,211,255,227,223,3,107,188,98,253,25,250,175,129,223,168,223,115,112,125,131,62,201,79,224,25,43,150,122,80,223,76,
15,250,231,158,28,126,179,245,216,175,192,111,20,128,63,253,63,255,29,226,40,82,125,10,241,223,193,127,135,126,139,197,3,252,134,245,73,197,209,244,
25,115,5,125,230,94,206,125,241,52,125,51,62,13,159,245,45,242,249,255,95,255,84,207,79,64,128,3,138,87,240,103,240,59,214,119,234,19,250,6,
60,137,111,56,159,185,162,248,9,125,114,229,156,231,140,121,29,170,248,180,21,231,207,223,252,79,255,62,215,167,4,40,190,203,63,194,255,14,250,29,
250,19,241,13,250,13,30,11,245,73,125,7,62,113,126,144,177,122,63,137,135,173,120,233,181,209,214,211,244,205,236,32,0,255,155,255,207,63,213,250,
87,207,15,228,255,29,245,55,192,159,160,239,212,111,208,103,238,2,125,199,250,36,30,113,58,17,79,248,51,151,107,44,158,243,153,103,233,237,32,128,
243,111,254,191,255,246,50,56,28,32,128,127,3,253,45,241,103,172,239,192,239,208,131,250,14,255,4,190,83,57,69,240,79,42,190,212,55,242,25,239,
218,80,227,159,113,254,255,249,127,254,119,57,126,238,178,216,104,250,71,240,31,160,63,67,191,19,191,99,197,43,248,164,190,199,70,134,158,228,39,244,
204,175,163,111,212,183,3,253,41,159,166,27,13,56,255,252,207,255,52,23,103,188,95,0,223,104,255,14,231,159,192,223,161,223,169,111,208,183,113,232,
197,70,248,70,125,130,15,234,129,218,230,134,207,92,159,43,214,207,159,255,227,191,7,64,72,123,138,226,83,240,79,208,223,3,191,19,127,130,127,203,
181,170,111,189,145,169,239,228,83,235,147,120,82,159,136,127,175,71,29,116,119,10,240,191,253,95,226,249,87,76,251,28,255,95,65,255,53,240,39,226,
207,208,183,152,1,232,183,120,161,208,39,244,157,246,196,249,73,60,129,79,234,137,149,159,98,250,52,222,233,0,254,246,63,255,27,208,106,137,238,131,
14,192,119,248,191,135,254,12,253,137,252,14,124,199,250,6,252,70,61,177,15,189,124,185,200,251,238,9,60,169,111,240,167,233,78,0,252,187,191,252,
235,203,242,233,37,10,0,248,39,224,95,0,127,155,187,140,223,161,223,233,159,80,189,136,21,167,247,179,102,239,185,207,115,220,185,0,252,221,143,127,
192,207,255,48,191,199,127,67,252,35,240,119,192,111,208,119,224,59,245,157,200,181,148,183,3,242,232,136,91,53,151,174,158,196,29,2,240,247,127,249,
196,56,29,222,158,255,31,129,127,69,252,93,140,12,252,182,175,102,196,199,61,129,71,172,168,216,206,177,239,128,39,243,126,249,135,255,242,248,171,207,
95,227,255,45,240,59,244,141,99,124,224,27,227,93,196,91,192,179,142,139,39,244,73,124,2,119,2,192,63,252,231,199,251,243,115,127,78,140,255,55,
192,223,212,248,191,113,207,76,124,145,152,246,111,249,114,99,233,238,241,111,250,24,219,150,80,236,6,0,132,83,78,128,196,245,247,251,223,2,92,245,
59,215,127,164,122,208,143,62,120,92,241,115,164,8,80,186,140,172,248,163,203,167,236,208,64,170,239,125,61,44,129,59,0,103,124,98,60,54,28,4,
8,197,191,225,200,96,59,31,201,113,217,235,63,253,91,0,29,25,32,226,134,131,190,255,152,0,22,8,208,242,35,242,63,227,79,149,63,200,120,8,
189,63,237,207,255,220,8,194,69,208,209,147,70,128,14,66,60,98,112,199,210,126,247,158,119,106,124,94,61,153,95,79,202,252,217,3,241,150,198,210,
89,34,226,205,138,39,64,144,100,228,83,231,156,168,56,167,8,195,156,25,73,234,223,3,142,58,125,226,9,235,235,131,11,241,41,0,120,2,84,172,
97,2,120,245,34,86,14,11,229,119,25,107,49,199,103,125,182,95,103,32,87,132,64,209,123,170,235,55,231,63,95,2,148,79,252,227,125,15,89,220,
136,172,135,113,175,151,72,82,88,245,150,89,159,251,215,222,230,15,0,18,105,31,0,148,31,132,61,81,88,94,159,18,175,96,44,200,213,199,182,32,
64,123,251,224,212,158,168,187,244,3,252,33,113,95,231,244,250,171,182,0,94,214,9,192,29,27,57,40,44,137,189,221,132,218,242,128,240,18,98,29,
222,164,248,58,118,157,170,181,223,13,221,99,194,115,182,125,188,185,85,223,145,14,205,153,6,32,124,33,62,5,247,156,180,177,210,234,255,197,248,16,
115,171,50,127,251,242,35,189,120,124,188,144,95,108,183,203,182,112,223,139,132,53,57,24,177,81,71,49,4,61,223,136,176,223,219,47,207,122,237,184,
42,158,53,30,216,217,127,205,199,227,229,90,173,215,230,215,187,233,231,79,241,49,135,99,156,56,217,32,145,202,31,58,199,178,193,8,139,9,172,203,
200,188,206,143,56,226,18,214,116,199,201,9,229,239,184,46,67,184,164,218,11,36,196,250,1,105,63,103,191,169,159,191,133,64,103,44,192,5,178,67,
108,202,197,94,240,222,135,195,251,215,223,255,185,246,34,30,171,232,128,84,243,12,80,56,243,72,141,5,165,113,128,8,117,128,112,100,17,215,53,37,
7,123,39,251,249,211,11,234,5,42,44,71,31,137,245,252,234,247,21,223,37,238,23,223,91,19,168,241,5,249,229,5,105,159,246,121,123,214,153,137,
158,171,28,127,31,35,142,243,248,121,33,193,250,221,247,217,28,215,167,213,155,20,0,45,114,6,75,234,227,34,239,136,253,70,142,138,59,243,48,80,
126,157,190,50,8,173,113,237,250,184,182,174,235,4,144,92,236,247,181,242,77,237,176,121,236,86,218,7,124,213,222,102,188,205,253,192,78,40,110,28,
135,32,39,53,54,152,215,119,49,252,234,49,198,50,139,199,200,125,173,124,161,251,90,175,87,35,41,66,144,253,226,152,187,207,126,53,184,198,248,78,
105,30,20,43,23,228,204,214,98,9,249,188,52,107,88,238,101,169,253,168,181,162,226,154,68,124,66,31,215,172,25,80,126,177,252,22,57,57,26,215,
75,6,0,241,90,127,113,248,25,156,121,9,177,227,193,124,194,177,145,1,74,75,181,170,230,145,120,73,139,246,183,189,252,81,254,173,125,29,92,3,
54,237,239,29,15,239,63,189,74,252,42,250,239,95,47,130,151,147,115,31,55,186,196,82,249,75,31,63,246,139,137,185,94,121,231,95,15,253,198,205,
254,87,79,127,254,242,82,123,127,11,151,49,227,53,136,215,191,126,253,130,61,218,13,31,181,248,246,79,48,143,64,50,78,127,144,36,65,230,1,242,
87,254,87,115,214,58,38,254,232,13,147,63,161,62,1,136,133,12,211,59,94,255,121,204,113,31,252,106,162,63,188,159,223,41,65,16,25,39,38,99,
253,51,51,1,170,191,194,229,9,243,120,18,223,94,93,252,215,163,119,59,4,23,225,178,156,45,115,197,129,185,199,7,12,202,91,179,162,88,94,242,
153,120,54,175,200,22,143,113,41,170,14,77,46,201,250,9,101,107,231,51,230,121,76,147,160,239,111,215,207,72,94,142,206,135,67,112,198,3,197,167,
48,215,133,229,125,31,201,140,115,237,119,81,119,63,59,91,131,20,7,238,117,222,42,193,243,203,235,201,0,46,190,254,18,45,175,91,66,60,119,134,
89,169,90,167,252,154,33,27,119,130,183,175,188,252,115,10,16,185,64,113,93,22,204,229,215,95,113,252,119,140,62,246,82,189,157,123,222,214,134,117,
93,99,171,94,31,59,31,203,179,115,126,86,174,207,31,121,35,82,253,41,249,252,183,14,197,172,190,227,53,140,163,35,231,71,34,96,138,145,157,80,
68,168,204,81,136,47,144,21,184,248,24,159,117,143,207,99,111,237,68,157,116,46,144,34,99,252,203,57,197,202,250,112,7,1,254,184,252,192,109,68,
197,49,245,88,107,223,88,17,60,229,180,59,99,209,42,86,217,91,50,15,188,0,120,124,74,135,254,199,60,166,201,186,113,197,29,46,239,113,232,160,
245,166,19,253,58,254,245,116,27,33,10,46,81,41,243,190,38,11,183,92,245,42,107,122,57,210,27,186,239,211,255,167,3,223,214,53,225,206,27,241,
45,124,207,175,67,207,220,59,247,221,47,158,191,182,70,29,235,246,139,203,140,29,220,199,102,167,239,251,179,206,61,7,72,19,4,214,183,195,196,73,
174,183,135,180,115,152,120,147,251,74,148,88,231,199,88,87,113,47,0,171,142,136,122,95,212,229,186,50,191,94,95,14,224,220,23,205,82,141,236,112,
189,161,15,61,81,21,123,85,116,60,240,90,227,198,101,26,148,168,247,29,123,63,23,85,191,160,250,20,85,146,211,33,41,119,4,195,12,57,56,163,
243,75,142,145,145,113,161,75,17,179,238,160,135,59,107,21,233,27,3,214,229,109,210,47,105,82,133,214,158,15,35,212,65,42,172,10,117,227,83,70,
184,201,53,83,100,141,87,89,185,235,123,24,234,151,35,195,59,56,227,219,138,189,4,106,75,181,189,119,60,214,177,95,135,203,36,136,51,87,113,46,
134,124,224,156,125,161,163,240,29,88,103,133,229,18,118,207,4,155,51,232,242,127,38,254,17,239,1,98,166,145,140,123,74,3,140,168,236,134,177,208,
227,204,95,0,200,157,217,82,141,148,229,178,113,176,159,144,99,139,241,146,123,191,167,166,194,18,142,203,150,124,203,138,65,192,141,202,85,203,157,68,
213,95,137,140,212,174,171,116,79,227,117,126,214,5,50,171,37,253,3,17,29,56,55,244,150,56,154,199,229,94,161,239,37,40,191,228,30,252,37,240,
188,131,124,216,138,160,235,109,170,177,234,44,42,0,130,28,35,235,23,3,214,198,225,206,127,118,93,85,133,56,243,231,56,123,220,50,254,115,162,197,
191,30,56,19,127,16,46,152,118,38,80,219,77,243,28,155,152,154,191,85,41,254,250,248,100,161,128,27,82,233,0,79,59,90,230,101,252,247,187,140,
13,90,252,84,134,225,78,209,252,50,93,236,0,123,28,65,191,0,187,1,220,252,115,31,198,158,91,179,66,191,220,109,140,191,236,204,77,31,49,110,
254,25,251,238,143,43,25,253,215,242,159,79,197,49,198,202,36,43,8,162,26,142,97,93,102,25,218,214,104,150,163,209,72,139,168,72,34,243,83,226,
159,103,65,11,180,200,87,40,136,30,57,208,138,171,190,163,204,184,171,58,40,183,253,239,26,127,124,139,235,248,46,129,198,62,215,4,103,220,141,94,
235,156,2,100,202,11,197,152,79,27,89,147,237,168,241,178,104,62,85,72,160,171,102,134,176,12,14,54,176,93,65,85,80,159,40,152,124,78,190,129,
22,153,26,243,5,229,248,4,252,136,212,30,112,81,88,249,253,24,129,237,18,220,123,149,88,28,37,38,130,150,56,153,147,53,62,152,1,113,207,79,
3,141,206,152,151,200,147,184,42,38,54,160,227,126,213,36,187,19,52,35,5,3,41,26,226,205,174,55,224,231,233,185,41,233,117,249,112,137,202,241,
19,202,153,181,41,240,21,75,5,246,65,130,246,131,4,109,47,96,113,28,151,207,220,68,47,88,37,113,158,65,179,24,5,1,197,89,207,76,157,118,
128,110,175,248,20,241,1,131,248,3,172,151,2,140,241,143,198,124,115,142,200,60,226,21,16,206,202,51,142,17,253,175,216,10,50,56,111,226,15,55,
87,215,226,120,173,66,60,45,67,31,193,161,5,247,220,55,19,197,96,71,156,123,174,8,218,138,37,234,60,68,192,94,204,108,31,234,3,244,163,3,
160,5,40,145,168,64,245,226,202,182,194,83,65,210,227,91,196,191,115,193,216,9,10,6,231,61,146,37,236,130,158,227,225,147,191,33,152,3,158,104,
223,92,252,185,150,50,238,143,119,97,100,125,138,198,251,29,7,220,87,62,191,20,161,238,13,203,50,108,145,23,226,21,169,145,112,238,11,139,18,29,
148,140,241,41,9,28,80,151,35,91,1,112,84,198,168,170,185,208,165,10,221,20,9,134,242,2,163,226,229,50,243,61,119,66,38,159,192,199,190,99,
94,248,184,28,3,192,58,1,241,16,36,41,43,84,25,145,245,65,107,160,200,229,230,245,46,224,245,185,121,4,245,243,223,53,0,34,7,244,207,192,
191,16,221,8,44,13,100,72,244,196,18,201,204,43,76,160,57,3,117,115,80,113,254,168,99,95,69,2,25,179,194,81,124,89,185,2,250,48,13,216,
70,112,174,168,234,136,49,243,171,82,98,34,118,100,230,102,117,201,221,252,138,205,101,80,117,138,196,89,119,100,60,243,42,96,56,94,162,103,229,211,
64,46,154,246,189,147,127,3,130,225,102,3,224,72,152,156,25,42,68,93,81,94,241,43,200,28,35,19,166,37,42,78,27,154,101,38,22,191,211,161,
255,193,249,228,21,236,146,144,18,67,58,5,119,36,180,73,120,30,3,160,195,69,121,96,28,4,2,144,98,99,22,171,18,248,206,243,124,132,115,170,
141,65,192,152,217,69,3,127,29,239,210,1,113,121,158,12,145,225,191,42,56,140,129,35,19,48,200,58,8,49,224,204,112,194,243,236,129,17,2,151,
39,150,164,44,102,100,226,77,216,25,136,83,125,5,223,9,228,126,197,93,255,88,17,59,36,220,134,2,251,178,146,238,30,97,2,11,183,201,85,74,
112,161,63,2,208,193,60,9,34,238,36,27,108,92,249,31,177,32,35,159,52,98,197,194,136,168,87,93,35,100,62,131,72,240,80,215,210,141,19,192,
202,119,77,0,252,2,0,55,40,238,133,152,43,70,140,65,83,86,147,164,10,22,11,248,72,180,168,198,239,10,158,115,199,188,4,252,140,197,68,66,
238,80,188,95,208,34,1,39,36,154,67,66,160,117,170,60,211,27,19,68,188,200,183,184,83,141,51,226,212,98,134,102,36,96,181,32,5,172,168,141,
68,220,146,121,84,102,200,42,216,104,211,11,70,132,59,111,207,191,68,34,66,169,191,21,119,152,74,94,66,252,202,189,163,224,195,177,62,7,189,165,
14,160,216,205,159,113,4,89,215,155,170,22,85,12,14,114,227,147,26,33,117,220,2,212,0,104,222,145,21,8,120,0,49,221,202,245,83,69,199,159,
6,220,95,156,87,48,207,6,132,223,135,106,253,245,72,48,222,198,103,63,118,165,173,62,129,21,14,192,1,184,225,153,235,203,129,65,196,41,94,14,
19,92,82,83,125,172,206,143,94,223,201,39,1,173,74,4,54,110,178,7,107,246,213,175,93,218,167,41,250,24,168,84,175,131,209,60,154,58,226,180,
166,15,213,159,2,120,230,170,17,99,139,84,153,117,67,198,145,169,55,243,161,114,140,183,106,70,228,227,134,29,175,143,0,52,174,163,168,245,213,248,
93,94,134,20,167,178,118,165,162,10,14,170,154,64,190,72,171,8,187,139,177,143,62,160,189,128,71,68,82,81,247,58,148,200,4,59,186,26,101,135,
158,168,252,160,101,18,109,207,207,163,17,184,56,147,25,128,30,4,103,81,171,54,135,72,17,99,197,201,210,89,95,86,54,108,207,219,24,63,169,38,
85,255,51,93,208,196,56,86,214,96,55,249,128,213,43,226,182,250,34,6,116,2,115,169,144,172,126,62,13,198,69,206,184,85,38,9,136,167,122,227,
242,171,199,247,2,215,43,140,238,245,179,222,224,201,66,179,216,164,38,146,111,20,35,240,149,247,58,239,32,96,95,200,24,49,33,100,217,219,243,123,
215,191,125,195,153,133,187,104,196,100,29,60,241,0,191,64,143,19,95,132,142,193,109,179,66,226,30,62,170,63,222,40,244,146,1,175,252,20,37,216,
188,191,53,87,22,28,120,83,76,148,41,246,178,12,78,31,235,179,57,36,187,194,222,20,34,217,1,156,177,34,155,151,50,128,128,165,164,17,222,100,
0,191,226,21,208,12,150,245,36,124,20,11,133,13,83,251,6,120,37,167,111,234,84,215,166,42,76,191,78,200,72,233,237,107,84,168,132,162,216,157,
196,153,51,226,157,70,85,62,86,57,77,100,143,117,142,170,162,255,61,126,191,95,198,248,158,31,81,101,241,43,92,179,92,3,203,201,123,177,11,26,
249,45,104,148,213,239,27,96,175,60,111,63,6,11,5,202,40,128,74,184,106,95,156,197,192,33,35,223,24,135,155,98,113,202,224,93,2,234,231,191,
247,185,239,3,126,244,38,10,232,39,130,214,102,157,113,147,21,107,254,25,229,202,49,254,27,240,185,154,87,178,88,9,216,78,248,87,165,199,17,69,
230,90,234,247,59,254,173,81,33,252,9,155,211,89,113,86,4,103,158,185,107,130,246,158,64,119,63,127,31,56,230,245,150,169,160,62,221,125,195,157,
69,191,60,133,90,190,174,230,61,101,142,212,96,36,43,180,141,231,119,140,147,83,86,144,246,125,86,72,116,229,159,156,156,0,251,21,212,116,248,14,
173,8,216,218,119,77,191,20,0,55,109,42,209,59,215,160,65,76,111,138,24,57,9,63,197,129,4,17,215,138,69,214,87,8,2,28,183,117,189,47,
243,235,156,193,10,99,176,69,19,36,214,140,34,227,160,80,135,27,75,117,242,171,183,70,38,48,4,206,44,194,232,82,168,89,93,42,97,23,8,214,
4,137,133,53,232,12,49,75,243,252,119,28,62,2,207,213,167,208,27,75,170,174,44,87,211,98,154,88,155,23,196,74,186,132,1,92,251,252,236,241,
51,231,218,185,113,115,192,92,141,250,231,107,118,252,162,32,80,19,37,176,240,130,140,199,186,162,194,183,34,122,76,206,190,119,120,225,28,22,69,104,
124,74,69,187,98,45,112,187,176,116,70,142,1,194,109,79,151,123,165,49,177,108,216,68,77,110,122,176,239,130,134,229,71,219,59,65,159,216,167,41,
223,41,66,151,88,191,70,27,229,199,157,1,213,81,99,239,127,93,141,143,19,255,111,226,31,0,127,3,251,113,101,194,191,253,78,125,58,121,93,248,
191,226,237,252,192,59,125,212,223,10,23,227,187,236,28,134,127,133,223,243,215,56,168,147,4,203,107,97,225,58,230,207,227,223,240,52,93,43,208,77,
14,91,155,213,62,88,38,163,96,145,233,65,194,15,27,141,134,81,141,16,60,179,100,169,228,10,236,92,59,70,118,187,140,47,78,130,85,134,251,14,
200,70,200,107,184,142,159,236,209,74,0,139,53,167,42,136,236,188,41,163,174,78,137,244,11,222,72,0,114,52,54,194,186,83,164,158,106,205,241,169,
204,105,70,142,22,168,198,198,203,217,223,136,154,1,238,147,192,90,25,104,108,162,145,122,174,242,255,229,125,179,115,183,73,197,9,144,207,106,233,207,
4,236,9,128,95,194,247,228,47,70,220,230,179,190,80,104,34,35,152,190,22,28,199,20,85,116,37,94,199,231,200,73,55,26,13,8,110,10,28,81,
89,231,88,129,137,138,98,64,122,200,236,113,230,72,156,207,255,153,1,238,42,48,117,175,210,56,119,152,249,158,3,192,75,5,23,4,194,183,191,136,
121,103,176,98,43,60,128,103,190,211,35,175,10,174,121,89,42,86,139,6,115,8,226,171,168,113,55,240,171,1,117,88,193,243,93,246,1,240,185,174,
12,54,39,235,93,87,196,83,145,75,125,69,29,202,58,134,117,233,150,135,118,178,71,238,0,226,217,193,242,234,212,154,1,184,246,167,40,235,179,46,
200,74,47,17,168,63,94,141,135,201,224,156,209,27,1,199,167,6,191,75,25,177,9,78,57,44,175,189,174,103,206,26,173,5,106,120,171,45,248,213,
105,188,219,8,80,158,158,123,159,74,102,66,69,32,43,113,244,193,80,223,188,243,170,51,88,30,118,35,147,7,248,35,146,153,74,192,246,181,247,95,
58,83,170,105,151,8,243,214,121,202,130,221,46,37,186,225,59,22,176,130,196,162,108,19,16,222,211,199,229,224,144,220,88,219,106,85,166,20,59,100,
121,17,45,156,149,228,23,203,8,102,29,32,146,167,91,93,83,31,202,184,121,212,197,227,40,245,156,42,9,205,0,225,164,126,5,228,172,94,246,134,
162,153,197,140,189,46,227,215,181,245,152,113,143,42,119,101,194,86,44,162,142,39,163,73,24,227,139,174,55,0,40,42,24,81,65,210,102,243,168,180,
16,204,48,61,195,217,130,134,50,16,223,89,113,230,171,112,154,204,247,254,250,104,10,68,67,83,85,27,76,204,127,237,114,62,9,197,17,148,113,82,
172,34,239,124,172,110,22,89,212,48,139,226,24,245,27,69,189,43,80,13,191,242,138,23,19,229,138,109,124,110,134,176,237,194,11,172,136,169,134,159,
18,152,117,149,105,56,46,178,55,119,180,32,198,47,59,141,206,206,247,106,124,183,186,31,239,125,115,13,29,112,150,159,114,218,215,22,242,21,1,111,
215,15,185,175,80,219,100,75,89,177,171,238,44,112,117,224,220,196,10,184,57,72,104,202,226,103,29,61,62,145,198,146,178,116,229,223,101,29,119,18,
183,90,252,123,50,178,188,182,118,16,104,5,157,237,100,59,16,46,85,21,78,173,148,177,157,233,85,130,84,95,182,63,165,206,127,223,87,191,20,165,
108,189,243,220,4,23,3,50,145,0,86,38,246,62,190,252,170,27,217,128,13,167,120,131,239,146,161,172,119,244,65,145,68,128,24,245,196,125,93,25,
36,222,40,3,4,118,70,90,85,2,177,149,212,238,111,130,162,41,197,169,249,225,109,72,132,54,87,220,177,235,0,210,206,133,152,228,175,168,97,189,
105,30,216,105,136,237,148,227,86,171,134,227,35,54,151,15,62,50,251,107,117,247,141,203,186,201,102,11,220,210,175,219,200,118,57,244,252,35,86,110,
246,46,121,229,56,241,215,202,1,117,244,175,49,62,174,145,125,65,51,39,247,147,219,79,234,214,205,247,123,231,229,238,8,29,87,114,213,6,125,198,
200,126,165,143,254,130,155,116,45,2,12,13,192,131,29,52,107,71,60,220,183,227,46,228,176,0,251,66,150,6,187,104,82,249,221,198,92,62,0,154,
198,1,148,240,124,188,131,58,79,59,82,143,138,169,16,116,27,52,82,151,196,26,2,134,96,185,212,248,44,117,81,2,218,33,162,28,111,143,145,126,
52,117,90,189,207,187,222,31,252,18,96,2,246,57,203,25,64,228,45,226,224,130,148,229,83,246,202,110,250,126,252,153,95,42,59,20,186,0,15,76,
180,91,17,64,112,35,16,181,117,148,39,93,35,243,158,4,130,172,151,239,82,70,82,11,236,87,249,76,34,184,1,246,239,87,12,27,122,131,56,94,
147,199,199,0,177,222,121,105,49,249,54,130,245,29,160,171,118,118,62,176,42,70,209,6,233,243,83,134,170,210,123,206,113,65,166,1,194,143,177,1,
30,5,201,115,6,135,17,44,246,181,76,4,228,52,199,79,82,77,4,136,174,77,188,206,106,201,30,63,162,112,90,145,114,220,43,12,145,130,122,107,
35,55,94,27,188,183,215,222,243,49,7,86,101,205,203,248,153,26,69,241,84,22,236,174,165,75,14,182,162,188,155,95,201,78,223,213,164,165,230,58,
27,53,130,161,253,252,59,41,34,112,58,173,17,170,56,232,235,202,93,0,131,159,170,168,99,76,14,165,53,184,78,212,46,196,67,151,212,14,197,59,
41,242,73,253,143,143,42,226,9,163,235,168,145,95,157,35,21,199,204,55,133,224,241,166,173,138,188,122,85,128,86,96,91,212,149,58,37,142,243,202,
46,85,84,181,240,35,65,220,15,224,71,81,140,178,116,253,136,227,164,48,131,197,21,146,59,109,78,102,209,97,20,156,138,141,23,204,205,165,227,5,
64,248,168,245,89,65,67,156,156,45,88,204,35,98,75,177,181,177,219,86,29,44,194,26,199,5,180,203,11,240,157,32,229,223,88,126,1,194,34,199,
200,57,218,76,92,142,11,38,222,35,79,240,200,101,105,197,226,152,9,88,205,192,143,125,195,120,189,90,238,220,111,223,61,163,14,0,238,58,192,228,
136,230,251,125,43,147,195,43,80,227,22,221,70,104,163,157,53,5,187,44,158,161,104,162,77,106,26,21,170,243,98,207,80,251,54,136,43,35,113,165,
246,92,197,246,246,164,95,96,64,206,137,215,104,7,136,31,93,95,219,42,69,67,1,40,69,36,171,195,149,173,196,45,173,79,60,48,235,228,92,89,
89,234,10,222,199,69,97,159,5,101,230,17,228,187,56,163,237,165,81,73,147,186,120,152,9,106,207,21,19,135,110,10,95,143,147,154,234,64,8,124,
84,30,138,163,159,4,185,149,95,88,173,93,81,177,7,153,58,180,78,192,56,23,124,94,218,14,122,214,39,210,54,98,75,156,75,191,162,18,169,98,
67,54,65,77,108,10,19,113,159,74,253,53,203,23,41,236,206,171,113,93,3,68,191,106,136,11,59,232,242,66,39,24,247,55,170,228,133,123,184,72,
105,181,206,99,138,248,67,51,224,193,150,25,250,199,125,57,134,196,238,62,84,163,42,124,124,96,174,43,170,193,201,132,226,244,210,96,163,105,129,36,
98,251,104,193,214,198,177,75,80,169,11,78,229,133,253,196,231,121,158,172,177,20,229,122,87,202,78,142,254,168,96,219,133,123,245,94,106,35,36,247,
146,63,171,75,244,140,197,119,106,198,15,90,9,137,102,172,113,29,255,10,212,115,6,250,23,179,144,139,86,42,230,77,236,77,66,5,249,232,162,129,
249,21,66,207,75,98,18,147,118,14,55,168,159,173,104,38,155,255,255,151,180,160,111,27,226,127,6,254,117,45,111,72,110,23,176,30,188,114,242,46,
68,166,145,96,252,44,190,32,126,229,120,162,107,94,113,41,107,232,151,227,3,55,124,179,47,224,62,24,153,123,178,47,192,73,230,0,193,10,95,85,
241,42,117,48,83,16,211,129,117,7,208,55,123,5,76,19,97,114,38,253,185,24,51,198,82,86,18,84,252,216,164,239,95,74,108,21,244,103,217,97,
139,20,163,82,181,10,91,232,64,74,44,144,222,25,121,100,72,81,26,22,46,50,89,168,135,9,99,75,17,6,135,85,69,136,241,198,249,197,35,98,
148,60,229,157,78,121,7,233,53,126,155,150,121,105,39,58,140,96,223,125,71,230,53,174,100,22,170,194,232,37,130,244,4,50,88,225,111,212,17,57,
120,17,220,149,227,78,45,154,201,117,52,45,36,31,127,99,231,41,147,136,164,171,244,254,10,122,116,88,3,144,35,199,216,80,55,153,241,104,114,88,
215,200,139,115,228,210,185,80,88,46,230,27,65,18,139,179,160,17,28,120,114,166,1,218,197,215,120,126,43,108,187,174,35,203,122,5,69,240,164,32,
185,231,108,123,224,81,149,105,184,168,126,176,40,94,231,165,180,51,120,143,210,195,143,130,123,36,4,195,179,226,16,147,214,10,158,187,4,28,196,43,
158,212,131,111,136,229,185,189,109,23,114,6,135,47,165,179,176,51,67,91,23,66,24,19,252,206,128,192,14,167,28,43,95,127,149,149,115,8,74,98,
113,223,185,149,120,0,142,213,12,174,87,34,57,22,97,73,97,230,40,78,62,136,67,128,227,204,200,46,69,162,62,69,93,201,14,218,37,236,53,238,
92,3,78,129,148,83,129,120,229,3,135,160,182,46,161,91,69,234,175,252,91,29,14,101,14,104,158,23,24,115,125,166,200,60,225,52,200,250,190,14,
2,92,147,137,235,220,208,200,157,130,46,114,150,134,144,196,135,236,71,168,224,118,169,167,152,190,158,190,33,128,156,233,90,226,145,183,171,150,222,244,
82,216,236,199,148,176,199,29,127,23,65,252,192,161,129,92,49,210,60,47,109,159,103,73,35,120,231,62,10,133,70,174,124,55,50,17,94,36,108,216,
77,4,249,2,5,89,150,248,67,178,31,27,74,18,124,69,38,22,105,49,189,143,87,199,74,124,66,114,30,153,61,66,194,1,64,69,202,146,133,20,
251,171,0,223,107,90,161,181,0,135,60,130,104,118,164,184,199,151,32,154,74,170,228,233,155,52,170,37,121,193,107,248,183,36,192,108,98,189,92,119,
114,41,130,197,184,164,54,156,156,48,142,170,246,24,213,17,198,2,233,253,101,153,157,238,79,233,168,62,170,129,230,56,189,78,182,252,166,234,167,238,
130,55,155,157,175,94,255,113,20,236,227,41,239,235,255,32,252,67,131,30,121,168,154,98,91,137,117,149,105,23,166,163,172,24,40,178,165,67,90,221,
109,241,235,228,103,214,131,197,43,14,11,155,166,182,202,243,172,78,248,99,240,154,61,31,46,46,71,91,169,86,139,249,207,123,201,6,56,185,28,56,
5,135,188,81,29,153,83,210,242,25,247,215,41,93,82,206,34,133,154,134,147,4,118,150,146,88,137,61,51,34,247,149,10,223,180,186,81,86,64,150,
171,43,75,136,99,48,101,135,27,224,224,251,253,82,124,91,192,32,15,81,129,193,165,33,55,206,219,33,152,168,75,152,188,220,62,130,232,86,57,249,
205,7,201,250,98,3,177,160,163,66,51,103,111,171,44,141,10,80,224,151,69,3,203,209,179,142,84,172,245,163,60,118,52,51,177,206,180,35,215,241,
42,88,105,67,45,164,100,89,252,198,174,248,5,63,147,32,120,76,193,171,166,232,75,109,239,176,178,114,145,49,175,111,55,161,174,183,229,18,87,56,
13,166,129,140,117,116,172,95,217,232,172,114,117,136,130,218,178,212,110,196,254,77,238,72,6,211,236,146,173,49,174,140,246,210,136,125,131,95,112,211,
226,255,159,42,45,124,71,131,195,208,41,94,217,148,4,16,73,57,219,28,170,227,234,239,202,201,214,204,63,95,25,28,70,212,174,107,9,70,224,112,
159,109,41,194,123,124,248,51,75,169,246,223,37,59,140,80,243,146,238,115,164,87,254,70,129,193,95,29,63,86,202,127,32,254,213,213,85,192,39,21,
152,151,194,95,143,31,25,109,124,234,13,207,68,55,23,47,44,160,150,1,174,13,207,163,225,249,38,24,136,219,252,105,27,7,5,180,79,76,185,65,
130,217,45,130,232,76,75,148,50,10,20,232,91,65,70,69,188,51,234,230,99,53,97,136,108,6,112,167,153,25,101,169,97,68,100,251,249,125,171,177,
146,159,235,124,167,127,229,1,36,120,78,44,27,161,217,217,145,210,136,176,226,221,125,158,232,106,31,53,232,95,101,227,131,161,230,217,48,42,93,195,
82,195,203,244,129,46,13,243,69,106,227,192,145,42,4,38,170,45,138,189,90,106,212,93,13,74,190,189,158,92,160,75,211,8,172,189,228,182,176,104,
219,7,49,181,75,117,1,172,6,70,156,21,169,199,213,141,229,245,126,85,24,101,221,46,236,250,70,83,102,133,81,9,219,239,119,163,122,171,180,221,
21,5,158,66,156,255,101,18,10,174,50,16,140,248,161,153,97,85,211,224,187,131,215,209,245,95,53,33,42,121,232,89,47,58,189,56,238,18,192,115,
196,157,94,127,137,237,241,210,149,153,29,0,237,229,184,70,90,190,218,107,38,235,12,216,145,176,204,243,59,214,76,102,182,156,17,208,48,130,176,205,
145,85,221,176,29,2,22,154,206,170,95,65,90,93,72,9,151,161,122,35,6,156,27,240,126,243,122,82,37,167,77,226,43,164,182,22,228,202,48,72,
237,126,166,193,191,46,142,13,75,13,198,45,53,26,102,191,41,236,202,10,191,87,216,30,62,123,228,188,167,213,191,196,11,198,18,221,222,197,47,109,
119,209,33,82,84,144,50,203,143,69,218,108,147,196,35,228,240,129,73,94,65,39,66,193,153,225,93,128,248,149,143,105,122,163,112,68,160,217,88,146,
103,128,216,194,137,212,249,123,227,87,35,122,65,151,149,46,213,232,85,80,95,218,85,173,205,55,95,26,183,154,54,221,78,46,246,222,172,249,61,125,
75,77,190,242,91,221,59,129,220,20,187,115,111,210,137,236,194,185,122,167,41,34,254,11,232,88,167,244,164,238,222,55,42,188,239,109,121,96,147,201,
132,208,210,165,144,189,138,18,20,17,122,51,188,199,229,131,162,64,112,159,15,224,38,44,161,1,248,2,211,18,32,226,46,81,182,181,176,4,183,133,
74,65,46,231,255,155,139,139,0,232,19,206,228,161,151,147,105,237,86,72,161,158,170,245,83,5,141,80,38,154,191,143,127,87,66,200,219,209,115,175,
216,194,50,79,53,15,35,243,88,197,154,223,219,48,94,31,23,90,250,58,46,253,203,175,213,75,106,101,5,175,130,242,29,244,148,241,206,182,181,230,
170,35,90,224,207,230,39,171,114,140,68,30,254,3,240,247,165,245,99,219,80,138,81,65,199,148,151,76,233,37,87,88,65,20,48,193,253,126,119,168,
221,20,246,181,218,63,168,92,152,64,235,36,167,37,86,94,196,218,202,244,134,43,148,93,201,62,173,211,197,94,61,26,8,84,170,249,133,75,218,115,
53,80,186,184,12,91,67,49,243,40,89,32,142,76,158,242,18,169,227,33,156,6,219,80,117,102,13,21,23,152,57,115,155,194,22,103,197,98,151,220,
213,252,204,69,118,53,79,99,3,130,195,150,90,147,1,95,165,236,64,159,106,243,204,35,162,2,96,18,203,197,168,86,120,199,48,106,91,138,72,64,
34,190,88,187,172,221,38,132,219,165,109,26,172,2,195,129,168,41,66,123,151,84,180,164,49,159,191,176,151,213,160,208,252,82,76,0,124,181,178,138,
91,73,152,28,12,225,106,42,250,43,71,206,159,68,192,237,142,1,38,191,111,208,195,83,69,202,250,5,46,164,164,252,214,174,255,255,21,134,94,77,
171,143,234,205,126,71,128,46,59,13,144,126,165,28,40,17,240,149,72,84,165,88,181,183,51,55,243,68,77,163,15,155,143,8,121,222,72,33,73,23,
169,26,67,223,192,251,92,86,87,220,27,5,53,86,84,71,117,168,237,148,40,163,202,21,127,26,122,229,100,223,139,189,36,243,204,100,90,159,187,75,
179,99,88,120,62,118,134,28,106,45,42,107,227,196,245,28,203,253,163,210,42,89,37,250,106,28,201,243,102,47,224,168,69,198,101,197,119,29,63,192,
171,62,224,194,133,131,32,94,194,231,136,188,145,160,106,82,125,83,167,95,102,156,117,133,196,248,157,155,133,35,126,66,100,155,1,117,171,24,143,125,
254,82,224,202,87,176,5,151,46,58,189,77,7,154,93,211,65,106,126,40,186,154,65,168,47,248,20,81,215,34,89,157,43,122,69,108,142,185,159,165,
240,11,176,109,203,252,86,177,26,54,151,225,171,239,223,195,155,95,168,27,145,9,242,104,70,72,229,40,23,227,95,172,205,134,91,214,14,80,54,48,
163,52,33,217,188,237,201,143,170,145,169,220,117,129,50,216,70,24,134,123,182,102,0,52,106,223,73,101,73,162,54,225,113,18,7,35,66,29,160,23,
38,80,218,50,13,158,35,133,89,226,76,17,94,59,201,5,82,152,225,108,207,126,68,111,82,199,189,82,69,111,157,129,120,146,229,116,217,202,183,50,
234,178,126,184,60,202,3,132,78,198,124,235,128,113,246,119,113,111,135,245,38,161,46,109,159,53,0,42,142,236,26,48,68,230,47,43,145,230,100,253,
138,193,241,83,222,151,193,199,194,43,231,73,119,225,11,248,170,23,81,123,180,3,220,92,252,157,237,117,112,166,233,94,175,200,253,168,182,6,145,32,
188,20,102,172,89,16,248,26,239,87,77,138,141,193,95,253,174,91,197,83,242,140,10,169,233,132,60,107,39,59,232,162,55,128,178,169,192,89,129,81,
82,92,212,251,189,84,149,53,51,53,135,106,198,93,231,177,154,250,203,60,156,184,105,182,194,214,124,237,157,232,232,57,72,78,72,51,180,146,113,39,
94,84,194,131,180,246,18,239,27,97,27,204,147,220,161,194,185,137,142,107,123,23,55,154,228,106,95,186,218,242,59,29,203,232,135,18,110,56,244,30,
138,9,162,197,19,46,52,147,178,202,47,181,192,106,9,197,162,114,109,176,115,112,139,181,207,207,105,196,244,177,251,95,36,204,209,105,177,44,0,161,
209,152,105,95,91,59,156,222,235,231,176,11,106,27,65,124,6,227,25,148,71,174,184,131,197,170,98,213,145,210,253,67,202,195,212,82,97,82,8,40,
47,44,35,1,88,54,96,57,167,23,41,36,62,38,231,170,109,85,52,169,83,225,36,199,174,96,151,229,131,54,166,4,181,121,201,74,152,36,13,103,
86,135,186,141,122,104,27,163,44,39,147,47,212,48,224,17,215,106,203,96,246,119,241,189,40,206,90,154,84,103,197,155,172,83,63,152,231,243,82,91,
72,193,113,91,87,135,135,19,251,143,171,210,50,146,34,113,71,160,218,219,124,4,115,177,47,162,176,147,21,230,18,86,178,168,170,106,110,178,143,100,
194,243,176,43,131,199,46,72,119,190,154,144,210,28,255,184,112,126,138,28,185,171,97,94,43,170,14,184,44,23,44,140,76,112,27,235,214,169,151,0,
174,227,208,21,130,110,201,147,4,28,88,190,37,68,75,115,25,99,181,163,92,159,252,25,193,199,75,137,218,221,77,215,36,7,179,25,128,26,152,7,
222,121,102,27,61,161,54,161,199,253,205,12,244,254,83,5,227,167,100,32,249,15,35,223,74,98,72,191,27,93,18,148,203,89,122,123,31,127,16,231,
112,8,175,150,68,214,248,108,117,65,186,214,183,154,107,71,16,195,70,89,127,37,252,223,158,154,197,220,209,79,90,34,77,7,33,113,127,21,31,9,
128,253,196,169,42,78,206,176,236,28,97,52,177,253,122,137,150,246,50,169,214,121,241,118,229,227,227,202,87,26,142,86,187,149,88,123,149,116,75,38,
149,214,61,9,211,109,178,80,28,11,78,142,190,161,50,150,245,115,52,233,147,206,196,44,35,196,3,248,230,82,8,27,220,208,4,126,158,81,86,44,
88,146,205,242,43,232,215,59,86,174,199,102,90,39,96,143,63,94,111,2,9,85,144,125,38,134,116,45,239,198,57,18,103,124,152,120,117,245,75,121,
196,84,29,68,67,131,40,76,203,234,18,17,86,236,30,212,204,74,61,43,144,202,197,231,237,0,27,71,112,151,26,42,116,227,160,146,143,249,121,164,
42,200,119,117,197,99,253,236,243,55,217,255,193,200,113,205,100,134,208,176,197,154,239,98,184,184,164,82,173,238,126,119,89,186,136,168,179,176,212,39,
206,140,40,226,84,223,29,61,56,77,40,242,59,60,52,142,202,46,3,179,152,56,89,235,85,229,21,94,216,171,96,170,248,205,71,77,240,242,21,82,
3,179,58,24,140,28,3,2,89,106,220,188,121,167,35,80,229,24,190,138,222,189,111,144,89,73,131,210,101,43,30,249,94,47,116,119,154,138,245,73,
95,131,28,209,250,203,114,229,90,250,233,252,218,71,228,7,183,7,69,5,96,171,207,95,109,198,179,42,199,24,82,64,13,59,125,169,61,52,178,72,
37,8,120,172,9,39,178,30,38,107,37,90,195,195,170,86,235,118,61,122,65,64,198,154,95,253,209,222,236,133,208,48,204,0,40,46,109,170,2,144,
184,15,139,95,209,162,167,74,244,1,56,207,146,251,35,206,243,203,73,252,240,11,241,132,65,145,160,118,97,74,190,133,11,203,119,37,197,183,20,42,
225,27,123,35,100,95,68,180,161,43,21,78,52,131,44,81,226,13,153,103,241,112,237,218,38,6,72,191,95,61,119,167,161,187,46,60,224,235,109,93,
226,149,213,10,128,120,35,238,44,128,122,99,135,10,249,199,110,245,80,34,69,204,28,163,26,86,181,170,187,208,142,88,60,158,221,192,194,74,181,4,
183,21,84,175,77,210,149,120,171,4,91,19,158,15,138,187,119,218,177,169,112,193,211,219,117,84,175,125,141,11,54,49,8,20,32,62,214,149,21,146,
147,181,234,63,75,217,83,9,24,81,184,207,217,38,136,78,172,93,241,187,200,171,246,248,26,84,171,160,56,114,109,221,28,118,49,71,233,218,175,26,
191,236,157,3,159,168,246,133,163,2,83,250,215,11,128,169,44,207,226,204,200,56,227,217,85,155,168,174,163,132,128,107,137,189,249,185,221,219,77,148,
51,246,120,118,20,46,145,230,113,158,13,81,235,21,138,92,184,52,119,24,189,17,238,44,197,111,7,16,11,52,102,217,40,107,32,73,241,146,186,226,
219,39,91,9,229,57,211,212,124,126,129,31,23,200,188,193,223,88,126,94,245,236,42,41,179,148,19,30,224,135,39,39,105,141,12,79,201,187,75,155,
224,14,190,206,209,219,40,110,143,246,103,40,86,93,242,199,136,14,166,5,113,21,19,43,228,179,190,99,165,180,241,245,81,203,80,225,154,125,81,175,
0,156,5,66,231,88,43,77,241,26,211,94,196,108,111,247,213,251,140,198,209,206,171,179,94,228,249,234,59,166,93,213,199,52,230,117,19,177,154,230,
208,189,68,121,219,146,14,225,237,87,179,59,166,22,186,235,218,78,93,231,165,235,245,117,186,104,3,16,31,191,6,254,47,1,246,60,236,120,249,128,
153,154,104,215,21,199,49,241,241,43,111,173,218,35,127,153,63,218,80,191,237,185,216,147,168,171,198,160,71,187,97,239,194,247,4,160,21,89,155,253,
238,115,180,241,153,235,173,80,91,241,67,38,0,187,213,194,80,208,104,116,37,85,55,29,173,198,63,41,108,245,230,213,208,135,131,208,70,57,138,98,
212,173,28,10,106,29,209,228,37,235,216,227,119,220,150,118,244,237,212,193,50,26,84,142,175,4,114,42,79,168,10,127,245,2,204,103,11,91,50,223,
212,35,42,245,6,28,157,134,187,167,215,124,254,62,68,187,227,216,54,185,173,179,56,74,201,236,178,114,158,160,162,167,166,108,123,125,237,213,245,169,
110,187,21,239,114,117,21,106,3,0,166,172,46,231,3,103,6,159,245,72,150,16,237,214,234,119,71,105,139,31,253,182,125,179,40,43,10,239,74,151,
39,105,178,139,51,185,123,147,125,164,17,209,94,170,61,171,3,32,109,55,143,152,207,194,213,212,181,157,136,90,120,169,121,109,14,12,226,171,249,110,
97,199,180,185,108,179,70,83,135,203,43,211,253,154,23,88,237,38,86,62,230,249,37,171,51,90,81,49,174,189,6,119,35,54,237,92,180,120,49,43,
61,14,124,151,108,232,29,239,142,226,204,110,223,248,230,169,53,92,128,164,80,4,110,226,200,82,87,219,10,105,115,6,105,119,97,186,239,92,98,234,
235,248,207,212,69,64,250,75,123,58,161,69,17,72,190,106,33,63,190,145,93,128,14,31,76,188,66,16,115,35,167,200,242,34,194,227,46,34,51,244,
0,213,131,111,181,175,148,118,160,105,24,248,107,239,119,159,250,165,231,206,43,80,113,205,168,140,51,131,66,122,177,210,227,227,206,13,219,18,194,203,
7,153,38,211,135,72,152,158,188,32,184,205,109,136,93,44,86,196,195,153,19,229,151,210,89,231,105,44,218,215,245,238,105,151,173,159,93,92,82,160,
89,109,19,52,180,131,106,224,45,169,9,48,241,229,187,132,226,154,171,232,81,252,184,194,219,157,59,100,12,37,179,166,106,76,222,73,175,107,2,67,
6,188,54,202,221,68,167,143,46,103,118,250,225,137,87,117,188,86,125,68,43,181,232,239,227,186,192,135,11,106,205,218,171,2,160,121,60,112,244,108,
76,192,51,252,224,163,11,138,239,170,87,25,147,145,27,175,64,37,21,186,65,247,225,146,116,53,209,135,126,208,92,3,20,79,25,137,22,125,28,172,
219,79,166,172,233,118,142,81,166,2,237,18,54,249,51,60,152,74,143,98,182,45,213,119,17,77,56,195,71,182,152,22,235,178,139,169,65,58,95,195,
197,107,143,15,249,145,106,114,173,12,161,186,105,69,82,141,234,40,217,237,171,67,23,213,174,113,89,112,250,24,2,45,77,48,130,104,209,14,59,113,
78,82,145,188,205,130,58,75,29,128,8,70,133,225,99,100,47,131,171,195,173,225,160,219,106,245,156,2,53,201,221,87,205,37,246,11,94,42,137,96,
178,104,62,86,47,216,225,83,20,113,212,226,150,137,84,63,245,221,233,119,97,219,251,151,95,220,158,251,42,11,60,39,230,91,171,136,30,127,191,236,
183,11,180,138,62,37,59,249,30,192,54,54,152,50,250,210,251,182,177,214,180,185,113,18,127,0,175,137,251,100,249,213,135,135,121,112,217,183,135,222,
102,185,212,17,196,15,31,130,77,31,190,126,64,37,144,34,228,93,77,234,173,180,115,42,69,103,247,54,51,153,221,181,63,242,170,27,85,145,173,198,
62,115,252,149,212,37,128,90,29,185,145,254,78,247,234,210,122,177,245,244,33,188,197,219,188,246,250,86,208,73,175,177,248,133,104,148,212,190,84,227,
40,228,254,28,231,231,133,55,223,4,50,54,215,125,99,199,18,113,121,191,99,179,70,19,24,224,170,156,127,232,215,220,32,14,47,173,189,113,170,128,
52,42,83,221,237,188,1,222,182,228,161,128,15,189,143,170,247,15,26,16,185,230,81,211,101,19,13,230,229,36,203,83,184,225,155,237,50,150,228,181,
46,186,39,68,254,126,211,160,91,16,140,180,178,115,84,128,94,182,157,220,164,147,12,160,251,82,245,164,79,164,53,87,155,186,55,50,45,238,86,162,
209,44,190,40,16,244,252,35,178,105,253,76,151,27,117,67,129,42,232,71,186,226,216,96,224,150,168,111,75,176,221,84,38,232,135,157,198,84,27,180,
124,193,75,109,173,149,143,228,130,195,61,37,179,123,14,91,222,80,152,253,110,58,178,90,86,129,230,27,101,0,180,208,221,5,67,87,36,7,92,90,
106,141,76,51,106,118,217,196,247,20,82,184,65,222,18,237,109,172,254,232,138,62,189,226,176,70,11,188,28,115,186,20,16,90,173,206,151,10,245,119,
199,177,9,251,92,155,250,245,105,5,52,186,55,241,48,201,162,213,254,20,43,196,71,10,99,80,237,78,229,251,27,5,127,169,235,75,93,216,125,230,
163,62,212,114,31,87,201,17,42,245,149,43,125,39,86,202,51,212,217,180,151,254,203,113,169,5,229,86,121,54,59,211,170,43,81,90,181,104,19,1,
89,116,255,32,143,201,119,148,198,94,160,93,33,89,216,125,83,183,75,15,76,73,216,247,114,78,128,71,118,145,200,134,85,48,129,97,104,43,223,6,
68,121,181,172,121,72,62,46,21,228,5,136,225,146,152,93,156,150,134,188,196,34,153,204,71,90,142,93,235,100,233,87,38,211,62,109,106,247,213,248,
74,213,160,81,94,30,212,171,117,166,222,73,177,76,128,124,69,42,30,87,41,55,133,120,156,161,79,236,178,50,244,31,129,63,165,197,74,54,67,139,
122,203,42,225,65,17,126,110,146,168,232,53,244,114,236,96,155,10,187,128,42,186,62,214,184,85,242,77,159,130,231,252,196,38,74,80,56,238,249,197,
149,180,116,133,64,228,100,203,48,107,249,197,49,5,85,128,62,236,223,172,42,36,43,119,92,52,149,235,178,146,186,115,166,182,102,206,168,4,218,215,
140,228,18,97,178,238,94,5,224,72,25,67,226,117,43,129,61,102,67,168,238,146,44,72,90,130,184,86,22,154,13,85,235,219,188,131,39,202,20,108,
144,173,57,248,62,176,24,31,23,25,99,166,146,97,73,25,6,6,196,81,190,31,218,174,83,143,11,74,87,58,52,110,43,161,77,205,201,55,224,89,
58,18,123,203,39,135,219,40,8,55,106,148,98,34,64,76,155,209,196,158,76,237,139,165,236,208,212,205,195,226,220,238,120,182,226,50,101,146,176,74,
201,112,131,4,156,120,172,209,109,36,130,48,253,179,240,247,216,63,95,189,168,34,182,94,85,91,88,29,116,135,10,191,178,178,33,245,211,81,227,3,
189,104,161,144,155,40,197,30,169,176,175,237,213,197,210,50,176,202,8,184,215,112,215,2,180,43,240,21,247,119,40,20,165,186,162,224,44,21,163,15,
217,50,46,60,176,242,253,230,139,169,139,189,181,206,227,252,156,252,16,1,246,31,129,127,68,199,175,186,202,156,204,11,51,201,5,15,95,229,159,193,
166,187,200,203,133,108,171,77,42,13,206,194,227,153,118,103,222,157,128,194,171,99,5,13,172,237,199,51,96,40,239,131,12,36,124,175,159,241,237,184,
57,139,94,115,199,34,252,20,187,82,213,166,61,185,206,75,67,139,156,188,148,88,231,247,53,92,143,52,78,62,127,148,175,162,167,163,196,246,185,136,
37,154,46,1,217,31,29,69,105,11,211,130,16,69,81,247,234,211,50,165,246,228,16,240,46,47,93,208,234,94,246,218,188,62,151,180,85,133,91,247,
26,197,173,220,191,162,6,133,172,12,61,101,234,72,47,142,160,174,221,172,40,209,140,248,65,128,57,183,57,69,7,184,191,176,0,82,203,62,229,33,
56,87,35,142,89,46,41,46,223,204,31,138,41,193,188,254,8,108,10,16,71,211,163,81,115,62,39,175,22,93,93,45,161,24,6,124,135,139,221,67,
232,38,249,161,139,7,196,180,61,26,91,162,241,41,71,222,134,11,151,126,54,149,213,15,132,62,238,167,143,206,232,184,57,192,215,241,189,110,13,55,
108,26,73,125,151,1,13,224,90,28,16,21,26,0,189,89,152,14,215,151,134,102,55,145,104,119,50,92,133,115,151,173,119,56,108,166,134,95,59,128,
232,101,189,205,254,11,90,166,239,82,195,48,205,172,34,64,153,132,6,229,45,131,105,215,176,65,121,116,11,33,117,96,87,23,138,186,42,55,34,242,
106,239,158,109,75,115,124,31,192,191,186,27,74,217,104,86,58,198,89,41,70,68,231,113,157,205,76,49,131,42,243,161,66,222,173,207,49,155,24,105,
100,168,125,19,97,164,61,190,163,243,157,218,113,234,246,154,109,63,125,107,71,128,248,174,48,14,252,198,171,163,82,87,196,43,187,211,110,23,176,139,
21,71,249,180,45,117,187,215,12,160,55,65,254,82,78,44,80,185,93,69,187,25,64,47,101,87,179,223,226,124,185,249,174,117,45,93,43,0,63,128,
239,201,187,31,157,83,50,175,72,107,148,73,191,241,125,197,103,159,191,33,177,24,246,89,143,74,150,180,11,196,46,31,228,168,20,74,23,245,199,23,
39,216,220,95,12,195,97,137,155,148,248,92,243,224,40,232,98,87,35,52,154,60,248,24,106,21,2,23,177,207,182,180,122,171,51,126,168,203,217,187,
123,74,151,212,115,255,151,176,129,84,153,89,105,87,138,114,191,184,182,65,221,78,0,222,42,0,37,63,245,48,176,211,70,83,91,8,232,29,160,92,
170,199,251,0,210,60,89,31,179,211,167,63,54,205,118,143,95,167,124,92,136,97,187,115,38,41,33,117,74,237,131,17,80,133,111,27,135,106,84,55,
80,165,162,176,111,97,251,86,109,122,23,75,69,240,108,252,216,47,66,222,238,29,214,54,139,155,136,242,218,74,24,111,191,192,10,215,243,127,188,114,
134,58,160,253,82,11,133,59,11,32,120,20,101,162,182,252,75,45,90,76,63,217,5,182,49,124,57,244,12,85,67,226,50,13,135,95,107,216,143,43,
127,230,106,7,153,160,172,232,44,20,122,115,112,186,206,115,148,76,123,109,204,172,59,105,60,166,200,123,182,220,91,219,25,67,140,86,6,218,105,129,
111,119,21,69,152,98,117,168,157,151,34,222,71,164,213,23,169,104,243,12,220,204,113,198,194,246,150,223,116,98,160,85,16,110,41,151,50,76,56,178,
143,173,122,254,75,211,217,204,221,110,36,39,57,13,56,35,111,89,249,61,125,159,9,17,146,238,195,113,47,227,129,160,115,44,209,108,61,162,157,196,
172,150,87,5,106,190,230,238,174,99,164,171,151,37,241,7,119,133,100,136,67,202,128,174,141,38,7,223,107,41,248,180,35,163,239,68,16,182,124,87,
57,75,79,241,248,85,5,99,207,85,172,123,111,30,130,111,193,143,222,226,182,114,189,88,219,242,9,194,125,182,0,235,52,149,1,70,208,220,53,218,
229,12,8,28,204,99,124,126,202,184,32,60,82,195,214,105,194,156,187,237,142,3,56,69,165,38,192,39,182,168,170,186,148,179,196,218,198,97,151,6,
94,4,86,176,225,180,73,41,91,15,246,207,226,191,76,190,216,118,149,221,186,160,100,201,188,247,189,169,131,220,114,169,223,23,7,135,37,123,162,229,
203,89,84,55,114,13,119,119,12,35,130,150,218,179,232,201,147,61,82,119,236,157,239,12,122,237,70,99,149,124,70,35,163,93,115,27,247,130,43,44,
194,2,207,186,210,77,1,191,80,104,112,133,175,183,136,54,79,210,85,224,66,147,113,212,129,101,110,243,237,219,150,195,222,127,97,161,169,113,16,25,
219,66,100,122,36,206,215,125,97,233,148,197,152,122,252,95,112,139,134,167,202,226,187,196,97,142,87,82,219,173,44,215,155,249,210,237,250,241,196,181,
32,134,11,127,139,111,138,245,171,151,145,102,209,64,69,1,122,216,104,240,150,68,179,2,42,132,25,154,11,110,93,11,238,48,174,122,222,214,47,134,
96,55,46,48,155,66,228,114,136,97,83,116,180,221,87,182,138,190,245,6,171,172,129,112,97,230,140,241,159,134,107,228,61,94,219,148,46,76,106,19,
27,183,237,54,103,249,159,59,176,238,231,103,172,146,8,212,214,86,16,110,239,163,73,157,130,228,201,43,35,218,124,184,73,83,157,99,52,203,229,201,
217,108,179,234,127,108,37,192,60,84,134,166,217,87,24,136,102,140,238,237,211,170,75,227,177,120,126,191,216,221,82,26,141,0,146,191,164,166,129,113,
103,44,101,236,87,32,250,110,169,179,23,227,199,22,175,247,77,145,70,111,173,24,105,203,106,108,123,148,93,48,193,224,194,9,201,73,221,20,136,125,
88,112,159,12,135,112,122,225,241,221,218,169,76,81,127,10,253,183,191,33,134,114,241,109,126,154,97,236,131,45,23,150,115,45,222,112,159,105,52,119,
110,172,107,31,187,139,6,32,241,78,183,166,253,149,108,212,183,192,107,114,162,74,121,198,75,180,117,221,237,115,126,188,127,52,25,192,187,212,235,29,
166,169,80,82,77,20,55,225,129,237,141,242,86,106,173,249,111,14,107,212,95,46,129,127,17,115,186,177,164,111,135,220,206,49,118,149,79,51,155,189,
246,1,96,165,35,234,242,232,86,38,118,209,47,96,230,28,127,184,241,102,175,205,150,81,35,69,192,28,246,94,204,126,17,73,139,162,154,86,164,242,
159,41,226,152,6,49,98,207,213,21,172,109,14,250,16,224,237,122,175,70,79,140,246,149,106,34,156,170,193,211,214,206,249,150,202,51,107,88,31,235,
90,92,94,118,113,24,27,190,82,41,242,110,187,156,118,175,218,179,53,54,189,47,194,58,1,211,108,6,172,50,231,91,131,204,148,111,222,119,163,168,
19,85,159,12,246,255,123,115,235,112,110,158,62,247,205,62,167,235,194,136,90,40,207,137,100,107,118,8,196,85,149,177,76,27,70,219,120,167,128,15,
31,198,47,197,235,104,27,41,234,218,168,110,144,176,82,39,176,9,90,35,187,59,55,230,243,81,204,153,75,167,162,22,93,104,141,54,106,174,145,80,
12,85,101,78,218,20,49,182,139,203,125,26,164,142,134,122,85,175,119,172,182,128,141,184,205,199,69,93,247,60,245,38,146,108,136,48,17,104,50,138,
88,219,157,112,213,89,173,54,52,0,173,242,234,181,6,192,26,206,155,187,175,203,62,135,243,252,47,255,223,114,137,33,49,155,24,52,225,166,173,225,
182,240,76,131,17,81,220,241,169,197,248,176,171,10,130,69,112,241,163,218,93,181,46,58,120,44,158,117,113,199,62,109,198,214,160,121,163,75,137,16,
55,246,85,22,64,149,231,156,12,116,159,190,49,196,133,221,157,208,91,36,128,217,248,47,193,122,66,228,189,15,167,142,76,61,21,147,25,149,15,225,
193,184,67,135,181,154,134,169,78,7,160,222,20,190,162,173,248,16,2,108,222,99,167,121,29,119,121,110,177,193,189,204,42,83,71,146,218,120,229,199,
80,56,107,84,24,18,2,89,45,3,114,169,26,80,22,207,18,163,73,217,76,27,234,98,2,193,251,213,161,70,23,248,242,63,1,255,178,176,210,117,
229,62,141,98,196,137,50,143,241,237,98,131,73,97,218,126,185,131,5,36,93,194,162,110,8,179,1,161,94,95,184,24,99,246,127,146,208,93,191,16,
22,95,115,2,31,25,149,235,141,241,175,169,209,186,122,30,1,216,227,243,170,251,213,16,72,248,54,216,175,186,255,8,137,3,209,93,151,32,98,223,
56,183,108,20,181,119,54,71,229,163,144,163,209,182,81,219,134,162,217,26,105,224,56,52,0,195,173,242,193,107,102,215,180,93,78,105,166,107,162,164,
147,7,82,17,237,118,130,154,230,131,73,161,225,80,34,142,13,89,123,97,191,195,193,29,170,4,192,119,249,162,153,51,195,234,236,81,179,171,118,144,
222,170,243,158,247,198,68,134,91,145,48,76,141,202,249,186,50,156,77,33,168,70,30,28,165,181,46,179,13,230,247,214,208,200,28,71,251,98,9,195,
168,124,171,20,234,215,31,251,181,121,88,224,95,129,210,162,51,253,149,229,155,240,192,236,69,74,232,182,79,201,103,145,26,43,205,140,252,56,68,5,
141,42,12,51,208,55,85,204,218,230,164,152,109,59,203,146,233,137,81,67,203,2,133,152,106,102,109,35,214,42,18,83,35,135,217,202,232,17,55,116,
55,197,51,17,232,125,246,123,115,236,210,223,195,172,184,230,41,171,216,75,137,216,48,62,7,245,43,77,99,238,67,68,187,81,213,218,104,126,49,208,
164,149,148,60,120,101,85,142,229,187,189,172,246,121,196,129,192,113,176,219,167,79,114,91,60,5,153,194,71,214,122,137,192,130,221,40,204,106,21,147,
226,243,224,224,176,94,89,181,21,12,185,176,37,64,92,227,250,190,112,196,197,209,90,168,3,136,157,192,16,208,43,217,186,28,158,172,171,123,5,46,
64,101,195,154,34,182,217,181,133,190,192,225,117,87,1,74,187,152,111,43,4,164,121,11,169,75,85,102,95,138,193,10,213,112,85,174,58,172,247,123,
97,35,232,170,126,64,218,167,122,153,146,173,186,161,11,141,219,75,215,7,118,122,53,141,105,65,219,227,226,170,1,242,127,145,254,94,104,9,85,86,
141,56,156,145,232,9,154,104,55,15,212,85,234,231,93,66,122,12,246,124,238,32,243,100,104,151,233,210,102,219,178,21,255,75,86,121,239,42,64,125,
132,41,209,235,59,16,244,102,135,151,206,117,177,137,128,94,121,234,182,0,26,12,61,169,9,209,130,219,218,223,162,111,239,7,183,109,101,173,152,31,
17,176,209,218,173,101,155,242,228,65,200,50,12,192,174,178,230,144,26,154,138,85,1,180,46,150,172,117,175,58,87,225,71,122,211,129,4,9,59,171,
205,163,241,95,62,131,157,69,81,184,182,55,197,48,141,65,203,108,116,133,216,39,28,196,114,131,90,227,60,132,172,70,184,183,13,247,218,202,90,173,
249,148,213,143,60,88,42,238,23,185,176,119,176,63,68,134,125,142,157,81,33,212,140,38,113,121,194,228,37,2,91,243,158,239,194,241,198,223,216,137,
250,190,193,171,83,53,247,129,155,220,144,109,126,194,75,179,234,117,181,84,245,33,202,161,99,237,12,34,62,236,99,56,20,183,209,80,229,234,156,33,
19,219,236,181,160,7,114,192,28,91,92,225,123,158,161,143,97,129,85,118,73,172,10,240,186,180,103,243,150,12,181,231,143,115,244,78,222,224,240,238,
77,153,45,150,88,117,3,218,44,24,174,237,10,159,81,176,99,59,152,79,143,90,223,56,78,87,147,132,6,32,250,8,234,220,50,235,175,125,67,149,
37,71,60,61,207,106,63,83,29,154,47,46,127,65,151,162,1,250,184,58,85,106,40,86,148,81,206,57,250,150,169,120,142,117,50,115,24,208,121,119,
64,14,114,89,86,120,184,195,229,137,178,119,167,56,223,237,149,70,108,205,1,218,207,157,59,92,162,208,14,20,123,199,93,115,37,225,173,67,222,164,
216,248,165,50,94,251,158,26,167,109,142,255,158,83,104,167,63,95,195,116,107,10,37,26,239,153,141,156,161,55,249,37,110,193,225,158,221,24,150,46,
66,192,75,109,66,37,47,171,40,173,187,158,172,17,175,51,209,130,80,241,219,168,188,36,7,205,133,201,108,241,107,158,84,186,130,230,1,103,104,187,
114,119,133,55,168,229,55,171,241,177,187,9,168,45,107,154,115,223,82,9,150,249,176,87,139,3,114,215,46,154,32,148,237,70,200,24,127,156,188,109,
185,200,134,30,23,20,197,138,139,81,148,108,141,112,51,169,77,251,131,56,17,244,219,59,56,90,14,217,163,209,182,211,37,19,142,94,149,53,33,136,
239,210,106,236,142,228,8,86,0,154,85,143,113,244,101,135,144,10,48,213,239,162,250,91,165,96,52,251,31,119,55,232,48,21,22,147,53,254,81,221,
62,216,238,159,23,5,141,19,195,16,64,197,98,247,194,43,110,44,157,156,107,85,5,35,1,9,138,125,64,127,114,151,178,52,74,83,205,209,71,27,
135,11,158,187,136,211,175,72,237,73,137,19,188,11,247,68,248,46,205,83,140,56,149,190,123,71,117,137,74,171,66,175,54,65,193,234,246,62,152,120,
41,241,73,31,192,151,135,135,242,199,240,126,222,151,188,85,165,94,193,204,246,118,200,41,97,195,155,168,96,88,155,241,226,202,16,21,140,130,20,150,
144,45,132,82,9,208,40,24,243,192,46,177,86,240,1,166,118,246,82,195,208,43,47,191,118,113,177,221,198,202,43,238,247,236,232,200,121,25,76,82,
111,137,191,49,90,38,93,255,185,151,135,160,117,225,37,226,122,175,115,57,232,79,73,251,76,237,77,193,252,20,197,100,110,184,126,101,246,112,183,54,
247,232,201,243,29,235,103,181,100,41,26,150,59,46,230,1,229,146,193,44,20,151,213,224,102,93,224,81,103,255,8,170,220,70,151,19,36,17,206,211,
108,154,149,45,111,2,116,121,40,217,46,7,245,186,250,40,212,86,182,31,88,131,119,94,5,89,7,195,48,132,41,53,105,225,10,182,254,155,22,235,
141,72,86,3,62,124,56,96,199,162,235,46,81,9,122,116,227,107,241,148,184,98,1,177,81,115,214,165,174,242,176,178,36,16,3,189,127,135,212,88,
212,202,79,66,99,195,218,58,99,68,131,51,161,27,147,95,225,228,10,116,34,64,25,252,165,240,72,17,143,110,58,222,22,49,196,104,203,96,174,109,
52,85,110,232,151,100,50,74,13,164,21,11,225,98,113,19,41,80,183,92,89,140,189,208,229,243,225,51,49,27,126,71,9,110,168,212,14,172,45,146,
190,248,103,249,74,66,145,205,35,72,221,200,85,45,44,25,150,151,196,21,77,124,93,40,106,186,116,212,250,3,157,68,122,113,122,215,96,137,145,81,
194,77,115,8,223,250,177,146,15,18,128,110,163,194,51,154,222,20,30,239,194,9,6,133,38,219,198,38,39,164,221,90,251,8,178,130,18,50,102,74,
0,226,94,181,145,124,185,237,193,73,50,150,10,206,184,140,10,9,69,213,73,114,65,90,54,89,171,246,133,104,193,207,193,8,160,201,172,9,204,212,
71,71,222,106,90,233,139,202,222,17,153,254,105,93,4,151,85,110,106,114,246,161,2,56,52,20,52,5,139,124,2,38,90,10,48,226,228,100,1,116,
116,104,93,232,124,216,222,145,48,7,28,126,8,124,180,21,172,95,95,241,138,112,200,55,53,202,87,137,131,166,139,212,100,205,21,183,190,204,70,146,
133,227,85,19,237,194,96,238,157,19,88,88,213,19,40,154,56,157,155,161,77,191,146,150,91,33,93,77,187,42,126,16,174,32,125,165,112,127,8,175,
209,234,29,197,194,136,242,166,39,213,54,139,222,220,221,15,98,187,29,80,114,232,245,70,211,31,151,196,107,91,112,194,70,124,236,229,85,211,97,42,
71,252,190,121,31,219,69,112,170,151,119,214,126,0,46,156,13,255,93,141,122,46,204,20,110,180,111,51,201,62,244,115,130,4,108,79,190,232,163,112,
106,195,139,179,119,91,145,123,187,4,49,72,169,81,1,184,61,140,179,27,207,133,233,213,149,254,177,45,6,251,220,89,189,31,7,203,165,251,118,5,
194,113,187,219,244,116,249,73,205,13,31,184,155,118,157,97,154,141,66,237,42,213,116,157,146,116,28,247,208,194,128,211,198,103,102,90,74,40,170,124,
31,18,175,173,82,192,102,1,213,50,99,53,20,237,62,0,48,117,223,237,141,132,93,56,223,85,219,219,4,247,77,230,185,80,255,55,160,69,152,136,
15,43,197,104,247,16,104,242,213,118,25,114,16,56,188,26,52,118,47,0,77,231,162,221,115,109,82,152,226,105,77,67,212,18,29,74,218,253,179,187,
164,236,90,210,238,5,54,18,225,232,162,110,116,140,126,57,31,51,45,29,6,87,234,228,71,215,27,113,178,17,152,190,251,67,58,35,148,196,55,19,
200,140,203,255,128,127,54,132,175,55,123,108,141,70,117,210,213,46,167,157,133,178,129,64,41,85,202,166,176,155,106,137,233,34,108,210,168,197,111,90,
191,111,47,218,10,67,134,195,238,166,54,21,194,58,56,190,19,69,46,67,58,109,104,193,7,169,47,21,210,171,181,43,154,12,166,121,112,188,93,240,
27,48,186,152,40,52,61,150,29,162,117,195,233,139,179,177,239,122,104,240,204,63,198,252,123,159,208,129,126,173,237,141,51,72,34,147,40,143,253,77,
167,140,105,80,218,190,174,227,227,194,188,26,210,136,107,251,199,225,200,148,105,36,203,6,194,47,144,77,186,208,248,36,191,245,210,244,50,141,46,10,
172,151,145,11,230,190,136,40,48,115,170,235,205,161,32,17,127,204,70,63,1,174,118,211,61,185,8,102,133,164,150,138,39,49,116,242,214,180,239,75,
237,206,193,56,242,37,240,130,192,213,233,219,44,145,149,87,96,38,24,155,176,132,209,15,11,200,11,46,112,80,77,13,12,90,3,51,151,195,232,136,
156,140,190,44,76,104,255,255,225,248,4,41,26,143,185,230,45,251,49,43,36,57,87,103,246,26,107,19,142,205,155,21,118,217,203,233,23,213,90,230,
99,225,129,219,28,229,225,226,194,105,142,148,243,179,202,32,126,31,7,77,180,136,239,105,51,7,217,157,55,114,9,221,241,214,93,21,56,113,9,21,
6,75,27,107,165,4,110,184,110,108,107,218,93,237,220,236,136,135,95,220,70,114,23,90,29,106,107,106,16,83,190,12,110,39,217,191,98,159,34,188,
92,60,234,253,242,141,128,132,117,0,139,86,233,174,239,206,74,41,36,182,221,122,236,130,84,122,98,204,45,33,184,251,21,150,244,230,88,175,188,18,
131,149,158,146,241,97,227,24,201,69,253,120,101,122,23,141,211,164,216,113,13,18,131,131,122,149,217,145,113,243,206,133,75,143,194,202,49,70,141,180,
88,160,217,9,232,99,163,200,85,161,218,12,45,166,14,187,229,139,11,228,181,19,226,160,187,12,140,100,80,40,155,159,217,141,234,114,252,63,58,153,
31,122,81,109,79,119,159,205,82,157,43,196,46,219,95,40,62,230,193,73,27,187,232,128,183,238,109,186,20,196,87,40,58,49,87,223,199,234,46,59,
211,183,231,190,218,210,230,167,86,113,171,23,194,2,129,51,173,77,186,197,16,39,226,188,41,205,185,197,98,39,4,133,137,26,204,28,254,196,8,218,
223,153,90,69,208,40,98,194,116,187,132,59,38,8,156,20,26,54,20,51,20,186,23,40,253,141,37,127,13,122,223,28,118,218,229,137,100,143,255,214,
27,175,127,120,225,34,48,120,179,241,108,45,145,107,235,234,57,88,124,191,30,95,23,92,127,115,245,171,22,33,189,27,153,190,145,171,122,211,222,142,
162,208,204,159,92,59,35,224,118,247,235,176,133,152,118,150,106,143,206,80,211,90,209,96,68,0,199,71,54,58,159,79,239,187,119,213,37,181,152,162,
133,228,160,151,129,70,197,187,133,157,23,133,230,246,209,45,169,56,88,248,23,87,104,188,87,222,123,246,89,226,151,193,213,217,57,6,33,124,20,7,
113,227,156,162,95,210,0,109,133,149,90,236,34,237,118,95,109,157,212,218,9,182,43,40,62,104,233,192,199,81,13,50,92,26,210,113,208,30,2,51,
14,238,169,212,6,166,209,49,77,239,54,166,252,176,139,195,108,67,107,29,194,130,152,237,163,243,249,125,116,205,57,178,123,209,91,142,81,207,63,123,
184,34,221,36,185,218,99,111,71,246,192,230,200,6,35,104,97,107,151,187,235,45,124,139,242,137,123,54,110,252,40,151,44,21,229,189,76,236,48,139,
128,35,49,75,203,215,65,59,89,99,174,206,171,72,40,176,146,118,115,202,32,169,22,249,98,54,102,79,23,136,139,82,214,38,119,161,226,242,36,165,
220,43,128,104,60,36,112,53,250,208,15,111,42,206,244,70,193,48,165,159,222,225,249,5,191,70,128,56,92,225,10,95,105,87,10,0,235,162,49,53,
108,234,237,198,2,124,19,37,95,210,71,61,200,143,145,32,161,89,82,151,28,105,247,7,42,30,86,109,216,84,152,227,93,48,3,69,39,218,143,237,
35,222,166,184,185,123,186,79,141,239,187,10,126,77,185,151,211,222,108,10,55,203,162,79,132,59,6,2,205,55,22,105,233,104,253,205,166,26,67,24,
234,102,147,157,169,183,55,114,247,43,252,51,201,116,220,138,181,34,68,13,145,160,235,210,125,202,71,199,27,236,62,24,247,6,86,251,38,214,208,134,
20,118,187,59,171,108,65,203,224,23,112,31,189,205,136,136,46,156,119,78,88,106,252,152,234,36,84,131,196,179,145,16,126,242,14,175,150,94,219,91,
144,234,249,97,107,211,91,241,35,12,128,16,105,21,114,225,58,86,65,55,77,158,85,98,234,56,1,226,30,191,213,58,164,141,150,176,93,35,74,17,
244,206,117,167,60,183,37,61,27,227,223,126,208,9,100,117,35,185,210,142,143,230,216,94,54,157,80,215,139,200,109,103,185,177,30,239,26,203,54,21,
192,180,89,156,58,224,72,228,214,85,131,216,71,130,205,230,86,91,112,207,36,2,20,150,111,219,69,170,218,111,113,179,216,105,219,83,125,154,168,70,
11,105,43,70,185,107,19,80,2,241,179,81,42,92,40,123,136,109,58,84,142,170,160,135,52,109,106,190,71,28,228,227,187,228,215,89,35,5,18,15,
238,243,121,75,23,70,15,129,172,153,19,123,139,133,235,252,14,28,137,217,7,99,75,137,50,198,33,100,185,254,247,176,21,141,98,137,120,181,101,126,
93,91,219,198,55,3,232,20,226,179,155,60,99,93,226,215,15,252,76,81,27,182,4,220,221,217,203,241,105,43,101,35,140,13,109,207,70,18,87,89,
76,18,18,63,160,73,27,171,45,66,182,52,98,51,26,80,206,81,62,26,213,109,241,70,158,144,4,181,253,161,111,35,101,5,166,173,252,86,240,100,
162,62,186,82,12,31,75,141,14,167,101,58,184,99,89,221,46,102,59,216,221,99,54,148,190,121,28,112,31,177,132,118,215,206,82,61,85,16,72,190,
61,255,60,180,52,203,245,25,175,176,253,63,48,181,80,42,150,168,134,243,71,65,73,4,199,248,215,199,30,52,220,203,107,247,121,137,171,57,199,24,
44,187,171,83,252,199,128,101,186,149,226,207,116,160,237,175,140,171,106,60,239,199,245,198,3,42,204,249,102,79,195,108,253,57,142,35,189,61,122,7,
41,70,92,74,141,137,109,151,83,88,217,1,137,0,236,195,6,3,109,211,229,87,210,214,120,241,7,185,166,43,206,201,254,239,142,87,116,110,97,128,
125,48,171,63,28,85,119,92,149,166,215,188,76,91,20,205,42,134,205,58,0,33,182,13,168,221,137,108,190,23,155,115,247,148,215,110,83,160,206,183,
125,143,95,91,139,229,58,186,57,244,245,65,196,227,35,234,217,224,246,249,102,235,41,187,97,205,240,74,136,37,110,128,135,60,110,43,37,182,93,119,
248,153,242,0,244,32,132,7,156,213,238,122,244,5,219,158,228,218,42,243,102,219,103,89,54,84,7,193,149,26,238,76,77,241,82,80,93,56,144,134,
209,222,20,132,85,59,82,205,10,73,37,235,156,70,220,197,227,196,14,58,99,252,52,225,219,112,242,106,28,61,187,44,187,52,251,159,68,137,224,168,
207,58,7,194,151,7,100,190,206,14,128,64,238,166,163,94,44,124,172,128,231,247,220,170,155,133,72,103,58,6,230,183,125,105,84,60,69,1,175,162,
40,4,98,225,126,193,9,188,27,72,119,123,148,117,109,151,209,133,74,175,185,128,10,59,79,13,9,6,2,20,45,94,215,155,18,96,68,174,86,236,
82,250,213,217,0,138,206,71,183,244,53,16,156,95,71,39,72,44,187,192,249,250,180,53,54,142,182,177,107,206,192,5,146,188,218,54,127,37,183,87,
163,145,10,29,192,31,226,159,243,118,245,153,174,239,232,57,171,46,62,107,126,26,5,49,127,59,28,63,186,165,245,206,97,92,76,78,69,158,201,28,
52,92,118,202,237,33,207,104,83,135,107,123,21,227,197,101,162,203,32,76,5,206,149,243,61,26,94,251,216,98,42,45,242,60,199,47,88,222,199,5,
129,30,27,199,74,152,184,174,222,29,221,195,145,208,114,52,202,91,45,14,132,89,205,46,4,26,184,84,189,196,8,206,232,179,29,201,108,84,231,160,
34,163,214,224,205,238,91,163,234,0,157,192,68,255,187,144,24,151,80,164,75,154,219,127,87,91,24,128,176,46,69,118,64,243,9,124,110,23,17,111,
91,239,214,115,252,151,242,242,75,109,107,245,165,45,207,51,109,155,150,55,219,177,56,126,43,114,42,27,86,150,5,86,0,149,44,10,211,110,140,93,
21,161,173,204,110,253,183,151,53,161,116,177,66,202,3,243,209,144,228,240,104,218,29,193,66,141,225,27,25,29,85,145,130,60,241,43,157,64,205,228,
163,69,11,76,67,218,176,208,137,158,43,83,106,143,202,178,108,208,253,55,245,245,18,133,119,64,63,26,201,145,24,58,218,65,228,31,226,141,252,46,
94,130,180,217,72,110,108,147,130,135,185,134,70,130,44,1,125,109,228,181,125,123,122,91,169,179,250,85,151,59,186,208,212,223,52,146,223,221,168,43,
109,151,154,19,118,106,139,55,166,52,31,195,84,52,1,157,141,200,150,197,67,103,101,151,10,240,36,128,167,166,28,47,149,120,160,239,64,155,85,193,
165,45,126,216,146,39,13,41,150,218,70,86,99,139,117,59,52,109,230,53,91,234,160,9,220,180,175,84,103,62,87,195,131,123,174,58,94,27,230,117,
218,107,188,98,222,163,59,178,198,65,55,171,22,241,24,142,101,2,62,222,225,233,105,19,148,156,79,86,129,67,215,166,28,108,140,117,116,137,22,46,
55,224,29,188,194,103,188,246,234,241,178,89,213,168,150,183,13,34,249,14,234,171,107,241,93,33,100,135,5,67,192,112,117,78,242,233,31,138,119,109,
177,174,192,250,158,177,186,223,169,119,243,182,190,90,71,167,225,205,177,111,23,2,205,72,126,186,161,212,131,221,236,179,18,128,121,91,171,91,207,247,
43,201,227,71,155,230,219,125,7,139,250,175,45,3,232,156,194,62,108,7,155,109,254,67,227,144,18,87,238,197,50,72,230,208,74,119,7,223,182,254,
12,67,131,12,112,45,92,134,132,209,79,254,194,134,100,225,24,30,69,169,14,242,104,190,133,150,173,253,69,21,4,233,224,1,28,89,97,168,50,71,
187,226,112,166,44,236,182,213,111,141,228,7,27,36,104,117,237,250,154,49,180,125,120,64,55,105,78,172,109,87,225,101,163,219,161,139,99,58,70,153,
46,202,112,150,202,48,77,153,34,37,122,126,212,143,146,117,199,176,107,252,229,71,155,188,228,108,75,84,93,8,192,184,59,171,235,187,70,35,48,50,
159,235,110,0,30,121,125,55,81,42,101,157,76,51,199,102,17,110,238,187,116,76,28,43,4,9,149,199,68,153,133,71,87,24,178,232,206,106,91,22,
150,222,198,130,158,87,199,19,22,119,192,81,28,69,14,97,86,111,30,219,26,220,71,225,226,213,89,184,36,212,221,184,195,202,253,29,190,117,214,177,
108,238,181,153,95,85,8,190,11,95,216,54,79,192,221,88,246,136,150,239,101,121,54,14,205,28,131,162,120,84,33,96,88,215,89,229,126,186,19,112,
156,85,130,96,111,182,186,32,13,244,103,2,140,182,164,234,80,166,37,144,7,187,121,93,116,109,105,220,103,131,91,135,235,6,193,249,170,106,48,171,
2,227,213,112,199,82,208,94,209,119,4,160,21,251,27,232,23,229,81,86,204,148,170,56,189,136,59,21,188,135,31,37,114,109,234,142,65,122,208,11,
32,138,20,188,165,29,165,240,163,109,112,186,236,77,155,218,215,246,186,187,212,208,46,76,137,35,114,41,29,126,50,35,23,155,151,28,4,250,178,219,
6,101,23,111,25,114,90,40,4,43,57,231,63,37,254,168,142,57,190,82,32,225,36,189,11,210,21,99,97,182,43,86,219,146,171,191,11,153,182,243,
184,151,93,198,134,131,173,40,88,201,251,100,155,217,231,1,226,229,238,100,187,212,80,194,134,235,50,158,21,146,6,224,72,172,5,87,181,46,169,116,
63,224,187,206,244,232,9,22,110,11,230,236,230,155,209,176,1,206,187,134,19,93,94,85,71,210,240,210,51,196,117,13,23,114,43,109,1,82,97,189,
85,249,45,219,80,219,46,49,59,148,4,240,27,100,128,41,143,193,16,214,47,116,197,165,57,10,134,232,215,203,164,252,171,226,164,18,193,7,69,196,
234,144,247,6,19,95,137,80,145,162,71,171,248,225,194,180,74,86,213,237,74,74,230,84,134,16,137,242,146,31,62,146,234,77,55,248,2,28,190,146,
238,110,219,100,102,107,171,188,238,109,18,39,211,115,57,197,30,150,175,55,52,12,57,213,26,217,206,42,94,242,217,62,22,41,81,243,129,210,143,192,
87,7,176,70,191,182,32,188,164,15,122,89,219,149,155,127,248,13,239,100,110,88,100,150,74,149,211,79,47,9,93,100,152,189,70,167,20,201,0,62,
54,106,39,92,120,226,182,109,79,213,90,166,70,20,139,22,143,238,160,81,238,129,164,44,158,150,16,238,177,97,57,58,85,245,27,89,182,13,245,29,
229,208,16,30,119,25,195,164,155,135,107,52,16,166,133,46,232,6,2,55,191,120,224,36,207,166,202,230,187,239,198,206,28,218,67,47,218,131,176,235,
174,23,163,211,4,16,121,235,206,81,205,146,240,190,200,86,217,73,151,197,51,71,227,249,98,11,86,139,12,31,13,197,13,110,145,206,30,126,149,179,
198,68,30,65,206,103,117,233,170,174,140,201,143,168,220,172,138,222,153,54,27,186,45,131,74,116,244,208,76,90,56,90,116,110,131,43,141,26,65,194,
137,204,89,202,120,172,26,15,149,144,175,90,43,1,247,97,10,186,55,90,57,168,240,226,216,53,13,87,52,138,15,101,129,67,10,54,236,192,94,231,
11,159,119,42,176,7,34,43,141,151,208,255,224,27,167,170,108,19,174,150,240,89,213,109,131,127,3,133,243,124,225,243,134,55,90,212,200,7,6,89,
232,194,88,90,195,167,228,122,39,166,87,71,28,105,175,243,117,179,7,179,99,231,69,44,76,92,181,185,26,45,2,166,87,145,118,190,83,87,32,9,
208,152,29,187,2,65,79,159,160,132,150,134,232,43,185,206,117,246,91,151,77,103,199,59,120,50,242,55,159,158,187,2,208,129,227,240,169,190,118,53,
190,16,153,88,224,250,8,133,53,125,51,19,74,47,10,205,157,157,0,92,202,84,245,86,124,223,177,220,102,91,179,229,158,70,94,145,146,230,204,97,
0,30,183,80,212,177,250,27,131,59,237,209,16,239,87,253,81,3,50,231,158,171,45,147,224,117,126,238,185,33,204,34,160,65,209,49,103,67,92,239,
239,34,237,150,186,51,17,45,228,53,203,47,172,233,122,222,1,229,117,219,100,241,230,220,59,181,245,119,104,249,105,115,25,204,251,88,183,186,159,107,
190,243,117,127,84,219,139,178,16,25,111,170,68,135,25,84,197,36,217,118,43,147,181,11,178,88,142,34,157,212,199,176,31,9,164,61,197,161,82,81,
214,208,55,160,69,159,84,170,237,198,113,246,65,66,222,129,175,33,168,33,4,220,235,158,22,152,166,192,220,205,110,187,245,117,23,38,187,7,10,22,
120,12,135,159,215,216,242,155,145,143,27,7,191,69,163,83,239,118,149,141,103,247,173,244,238,116,30,111,221,91,189,100,108,234,246,73,119,161,185,186,
240,163,90,19,44,150,225,198,20,22,109,40,98,244,141,18,201,83,184,65,197,247,231,215,150,77,124,248,36,121,30,67,103,165,173,94,26,204,108,14,
184,93,191,130,55,222,120,143,31,85,55,223,192,97,139,10,210,233,66,195,171,206,173,138,0,155,163,95,219,185,142,187,139,149,196,173,82,21,165,241,
223,182,128,222,234,163,173,219,169,78,198,190,171,77,111,150,205,97,58,12,38,35,237,150,192,158,192,96,6,126,194,103,87,81,69,230,138,110,170,125,
105,240,57,188,179,126,162,169,198,207,221,38,109,137,28,165,140,174,93,8,221,162,123,251,250,93,157,91,138,196,188,245,196,66,200,85,111,23,79,170,
248,231,71,218,28,115,247,175,186,84,110,134,206,0,23,239,240,80,33,85,195,224,176,185,220,114,133,11,85,184,184,67,239,150,249,179,71,146,28,243,
46,200,140,102,92,60,138,4,120,26,157,229,211,89,187,72,105,155,216,105,183,7,30,6,208,195,193,172,252,208,217,100,46,221,219,5,206,103,213,142,
155,127,88,138,146,45,76,220,113,219,150,203,106,52,109,87,119,4,113,220,124,186,195,109,105,135,182,183,178,96,62,171,133,27,200,156,75,221,53,100,
58,214,86,48,119,204,175,89,201,234,112,173,41,95,19,69,43,79,189,57,210,22,22,17,73,14,179,127,83,220,5,47,255,210,99,242,215,119,26,95,
7,162,119,127,25,21,178,222,181,19,223,238,192,41,108,24,118,106,11,192,107,45,60,169,11,191,11,109,169,121,52,169,120,235,191,201,234,118,130,109,
202,151,238,51,225,75,196,248,20,225,181,78,97,85,31,18,13,27,195,106,41,91,60,242,177,53,88,210,2,94,37,85,141,192,123,87,143,94,254,37,
65,79,31,46,77,221,180,75,151,29,199,113,4,53,239,168,107,92,153,150,248,16,206,185,96,95,254,58,4,62,138,81,88,93,176,167,41,220,89,26,
182,130,120,84,165,6,155,188,71,146,87,252,31,16,95,235,47,2,195,229,79,83,225,140,247,134,247,155,2,202,25,116,158,111,144,108,19,131,5,127,
157,175,91,76,227,30,191,155,125,191,251,118,250,40,11,248,240,243,88,155,84,195,9,146,56,241,58,95,55,233,118,35,30,168,68,127,148,74,71,2,
176,108,107,112,245,214,69,152,173,1,32,174,254,120,167,191,190,128,251,189,93,224,196,193,16,87,113,129,38,237,103,244,76,196,165,42,85,207,207,93,
150,196,215,122,25,112,191,225,198,135,117,175,218,193,164,158,237,172,175,4,35,253,220,55,172,107,73,17,53,100,48,253,90,48,144,143,14,208,129,109,
33,85,162,130,171,40,91,252,133,133,170,90,15,145,205,120,3,253,229,107,193,1,62,58,64,39,134,215,16,174,207,255,215,62,66,59,103,98,35,131,
115,124,123,216,232,20,192,201,49,208,108,56,161,6,208,232,215,27,118,159,29,137,170,102,243,191,215,9,7,236,105,74,184,76,184,112,190,203,111,148,
77,248,25,246,176,152,194,13,148,4,126,247,90,21,249,58,97,128,61,178,181,112,104,154,119,87,51,77,255,53,203,118,54,121,196,148,196,205,222,155,
243,169,184,88,34,95,167,12,60,30,9,97,90,222,201,71,145,121,182,159,177,143,86,154,211,4,210,139,0,147,143,86,69,134,232,130,20,243,243,200,
4,85,71,130,55,185,98,34,157,93,91,244,135,225,80,190,174,93,32,124,235,176,83,168,65,0,95,39,110,65,145,130,183,171,72,89,39,134,135,41,
167,164,181,148,76,54,132,43,235,18,32,226,53,202,90,250,90,186,5,2,157,98,59,183,146,213,115,119,204,225,116,40,111,218,167,67,228,173,170,120,
231,102,140,20,238,40,225,199,194,13,194,179,209,124,28,209,130,113,184,226,70,220,188,218,85,179,130,242,97,248,115,92,157,209,154,0,237,95,167,142,
180,89,108,239,185,141,191,162,160,217,171,96,116,244,62,223,243,118,54,83,210,179,141,21,8,124,157,126,131,118,163,189,26,132,25,226,100,58,90,221,
162,109,171,244,222,164,68,151,238,134,155,5,244,58,93,248,129,103,132,203,214,119,219,168,93,52,43,160,153,217,186,112,109,245,230,124,48,118,29,241,
122,185,66,100,217,65,48,187,196,236,87,194,165,246,163,110,11,148,105,215,205,139,247,34,199,248,187,145,28,3,55,181,225,229,122,61,13,134,122,245,
173,237,214,240,182,142,223,125,185,27,112,19,240,244,49,254,229,103,112,113,41,77,75,202,193,50,15,90,203,118,48,28,229,83,63,221,95,177,74,30,
184,242,91,8,242,152,118,153,205,203,79,98,231,154,75,93,221,48,133,236,118,19,177,74,95,235,212,229,249,55,77,242,21,138,254,146,185,227,66,98,
97,107,112,117,233,3,208,133,234,4,49,95,231,146,170,145,229,182,120,143,40,103,101,95,225,75,131,167,157,201,176,206,82,93,40,197,98,86,122,241,
117,250,17,199,212,227,226,222,203,55,206,244,88,184,184,114,201,36,162,205,31,243,139,116,211,107,68,244,38,112,216,112,95,216,83,127,84,95,200,55,
101,99,9,19,99,37,180,214,121,46,146,5,226,235,92,12,136,251,193,43,121,41,195,89,110,105,255,58,139,58,181,237,234,231,180,23,117,42,83,35,
1,212,235,245,117,139,83,227,193,57,45,211,208,146,151,118,117,126,165,251,250,117,25,171,49,212,104,202,241,122,157,55,224,118,139,241,23,235,94,227,
160,109,191,178,83,131,107,24,30,180,163,93,181,22,238,151,155,213,36,26,94,231,121,195,186,223,134,205,113,216,136,233,34,131,170,160,118,118,166,247,
171,22,117,254,5,75,150,26,241,58,95,47,22,189,245,49,2,16,93,223,245,62,231,247,154,241,86,212,108,46,248,26,54,26,70,91,95,175,117,231,
122,198,61,245,88,23,229,66,183,177,201,197,185,73,236,209,248,204,197,209,145,169,233,121,108,109,0,104,175,215,235,133,117,220,8,182,9,193,69,87,
196,107,156,70,121,67,150,177,162,36,14,132,110,223,105,34,207,243,47,47,224,227,200,162,92,247,17,122,139,188,57,149,13,125,157,115,138,131,137,171,
97,14,1,55,188,94,175,3,248,56,202,203,232,249,147,239,156,246,95,145,237,198,37,186,24,116,130,70,233,66,233,201,203,242,245,58,217,221,149,42,
1,187,90,111,79,5,243,218,222,43,87,137,154,182,103,141,143,53,117,158,175,19,120,220,50,230,191,89,53,210,122,35,174,92,250,252,204,53,165,97,
31,140,193,255,98,182,0,163,240,117,226,14,124,222,72,48,199,151,44,74,95,5,137,249,32,23,77,109,241,12,71,124,66,17,69,62,33,240,227,196,
33,220,110,36,16,20,166,9,210,115,24,158,170,104,143,67,219,192,107,211,37,120,195,22,213,222,226,117,226,0,142,28,159,67,54,174,209,50,186,69,
84,155,44,248,150,65,214,155,144,200,50,29,39,197,175,83,7,112,28,36,200,39,9,11,59,67,234,98,195,81,120,118,182,97,156,45,233,60,225,25,
93,36,29,69,46,90,11,95,192,243,70,2,199,19,173,106,96,251,66,97,246,162,179,69,78,207,164,145,44,13,130,111,213,121,8,158,39,94,245,252,
246,236,224,157,70,182,166,88,19,100,85,82,138,7,56,202,139,160,157,217,139,42,102,247,60,241,18,142,27,0,30,207,180,185,101,244,236,75,93,212,
238,107,58,9,39,193,66,209,166,131,167,162,244,210,89,3,252,113,234,16,159,55,0,188,61,163,45,167,8,179,106,132,137,205,245,8,244,149,27,181,
106,154,47,186,37,224,230,121,101,159,170,211,95,194,243,86,125,42,8,64,143,141,157,173,110,26,128,50,48,237,154,137,210,42,228,86,24,186,202,108,
183,137,170,56,23,95,194,243,230,0,249,108,13,180,31,149,246,120,59,45,20,18,168,81,51,10,81,132,95,20,82,175,106,141,7,65,231,185,94,224,
227,168,62,15,213,102,248,40,88,113,66,230,105,34,110,5,75,182,176,71,8,144,38,122,225,128,73,148,146,240,58,245,146,63,14,128,134,231,180,97,
229,1,89,86,114,109,66,34,121,180,89,83,241,217,13,91,136,139,63,151,132,215,233,47,124,29,7,64,242,201,205,159,223,251,126,154,243,16,179,184,
196,43,240,175,107,114,36,8,252,90,235,16,62,13,32,241,121,92,130,109,177,233,182,193,129,209,116,137,170,67,148,249,237,124,18,168,59,4,124,157,
126,0,159,129,181,61,107,88,134,22,5,127,145,102,193,179,181,118,219,137,129,238,219,85,179,229,159,220,82,214,215,106,102,62,242,124,200,59,154,211,
227,172,155,175,217,72,162,130,98,180,219,109,134,230,36,222,77,196,7,60,95,254,209,197,224,71,157,238,33,14,49,49,200,27,26,94,15,249,176,134,
182,164,220,169,209,102,40,196,239,159,167,159,210,11,126,11,236,252,137,121,10,228,61,180,91,14,97,220,48,147,40,63,188,74,46,148,90,255,58,221,
160,123,158,63,202,4,99,219,59,70,157,199,130,109,232,67,122,30,92,226,106,121,177,115,140,130,23,115,81,157,203,95,194,113,84,45,226,225,83,99,
211,184,154,167,75,103,94,222,237,18,62,188,182,179,226,228,86,125,94,69,196,230,21,239,119,94,58,193,191,45,49,13,99,220,237,182,68,236,158,9,
77,46,240,93,89,20,68,127,189,214,1,220,111,6,46,10,120,186,246,228,110,47,127,117,127,52,213,70,54,159,100,232,162,129,16,35,12,253,58,207,
67,248,130,223,143,122,35,207,97,93,209,79,70,191,114,4,220,183,241,131,143,84,13,217,154,42,163,118,255,58,207,3,56,133,143,163,60,109,62,123,
40,78,241,6,201,35,121,74,117,68,116,23,222,12,125,150,239,112,35,191,233,90,231,75,176,155,183,78,12,207,164,144,41,91,243,162,173,66,163,27,
177,87,2,179,117,62,34,176,72,14,72,37,223,245,249,122,157,192,253,22,112,45,25,235,127,112,35,43,13,222,28,104,181,180,55,109,54,124,27,162,
213,161,23,83,123,190,254,114,130,47,32,78,206,220,181,143,170,218,87,55,250,162,188,171,152,76,91,124,172,58,34,212,253,220,210,21,192,1,156,175,
117,66,39,112,187,37,227,128,28,9,170,180,105,244,196,56,188,218,62,72,197,100,153,72,245,150,246,157,235,199,75,56,14,43,49,138,103,163,213,98,
96,111,34,34,55,101,63,222,205,89,213,76,93,201,51,29,12,175,243,245,69,28,192,205,210,106,45,199,125,110,238,124,127,68,39,72,87,144,160,10,
178,108,115,194,11,179,255,245,122,221,128,227,214,111,47,226,134,46,206,18,219,152,101,63,255,218,57,43,127,89,6,239,218,69,84,69,110,183,190,203,
8,148,6,32,234,206,59,128,30,110,161,187,223,195,187,48,113,60,61,41,225,60,113,2,47,48,66,183,64,139,103,130,113,205,49,52,44,44,175,246,
172,63,35,247,6,8,231,137,47,192,144,161,91,188,130,16,49,239,241,47,226,199,75,175,177,81,118,225,155,157,83,252,201,185,240,37,28,204,231,71,
141,47,109,250,32,46,38,101,244,11,213,7,77,116,154,62,82,157,16,158,11,47,224,6,28,183,221,204,216,158,150,201,199,200,163,85,150,23,179,99,
113,31,154,131,234,115,209,14,158,47,156,196,23,112,187,111,70,83,39,96,113,100,96,54,7,109,119,139,68,235,169,17,42,250,236,159,26,144,231,151,
14,226,0,62,111,59,219,58,158,201,186,179,180,69,212,165,249,95,133,19,206,238,15,48,62,37,4,129,245,33,95,47,25,106,252,58,32,34,64,135,
194,172,86,150,236,53,94,44,11,85,126,243,93,105,205,138,151,117,230,103,134,243,75,95,148,129,183,91,46,30,138,31,207,84,149,220,232,12,121,187,
130,217,204,209,145,173,3,160,32,216,23,11,181,18,131,216,0,175,147,7,253,136,61,92,165,158,227,27,150,244,1,220,146,208,233,87,38,171,119,19,
177,186,96,110,117,70,172,14,217,157,32,253,245,165,3,184,145,184,119,67,18,232,217,113,13,109,58,69,101,136,185,9,101,181,93,151,24,236,103,212,
209,151,1,203,121,250,73,63,133,251,45,138,48,32,132,207,246,143,229,39,221,212,34,156,230,102,176,78,78,191,28,57,112,136,204,146,49,192,243,252,
210,73,157,194,253,22,36,89,35,19,193,141,187,69,240,59,147,232,178,253,135,155,24,198,169,96,113,92,90,36,47,216,237,235,203,15,226,4,238,247,
87,227,201,81,2,238,46,32,31,42,145,17,186,143,85,242,247,92,195,209,87,26,158,60,121,223,156,167,159,196,23,244,188,199,224,95,148,248,244,193,
209,108,87,126,10,114,211,18,47,199,67,45,208,10,104,216,216,184,136,243,203,95,68,0,147,219,154,57,207,207,206,28,240,72,219,242,126,175,75,180,
222,210,142,17,176,114,183,0,23,113,190,252,5,36,244,192,122,245,207,73,159,73,255,153,221,54,175,26,213,149,35,109,250,244,167,69,116,6,142,65,
222,208,249,122,125,1,7,112,59,66,138,67,0,252,172,201,145,207,42,10,7,13,212,101,224,137,139,25,104,194,174,137,10,80,175,83,55,226,144,223,
110,155,87,153,239,183,170,40,109,167,120,92,60,101,231,57,204,97,144,58,141,77,0,242,181,206,3,248,188,237,122,62,201,8,64,153,92,243,80,4,
73,130,89,117,12,211,181,134,176,35,158,230,244,68,137,158,231,235,92,180,251,93,206,33,90,123,20,105,30,43,124,198,226,187,28,97,64,153,236,31,
175,148,204,170,1,83,87,41,19,199,63,191,214,9,189,192,219,205,73,43,40,61,16,68,175,125,99,73,116,145,61,195,160,138,46,93,8,149,186,20,
27,119,234,123,190,214,9,63,129,251,17,247,149,239,70,156,89,80,246,36,175,37,143,133,105,201,210,23,124,59,239,133,103,209,240,164,63,207,215,41,
156,140,232,196,91,21,70,170,124,214,183,117,183,74,72,176,210,84,173,125,103,119,106,183,107,122,50,64,231,121,46,224,101,186,221,90,142,226,41,147,
219,231,103,9,103,194,190,12,250,75,121,157,177,180,70,169,61,11,135,173,82,208,194,252,245,181,110,196,75,184,125,248,54,54,33,9,143,253,203,75,
243,71,236,132,46,149,111,237,140,167,189,152,163,99,24,215,122,157,49,57,47,225,118,243,152,153,122,107,11,15,103,49,5,186,72,216,150,147,39,221,
67,48,217,235,112,150,147,64,65,231,121,158,192,9,255,56,108,43,26,173,56,208,143,102,88,71,5,152,77,160,106,60,143,87,7,112,159,104,8,253,
92,95,47,241,0,238,7,182,213,72,195,95,207,11,237,124,202,97,187,128,80,222,33,139,67,140,25,116,175,243,245,117,102,99,130,133,251,193,75,94,
72,2,252,236,212,153,156,29,124,113,237,213,245,115,15,153,72,247,95,175,51,230,244,118,33,201,171,236,110,18,160,201,217,220,46,241,131,213,212,29,
33,55,105,39,133,35,175,215,18,22,177,128,151,240,113,43,43,146,77,73,223,0,86,211,167,175,125,84,223,205,123,124,252,250,181,94,55,225,69,220,
129,23,240,113,219,230,58,101,157,31,9,192,47,57,37,211,156,71,163,171,238,176,209,60,95,250,2,14,242,75,58,128,143,143,16,73,148,133,142,64,
112,39,24,163,152,34,137,52,14,127,111,223,173,152,195,101,72,2,252,75,39,113,7,191,128,67,186,221,64,210,16,22,102,76,193,232,67,37,119,218,
82,230,93,25,29,111,162,17,232,192,84,28,240,87,142,191,164,213,28,146,8,104,152,61,200,236,89,200,45,50,54,25,114,156,11,155,108,11,86,234,
176,88,47,196,141,190,180,123,57,197,248,150,140,32,216,163,47,197,172,144,240,234,35,60,228,208,187,125,113,73,100,178,152,240,34,110,138,166,122,201,
228,66,10,224,162,130,81,209,161,118,27,137,129,42,117,80,213,222,158,121,98,231,251,69,228,93,184,223,105,185,116,75,103,44,216,231,81,243,115,185,
134,171,67,220,149,19,167,108,9,147,191,254,210,73,189,136,67,56,128,219,141,22,239,55,19,33,50,40,88,36,225,150,250,224,16,218,84,219,223,252,
90,37,132,205,100,53,187,162,251,151,22,117,146,167,244,133,44,25,1,113,61,230,248,247,71,158,165,6,51,184,181,103,240,110,100,27,29,9,75,157,
181,133,31,242,151,86,116,148,11,159,248,143,148,65,135,226,58,120,244,207,71,106,170,14,225,32,77,180,226,90,168,10,7,209,161,73,138,184,101,109,
227,6,241,60,215,34,151,116,130,247,123,43,43,74,124,198,208,95,131,192,83,70,156,22,176,80,165,91,190,147,118,102,247,95,70,246,185,8,184,214,
121,226,37,29,244,67,184,61,12,56,202,192,49,241,139,66,80,132,65,81,203,225,139,150,179,73,11,156,165,219,227,245,250,186,193,115,9,73,31,119,
89,222,175,160,142,136,99,248,52,181,1,160,142,216,58,121,211,231,25,235,37,124,33,152,74,181,144,69,174,215,90,192,9,44,216,151,252,126,123,73,
32,239,224,131,2,240,131,128,158,253,119,21,174,208,149,198,143,235,144,109,101,187,37,167,130,252,244,21,157,134,136,19,120,124,160,244,28,47,242,35,
165,239,79,166,192,154,217,109,227,224,98,247,252,142,136,156,108,247,254,162,232,210,129,215,121,30,194,157,140,79,217,77,91,203,230,245,198,15,62,84,
86,87,233,172,114,143,248,112,187,12,29,101,88,20,234,97,99,48,113,129,175,83,135,240,130,14,232,0,62,238,229,157,146,20,49,18,55,124,54,121,
105,55,246,18,187,53,18,28,6,69,216,161,66,138,22,5,127,173,147,124,9,7,206,3,184,1,31,119,43,15,181,109,4,161,207,131,211,138,84,101,
247,153,77,108,86,242,17,121,64,221,116,27,128,173,215,185,232,47,224,38,190,128,227,3,148,103,201,161,110,47,10,120,138,200,218,66,155,46,27,178,
21,91,26,245,88,10,128,106,230,179,167,149,47,185,80,159,130,143,214,132,171,16,86,182,11,19,129,0,165,23,171,200,229,149,66,200,76,58,176,189,
188,36,224,245,90,31,112,39,150,112,130,55,64,31,140,54,124,108,158,87,82,32,180,207,28,235,246,49,102,177,74,41,1,75,150,80,128,114,114,78,
174,83,56,115,125,218,253,94,251,146,7,170,49,45,9,124,66,138,124,224,204,115,206,5,211,71,29,116,13,178,134,41,31,97,132,251,121,186,116,2,
47,248,1,28,194,253,22,154,242,237,164,204,48,91,252,44,247,226,50,202,206,124,62,207,39,79,63,230,209,135,228,60,117,39,28,103,110,46,224,118,
175,70,108,135,1,7,133,58,138,89,20,178,146,146,165,140,45,99,182,149,125,0,70,123,32,248,121,158,167,184,160,69,46,248,41,220,30,117,51,177,
49,162,35,61,6,158,234,46,162,153,238,150,250,255,94,228,243,210,72,46,10,231,235,107,17,47,241,134,211,179,33,23,24,221,6,175,237,172,140,132,
14,60,135,154,207,202,66,46,237,43,86,184,109,158,32,200,245,250,225,210,73,44,96,137,39,206,21,78,171,183,88,140,78,137,52,235,14,200,4,101,
188,121,137,61,110,27,192,96,228,33,36,14,102,243,53,156,175,243,132,2,28,90,192,146,94,226,13,235,86,215,10,142,142,54,8,65,182,8,224,120,
13,225,233,210,237,158,209,202,121,2,235,188,125,232,245,181,110,247,245,122,157,244,21,110,28,217,37,211,79,232,4,111,178,77,73,98,250,118,228,45,
47,224,120,81,169,121,29,82,178,242,5,191,223,207,215,217,205,245,22,112,106,45,224,5,220,165,147,250,248,232,156,229,152,52,48,210,146,158,100,47,
232,194,197,158,46,64,33,98,198,168,30,71,58,81,219,10,53,126,51,32,26,218,175,126,142,246,250,201,238,238,194,254,252,207,196,223,30,119,249,171,
125,207,98,252,51,44,80,85,165,83,96,40,140,119,10,185,199,215,47,85,110,56,136,23,16,71,193,43,156,93,42,224,156,228,144,172,58,231,167,84,
148,34,222,248,228,112,185,185,52,4,16,176,78,225,48,8,126,230,186,137,19,109,197,201,119,84,1,143,21,48,68,47,107,99,7,160,60,136,219,22,
59,179,9,235,132,3,231,9,31,118,55,30,83,79,228,210,127,38,66,22,242,18,110,115,230,136,208,35,128,182,174,151,176,156,116,184,33,243,232,206,
82,15,175,196,224,243,198,29,207,239,91,61,148,99,103,42,246,216,54,166,45,83,231,213,197,105,173,188,105,92,244,64,50,114,252,193,79,208,124,181,
20,251,249,89,194,117,89,122,106,137,151,150,5,114,81,43,198,199,9,198,161,25,255,123,63,34,83,217,186,144,238,7,68,145,7,237,35,52,6,83,
131,12,242,34,93,144,228,167,78,240,158,225,148,78,112,73,58,24,16,13,135,182,43,19,251,162,99,89,33,136,38,179,20,106,168,90,14,5,48,232,
58,232,103,164,88,249,34,226,91,248,39,70,199,47,216,22,105,214,248,132,29,153,120,218,65,43,63,132,0,24,229,56,161,15,1,135,249,233,209,88,
52,115,45,218,146,244,153,163,178,68,36,2,44,163,129,252,31,43,23,17,91,139,71,59,62,249,180,87,242,229,94,77,133,94,194,13,190,128,19,210,
81,173,91,105,221,78,179,140,57,178,2,112,59,92,135,17,102,160,85,166,181,161,130,56,179,22,163,107,166,195,151,228,245,114,151,252,126,176,227,224,
250,22,104,181,50,13,223,14,233,56,8,220,176,44,206,146,36,90,108,78,243,58,215,9,220,197,122,5,107,213,29,16,168,76,222,91,113,168,49,205,
113,243,5,220,22,14,3,236,14,29,137,156,201,151,120,152,3,126,190,86,54,246,166,67,39,221,97,117,62,156,31,71,5,198,249,197,205,43,20,39,
60,194,76,221,206,122,84,125,28,49,69,244,174,195,156,43,198,95,162,227,92,224,2,78,97,81,177,248,187,165,47,17,168,63,117,68,156,253,149,8,
208,225,58,12,136,214,174,56,142,120,103,219,49,251,60,93,208,130,92,88,160,35,131,254,62,223,186,199,187,20,159,34,166,6,158,134,31,180,19,0,
14,211,242,122,71,194,97,84,251,220,211,151,47,228,141,184,132,23,120,11,111,248,131,188,86,203,184,139,179,180,112,56,182,221,62,146,16,142,227,128,
184,78,64,56,14,63,163,185,230,170,6,234,177,121,117,23,95,196,253,24,128,119,241,22,74,235,126,128,47,226,228,177,46,90,204,227,16,192,117,134,
111,122,141,233,46,173,236,72,29,243,67,29,86,61,214,185,169,175,218,72,21,121,18,55,28,175,193,115,141,112,31,150,172,206,87,157,252,114,248,153,
71,180,156,116,56,110,216,134,211,73,53,102,20,141,170,44,64,42,186,35,226,210,72,78,48,172,85,182,111,194,233,180,254,160,69,247,138,155,117,79,
39,98,182,10,101,251,218,101,14,128,227,28,165,221,53,155,43,49,7,140,76,123,31,17,75,88,240,143,67,153,167,43,121,231,161,205,138,4,212,202,
103,154,199,106,121,14,141,3,48,241,116,195,9,165,19,213,39,195,146,116,248,224,77,71,94,100,195,33,113,156,171,71,244,109,101,199,85,56,250,174,
11,255,37,95,24,183,112,124,208,129,170,150,108,191,71,80,164,177,37,203,113,142,29,39,118,57,101,40,33,205,173,90,196,189,160,149,57,6,79,233,
227,150,167,89,53,1,27,50,95,11,7,185,178,153,3,104,103,57,199,119,127,74,159,170,187,126,254,37,46,174,160,247,100,194,105,26,220,45,70,75,
178,152,178,188,96,196,8,112,249,83,255,84,98,253,39,226,31,132,5,173,240,245,10,198,222,81,190,180,72,239,238,242,241,172,88,34,182,170,89,248,
36,245,248,65,248,217,196,254,98,64,156,128,180,156,196,209,48,111,208,150,44,231,210,26,225,98,146,178,146,208,11,90,52,83,139,59,229,100,88,81,
149,72,59,145,178,88,165,209,177,1,74,61,88,26,142,56,97,213,249,136,60,218,66,36,180,100,36,141,71,33,208,233,46,112,166,56,238,22,72,252,
203,15,2,95,186,169,108,51,195,114,42,125,207,89,15,156,139,7,158,40,103,128,146,92,187,167,168,46,80,186,146,29,240,131,55,67,184,99,107,219,
12,84,99,175,205,5,96,43,56,202,51,173,239,224,95,154,67,16,87,247,227,139,225,205,59,30,174,12,255,88,32,75,172,31,99,119,247,193,198,251,
137,171,80,86,32,95,62,141,115,166,87,184,245,3,87,82,93,143,111,70,235,168,72,239,90,86,108,239,51,224,77,150,209,109,10,166,32,134,219,54,
59,39,142,164,112,179,99,115,67,241,115,207,209,35,0,78,224,78,199,123,7,50,13,41,117,218,189,228,221,152,96,96,196,109,63,77,103,82,151,98,
124,92,27,152,219,165,195,217,69,156,192,226,84,237,27,88,176,206,159,134,226,173,91,168,44,192,237,226,123,202,139,160,10,21,76,110,206,99,89,21,
177,74,179,156,252,165,93,42,173,206,56,46,164,213,218,108,180,211,12,32,14,90,132,54,117,111,140,223,190,54,214,148,237,48,171,142,213,182,82,248,
250,46,73,217,162,81,227,251,44,21,165,136,81,49,201,126,217,220,212,57,38,1,48,76,118,23,232,247,193,48,43,191,166,225,12,194,90,50,157,40,
86,130,103,186,216,164,162,77,6,202,107,232,70,87,152,213,200,247,41,185,207,112,14,66,94,220,248,115,124,179,153,160,14,55,140,118,140,141,255,188,
237,93,152,126,228,149,68,213,248,74,104,210,218,233,137,105,180,22,9,204,173,123,120,166,195,125,148,231,78,58,238,28,84,2,207,92,116,22,58,234,
204,234,76,143,86,21,18,203,245,125,208,183,109,125,241,86,61,176,154,251,214,24,236,246,183,105,151,203,238,109,210,94,246,113,15,4,103,239,102,22,
194,44,219,61,225,188,189,204,60,238,167,155,141,147,236,106,59,216,208,87,118,197,104,203,128,124,243,207,220,96,126,147,31,109,145,123,99,218,42,38,
153,13,62,24,177,101,137,216,105,74,92,234,86,71,114,50,34,242,105,15,22,219,82,79,44,14,112,70,236,241,79,128,94,146,68,14,9,23,4,218,
153,154,1,129,118,35,190,88,132,40,70,57,49,208,208,91,84,182,61,123,196,18,238,112,58,110,93,161,196,181,247,115,118,229,228,46,208,189,226,218,
117,0,124,89,29,14,1,244,243,14,137,223,146,172,25,81,81,6,205,248,104,234,164,21,183,91,59,238,172,178,73,38,238,120,25,104,124,16,125,34,
104,183,158,193,137,242,42,144,92,183,209,82,32,163,188,172,248,51,72,186,37,253,183,132,92,200,48,166,227,153,122,212,67,163,15,55,133,215,167,104,
247,246,143,152,190,174,49,31,86,4,172,148,36,170,13,110,88,40,73,102,121,119,50,33,191,114,91,98,7,232,81,135,171,6,180,210,142,29,3,253,
168,42,112,219,111,20,23,116,220,148,36,147,89,62,168,231,107,152,153,198,33,100,165,251,154,116,59,109,105,230,48,222,41,52,11,180,236,6,15,219,
167,90,235,152,191,149,250,51,48,224,110,226,113,117,226,39,104,98,182,248,100,183,136,72,234,7,179,215,2,219,186,49,231,56,212,165,213,26,146,139,
229,123,172,169,62,202,219,158,88,176,67,219,116,76,149,99,192,144,144,12,163,65,88,177,123,226,7,142,20,86,77,111,196,176,197,174,234,125,183,187,
172,154,15,251,40,142,206,55,241,174,15,219,188,243,214,138,177,202,17,249,232,73,197,201,64,42,82,34,171,150,245,117,156,6,171,138,77,52,9,97,
124,238,10,219,128,219,54,228,201,202,155,210,255,218,167,129,186,184,134,69,213,204,145,64,122,194,63,202,118,30,130,7,185,171,117,77,163,127,95,183,
9,177,178,85,176,228,186,212,3,215,205,30,9,100,66,78,70,239,248,65,112,242,104,234,127,211,255,86,53,17,43,66,81,40,22,173,118,67,53,75,
40,206,8,99,233,36,169,85,150,98,34,238,54,14,59,74,90,45,13,46,5,17,198,185,235,219,54,179,52,223,25,151,51,84,61,71,86,240,142,202,
123,53,74,193,163,81,233,181,205,48,64,247,234,239,22,238,79,59,78,167,74,102,73,113,69,204,147,148,133,183,184,121,155,198,30,101,87,180,120,85,
2,144,41,22,75,135,161,228,12,215,91,48,82,22,165,126,113,196,199,120,183,213,231,142,136,48,29,33,27,215,238,235,38,207,131,28,223,120,117,64,
155,109,58,119,195,160,72,187,118,38,176,35,237,214,12,182,245,228,110,150,37,146,176,116,210,228,104,188,112,49,0,157,86,69,195,107,166,65,246,186,
55,118,117,133,59,254,100,39,0,223,143,50,153,143,2,253,30,69,67,89,188,157,146,108,127,129,38,170,198,138,179,35,66,168,60,218,13,52,209,110,
104,39,63,27,246,171,124,107,130,128,246,162,223,95,128,192,149,54,154,111,121,142,159,1,168,145,46,27,143,180,61,139,56,100,25,188,230,82,214,82,
182,81,3,201,239,98,38,24,147,87,125,97,25,93,200,201,169,67,148,126,150,174,215,218,30,230,33,44,13,205,24,191,172,107,227,139,141,78,214,154,
174,163,113,10,141,46,81,81,235,176,96,148,244,183,232,207,34,15,208,152,1,52,170,119,154,141,86,150,111,102,73,20,113,17,203,238,100,163,89,107,
123,252,76,46,96,52,90,229,251,229,226,79,206,236,71,163,189,133,58,135,187,120,67,213,239,93,170,60,160,177,139,52,233,176,104,121,154,56,27,241,
170,254,215,97,57,79,202,170,39,232,244,117,202,86,92,71,14,27,85,24,35,142,42,46,37,242,205,5,21,16,183,5,130,69,90,138,136,202,179,166,
29,217,15,51,36,85,99,245,113,105,70,149,243,96,222,166,108,214,96,232,38,181,187,14,39,114,156,90,3,117,84,104,195,97,116,174,168,200,123,13,
48,242,214,75,91,60,162,110,30,64,98,48,197,209,247,22,4,167,237,158,21,165,21,203,167,50,19,59,177,30,245,218,143,82,17,155,104,105,11,146,
84,131,97,56,227,59,199,102,153,1,231,196,175,62,53,72,146,62,124,94,97,249,127,120,200,15,241,200,96,13,150,219,192,138,229,98,218,242,36,15,
116,45,74,210,108,38,82,254,224,121,241,145,29,125,239,68,254,6,191,165,234,139,220,81,75,148,248,163,170,78,101,147,217,56,138,172,76,163,206,40,
47,84,41,53,77,178,217,87,63,150,140,112,222,135,215,149,183,79,121,244,71,171,251,169,122,72,86,53,113,51,91,95,72,251,124,24,73,251,138,148,
37,194,128,52,206,23,143,36,137,58,47,98,122,167,4,179,66,119,71,72,42,16,75,7,161,163,112,177,151,17,38,90,16,91,114,252,51,78,166,219,
116,225,221,222,133,161,72,177,76,50,232,187,76,84,141,192,243,136,40,22,130,69,20,127,84,95,150,228,37,9,240,195,14,110,241,96,169,48,99,193,
88,26,169,58,246,78,203,51,153,123,253,199,142,54,75,154,9,131,233,144,135,126,244,158,95,25,238,26,225,138,80,113,0,1,142,8,62,114,111,22,
165,167,54,91,28,116,22,9,0,194,15,174,189,12,253,166,180,27,102,227,181,73,251,95,19,134,136,29,181,11,131,242,172,42,51,203,182,150,196,82,
207,178,115,54,254,130,188,51,41,207,68,97,119,122,170,198,151,65,183,62,142,29,181,244,248,0,41,51,51,176,205,141,187,53,118,180,250,189,71,150,
17,211,102,213,195,206,41,99,251,202,179,218,23,38,7,38,131,17,143,172,210,130,83,112,108,75,121,110,112,134,247,140,25,98,168,214,233,181,252,161,
2,68,178,98,124,151,237,250,126,240,28,13,251,140,144,202,191,171,248,123,150,221,50,170,1,192,238,6,24,127,90,72,15,60,37,100,21,29,26,35,
51,165,109,27,164,38,191,238,94,99,191,1,140,102,85,60,118,211,61,13,64,234,104,251,94,210,234,72,143,19,193,64,153,109,119,64,43,255,147,139,
235,113,86,33,182,255,222,110,210,153,192,185,117,174,123,66,198,237,30,231,169,161,218,230,28,82,112,221,70,51,171,87,58,76,237,46,16,187,244,193,
45,142,98,70,117,198,244,25,59,106,199,57,173,108,160,85,125,134,212,108,235,229,187,33,90,121,39,240,96,214,90,124,91,110,11,178,136,12,43,14,
225,145,1,33,19,146,155,13,14,34,111,31,190,11,190,21,180,225,144,107,214,105,234,132,57,98,113,30,22,7,157,91,133,24,188,130,253,239,93,186,
108,119,98,207,237,235,3,253,109,64,49,87,88,32,77,135,209,237,210,63,229,93,194,58,101,203,23,107,205,141,226,165,92,185,113,183,246,67,57,34,
190,26,174,229,212,155,60,97,7,201,101,151,92,58,12,190,117,160,138,128,129,251,19,25,203,145,22,26,0,21,245,60,40,28,86,143,146,27,203,216,
191,185,181,126,49,95,198,172,196,84,146,100,117,250,198,5,115,24,109,152,129,91,125,196,187,93,15,135,189,151,246,248,102,52,201,192,78,194,172,232,
231,102,48,240,32,143,209,3,45,1,215,194,41,173,91,204,219,102,234,111,83,39,94,58,150,197,4,25,51,46,137,183,98,228,49,187,39,239,86,100,
23,211,33,47,7,244,157,47,214,187,85,55,183,98,68,108,249,111,236,241,133,183,212,51,188,196,166,81,197,104,67,157,79,91,185,202,76,18,122,186,
140,56,36,219,140,243,60,32,108,116,84,222,62,75,220,162,206,139,91,109,39,123,13,57,231,252,48,112,135,131,52,234,240,46,20,152,73,153,96,148,
204,62,91,183,90,130,235,213,252,165,40,228,156,22,46,52,193,160,96,177,31,55,28,98,172,162,74,138,143,76,190,1,38,89,188,134,50,43,167,32,
85,241,103,196,225,73,27,206,73,179,122,57,7,99,124,235,234,127,123,13,213,255,30,221,178,69,41,66,171,209,162,99,212,0,85,16,202,59,194,132,
163,202,70,22,199,97,148,54,138,216,106,133,11,176,238,45,207,82,178,67,48,30,61,141,94,89,216,12,128,76,164,101,148,105,192,17,161,131,57,93,
201,194,170,26,149,231,77,231,13,159,134,183,125,252,167,217,209,60,248,182,215,205,69,110,12,86,183,1,119,165,205,49,25,9,6,77,234,150,46,217,
85,138,70,44,171,239,210,110,214,180,32,161,34,206,202,46,254,50,206,7,208,128,63,21,216,126,80,183,112,1,18,168,131,56,85,167,65,19,58,169,
136,56,178,235,19,97,180,24,255,101,128,201,200,88,66,177,163,143,3,184,225,184,69,64,224,186,101,77,9,230,178,168,202,84,119,44,175,178,71,225,
49,135,4,114,69,220,173,72,96,12,65,53,61,42,106,62,182,69,244,65,247,239,208,145,123,196,12,110,132,57,200,163,205,55,60,182,105,230,125,244,
108,218,119,230,157,110,31,38,26,94,70,128,39,101,71,228,134,71,31,139,199,239,210,49,91,10,88,116,237,160,66,188,49,80,183,76,54,242,27,133,
35,85,178,255,15,59,142,224,118,103,203,153,96,161,220,34,109,121,84,123,76,149,153,58,97,224,45,205,212,171,189,185,212,213,63,35,42,89,173,148,
232,198,85,227,87,111,131,132,251,249,27,140,219,93,87,233,166,87,216,65,244,101,171,51,33,34,64,103,61,77,220,82,20,15,195,17,145,156,172,143,
70,150,89,237,135,112,192,58,100,81,6,253,237,94,31,173,241,138,233,151,225,144,29,140,126,38,56,184,19,24,22,75,55,123,205,9,128,29,212,33,
213,117,102,105,84,18,116,13,90,184,148,37,225,7,219,186,152,60,12,36,253,168,227,194,178,94,177,61,67,155,168,107,113,231,198,183,40,47,65,101,
247,169,194,218,35,233,236,164,200,14,131,147,117,114,50,111,219,194,229,143,52,11,2,1,158,218,6,42,210,22,154,103,187,202,32,129,228,167,29,150,
210,129,100,87,67,184,153,14,68,46,74,205,214,169,57,212,90,0,69,199,17,189,25,11,56,58,164,181,17,55,222,226,100,176,248,148,236,5,31,235,
245,118,144,7,61,201,95,57,51,202,2,135,76,96,250,168,74,221,213,196,138,40,182,61,100,73,41,104,178,161,194,106,135,27,207,4,44,156,208,210,
166,169,186,55,208,9,124,138,150,109,50,214,54,170,26,94,56,217,234,40,129,219,131,72,19,8,75,44,9,70,143,241,211,147,182,155,124,148,76,160,
242,63,151,228,229,177,92,224,241,193,48,154,74,108,241,48,19,133,27,96,228,33,3,61,185,78,249,189,143,228,167,120,223,24,235,38,28,70,71,200,
3,86,43,171,210,42,128,36,14,147,14,211,145,81,65,28,105,126,208,204,112,200,170,174,37,209,118,43,196,116,249,182,151,235,108,154,109,46,227,85,
233,168,225,16,171,167,161,233,22,13,49,153,147,101,7,253,136,107,173,59,215,108,242,48,81,15,188,106,249,70,54,27,140,40,107,219,100,81,180,136,
245,15,224,208,97,150,26,3,234,48,102,162,62,216,255,219,148,93,205,180,43,252,55,145,25,237,178,196,160,152,226,160,29,226,65,28,86,231,192,224,
63,106,248,142,237,142,232,165,253,109,10,80,2,37,249,138,19,140,79,15,15,242,32,14,240,200,3,60,100,18,107,52,48,45,169,248,104,91,198,93,
22,224,146,118,207,83,242,80,198,108,150,161,122,6,111,55,163,41,63,110,39,0,24,188,179,11,97,198,200,38,246,77,26,59,55,39,196,102,140,130,
80,18,241,136,23,191,172,143,249,54,163,234,14,182,242,43,228,220,31,202,186,15,56,160,247,66,29,126,30,191,157,120,217,125,56,6,233,234,90,118,
32,75,79,208,85,219,131,25,212,86,86,138,35,140,192,136,72,243,102,122,67,92,124,88,243,250,184,152,185,22,53,160,5,83,49,145,182,199,143,84,
248,200,163,166,197,25,216,113,82,105,18,49,188,105,103,47,133,157,51,20,45,199,140,85,235,71,184,230,31,164,149,183,45,51,194,222,50,98,13,227,
24,213,41,219,73,81,60,109,189,83,54,1,197,128,195,112,80,20,14,154,121,215,85,211,167,63,3,53,147,60,57,232,73,100,209,236,229,153,53,237,
177,102,66,152,76,35,35,64,100,168,102,189,29,129,100,176,12,211,51,44,99,87,38,203,23,41,11,216,131,90,68,43,189,66,174,31,193,200,163,200,
16,135,151,75,45,98,254,227,236,232,169,110,175,58,43,25,10,134,55,109,22,121,55,105,184,210,164,44,191,116,127,52,25,177,76,149,93,88,128,156,
76,176,193,242,134,75,214,86,11,94,68,155,132,25,219,105,100,172,142,131,60,86,147,90,99,81,173,108,128,154,155,183,50,208,93,125,102,2,69,54,
73,148,181,233,148,153,228,145,179,129,35,144,24,151,153,14,208,242,130,73,128,188,64,155,236,11,186,3,80,166,79,50,178,73,78,70,110,145,52,25,
179,182,118,16,55,103,67,131,145,29,89,42,190,142,136,32,202,69,186,192,152,48,8,9,252,149,7,120,166,125,53,35,63,243,216,60,7,205,160,131,
248,94,78,161,116,220,224,71,177,47,16,194,141,56,54,146,157,235,155,148,199,208,252,89,196,92,148,142,99,139,180,140,206,56,94,201,15,240,20,30,
112,83,78,26,247,149,113,233,188,209,96,148,115,111,19,226,52,90,209,66,204,248,98,69,111,71,102,50,214,4,251,111,240,143,216,200,142,58,79,58,
228,202,172,47,70,54,11,92,194,178,238,130,21,167,138,37,182,36,202,236,200,134,216,35,80,244,239,177,214,181,59,166,17,230,59,89,237,181,238,108,
33,86,149,11,44,210,164,96,255,91,5,208,209,219,141,222,149,189,123,217,169,113,51,61,141,187,65,157,111,18,11,147,180,199,194,47,130,96,145,57,
42,207,67,85,67,217,190,243,55,134,153,78,35,157,25,244,140,222,121,219,228,55,217,159,71,165,214,137,56,84,121,237,80,95,71,233,3,22,36,141,
163,40,70,21,186,20,207,47,176,181,132,224,197,81,210,174,157,171,120,221,70,144,126,192,32,75,18,69,190,71,9,254,81,7,105,214,152,119,175,119,
120,29,40,197,59,36,91,231,100,200,160,71,181,68,153,212,9,70,103,94,36,3,82,192,29,203,42,177,143,105,175,184,197,152,141,74,45,143,182,172,
144,228,11,181,72,147,120,196,249,163,101,169,228,110,112,137,139,58,190,5,41,49,20,187,52,101,13,171,192,248,58,157,154,138,19,91,52,84,112,137,
148,17,198,130,89,93,50,15,80,48,58,58,16,94,76,247,226,2,89,54,150,201,105,231,81,168,147,155,113,156,189,110,130,193,114,126,154,32,132,86,
96,156,65,77,57,147,68,12,120,31,254,142,222,188,36,180,84,37,106,10,102,130,44,15,55,186,9,7,109,194,128,229,149,148,234,132,15,199,17,61,
51,211,81,51,152,66,198,173,119,92,196,81,226,8,15,86,72,222,98,244,35,0,2,29,21,32,172,184,197,148,157,215,68,216,193,240,48,92,243,213,
123,56,32,229,7,153,225,140,100,3,65,91,18,14,187,69,237,253,160,167,129,165,14,164,165,135,23,75,57,20,230,43,146,183,138,26,87,107,90,69,
207,4,50,17,67,135,142,56,143,76,56,12,22,142,157,110,229,97,73,25,229,187,123,85,73,165,69,201,121,211,46,0,5,2,21,97,250,50,68,62,
159,117,36,50,64,180,176,59,3,220,218,233,74,59,22,27,157,64,71,115,34,28,236,54,114,218,154,82,24,113,24,89,69,28,163,49,145,2,207,243,
121,59,31,113,179,77,102,180,220,240,177,101,79,46,26,219,205,51,153,38,76,138,78,198,177,228,161,174,113,37,68,192,81,215,189,200,27,242,30,38,
27,200,78,242,19,76,155,89,29,222,51,17,40,30,228,1,222,70,184,122,137,93,57,250,20,149,159,220,176,134,235,172,15,147,181,147,179,118,84,32,
102,0,254,208,219,71,92,62,238,152,61,152,47,191,42,70,208,30,159,156,60,166,203,248,152,254,155,251,71,49,24,106,115,124,142,95,112,19,236,43,
18,77,168,245,125,252,95,60,103,151,158,122,133,105,246,219,44,37,232,255,166,241,49,223,192,177,245,135,28,243,175,247,191,130,98,187,21,109,53,72,
112,32,254,184,116,11,211,117,134,71,247,173,145,104,240,189,209,91,77,122,254,21,163,72,139,204,18,127,92,229,35,163,207,102,44,228,185,62,253,175,
142,143,14,38,218,132,201,232,6,225,15,206,234,87,223,138,227,193,188,47,20,181,227,41,70,133,100,60,57,43,90,232,24,84,127,52,197,198,175,187,
192,139,57,245,166,190,217,118,170,220,26,242,220,14,249,239,200,39,163,87,203,31,65,169,228,206,68,187,5,99,82,217,52,211,186,168,255,55,196,87,
137,54,118,183,204,94,60,241,159,127,112,52,160,203,186,61,81,145,247,149,233,85,4,173,168,21,54,225,199,219,243,36,40,33,157,219,31,0,254,0,
131,59,132,209,103,253,98,43,191,166,165,50,134,87,110,230,132,104,46,92,146,159,145,239,23,6,240,143,185,71,147,239,211,170,115,89,247,54,138,222,
239,103,229,143,241,126,215,110,222,1,6,164,110,197,115,180,16,242,252,145,127,223,14,21,133,4,201,23,236,195,243,208,112,73,72,215,109,194,42,55,
247,163,37,48,204,28,35,6,63,136,227,15,63,216,141,20,35,97,83,165,249,211,214,166,124,9,199,241,71,122,103,136,6,144,39,235,21,27,149,1,
202,31,157,92,174,125,108,153,243,210,157,220,171,117,121,146,211,188,248,242,4,234,47,14,138,78,82,80,104,244,24,95,249,48,221,2,189,25,35,73,
112,218,238,97,105,162,150,118,59,233,245,214,146,122,158,17,58,27,13,188,25,191,240,199,165,47,34,147,163,211,170,115,23,204,55,103,106,116,90,107,
233,39,91,168,11,203,87,64,227,137,124,191,109,109,176,178,29,30,51,236,213,46,146,159,5,183,13,9,74,229,13,245,110,235,59,100,238,65,146,198,
87,156,207,138,86,45,211,94,240,66,95,141,71,91,227,108,205,238,18,219,69,153,30,150,184,25,3,97,25,205,8,252,81,190,230,81,5,12,111,229,
140,32,188,248,3,214,141,218,135,50,205,137,110,161,181,200,44,107,100,140,78,235,243,141,176,225,43,143,50,1,107,58,106,11,40,115,126,60,109,66,
216,116,249,154,156,0,195,236,200,201,137,251,197,177,165,73,171,74,173,105,214,195,166,19,183,138,190,28,64,132,46,116,87,142,81,123,215,232,49,57,
7,136,191,160,9,116,201,194,74,41,205,110,163,24,47,72,123,217,24,119,101,22,198,163,67,210,136,69,141,27,129,198,95,222,186,248,180,76,93,183,
246,93,56,118,55,201,228,112,69,77,134,155,89,100,53,114,18,141,104,70,30,160,254,114,109,29,179,3,66,255,58,250,117,100,210,50,2,206,51,224,
249,76,193,177,98,202,13,32,221,24,69,81,51,0,127,225,232,116,169,43,148,106,21,1,141,32,42,160,150,188,155,87,232,160,149,97,137,12,150,121,
87,84,102,96,252,203,38,88,114,251,20,164,58,104,109,187,44,111,31,9,101,99,195,4,99,185,179,151,184,179,60,128,249,40,150,233,7,234,117,229,
54,82,171,88,35,96,134,175,97,33,25,153,60,199,249,185,151,125,77,187,1,164,14,224,128,225,71,164,156,239,234,217,183,176,211,81,76,62,246,27,
193,60,217,88,26,117,203,155,49,198,191,233,199,171,106,48,191,24,124,198,104,190,3,169,186,221,56,63,33,38,39,169,165,6,30,224,17,243,115,153,
156,247,111,177,46,218,101,110,10,80,91,159,48,111,130,248,247,45,82,11,228,71,252,175,145,141,77,54,44,36,43,118,0,0,0,0,73,69,78,68,
174,66,96,130,
};

static const unsigned char SHADER_PICTURE_6[] = {
137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,4,0,0,0,0,32,8,2,0,0,0,3,156,157,241,0,0,57,58,73,68,65,
84,120,218,205,125,107,143,36,73,114,156,89,100,117,87,117,207,206,190,40,238,221,129,162,64,128,20,244,69,255,255,167,136,148,4,61,32,65,18,68,
72,16,40,72,32,119,43,171,77,31,242,17,225,30,238,145,89,189,123,2,251,230,102,106,123,122,60,35,61,34,60,204,205,31,193,235,235,229,5,120,
5,110,196,141,184,2,55,242,189,240,70,188,145,55,242,173,240,141,188,22,222,200,43,249,182,124,40,235,231,229,195,109,249,207,169,92,151,159,44,124,
43,101,249,171,175,255,234,111,111,94,190,54,249,184,145,111,5,155,124,124,74,254,223,93,177,138,189,18,55,224,70,188,23,220,168,55,226,70,188,21,
190,17,215,130,70,62,26,249,104,228,243,202,178,201,95,30,93,190,254,245,207,23,224,13,120,131,147,143,77,62,172,124,92,137,91,217,62,23,94,137,
70,62,172,124,126,253,235,15,0,95,160,247,70,69,95,98,249,186,18,111,235,128,177,126,174,255,201,183,9,87,242,90,96,228,255,77,1,240,6,124,
129,110,235,35,244,133,235,179,222,168,91,193,59,113,45,186,17,87,170,25,191,54,249,203,248,241,54,97,27,63,54,249,248,250,55,95,0,1,248,19,
226,6,221,128,55,226,125,145,76,188,21,220,168,69,254,117,125,29,153,119,41,186,110,218,219,229,95,11,222,55,213,125,253,215,63,44,242,191,39,222,
55,249,95,176,205,111,193,219,246,22,155,252,246,89,235,248,175,69,183,178,168,14,215,2,35,255,223,124,187,200,255,2,124,37,222,160,55,224,203,34,
19,171,242,223,86,229,224,74,188,23,173,50,219,207,187,76,106,249,252,86,22,29,226,235,191,253,30,235,151,254,148,248,2,188,65,95,136,55,108,42,
162,222,215,1,235,90,246,119,89,244,179,125,46,184,22,45,202,220,228,175,175,252,245,223,253,14,18,8,0,63,64,223,0,95,128,47,212,34,127,253,
125,83,248,173,232,141,155,254,11,218,207,86,190,222,10,110,69,87,226,235,191,255,253,50,248,101,21,253,8,124,129,190,89,20,181,253,254,206,125,252,
251,92,235,182,201,95,62,47,50,219,207,171,252,255,240,7,212,47,253,68,124,5,190,66,239,205,35,222,169,27,176,201,92,255,225,181,224,125,251,176,
254,149,155,235,130,27,241,245,63,254,201,50,248,229,235,7,234,123,224,91,224,125,83,206,59,244,182,44,93,226,74,189,175,11,73,171,146,55,249,219,
252,90,249,101,145,191,14,126,153,133,63,135,190,7,222,169,247,85,62,222,169,235,186,251,180,173,37,221,90,133,212,199,105,91,75,186,22,220,138,190,
254,167,223,183,250,1,240,7,224,7,232,11,241,101,81,254,166,159,27,117,133,222,23,225,235,128,117,109,167,123,155,151,77,255,184,22,125,251,159,255,
172,213,15,160,31,137,63,5,190,129,190,16,239,208,178,92,111,208,141,186,2,239,212,13,171,204,102,252,88,95,167,153,139,85,254,127,249,105,31,249,
254,136,191,2,190,82,95,176,12,30,95,160,27,181,89,15,237,115,241,182,24,213,117,22,182,49,179,213,191,190,253,175,63,181,202,89,190,254,130,250,
118,121,5,35,31,55,234,125,53,227,186,97,155,139,178,109,141,102,187,237,250,255,246,191,253,193,233,31,196,159,65,223,3,95,55,21,45,219,109,81,
209,251,50,120,232,182,124,147,218,150,171,222,139,153,139,69,63,223,253,247,63,243,242,129,31,136,159,176,189,2,181,154,59,232,182,235,159,235,231,43,
180,171,104,183,9,251,92,220,10,190,251,219,223,25,229,115,253,252,151,208,119,192,55,92,44,134,22,181,191,173,54,118,125,133,237,89,171,245,120,47,
235,226,223,77,223,173,224,187,255,241,59,55,185,203,31,127,78,253,0,124,11,125,3,124,179,13,254,109,211,207,109,213,207,250,121,121,139,213,38,20,
212,119,41,248,254,127,254,206,78,238,186,203,126,2,254,20,250,22,248,74,125,131,117,47,223,160,47,203,68,111,115,113,221,183,54,244,206,117,78,151,
109,190,60,235,251,255,245,135,126,125,46,127,252,11,234,59,224,43,244,117,183,117,205,94,112,115,113,91,116,184,207,197,164,27,117,43,248,254,239,150,
249,21,55,185,132,150,15,127,1,253,72,124,11,125,93,205,209,114,244,232,134,85,51,239,219,166,187,109,179,83,205,212,180,110,141,31,254,247,239,227,
241,19,191,135,126,2,190,131,190,93,172,4,244,182,236,133,77,212,59,235,92,187,199,45,91,239,86,240,227,255,249,157,58,249,203,187,188,2,127,69,
125,15,124,7,173,230,110,221,11,221,92,67,215,77,254,98,201,223,55,51,254,227,255,173,227,95,196,18,18,215,39,253,115,232,71,224,59,106,1,72,
239,212,23,108,219,202,206,197,170,255,245,175,150,179,85,55,226,199,191,255,9,253,215,38,255,159,2,63,1,223,19,223,108,242,191,1,222,182,205,251,
190,190,203,250,22,111,126,234,113,165,254,201,63,124,179,77,171,209,209,242,173,239,128,127,6,252,8,124,179,154,187,101,47,108,231,230,250,46,235,180,
110,166,99,49,83,203,247,241,39,127,127,29,140,31,192,191,36,126,172,230,26,95,183,113,174,115,189,64,214,70,254,106,6,215,7,225,162,215,72,54,
143,126,193,126,176,99,50,95,175,209,240,255,184,242,151,127,75,80,96,251,172,245,179,82,249,209,51,94,50,249,191,209,248,95,146,217,253,173,228,95,
122,249,92,205,232,31,75,254,209,248,241,140,252,41,250,91,247,136,114,66,62,146,121,156,242,241,227,64,57,250,156,252,193,35,250,111,30,202,47,24,
25,136,76,218,25,205,163,211,231,225,43,28,202,103,52,126,69,99,224,137,223,135,150,209,200,207,198,159,137,61,41,31,137,254,127,67,249,60,43,95,
232,118,238,224,173,79,126,135,249,187,224,220,18,58,20,62,86,206,153,37,138,95,49,5,159,150,207,19,79,225,185,45,128,79,61,2,167,183,192,201,
137,120,74,51,124,126,0,3,129,60,250,87,231,215,210,224,89,201,207,7,208,237,228,66,61,57,24,239,193,28,205,239,73,229,183,191,235,196,118,230,
147,123,150,30,248,251,119,121,118,13,68,207,37,189,102,116,114,252,56,49,227,167,95,243,211,63,208,14,158,225,228,126,218,124,125,238,116,224,185,5,
83,225,219,107,50,4,50,198,40,5,58,9,127,151,223,95,227,253,149,98,160,167,229,15,148,197,80,62,126,51,249,248,205,229,183,11,72,127,4,249,
104,221,237,179,242,189,195,166,95,173,31,253,134,250,31,59,3,99,249,3,7,15,17,180,253,132,252,203,209,206,252,173,228,15,78,35,110,228,223,111,
59,126,163,37,85,192,125,198,177,164,117,240,206,28,189,221,47,125,78,126,229,17,181,210,89,225,35,202,103,199,63,62,186,156,252,250,20,165,242,53,
208,191,210,71,252,6,227,215,232,69,74,206,23,180,223,63,214,143,134,138,82,58,126,14,29,176,147,0,235,112,35,148,192,54,255,42,249,103,220,123,
254,138,167,160,27,191,198,200,76,167,220,0,183,68,241,140,254,189,88,157,242,151,182,183,216,41,243,167,85,116,232,164,209,106,0,118,108,207,250,195,
33,3,197,103,148,115,198,25,227,57,199,233,115,227,63,148,223,194,92,70,26,227,233,23,193,102,195,101,133,179,115,201,62,33,220,254,64,42,240,164,
179,55,124,16,15,93,151,95,243,22,124,110,241,232,188,90,8,0,151,143,27,59,11,215,8,96,221,133,35,163,86,162,35,109,249,112,219,13,188,219,
198,52,188,59,27,151,35,150,207,76,126,179,6,117,128,228,144,160,219,120,252,220,198,127,238,140,49,242,109,228,193,202,87,55,254,129,124,121,249,65,
252,68,70,62,21,235,231,96,252,114,220,246,26,66,113,242,25,234,191,55,14,58,171,255,227,245,131,1,89,195,136,4,141,228,203,203,103,35,63,88,
57,178,59,106,223,87,202,199,175,227,241,199,24,244,56,230,48,208,207,53,89,48,79,197,52,206,234,31,207,57,243,140,4,166,227,215,89,158,242,41,
249,175,1,167,165,49,207,212,128,78,157,149,175,39,56,155,211,227,23,91,7,213,155,103,133,96,29,242,14,210,96,252,5,120,81,204,103,17,7,168,
168,119,51,74,244,157,23,132,249,21,167,78,226,179,242,177,103,193,197,76,226,224,188,60,148,127,57,61,173,201,161,32,90,133,51,147,223,39,234,104,
35,107,146,121,233,185,143,210,125,152,34,229,31,3,32,5,214,251,87,200,151,35,158,198,94,107,171,168,41,51,104,178,227,28,58,171,176,244,68,169,
167,48,47,22,151,60,225,143,201,191,81,56,209,19,96,80,110,184,44,83,12,173,240,93,138,221,197,136,167,128,24,194,196,94,108,251,125,51,126,19,
97,8,62,62,235,175,182,222,93,113,163,23,156,174,234,226,183,100,77,200,29,244,115,49,213,225,211,70,74,18,182,126,176,144,228,193,6,128,114,2,
92,125,218,101,61,140,240,227,116,236,52,115,0,112,165,134,204,204,182,196,55,247,63,66,114,34,91,104,168,229,243,130,23,175,204,40,172,58,189,108,
246,232,34,106,119,9,72,144,106,97,186,151,223,111,41,249,115,128,205,196,6,158,6,187,241,55,123,248,186,195,5,15,19,157,81,107,245,35,116,73,
71,59,128,118,54,226,58,138,67,90,224,210,203,183,254,64,137,108,208,245,169,208,18,45,19,201,148,19,61,39,95,110,223,198,158,146,112,172,31,196,
154,207,9,111,245,12,113,177,46,211,89,253,8,163,241,63,167,159,24,109,209,186,28,191,66,126,18,237,209,201,241,7,96,229,213,111,168,224,17,108,
63,43,151,175,192,95,122,77,192,135,157,100,19,25,123,202,19,184,234,192,123,233,79,229,204,147,12,229,191,6,179,234,142,52,13,61,37,29,203,15,
23,142,142,3,190,103,199,127,168,20,179,144,100,221,140,3,79,233,101,144,7,225,220,12,191,35,78,141,127,236,96,116,100,132,12,176,182,220,182,163,
102,204,248,21,30,92,65,102,7,59,174,241,120,252,249,20,48,87,142,133,110,129,107,215,58,72,131,37,116,158,54,62,144,63,180,115,244,187,44,176,
222,161,252,203,144,158,31,162,162,152,132,114,100,92,231,192,112,213,112,236,70,106,224,105,32,34,83,46,241,48,149,97,174,204,123,105,1,232,80,254,
40,148,119,214,25,168,242,57,57,234,86,163,80,94,162,25,101,97,171,2,77,73,132,39,92,237,207,58,27,101,117,48,184,145,62,236,189,208,52,236,
163,83,24,125,50,232,141,97,54,22,53,244,244,52,194,235,211,25,228,54,118,131,53,8,104,92,112,59,140,225,109,71,34,155,88,224,18,25,224,22,
34,112,156,122,187,147,111,253,2,140,56,49,109,184,124,157,245,65,216,193,201,239,55,84,251,157,102,13,54,89,254,34,71,96,168,52,145,129,27,63,
236,156,170,91,58,170,250,57,74,80,137,245,115,226,232,61,37,159,193,73,112,139,233,115,15,178,158,24,255,22,27,89,62,220,112,234,75,222,232,203,
202,87,118,82,222,78,97,55,201,230,44,70,227,87,42,95,217,12,180,127,40,10,151,119,72,133,160,162,241,107,100,64,149,30,186,199,72,232,166,20,
93,53,227,151,61,116,197,33,216,141,229,175,106,150,91,62,155,245,86,24,139,28,140,223,68,24,148,110,129,102,14,212,155,179,193,250,73,35,12,157,
131,161,77,73,60,181,126,212,134,242,174,26,1,92,251,78,130,125,16,45,128,75,199,63,2,184,170,147,226,92,110,181,206,112,42,255,21,195,245,35,
36,1,147,116,126,139,213,210,107,188,242,45,40,119,235,106,232,172,58,152,254,58,210,191,129,251,97,124,152,71,48,253,245,216,193,232,184,237,142,176,
239,163,181,39,28,60,117,254,164,114,60,157,234,39,113,96,20,65,55,117,241,91,197,49,31,41,112,96,142,172,104,140,221,107,197,103,16,30,73,35,
96,114,156,177,253,1,197,32,210,101,148,37,242,21,187,70,26,65,94,228,153,168,23,79,105,103,244,182,153,29,230,41,43,110,150,47,145,3,147,210,
4,114,106,87,134,170,247,93,124,49,135,182,50,231,148,25,112,247,216,218,159,104,151,204,187,80,18,243,217,102,220,210,246,10,35,3,132,46,241,233,
171,115,1,31,13,124,152,229,195,71,122,186,43,21,254,76,228,100,58,138,61,246,99,14,147,42,19,31,227,130,107,144,4,103,109,76,229,244,212,36,
37,9,166,8,82,149,176,183,120,180,139,48,116,199,21,229,169,12,62,35,223,45,7,117,227,247,175,179,175,17,53,117,14,105,86,250,117,221,83,138,
14,246,40,82,142,104,252,148,207,59,218,126,93,91,63,81,24,35,8,171,186,102,252,180,132,119,243,184,235,48,5,168,123,156,149,111,244,175,70,249,
78,254,104,143,101,68,217,110,250,183,162,100,43,159,78,190,179,245,202,143,153,168,142,130,62,153,56,26,191,2,170,91,177,63,150,16,186,138,229,247,
208,71,167,180,196,14,172,231,227,79,198,169,145,111,201,24,163,52,83,160,16,64,43,90,144,193,179,162,212,44,141,244,35,171,118,117,115,109,95,45,
171,147,9,244,163,212,179,136,102,28,137,254,49,210,127,138,62,83,212,152,174,159,102,173,158,114,48,146,167,24,249,131,245,255,68,144,68,93,166,202,
238,108,232,148,254,51,205,40,229,228,6,169,125,177,3,19,239,130,52,239,235,96,126,211,157,42,31,164,146,48,74,192,139,245,243,122,70,249,113,20,
174,119,86,21,235,39,94,66,214,16,237,110,188,148,32,48,133,143,56,114,144,212,61,84,110,21,13,150,104,169,14,82,148,69,35,7,154,163,191,75,
220,164,78,254,233,93,214,28,19,244,190,189,47,92,89,228,107,228,192,12,220,39,141,203,198,108,4,134,6,162,4,232,89,227,245,131,152,161,95,0,
110,118,230,250,243,145,137,153,205,30,81,218,228,138,115,76,202,97,142,150,141,41,177,47,207,77,53,223,187,214,157,51,22,65,246,129,112,142,208,226,
185,248,198,203,249,240,142,178,7,15,66,37,23,188,23,13,149,209,120,88,107,173,159,250,18,45,114,197,184,232,0,28,74,228,254,122,111,125,7,131,
50,129,174,51,242,217,36,245,214,84,208,232,52,94,79,42,121,87,113,151,95,195,26,242,21,60,116,64,68,142,72,84,125,29,245,240,106,197,232,12,
44,117,0,164,34,162,82,67,96,29,156,100,116,21,36,138,189,175,224,96,255,156,252,12,139,203,158,150,137,124,38,39,61,35,251,235,93,130,158,226,
83,72,206,117,169,89,193,110,55,110,128,236,81,47,69,80,75,99,36,17,224,102,247,65,235,255,18,218,239,32,117,36,57,162,90,140,37,57,201,130,
77,77,233,60,109,87,193,166,16,8,54,228,121,236,30,183,62,190,14,244,35,71,105,215,233,176,51,172,156,124,85,136,180,70,235,78,2,36,175,115,
153,97,32,68,162,26,84,16,58,116,165,86,219,238,24,214,145,39,112,128,78,36,231,91,42,242,147,77,237,166,242,245,233,57,20,41,50,117,17,152,
32,2,14,135,214,106,210,111,92,197,134,65,65,116,105,179,217,129,39,160,112,113,186,45,224,237,159,220,138,170,158,164,90,253,111,168,51,215,127,234,
198,216,29,65,229,246,97,192,208,187,0,140,130,31,192,30,220,211,161,253,201,206,22,251,184,40,114,149,216,55,29,200,15,173,126,140,29,205,44,180,
158,128,148,208,25,66,16,222,241,54,60,137,3,12,43,128,59,55,85,145,87,163,12,77,158,179,159,221,33,121,192,161,121,42,186,123,5,29,204,50,
242,67,210,133,125,228,181,148,168,136,33,2,178,185,112,26,48,250,77,13,131,70,242,17,145,65,106,183,185,152,208,55,92,83,188,78,16,160,178,244,
113,6,178,59,36,61,41,174,43,72,35,72,138,223,136,221,163,215,80,140,14,188,157,148,98,29,145,213,170,17,128,219,14,160,153,36,87,208,241,244,
118,131,110,111,176,215,9,152,164,32,162,108,116,184,145,175,58,34,185,114,72,127,140,28,202,111,224,20,7,156,149,29,63,34,249,45,152,219,24,250,
18,197,177,250,115,204,64,127,115,228,174,230,115,207,227,247,177,66,159,54,38,103,220,83,35,74,99,158,201,78,62,247,34,18,165,38,135,27,136,216,
109,109,119,168,10,141,252,174,130,162,132,148,170,66,171,19,3,104,69,190,169,49,16,113,210,137,32,71,39,102,76,175,208,248,18,187,179,97,228,119,
76,88,167,255,52,26,35,67,114,168,6,52,176,175,159,152,224,9,214,167,65,135,137,124,36,250,15,14,63,9,194,136,110,173,231,103,170,255,65,212,
69,93,176,185,157,32,131,220,227,236,26,58,3,103,103,65,62,46,239,30,161,246,31,177,115,198,246,196,244,110,45,8,13,254,68,224,96,200,6,237,
117,188,62,187,179,74,234,34,75,81,109,131,18,110,166,229,88,186,67,104,113,90,148,184,115,241,234,58,148,143,216,149,86,123,208,118,80,67,145,126,
116,10,64,132,36,186,125,186,162,140,130,222,141,57,98,112,21,215,147,40,108,143,163,238,252,57,68,135,202,112,173,48,202,36,30,202,31,29,98,221,
214,115,100,221,120,126,35,0,173,48,18,166,232,2,129,168,23,83,82,228,26,57,93,161,255,139,131,245,51,246,46,2,31,32,158,238,204,13,56,21,
1,216,95,65,135,110,140,181,63,7,243,27,108,219,65,212,185,239,85,112,74,254,177,131,145,68,75,52,144,207,224,120,31,30,104,236,50,100,152,20,
145,71,124,153,142,163,100,209,44,40,202,175,224,137,240,203,97,92,145,131,216,177,55,42,163,76,136,65,32,61,175,1,88,175,98,224,161,155,221,15,
200,252,213,5,183,18,146,36,178,161,53,121,250,156,170,134,223,164,6,121,194,251,133,31,129,252,184,205,129,108,186,81,195,255,140,228,63,86,73,68,
60,254,246,209,38,221,168,13,59,24,147,64,86,75,241,66,183,10,109,23,17,118,110,117,147,98,36,151,102,177,253,147,54,224,240,82,23,167,66,57,
158,156,105,94,83,232,115,202,118,31,64,75,234,203,75,150,28,32,199,57,91,55,73,242,252,91,243,153,59,210,173,33,170,52,194,32,191,1,235,92,
40,137,107,175,250,111,229,235,240,248,10,89,184,56,188,215,222,252,240,18,197,118,123,236,105,209,226,56,108,98,90,232,190,244,172,185,1,154,26,112,
173,234,125,54,58,66,183,211,143,125,150,212,15,62,250,7,246,24,243,242,61,177,90,63,120,30,215,106,73,137,113,77,198,239,61,153,13,230,42,35,
134,51,35,221,166,6,189,228,17,124,41,67,189,57,93,38,31,240,121,73,160,73,135,208,146,152,97,52,47,67,249,130,207,32,83,148,181,223,243,150,
238,252,91,103,225,50,12,143,116,218,149,9,43,37,52,84,59,254,139,70,12,119,125,144,89,44,118,83,8,131,128,222,229,32,194,211,110,7,153,152,
155,13,212,100,181,218,151,51,196,182,141,89,25,106,34,138,88,122,253,15,28,164,101,204,50,175,160,62,71,209,110,240,118,253,95,206,162,195,54,236,
163,36,71,177,99,183,246,28,247,3,0,93,173,132,250,117,139,80,255,242,250,63,240,1,186,72,228,40,160,170,225,252,162,243,238,212,13,62,115,48,
188,125,187,244,121,249,97,24,71,62,156,138,248,224,67,48,191,7,101,0,74,157,37,235,200,195,215,209,105,180,62,3,134,126,96,114,2,135,138,24,
14,187,103,154,194,117,139,65,187,136,78,114,192,211,43,242,234,115,12,221,77,5,117,236,145,160,195,23,35,70,247,208,57,169,223,45,230,112,9,206,
246,240,132,108,231,250,130,91,249,72,194,247,246,32,183,208,121,219,163,234,218,53,27,176,78,128,229,17,110,114,35,223,36,35,171,225,121,78,200,103,
74,45,7,64,196,186,49,130,82,30,102,79,7,2,76,203,198,177,124,152,112,135,250,242,134,168,71,68,231,160,122,196,32,19,97,80,155,176,25,199,
168,8,219,178,73,221,47,155,159,161,118,12,50,193,153,238,165,140,124,102,151,158,40,165,224,216,211,147,112,62,149,127,143,33,49,48,136,48,28,6,
7,154,153,15,37,88,140,59,0,208,199,242,59,154,179,66,68,69,230,97,4,160,91,79,128,71,220,152,60,49,175,156,229,144,51,146,86,190,18,60,
220,186,175,231,184,160,109,225,237,25,127,89,16,67,125,25,128,155,119,141,114,201,199,89,16,242,229,167,178,242,7,213,26,131,245,217,98,17,117,7,
112,155,26,164,32,147,161,59,18,51,134,82,33,128,107,166,163,243,253,16,183,207,138,99,102,74,144,122,119,84,198,153,199,166,22,57,137,201,41,98,
40,101,148,227,182,94,222,175,46,39,233,195,24,85,51,59,195,3,155,7,232,57,134,89,10,152,81,33,107,151,169,115,232,54,136,128,234,16,46,12,
83,116,20,105,73,10,252,201,172,4,238,40,188,19,161,79,201,158,65,82,24,64,219,185,50,28,20,137,170,141,48,200,65,246,144,214,85,190,126,234,
231,75,175,121,245,98,173,215,26,217,7,54,17,86,13,194,59,50,225,5,185,88,37,18,167,190,50,90,222,66,26,238,89,73,198,87,206,172,157,89,
63,140,228,103,121,125,72,83,139,171,187,161,113,168,106,104,201,114,194,27,174,13,165,130,239,100,65,36,68,39,127,3,187,146,17,244,242,27,232,117,
156,176,60,126,161,246,39,202,169,224,97,24,217,104,82,128,62,142,67,68,108,48,168,205,162,169,24,29,10,239,110,41,236,157,190,36,101,242,243,242,
183,31,208,80,190,143,0,52,62,6,58,31,99,215,49,67,0,167,145,124,32,246,1,208,141,31,54,197,72,9,70,15,50,236,26,179,231,242,154,172,
15,83,98,239,87,13,220,95,124,0,117,60,189,221,202,140,131,193,5,189,90,92,217,180,99,41,85,223,148,54,208,204,62,89,43,148,175,36,58,219,
104,126,39,180,6,78,189,25,127,18,115,84,120,20,235,156,15,32,248,20,145,168,179,135,61,114,79,112,29,153,124,117,165,204,45,165,20,231,2,105,
204,213,152,20,166,123,146,31,226,82,129,28,73,63,46,246,28,234,71,157,219,33,127,38,43,192,197,86,126,159,100,98,161,155,57,215,53,102,20,131,
195,167,104,124,104,101,154,25,4,175,20,140,63,0,232,59,146,237,249,90,197,48,61,58,93,74,206,128,202,160,144,128,173,140,106,63,162,249,141,30,
209,57,72,234,243,98,207,144,107,60,21,97,136,96,122,10,109,141,196,35,249,125,138,151,250,137,31,232,103,148,98,132,172,160,92,141,11,163,188,66,
198,183,0,30,198,80,101,109,70,130,254,53,192,112,67,134,196,190,130,144,212,4,118,82,134,105,250,33,195,29,185,214,121,209,109,50,191,37,242,196,
92,132,68,113,8,200,178,173,220,123,236,157,202,50,138,204,67,168,34,51,126,37,235,199,175,124,249,80,85,146,160,104,88,26,71,249,171,153,25,249,
28,133,206,147,239,242,2,34,140,30,136,165,55,252,145,253,12,185,131,164,247,26,154,44,17,147,178,40,140,2,86,199,33,0,245,208,60,33,237,243,
51,46,249,119,218,16,37,187,54,141,29,87,138,54,107,67,65,32,177,79,19,5,160,11,222,74,198,221,246,17,0,25,134,158,210,78,66,178,51,102,
219,247,203,73,249,104,228,115,175,28,60,33,223,223,226,160,14,43,56,116,30,201,71,24,103,104,228,75,54,203,223,208,234,126,252,176,242,97,125,12,
7,176,216,204,19,243,8,0,6,17,128,206,7,96,13,89,20,7,235,105,1,183,154,174,90,178,227,87,35,223,71,127,59,128,24,168,5,53,133,172,
122,23,205,128,227,242,137,246,69,4,119,17,70,68,2,196,17,0,58,124,24,118,32,239,1,122,24,28,77,211,232,197,3,6,218,2,32,75,77,73,
17,10,28,102,175,169,190,218,110,115,74,236,244,203,151,231,170,63,103,70,145,212,28,32,26,12,109,237,114,23,249,209,49,93,83,82,238,179,57,177,
66,140,171,49,128,214,17,192,149,122,104,107,6,159,29,206,39,244,83,153,78,119,28,202,115,126,208,192,123,137,0,116,139,157,130,20,14,123,30,143,
209,173,34,18,221,167,153,123,127,207,163,255,3,238,234,24,160,71,110,75,48,120,13,1,122,200,34,187,189,230,120,238,94,184,242,241,227,168,204,0,
46,197,40,15,65,56,18,125,156,130,226,179,80,212,236,233,174,42,35,178,96,244,105,27,202,89,79,53,48,81,153,61,60,154,95,70,245,84,174,38,
30,161,191,23,7,121,52,14,194,116,43,71,137,111,144,156,5,28,183,112,180,241,132,36,16,162,1,220,163,135,125,236,114,53,251,240,197,200,151,79,
111,0,28,46,81,197,162,6,232,214,205,59,153,0,86,133,193,162,196,55,11,150,144,92,11,32,87,104,228,40,27,5,155,46,116,48,226,230,191,71,
23,193,244,233,82,134,158,80,78,4,41,141,64,196,143,234,14,148,8,253,119,7,19,67,246,44,117,120,198,177,133,37,195,235,90,6,94,90,148,170,
225,176,44,187,4,30,155,175,95,248,140,252,142,161,255,188,124,194,103,89,152,78,160,21,43,43,164,255,247,8,67,48,149,217,92,69,242,107,130,147,
194,54,25,165,125,113,33,140,0,4,197,71,116,29,125,213,130,102,19,1,168,88,191,173,135,177,4,130,84,207,138,174,216,160,115,159,140,66,138,57,
109,188,119,17,164,96,201,35,90,5,208,60,1,88,9,224,139,209,4,93,74,101,220,75,172,196,51,169,163,96,124,231,222,100,0,23,131,240,28,96,
114,99,149,182,231,200,249,147,78,63,125,223,195,36,97,195,76,110,218,48,180,140,141,167,212,149,109,134,153,238,110,73,212,245,80,18,215,197,68,0,
242,246,172,58,10,6,151,148,184,133,135,35,30,17,6,143,236,15,255,50,60,61,165,168,175,148,144,247,10,237,228,231,41,28,114,208,22,125,113,192,
113,88,57,139,48,8,49,180,69,152,230,162,35,6,221,88,199,157,190,86,208,214,195,248,57,97,248,31,231,0,80,82,100,209,198,125,66,134,207,117,
54,196,97,10,80,76,70,246,181,26,113,131,172,116,241,104,88,202,217,141,93,177,27,64,227,235,41,134,32,17,40,148,75,211,79,128,20,53,68,54,
1,70,151,201,192,26,162,255,19,243,219,39,215,169,250,246,8,125,66,103,65,25,197,65,153,164,133,244,131,87,228,9,12,214,143,146,87,104,41,27,
249,166,70,121,156,147,206,233,10,30,103,118,153,82,171,147,100,169,41,67,147,236,95,65,35,167,55,99,208,117,20,4,234,79,102,157,8,173,13,48,
56,70,91,71,167,131,143,70,126,120,23,216,225,238,68,210,180,74,201,37,125,74,94,78,137,124,13,209,63,246,123,0,66,6,55,169,225,167,205,14,
230,222,14,58,110,52,93,74,68,79,102,242,153,240,217,3,249,227,241,83,113,138,8,96,242,242,217,228,2,1,113,10,80,30,193,56,244,1,76,15,
20,7,112,77,4,224,84,48,53,72,169,10,59,162,59,128,226,239,71,51,88,95,130,209,152,194,40,99,208,144,178,4,23,36,119,149,247,108,172,166,
105,13,104,57,191,232,214,138,66,28,70,226,148,118,25,82,23,98,140,0,104,108,164,66,202,34,242,64,104,94,194,203,215,161,85,139,35,151,249,62,
86,171,195,114,176,94,78,165,106,168,151,188,169,61,2,232,62,164,40,13,76,120,146,187,170,140,225,14,195,107,99,38,190,245,48,61,128,43,225,137,
136,142,29,24,98,89,229,188,81,42,95,174,99,78,142,98,53,234,41,88,50,98,56,64,101,97,223,12,97,20,230,239,34,96,190,215,80,230,144,250,
132,250,236,142,208,146,0,92,33,234,160,31,68,75,160,1,5,192,12,64,247,5,241,97,180,7,135,245,0,28,212,72,4,48,52,138,199,105,4,109,
40,142,146,1,178,203,55,194,28,179,126,22,152,212,240,224,232,66,0,151,66,57,74,115,63,87,35,17,187,234,82,12,137,78,200,71,210,245,56,112,
229,70,96,142,10,149,207,97,127,27,25,39,25,35,102,253,92,151,167,192,77,21,226,219,241,124,139,253,113,15,208,32,72,213,175,122,29,220,117,115,
120,207,85,112,181,162,70,120,244,185,249,245,250,87,30,175,11,82,212,116,120,21,128,218,109,53,226,27,195,29,22,199,151,92,210,142,169,1,16,52,
56,239,242,8,79,159,204,205,0,243,56,139,112,224,201,92,112,229,116,248,114,158,135,14,106,91,55,54,61,200,209,47,201,84,35,229,185,159,146,95,
6,1,202,161,124,116,124,63,90,249,74,28,140,19,242,3,103,166,139,102,236,242,71,142,170,198,1,45,95,152,187,143,191,113,111,74,229,51,118,31,
163,226,242,198,247,176,59,151,225,13,28,109,57,184,106,14,125,80,102,208,251,0,13,214,165,101,218,220,125,42,54,212,80,220,203,74,125,132,97,200,
248,13,8,233,40,2,144,231,75,168,183,23,93,224,66,7,12,52,134,189,80,187,32,143,60,40,239,183,115,9,29,162,244,80,29,120,2,209,237,3,
74,115,184,131,32,70,0,208,199,72,180,139,240,8,125,47,200,184,148,57,118,99,134,12,55,210,92,169,48,137,245,136,34,27,51,244,237,161,146,52,
55,213,177,114,18,253,244,29,170,186,170,202,200,223,56,167,159,174,73,136,50,228,30,181,19,57,78,33,131,247,190,194,142,70,8,156,153,211,243,107,
213,146,213,35,170,199,44,35,128,194,112,92,102,228,234,250,186,68,124,190,28,58,23,210,87,232,170,122,164,52,154,49,166,63,207,164,208,244,169,14,
2,146,16,64,142,14,25,117,11,8,111,168,144,13,148,37,24,211,148,3,28,220,5,150,5,124,210,118,115,56,209,226,38,240,241,122,111,86,35,122,
248,32,203,11,227,126,166,242,204,69,196,13,159,241,46,2,90,73,113,28,172,95,240,159,121,5,217,69,175,164,141,249,240,21,162,8,76,255,240,236,
14,202,227,0,65,204,92,101,237,152,66,229,243,232,94,183,36,122,38,13,242,176,162,91,198,242,132,158,16,90,100,201,3,70,254,5,111,165,116,240,
211,223,8,171,32,38,100,115,90,154,204,150,253,54,203,181,97,127,153,162,33,228,242,241,164,124,94,186,221,118,90,126,7,103,219,59,120,88,91,130,
246,200,239,180,124,55,126,132,242,105,89,19,37,53,18,237,4,202,167,179,119,151,21,53,205,40,139,175,121,105,105,126,218,134,42,204,51,170,219,94,
235,220,110,216,245,92,190,64,123,186,176,201,85,96,231,99,40,146,15,43,223,212,46,183,151,61,119,228,210,224,70,42,223,150,212,52,3,181,87,242,
121,58,124,20,97,136,253,4,223,204,113,192,58,200,81,215,28,1,232,26,75,97,208,96,54,2,223,103,18,229,91,202,95,123,82,19,61,131,120,137,
154,57,184,118,55,199,6,87,150,155,36,6,0,26,242,132,253,113,82,187,185,118,35,62,131,213,177,203,26,28,38,136,200,107,158,56,227,149,50,184,
3,31,195,19,183,249,248,155,68,26,207,177,165,51,46,219,227,47,97,208,37,68,197,130,65,240,42,13,85,141,58,109,27,239,40,127,68,212,122,75,
33,250,73,131,72,161,203,148,21,225,201,207,47,163,118,12,232,211,213,148,251,209,178,157,94,16,92,191,170,140,120,86,232,62,68,72,40,248,33,246,
124,182,18,43,49,234,163,31,94,203,160,100,219,210,76,98,208,251,24,113,49,98,7,207,243,251,37,105,91,220,168,115,29,227,16,165,67,97,60,160,
218,226,104,94,194,50,245,204,177,56,102,145,131,30,117,73,154,123,226,96,48,143,39,53,239,202,176,231,65,216,247,193,218,117,29,187,22,112,87,147,
245,126,99,123,64,228,131,79,31,65,115,154,199,209,36,65,97,73,193,160,54,137,71,221,61,187,126,196,131,123,184,104,67,212,67,7,60,9,134,56,
197,7,87,5,119,109,76,99,118,113,0,0,118,140,65,133,17,128,82,78,108,5,196,12,183,201,213,81,152,67,79,178,11,133,156,144,239,110,177,31,
200,95,28,24,157,241,181,123,134,190,141,51,180,79,105,199,95,194,146,241,99,249,225,248,33,151,162,83,29,0,13,142,181,113,37,64,228,41,25,152,
75,152,12,31,88,154,127,131,185,204,25,92,162,11,206,52,110,70,72,255,247,89,70,128,241,49,100,37,247,53,0,12,247,144,108,144,193,53,146,202,
163,146,161,98,251,54,166,236,239,7,242,197,137,199,140,194,200,6,200,199,85,252,197,68,61,40,207,27,25,31,180,97,205,9,108,83,153,29,13,186,
207,65,84,177,86,114,112,165,83,159,80,212,85,48,195,220,105,144,103,1,161,139,88,31,186,25,58,210,191,123,139,65,63,197,254,117,206,132,176,187,
66,130,17,250,31,147,81,195,16,121,143,160,226,155,188,142,214,103,218,102,183,15,34,68,119,56,13,7,55,14,241,107,196,227,234,204,193,196,33,186,
234,42,25,142,143,185,115,227,79,46,168,150,14,203,118,134,110,177,78,208,219,10,202,3,210,71,50,224,32,21,105,95,71,44,230,241,43,40,8,229,
29,247,28,62,92,220,217,206,82,50,179,39,136,240,174,194,21,253,189,106,3,199,79,10,44,249,153,87,240,254,152,82,239,110,180,203,34,75,157,102,
234,103,175,144,163,176,16,184,158,172,180,9,77,16,70,231,11,198,93,176,142,111,185,74,146,103,78,100,14,7,142,49,178,104,231,83,95,60,184,31,
236,76,20,34,165,127,142,182,222,115,242,47,47,87,15,208,143,108,110,219,33,62,187,226,188,126,189,176,148,19,131,74,138,32,142,229,95,72,230,68,
235,32,187,86,81,138,78,240,139,188,228,149,36,3,154,51,26,63,224,208,57,72,82,107,80,32,174,102,206,86,125,120,55,96,240,46,107,27,169,117,
150,229,139,13,212,53,15,213,214,157,51,67,178,246,69,136,190,186,160,35,233,173,87,32,215,242,40,96,126,234,188,112,247,147,212,251,0,131,0,222,
89,96,30,200,15,234,122,195,60,159,83,132,55,83,147,148,167,178,48,98,187,93,237,68,124,107,194,17,138,165,130,84,135,208,25,96,127,22,148,131,
45,16,244,188,214,129,121,228,136,36,25,158,81,99,146,45,3,112,204,81,119,86,149,219,249,135,131,111,132,87,14,251,150,175,199,10,52,250,31,93,
179,26,52,218,27,38,194,69,14,222,160,249,137,231,176,15,238,92,141,245,127,100,192,18,245,156,6,232,7,220,191,34,58,126,152,36,193,62,75,231,
12,76,151,142,79,79,5,235,223,235,63,110,230,171,24,113,234,132,157,211,153,44,11,161,39,209,17,97,160,103,28,212,248,78,243,147,208,118,35,199,
6,35,63,149,131,134,177,113,216,27,222,53,87,150,139,230,213,79,198,100,2,209,140,29,52,157,104,156,106,65,109,252,8,110,245,244,60,213,83,114,
72,191,230,190,99,198,208,243,56,215,8,227,6,22,205,126,59,124,139,83,247,238,184,197,195,134,23,60,3,10,52,70,163,193,248,25,202,239,1,141,
78,176,32,253,210,223,179,186,179,26,6,158,58,52,195,230,81,235,63,189,76,215,194,104,172,231,166,52,68,207,6,73,151,13,122,254,145,228,79,88,
25,250,68,62,143,214,203,216,1,192,11,88,142,54,146,14,198,63,122,5,1,175,73,84,236,196,133,221,136,174,104,239,31,212,118,53,166,93,121,236,
236,52,115,92,213,94,5,96,86,205,107,133,114,78,136,193,250,178,99,80,212,252,52,122,145,234,195,216,92,32,36,183,133,143,19,69,152,193,243,51,
209,131,49,220,215,217,96,128,189,132,33,72,254,233,111,47,25,124,142,35,24,25,29,210,223,213,144,162,243,100,252,227,220,210,188,161,180,48,160,210,
127,221,35,206,69,95,98,115,252,28,37,255,217,175,113,187,213,129,167,20,5,214,213,247,59,78,228,100,174,50,195,33,40,249,139,227,19,235,25,69,
133,222,17,70,61,43,206,240,109,113,242,198,111,55,161,89,177,202,136,171,126,86,126,212,19,105,148,131,116,82,213,14,186,41,110,186,245,25,229,100,
253,103,20,221,129,29,185,172,58,122,180,18,178,54,220,26,227,149,201,54,199,142,137,102,178,228,168,231,39,148,253,45,87,121,46,214,121,100,206,1,
93,61,156,148,168,58,157,79,132,47,152,36,191,105,64,74,243,64,57,76,35,36,35,202,191,77,101,204,117,20,187,143,60,48,254,138,14,192,136,26,
123,126,215,184,43,240,198,83,204,228,17,173,63,192,209,48,6,139,182,254,187,75,121,43,76,212,120,174,150,132,150,234,222,133,45,176,153,19,254,24,
242,43,186,45,8,106,24,158,145,223,103,206,208,58,24,165,0,37,104,223,147,23,170,164,242,209,59,0,215,85,190,158,2,13,61,156,85,234,0,44,
232,188,7,184,74,217,185,209,237,179,198,187,222,5,79,213,58,208,26,8,15,253,109,145,10,19,104,226,54,176,1,190,81,126,48,159,63,192,232,246,
115,201,225,245,147,232,144,161,165,123,245,144,46,204,234,49,109,82,251,118,73,201,231,140,111,96,148,151,31,140,65,231,92,139,82,25,98,223,85,22,
65,242,91,56,90,217,201,29,45,123,5,23,80,156,199,115,140,78,119,112,232,99,60,9,208,3,179,115,29,185,64,153,216,244,162,122,14,226,71,207,
155,139,72,184,6,201,15,73,127,58,239,58,234,212,46,27,49,124,58,17,246,212,240,173,121,208,81,219,183,217,61,38,230,71,243,239,51,221,207,37,
207,4,242,217,113,255,28,213,4,143,22,228,97,34,178,226,205,165,79,114,231,65,252,37,70,234,66,122,21,250,51,86,58,109,106,30,215,162,28,251,
21,59,11,154,105,32,188,167,76,199,33,77,115,148,213,196,87,218,13,101,129,175,116,160,22,30,5,83,53,94,171,74,20,226,24,1,207,128,178,221,
27,82,188,133,227,137,56,241,22,188,63,238,154,204,84,50,241,12,79,234,127,241,235,246,178,196,251,124,231,116,114,167,60,229,6,47,39,152,238,243,
29,211,133,238,138,177,120,235,233,169,213,206,58,254,23,5,230,46,237,12,251,68,75,84,226,62,223,47,229,74,68,232,118,104,136,179,43,201,216,150,
135,46,74,162,10,125,192,104,96,130,199,67,55,229,179,139,252,162,178,215,237,62,229,3,36,194,209,200,39,192,34,150,28,250,159,75,1,164,255,61,
146,63,72,196,58,141,56,105,229,3,224,85,40,107,246,118,155,79,166,46,249,90,137,254,21,80,230,220,235,115,9,241,178,58,48,206,197,240,88,191,
59,42,152,62,133,77,125,177,0,224,210,68,24,16,221,152,246,28,85,207,38,1,72,198,246,57,124,172,33,60,77,39,133,232,107,240,38,127,49,185,
129,248,182,255,38,250,124,42,99,233,216,60,65,198,124,35,122,196,240,148,234,41,127,25,2,66,199,132,122,95,171,144,38,20,109,166,179,67,155,135,
143,232,195,62,231,8,50,181,48,55,235,118,192,148,199,58,178,210,78,197,83,30,175,192,41,15,112,15,206,10,118,10,195,184,204,243,112,150,182,175,
28,213,149,101,240,87,5,67,24,146,111,251,43,28,182,228,195,48,64,228,23,255,209,233,170,231,17,51,109,87,131,67,23,255,216,26,228,139,231,62,
207,251,138,81,30,114,121,130,218,168,38,128,220,228,251,180,188,97,215,227,3,208,70,180,217,170,247,199,28,94,4,25,58,144,39,229,183,127,244,242,
121,226,76,207,104,14,215,79,194,201,103,199,19,127,134,241,111,48,232,125,158,39,162,189,201,190,125,208,64,51,58,103,217,118,249,110,79,241,137,72,
154,181,123,78,254,99,158,16,116,201,67,228,195,232,144,221,160,87,243,253,113,159,94,208,234,127,188,113,117,202,240,236,59,235,151,137,152,46,80,81,
118,230,241,252,230,90,109,78,253,169,249,113,191,67,211,5,40,234,111,233,202,46,238,61,112,69,27,11,124,127,220,39,152,241,159,95,165,74,228,183,
63,60,63,238,119,224,114,193,133,183,194,174,97,201,115,185,98,1,241,188,90,137,251,140,50,177,133,165,127,28,249,28,119,49,58,189,125,189,155,113,
159,81,166,216,193,56,45,159,233,35,86,249,123,51,32,61,227,186,240,72,75,88,228,79,83,45,0,224,217,164,177,177,143,81,143,152,251,172,215,9,
5,216,19,189,58,128,222,227,245,112,235,133,242,113,159,129,105,73,196,106,1,58,198,119,111,157,171,202,39,137,251,172,237,0,110,217,32,246,145,205,
211,133,191,108,12,232,199,132,29,18,26,250,60,206,230,63,149,237,83,21,123,127,168,145,191,210,77,225,35,100,234,173,15,41,255,53,183,113,27,127,
5,208,165,171,148,72,40,255,99,79,131,171,126,170,254,17,213,96,60,7,205,173,30,91,253,43,142,11,12,218,215,166,27,141,241,252,174,50,203,137,
56,225,216,137,98,165,199,30,139,124,13,226,26,7,188,64,72,57,239,244,213,71,217,198,79,115,217,36,127,69,118,85,253,251,121,126,220,59,253,107,
11,146,156,219,83,28,156,152,247,249,225,244,63,196,181,79,56,192,27,253,102,228,243,132,71,161,35,239,107,55,50,203,228,78,23,35,95,221,134,84,
92,208,63,72,72,96,139,222,174,141,252,240,150,162,103,210,90,204,92,204,143,249,222,140,159,167,22,225,120,229,55,181,136,196,125,158,157,126,66,244,
127,58,130,237,235,142,238,243,221,201,63,135,254,7,166,219,16,255,247,249,126,187,108,193,241,92,29,207,235,95,70,249,155,125,224,231,229,59,147,190,
18,195,173,252,231,25,201,206,27,181,202,153,231,251,12,92,26,253,116,139,152,58,187,108,188,114,22,232,252,114,217,30,62,121,2,229,201,211,220,141,
11,243,252,203,12,188,94,54,88,53,197,55,0,224,152,233,96,98,214,150,241,99,31,63,114,191,130,167,120,97,103,150,239,219,248,1,192,71,0,216,
241,109,39,23,211,90,139,187,17,219,247,25,19,120,155,80,166,146,203,199,175,151,207,169,152,230,160,191,74,126,37,182,239,51,38,224,54,113,119,48,
120,144,113,117,134,152,172,196,188,149,239,29,164,39,125,140,86,254,62,126,109,242,65,143,75,20,53,18,227,65,27,137,202,140,45,30,246,58,254,203,
68,27,225,49,51,160,8,235,43,97,205,173,124,77,224,117,2,38,188,110,14,6,226,167,156,219,210,158,62,209,4,92,39,98,34,171,131,97,220,128,
243,202,119,73,75,247,89,119,224,182,216,160,201,164,24,209,226,111,197,248,59,114,9,154,110,81,247,89,119,232,182,26,232,117,204,47,77,82,7,194,
126,59,227,207,172,195,187,207,31,205,248,171,11,225,34,36,10,42,188,19,143,101,171,68,95,93,151,249,227,190,160,19,178,101,128,94,236,153,161,51,
124,112,48,185,188,207,143,23,96,186,16,43,67,70,153,230,178,71,189,145,71,244,18,0,204,243,199,122,64,18,40,6,141,149,167,116,110,66,46,245,
63,55,249,4,181,221,227,81,99,68,236,244,51,132,131,50,11,20,34,86,104,62,77,32,247,236,67,34,190,170,240,84,229,134,99,253,239,171,124,146,
134,65,92,254,253,37,142,80,33,173,63,233,154,60,44,242,111,211,210,4,46,56,104,249,212,209,78,67,190,220,231,143,9,122,1,166,37,102,87,2,
131,124,34,84,235,118,86,195,29,206,143,121,63,224,155,245,175,136,40,202,241,86,191,115,119,249,243,125,1,64,107,136,57,173,29,60,170,255,113,43,
167,33,158,129,151,11,184,28,201,37,160,63,207,33,54,5,148,255,60,79,192,12,188,78,219,163,75,192,21,233,244,35,104,136,97,205,243,60,3,51,
240,50,209,164,42,119,208,237,28,37,239,87,236,188,64,231,72,126,23,199,123,62,24,8,44,227,191,92,22,24,196,118,126,21,179,132,185,9,34,156,
73,95,160,225,188,175,252,229,255,229,73,177,81,164,113,87,206,12,205,192,197,202,119,55,103,117,96,125,188,108,246,174,228,139,114,180,248,21,43,76,
132,201,174,230,241,158,221,255,244,116,216,174,156,203,100,95,173,28,163,115,244,189,253,187,31,91,228,223,55,229,87,52,82,210,197,201,209,248,253,215,
163,142,223,108,186,53,2,80,78,25,157,35,84,69,206,119,221,137,205,3,35,0,78,252,172,252,254,5,3,249,101,149,207,79,141,191,151,15,43,159,
101,74,29,164,39,253,108,128,8,229,183,0,253,51,145,199,186,78,119,253,168,145,223,149,77,28,245,6,209,104,252,173,254,209,140,95,132,107,39,117,
38,8,38,179,24,87,249,154,192,101,252,4,222,38,114,171,49,176,110,146,158,137,29,109,196,210,253,99,34,230,85,62,118,15,254,178,150,146,7,215,
36,63,193,131,110,242,47,151,70,105,19,118,67,196,132,218,87,252,185,254,216,166,35,221,239,154,168,203,165,57,153,87,6,130,23,211,75,234,124,1,
113,211,133,150,171,95,116,185,236,147,98,24,250,2,116,143,0,206,227,57,106,158,63,230,5,218,238,78,227,84,235,16,94,234,44,103,113,128,209,138,
154,231,143,153,152,161,70,126,213,143,189,192,194,93,66,119,42,234,190,200,95,160,127,141,71,77,8,139,11,117,140,110,251,51,102,145,47,43,159,77,
130,251,62,203,39,156,138,22,6,237,208,115,29,127,221,68,46,130,228,28,140,61,149,75,39,8,221,121,94,54,87,93,63,168,12,95,157,205,50,4,
109,202,79,131,249,254,152,137,121,229,38,215,52,83,149,79,185,187,61,55,207,21,93,77,23,195,214,108,0,200,251,144,60,45,159,149,59,156,155,197,
175,213,192,21,163,252,136,148,61,51,126,204,243,60,147,139,242,219,124,2,89,249,125,110,158,114,157,212,45,67,204,247,121,38,102,208,76,174,73,113,
73,17,173,14,3,158,155,252,221,114,86,182,172,128,93,86,15,79,79,235,242,136,199,60,63,214,149,105,92,44,18,251,77,243,92,89,46,31,135,76,
19,138,90,86,248,126,159,55,249,245,156,229,222,127,35,136,27,232,244,66,125,204,243,3,120,244,59,107,177,218,159,92,255,149,122,216,7,255,90,205,
254,142,161,89,123,63,91,43,39,91,15,54,176,249,143,251,253,177,202,247,60,31,1,149,32,88,125,180,11,170,254,30,247,249,65,45,208,214,201,223,
0,250,168,62,112,24,185,194,99,254,165,209,188,167,139,155,241,199,14,216,33,0,122,204,247,7,224,86,78,123,51,20,155,139,104,213,193,130,83,242,
137,25,120,180,33,133,205,114,46,207,170,69,192,60,226,30,146,142,41,120,204,235,4,204,192,229,165,172,40,141,11,113,206,82,158,149,207,238,53,158,
147,255,108,60,217,202,231,86,193,80,229,35,119,96,244,132,124,206,192,229,5,189,252,197,138,150,163,212,210,115,227,223,245,179,172,164,37,64,178,162,
207,54,139,38,72,19,100,79,248,232,72,63,152,202,238,128,137,131,192,95,199,132,177,110,179,143,86,126,179,64,73,224,178,202,119,83,160,128,161,143,
67,94,235,248,47,85,126,13,247,16,184,21,150,234,96,208,201,63,212,255,99,214,99,145,108,228,55,105,106,133,128,222,26,31,149,91,69,132,171,132,
22,101,163,64,2,184,43,103,147,143,61,33,113,243,128,87,56,114,9,194,23,54,219,135,237,30,147,83,254,180,112,51,102,252,90,198,191,64,135,43,
246,98,152,200,139,136,204,20,183,241,95,128,133,251,153,94,246,201,221,220,149,82,69,77,3,7,134,113,42,206,60,127,92,182,197,243,250,90,23,90,
37,254,202,158,194,196,214,141,108,125,72,37,221,72,23,208,188,201,231,203,171,137,226,161,105,176,181,3,220,201,102,122,216,154,135,0,247,63,230,199,
99,149,175,151,215,205,133,104,228,179,212,211,157,192,53,156,101,142,133,175,235,31,175,251,14,223,129,157,185,199,67,33,180,141,251,252,46,139,255,177,
72,126,108,250,111,162,132,91,157,19,41,227,106,214,89,222,90,37,27,248,210,44,0,206,243,124,1,31,251,252,190,16,109,20,216,93,49,211,12,158,
7,131,215,102,25,62,30,168,198,237,101,93,156,106,139,32,101,41,228,61,23,174,143,219,244,83,188,232,103,223,188,175,47,149,147,174,117,108,101,55,
4,117,204,37,207,12,220,195,221,43,46,220,148,127,121,173,33,236,61,157,166,5,184,109,214,223,219,38,39,91,150,43,104,222,52,83,45,3,12,61,
217,202,119,110,12,35,0,221,172,204,251,62,248,229,87,111,57,55,0,109,46,174,217,183,45,135,65,212,143,77,254,58,248,173,3,3,27,203,191,3,
116,110,215,98,238,123,149,73,158,228,242,253,143,249,241,128,218,193,191,188,192,114,246,77,44,126,141,80,121,148,76,196,139,231,49,223,63,128,86,254,
98,118,176,121,140,52,69,138,108,244,31,68,152,251,183,112,242,237,204,170,3,184,43,0,101,202,82,153,121,89,212,254,177,142,92,155,114,26,119,186,
117,189,208,58,72,251,21,111,230,170,208,246,17,31,243,253,3,250,168,242,241,128,94,94,60,232,39,124,4,0,71,5,254,0,62,230,123,43,121,249,
128,87,23,39,108,142,93,238,246,179,49,88,81,156,106,139,234,174,242,247,95,15,172,141,65,170,41,110,180,207,106,159,131,8,88,192,164,230,242,105,
227,132,251,179,150,15,151,114,139,1,110,150,167,241,113,55,75,127,6,47,147,107,197,95,209,39,201,194,95,35,159,75,204,229,41,249,124,110,252,167,
228,187,91,136,17,182,97,207,229,99,36,63,106,62,154,251,48,143,145,124,218,5,196,245,171,73,110,97,24,95,55,46,117,160,127,223,148,167,142,31,
133,33,64,79,28,107,242,113,255,248,112,227,191,20,119,115,110,51,254,69,254,194,61,243,184,106,135,120,220,213,201,247,173,114,216,0,148,203,58,126,
57,128,158,235,255,99,87,206,163,81,78,39,127,125,145,27,81,192,105,85,81,27,196,240,57,253,139,45,105,228,235,209,44,78,131,0,216,152,57,2,
224,107,149,223,70,72,232,42,188,65,124,220,63,140,245,159,72,147,159,179,136,85,11,176,180,246,195,109,80,123,52,254,101,225,61,188,124,180,139,115,
221,68,180,214,122,67,12,101,252,8,2,192,227,254,104,231,119,9,181,51,226,16,216,166,245,1,128,110,81,175,167,246,70,13,183,56,247,249,53,228,
133,3,88,21,64,87,112,230,56,239,221,13,216,149,255,81,229,27,11,109,21,35,147,22,13,168,43,37,151,245,49,62,238,31,237,1,140,201,148,204,
54,151,255,54,171,136,187,3,177,194,133,18,66,67,226,99,85,78,181,15,152,90,95,200,161,243,117,23,139,149,1,229,42,223,215,243,44,207,127,220,
31,78,57,236,45,143,57,29,215,87,161,109,50,118,107,150,144,182,187,161,63,238,15,7,29,150,241,55,7,175,24,200,7,200,230,118,224,138,14,43,
24,34,132,42,255,3,248,216,84,132,139,23,14,187,88,233,211,60,26,168,103,166,117,110,206,117,181,43,191,43,237,240,0,122,155,95,181,60,250,101,
195,3,130,100,132,123,249,180,109,163,220,228,238,14,42,55,92,232,224,166,238,243,66,255,183,131,255,88,19,35,97,235,209,173,235,187,239,221,199,204,
232,14,96,52,23,38,180,202,249,216,229,211,170,221,29,119,251,139,60,230,174,209,167,26,48,87,7,191,203,95,131,126,54,81,164,7,184,171,109,152,
103,218,230,63,242,109,254,213,174,156,53,34,199,232,146,28,118,187,128,228,124,119,183,111,43,215,207,58,248,134,233,51,233,211,45,238,220,63,204,119,
4,23,160,155,171,208,212,170,189,38,23,185,115,81,45,0,93,179,30,8,204,119,115,3,131,213,210,242,136,143,72,237,180,246,190,34,254,138,206,81,
176,202,71,146,37,88,107,108,166,12,92,215,153,13,237,219,162,255,113,227,132,143,88,62,187,252,225,189,121,11,91,249,161,119,129,38,99,234,99,33,
207,60,176,51,132,95,219,156,135,141,252,11,39,223,5,72,219,117,202,31,155,116,227,85,76,241,75,16,206,207,219,72,250,249,255,143,124,125,74,190,
77,108,55,232,112,131,233,179,208,113,231,207,140,191,6,92,58,244,185,140,223,183,72,26,203,231,196,62,92,194,124,252,101,70,227,32,113,63,17,59,
201,92,12,28,35,253,119,242,119,253,99,145,239,43,152,217,155,206,213,128,6,243,203,10,238,217,109,176,50,171,73,145,218,41,195,221,46,208,57,190,
187,124,90,38,166,227,6,214,195,108,147,47,139,146,212,235,127,63,186,24,36,136,179,231,30,22,253,95,102,177,90,93,211,96,209,78,65,123,52,122,
224,203,166,72,206,202,199,229,161,9,184,108,249,57,104,206,173,70,75,173,254,93,28,160,41,175,177,232,124,157,244,71,181,144,173,245,111,6,111,14,
96,78,117,91,173,195,110,58,46,237,136,103,177,206,5,224,99,189,64,233,181,153,229,70,190,178,249,117,123,152,219,60,180,202,41,32,30,31,251,1,
230,94,225,195,170,168,154,105,191,126,122,75,218,156,97,143,199,126,22,54,62,222,42,214,161,135,151,169,61,23,213,174,158,61,203,171,93,60,36,52,
127,180,0,168,116,227,111,85,212,44,158,118,220,98,23,185,174,232,112,126,88,190,170,53,164,29,116,176,142,98,7,104,61,122,38,201,249,209,159,238,
14,90,169,61,224,209,14,184,174,158,112,243,146,196,42,191,218,159,139,5,88,203,44,52,102,193,102,190,177,77,12,51,247,179,111,0,238,1,11,16,
213,77,113,35,223,231,236,57,225,45,64,44,85,190,71,135,180,250,119,211,90,173,44,123,12,196,246,67,33,52,207,232,186,55,150,214,74,76,113,4,
0,206,215,237,229,115,205,236,110,219,206,52,139,65,176,115,218,106,134,107,36,132,253,97,224,228,115,54,41,70,170,100,65,74,162,71,1,207,192,114,
110,227,71,235,218,237,175,61,217,138,181,76,190,59,101,140,241,89,56,128,25,125,182,167,5,184,225,202,169,84,72,120,172,236,246,77,51,35,58,35,
141,74,209,172,116,19,191,109,229,151,221,183,190,215,8,42,234,250,116,151,132,29,132,106,201,133,153,34,172,242,73,226,110,162,58,28,189,130,159,86,
75,202,180,102,191,106,9,119,67,207,187,76,122,102,116,168,197,15,126,9,145,101,219,194,186,139,81,254,153,6,66,141,252,214,254,179,85,254,242,59,
238,7,245,238,60,168,46,96,3,222,184,171,165,108,191,95,202,173,245,5,77,147,175,65,218,73,191,238,17,24,8,18,40,247,130,1,195,253,27,200,
39,144,54,186,57,45,159,8,246,24,9,242,62,100,232,159,27,63,187,61,204,114,95,44,50,195,50,0,61,33,159,145,141,88,229,71,147,27,214,165,
240,72,255,246,116,7,23,253,151,32,8,195,224,142,47,91,203,203,32,176,224,229,79,235,252,246,101,6,138,238,145,101,182,57,50,27,58,221,215,56,
127,217,175,174,104,248,242,193,84,123,229,68,232,138,224,101,213,143,74,83,202,188,246,69,101,124,180,208,21,116,199,227,95,127,191,222,151,8,201,222,
76,182,49,208,244,89,254,182,175,188,218,184,99,99,166,81,184,219,80,224,142,87,240,165,143,96,48,12,2,184,213,229,92,139,117,250,90,249,186,175,
18,94,107,162,218,242,207,130,8,131,125,29,147,138,83,61,201,237,12,40,203,127,252,98,83,128,40,246,129,139,100,79,179,141,82,116,208,118,5,112,
247,138,44,223,134,225,145,224,161,1,244,175,196,237,250,10,247,218,196,137,192,148,87,171,119,69,29,85,102,180,185,90,249,181,83,228,251,145,100,23,
73,64,226,183,239,39,217,162,159,182,34,168,228,133,40,6,157,211,115,195,1,0,34,121,135,203,28,184,216,142,100,121,69,205,186,35,58,215,174,46,
206,178,1,8,118,0,142,227,41,166,185,220,221,249,165,59,58,92,0,202,62,120,213,180,8,183,44,21,181,231,8,73,135,74,226,110,0,130,232,178,
13,167,14,198,193,7,0,109,223,11,6,201,9,133,40,160,154,245,175,206,136,185,45,198,16,195,25,232,204,77,57,43,64,217,229,239,227,103,36,223,
38,176,170,243,91,252,135,178,109,225,93,63,59,201,162,181,116,130,204,229,183,39,81,61,197,140,124,174,79,185,83,86,63,27,198,101,208,150,195,116,
167,38,18,244,217,60,130,248,5,246,98,77,54,247,177,91,213,49,54,113,78,249,173,125,43,228,66,8,42,64,183,54,11,151,50,150,217,243,134,254,
112,44,251,68,79,236,147,230,181,122,242,41,202,98,103,159,141,95,177,230,14,160,128,152,136,172,188,59,2,15,46,201,7,49,239,176,3,116,96,210,
224,118,15,14,193,9,65,90,14,116,15,236,108,235,147,154,120,4,112,130,144,2,173,17,101,39,127,155,2,94,202,151,105,47,230,41,9,204,101,7,
122,208,177,2,197,31,45,44,196,4,150,95,244,143,82,190,119,172,173,124,22,98,145,63,253,82,29,152,114,148,165,227,198,111,84,223,29,189,133,92,
198,223,142,185,124,70,190,143,233,91,249,181,88,171,121,80,156,229,146,203,207,198,143,242,75,77,49,42,254,194,7,118,30,139,90,253,163,117,217,15,
228,47,62,146,122,79,134,41,31,220,231,29,178,151,63,253,178,198,177,75,213,18,15,26,63,160,139,179,119,184,127,91,63,152,54,253,148,238,154,21,
87,237,196,134,242,100,83,126,103,231,87,59,52,89,228,191,252,178,58,96,83,84,73,18,90,185,166,235,148,60,174,106,160,207,34,255,235,47,235,204,
94,142,22,103,183,191,20,66,147,66,16,218,247,23,127,97,1,174,192,5,154,192,114,176,248,233,238,188,176,135,58,203,230,93,108,246,1,120,89,79,
167,111,172,138,194,93,224,239,183,179,100,106,21,190,205,111,33,245,243,14,13,249,178,61,130,81,189,10,157,71,97,141,79,97,59,248,125,137,2,63,
215,147,233,173,145,159,196,171,157,199,88,179,146,234,180,90,21,237,227,223,46,62,239,87,145,216,199,193,227,197,207,230,41,156,170,126,212,92,74,168,
254,238,246,32,133,55,96,124,12,64,220,167,64,63,211,245,223,152,82,211,6,248,197,179,234,103,155,214,85,242,134,30,22,253,123,55,253,75,175,127,
235,136,182,217,44,129,242,55,205,151,133,217,255,217,87,18,176,223,197,94,62,217,213,42,180,78,81,1,166,237,119,254,76,116,55,48,76,149,236,48,
165,89,54,159,75,123,17,205,190,179,90,104,184,238,223,159,233,238,37,93,246,90,179,96,124,242,5,77,21,144,219,98,220,23,231,180,204,197,47,84,
215,34,198,170,200,151,150,209,243,26,6,247,239,51,59,109,235,159,29,126,19,56,245,137,106,54,93,187,247,232,138,121,196,190,62,11,170,3,95,139,
34,216,85,229,53,119,188,24,124,82,252,224,185,14,126,137,70,255,92,172,151,21,93,137,101,219,122,249,3,177,62,165,46,203,66,22,112,34,245,243,
198,220,87,7,181,117,164,77,54,14,219,244,197,62,216,238,95,1,19,86,251,201,166,245,246,254,217,53,152,101,16,143,242,78,123,169,175,176,218,31,
254,67,105,103,151,167,170,55,43,53,179,139,53,227,223,182,192,68,240,31,204,245,118,161,203,206,120,255,54,190,74,85,62,75,163,252,137,216,199,63,
168,1,232,142,45,83,230,91,182,96,17,173,252,101,252,107,13,64,112,3,220,243,172,124,105,183,193,110,38,138,254,177,202,247,196,88,35,191,154,33,
22,5,232,159,129,131,49,136,6,178,218,181,116,252,45,195,234,81,120,230,245,26,3,68,43,127,155,236,66,184,84,63,11,164,58,249,58,43,127,121,
196,90,132,173,210,29,126,81,141,46,243,241,35,145,223,198,118,214,146,200,209,69,116,1,107,238,161,213,170,255,229,59,141,252,98,205,202,249,197,99,
64,213,6,221,86,24,180,50,16,45,73,159,2,184,100,241,12,228,99,145,223,123,191,169,138,232,0,162,138,13,91,59,249,123,155,215,210,161,103,70,
109,1,218,132,156,186,150,218,89,110,78,199,2,124,217,186,96,77,201,43,176,51,204,190,18,43,66,159,59,64,95,24,160,183,13,218,14,148,211,23,
38,176,75,151,119,103,228,196,218,101,226,203,6,61,157,102,134,0,61,162,175,154,41,152,214,123,20,215,211,235,197,84,170,116,112,182,63,105,58,227,
211,201,95,88,250,186,75,167,193,250,108,103,54,224,38,217,250,21,245,128,44,166,2,250,58,112,35,237,61,77,33,250,223,3,59,251,25,223,118,249,
160,125,5,70,154,231,136,53,55,139,127,90,206,206,66,119,180,95,34,31,140,182,151,104,171,171,68,249,156,150,177,87,253,175,136,77,77,79,133,134,
20,16,195,42,166,142,183,226,62,5,11,131,88,218,54,211,123,10,144,185,48,213,214,79,27,210,161,48,155,226,245,17,106,198,191,207,221,203,158,162,
195,190,62,219,151,17,55,188,0,91,116,181,174,255,154,114,73,53,149,12,197,92,206,211,196,100,136,140,251,47,180,7,241,186,62,139,162,230,54,83,
140,209,43,128,70,56,248,230,240,93,91,76,23,54,45,152,42,185,243,222,53,216,244,30,181,53,11,254,88,39,39,180,235,63,184,71,178,189,156,199,
169,29,65,60,164,70,45,218,249,197,166,31,85,55,192,84,243,55,210,20,196,75,27,229,176,217,188,173,124,198,53,250,141,126,76,36,217,88,254,98,
148,227,216,1,78,220,107,120,252,21,135,236,92,222,36,213,205,69,101,55,215,101,215,63,31,251,5,243,234,122,255,51,106,156,211,167,234,109,146,105,
54,47,89,192,125,252,8,58,201,62,33,159,160,219,89,203,43,92,202,91,65,68,111,211,102,104,4,135,86,116,64,54,83,139,105,41,197,97,225,231,
229,135,220,121,32,31,207,201,103,150,20,216,64,135,69,62,11,21,93,66,6,156,213,79,200,61,111,244,243,178,7,208,37,252,5,115,58,2,136,77,
106,87,47,127,143,0,208,151,234,54,215,201,210,146,172,137,126,104,15,200,117,252,235,149,204,125,169,116,215,86,200,142,95,67,253,236,242,215,139,216,
182,193,215,106,102,178,67,255,54,178,118,52,126,238,227,103,16,94,80,151,21,156,132,68,90,0,106,79,151,9,177,124,108,224,184,13,2,88,128,110,
121,50,214,146,223,22,189,77,91,73,66,27,1,43,117,101,154,54,201,59,229,15,68,203,6,42,209,248,39,26,7,160,193,4,236,104,20,238,17,30,
139,216,84,106,78,142,29,63,249,82,246,8,70,141,195,176,223,86,230,246,105,199,141,177,250,72,117,138,151,3,24,223,176,58,24,29,61,223,189,66,
110,220,74,7,176,214,197,195,165,240,20,47,53,194,96,209,91,139,36,134,147,235,233,49,110,89,76,128,128,247,181,89,173,241,180,109,146,32,225,137,
213,216,175,88,25,226,133,161,228,206,192,233,139,85,17,108,215,215,30,157,20,79,15,179,208,208,255,133,59,103,183,166,11,191,116,27,45,15,118,153,
90,142,69,114,143,65,201,210,118,135,124,219,210,237,220,18,165,201,153,17,163,156,156,10,32,26,7,6,155,252,157,196,189,180,11,210,118,37,119,150,
173,197,253,12,217,1,130,44,178,157,151,110,117,21,193,221,252,189,153,56,133,236,140,97,248,54,140,178,140,95,205,85,18,155,143,68,171,138,54,179,
78,38,79,201,178,254,155,102,22,251,176,35,208,160,209,19,233,163,193,140,202,201,138,7,160,45,64,89,244,227,210,138,214,92,59,131,110,155,109,133,
148,59,111,99,47,219,248,73,154,155,31,169,202,103,181,145,4,57,240,80,28,6,229,106,72,39,131,209,177,233,191,38,255,44,185,124,175,77,223,57,
11,106,21,208,183,158,218,216,192,220,150,103,103,154,25,108,93,230,138,205,255,233,11,225,74,143,254,91,253,131,83,67,44,168,75,242,44,134,55,17,
34,215,162,117,35,27,88,178,42,127,209,143,187,169,122,47,146,126,181,109,87,130,56,97,188,185,54,118,0,156,0,177,132,169,243,10,115,242,125,13,
253,78,207,195,185,166,5,44,141,252,252,70,246,184,28,180,173,98,42,27,61,207,149,152,223,188,59,112,2,247,241,227,232,122,138,216,105,9,136,255,
37,124,180,140,159,255,15,187,105,1,251,84,49,77,107,0,0,0,0,73,69,78,68,174,66,96,130,
};

static const unsigned char SHADER_PICTURE_7[] = {
137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,64,0,0,0,64,8,6,0,0,0,170,105,113,222,0,0,0,146,73,68,65,
84,120,218,237,219,217,21,131,48,16,4,65,201,200,71,254,209,130,15,112,32,93,27,66,189,158,207,157,107,140,107,132,111,189,70,251,0,60,21,0,
192,4,0,152,128,2,0,100,1,30,10,80,0,0,0,101,128,187,2,20,208,6,88,10,80,64,27,96,83,128,2,218,0,55,5,196,1,166,9,40,
0,64,249,234,11,0,144,7,88,23,128,56,192,169,128,56,192,207,4,20,208,6,248,42,64,1,109,128,143,2,20,208,6,120,43,64,1,0,0,148,
1,14,5,40,0,64,26,96,87,0,0,19,0,96,2,10,200,222,172,191,207,255,1,176,199,32,3,8,210,14,73,0,0,0,0,73,69,78,68,174,
66,96,130,
};

static const unsigned char SHADER_PICTURE_8[] = {
137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,64,0,0,0,64,8,6,0,0,0,170,105,113,222,0,0,1,60,73,68,65,
84,120,218,237,219,81,142,131,48,12,4,80,167,242,45,123,255,107,120,250,133,180,221,165,16,178,161,96,207,228,155,82,230,197,9,194,82,218,211,12,
70,60,220,204,172,145,134,199,2,192,136,128,159,21,176,140,7,73,248,248,189,4,152,16,98,109,15,96,65,136,79,155,224,39,132,86,104,189,199,214,
91,96,109,180,66,149,16,123,175,193,173,145,185,18,176,19,190,11,32,115,37,68,199,53,222,123,179,76,149,128,206,240,135,0,50,85,66,28,184,214,
143,222,252,81,40,252,16,192,157,17,98,224,55,62,250,103,237,70,123,2,108,252,147,182,4,128,93,1,112,151,175,200,255,54,51,124,198,67,180,164,
225,167,1,92,129,48,171,141,229,51,31,170,37,11,63,29,224,27,8,179,27,152,44,77,160,239,85,192,89,149,112,86,235,154,190,2,4,32,0,1,
8,64,0,2,16,128,0,4,32,0,1,8,64,0,2,16,128,0,4,192,54,78,235,9,66,21,64,90,1,96,6,0,115,5,128,121,9,128,121,15,
200,126,216,192,43,4,199,85,0,21,142,154,12,1,132,213,25,206,28,254,16,0,18,133,199,25,0,213,102,190,27,0,137,195,99,6,64,213,153,223,
5,64,161,240,24,1,168,62,243,155,0,44,225,87,1,152,194,255,1,96,11,255,6,192,122,132,220,153,195,155,153,189,0,97,20,56,10,116,27,155,
208,0,0,0,0,73,69,78,68,174,66,96,130,
};

static const struct { const char* name; const unsigned char* data; size_t size; } SHADER_PICTURES[] = {
	{ "crt-newpixie-frame", SHADER_PICTURE_0, sizeof(SHADER_PICTURE_0) },
	{ "dot-cross-mask", SHADER_PICTURE_1, sizeof(SHADER_PICTURE_1) },
	{ "dot-diagonal-mask", SHADER_PICTURE_2, sizeof(SHADER_PICTURE_2) },
	{ "dot-mask", SHADER_PICTURE_3, sizeof(SHADER_PICTURE_3) },
	{ "lcd1x-mask", SHADER_PICTURE_4, sizeof(SHADER_PICTURE_4) },
	{ "lut-trinitron-composite", SHADER_PICTURE_5, sizeof(SHADER_PICTURE_5) },
	{ "lut-trinitron-rgb", SHADER_PICTURE_6, sizeof(SHADER_PICTURE_6) },
	{ "scanlines-abs-mask", SHADER_PICTURE_7, sizeof(SHADER_PICTURE_7) },
	{ "zfast-lcd-mask", SHADER_PICTURE_8, sizeof(SHADER_PICTURE_8) },
};
