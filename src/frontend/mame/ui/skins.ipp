// license:GPL-3.0+
// copyright-holders:Robert Broglia, contributors of the Chinese version
/***************************************************************************

    ui/skins.ipp

    The colours of everything: papers, screens and plain colours, by day and
    by night. They are those of the EX emulators in the version of the same
    translator, and so is how the rest is worked out from the few that a
    skin has.

    Part of ui.cpp.

***************************************************************************/

namespace ui {

namespace {

enum class texture : int { NONE, GRAIN, SCANLINES, RGB_MASK, PIXEL_GRID, GRID, HALFTONE, STRIPES, LINES };

struct skin_palette
{
	float tint = 1.0F;          // how much of the accent colours the scheme's surfaces
	bool black = false;         // the dark scheme on black
	bool exact = false;         // the accent as given, not brightened or darkened for the scheme
	u32 colors[7] = { };        // paper, card, chip, ink, soft ink, line and heading, or 0 for the scheme's own
	texture pattern = texture::NONE;
	u32 pattern_color = 0, corners = 0;
};

struct skin
{
	char const *name;
	u32 accent;
	int scheme;                 // -1 for both, 0 is always dark, 1 is always light
	skin_palette palette;
};

skin const SKINS[] = {
	{ N_p("ui-skin", "Arcade"), 0xffd400, 0, { 1.0F, false, true, { 0x120a22, 0x1a0f30, 0x22153d, 0xe8defa, 0xa996cc, 0x2a1b47, 0xff2fa8 }, texture::NONE, 0x00000000, 0x00000000 } },
	{ N_p("ui-skin", "Gallery Gold / Yearbook"), 0xe2b65a, -1, { } },
	{ N_p("ui-skin", "Parchment"), 0xa4522a, 1, { 1.0F, false, true, { 0xf6efdd, 0xfbf7ec, 0xefe5cd, 0x3b3127, 0x736145, 0xcdbf9f, 0x6b3a1f }, texture::GRAIN, 0x0c784a1e, 0x296e4b1e } },
	{ N_p("ui-skin", "Rice Paper"), 0xb8322a, 1, { 1.0F, false, true, { 0xf7f5ef, 0xfbfaf6, 0xefece4, 0x2b2b2b, 0x69665d, 0xdcd8cc, 0xb8322a }, texture::LINES, 0x05000000, 0x00000000 } },
	{ N_p("ui-skin", "Kraft Paper"), 0x3d2a17, 1, { 1.0F, false, true, { 0xc9a47a, 0xd6b48b, 0xbb946a, 0x2e2115, 0x44311d, 0xa8845a, 0x3d2a17 }, texture::GRAIN, 0x163c230a, 0x00000000 } },
	{ N_p("ui-skin", "Newspaper"), 0x1d1d1d, 1, { 1.0F, false, true, { 0xe9e6df, 0xefede7, 0xdcd8ce, 0x1d1d1d, 0x5a5953, 0xc4c0b5, 0x050505 }, texture::HALFTONE, 0x12000000, 0x00000000 } },
	{ N_p("ui-skin", "Cherry Blossom"), 0xd9577a, 1, { 1.0F, false, true, { 0xfbeef0, 0xfff6f7, 0xf6dee3, 0x4a3338, 0x805963, 0xecd0d6, 0xac3b56 }, texture::NONE, 0x00000000, 0x00000000 } },
	{ N_p("ui-skin", "Green CRT"), 0x22c43f, 0, { 1.0F, false, true, { 0x071209, 0x0a1a0d, 0x0d2412, 0x5dff7a, 0x2fbf4b, 0x14461d, 0x7dff95 }, texture::SCANLINES, 0x47000000, 0x8c000000 } },
	{ N_p("ui-skin", "Amber CRT"), 0xff9f1a, 0, { 1.0F, false, true, { 0x140b02, 0x1a0f03, 0x241504, 0xffb53a, 0xc9831c, 0x4a2c06, 0xffcc66 }, texture::SCANLINES, 0x4c000000, 0x8c000000 } },
	{ N_p("ui-skin", "Color CRT"), 0xff3e6c, 0, { 1.0F, false, true, { 0x10121a, 0x161925, 0x1c2030, 0xe6ecff, 0x8fa2d8, 0x262c40, 0x6fd3ff }, texture::RGB_MASK, 0x40000000, 0x99000000 } },
	{ N_p("ui-skin", "Handheld"), 0x0f380f, 1, { 1.0F, false, true, { 0x9bbc0f, 0xa7c51d, 0x8bac0f, 0x0f380f, 0x184418, 0x7fa20c, 0x0f380f }, texture::PIXEL_GRID, 0x100f380f, 0x00000000 } },
	{ N_p("ui-skin", "Blueprint"), 0xffd34d, 0, { 1.0F, false, true, { 0x1f4f8f, 0x24589a, 0x2a62a8, 0xe8f1ff, 0xa9c6ef, 0x4f7cbc, 0xffffff }, texture::GRID, 0x12ffffff, 0x00000000 } },
	{ N_p("ui-skin", "Night Reading"), 0xd4a053, 0, { 1.0F, false, true, { 0x23262d, 0x2a2d35, 0x30333b, 0xd6d3cc, 0x9a958a, 0x3a3d45, 0xe9c27f }, texture::NONE, 0x00000000, 0x00000000 } },
	{ N_p("ui-skin", "Neon Arcade"), 0xff2fa8, 0, { 1.0F, false, true, { 0x140a24, 0x1b0f30, 0x23143d, 0xe9dcff, 0xb28df0, 0x3a2366, 0x19e6ff }, texture::STRIPES, 0x0919e6ff, 0x00000000 } },
	{ N_p("ui-skin", "Deep Sea"), 0x3d7be0, -1, { 1.0F, false, false, { 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000 }, texture::NONE, 0x00000000, 0x00000000 } },
	{ N_p("ui-skin", "Sky Blue"), 0x3ba7e8, -1, { 1.0F, false, false, { 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000 }, texture::NONE, 0x00000000, 0x00000000 } },
	{ N_p("ui-skin", "Glacier"), 0x5bc0de, -1, { 1.8F, false, false, { 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000 }, texture::NONE, 0x00000000, 0x00000000 } },
	{ N_p("ui-skin", "Mint"), 0x23a99c, -1, { 1.0F, false, false, { 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000 }, texture::NONE, 0x00000000, 0x00000000 } },
	{ N_p("ui-skin", "Forest"), 0x3e9e62, -1, { 1.0F, false, false, { 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000 }, texture::NONE, 0x00000000, 0x00000000 } },
	{ N_p("ui-skin", "Amber"), 0xd49b1f, -1, { 1.0F, false, false, { 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000 }, texture::NONE, 0x00000000, 0x00000000 } },
	{ N_p("ui-skin", "Sunset"), 0xee7f37, -1, { 1.0F, false, false, { 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000 }, texture::NONE, 0x00000000, 0x00000000 } },
	{ N_p("ui-skin", "Coral"), 0xf0625a, -1, { 1.0F, false, false, { 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000 }, texture::NONE, 0x00000000, 0x00000000 } },
	{ N_p("ui-skin", "Wine"), 0xb0384a, -1, { 1.0F, false, false, { 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000 }, texture::NONE, 0x00000000, 0x00000000 } },
	{ N_p("ui-skin", "Pink"), 0xe8739a, -1, { 1.0F, false, false, { 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000 }, texture::NONE, 0x00000000, 0x00000000 } },
	{ N_p("ui-skin", "Grape"), 0x8b68d8, -1, { 1.0F, false, false, { 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000 }, texture::NONE, 0x00000000, 0x00000000 } },
	{ N_p("ui-skin", "Graphite"), 0x7d8794, -1, { 0.0F, false, false, { 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000 }, texture::NONE, 0x00000000, 0x00000000 } },
	{ N_p("ui-skin", "OLED Black"), 0x000000, 0, { 0.0F, true, false, { 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000 }, texture::NONE, 0x00000000, 0x00000000 } },
	{ N_p("ui-skin", "Midnight"), 0x5b8cff, 0, { 1.0F, false, false, { 0x0b1020, 0x131a2e, 0x1c2540, 0x000000, 0x000000, 0x000000, 0x000000 }, texture::NONE, 0x00000000, 0x00000000 } },
	{ N_p("ui-skin", "Ocean"), 0x2f6be0, -1, { 1.0F, false, false, { 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000 }, texture::NONE, 0x00000000, 0x00000000 } } };

constexpr int GALLERY = 1;   // the first one is for arcade games, and what a new installation has

ui_palette s_palette;
int s_revision = 0;
int s_skin = -1;
bool s_dark = false;

constexpr rgb_t opaque(u32 color) { return rgb_t(0xff000000U | color); }

rgb_t mix(rgb_t a, rgb_t b, float t)
{
	auto const part = [t] (u8 from, u8 to) { return u8(std::clamp(float(from) + ((float(to) - float(from)) * t) + 0.5F, 0.0F, 255.0F)); };
	return rgb_t(0xff, part(a.r(), b.r()), part(a.g(), b.g()), part(a.b(), b.b()));
}

rgb_t with_alpha(rgb_t color, float alpha) { return rgb_t(u8((alpha * 255.0F) + 0.5F), color.r(), color.g(), color.b()); }

float luminance(rgb_t color) { return ((0.2126F * float(color.r())) + (0.7152F * float(color.g())) + (0.0722F * float(color.b()))) / 255.0F; }

float contrast(rgb_t a, rgb_t b)
{
	auto const light = [] (rgb_t c) { auto const part = [] (u8 v) { return std::pow(float(v) / 255.0F, 2.2F); }; return (0.2126F * part(c.r())) + (0.7152F * part(c.g())) + (0.0722F * part(c.b())); };
	float const la(light(a)), lb(light(b));
	return ((std::max)(la, lb) + 0.05F) / ((std::min)(la, lb) + 0.05F);
}

// an accent that reads on both schemes
rgb_t accent_from(u32 color, bool dark)
{
	int const most((std::max)({ (color >> 16) & 0xff, (color >> 8) & 0xff, color & 0xff }));
	rgb_t result(0x33, 0x99, 0xff);
	if (most)
		result = rgb_t(u8(((color >> 16) & 0xff) * 255 / most), u8(((color >> 8) & 0xff) * 255 / most), u8((color & 0xff) * 255 / most));
	for (int i = 0; (8 > i) && (dark ? (luminance(result) < 0.42F) : (luminance(result) > 0.45F)); ++i)
		result = mix(result, dark ? rgb_t::white() : rgb_t::black(), 0.15F);
	return result;
}

ui_palette make_palette(int index, bool dark)
{
	skin const &chosen(SKINS[index]);
	skin_palette colors(chosen.palette);
	ui_palette result{ };
	u32 accent(chosen.accent), accent2(0), on_accent(0), primary(0);
	if (GALLERY == index)
	{
		// the gallery at night, and its yearbook by day
		colors.exact = true;
		result.flat = true;
		if (dark)
		{
			u32 const own[7] = { 0x160f0b, 0x241a14, 0x33271e, 0xf1e7d3, 0xb6a992, 0x3d3027, 0xf6dfb0 };
			std::copy(std::begin(own), std::end(own), std::begin(colors.colors));
			accent2 = 0xb98a2b;
			on_accent = 0x241805;
			primary = 0xc62828;
			result.glow = true;
			result.backdrop[0] = opaque(0x3a2214);
			result.backdrop[1] = opaque(0x160f0b);
			result.backdrop[2] = opaque(0x0d0907);
		}
		else
		{
			u32 const own[7] = { 0xf6efdd, 0xfbf7ec, 0xefe5cd, 0x3b3127, 0x736145, 0xddd0b2, 0x6b3a1f };
			std::copy(std::begin(own), std::end(own), std::begin(colors.colors));
			accent = primary = 0xa4522a;
			accent2 = 0x8e4320;
			on_accent = 0xfff7ea;
			colors.pattern = texture::GRAIN;
			colors.pattern_color = 0x0c784a1e;
			colors.corners = 0x296e4b1e;
		}
	}
	else if (0 <= chosen.scheme)
	{
		dark = !chosen.scheme;
	}

	result.dark = dark;
	rgb_t const strong(colors.exact ? opaque(accent) : accent_from(accent, dark));
	auto const tint = [strong, &colors] (u32 color, float amount) { return mix(opaque(color), strong, amount * colors.tint); };
	rgb_t background, surface, chip, text, soft, disabled, line, outline, off, knob;
	if (dark)
	{
		background = tint(0x0f1013, 0.035F);
		surface = tint(0x1a1b1f, 0.06F);
		chip = tint(0x26272c, 0.10F);
		text = opaque(0xe4e3e8);
		soft = opaque(0xb0afb6);
		disabled = opaque(0x5f5e65);
		line = tint(0x2e2f35, 0.10F);
		off = tint(0x33343a, 0.05F);
		knob = opaque(0x8f8e95);
	}
	else
	{
		background = tint(0xf7f7fa, 0.045F);
		surface = rgb_t::white();
		chip = tint(0xf3f3f7, 0.08F);
		text = opaque(0x1b1b1f);
		soft = opaque(0x5b5e69);
		disabled = opaque(0xa9a8ae);
		line = tint(0xe3e3e9, 0.12F);
		off = tint(0xe3e2e7, 0.04F);
		knob = opaque(0x78777d);
	}
	if (dark && colors.black)
	{
		background = rgb_t::black();
		surface = opaque(0x0e0e10);
		chip = opaque(0x1a1a1d);
		off = opaque(0x1e1e22);
	}

	// a skin's own colours, the rest worked out from them
	bool const custom(colors.colors[0] || colors.colors[3]);
	if (colors.colors[0])
		background = opaque(colors.colors[0]);
	if (colors.colors[1])
		surface = opaque(colors.colors[1]);
	if (colors.colors[2])
		chip = opaque(colors.colors[2]);
	if (colors.colors[3])
		text = opaque(colors.colors[3]);
	if (colors.colors[4])
		soft = opaque(colors.colors[4]);
	if (custom)
	{
		disabled = mix(background, text, 0.38F);
		line = mix(background, text, 0.12F);
		knob = mix(background, text, 0.5F);
		off = colors.colors[1] ? mix(surface, text, 0.10F) : chip;
	}
	if (colors.colors[5])
		line = opaque(colors.colors[5]);

	// what is written on the buttons: a paper's own colour, or its ink where that reads better
	auto const text_on =
			[&] (rgb_t fill)
			{
				rgb_t const light((custom && !dark) ? surface : rgb_t::white()), deep(!custom ? opaque(0x101114) : dark ? background : text);
				float const l(contrast(light, fill)), d(contrast(deep, fill));
				return ((3.2F <= l) || (l > d)) ? light : deep;
			};
	result.accent = strong;
	result.accent2 = accent2 ? opaque(accent2) : strong;
	result.on_accent = on_accent ? opaque(on_accent) : text_on(strong);
	result.primary = primary ? opaque(primary) : strong;
	result.on_primary = text_on(result.primary);
	result.raised = chip;
	result.text = text;
	result.dim = result.clone = soft;
	result.heading = colors.colors[6] ? opaque(colors.colors[6]) : strong;
	result.line = line;
	result.rule = with_alpha(text, dark ? 0.16F : 0.18F);
	result.card = surface;
	result.card_top = mix(surface, rgb_t::white(), dark ? 0.045F : 0.5F);
	result.card_chosen = mix(surface, strong, dark ? 0.26F : 0.18F);
	result.panel = with_alpha(surface, dark ? 0.957F : 0.98F);
	result.border = with_alpha(strong, dark ? 0.22F : 0.36F);
	result.gold = dark ? opaque(0xffc24b) : opaque(0xe89a10);
	result.dipsw = dark ? opaque(0xffc24b) : opaque(0xc8741c);
	result.accent_dark = result.selected_bg = result.mousedown_bg = dark ? mix(surface, strong, 0.42F) : strong;
	result.selected = result.mousedown = dark ? mix(text, rgb_t::white(), 0.5F) : result.on_accent;
	result.mouseover_bg = mix(chip, strong, 0.08F);
	result.mouseover = text;
	result.slider = strong;
	result.subitem = dark ? mix(strong, text, 0.45F) : result.accent2;
	result.unavailable = disabled;
	result.switch_off = off;
	result.knob_off = dark ? mix(knob, text, 0.5F) : rgb_t::white();
	result.ok = with_alpha(mix(surface, opaque(0x3e9e62), dark ? 0.36F : 0.24F), 0.965F);
	result.doubtful = with_alpha(mix(surface, opaque(0xe8a020), dark ? 0.44F : 0.30F), 0.965F);
	result.bad = with_alpha(mix(surface, opaque(0xd03a3a), dark ? 0.50F : 0.24F), 0.965F);

	// the page
	result.pattern = int(colors.pattern);
	result.pattern_color = rgb_t(colors.pattern_color);
	result.corners = rgb_t(colors.corners);
	if (custom)
	{
		bool const plain(result.flat || result.pattern || colors.corners);
		result.page_top = background;
		result.page_bottom = plain ? background : mix(background, strong, dark ? 0.14F : 0.18F);
		result.wave = with_alpha(strong, plain ? 0.0F : 0.16F);
		result.on_page = text;
		result.on_page_dim = soft;
	}
	else
	{
		rgb_t const deep(mix(strong, rgb_t::black(), colors.black ? 1.0F : 0.30F));
		result.page_top = colors.black ? rgb_t::black() : mix(deep, rgb_t::black(), dark ? 0.84F : 0.72F);
		result.page_bottom = colors.black ? mix(strong, rgb_t::black(), 0.86F) : dark ? mix(deep, rgb_t::black(), 0.42F) : mix(strong, rgb_t::white(), 0.14F);
		result.wave = with_alpha(mix(strong, rgb_t::white(), 0.55F), dark ? 0.16F : 0.26F);
		result.on_page = rgb_t::white();
		result.on_page_dim = rgb_t(0xb8, 0xff, 0xff, 0xff);
	}
	result.lights[0] = strong;
	result.lights[1] = rgb_t(strong.b(), u8((strong.r() + strong.g()) / 2), u8((std::min)(strong.r() + 38, 255)));
	result.lights[2] = result.primary;
	if (!index)
	{
		// neon tubes rather than yellow on violet, which would look brown
		result.lights[0] = opaque(0xff2fa8);
		result.lights[1] = opaque(0x28e0ff);
		result.lights[2] = opaque(0x7a3cff);
		result.page_bottom = mix(background, result.lights[0], 0.14F);
		result.wave = with_alpha(result.lights[0], 0.16F);
	}
	return result;
}

} // anonymous namespace


ui_palette const &palette()
{
	if (0 > s_skin)
		set_palette(0, true);
	return s_palette;
}

void set_palette(int skin, bool dark)
{
	skin = std::clamp(skin, 0, int(std::size(SKINS)) - 1);
	if ((s_skin == skin) && (s_dark == dark))
		return;
	s_skin = skin;
	s_dark = dark;
	s_palette = make_palette(skin, dark);
	++s_revision;
}

int palette_revision() { return s_revision; }
int skin_count() { return int(std::size(SKINS)); }
char const *skin_name(int skin) { return _("ui-skin", SKINS[std::clamp(skin, 0, skin_count() - 1)].name); }
rgb_t skin_color(int skin) { return opaque(SKINS[skin].accent ? SKINS[skin].accent : 0x101010); }


rgb_t ui_palette::page_color(float x, float y) const
{
	rgb_t color;
	if (glow)
	{
		// an ellipse around a point a fifth of the page above it
		float const dx((x - 0.5F) / 0.707F), dy((y + 0.2F) / 1.697F);
		float const t((std::min)(std::sqrt((dx * dx) + (dy * dy)), 1.0F));
		return (0.55F > t) ? mix(backdrop[0], backdrop[1], t / 0.55F) : mix(backdrop[1], backdrop[2], (t - 0.55F) / 0.45F);
	}
	color = mix(page_top, page_bottom, std::clamp(y, 0.0F, 1.0F));
	if (corners.a())
	{
		float const dx((x * 2.0F) - 1.0F), dy((y * 2.0F) - 1.0F);
		float const t(std::clamp(((std::sqrt((dx * dx) + (dy * dy)) / 1.41421F) - 0.55F) / 0.45F, 0.0F, 1.0F));
		color = mix(color, corners, t * t * float(corners.a()) / 255.0F);
	}
	return color;
}


void render_page(bitmap_argb32 &dest, ui_palette const &colors, int line)
{
	int const width(dest.width()), height(dest.height());
	int const scale((std::max)(line / 16, 1));

	// a tile of the pattern
	constexpr int TILE = 64;
	std::vector<rgb_t> tile;
	if (colors.pattern)
	{
		tile.resize(TILE * TILE, rgb_t::transparent());
		u32 seed(0x9e3779b9U);
		auto const random = [&seed] () { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return float(seed & 0xffff) / 65535.0F; };
		rgb_t const color(colors.pattern_color);
		auto const faint = [color] (float part) { return rgb_t(u8(float(color.a()) * part), color.r(), color.g(), color.b()); };
		static constexpr u32 MASK[4] = { 0x0aff0000, 0x0a00ff00, 0x0a0000ff, 0 };
		for (int y = 0; TILE > y; ++y)
		{
			for (int x = 0; TILE > x; ++x)
			{
				rgb_t &c(tile[(y * TILE) + x]);
				switch (texture(colors.pattern))
				{
				case texture::NONE: break;
				case texture::GRAIN: c = faint((random() * 0.9F) + ((2 > (((x * 7) + y) % 9)) ? 0.5F : 0.0F)); break;
				case texture::LINES:
				case texture::SCANLINES: if (!(y % 4)) c = color; break;
				case texture::RGB_MASK: c = (y % 4) ? rgb_t(MASK[x % 4]) : color; break;
				case texture::PIXEL_GRID: if (!(x % 4) || !(y % 4)) c = color; break;
				case texture::GRID: if (!(x % 32) || !(y % 32)) c = color; else if (!(x % 8) || !(y % 8)) c = faint(0.45F); break;
				case texture::HALFTONE: if ((1 == (x % 4)) && (1 == (y % 4))) c = color; break;
				case texture::STRIPES: if (!(y % 32)) c = color; break;
				}
			}
		}
	}

	// waves: the upper edge is bright, and they fade out below it
	struct wave { float amp, freq, phase, thick, y, alpha; };
	static constexpr wave WAVES[] = { { 0.050F, 1.35F, 0.2F, 0.090F, 0.0F, 1.0F }, { 0.036F, 1.9F, 2.1F, 0.060F, 0.035F, 0.8F }, { 0.060F, 0.95F, 4.0F, 0.120F, 0.055F, 0.55F } };
	std::vector<float> edges[3];
	if (colors.wave.a())
	{
		for (int i = 0; 3 > i; ++i)
		{
			wave const &w(WAVES[i]);
			edges[i].resize(width);
			for (int x = 0; width > x; ++x)
			{
				float const a(((float(x) / float(width) * w.freq) + w.phase) * 6.2831853F / 1.6F);
				edges[i][x] = float(height) * (0.55F + w.y + (w.amp * std::sin(a)) + (w.amp * 0.4F * std::sin((a * 2.3F) + w.phase)));
			}
		}
	}

	u32 noise(0x2545f491U);
	for (int y = 0; height > y; ++y)
	{
		u32 *const row(&dest.pix(y));
		for (int x = 0; width > x; x += 4)
		{
			// (it changes slowly from place to place)
			rgb_t const base(colors.page_color((float(x) + 2.0F) / float(width), (float(y) + 0.5F) / float(height)));
			for (int i = x; ((x + 4) > i) && (width > i); ++i)
			{
				rgb_t color(base);
				if (colors.wave.a())
				{
					for (int n = 0; 3 > n; ++n)
					{
						float const below(float(y) - edges[n][i]), thick(float(height) * WAVES[n].thick);
						if ((0.0F <= below) && (thick > below))
						{
							float const alpha(float(colors.wave.a()) / 255.0F * WAVES[n].alpha * ((2.5F > below) ? 1.5F : (0.55F * (1.0F - (below / thick)))));
							color = mix(color, colors.wave, (std::min)(alpha, 1.0F));
						}
					}
				}
				if (!tile.empty())
				{
					rgb_t const over(tile[(((y / scale) % TILE) * TILE) + ((i / scale) % TILE)]);
					if (over.a())
						color = mix(color, over, float(over.a()) / 255.0F);
				}
				else if (colors.glow || (colors.page_top != colors.page_bottom))
				{
					// against steps
					noise ^= noise << 13;
					noise ^= noise >> 17;
					noise ^= noise << 5;
					int const more(noise & 1);
					color = rgb_t(0xff, u8((std::min)(color.r() + more, 255)), u8((std::min)(color.g() + more, 255)), u8((std::min)(color.b() + more, 255)));
				}
				row[i] = color;
			}
		}
	}
}

} // namespace ui
