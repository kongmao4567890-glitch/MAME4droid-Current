// license:GPL-3.0+
// copyright-holders:Robert Broglia, contributors of the Chinese version
/***************************************************************************

    emu_effects.cpp

    The display filters of the EX emulators in the version of the same
    translator, see emu_effects.h.

***************************************************************************/

#include "emu_effects.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <map>
#include <string>

#ifdef __ANDROID__
#include <android/log.h>
#define EFFECT_LOG(...) __android_log_print(ANDROID_LOG_DEBUG, "emu_effects", __VA_ARGS__)
#else
#include <cstdio>
#define EFFECT_LOG(...) (std::printf(__VA_ARGS__), std::printf("\n"))
#endif

namespace {

#include "emu_shaders.ipp"

constexpr int MAX_PASSES = 6;               // the last one is for what is laid over
constexpr int MAX_INPUTS = 4;

struct effect_pass
{
	const char *vertex, *fragment;
	int scale_x = 1, scale_y = 1;
	const char *defines = "";
	bool to_display = false;                // as large as the screen is shown
	bool linear = false;                    // how the result is read
	bool feedback = false;                  // reads its own result of the last frame
	const char *picture = nullptr;
	bool supersample = false;               // twice as large as it is shown
	bool tiled = false;
	bool fallback = false;                  // there is a simpler version of the shaders
};

struct effect_info
{
	int id;
	std::vector<effect_pass> passes;
};

constexpr const char *V = "filter-v";

effect_pass at_display(const char *fragment, const char *defines = "")
{
	effect_pass p{ V, fragment, 3, 3, defines };
	p.to_display = true;
	return p;
}

effect_pass at_source(const char *fragment, const char *defines = "") { return effect_pass{ V, fragment, 1, 1, defines }; }

effect_pass with_tile(const char *fragment, const char *picture, const char *defines = "")
{
	effect_pass p(at_display(fragment, defines));
	p.picture = picture;
	p.tiled = true;
	return p;
}

effect_pass with_picture(effect_pass p, const char *picture)
{
	p.picture = picture;
	return p;
}

effect_pass linear(effect_pass p)
{
	p.linear = true;
	return p;
}

std::vector<effect_info> make_effects()
{
	effect_pass hq2x{ "hq2x-v", "hq2x-f", 2, 2 }, scale2x{ "scale2x-v", "scale2x-f", 2, 2 };
	hq2x.fallback = scale2x.fallback = true;
	effect_pass scanlines(at_display("crt-scanlines-f"));
	scanlines.supersample = true;
	effect_pass sabr(at_display("sabr-f"));
	sabr.vertex = "sabr-v";
	effect_pass geom(at_display("crt-geom-f")), geom_curved(at_display("crt-geom-f", "#define CURVATURE 1.0\n"));
	geom.vertex = geom_curved.vertex = "crt-geom-v";
	effect_pass const blur_h(linear(at_source("crt-glow-blur-f", "#define BLUR_HORIZONTAL\n"))), blur_v(linear(at_source("crt-glow-blur-f", "#define BLUR_VERTICAL\n")));
	effect_pass accum(at_source("newpixie-accum-f"));
	accum.feedback = true;
	effect_pass const ghost(linear(at_display("newpixie-blur-f")));
	auto const ntsc =
			[] (const char *quality)
			{
				effect_pass p0(linear(at_source("ntsc-adaptive-p0-f", quality)));
				p0.scale_x = 4;
				return std::vector<effect_pass>{ p0, at_display("ntsc-adaptive-p1-f", quality) };
			};
	effect_pass sharpen_xbr{ V, "super-xbr-p1-f", 2, 2 };

	return {
			{ 1, { hq2x } },
			{ 2, { scale2x } },
			{ 3, { { "direct-v", "direct-f", 2, 2 } } },
			{ 4, { { "direct-v", "direct-f", 3, 3 } } },
			{ 5, { { "direct-v", "direct-f", 4, 4 } } },
			{ 6, { at_display("sharp-bilinear-f") } },
			{ 7, { scanlines } },
			{ 8, { at_display("crt-lottes-f") } },
			{ 9, { at_display("crt-lottes-f", "#define CRT_LOTTES_FAST\n") } },
			{ 10, { at_display("dot-clear-f") } },
			{ 11, { at_display("aperture-grille-f") } },
			{ 12, { at_display("slot-mask-f") } },
			{ 13, { { V, "lcd-grid-f", 4, 4 } } },
			{ 14, { { V, "pixel-grid-f", 3, 3 } } },
			{ 15, { at_display("composite-f") } },
			{ 16, { { "xbr-v", "xbr-f", 2, 2 } } },
			{ 17, { sabr } },
			{ 18, { { "natural-vision-v", "natural-vision-f" } } },
			{ 19, { geom } },
			{ 20, { geom_curved } },
			{ 21, { with_tile("dot-f", "dot-mask") } },
			{ 22, { with_tile("dot-f", "dot-diagonal-mask", "#define DOT_DIAGONAL\n") } },
			{ 23, { with_tile("dot-f", "dot-cross-mask", "#define DOT_CROSS\n") } },
			{ 24, { at_display("hq4x-f") } },
			{ 25, { at_display("cartoon-f") } },
			{ 26, { at_display("aa-f") } },
			{ 27, { at_display("quilez-f") } },
			{ 28, { with_tile("zfast-lcd-f", "zfast-lcd-mask") } },
			{ 29, { with_tile("lcd1x-f", "lcd1x-mask") } },
			{ 30, { at_display("bloom-f") } },
			{ 31, { at_display("crt-lottes-f", "#define CRT_LOTTES_FLAT_BLOOM\n") } },
			{ 32, { at_display("crt-hyllian-f") } },
			{ 33, { at_display("ddt-f") } },
			{ 34, { at_display("xbr-lv2-f") } },
			{ 35, { at_display("pixellate-f") } },
			{ 36, { at_display("scanlines-dolphin-f") } },
			{ 37, { at_display("calibrator-f") } },
			{ 38, { at_source("brightness-f") } },
			{ 39, { at_source("gamma-f") } },
			{ 40, { at_source("sharpen-f") } },
			{ 41, { at_source("flip-f") } },
			{ 42, { at_display("crt-lottes-2018-f") } },
			{ 43, { accum, ghost, at_display("newpixie-f") } },
			{ 44, { accum, ghost, with_picture(at_display("newpixie-f", "#define USE_FRAME\n"), "crt-newpixie-frame") } },
			{ 45, { at_source("daltonize-f", "#define DALTONIZE_TYPE 0\n") } },
			{ 46, { at_source("daltonize-f", "#define DALTONIZE_TYPE 1\n") } },
			{ 47, { at_source("daltonize-f", "#define DALTONIZE_TYPE 2\n") } },
			{ 48, { at_display("deband-f") } },
			{ 49, { at_display("film-grain-f") } },
			{ 50, { with_picture(at_source("lut-f"), "lut-trinitron-rgb") } },
			{ 51, { with_picture(at_source("lut-f"), "lut-trinitron-composite") } },
			{ 52, { with_tile("scanlines-abs-f", "scanlines-abs-mask") } },
			{ 53, { at_source("fxaa-f") } },
			{ 54, { at_source("super-xbr-p0-f"), sharpen_xbr, at_source("super-xbr-p2-f"), at_display("super-xbr-jinc2-f") } },
			{ 55, { at_display("bicubic-f", "#define BICUBIC_B (1.0/3.0)\n#define BICUBIC_C (1.0/3.0)\n") } },
			{ 56, { at_display("bicubic-f", "#define BICUBIC_B 0.0\n#define BICUBIC_C 0.5\n") } },
			{ 57, { at_display("bicubic-f", "#define BICUBIC_B 1.0\n#define BICUBIC_C 0.0\n") } },
			{ 58, { at_display("bicubic-f", "#define BICUBIC_B 0.0\n#define BICUBIC_C 0.0\n") } },
			{ 59, ntsc("#define NTSC_QUALITY 0.0\n") },
			{ 60, ntsc("#define NTSC_QUALITY 1.0\n") },
			{ 61, ntsc("#define NTSC_QUALITY 2.0\n") },
			{ 62, { at_display("crt-tv-f") } },
			{ 63, { at_display("crt-tv-f", "#define CRT_TV_SOFT\n") } },
			{ 64, { at_display("crt-tv-f", "#define CRT_TV_SHARP\n") } },
			{ 65, { blur_h, blur_v, at_display("crt-curved-f") } },
			{ 66, { blur_h, blur_v, at_display("crt-curved-f", "#define CRT_CURVED_FLAT\n") } } };
}

const char *text_of(const std::string& name)
{
	for (auto const &t : SHADER_TEXTS)
	{
		if (name == t.name)
			return t.text;
	}
	return nullptr;
}

GLuint compile(GLenum type, const std::string& text)
{
	GLuint const shader = glCreateShader(type);
	const char *const source = text.c_str();
	glShaderSource(shader, 1, &source, nullptr);
	glCompileShader(shader);
	GLint ok = GL_FALSE;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	if (!ok)
	{
		char log[1024] = "";
		glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
		EFFECT_LOG("shader: %s", log);
		glDeleteShader(shader);
		return 0;
	}
	return shader;
}

GLuint make_program(const std::string& vertex, const std::string& fragment)
{
	GLuint const v = compile(GL_VERTEX_SHADER, vertex), f = compile(GL_FRAGMENT_SHADER, fragment);
	GLuint program = 0;
	if (v && f)
	{
		program = glCreateProgram();
		glAttachShader(program, v);
		glAttachShader(program, f);
		glBindAttribLocation(program, 0, "pos");
		glBindAttribLocation(program, 1, "texUV");
		glLinkProgram(program);
		GLint ok = GL_FALSE;
		glGetProgramiv(program, GL_LINK_STATUS, &ok);
		if (!ok)
		{
			char log[1024] = "";
			glGetProgramInfoLog(program, sizeof(log), nullptr, log);
			EFFECT_LOG("program: %s", log);
			glDeleteProgram(program);
			program = 0;
		}
	}
	if (v)
		glDeleteShader(v);
	if (f)
		glDeleteShader(f);
	return program;
}

GLuint program_of(const effect_pass& pass)
{
	for (int simple = 0; simple < (pass.fallback ? 2 : 1); simple++)
	{
		std::string const prefix(simple ? "fallback-" : "");
		const char *const v = text_of(prefix + pass.vertex), *const f = text_of(prefix + pass.fragment);
		if (!v || !f)
			continue;
		GLuint const program = make_program(
				std::string("#version 300 es\n#define POS pos\nin vec4 pos;\n") + v,
				std::string("#version 300 es\nout mediump vec4 FRAGCOLOR;\n#define TEXTURE texture\nuniform sampler2D TEX;\n") + pass.defines + f);
		if (program)
			return program;
	}
	return 0;
}


// ---------------------------------------------------------------- what can be laid over

constexpr uint32_t shade(uint8_t a) { return uint32_t(a) << 24; }
constexpr uint32_t RED = 0xff0000ff, GREEN = 0xff00ff00, BLUE = 0xffff0000, BLACK = 0xff000000; // (bytes in the order RGBA)
constexpr uint8_t LINE = 0xb0;

constexpr uint32_t SCANLINES[] = { shade(0x00), shade(0xff) };
constexpr uint32_t LCD[] = {
		shade(0xe6), shade(0xe6), shade(0xe6), shade(0xe6), shade(0xe6), shade(0xe6), shade(0xe6), shade(0xe6),
		shade(0xe6), shade(0xe6), shade(0x6f), shade(0x6f), shade(0x6f), shade(0x6f), shade(0x6f), shade(0x6f),
		shade(0xe6), shade(0x6f), shade(0x33), shade(0x00), shade(0x00), shade(0x00), shade(0x00), shade(0x00),
		shade(0xe6), shade(0x6f), shade(0x00), shade(0x00), shade(0x00), shade(0x00), shade(0x00), shade(0x00),
		shade(0xe6), shade(0x6f), shade(0x00), shade(0x00), shade(0x00), shade(0x00), shade(0x00), shade(0x00),
		shade(0xe6), shade(0x6f), shade(0x00), shade(0x00), shade(0x00), shade(0x00), shade(0x00), shade(0x00),
		shade(0xe6), shade(0x6f), shade(0x00), shade(0x00), shade(0x00), shade(0x00), shade(0x00), shade(0x00),
		shade(0xe6), shade(0x6f), shade(0x00), shade(0x00), shade(0x00), shade(0x00), shade(0x00), shade(0x00) };
constexpr uint32_t PIXEL_GRID[] = {
		shade(LINE), shade(LINE), shade(LINE), shade(LINE),
		shade(LINE), shade(0), shade(0), shade(0),
		shade(LINE), shade(0), shade(0), shade(0),
		shade(LINE), shade(0), shade(0), shade(0) };
constexpr uint32_t GRILLE[] = { RED, GREEN, BLUE, RED, GREEN, BLUE, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK };
constexpr uint32_t MASK[] = {
		RED, RED, GREEN, GREEN, BLUE, BLUE,
		RED, RED, GREEN, GREEN, BLUE, BLUE,
		BLACK, BLACK, BLACK, BLACK, BLACK, BLACK,
		BLACK, BLACK, BLACK, BLACK, BLACK, BLACK,
		GREEN, BLUE, BLUE, RED, RED, GREEN,
		GREEN, BLUE, BLUE, RED, RED, GREEN,
		BLACK, BLACK, BLACK, BLACK, BLACK, BLACK,
		BLACK, BLACK, BLACK, BLACK, BLACK, BLACK };

struct overlay_info { const uint32_t *pixels; int width, height; bool mirrored, multiplies; };
constexpr overlay_info OVERLAYS[] = {
		{ },
		{ SCANLINES, 1, 2, false, false }, { SCANLINES, 1, 2, false, false },
		{ LCD, 8, 8, true, false },
		{ MASK, 6, 8, false, true }, { MASK, 6, 8, false, true },
		{ GRILLE, 3, 4, false, true }, { GRILLE, 3, 4, false, true },
		{ PIXEL_GRID, 4, 4, false, false } };

const char *const OVERLAY_VERTEX =
		"#version 300 es\n"
		"in vec4 pos;\nin vec2 texUV;\nuniform vec2 repeat;\nout highp vec2 at;\nout highp vec2 over;\n"
		"void main() { at = texUV; over = texUV * repeat; gl_Position = pos; }\n";
const char *const OVERLAY_FRAGMENT =
		"#version 300 es\n"
		"precision highp float;\nin highp vec2 at;\nin highp vec2 over;\nuniform sampler2D TEX;\nuniform sampler2D IMAGE;\nuniform float level;\nuniform int multiplies;\nout vec4 color;\n"
		"void main() {\n"
		"    vec3 below = texture(TEX, at).rgb;\n"
		"    vec4 p = texture(IMAGE, over);\n"
		"    color = vec4(multiplies == 1 ? below * (2.0 * p.rgb + level) : below * (1.0 - p.a * level), 1.0);\n"
		"}\n";

// pixels that stay squares, with edges one pixel of the display soft
const char *const SHOW_FRAGMENT =
		"#version 300 es\n"
		"precision highp float;\nin highp vec2 at;\nin highp vec2 over;\nuniform sampler2D TEX;\nout vec4 color;\n"
		"void main() {\n"
		"    vec2 size = vec2(textureSize(TEX, 0));\n"
		"    vec2 p = at * size;\n"
		"    vec2 soft = clamp(fwidth(p), 0.001, 1.0);\n"
		"    vec2 seam = floor(p + 0.5);\n"
		"    color = vec4(texture(TEX, (seam + clamp((p - seam) / soft, -0.5, 0.5)) / size).rgb, 1.0);\n"
		"}\n";

} // anonymous namespace


// ---------------------------------------------------------------- what all screens share

struct emu_effects::shared
{
	std::vector<effect_info> effects = make_effects();
	GLuint vao = 0, vbo = 0;
	GLuint nearest = 0, linear = 0, tiled = 0, mirrored = 0;
	std::map<std::string, GLuint> pictures;
	std::map<int, GLuint> patterns;

	void init()
	{
		if (vao)
			return;
		static const float QUAD[] = { -1, -1, 0, 0, 1, -1, 1, 0, -1, 1, 0, 1, 1, 1, 1, 1 };
		glGenVertexArrays(1, &vao);
		glGenBuffers(1, &vbo);
		glBindVertexArray(vao);
		glBindBuffer(GL_ARRAY_BUFFER, vbo);
		glBufferData(GL_ARRAY_BUFFER, sizeof(QUAD), QUAD, GL_STATIC_DRAW);
		glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
		glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));
		glEnableVertexAttribArray(0);
		glEnableVertexAttribArray(1);
		glBindVertexArray(0);
		glBindBuffer(GL_ARRAY_BUFFER, 0);
		auto const sampler =
				[] (GLint min, GLint mag, GLint wrap)
				{
					GLuint result = 0;
					glGenSamplers(1, &result);
					glSamplerParameteri(result, GL_TEXTURE_MIN_FILTER, min);
					glSamplerParameteri(result, GL_TEXTURE_MAG_FILTER, mag);
					glSamplerParameteri(result, GL_TEXTURE_WRAP_S, wrap);
					glSamplerParameteri(result, GL_TEXTURE_WRAP_T, wrap);
					return result;
				};
		nearest = sampler(GL_NEAREST, GL_NEAREST, GL_CLAMP_TO_EDGE);
		linear = sampler(GL_LINEAR, GL_LINEAR, GL_CLAMP_TO_EDGE);
		tiled = sampler(GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR, GL_REPEAT);
		mirrored = sampler(GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR, GL_MIRRORED_REPEAT);
	}

	GLuint texture(const uint32_t *pixels, int width, int height)
	{
		GLuint result = 0;
		glGenTextures(1, &result);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, result);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
		glGenerateMipmap(GL_TEXTURE_2D);
		return result;
	}

	GLuint picture(const char *name)
	{
		auto const [found, added] = pictures.try_emplace(name, 0);
		if (added)
		{
			for (auto const &p : SHADER_PICTURES)
			{
				std::vector<uint32_t> pixels;
				int width, height;
				if (!std::strcmp(p.name, name) && emu_effects_decode(p.data, p.size, pixels, width, height))
					found->second = texture(pixels.data(), width, height);
			}
		}
		return found->second;
	}

	GLuint pattern(int overlay)
	{
		GLuint &result = patterns[overlay];
		if (!result)
			result = texture(OVERLAYS[overlay].pixels, OVERLAYS[overlay].width, OVERLAYS[overlay].height);
		return result;
	}

	void release()
	{
		if (!vao)
			return;
		glDeleteVertexArrays(1, &vao);
		glDeleteBuffers(1, &vbo);
		for (GLuint *const s : { &nearest, &linear, &tiled, &mirrored })
			glDeleteSamplers(1, s);
		for (auto &p : pictures)
			glDeleteTextures(1, &p.second);
		for (auto &p : patterns)
			glDeleteTextures(1, &p.second);
		forget();
	}

	void forget()
	{
		vao = vbo = nearest = linear = tiled = mirrored = 0;
		pictures.clear();
		patterns.clear();
	}
};


// ---------------------------------------------------------------- the passes for one screen

struct emu_effects::chain
{
	struct pass
	{
		effect_pass info;
		bool overlay = false, shows = false;
		GLuint program = 0, picture = 0;
		GLint tuning = -1, frame = -1;
		GLint repeat = -1, level = -1;
		bool uses_original = false, uses_feedback = false;
		unsigned inputs = 0;
		int in_width = 0, in_height = 0, width = 0, height = 0;
		GLuint target[2]{ 0, 0 }, buffer[2]{ 0, 0 };
		int current = 0;
		bool forget = false;
		GLuint output() const { return target[current]; }
	};

	int effect = -1, overlay = -1;
	std::vector<pass> passes;
	bool supersampled = false;
	int width = 0, height = 0, display_width = 0, display_height = 0;

	void release()
	{
		for (pass &p : passes)
		{
			if (p.program)
				glDeleteProgram(p.program);
			glDeleteTextures(2, p.target);
			glDeleteFramebuffers(2, p.buffer);
		}
		forget();
	}

	void forget()
	{
		passes.clear();
		effect = overlay = -1;
		width = height = 0;
	}

	void build(shared &all, int new_effect, int new_overlay)
	{
		release();
		effect = new_effect;
		overlay = new_overlay;
		auto const found = std::find_if(all.effects.begin(), all.effects.end(), [this] (const effect_info& e) { return e.id == effect; });
		if (found != all.effects.end())
		{
			for (effect_pass const &info : found->passes)
			{
				pass &p = passes.emplace_back();
				p.info = info;
				p.program = program_of(info);
				if (!p.program)
				{
					// (what is laid over can still be shown)
					EFFECT_LOG("effect %d doesn't work here", effect);
					for (pass &other : passes)
					{
						if (other.program)
							glDeleteProgram(other.program);
					}
					passes.clear();
					break;
				}
			}
		}
		for (size_t i = 0; passes.size() > i; i++)
		{
			pass &p = passes[i];
			if (p.info.picture)
				p.picture = all.picture(p.info.picture);
			p.info.feedback = p.info.feedback && (passes.size() > (i + 1));
			glUseProgram(p.program);
			auto const unit =
					[&p] (const char *name, int number)
					{
						GLint const location = glGetUniformLocation(p.program, name);
						if (0 <= location)
							glUniform1i(location, number);
						return 0 <= location;
					};
			unit("TEX", 0);
			p.uses_original = unit("ORIG", 1);
			p.uses_feedback = unit("FEEDBACK", 2) && p.info.feedback;
			unit("IMAGE", 3);
			static const char *const INPUTS[MAX_INPUTS] = { "PASS0", "PASS1", "PASS2", "PASS3" };
			for (size_t n = 0; MAX_INPUTS > n; n++)
			{
				if (unit(INPUTS[n], 4 + int(n)) && (n < i))
					p.inputs |= 1U << n;
			}
			p.tuning = glGetUniformLocation(p.program, "crtTuning");
			p.frame = glGetUniformLocation(p.program, "frameCount");
		}
		if (overlay)
		{
			// (the pattern needs a picture of the size of the display below it)
			if (passes.empty() || !passes.back().info.to_display)
			{
				pass &p = passes.emplace_back();
				p.shows = true;
				p.info.to_display = true;
				p.program = make_program(OVERLAY_VERTEX, SHOW_FRAGMENT);
				glUseProgram(p.program);
				glUniform1i(glGetUniformLocation(p.program, "TEX"), 0);
				glUniform2f(glGetUniformLocation(p.program, "repeat"), 1.0f, 1.0f);
			}
			pass &p = passes.emplace_back();
			p.overlay = true;
			p.info.to_display = true;
			p.program = make_program(OVERLAY_VERTEX, OVERLAY_FRAGMENT);
			glUseProgram(p.program);
			glUniform1i(glGetUniformLocation(p.program, "TEX"), 0);
			glUniform1i(glGetUniformLocation(p.program, "IMAGE"), 3);
			glUniform1i(glGetUniformLocation(p.program, "multiplies"), OVERLAYS[overlay].multiplies ? 1 : 0);
			p.repeat = glGetUniformLocation(p.program, "repeat");
			p.level = glGetUniformLocation(p.program, "level");
			p.picture = all.pattern(overlay);
		}
		width = height = 0; // sizes aren't known yet
	}

	void resize(int new_width, int new_height, int new_display_width, int new_display_height)
	{
		if ((width == new_width) && (height == new_height) && (display_width == new_display_width) && (display_height == new_display_height))
			return;
		width = new_width;
		height = new_height;
		display_width = new_display_width;
		display_height = new_display_height;
		supersampled = false;
		int in_width = width, in_height = height;
		for (size_t i = 0; passes.size() > i; i++)
		{
			pass &p = passes[i];
			p.in_width = in_width;
			p.in_height = in_height;
			if (p.info.to_display)
			{
				// never below the picture itself, that would throw away detail
				p.width = (std::max)(display_width, width);
				p.height = (std::max)(display_height, height);
				if (p.info.supersample && (passes.size() == (i + 1)) && (4096 >= (p.width * 2)) && (4096 >= (p.height * 2)))
				{
					p.width *= 2;
					p.height *= 2;
					supersampled = true;
				}
			}
			else
			{
				p.width = in_width * p.info.scale_x;
				p.height = in_height * p.info.scale_y;
			}
			in_width = p.width;
			in_height = p.height;
			for (int t = 0; (p.info.feedback ? 2 : 1) > t; t++)
			{
				if (!p.target[t])
					glGenTextures(1, &p.target[t]);
				if (!p.buffer[t])
					glGenFramebuffers(1, &p.buffer[t]);
				glActiveTexture(GL_TEXTURE0);
				glBindTexture(GL_TEXTURE_2D, p.target[t]);
				glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, p.width, p.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
				GLint const filter = (supersampled && (passes.size() == (i + 1))) || p.info.linear || !p.info.to_display ? GL_LINEAR : GL_NEAREST;
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
				glBindFramebuffer(GL_FRAMEBUFFER, p.buffer[t]);
				glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, p.target[t], 0);
			}
			p.forget = true;
		}
		for (pass &p : passes)
		{
			glUseProgram(p.program);
			auto const set =
					[&p] (const char *name, float x, float y)
					{
						GLint const location = glGetUniformLocation(p.program, name);
						if (0 <= location)
							glUniform2f(location, x, y);
					};
			set("srcTexelDelta", 1.0f / float(p.in_width), 1.0f / float(p.in_height));
			set("srcTexelHalfDelta", 0.5f / float(p.in_width), 0.5f / float(p.in_height));
			set("srcPixels", float(p.in_width), float(p.in_height));
			set("targetPixels", float(p.width), float(p.height));
			set("origPixels", float(width), float(height));
			static const char *const SIZES[MAX_INPUTS] = { "pass0Pixels", "pass1Pixels", "pass2Pixels", "pass3Pixels" };
			for (size_t n = 0; (MAX_INPUTS > n) && (passes.size() > n); n++)
				set(SIZES[n], float(passes[n].width), float(passes[n].height));
			if (p.overlay)
			{
				// lines and grids go by the pixels of the game, masks by those of the display
				float const lines = (256 >= height) ? float(height) : (0.5f * float(height)), across = float(p.width), down = float(p.height);
				float x = 1.0f, y = 1.0f;
				switch (overlay)
				{
				case 1: y = lines; break;
				case 2: y = 2.0f * lines; break;
				case 3: x = 2.0f * float(width); y = 2.0f * lines; break;
				case 4: x = across / 6.0f; y = down / 16.0f; break;
				case 5: x = across / 12.0f; y = down / 16.0f; break;
				case 6: x = across / 3.0f; y = down / 8.0f; break;
				case 7: x = across / 6.0f; y = down / 8.0f; break;
				case 8: x = float(width); y = float(height); break;
				}
				glUniform2f(p.repeat, x, y);
			}
		}
	}
};


// ----------------------------------------------------------------

static std::atomic<int> s_chosen[6]{ 0, 0, 75, 100, 100, 100 };

void myosd_set_effect(int effect, int overlay, int level, int glow, int pattern, int curve)
{
	int const values[6] = { effect, overlay, level, glow, pattern, curve };
	for (int i = 0; 6 > i; i++)
		s_chosen[i] = values[i];
}

emu_effects::settings emu_effects::chosen()
{
	auto const part = [] (int i) { return 0.01f * float(s_chosen[i]); };
	return settings{ s_chosen[0], s_chosen[1], part(2), part(3), part(4), part(5) };
}

emu_effects::emu_effects() : m_shared(std::make_unique<shared>()) { }

emu_effects::~emu_effects()
{
	for (auto &c : m_chains)
		c->release();
	m_shared->release();
}

void emu_effects::abandon()
{
	for (auto &c : m_chains)
		c->forget();
	m_shared->forget();
}

void emu_effects::begin_frame()
{
	m_next = 0;
	m_frame = (m_frame + 1) % (1U << 20);
}

GLuint emu_effects::apply(const settings& s, GLuint source, int width, int height, int display_width, int display_height, int& out_width, int& out_height)
{
	out_width = width;
	out_height = height;
	int const overlay = ((0 < s.overlay) && (int(sizeof(OVERLAYS) / sizeof(OVERLAYS[0])) > s.overlay)) ? s.overlay : 0;
	if ((!s.effect && !overlay) || (0 >= width) || (0 >= height) || (0 >= display_width) || (0 >= display_height))
		return source;

	GLint buffer = 0, viewport[4];
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &buffer);
	glGetIntegerv(GL_VIEWPORT, viewport);

	m_shared->init();
	if (m_chains.size() <= m_next)
		m_chains.emplace_back(std::make_unique<chain>());
	chain &c = *m_chains[m_next++];
	if ((c.effect != s.effect) || (c.overlay != overlay))
		c.build(*m_shared, s.effect, overlay);
	if (c.passes.empty())
		return source;
	display_width = (std::min)(display_width, 4096);
	display_height = (std::min)(display_height, 4096);
	c.resize(width, height, display_width, display_height);

	glBindVertexArray(m_shared->vao);
	glDisable(GL_BLEND);
	auto const bind =
			[] (int unit, GLuint texture, GLuint sampler)
			{
				glActiveTexture(GL_TEXTURE0 + unit);
				glBindTexture(GL_TEXTURE_2D, texture);
				glBindSampler(unit, sampler);
			};
	GLuint input = source;
	bool input_linear = false;
	for (chain::pass &p : c.passes)
	{
		if (p.info.feedback)
		{
			// over the older of the two, the newer one is the last frame's
			p.current ^= 1;
			if (p.forget)
			{
				glBindFramebuffer(GL_FRAMEBUFFER, p.buffer[p.current ^ 1]);
				glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
				glClear(GL_COLOR_BUFFER_BIT);
				p.forget = false;
			}
		}
		glUseProgram(p.program);
		if (0 <= p.frame)
			glUniform1f(p.frame, float(m_frame));
		if (0 <= p.tuning)
			glUniform3f(p.tuning, s.glow, s.pattern, s.curve);
		if (0 <= p.level)
			glUniform1f(p.level, s.level);
		if (p.uses_original)
			bind(1, source, m_shared->nearest);
		if (p.uses_feedback)
			bind(2, p.target[p.current ^ 1], p.info.linear ? m_shared->linear : m_shared->nearest);
		if (p.picture)
			bind(3, p.picture, p.overlay ? (OVERLAYS[overlay].mirrored ? m_shared->mirrored : m_shared->tiled) : p.info.tiled ? m_shared->tiled : m_shared->linear);
		for (int n = 0; MAX_INPUTS > n; n++)
		{
			if (p.inputs & (1U << n))
				bind(4 + n, c.passes[n].output(), c.passes[n].info.linear ? m_shared->linear : m_shared->nearest);
		}
		bind(0, input, (input_linear || p.shows) ? m_shared->linear : m_shared->nearest);
		glBindFramebuffer(GL_FRAMEBUFFER, p.buffer[p.current]);
		glViewport(0, 0, p.width, p.height);
		glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);
		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
		input = p.output();
		input_linear = p.info.linear;
	}

	// nothing of this may be left bound: a later pass draws into some of them
	for (int unit = 7; 0 <= unit; unit--)
		bind(unit, 0, 0);
	glBindVertexArray(0);
	glBindFramebuffer(GL_FRAMEBUFFER, buffer);
	glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
	out_width = c.passes.back().width;
	out_height = c.passes.back().height;
	return input;
}
