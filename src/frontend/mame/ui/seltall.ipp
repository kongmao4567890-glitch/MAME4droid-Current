// license:GPL-3.0+
// copyright-holders:Nicola Salmoria, Aaron Giles, Nathan Woods
/***************************************************************************

    ui/seltall.ipp

    The list of systems, for fingers: everything is large enough for them,
    and nothing else is needed. It looks like the library of the EX
    emulators in the version of the same translator.

    From the top: a bar (options, which systems, search, colours, covers or
    a list, more), tabs, the selected system running on a card with the
    buttons for it below the picture, and the systems as a wall of covers or
    a list of cards that scrolls smoothly, with letters beside it. The card
    is beside the wall if the display is wide.

    One tap selects a system and shows it running, the next one starts it,
    and holding it shows what else there is to do.

    Part of selmenu.cpp.

***************************************************************************/

namespace {

constexpr float TALL_BAR = 2.3F;            // heights in lines of text
constexpr float TALL_TABS = 1.95F;
constexpr float TALL_NOTE = 1.2F;
constexpr float TALL_STRIP = 2.9F;
constexpr float TALL_PICTURE = 0.62F;       // of the width, for a picture of the usual size
constexpr int TALL_PICTURE_SIZE = 420;
constexpr auto TALL_HOLD = std::chrono::milliseconds(450);
constexpr rgb_t TALL_STRIPE[] = { rgb_t(0xff, 0xff, 0xd4, 0x00), rgb_t(0xff, 0xff, 0x2f, 0xa8), rgb_t(0xff, 0x28, 0xe0, 0xff) }; // as the lights of an arcade

// round corners of plain covers, in lines of text
constexpr float TALL_CORNER = 0.54F;

constexpr rgb_t tall_fade(rgb_t color, float alpha)
{
	return rgb_t(u8(float(color.a()) * alpha), color.r(), color.g(), color.b());
}

rgb_t tall_mix(rgb_t from, rgb_t to, float t)
{
	auto const part = [t] (u8 a, u8 b) { return u8(float(a) + ((float(b) - float(a)) * t) + 0.5F); };
	return rgb_t(0xff, part(from.r(), to.r()), part(from.g(), to.g()), part(from.b(), to.b()));
}

rgb_t tall_hsl(float hue, float s, float l)
{
	auto const at =
			[hue, s, l] (float n)
			{
				float const k(std::fmod(n + (hue / 30.0F), 12.0F));
				return u8(255.0F * (l - (s * (std::min)(l, 1.0F - l) * (std::max)(-1.0F, (std::min)({ k - 3.0F, 9.0F - k, 1.0F })))) + 0.5F);
			};
	return rgb_t(0xff, at(0.0F), at(8.0F), at(4.0F));
}

// a name without what is said about the version after it
std::string_view tall_short_name(std::string_view name)
{
	for (std::string_view const bracket : { std::string_view(" ("), std::string_view("\xef\xbc\x88") })
	{
		std::string_view::size_type const found(name.find(bracket));
		if ((std::string_view::npos != found) && found)
			name = name.substr(0, found);
	}
	return name;
}

// how wide a text is, in wide characters
float tall_units(std::string_view text)
{
	float units(0.0F);
	for (char const ch : text)
	{
		if ((u8(ch) & 0xc0) != 0x80)
			units += (u8(ch) >= 0xe0) ? 1.0F : 0.55F;
	}
	return units;
}

} // anonymous namespace


//-------------------------------------------------
//  writing on a bitmap
//-------------------------------------------------

static float tall_text_width(render_font &font, std::u32string const &text, float size)
{
	float width(0.0F);
	for (char32_t const ch : text)
		width += font.char_width(size, 1.0F, ch);
	return width;
}

static std::vector<std::u32string> tall_wrap(render_font &font, std::string_view name, float size, float width, int most)
{
	std::vector<std::u32string> lines(1);
	std::u32string const text(ustr_from_utf8(name));
	std::size_t word(0); // where the last one starts in the last line
	for (char32_t const ch : text)
	{
		std::u32string &line(lines.back());
		bool const wide(0x2e80 <= ch);
		if (wide || (' ' == ch))
			word = line.length() + ((' ' == ch) ? 1 : 0);
		line.push_back(ch);
		if ((width < tall_text_width(font, line, size)) && (1 < line.length()))
		{
			if (int(lines.size()) == most)
			{
				line.pop_back();
				if (!line.empty())
					line.back() = 0x2026;
				break;
			}
			std::size_t const cut((word && (word < line.length())) ? word : (line.length() - 1));
			std::u32string next(line.substr(cut));
			line.resize(cut);
			while (!line.empty() && (' ' == line.back()))
				line.pop_back();
			lines.emplace_back(std::move(next));
			word = 0;
		}
	}
	return lines;
}

// fonts are for the thread with the menus only: what they give is put into a list
struct menu_select_launch::tall_writer
{
	render_font &font;
	std::vector<tall_glyph> &glyphs;

	struct pass { float x, y; rgb_t color; };

	void write(std::u32string const &text, float x, float y, float size, std::initializer_list<pass> passes)
	{
		std::size_t const first(glyphs.size());
		bitmap_argb32 glyph(int(size * 2.0F) + 8, int(size * 1.5F) + 8);
		std::vector<tall_glyph> line;
		for (char32_t const ch : text)
		{
			rectangle bounds;
			font.get_scaled_bitmap_and_bounds(glyph, size, 1.0F, ch, bounds);
			if ((0 < bounds.width()) && (0 < bounds.height()) && (glyph.width() >= bounds.width()) && (glyph.height() >= bounds.height()))
			{
				auto const shape(std::make_shared<bitmap_argb32>(bounds.width(), bounds.height()));
				for (int row = 0; bounds.height() > row; ++row)
					std::copy_n(&glyph.pix(row), bounds.width(), &shape->pix(row));
				line.emplace_back(tall_glyph{ shape, bounds.width(), bounds.height(), int(std::floor(x)) + bounds.left(), int(std::floor(y)) + bounds.top(), rgb_t::white() });
			}
			x += font.char_width(size, 1.0F, ch);
		}
		glyphs.reserve(first + (line.size() * passes.size()));
		for (pass const &p : passes)
		{
			for (tall_glyph g : line)
			{
				g.x += int(std::lround(p.x));
				g.y += int(std::lround(p.y));
				g.color = p.color;
				glyphs.emplace_back(std::move(g));
			}
		}
	}
};

// the colours of a poster, from a name
struct tall_poster_colors
{
	rgb_t from, to, blocks[3];
	explicit tall_poster_colors(u32 hash)
	{
		float const hue(float(hash % 360)), hue2(std::fmod(hue + 28.0F + float((hash >> 9) % 50), 360.0F));
		from = tall_hsl(hue, 0.54F, 0.43F);
		to = tall_hsl(hue2, 0.56F, 0.17F);
		blocks[0] = tall_hsl(std::fmod(hue + 180.0F, 360.0F), 0.70F, 0.58F);
		blocks[1] = tall_hsl(std::fmod(hue + 40.0F, 360.0F), 0.80F, 0.60F);
		blocks[2] = tall_hsl(std::fmod(hue + 300.0F, 360.0F), 0.65F, 0.62F);
	}
};


//-------------------------------------------------
//  the front of a box: a picture, or a poster of
//  the name, and the colours of the machine along
//  the bottom
//-------------------------------------------------

void menu_select_launch::tall_draw_front(bitmap_argb32 &front, cover_design const &box, bool stripes)
{
	int const width(front.width()), height(front.height());
	if (box.picture.valid())
	{
		// the middle of it if it has about the shape of a cover, or else all of it over a dark and large one
		bitmap_argb32 &picture(const_cast<bitmap_argb32 &>(box.picture));
		float const slot(float(width) / float(height)), light((0.25F > std::abs((box.aspect / slot) - 1.0F)) ? 1.0F : 0.38F);
		int const used_width((std::max)(int(float(picture.width()) * (std::min)(slot / box.aspect, 1.0F)), 1)), used_height((std::max)(int(float(picture.height()) * (std::min)(box.aspect / slot, 1.0F)), 1));
		bitmap_argb32 middle(&picture.pix((picture.height() - used_height) / 2, (picture.width() - used_width) / 2), used_width, used_height, picture.rowpixels());
		render_resample_argb_bitmap_hq(front, middle, render_color{ 1.0F, light, light, light }, true);
		if (1.0F > light)
		{
			int const fit_width((std::max)((std::min)(width, int((float(height) * box.aspect) + 0.5F)), 1)), fit_height((std::max)((std::min)(height, int((float(width) / box.aspect) + 0.5F)), 1));
			bitmap_argb32 fit(&front.pix((height - fit_height) / 2, (width - fit_width) / 2), fit_width, fit_height, front.rowpixels());
			render_resample_argb_bitmap_hq(fit, picture, render_color{ 1.0F, 1.0F, 1.0F, 1.0F }, true);
		}
	}
	else
	{
		// made of the name
		tall_poster_colors const colors(box.hash);
		float const w(width), h(height);
		float const length((w * 0.342F) + (h * 0.940F));
		int const unit((std::max)(int((w / 103.0F) + 0.5F), 1));
		int const band(height * 7 / 100), block((std::max)(band - (2 * unit), 1)), square((std::max)(width / 20, 2));
		auto const shade = [] (u32 &pixel, rgb_t color, float alpha) { pixel = tall_mix(rgb_t(pixel), color, std::clamp(alpha, 0.0F, 1.0F)); };
		for (int y = 0; height > y; ++y)
		{
			u32 *const dest(&front.pix(y));
			bool const line(!((y / unit) % 3));
			for (int x = 0; width > x; ++x)
			{
				float const px(float(x) + 0.5F), py(float(y) + 0.5F);
				rgb_t color(tall_mix(colors.from, colors.to, std::clamp(((px * 0.342F) + (py * 0.940F)) / length, 0.0F, 1.0F)));
				float const far(std::hypot((px - (w * 0.30F)) / (w * 1.2F), (py - (h * 0.18F)) / (h * 0.70F)));
				if (0.6F > far)
					color = tall_mix(color, rgb_t::white(), 0.18F * (1.0F - (far / 0.6F)));
				if (line)
					color = tall_mix(color, rgb_t::black(), 0.13F);

				// glossy: the light of a window across it, a wide band and a narrow one
				float const u(px / w), v(py / h);
				{
					float const in(((u / 0.50F) + (v / 0.54F) - 1.0F) * 0.37F * w), out((1.0F - (u / 0.80F) - (v / 0.86F)) * 0.59F * w);
					float const along(((v / 0.70F) / (std::max)((u / 0.65F) + (v / 0.70F), 0.001F)));
					color = tall_mix(color, rgb_t::white(), (0.17F - (0.15F * along)) * std::clamp((std::min)(in, out) + 0.5F, 0.0F, 1.0F));
				}
				if (0.05F < u)
				{
					float const in((u - (0.86F - (v * 0.81F / 0.88F))) * 0.74F * w), out(((0.93F - (v * 0.88F / 0.95F)) - u) * 0.74F * w);
					color = tall_mix(color, rgb_t::white(), (0.13F - (0.12F * (std::min)(v / 0.92F, 1.0F))) * std::clamp((std::min)(in, out) + 0.5F, 0.0F, 1.0F));
				}

				// three colours along the top: raised, lit from above, with a shadow under them
				if (y < band)
				{
					color = tall_mix(color, rgb_t::black(), 0.35F);
					int const part((std::min)(x * 3 / width, 2)), from(width * part / 3), to(width * (part + 1) / 3);
					if ((y < block) && (x >= (from + (part ? unit : 0))) && (x < (to - ((2 > part) ? unit : 0))))
					{
						color = tall_mix(colors.blocks[part], rgb_t::white(), 0.34F * (1.0F - (py / float(block))));
						if (y >= (block - unit))
							color = tall_mix(color, rgb_t::black(), 0.21F);
					}
				}
				else if (py < (float(band) + (0.035F * h)))
				{
					color = tall_mix(color, rgb_t::black(), 0.42F * (1.0F - ((py - float(band)) / (0.035F * h))));
				}
				dest[x] = color;
			}
		}

		// blocks in the corners, with a shadow too
		auto const area =
				[&front, &shade] (int left, int top, int across, int down, rgb_t color, float alpha)
				{
					for (int y = (std::max)(top, 0); ((top + down) > y) && (front.height() > y); ++y)
					{
						for (int x = (std::max)(left, 0); ((left + across) > x) && (front.width() > x); ++x)
							shade(front.pix(y, x), color, alpha);
					}
				};
		auto const shadow = [&area, unit] (int left, int top, int across, int down) { area(left + unit, top + (2 * unit), across, down, rgb_t::black(), 0.34F); };
		auto const raised =
				[&area, unit, square] (int left, int top, rgb_t color)
				{
					area(left, top, square, square, color, 0.92F);
					area(left, top, square, unit, rgb_t::white(), 0.38F);
					area(left, top + square - unit, square, unit, rgb_t::black(), 0.28F);
				};
		int x(width * 8 / 100), y(height * 115 / 1000);
		shadow(x, y, 2 * square, square);
		shadow(x, y + square + (2 * unit), square, square - (2 * unit));
		raised(x, y, colors.blocks[1]);
		raised(x + square, y, colors.blocks[0]);
		raised(x, y + square, colors.blocks[2]);
		x = width - (width * 6 / 100) - square;
		y = height - (height * 5 / 100) - square;
		shadow(x, y - square, square, 2 * square);
		shadow(x - square, y, square - unit, square);
		raised(x, y, colors.blocks[1]);
		raised(x - square, y, colors.blocks[0]);
		raised(x, y - square, colors.blocks[2]);

		// a large first letter that is pressed out of it, the name, and the year
		for (std::size_t i = 0; box.texts && (box.texts->size() > i); ++i)
		{
			tall_glyph const &glyph((*box.texts)[i]);
			for (int row = (std::max)(-glyph.y, 0); (glyph.height > row) && (height > (glyph.y + row)); ++row)
			{
				for (int column = (std::max)(-glyph.x, 0); (glyph.width > column) && (width > (glyph.x + column)); ++column)
				{
					u32 const covers(rgb_t(glyph.shape->pix(row, column)).a());
					if (covers)
						shade(front.pix(glyph.y + row, glyph.x + column), glyph.color, float(covers) * float(glyph.color.a()) / 65025.0F);
				}
			}
		}
	}
	int const stripe(stripes ? (std::max)(height * 5 / 200, 2) : 0);
	for (int y = height - stripe; height > y; ++y)
	{
		for (int x = 0; width > x; ++x)
			front.pix(y, x) = TALL_STRIPE[(std::min)(x * 3 / width, 2)];
	}
}

// the texts of a poster, for a front of that size
void menu_select_launch::tall_collect_texts(tall_box &box, int width, int height)
{
	auto const glyphs(std::make_shared<std::vector<tall_glyph> >());
	render_font &font(*ui().get_font());
	tall_writer writer{ font, *glyphs };
	float const w(width), h(height), step((std::max)(int((w / 103.0F) + 0.5F), 1));
	float const units(tall_units(box.name));
	float const size(w * ((units <= 4.0F) ? 0.19F : (units <= 7.0F) ? 0.15F : (units <= 12.0F) ? 0.125F : 0.10F));
	char32_t first(0);
	if (0 < uchar_from_utf8(&first, box.name))
	{
		float const large(1.05F * w);
		writer.write(
				std::u32string(1, first), w * 0.62F, h - (0.80F * large), large,
				{ { step, 2.0F * step, rgb_t(0x38, 0x00, 0x00, 0x00) }, { -step, -step, rgb_t(0x1a, 0xff, 0xff, 0xff) }, { 0.0F, 0.0F, rgb_t(0x14, 0xff, 0xff, 0xff) } });
	}
	std::vector<std::u32string> const lines(tall_wrap(font, box.name, size, 0.84F * w, 5));
	float at((0.5F * h) + (0.02F * w) - (0.5F * size * float(lines.size())));
	for (std::u32string const &text : lines)
	{
		writer.write(
				text, 0.5F * (w - tall_text_width(font, text, size)), at, size,
				{ { step, 3.0F * step, rgb_t(0x48, 0x00, 0x00, 0x00) }, { 0.5F * step, 1.5F * step, rgb_t(0x80, 0x00, 0x00, 0x00) }, { 0.0F, 0.0F, rgb_t::white() } });
		at += size;
	}
	if (!box.about.empty())
	{
		float const small(0.092F * w);
		std::u32string const text(ustr_from_utf8(box.about));
		writer.write(
				text, 0.5F * (w - tall_text_width(font, text, small)), (0.915F * h) - (0.5F * small), small,
				{ { 0.5F * step, step, rgb_t(0x70, 0x00, 0x00, 0x00) }, { 0.0F, 0.0F, rgb_t(0xb8, 0xff, 0xff, 0xff) } });
	}
	box.texts = glyphs;
	box.texts_width = width;
}

// how much of a front the cover itself is
std::pair<int, int> menu_select_launch::tall_content_size(int style, int width, int height)
{
	width = (std::max)(width - (2 * TALL_RIM), 4);
	height = (std::max)(height - (2 * TALL_RIM), 4);
	int const inset(std::lround(float(width) * ((TALL_CARTRIDGE == style) ? 0.085F : (TALL_FRAME == style) ? 0.092F : (TALL_BORDER == style) ? 0.042F : 0.0F)));
	return std::make_pair((std::max)(width - (2 * inset), 4), (std::max)(height - (2 * inset), 4));
}

// the colours cartridges came in
rgb_t menu_select_launch::tall_shell(u32 hash)
{
	static constexpr rgb_t SHELLS[] = {
			rgb_t(0xff, 0x26, 0x26, 0x2a), rgb_t(0xff, 0xc8, 0x10, 0x2e), rgb_t(0xff, 0x2a, 0x5d, 0xb0), rgb_t(0xff, 0xf2, 0xc5, 0x00), rgb_t(0xff, 0x8a, 0x8a, 0x90),
			rgb_t(0xff, 0x2f, 0x8f, 0x4e), rgb_t(0xff, 0xe8, 0x72, 0x1c), rgb_t(0xff, 0x6b, 0x5f, 0xa8), rgb_t(0xff, 0xe8, 0xe4, 0xda) };
	return SHELLS[(hash >> 5) % std::size(SHELLS)];
}

// how far inside a rectangle with round corners a place is
static float tall_inside(float x, float y, float x0, float y0, float x1, float y1, float radius)
{
	float const cx(std::clamp(x, x0 + radius, x1 - radius)), cy(std::clamp(y, y0 + radius, y1 - radius));
	if ((cx != x) && (cy != y))
		return radius - std::hypot(x - cx, y - cy);
	return (std::min)({ x - x0, y - y0, x1 - x, y1 - y });
}

// the gold of picture frames
static rgb_t tall_gold(float at)
{
	static constexpr std::pair<float, rgb_t> STOPS[] = {
			{ 0.0F, rgb_t(0xff, 0x8a, 0x6a, 0x2f) }, { 0.30F, rgb_t(0xff, 0xe4, 0xc2, 0x7a) }, { 0.55F, rgb_t(0xff, 0x9b, 0x76, 0x34) }, { 0.80F, rgb_t(0xff, 0xe9, 0xcf, 0x8e) }, { 1.0F, rgb_t(0xff, 0x7a, 0x5a, 0x22) } };
	for (std::size_t i = 1; std::size(STOPS) > i; ++i)
	{
		if (at <= STOPS[i].first)
			return tall_mix(STOPS[i - 1].second, STOPS[i].second, std::clamp((at - STOPS[i - 1].first) / (STOPS[i].first - STOPS[i - 1].first), 0.0F, 1.0F));
	}
	return STOPS[4].second;
}

// with the folds of the cardboard, and edges that are smooth when it is turned
void menu_select_launch::tall_render_front(bitmap_argb32 &dest, cover_design const &box)
{
	int const width((std::max)(dest.width() - (2 * TALL_RIM), 4)), height((std::max)(dest.height() - (2 * TALL_RIM), 4));
	if (TALL_BOX != box.style)
	{
		// what holds it, and the cover in that
		float const w(width), h(height), radius(((TALL_FLAT == box.style) ? box.corner : tall_roundness(box.style)) * w);
		float const inner((TALL_FLAT == box.style) ? radius : (TALL_CARTRIDGE == box.style) ? (0.03F * w) : (TALL_BORDER == box.style) ? (0.02F * w) : 0.0F);
		auto const [across, down] = tall_content_size(box.style, dest.width(), dest.height());
		int const left((width - across) / 2);
		bitmap_argb32 cover(across, down);
		tall_draw_front(cover, box, false);
		int const stripe(box.stripe ? (std::max)(int((w * 3.4F / 103.0F) + 0.5F), 2) : 0);
		rgb_t const shell(tall_shell(box.hash)), paper(0xff, 0xef, 0xea, 0xe0), pink(0xff, 0xff, 0x2f, 0xa8), cyan(0xff, 0x28, 0xe0, 0xff);
		auto const over = [] (rgb_t under, rgb_t color, float coverage) { return tall_mix(under, color, std::clamp(coverage, 0.0F, 1.0F)); };
		for (int y = 0; dest.height() > y; ++y)
		{
			for (int x = 0; dest.width() > x; ++x)
			{
				float const px(float(x - TALL_RIM) + 0.5F), py(float(y - TALL_RIM) + 0.5F);
				float const inside(tall_inside(px, py, 0.0F, 0.0F, w, h, radius)), in_cover(tall_inside(px, py, float(left), float(left), float(left + across), float(left + down), inner));
				rgb_t color(shell);
				switch (box.style)
				{
				case TALL_CARTRIDGE:
					{
						color = tall_mix(tall_mix(shell, rgb_t::white(), 0.16F), tall_mix(shell, rgb_t::black(), 0.22F), std::clamp(py / h, 0.0F, 1.0F));
						// ridges to hold it by, above and below its label
						if ((inside > (0.02F * w)) && (px > (0.18F * w)) && (px < (0.82F * w)) && ((py < (0.055F * w)) || (py > (h - (0.055F * w)))))
							color = tall_mix(color, (std::fmod(px, 0.045F * w) < (0.02F * w)) ? rgb_t::black() : rgb_t::white(), 0.14F);
						color = over(color, tall_mix(color, rgb_t::white(), 0.26F), 1.5F - std::abs(inside - 1.0F));
						// the label lies in a hollow
						float const edge(0.014F * w), label(in_cover + edge);
						color = over(color, rgb_t::black(), 0.55F * (1.0F + (label / (0.035F * w))));
						color = over(color, paper, label + 0.5F);
					}
					break;
				case TALL_FRAME:
					{
						// a side is as light as it slopes
						float const t(0.058F * w), outer(0.6F * t);
						float const near((std::min)({ px, py, w - px, h - py }));
						int const side((near == py) ? 0 : (near == (w - px)) ? 1 : (near == (h - py)) ? 2 : 3);
						static constexpr float SLOPES[] = { 0.26F, -0.24F, -0.34F, 0.12F };
						bool const out(near < outer);
						float const slope(SLOPES[side] * (out ? (1.0F - (0.6F * near / outer)) : -(1.0F - (0.6F * (near - outer) / (t - outer)))));
						rgb_t const gold(tall_gold(std::clamp((px + py) / (w + h), 0.0F, 1.0F)));
						color = tall_mix(gold, (0.0F < slope) ? rgb_t::white() : rgb_t::black(), std::abs(slope));
						color = over(color, rgb_t::black(), 0.3F * (1.2F - std::abs(near - outer)));
						if (near >= t)
						{
							// the mat, with the frame's shadow on it
							float const soft(0.024F * w);
							color = rgb_t(0xff, 0xf4, 0xec, 0xd8);
							color = over(color, rgb_t::black(), 0.45F * (1.0F - ((py - t) / soft)));
							color = over(color, rgb_t::black(), 0.30F * (1.0F - ((px - t) / soft)));
						}
						color = over(color, rgb_t(0xff, 0xc9, 0xbc, 0x9c), in_cover + 1.5F);
					}
					break;
				case TALL_BORDER:
					color = over(pink, cyan, inside - (0.021F * w) + 0.5F);
					color = over(color, tall_mix(cyan, rgb_t::black(), 0.35F), 0.6F * (in_cover + 1.5F));
					break;
				}
				if (0.0F < (in_cover + 0.5F))
				{
					int const cx(std::clamp(int(px) - left, 0, across - 1)), cy(std::clamp(int(py) - left, 0, down - 1));
					rgb_t picture(cover.pix(cy, cx));
					if (TALL_FRAME == box.style)
						picture = over(picture, rgb_t::black(), 0.35F * (1.0F - ((py - float(left)) / (0.03F * h))));
					color = over(color, picture, in_cover + 0.5F);
				}
				if (TALL_FLAT == box.style)
				{
					// its spine in the shade and a light along the fold, lighter above and darker below
					float const u(px / w), v(py / h), light(box.picture.valid() ? 0.10F : 0.22F);
					auto const between = [] (float at, float from, float to) { return std::clamp((at - from) / (to - from), 0.0F, 1.0F); };
					if (0.0425F > u)
						color = over(color, rgb_t::black(), (0.035F > u) ? (0.38F - (0.26F * between(u, 0.0F, 0.035F))) : (0.12F * (1.0F - between(u, 0.035F, 0.0425F))));
					else if (0.09F > u)
						color = over(color, rgb_t::white(), light * ((0.05F > u) ? between(u, 0.0425F, 0.05F) : (1.0F - between(u, 0.05F, 0.09F))));
					if (0.14F > v)
						color = over(color, rgb_t::white(), 0.16F * (1.0F - (v / 0.14F)));
					else if (0.82F < v)
						color = over(color, rgb_t::black(), 0.24F * between(v, 0.82F, 1.0F));
					if (py > (h - float(stripe))) // in full colour, nothing lies over it
						color = TALL_STRIPE[std::clamp(int(u * 3.0F), 0, 2)];
					color = over(color, rgb_t::white(), 0.10F * (1.5F - inside));
				}
				else if (TALL_BORDER != box.style)
					color = over(color, rgb_t::black(), 0.35F * (1.4F - inside));
				dest.pix(y, x) = rgb_t(u8(255.0F * std::clamp(inside + ((TALL_FLAT == box.style) ? 0.5F : 1.0F), 0.0F, 1.0F)), color.r(), color.g(), color.b());
			}
		}
		return;
	}
	bitmap_argb32 front(width, height);
	tall_draw_front(front, box, box.stripe);
	rgb_t const outline(0x0e, 0x09, 0x06);
	for (int y = 0; dest.height() > y; ++y)
	{
		for (int x = 0; dest.width() > x; ++x)
		{
			int const column(x - TALL_RIM), row(y - TALL_RIM);
			float const inside((std::min)({ float(column) + 0.5F, float(row) + 0.5F, float(width - column) - 0.5F, float(height - row) - 0.5F }));
			if (-1.0F > inside)
			{
				dest.pix(y, x) = rgb_t(0x00, outline.r(), outline.g(), outline.b());
				continue;
			}
			rgb_t color(front.pix(std::clamp(row, 0, height - 1), std::clamp(column, 0, width - 1)));
			float const at((float(column) + 0.5F) / float(width)), down((float(row) + 0.5F) / float(height));
			if ((0.0F <= at) && (0.016F > at))
				color = tall_mix(color, rgb_t::white(), 0.38F - (0.32F * at / 0.016F));
			else if (0.06F > at)
				color = tall_mix(color, rgb_t::black(), 0.16F * std::clamp(1.0F - ((at - 0.016F) / 0.044F), 0.0F, 1.0F));
			if (0.8F < down)
				color = tall_mix(color, rgb_t::black(), 0.22F * (std::min)((down - 0.8F) / 0.2F, 1.0F));
			if (1.6F > inside)
				color = tall_mix(color, outline, 0.75F * std::clamp(1.6F - inside, 0.0F, 1.0F));
			dest.pix(y, x) = rgb_t(u8(255.0F * std::clamp(inside + 1.0F, 0.0F, 1.0F)), color.r(), color.g(), color.b());
		}
	}
}

// the left side of a box: the edge of the picture goes on around the corner, or the poster's colours
void menu_select_launch::tall_render_side(bitmap_argb32 &dest, cover_design const &box)
{
	int const width(dest.width()), height(dest.height());
	tall_poster_colors const colors(box.hash);

	// (a small one will do for a narrow strip of it)
	int const front_height((std::max)(height / 2, 8)), front_width((std::max)(front_height * 3 / 4, 6));
	bitmap_argb32 front;
	if (box.picture.valid())
	{
		front.allocate(front_width, front_height);
		tall_draw_front(front, box, box.stripe);
	}
	for (int y = 0; height > y; ++y)
	{
		float const v((float(y) + 0.5F) / float(height));
		for (int x = 0; width > x; ++x)
		{
			float const u((float(x) + 0.5F) / float(width));
			rgb_t color;
			if (front.valid())
			{
				float const at((0.045F - (0.041F * u)) * float(front_width)), down((std::max)((v * float(front_height)) - 0.5F, 0.0F));
				int const column(std::clamp(int(at), 0, front_width - 2)), row(std::clamp(int(down), 0, front_height - 2));
				auto const across = [&front, column, at] (int y) { return tall_mix(rgb_t(front.pix(y, column)), rgb_t(front.pix(y, column + 1)), std::clamp(at - float(column), 0.0F, 1.0F)); };
				color = tall_mix(across(row), across(row + 1), std::clamp(down - float(row), 0.0F, 1.0F));
				color = tall_mix(color, rgb_t::black(), 0.28F);
			}
			else
			{
				color = (0.07F > v) ? colors.blocks[0] : tall_mix(colors.from, colors.to, v);
				if ((0.07F <= v) && (0.08F > v))
					color = tall_mix(color, rgb_t::black(), 0.35F);
			}

			// darker towards the back and the bottom, a light along the fold
			color = tall_mix(color, rgb_t::black(), 0.16F);
			if (0.6F > u)
				color = tall_mix(color, rgb_t::black(), 0.34F * (1.0F - (u / 0.6F)));
			if (0.88F < u)
				color = tall_mix(color, rgb_t::white(), 0.22F * ((u - 0.88F) / 0.12F));
			if (0.75F < v)
				color = tall_mix(color, rgb_t::black(), 0.22F * ((v - 0.75F) / 0.25F));
			float const edge((std::min)({ float(x) + 0.5F, float(y) + 0.5F, float(height - y) - 0.5F }));
			color = tall_mix(color, rgb_t(0x0e, 0x09, 0x06), 0.8F * std::clamp(1.6F - edge, 0.0F, 1.0F));
			dest.pix(y, x) = rgb_t(0xff, color.r(), color.g(), color.b());
		}
	}
}

// a light that fades out, for everything that shines or throws a shadow
void menu_select_launch::tall_render_glow(bitmap_argb32 &dest, bitmap_argb32 &source, const rectangle &sbounds, void *param)
{
	static constexpr float RINGS[] = { 0.0F, 0.3F, 0.62F, 1.0F }, ALPHA[] = { 1.0F, 0.66F, 0.2F, 0.0F };
	for (int y = 0; dest.height() > y; ++y)
	{
		for (int x = 0; dest.width() > x; ++x)
		{
			float const dx((2.0F * (float(x) + 0.5F) / float(dest.width())) - 1.0F), dy((2.0F * (float(y) + 0.5F) / float(dest.height())) - 1.0F);
			float const far(std::hypot(dx, dy));
			float alpha(0.0F);
			for (int i = 0; 3 > i; ++i)
			{
				if (far < RINGS[i + 1])
				{
					alpha = ALPHA[i] + ((ALPHA[i + 1] - ALPHA[i]) * (far - RINGS[i]) / (RINGS[i + 1] - RINGS[i]));
					break;
				}
			}
			dest.pix(y, x) = rgb_t(u8(255.0F * alpha), 0xff, 0xff, 0xff);
		}
	}
}

// a band of light in the colours of the rainbow, thinner towards its sides
void menu_select_launch::tall_render_band(bitmap_argb32 &dest, bitmap_argb32 &source, const rectangle &sbounds, void *param)
{
	for (int x = 0; dest.width() > x; ++x)
	{
		float const at((float(x) + 0.5F) / float(dest.width()));
		float const hue(std::fmod((at * 5.0F) + 4.0F, 6.0F));
		auto const part = [hue] (float n) { float const k(std::fmod(n + hue, 6.0F)); return u8(255.0F * (1.0F - (0.55F * (std::max)(0.0F, (std::min)({ k, 4.0F - k, 1.0F }))))); };
		rgb_t const color(u8(255.0F * (std::max)(1.0F - std::abs((2.0F * at) - 1.0F), 0.0F)), part(5.0F), part(3.0F), part(1.0F));
		for (int y = 0; dest.height() > y; ++y)
			dest.pix(y, x) = color;
	}
}


//-------------------------------------------------
//  a box that is turned, as seen from four times
//  its size away
//-------------------------------------------------

void menu_select_launch::draw_tall_box(tall_box &box, game_driver const *driver, float x0, float y0, float x1, float y1, float yaw, float pitch, float alpha, float sheen)
{
	int const style(m_t.style);
	float const aspect(x_aspect());
	float const width((x1 - x0) / aspect), height(y1 - y0);
	float const half(0.5F * width), tall(0.5F * height), deep(0.5F * tall_depth(style) * width), dist(4.0F * (std::max)(width, height));
	float const middle_x(0.5F * (x0 + x1)), middle_y(0.5F * (y0 + y1));

	// as large as goes into its place when it isn't touched
	float scale(1.0F);
	{
		float const s(std::sin(tall_turned(style))), c(std::cos(tall_turned(style)));
		auto const across = [s, c, dist] (float x, float z) { return ((x * c) + (z * s)) / (1.0F - (((z * c) - (x * s)) / dist)); };
		auto const away = [s, c, dist] (float x, float z) { return 1.0F - (((z * c) - (x * s)) / dist); };
		scale = (std::min)(width / (across(half, deep) - across(-half, -deep)), height / (2.0F * tall / away(-half, deep)));
	}
	float const sy(std::sin(yaw)), cy(std::cos(yaw)), sp(std::sin(pitch)), cp(std::cos(pitch));
	auto const project =
			[=] (float x, float y, float z, float *to)
			{
				float const tx((x * cy) + (z * sy)), tz((z * cy) - (x * sy));
				float const ty((y * cp) - (tz * sp)), away((y * sp) + (tz * cp));
				float const k(scale / (1.0F - (away / dist)));
				to[0] = middle_x + (tx * k * aspect);
				to[1] = middle_y + (ty * k);
			};
	u32 const flags(PRIMFLAG_BLENDMODE(BLENDMODE_ALPHA));
	auto const shape =
			[this, &project, flags] (float const (&points)[4][3], float const (&uv)[8], rgb_t color, render_texture *texture, float w, float h)
			{
				float corners[8];
				for (int i = 0; 4 > i; ++i)
					project(points[i][0], points[i][1], points[i][2], &corners[2 * i]);
				container().add_shape(corners, uv, color, texture, flags, w, h);
			};
	static constexpr float ALL[8] = { 0.0F, 0.0F, 1.0F, 0.0F, 1.0F, 1.0F, 0.0F, 1.0F };

	// it's drawn elsewhere: plain colours until it's there, and it doesn't jump in then
	render_texture *front, *drawn_side;
	float shown(0.0F);
	{
		float const pixels_high(target_size().second), pixels_wide(target_size().first);
		m_t.cover_width = int(std::lround(width * aspect * pixels_wide)) + (2 * TALL_RIM);
		m_t.cover_pixels_high = int(std::lround(height * pixels_high)) + (2 * TALL_RIM);
		m_t.cover_side = int(std::lround(2.0F * deep * aspect * pixels_wide));
		front = tall_front(box, driver, m_t.cover_width, m_t.cover_pixels_high, m_t.cover_side);
		drawn_side = box.side.get();
		if (front)
			shown = ui().options().ui_motion() ? std::clamp(std::chrono::duration<float>(std::chrono::steady_clock::now() - box.since).count() / 0.18F, 0.0F, 1.0F) : 1.0F;
	}
	tall_poster_colors const plain(box.hash);
	rgb_t const cardboard(
			(TALL_CARTRIDGE == style) ? tall_shell(box.hash) :
			(TALL_FRAME == style) ? rgb_t(0xff, 0x5a, 0x42, 0x18) :
			(TALL_BORDER == style) ? rgb_t(0xff, 0xb2, 0x20, 0x75) :
			tall_hsl(float(box.hash % 360), 0.49F, 0.17F));
	if ((TALL_BOX != style) && (0.0F < deep))
	{
		// what is between the front and the back, along round corners
		float const radius(tall_roundness(style) * width);
		constexpr int STEPS(4);
		std::array<std::pair<float, float>, 4 * (STEPS + 1)> outline;
		std::size_t n(0);
		for (int corner = 0; 4 > corner; ++corner)
		{
			float const x(((1 == corner) || (2 == corner)) ? (half - radius) : (radius - half)), y((2 <= corner) ? (tall - radius) : (radius - tall));
			for (int i = 0; STEPS >= i; ++i)
			{
				float const angle(float(M_PI) * (1.0F + (0.5F * (float(corner) + (float(i) / float(STEPS))))));
				outline[n++] = std::make_pair(x + (radius * std::cos(angle)), y + (radius * std::sin(angle)));
			}
		}
		for (std::size_t i = 0; n > i; ++i)
		{
			auto const p(outline[i]), q(outline[(i + 1) % n]);
			float const dx(q.first - p.first), dy(q.second - p.second), length(std::hypot(dx, dy));
			if (0.0005F > length)
				continue;
			// towards whoever looks at it? (outwards is to the left of the way around)
			float const nx(dy / length), ny(-dx / length);
			float const tx(nx * cy), tz(-nx * sy), ty((ny * cp) - (tz * sp)), away((ny * sp) + (tz * cp));
			float const mx(0.5F * (p.first + q.first)), my(0.5F * (p.second + q.second));
			float const ax(mx * cy), az(-mx * sy), ay((my * cp) - (az * sp)), ad((my * sp) + (az * cp));
			if (((-tx * ax) - (ty * ay) + (away * (dist - ad))) <= 0.0F)
				continue;
			float const light((std::max)(0.0F, (tx * -0.36F) + (ty * -0.62F) + (away * 0.70F)));
			rgb_t const color(tall_mix(rgb_t::black(), cardboard, (std::min)(0.42F + (0.55F * light), 1.0F)));
			shape({ { p.first, p.second, deep }, { q.first, q.second, deep }, { q.first, q.second, -deep }, { p.first, p.second, -deep } }, ALL, rgb_t(u8(255.0F * alpha), color.r(), color.g(), color.b()), nullptr, 0.0F, 0.0F);
		}
	}
	u8 const solid(255.0F * alpha), over(255.0F * alpha * shown);

	// the side that is seen, in the shade; then the edge above or below
	float const side((0.0F <= yaw) ? -half : half);
	if (TALL_BOX == style)
	{
		float nearer[2], farther[2];
		project(side, 0.0F, deep, nearer);
		project(side, 0.0F, -deep, farther);
		if ((0.0F <= yaw) ? (farther[0] < nearer[0]) : (farther[0] > nearer[0]))
		{
			// (in parts so that it looks right from the side; the other side is the same, turned and darker)
			bool const left(0.0F > side);
			constexpr int ROWS(4), COLUMNS(2);
			u8 const bright(left ? 0xff : 0xd4);
			if (1.0F > shown)
			{
				rgb_t const color(tall_mix(tall_mix(plain.from, plain.to, 0.5F), rgb_t::black(), 0.4F));
				shape({ { side, -tall, -deep }, { side, -tall, deep }, { side, tall, deep }, { side, tall, -deep } }, ALL, rgb_t(solid, color.r(), color.g(), color.b()), nullptr, 0.0F, 0.0F);
			}
			for (int row = 0; drawn_side && (0 < over) && (ROWS > row); ++row)
			{
				for (int column = 0; COLUMNS > column; ++column)
				{
					float const v0(float(row) / float(ROWS)), v1(float(row + 1) / float(ROWS)), u0(float(column) / float(COLUMNS)), u1(float(column + 1) / float(COLUMNS));
					float const from(-deep + (2.0F * deep * u0)), to(-deep + (2.0F * deep * u1)), ya(-tall + (height * v0)), yb(-tall + (height * v1));
					shape(
							{ { side, ya, from }, { side, ya, to }, { side, yb, to }, { side, yb, from } }, { u0, v0, u1, v0, u1, v1, u0, v1 },
							rgb_t(over, bright, bright, bright), drawn_side, 2.0F * deep * aspect, height);
				}
			}
		}
	}
	for (float const edge : { -tall, tall })
	{
		if (TALL_BOX != style)
			break;
		float nearer[2], farther[2];
		project(0.0F, edge, deep, nearer);
		project(0.0F, edge, -deep, farther);
		if ((0.0F > edge) ? (farther[1] < nearer[1]) : (farther[1] > nearer[1]))
		{
			rgb_t const color(tall_mix(cardboard, (0.0F > edge) ? rgb_t::white() : rgb_t::black(), 0.25F));
			shape({ { -half, edge, -deep }, { half, edge, -deep }, { half, edge, deep }, { -half, edge, deep } }, ALL, rgb_t(solid, color.r(), color.g(), color.b()), nullptr, 0.0F, 0.0F);
		}
	}

	// the front, in parts so that it looks right from the side
	float const pixels(float(target_size().second));
	float const rim(float(TALL_RIM) / pixels);
	constexpr int COLUMNS(6), ROWS(2);
	if (1.0F > shown)
	{
		rgb_t const color(tall_mix(plain.from, plain.to, 0.45F));
		if (TALL_FLAT == style)
			tall_soft(x0, y0, x1, y1, TALL_CORNER, 0.0F, rgb_t(solid, color.r(), color.g(), color.b()));
		else
			shape({ { -half, -tall, deep }, { half, -tall, deep }, { half, tall, deep }, { -half, tall, deep } }, ALL, rgb_t(solid, color.r(), color.g(), color.b()), nullptr, 0.0F, 0.0F);
	}
	for (int row = 0; front && (0 < over) && (ROWS > row); ++row)
	{
		for (int column = 0; COLUMNS > column; ++column)
		{
			float const u0(float(column) / float(COLUMNS)), u1(float(column + 1) / float(COLUMNS)), v0(float(row) / float(ROWS)), v1(float(row + 1) / float(ROWS));
			float const xa(-half - rim + ((width + (2.0F * rim)) * u0)), xb(-half - rim + ((width + (2.0F * rim)) * u1));
			float const ya(-tall - rim + ((height + (2.0F * rim)) * v0)), yb(-tall - rim + ((height + (2.0F * rim)) * v1));
			shape(
					{ { xa, ya, deep }, { xb, ya, deep }, { xb, yb, deep }, { xa, yb, deep } }, { u0, v0, u1, v0, u1, v1, u0, v1 },
					rgb_t(over, 0xff, 0xff, 0xff), front, (width + (2.0F * rim)) * aspect, height + (2.0F * rim));
		}
	}

	// light on it, that moves when it does
	auto const lit =
			[&] (float u, float v, float ru, float rv, rgb_t color)
			{
				float const u0((std::max)(u - ru, 0.0F)), u1((std::min)(u + ru, 1.0F)), v0((std::max)(v - rv, 0.0F)), v1((std::min)(v + rv, 1.0F));
				if ((u0 >= u1) || (v0 >= v1))
					return;
				auto const tu = [u, ru] (float at) { return (at - u + ru) / (2.0F * ru); };
				auto const tv = [v, rv] (float at) { return (at - v + rv) / (2.0F * rv); };
				shape(
						{ { -half + (width * u0), -tall + (height * v0), deep }, { -half + (width * u1), -tall + (height * v0), deep }, { -half + (width * u1), -tall + (height * v1), deep }, { -half + (width * u0), -tall + (height * v1), deep } },
						{ tu(u0), tv(v0), tu(u1), tv(v0), tu(u1), tv(v1), tu(u0), tv(v1) },
						color, m_t.glow.get(), 0.1F * aspect, 0.1F);
			};
	if (TALL_FLAT != style)
		lit(
			std::clamp(0.42F + ((yaw - tall_turned(style)) * 2.4F), -0.2F, 1.2F), std::clamp(0.18F + (pitch * 2.4F), -0.2F, 1.2F), 0.85F, 0.5F,
			rgb_t(u8(0x3a * alpha), 0xff, 0xff, 0xff));

	// a band of light on its way across
	if ((0.0F < sheen) && (1.0F > sheen))
	{
		// (it stays within round corners)
		float const corner((TALL_FLAT == style) ? (TALL_CORNER * line_height()) : (tall_roundness(style) * width)), bend((std::min)(corner / height, 0.2F));
		float const at[] = { 0.0F, 0.12F * bend, 0.4F * bend, bend, 0.26F, 0.42F, 0.58F, 0.74F, 1.0F - bend, 1.0F - (0.4F * bend), 1.0F - (0.12F * bend), 1.0F };
		auto const within =
				[corner, width, height] (float v)
				{
					float const over((std::max)(corner - ((std::min)(v, 1.0F - v) * height), 0.0F));
					return (corner - std::sqrt((std::max)((corner * corner) - (over * over), 0.0F))) / width;
				};
		float const reach(0.28F), slant(0.42F), mid(-reach - slant + ((1.0F + (2.0F * (reach + slant))) * sheen));
		for (std::size_t i = 0; (std::size(at) - 1) > i; ++i)
		{
			float const v0(at[i]), v1(at[i + 1]), in0(within(v0)), in1(within(v1));
			if (v0 >= v1)
				continue;
			float const c0(mid + (slant * (1.0F - (2.0F * v0)))), c1(mid + (slant * (1.0F - (2.0F * v1))));
			float const a0(std::clamp(c0 - reach, in0, 1.0F - in0)), b0(std::clamp(c0 + reach, in0, 1.0F - in0)), a1(std::clamp(c1 - reach, in1, 1.0F - in1)), b1(std::clamp(c1 + reach, in1, 1.0F - in1));
			if ((a0 >= b0) && (a1 >= b1))
				continue;
			auto const tu = [reach] (float at, float c) { return std::clamp((at - c + reach) / (2.0F * reach), 0.01F, 0.99F); };
			shape(
					{ { -half + (width * a0), -tall + (height * v0), deep }, { -half + (width * b0), -tall + (height * v0), deep }, { -half + (width * b1), -tall + (height * v1), deep }, { -half + (width * a1), -tall + (height * v1), deep } },
					{ tu(a0, c0), 0.5F, tu(b0, c0), 0.5F, tu(b1, c1), 0.5F, tu(a1, c1), 0.5F },
					rgb_t(u8(0x57 * alpha), 0xff, 0xff, 0xff), m_t.band.get(), 0.12F * aspect, 0.01F);
		}
	}
}


//-------------------------------------------------
//  what moves by itself: lights that drift, motes
//  that rise in them, and sparks for a favourite
//-------------------------------------------------

float menu_select_launch::tall_time()
{
	static auto const start(std::chrono::steady_clock::now());
	return std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
}

static float tall_random(u32 n)
{
	n = (n ^ 61) ^ (n >> 16);
	n *= 9;
	n ^= n >> 4;
	n *= 0x27d4eb2d;
	n ^= n >> 15;
	return float(n & 0xffff) / 65535.0F;
}

// a rectangle with round corners whose edge fades out: fast at first, long at the end (sizes in lines of text)
void menu_select_launch::tall_soft(float x0, float y0, float x1, float y1, float radius, float size, rgb_t color)
{
	static constexpr int STEPS(6), RINGS(3), POINTS(4 * (STEPS + 1));
	static constexpr float AT[RINGS + 1] = { 0.0F, 0.28F, 0.6F, 1.0F }, LEFT[RINGS + 1] = { 1.0F, 0.56F, 0.17F, 0.0F };
	if (!color.a() || (x1 <= x0) || (y1 <= y0))
		return;
	float const line(line_height()), aspect(x_aspect());
	float const r((std::min)({ radius * line, 0.5F * (y1 - y0), 0.5F * (x1 - x0) / aspect })), soft(size * line);
	std::array<std::array<std::pair<float, float>, POINTS>, RINGS + 1> outline;
	for (int corner = 0, n = 0; 4 > corner; ++corner) // from the upper end of the left edge
	{
		float const cx(((1 == corner) || (2 == corner)) ? (x1 - (r * aspect)) : (x0 + (r * aspect))), cy((2 <= corner) ? (y1 - r) : (y0 + r));
		for (int i = 0; STEPS >= i; ++i, ++n)
		{
			float const angle(float(M_PI) * (1.0F + (0.5F * (float(corner) + (float(i) / float(STEPS))))));
			for (int ring = 0; RINGS >= ring; ++ring)
			{
				float const far(r + (soft * AT[ring]));
				outline[ring][n] = std::make_pair(cx + (std::cos(angle) * far * aspect), cy + (std::sin(angle) * far));
			}
		}
	}
	auto const mesh(std::make_shared<render_mesh>());
	mesh->reserve((POINTS / 2) + (RINGS * POINTS));
	auto const add =
			[&mesh] (std::pair<float, float> const &a, std::pair<float, float> const &b, std::pair<float, float> const &c, std::pair<float, float> const &d, rgb_t near, rgb_t far)
			{
				mesh->emplace_back(render_mesh_quad{ { a.first, a.second, b.first, b.second, c.first, c.second, d.first, d.second }, { 0.5F, 0.5F, 0.5F, 0.5F, 0.5F, 0.5F, 0.5F, 0.5F }, { near, near, far, far } });
			};

	// inside: strips from the left half to the right one
	for (int i = 0; ((POINTS / 2) - 1) > i; ++i)
	{
		int const from(((POINTS / 4) + i) % POINTS), to(((POINTS / 4) - 1 - i + POINTS) % POINTS);
		add(outline[0][to], outline[0][from], outline[0][(from + 1) % POINTS], outline[0][(to - 1 + POINTS) % POINTS], color, color);
	}
	for (int ring = 0; RINGS > ring; ++ring)
	{
		for (int i = 0; POINTS > i; ++i)
		{
			int const next((i + 1) % POINTS);
			add(outline[ring][i], outline[ring][next], outline[ring + 1][next], outline[ring + 1][i], tall_fade(color, LEFT[ring]), tall_fade(color, LEFT[ring + 1]));
		}
	}
	container().add_mesh(mesh, m_t.glow.get(), PRIMFLAG_BLENDMODE(BLENDMODE_ALPHA), 0.1F * aspect, 0.1F);
}

// (only above a line, if there is one)
void menu_select_launch::tall_glow(float x, float y, float rx, float ry, rgb_t color, float until)
{
	float const y1((std::min)(y + ry, until));
	if (y1 <= (y - ry))
		return;
	float const v((y1 - y + ry) / (2.0F * ry));
	container().add_shape(
			{ x - rx, y - ry, x + rx, y - ry, x + rx, y1, x - rx, y1 }, { 0.0F, 0.0F, 1.0F, 0.0F, 1.0F, v, 0.0F, v },
			color, m_t.glow.get(), PRIMFLAG_BLENDMODE(BLENDMODE_ALPHA), 0.1F * x_aspect(), 0.1F);
}

template <typename T>
void menu_select_launch::tall_lights(T &&callback)
{
	ui_palette const &colors(palette());
	if ((2 > ui().options().ui_motion()) || (6 > (colors.page_top.r() + colors.page_top.g() + colors.page_top.b())))
		return; // (a black screen is meant to stay black)
	float const now(tall_time()), wide(1.0F / x_aspect()), size((std::max)(wide, 0.55F)), strong(colors.dark ? 1.0F : 0.7F);
	struct light { float x, y, dx, dy, speed, size, alpha; rgb_t color; };
	light const lights[] = {
			{ 0.22F, 0.16F, 0.24F, 0.08F, 0.16F, 0.62F, 0.20F, colors.lights[0] }, { 0.84F, 0.52F, 0.20F, 0.16F, 0.11F, 0.56F, 0.17F, colors.lights[1] }, { 0.34F, 0.92F, 0.26F, 0.10F, 0.09F, 0.52F, 0.17F, colors.lights[2] } };
	int n(0);
	for (light const &l : lights)
	{
		++n;
		float const x(l.x + (l.dx * std::sin((now * l.speed) + (float(n) * 1.7F)))), y(l.y + (l.dy * std::cos((now * l.speed * 1.3F) + (float(n) * 2.3F))));
		float const s(size * l.size * (1.0F + (0.12F * std::sin((now * l.speed * 1.9F) + float(n)))));
		callback(x, y, s * x_aspect(), 0.8F * s, tall_fade(l.color, l.alpha * strong));
	}
}

void menu_select_launch::draw_tall_lights(float until)
{
	tall_lights([this, until] (float x, float y, float rx, float ry, rgb_t color) { tall_glow(x, y, rx, ry, color, until); });
}

void menu_select_launch::draw_tall_dust(float until)
{
	if (2 > ui().options().ui_motion())
		return;
	ui_palette const &colors(palette());
	float const now(tall_time()), wide(1.0F / x_aspect()), unit((std::min)(wide, 1.0F) / 420.0F);
	rgb_t const color(colors.dark ? rgb_t(0xff, 0xed, 0xbf) : colors.accent);
	for (u32 i = 0; 44 > i; ++i)
	{
		// from its birth to its end, then somewhere else
		float const life((now / (11.0F + (tall_random((i * 5) + 1) * 15.0F))) + tall_random((i * 5) + 2));
		float const turn(std::floor(life)), part(life - turn);
		u32 const seed((i * 131) + (u32(turn) * 7919));
		float const x(tall_random(seed) + (std::sin((now * 0.5F) + float(i)) * 0.025F)), y(0.08F + (tall_random(seed + 1) * 0.98F) - (part * 0.16F));
		float const glint(0.55F + (0.45F * std::sin((now * (1.0F + tall_random(i)) * 1.6F) + (float(i) * 2.0F))));
		float const alpha(std::sin(part * 3.14159F) * glint * (colors.dark ? 0.75F : 0.5F));
		float const size(unit * (1.6F + (tall_random((i * 5) + 3) * 3.4F)) * 0.9F);
		if ((0.02F < alpha) && (y < until))
			tall_glow(x, y, size * x_aspect(), size, tall_fade(color, alpha), until);
	}
}

void menu_select_launch::draw_tall_sparks()
{
	float const t(std::chrono::duration<float>(std::chrono::steady_clock::now() - m_t.sparks_since).count());
	if ((1.0F <= t) || !m_t.sparks_seed)
		return;
	float const unit(line_height());
	static constexpr rgb_t COLORS[] = { rgb_t(0xff, 0x59, 0x7a), rgb_t(0xff, 0x8f, 0xa3), rgb_t(0xff, 0xd1, 0xdb), rgb_t(0xff, 0xcc, 0x57) };
	for (u32 i = 0; 28 > i; ++i)
	{
		auto const random = [this, i] (u32 n) { return tall_random((m_t.sparks_seed * 977) + (i * 13) + n); };
		float const angle(random(0) * 6.2831853F), speed(unit * (2.0F + (random(1) * 3.5F))), out(1.0F - ((1.0F - t) * (1.0F - t)));
		float const x(m_t.sparks_x + (std::cos(angle) * speed * out * x_aspect())), y(m_t.sparks_y + (std::sin(angle) * speed * out) - (unit * 1.25F * out) + (unit * 4.5F * t * t));
		rgb_t const color(tall_fade(COLORS[i % std::size(COLORS)], (std::min)((1.0F - t) * 1.8F, 1.0F)));
		float const size(unit * (0.15F + (random(2) * 0.2F)) * ((i % 3) ? 1.0F : 2.6F));
		if (i % 3)
			ui().draw_round_box(container(), x - (0.5F * size * x_aspect()), y - (0.5F * size), x + (0.5F * size * x_aspect()), y + (0.5F * size), color, 10.0F);
		else
			tall_icon(TOOLBAR_BITMAP_HEART_FILLED, x, y, size, color);
	}
}


//-------------------------------------------------
//  something to choose from a few things
//-------------------------------------------------

class menu_select_launch::tall_actions : public menu
{
public:
	struct action
	{
		int icon;
		std::string text, note, value;
		std::function<void ()> chosen;
		bool stays = false;     // a switch
		int picked = -1;        // or one of several, 1 for the one in use
	};
	using source = std::function<std::vector<action> ()>;

	tall_actions(mame_ui_manager &mui, render_target &target, std::string_view heading, std::string_view subheading, source &&actions) :
		menu(mui, target),
		m_source(std::move(actions))
	{
		set_heading(heading);
		set_subheading(subheading);
	}

private:
	virtual void populate() override
	{
		m_actions = m_source();
		for (std::size_t i = 0; m_actions.size() > i; ++i)
		{
			action const &a(m_actions[i]);
			menu_item &added(item(item_append(a.text, a.value, 0, reinterpret_cast<void *>(uintptr_t(i + 1)))));
			added.set_icon(a.icon).set_note(a.note);
			if (0 <= a.picked)
				added.set_picked(a.picked);
			if ((0 < a.picked) && !m_shown)
				set_selected_index(i);
		}
		m_shown = true;
		item_append(menu_item_type::SEPARATOR);
	}

	virtual void menu_activated() override { reset(reset_options::REMEMBER_REF); } // back from another sheet

	virtual bool handle(event const *ev) override
	{
		// (the app may take a moment for a switch)
		if (m_waiting && (std::chrono::milliseconds(200) < (std::chrono::steady_clock::now() - m_since)))
		{
			m_waiting = (std::chrono::seconds(2) > (std::chrono::steady_clock::now() - m_since));
			reset(reset_options::REMEMBER_REF);
		}
		if (!ev || !ev->itemref || (IPT_UI_SELECT != ev->iptkey))
			return false;
		action const chosen(m_actions[uintptr_t(ev->itemref) - 1]);
		if (!chosen.stays)
			stack_pop();
		chosen.chosen();
		if (chosen.stays)
		{
			m_waiting = true;
			m_since = std::chrono::steady_clock::now();
			reset(reset_options::REMEMBER_REF);
		}
		return false;
	}

	virtual bool click_activates() const override { return true; }

	source const m_source;
	std::vector<action> m_actions;
	bool m_waiting = false, m_shown = false;
	std::chrono::steady_clock::time_point m_since;
};


//-------------------------------------------------
//  one of several, that is used right away
//-------------------------------------------------

class menu_select_launch::tall_choices : public menu
{
public:
	struct choice { int icon; char const *text, *note; };

	tall_choices(mame_ui_manager &mui, render_target &target, std::string_view heading, std::vector<choice> &&choices, std::function<int ()> &&current, std::function<void (int)> &&use, std::shared_ptr<int> showing = nullptr) :
		menu(mui, target),
		m_showing(std::move(showing)),
		m_choices(std::move(choices)),
		m_current(std::move(current)),
		m_use(std::move(use))
	{
		set_heading(heading);
		set_subheading(_("sheet", "Tap one and it is used right away"));
		if (m_showing)
			++*m_showing;
	}

	virtual ~tall_choices()
	{
		if (m_showing)
			--*m_showing;
	}

private:
	virtual void populate() override
	{
		int const current(m_current());
		for (std::size_t i = 0; m_choices.size() > i; ++i)
		{
			choice const &c(m_choices[i]);
			menu_item &added(item(item_append(_("sheet", c.text), 0, reinterpret_cast<void *>(uintptr_t(i + 1)))));
			added.set_icon(c.icon).set_picked(int(i) == current);
			if (c.note)
				added.set_note(_("sheet", c.note));
			if ((int(i) == current) && !m_shown)
				set_selected_index(i);
		}
		m_shown = true;
		item_append(menu_item_type::SEPARATOR);
	}

	virtual bool handle(event const *ev) override
	{
		if (!ev || !ev->itemref || (IPT_UI_SELECT != ev->iptkey))
			return false;
		m_use(int(uintptr_t(ev->itemref)) - 1);
		ui().save_ui_options();
		reset(reset_options::REMEMBER_REF);
		return true;
	}

	virtual bool click_activates() const override { return true; }

	std::shared_ptr<int> const m_showing; // (the list may be gone before this)
	std::vector<choice> const m_choices;
	std::function<int ()> const m_current;
	std::function<void (int)> const m_use;
	bool m_shown = false;
};


//-------------------------------------------------
//  how everything looks: a skin is used as soon as
//  it is chosen, so that it can be seen
//-------------------------------------------------

class menu_select_launch::tall_looks : public menu
{
public:
	tall_looks(mame_ui_manager &mui, render_target &target) : menu(mui, target)
	{
		set_heading(_("selmenu-tall", "Skins and Effects"));
	}

private:
	struct setting { char const *option, *name; std::vector<char const *> values; };

	static std::vector<setting> const &settings()
	{
		static std::vector<setting> const result{
				{ OPTION_UI_THEME, N_p("selmenu-tall", "Light or Dark"), { N_p("selmenu-tall", "Like the Phone"), N_p("selmenu-tall", "Light"), N_p("selmenu-tall", "Dark") } },
				{ OPTION_UI_MOTION, N_p("selmenu-tall", "Moving Effects"), { N_p("selmenu-tall", "None, Smoothest"), N_p("selmenu-tall", "Normal"), N_p("selmenu-tall", "Splendid") } },
				{ OPTION_COVER_TILT, N_p("selmenu-tall", "Covers Turn with the Phone"), { N_p("selmenu-tall", "Off"), N_p("selmenu-tall", "On") } },
				{ OPTION_LIST_WALL, N_p("selmenu-tall", "Games Are Shown as"), { N_p("selmenu-tall", "List"), N_p("selmenu-tall", "Wall of Covers") } },
				{ OPTION_COVER_SIZE, N_p("selmenu-tall", "Size of the Covers"), { N_p("selmenu-tall", "Small"), N_p("selmenu-tall", "Medium"), N_p("selmenu-tall", "Large") } } };
		return result;
	}

	virtual void populate() override
	{
		for (std::size_t i = 0; settings().size() > i; ++i)
		{
			setting const &s(settings()[i]);
			int const most(int(s.values.size()) - 1), value(std::clamp(ui().options().int_value(s.option), 0, most));
			item_append(
					_("selmenu-tall", s.name), _("selmenu-tall", s.values[value]),
					(value ? FLAG_LEFT_ARROW : 0) | ((most > value) ? FLAG_RIGHT_ARROW : 0),
					reinterpret_cast<void *>(uintptr_t(i + 1)));
		}
		item_append(menu_item_type::SEPARATOR);
		for (int i = 0; skin_count() > i; ++i)
		{
			bool const current(ui().options().ui_skin() == i);
			item_append(
					current ? util::string_format(_("selmenu-tall", "%1$s (in use)"), skin_name(i)) : std::string(skin_name(i)),
					util::string_format("%08x", u32(skin_color(i))), FLAG_COLOR_BOX,
					reinterpret_cast<void *>(uintptr_t(SKIN + i)));
		}
		item_append(menu_item_type::SEPARATOR);
	}

	virtual bool handle(event const *ev) override
	{
		if (!ev || !ev->itemref)
			return false;
		uintptr_t const ref(reinterpret_cast<uintptr_t>(ev->itemref));
		if (SKIN <= ref)
		{
			if (IPT_UI_SELECT != ev->iptkey)
				return false;
			ui().options().set_value(OPTION_UI_SKIN, int(ref - SKIN), OPTION_PRIORITY_CMDLINE);
		}
		else
		{
			setting const &s(settings()[ref - 1]);
			int const most(int(s.values.size()) - 1);
			int value(std::clamp(ui().options().int_value(s.option), 0, most));
			switch (ev->iptkey)
			{
			case IPT_UI_LEFT: value = (std::max)(value - 1, 0); break;
			case IPT_UI_RIGHT: value = (std::min)(value + 1, most); break;
			case IPT_UI_SELECT: value = (most > value) ? (value + 1) : 0; break;
			default: return false;
			}
			ui().options().set_value(s.option, value, OPTION_PRIORITY_CMDLINE);
		}
		m_changed = true;
		ui().choose_palette();
		reset(reset_options::REMEMBER_REF);
		return true;
	}

	virtual void menu_dismissed() override
	{
		if (m_changed)
			ui().save_ui_options();
	}

	virtual bool click_activates() const override { return true; }

	static constexpr uintptr_t SKIN = 100;
	bool m_changed = false;
};


// next to nothing on it: a black screen, some text
static bool tall_nearly_one_color(bitmap_argb32 const &bitmap)
{
	std::vector<u32> counts(1 << 12);
	u32 most(0), all(0);
	for (int y = 0; bitmap.height() > y; ++y)
	{
		for (int x = 0; bitmap.width() > x; ++x, ++all)
		{
			u32 const p(bitmap.pix(y, x));
			most = (std::max)(most, ++counts[((p >> 4) & 0x00f) | ((p >> 8) & 0x0f0) | ((p >> 12) & 0xf00)]);
		}
	}
	return (u64(most) * 100) > (u64(all) * 93);
}

#include "covers.ipp"


//-------------------------------------------------
//  small things to draw with
//-------------------------------------------------

void menu_select_launch::tall_text(std::string_view text, float x, float y, float width, text_layout::text_justify justify, rgb_t color, float size, text_layout::word_wrapping wrap)
{
	ui().draw_text_full(
			target(),
			text, x, y, width, justify, wrap,
			mame_ui_manager::NORMAL, color, rgb_t::transparent(),
			nullptr, nullptr, size);
}

void menu_select_launch::tall_icon(unsigned icon, float x, float y, float size, rgb_t color)
{
	texture_ptr_vector const &textures(m_cache.toolbar_textures());
	if (textures.size() > (2 * icon))
	{
		float const half(0.5F * size);
		container().add_quad(x - (half * x_aspect()), y - half, x + (half * x_aspect()), y + half, color, textures[2 * icon].get(), PRIMFLAG_BLENDMODE(BLENDMODE_ALPHA));
	}
}

bool menu_select_launch::tall_hit(int what, float x0, float y0, float x1, float y1)
{
	m_t.hits.emplace_back(tall_state::hit{ what, x0, y0, x1, y1 });
	return (pointer_action::TALL_BUTTON == m_pointer_action) && (m_clicked_line == what) && pointer_in_rect(x0, y0, x1, y1);
}

// covers the corners of a picture, so that it looks round
void menu_select_launch::tall_corners(float x0, float y0, float x1, float y1, float radius, unsigned corners)
{
	float const pixel(1.0F / float(target_size().second));
	int const steps(std::clamp(int(radius / pixel / 1.5F), 3, 14));
	for (unsigned corner = 0; 4 > corner; ++corner)
	{
		if (!BIT(corners, corner))
			continue;
		bool const right(BIT(corner, 0)), below(BIT(corner, 1));
		float const at_x(right ? x1 : x0), at_y(below ? y1 : y0);
		rgb_t color(background_color_at(at_x, at_y));
		tall_lights(
				[&color, at_x, at_y] (float x, float y, float rx, float ry, rgb_t light)
				{
					static constexpr float RINGS[] = { 0.0F, 0.3F, 0.62F, 1.0F }, ALPHA[] = { 1.0F, 0.66F, 0.2F, 0.0F };
					float const far(std::hypot((at_x - x) / rx, (at_y - y) / ry));
					for (int i = 0; 3 > i; ++i)
					{
						if (far < RINGS[i + 1])
						{
							color = tall_mix(color, light, float(light.a()) / 255.0F * (ALPHA[i] + ((ALPHA[i + 1] - ALPHA[i]) * (far - RINGS[i]) / (RINGS[i + 1] - RINGS[i]))));
							break;
						}
					}
				});
		for (int i = 0; steps > i; ++i)
		{
			float const from(radius * float(i) / float(steps)), to(radius * float(i + 1) / float(steps));
			float const middle(radius - (0.5F * (from + to)));
			float const inset((radius - std::sqrt((radius * radius) - (middle * middle))) * x_aspect());
			float const top(below ? (y1 - to) : (y0 + from)), bottom(below ? (y1 - from) : (y0 + to));
			if (right)
				container().add_rect(x1 - inset, top, x1, bottom, color, PRIMFLAG_BLENDMODE(BLENDMODE_NONE));
			else
				container().add_rect(x0, top, x0 + inset, bottom, color, PRIMFLAG_BLENDMODE(BLENDMODE_NONE));
		}
	}
}

// a small one for a card in the list, made of the name if there is no picture
void menu_select_launch::tall_thumb(float x0, float y0, float x1, float y1, tall_box const &box)
{
	tall_poster_colors const colors(box.hash);
	rgb_t const from(colors.from), to(colors.to);
	float const radius(0.22F * line_height());
	ui().draw_round_box(container(), x0, y0, x1, y0 + (2.0F * radius), from, 0.22F, mame_ui_manager::ROUND_TOP);
	ui().draw_round_box(container(), x0, y1 - (2.0F * radius), x1, y1, to, 0.22F, mame_ui_manager::ROUND_BOTTOM);
	float const top(y0 + radius), bottom(y1 - radius);
	for (int i = 0; 5 > i; ++i)
		container().add_rect(x0, top + ((bottom - top) * float(i) / 5.0F), x1, top + ((bottom - top) * float(i + 1) / 5.0F), tall_mix(from, to, float(i) / 4.0F), PRIMFLAG_BLENDMODE(BLENDMODE_NONE));
	for (int i = 0; 3 > i; ++i)
	{
		float const width((x1 - x0) / 3.0F), inset(radius * x_aspect());
		container().add_rect(
				x0 + (width * float(i)) + (i ? 0.0F : inset), y0, x0 + (width * float(i + 1)) - ((2 > i) ? 0.0F : inset), y0 + (0.09F * (y1 - y0)),
				colors.blocks[i], PRIMFLAG_BLENDMODE(BLENDMODE_ALPHA));
	}
}

//-------------------------------------------------
//  pictures for the covers: those there are files
//  of, and what the preview showed, which is only
//  kept for as long as this is open
//-------------------------------------------------

auto menu_select_launch::make_tall_texture(texture_scaler_func scaler, void *param) -> tall_texture
{
	render_manager &render(machine().render());
	return tall_texture(render.texture_alloc(scaler, param), [&render] (render_texture *texture) { render.texture_free(texture); });
}

auto menu_select_launch::tall_cover_of(game_driver const *driver, std::string_view name, std::string_view about) -> tall_box &
{
	// not more than there is space for: what isn't on the display goes first
	std::size_t const bytes((std::max)(std::size_t(m_t.cover_width) * m_t.cover_pixels_high * 5, std::size_t(1)));
	if (m_t.covers.size() > std::clamp<std::size_t>((96 << 20) / bytes, 40, 200))
	{
		for (auto it = m_t.covers.begin(); m_t.covers.end() != it; )
		{
			if ((m_t.frame - it->second.used) > 2)
				it = m_t.covers.erase(it);
			else
				++it;
		}
	}

	u32 hash(2166136261U);
	for (char const ch : name)
		hash = (hash ^ u8(ch)) * 16777619U;
	std::uintptr_t const key(driver ? reinterpret_cast<std::uintptr_t>(driver) : ((std::uintptr_t(hash) << 1) | 1U));
	auto const [found, added](m_t.covers.try_emplace(key));
	tall_box &box(found->second);
	if (added)
	{
		box.hash = hash;
		box.name = tall_short_name(name);
		box.about = about;
		box.looked = !driver;
		if (cover_loader::kept const *const kept = cover_loader::instance().recall(key))
		{
			box.pixels = kept->pixels;
			box.look = kept->style;
			box.width = kept->width;
			box.height = kept->height;
			box.found = box.looked = kept->found; // (there may be a picture by now if there was none)
		}
	}
	box.used = m_t.frame;
	return box;
}

auto menu_select_launch::make_tall_texture(std::shared_ptr<cover_pixels const> const &pixels, bitmap_argb32 const &bitmap) -> tall_texture
{
	// (the pixels are needed as long as the texture is)
	render_manager &render(machine().render());
	tall_texture result(render.texture_alloc(), [&render, pixels] (render_texture *texture) { render.texture_free(texture); });
	result->set_bitmap(const_cast<bitmap_argb32 &>(bitmap), bitmap.cliprect(), TEXFORMAT_ARGB32);
	return result;
}

// what there is of it; and it's asked for if that isn't what is needed
render_texture *menu_select_launch::tall_front(tall_box &box, game_driver const *driver, int width, int height, int side_width, bool poster)
{
	cover_design design;
	design.style = m_t.style;
	design.stripe = palette().flat && ((TALL_FLAT == m_t.style) || (TALL_BOX == m_t.style)); // only the gallery has it
	int const style(design.style), looks(design.look());
	bool const fits(box.pixels && (box.look == looks) && ((box.width * 100) >= (width * 92)) && ((box.width * 100) <= ((width * 140) + 1600)));
	bool const look(driver && (!box.looked || (box.found && !fits)));
	if (look || (!fits && !box.found && poster))
	{
		std::pair<int, int> const inside(tall_content_size(style, width, height));
		bool ready(look);
		if (!look)
		{
			// a few milliseconds of this in a frame
			if (!box.texts || (box.texts_width != inside.first))
			{
				if (!m_t.texts_made || (std::chrono::milliseconds(4) > (std::chrono::steady_clock::now() - m_t.texts_since)))
				{
					if (!m_t.texts_made++)
						m_t.texts_since = std::chrono::steady_clock::now();
					tall_collect_texts(box, inside.first, inside.second);
				}
			}
			ready = box.texts && (box.texts_width == inside.first);
		}
		if (ready)
		{
			cover_job &job(m_t.jobs.emplace_back());
			job.key = driver ? reinterpret_cast<std::uintptr_t>(driver) : ((std::uintptr_t(box.hash) << 1) | 1U);
			job.serial = box.serial;
			job.driver = driver;
			job.look = look;
			job.width = width;
			job.height = height;
			job.side_width = side_width;
			job.design.hash = box.hash;
			job.design.style = style;
			job.design.stripe = design.stripe;
			job.design.corner = TALL_CORNER * line_height() * float(target_size().second) / float((std::max)(width - (2 * TALL_RIM), 1));
			if (look)
				job.folders = m_t.folders;
			else
				job.design.texts = box.texts;
		}
	}
	if (!box.pixels || (box.look != looks))
		return nullptr;
	if (!box.front)
	{
		box.front = make_tall_texture(box.pixels, box.pixels->front);
		if (box.pixels->side.valid())
			box.side = make_tall_texture(box.pixels, box.pixels->side);
	}
	return box.front.get();
}

// what was drawn since the last frame
void menu_select_launch::tall_take_covers()
{
	m_t.jobs.clear();
	m_t.texts_made = 0;

	// a picture that was found here is there from now on
	if (m_t.saving.valid() && (std::future_status::ready == m_t.saving.wait_for(std::chrono::seconds(0))))
	{
		m_t.saving.get();
		cover_loader::instance().forget_folders();
		if (m_t.saved_for)
			tall_forget_cover(*std::exchange(m_t.saved_for, nullptr));
	}

	// (each is sent to the graphics chip: not too many at once)
	for (cover_done &done : cover_loader::instance().take(6))
	{
		auto const found(m_t.covers.find(done.key));
		if (m_t.covers.end() == found)
		{
			if (done.pixels)
				cover_loader::instance().keep(done.key, cover_loader::kept{ done.pixels, done.found, done.style, done.width, done.height });
			continue;
		}
		tall_box &box(found->second);
		if (box.serial != done.serial)
			continue;
		if (done.looked)
		{
			box.looked = true;
			box.found = done.found;
		}
		if (!done.pixels)
			continue;
		if (box.front)
			m_t.old_textures.emplace_back(std::move(box.front));
		if (box.side)
			m_t.old_textures.emplace_back(std::move(box.side));
		box.front = tall_texture();
		box.side = tall_texture();
		if (!box.pixels || (box.look != done.style))
			box.since = std::chrono::steady_clock::now();
		box.pixels = done.pixels;
		box.look = done.style;
		box.width = done.width;
		box.height = done.height;
		box.texts.reset();
		cover_loader::instance().keep(done.key, cover_loader::kept{ done.pixels, done.found, done.style, done.width, done.height });
	}
}

void menu_select_launch::tall_send_jobs()
{
	cover_loader::instance().submit(std::move(m_t.jobs));
	m_t.jobs.clear();
}



//-------------------------------------------------
//  the title comes first and stands for some
//  seconds, a game played by itself or a story
//  follows; what comes before it, legal notices,
//  has less on it or is soon gone
//-------------------------------------------------

bool menu_select_launch::title_picker::add(bitmap_rgb32 const &bitmap, int width, int height, double time)
{
	constexpr double BEGIN(8.0), END(40.0);     // the self test isn't it (seconds)
	constexpr int LONG_ENOUGH(25), SOONER(60);  // 4 and 10 seconds, in steps of ten frames
	if ((BEGIN > time) || ((time - last) < 0.16))
		return false;
	int const steps((0.0 > last) ? 1 : std::clamp(int(((time - last) * 6.0) + 0.5), 1, 12));
	last = time;

	// a small one to compare
	constexpr int WIDTH(96), HEIGHT(72);
	std::vector<u16> thumb(WIDTH * HEIGHT);
	std::vector<u32> counts(1 << 12);
	for (int y = 0; HEIGHT > y; ++y)
	{
		for (int x = 0; WIDTH > x; ++x)
		{
			rgb_t const p(bitmap.pix(((y * 2) + 1) * height / (2 * HEIGHT), ((x * 2) + 1) * width / (2 * WIDTH)));
			thumb[(y * WIDTH) + x] = ((p.r() >> 3) << 11) | ((p.g() >> 2) << 5) | (p.b() >> 3);
			++counts[((p.r() >> 4) << 8) | ((p.g() >> 4) << 4) | (p.b() >> 4)];
		}
	}
	std::size_t differ(0);
	for (std::size_t i = 0; current.size() > i; ++i)
		differ += (current[i] != thumb[i]) ? 1 : 0;
	if (!current.empty() && ((differ * 100) <= (thumb.size() * 12)))
	{
		// but for something blinking on it
		current_length += steps;
	}
	else
	{
		// how much there is to see: 0 for one colour, about 1 for a few words on black, 3 and more for a scene
		current = std::move(thumb);
		current_length = 1;
		current_worth = 0.0F;
		for (u32 const count : counts)
		{
			if (count)
				current_worth -= float(count) / float(WIDTH * HEIGHT) * std::log2(float(count) / float(WIDTH * HEIGHT));
		}
	}
	seen += steps;
	float const left(std::exp(-float(seen) / float(SOONER)));
	float const worth((std::min)(current_worth, 1.0F) * float((std::min)(current_length, LONG_ENOUGH)) * left);
	if ((0.25F <= current_worth) && (worth > best_worth))
	{
		best_worth = worth;
		best.allocate(width, height);
		for (int y = 0; height > y; ++y)
		{
			for (int x = 0; width > x; ++x)
				best.pix(y, x) = bitmap.pix(y, x) | 0xff000000;
		}
	}
	return (best_worth > (float(LONG_ENOUGH) * left)) || (END < time); // (nothing after it can be better)
}

// it is a cover from now on, also the next time
void menu_select_launch::tall_keep_title(title_picker &picker, std::string_view name, bool show)
{
	if (!picker.driver || !picker.best.valid())
		return;
	if (show)
		m_t.saved_for = picker.driver;
	tall_find_folders();
	for (tall_folder const &folder : m_t.folders)
	{
		if (folder.own)
		{
			auto const bitmap(std::make_shared<bitmap_argb32>(std::move(picker.best)));
			if (m_t.saving.valid())
				m_t.saving.wait();
			m_t.saving = std::async(
					std::launch::async,
					[path = folder.path, file_name = std::string(picker.driver->name) + ".png", bitmap] ()
					{
						emu_file file(path, OPEN_FLAG_WRITE | OPEN_FLAG_CREATE | OPEN_FLAG_CREATE_PATHS);
						if (!file.open(file_name))
							util::png_write_bitmap(file, nullptr, *bitmap, 0, nullptr);
					});
			break;
		}
	}
	picker.driver = nullptr;
}

// the live preview of a game without a cover finds one for it
void menu_select_launch::tall_watch(game_driver const &driver, std::string_view name)
{
	if (&driver != m_t.pictured)
	{
		tall_keep_title(m_t.picker, m_t.picker_name); // what the last one had so far
		m_t.pictured = &driver;
		m_t.picker = title_picker();
		m_t.picker_name = name;
		m_t.picker_decided = false;
	}
	else if (!m_t.picker_decided)
	{
		// (whether it has one is known a moment later)
		tall_box const &box(tall_cover_of(&driver, name, driver.year));
		m_t.picker_decided = box.looked;
		if (box.looked && !box.found)
			m_t.picker.driver = &driver;
	}
	else if (m_t.picker.driver && m_cache.preview_width)
	{
		if (m_t.picker.add(m_cache.preview_bitmap(), m_cache.preview_width, m_cache.preview_height, preview::picture_time()))
			tall_keep_title(m_t.picker, m_t.picker_name);
	}
}


// covers and flyers, titles, those found here, and the last one taken while playing
void menu_select_launch::tall_find_folders()
{
	if (m_t.looked_for_folders)
		return;
	m_t.looked_for_folders = true;
	m_t.folders.emplace_back(tall_folder{ ui().own_covers_path(), true, false, true });
	std::string first;
	auto const add =
			[this, &first] (char const *paths, bool screens)
			{
				path_iterator iterator(paths);
				std::string path;
				while (iterator.next(path))
				{
					if (first.empty())
						first = path;
					m_t.folders.emplace_back(tall_folder{ path, screens, false });
				}
			};
	add(ui().options().value(OPTION_COVER_PATH), false);
	add(ui().options().value(OPTION_FLYERS_PATH), false);
	add(ui().options().value(OPTION_TITLES_PATH), true);
	if (!first.empty())
		m_t.folders.emplace_back(tall_folder{ util::path_concat(first, "from_games"), true, true });
	add(machine().options().value(OPTION_SNAPSHOT_DIRECTORY), true);
	cover_loader::instance().forget_folders(); // (a game may have left something)
	path_iterator paths(ui().options().ui_path());
	std::string path;
	if (paths.next(path))
		cover_loader::instance().set_small_folder(util::path_concat(path, "small_covers"));
}

void menu_select_launch::tall_look_for_covers()
{
	tall_tell_wanted();

	// look again when more were downloaded
	int done, total;
	if (myosd_covers_progress(done, total) && (m_t.downloaded != done))
	{
		m_t.downloaded = done;
		cover_loader::instance().forget_folders();
		for (auto &cover : m_t.covers)
			cover.second.looked = cover.second.looked && cover.second.found;
	}

	// the rows after and before those on the display are next
	if (m_t.jobs.empty() && m_t.cover_width)
	{
		auto const ask =
				[this] (int i)
				{
					game_driver const *const driver(((0 <= i) && (m_available_items > i)) ? item_driver(i) : nullptr);
					if (driver && ui().options().list_wall())
						tall_front(tall_cover_of(driver, item(i).text(), item(i).subtext().empty() ? driver->year : ""), driver, m_t.cover_width, m_t.cover_pixels_high, m_t.cover_side);
				};
		for (int i = 0; (2 * m_t.columns) > i; ++i)
			ask(m_t.last + i);
		for (int i = 1; m_t.columns >= i; ++i)
			ask(m_t.first - i);
	}
	tall_send_jobs();
}

void menu_select_launch::tall_forget_cover(game_driver const &driver)
{
	cover_loader::instance().forget_folders();
	cover_loader::instance().drop(reinterpret_cast<std::uintptr_t>(&driver));
	auto const found(m_t.covers.find(reinterpret_cast<std::uintptr_t>(&driver)));
	if (m_t.covers.end() == found)
		return;
	tall_box &box(found->second);
	box.looked = box.found = false;
	++box.serial;
	if (box.front)
		m_t.old_textures.emplace_back(std::move(box.front));
	if (box.side)
		m_t.old_textures.emplace_back(std::move(box.side));
	box.front = tall_texture();
	box.side = tall_texture();
	box.pixels.reset();
}

// what is to be downloaded: those on the display first, then all in the order of the list
void menu_select_launch::tall_tell_wanted()
{
	if (m_is_swlist || !myosd_covers_on())
		return;
	auto const add =
			[] (std::string &text, game_driver const &driver)
			{
				int const clone(driver_list::non_bios_clone(driver));
				text.append(driver.name).append(1, '\t').append(driver.type.fullname()).append(1, '\t');
				if (0 <= clone)
					text.append(driver_list::driver(clone).name).append(1, '\t').append(driver_list::driver(clone).type.fullname());
				text.append(1, '\n');
			};
	std::vector<game_driver const *> wanted;
	for (int i = m_t.first; m_t.last > i; ++i)
	{
		game_driver const *const driver(item_driver(i));
		if (!driver)
			continue;
		tall_box const &box(tall_cover_of(driver, item(i).text(), item(i).subtext().empty() ? driver->year : ""));
		if (box.looked && !box.found)
			wanted.emplace_back(driver);
	}
	if (wanted != m_t.wanted)
	{
		m_t.wanted = wanted;
		std::string text;
		for (game_driver const *const driver : wanted)
			add(text, *driver);
		myosd_want_covers(false, std::move(text));
	}
	if (m_t.wanted_items != m_available_items)
	{
		m_t.wanted_items = m_available_items;
		std::string text;
		for (int i = 0; m_available_items > i; ++i)
		{
			if (game_driver const *const driver = item_driver(i))
				add(text, *driver);
		}
		myosd_want_covers(true, std::move(text));
	}
}

//-------------------------------------------------
//  where everything is
//-------------------------------------------------

void menu_select_launch::place_tall()
{
	if (m_have_tabs && show_left_panel())
		toggle_left_panel(); // (there is a sheet with those)

	float const line(line_height()), lx(line * x_aspect());
	bool const wall(ui().options().list_wall());
	bool const wide(target_size().first > target_size().second);
	int const selection((selected_index() < m_available_items) ? selected_index() : -1);
	if (selection != m_t.closed_for)
		m_t.closed_for = -1;

	m_t.pad = 0.6F * lx;
	m_t.bar_top = 0.35F * line;
	m_t.bar_bottom = m_t.bar_top + (TALL_BAR * line);
	m_t.tabs_top = m_t.bar_bottom + (0.65F * line);
	float const tabs_bottom(m_t.tabs_top + (m_have_tabs ? (TALL_TABS * line) : 0.0F));
	m_t.note_beside = wide && m_have_tabs;
	m_t.note_top = m_t.note_beside ? (m_t.tabs_top + (0.5F * (TALL_TABS - TALL_NOTE) * line)) : (tabs_bottom + (0.25F * line));
	float const below(m_t.note_beside ? (tabs_bottom + (0.35F * line)) : (m_t.note_top + ((TALL_NOTE + 0.45F) * line)));

	// the card: over the systems, or beside them
	m_t.card = show_right_panel() && (0 < m_available_items) && (0 > m_t.closed_for) && !*m_t.choosing_looks;
	m_t.card_left = m_t.pad;
	m_t.card_right = wide ? std::clamp(0.001F * float(ui().options().picture_size(false)), 0.28F, 0.62F) : (1.0F - m_t.pad);
	float const full((m_t.card_right - m_t.card_left) / x_aspect());
	float const usual((std::min)(TALL_PICTURE * full, 0.36F));
	float top(below), left(m_t.pad);
	m_t.card_top = below;
	if (!m_t.card)
	{
		m_t.picture_bottom = m_t.card_bottom = m_t.card_top;
	}
	else if (wide)
	{
		m_t.card_bottom = 1.0F - (0.7F * line);
		m_t.picture_bottom = m_t.card_bottom - (TALL_STRIP * line);
		left = m_t.card_right + (0.9F * lx);
	}
	else
	{
		float const chosen(usual * float(ui().options().picture_size(true)) / float(TALL_PICTURE_SIZE));
		m_t.picture_bottom = m_t.card_top + std::clamp(chosen, 0.3F * full, (std::min)(1.2F * full, 0.6F));
		m_t.card_bottom = m_t.picture_bottom + (TALL_STRIP * line);
		top = m_t.card_bottom + (0.35F * line);
	}
	m_t.content_top = std::ceil(top * 256.0F) / 256.0F; // see draw_background_top
	m_t.content_cut = std::ceil((top - (0.33F * line)) * 256.0F) / 256.0F; // the light around the first ones goes up to there

	// letters beside the systems, where there is room for them
	float const height(1.0F - m_t.content_top);
	int const letter_count(m_index_items.size() + 1);
	bool const letters(!m_index_items.empty() && (12 < m_available_items) && ((height - (0.8F * line)) > (float(letter_count) * 0.3F * line)));
	m_t.letters_left = 1.0F - (letters ? (1.8F * lx) : 0.0F);
	m_t.letter_height = (std::min)((height - (0.8F * line)) / float(letter_count), 1.6F * line);
	m_t.letters_top = m_t.content_top + (0.5F * (height - (m_t.letter_height * float(letter_count))));

	// the systems themselves
	m_t.left = left;
	m_t.right = letters ? (m_t.letters_left - (0.2F * lx)) : (1.0F - m_t.pad);
	float const units((m_t.right - m_t.left) / lx);
	if (wall)
	{
		static constexpr int COLUMNS[] = { 4, 3, 2 };
		int const base(COLUMNS[std::clamp(ui().options().cover_size(), 0, 2)]);
		m_t.columns = (std::max)(base, int((units * float(base) / 21.0F) + 0.5F));
		m_t.gap = 0.75F * lx;
		m_t.cell_width = (m_t.right - m_t.left - (m_t.gap * float(m_t.columns - 1))) / float(m_t.columns);
		m_t.cover_height = m_t.cell_width / x_aspect() * 4.0F / 3.0F;
		m_t.cell_height = m_t.cover_height + (3.5F * line);
	}
	else
	{
		// as many as chosen when the picture has its usual size
		float const space(wide ? height : (1.0F - below - usual - ((TALL_STRIP + 0.35F) * line)));
		m_t.columns = (std::max)(int((units / 30.0F) + 0.5F), 1);
		m_t.gap = 0.5F * lx;
		m_t.cell_width = (m_t.right - m_t.left - (m_t.gap * float(m_t.columns - 1))) / float(m_t.columns);
		m_t.cover_height = 0.0F;
		m_t.cell_height = std::clamp(space / float((std::max)(ui().options().list_rows(!wide), 1)), 1.0F * line, 4.8F * line);
	}

	// how far it can be scrolled, and back to what is selected if that changed
	int const rows((m_available_items + m_t.columns - 1) / m_t.columns);
	float const visible(height / m_t.cell_height);
	m_t.first_position = -0.45F * line / m_t.cell_height;
	m_t.last_position = (std::max)(float(rows) + (0.6F * line / m_t.cell_height) - visible, m_t.first_position);
	int const shape((m_t.columns * 2) + (wall ? 1 : 0));
	bool const other_list((m_t.shown_items != m_available_items) || (m_t.shown_shape != shape));
	if (other_list)
		animate_tall_wall();
	if ((0 <= selection) && (other_list || (m_t.shown_selection != selection)))
	{
		float const row(selection / m_t.columns);
		if (other_list)
			m_t.position = row - (0.5F * (visible - 1.0F));
		else if (row < m_t.position)
			m_t.position = row + m_t.first_position;
		else if ((row + 1.0F) > (m_t.position + visible))
			m_t.position = row + 1.0F - visible;
	}
	m_t.shown_items = m_available_items;
	m_t.shown_shape = shape;
	m_t.shown_selection = selection;
	m_t.position = std::clamp(m_t.position, m_t.first_position, m_t.last_position);
	m_t.first = int((std::max)(m_t.position, 0.0F)) * m_t.columns;
	m_t.last = (std::min)((int(std::ceil(m_t.position + visible)) + 1) * m_t.columns, m_available_items);

	// this is what the handling of keys goes by
	top_line = m_t.first;
	m_primary_lines = (std::max)(int(visible), 1) * m_t.columns;
	m_visible_lines = m_visible_items = (std::min)(m_primary_lines, m_available_items);
	m_right_panel_width = m_t.card_right - m_t.card_left;
	m_right_content_vbounds = std::make_pair(m_t.card_top, m_t.picture_bottom);
	m_right_content_hbounds = std::make_pair(m_t.card_left, m_t.card_right);
	m_right_vbounds = std::make_pair(m_t.card_top, m_t.card_bottom);
	auto const filters(std::make_pair(m_t.bar_bottom + (0.3F * line), 1.0F - (0.8F * line)));
	if (filters != m_primary_vbounds)
	{
		m_primary_vbounds = filters;
		m_left_items_hbounds = std::make_pair(0.0F, -1.0F); // work it out again
	}
}

int menu_select_launch::tall_item_at(float x, float y) const
{
	if ((y < m_t.content_top) || (x < m_t.left) || (x >= m_t.right))
		return -1;
	int const row(int(std::floor(((y - m_t.content_top) / m_t.cell_height) + m_t.position)));
	if (0 > row)
		return -1;
	int const column((x - m_t.left) / (m_t.cell_width + m_t.gap));
	int const index((row * m_t.columns) + column);
	return ((column < m_t.columns) && (index < m_available_items)) ? index : -1;
}


//-------------------------------------------------
//  draw everything
//-------------------------------------------------

void menu_select_launch::draw_tall(u32 flags)
{
	// something else has the whole display
	if (m_t.covered)
		return;

	float const line(line_height());
	++m_t.frame;
	m_t.old_textures.clear();
	if (!m_t.glow)
	{
		m_t.glow = make_tall_texture(&menu_select_launch::tall_render_glow);
		m_t.band = make_tall_texture(&menu_select_launch::tall_render_band);
	}
	m_t.hits.clear();
	m_t.style = tall_cover_style();
	tall_find_folders();
	tall_take_covers();
	m_available_items = item_count() - m_skip_main_items;
	if (selected_index() < m_available_items)
		m_prev_selected = nullptr;
	m_cache.cache_toolbar(machine(), target(), 1.5F * line * x_aspect(), 1.5F * line);
	place_tall();

	// the phone went over to its other colours
	if (!ui().options().ui_theme() && (m_t.system_dark != int(myosd_system_is_dark())))
	{
		m_t.system_dark = int(myosd_system_is_dark());
		ui().choose_palette();
	}
	draw_background();
	draw_tall_lights(2.0F);
	draw_tall_dust(2.0F);
	if (0 < m_available_items)
		draw_tall_items(flags);
	else
		tall_text(_("Nothing here"), 0.0F, (0.5F * (m_t.content_top + 1.0F)) - line, 1.0F, text_layout::text_justify::CENTER, palette().on_page_dim, line);
	draw_background_top(m_t.content_cut); // over what is partly scrolled out
	draw_tall_lights(m_t.content_cut);
	draw_tall_dust(m_t.content_cut);
	draw_tall_bar(flags);
	m_preview_live = m_preview_live && m_t.card;
	if (m_t.card)
		draw_tall_card(flags);
	draw_tall_letters(flags);
	draw_tall_sparks();
	tall_look_for_covers();

	// filters come over it all
	if (show_left_panel())
		container().add_rect(0.0F, 0.0F, 1.0F, 1.0F, rgb_t(0x90, 0x05, 0x03, 0x02), PRIMFLAG_BLENDMODE(BLENDMODE_ALPHA));
	draw_left_panel(flags);

	if (m_ui_error)
	{
		container().add_rect(0.0F, 0.0F, 1.0F, 1.0F, rgb_t(0xa0, 0x05, 0x03, 0x02), PRIMFLAG_BLENDMODE(BLENDMODE_ALPHA));
		ui().draw_text_box(target(), m_error_text, text_layout::text_justify::CENTER, 0.5f, 0.5f, UI_RED_COLOR);
	}
}


//-------------------------------------------------
//  the bar: options, which systems, search,
//  colours, how to list them, and more; tabs;
//  how many there are and who made this
//-------------------------------------------------

void menu_select_launch::draw_tall_bar(u32 flags)
{
	float const line(line_height()), lx(line * x_aspect());
	ui_palette const &colors(palette());
	rgb_t const page_ink(colors.on_page), ink(colors.flat ? colors.on_page : colors.text);
	float const top(m_t.bar_top), bottom(m_t.bar_bottom), middle(0.5F * (top + bottom));
	float const button(2.3F * lx);
	if (!colors.flat)
	{
		float const more(0.2F * line);
		if (colors.dark)
			ui().draw_shadow(container(), 0.6F * m_t.pad, top - more, 1.0F - (0.6F * m_t.pad), bottom + more, 10.0F);
		ui().draw_round_box(container(), 0.6F * m_t.pad, top - more, 1.0F - (0.6F * m_t.pad), bottom + more, colors.card, 10.0F);
		ui().draw_round_frame(container(), 0.6F * m_t.pad, top - more, 1.0F - (0.6F * m_t.pad), bottom + more, colors.line, 10.0F);
	}

	bool const main(is_special_main_menu());
	bool pressed(tall_hit(tall_state::OPTIONS, 0.0F, 0.0F, m_t.pad + button, bottom));
	tall_icon(main ? unsigned(TOOLBAR_BITMAP_OPTIONS) : unsigned(TOOLBAR_BITMAP_ARROW_LEFT), m_t.pad + (0.5F * button), middle, 1.15F * line, pressed ? UI_ACCENT_COLOR : ink);

	float right(1.0F - ((colors.flat ? 0.5F : 1.0F) * m_t.pad));
	auto const icon =
			[this, &right, button, middle, bottom, line, ink] (int what, unsigned bitmap)
			{
				bool const down(tall_hit(what, right - button, 0.0F, right, bottom));
				tall_icon(bitmap, right - (0.5F * button), middle, 1.15F * line, down ? UI_ACCENT_COLOR : ink);
				right -= button;
			};
	icon(tall_state::MORE, TOOLBAR_BITMAP_MORE);
	bool const searching(!m_search.empty() && accept_search());
	if (!searching)
	{
		icon(tall_state::REFRESH, TOOLBAR_BITMAP_REFRESH);
		icon(tall_state::SKIN, TOOLBAR_BITMAP_PALETTE);
		icon(tall_state::SEARCH, TOOLBAR_BITMAP_SEARCH);
	}

	// which systems these are, or what is looked for
	int current(-1);
	std::vector<std::string> const names(m_have_tabs ? tab_names(current) : std::vector<std::string>());
	float const left(m_t.pad + button + (0.2F * lx));
	std::string text[3];
	make_topbox_text(text[0], text[1], text[2]);
	auto const separator(text[0].find('\t'));
	std::string const count((std::string::npos != separator) ? text[0].substr(separator + 1) : text[0]);
	if (searching)
	{
		right -= 0.2F * lx;
		tall_hit(tall_state::SEARCH, left, 0.0F, right, bottom);
		ui().draw_round_box(container(), left, top, right, bottom, UI_RAISED_COLOR, 10.0F);
		ui().draw_round_frame(container(), left, top, right, bottom, UI_ACCENT_COLOR, 10.0F);
		tall_icon(TOOLBAR_BITMAP_SEARCH, left + (1.35F * lx), middle, 1.15F * line, UI_ACCENT_COLOR);
		tall_hit(tall_state::CLEAR, right - (2.4F * lx), 0.0F, right, bottom);
		tall_icon(TOOLBAR_BITMAP_CLOSE, right - (1.3F * lx), middle, 1.15F * line, UI_ACCENT_COLOR);
		std::string const found(string_format(_("%1$d found"), m_available_items));
		float const width(ui().get_string_width(target(), found, 0.8F * line));
		tall_text(found, right - (2.5F * lx) - width, middle - (0.4F * line), width + (0.1F * lx), text_layout::text_justify::LEFT, UI_DIM_COLOR, 0.8F * line);
		float const text_left(left + (2.25F * lx));
		tall_text(m_search, text_left, middle - (0.5F * line), right - (2.8F * lx) - width - text_left, text_layout::text_justify::LEFT, ink, line);
	}
	else
	{
		static constexpr int FILTERS = 3;
		std::string const title(
				!m_have_tabs ? text[0].substr(0, separator) : (FILTERS == current) ? names[FILTERS] : std::string(_("selmenu-tall", "MAME Arcade")));
		float const size(1.12F * line);
		float const width((std::min)(ui().get_string_width(target(), title, size) + ((m_have_tabs ? 5.2F : 3.4F) * lx), right - left - (0.2F * lx)));
		pressed = tall_hit(m_have_tabs ? int(tall_state::TAB + FILTERS) : int(tall_state::ABOUT), left, 0.0F, left + width, bottom);
		ui().draw_round_box(container(), left, top, left + width, bottom, pressed ? tall_mix(UI_RAISED_COLOR, UI_ACCENT_COLOR, 0.2F) : UI_RAISED_COLOR, 10.0F);
		ui().draw_round_frame(container(), left, top, left + width, bottom, UI_ACCENT_COLOR, 10.0F);
		tall_icon(TOOLBAR_BITMAP_GAMEPAD, left + (1.35F * lx), middle, 1.2F * line, UI_ACCENT_COLOR);
		tall_text(title, left + (2.3F * lx), middle - (0.5F * size), width - ((m_have_tabs ? 4.6F : 2.6F) * lx), text_layout::text_justify::LEFT, UI_HEADING_COLOR, size);
		if (m_have_tabs)
			tall_icon(TOOLBAR_BITMAP_CHEVRON_DOWN, left + width - (1.3F * lx), middle, 1.0F * line, UI_DIM_COLOR);
	}

	// the colours of the machine
	if (colors.flat)
	{
		float const y(bottom + (0.32F * line)), high((std::max)(0.1F * line, 2.0F / float(target_size().second)));
		for (int i = 0; 3 > i; ++i)
			container().add_rect(float(i) / 3.0F, y, float(i + 1) / 3.0F, y + high, TALL_STRIPE[i], PRIMFLAG_BLENDMODE(BLENDMODE_NONE));
	}

	// the tabs are as wide as their names
	float tabs_right(m_t.pad);
	if (m_have_tabs)
	{
		static constexpr std::pair<int, unsigned> TABS[] = {
				{ 0, TOOLBAR_BITMAP_GRID }, { 2, TOOLBAR_BITMAP_HEART_FILLED }, { 1, TOOLBAR_BITMAP_HISTORY }, { 4, TOOLBAR_BITMAP_GEAR } };
		std::vector<std::pair<int, unsigned> > shown;
		for (auto const &tab : TABS)
		{
			if (names.size() > tab.first)
				shown.emplace_back(tab);
		}
		bool const wide(target_size().first > target_size().second);
		float const space((wide ? 0.62F : (1.0F - m_t.pad)) - m_t.pad);
		float const gap(0.3F * lx), between(0.25F * lx);
		float size(0.93F * line), inner, total;
		do
		{
			total = 0.0F;
			for (auto const &tab : shown)
				total += ui().get_string_width(target(), names[tab.first], size);
			inner = space - (gap * float(shown.size() - 1)) - total - ((between + (0.95F * size * x_aspect())) * float(shown.size()));
			inner = (std::min)(0.5F * inner / float(shown.size()), 0.75F * lx);
			size *= 0.95F;
		}
		while ((inner < (0.25F * lx)) && (size > (0.6F * line)));
		size /= 0.95F;
		inner = (std::max)(inner, 0.12F * lx);

		float const symbol(0.95F * size), y0(m_t.tabs_top), y1(y0 + (TALL_TABS * line));
		// the chips, then the colour of the chosen one on its way from the last one, then the names
		auto const now(std::chrono::steady_clock::now());
		struct place { float x, width, name_width; bool on; };
		std::vector<place> places;
		float x(m_t.pad);
		for (auto const &[index, bitmap] : shown)
		{
			float const name_width(ui().get_string_width(target(), names[index], size));
			float const width((2.0F * inner) + (symbol * x_aspect()) + between + name_width);
			// (the settings are the last item of the menu for those who have no touch screen)
			bool const focused(m_skip_main_items && ((names.size() - 1) == index) && (focused_menu::MAIN == get_focus()) && (selected_index() == (item_count() - 1)));
			bool const on(focused || ((current == index) && !(m_skip_main_items && (selected_index() == (item_count() - 1)))));
			bool const down(tall_hit(tall_state::TAB + index, x - (0.5F * gap), y0 - (0.2F * line), x + width + (0.5F * gap), y1 + (0.15F * line)));
			ui().draw_round_box(container(), x, y0, x + width, y1, tall_fade(page_ink, down ? 0.28F : 0.11F), 10.0F);
			if (on)
			{
				if (m_t.shown_tab != index)
				{
					m_t.tab_from = m_t.tab_x;
					m_t.tab_from_width = m_t.tab_width;
					m_t.tab_since = (0 <= m_t.shown_tab) ? now : std::chrono::steady_clock::time_point();
					m_t.shown_tab = index;
				}
				m_t.tab_x = x;
				m_t.tab_width = width;
			}
			places.emplace_back(place{ x, width, name_width, on });
			x += width + gap;
		}
		if (std::any_of(places.begin(), places.end(), [] (place const &p) { return p.on; }))
		{
			float part(ui().options().ui_motion() ? std::clamp(std::chrono::duration<float>(now - m_t.tab_since).count() / 0.26F, 0.0F, 1.0F) : 1.0F);
			part = 1.0F - ((1.0F - part) * (1.0F - part) * (1.0F - part));
			float const from(m_t.tab_from + ((m_t.tab_x - m_t.tab_from) * part)), wide(m_t.tab_from_width + ((m_t.tab_width - m_t.tab_from_width) * part));
			ui().draw_gradient_box(container(), from, y0, from + wide, y1, UI_ACCENT_COLOR, UI_ACCENT2_COLOR);
		}
		else
		{
			m_t.shown_tab = -1;
		}
		for (int i = 0; places.size() > i; ++i)
		{
			place const &p(places[i]);
			rgb_t const color(p.on ? UI_ON_ACCENT_COLOR : page_ink);
			tall_icon(shown[i].second, p.x + inner + (0.5F * symbol * x_aspect()), 0.5F * (y0 + y1), symbol, color);
			tall_text(names[shown[i].first], p.x + inner + (symbol * x_aspect()) + between, 0.5F * (y0 + y1 - size), p.name_width + inner, text_layout::text_justify::LEFT, color, size, text_layout::word_wrapping::NEVER);
		}
		tabs_right = x;
	}

	// how many there are, and who made this or what is being downloaded
	{
		float const size(0.93F * line), y(m_t.note_top + (0.5F * TALL_NOTE * line));
		float const until(1.0F - m_t.pad - (0.25F * lx));
		float const width(ui().get_string_width(target(), count, size));
		int done, total;
		bool const downloading(myosd_covers_progress(done, total) && (done < total));
		int found;
		bool offline;
		myosd_covers_found(found, offline);
		std::string const other(
				!downloading ? text[1] : offline ? std::string(_("cover", "The servers with covers don't answer, trying again")) :
				string_format(_("cover", "Covers %1$d / %2$d, found %3$d"), done, total, found));
		float from(m_t.pad + (0.25F * lx) + width + (0.7F * lx));
		if (m_t.note_beside)
		{
			tall_text(count, until - width, y - (0.5F * size), width + (0.1F * lx), text_layout::text_justify::LEFT, colors.on_page_dim, size);
			from = tabs_right + (0.4F * lx);
		}
		else
		{
			tall_text(count, m_t.pad + (0.25F * lx), y - (0.5F * size), width + (0.1F * lx), text_layout::text_justify::LEFT, colors.on_page_dim, size);
		}
		float const to(m_t.note_beside ? (until - width - (0.8F * lx)) : until);
		float const small((std::min)((downloading ? 0.93F : 0.72F) * line, line * 0.98F * (to - from) / (std::max)(get_string_width(other), 0.01F)));
		if ((0.45F * line) < small)
			tall_text(other, from, y - (0.5F * small), to - from, text_layout::text_justify::RIGHT, downloading ? page_ink : tall_fade(colors.on_page_dim, 0.85F), small);
		if (downloading && !m_t.note_beside)
		{
			float const high(0.1F * line), bar(m_t.note_top + ((TALL_NOTE + 0.08F) * line));
			ui().draw_round_box(container(), m_t.pad, bar, 1.0F - m_t.pad, bar + high, tall_fade(page_ink, 0.16F), 10.0F);
			container().add_rect(m_t.pad, bar, m_t.pad + ((1.0F - (2.0F * m_t.pad)) * float(done) / float(total)), bar + high, UI_PRIMARY_COLOR, PRIMFLAG_BLENDMODE(BLENDMODE_ALPHA));
		}
	}
}


//-------------------------------------------------
//  the selected system: how it runs, what it is,
//  and the buttons for it below that
//-------------------------------------------------

void menu_select_launch::draw_tall_card(u32 flags)
{
	float const line(line_height()), lx(line * x_aspect());
	float const left(m_t.card_left), right(m_t.card_right);
	float const radius(0.65F);
	bool const picture(RP_IMAGES == m_right_panel);

	if (picture)
	{
		container().add_rect(left, m_t.card_top, right, m_t.picture_bottom, rgb_t(0xff, 0x00, 0x00, 0x00), PRIMFLAG_BLENDMODE(BLENDMODE_NONE));
		arts_render(flags);
	}
	else
	{
		m_preview_live = false;
		container().add_rect(left, m_t.card_top, right, m_t.picture_bottom, ui().colors().panel_color(), PRIMFLAG_BLENDMODE(BLENDMODE_ALPHA));
		m_right_content_vbounds.first += 0.5F * line;
		infos_render(flags);
	}

	// below the picture
	ui().draw_round_box(container(), left, m_t.picture_bottom, right, m_t.card_bottom, rgb_t(0xff, ui().colors().panel_color().r(), ui().colors().panel_color().g(), ui().colors().panel_color().b()), radius, mame_ui_manager::ROUND_BOTTOM);
	container().add_rect(left, m_t.picture_bottom, right, m_t.picture_bottom + (1.0F / float(target_size().second)), UI_RULE_COLOR, PRIMFLAG_BLENDMODE(BLENDMODE_ALPHA));
	tall_corners(left, m_t.card_top, right, m_t.card_bottom, radius * line, mame_ui_manager::ROUND_ALL);
	ui().draw_round_frame(container(), left, m_t.card_top, right, m_t.card_bottom, tall_fade(UI_ACCENT_COLOR, 0.5F), radius);

	if (!get_selection_ptr())
		return;
	ui_software_info const *software;
	ui_system_info const *system;
	get_selection(software, system);
	bool const is_software(software && !software->startempty);
	game_driver const *const driver(system ? system->driver : software ? software->driver : nullptr);
	float const middle(0.5F * (m_t.picture_bottom + m_t.card_bottom));
	float const size(2.05F * line);
	float x(right - (0.6F * lx));

	// start it
	{
		char const *const text(_("selmenu-tall", "Start"));
		float const width(get_string_width(text) + (2.95F * lx));
		bool const pressed(tall_hit(tall_state::START, x - width - (0.15F * lx), m_t.picture_bottom, right + (0.3F * lx), m_t.card_bottom));
		ui().draw_gradient_box(container(), x - width, middle - (0.5F * size), x, middle + (0.5F * size), pressed ? tall_mix(UI_ACCENT_COLOR, rgb_t::white(), 0.3F) : UI_ACCENT_COLOR, UI_ACCENT2_COLOR);
		tall_icon(TOOLBAR_BITMAP_PLAY, x - width + (1.25F * lx), middle, 1.0F * line, UI_ON_ACCENT_COLOR);
		tall_text(text, x - width + (2.05F * lx), middle - (0.5F * line), width, text_layout::text_justify::LEFT, UI_ON_ACCENT_COLOR, line, text_layout::word_wrapping::NEVER);
		x -= width + (0.4F * lx);
	}

	// faster without sound, or as it is; and away with it
	auto const round =
			[this, middle, size, line, lx, &x] (int what, unsigned bitmap, bool on)
			{
				float const width(size * x_aspect());
				bool const pressed(tall_hit(what, x - width - (0.15F * lx), m_t.picture_bottom, x + (0.15F * lx), m_t.card_bottom));
				if (on)
					ui().draw_gradient_box(container(), x - width, middle - (0.5F * size), x, middle + (0.5F * size), UI_ACCENT_COLOR, UI_ACCENT2_COLOR);
				else
					ui().draw_round_box(container(), x - width, middle - (0.5F * size), x, middle + (0.5F * size), tall_fade(UI_INK_COLOR, pressed ? 0.3F : 0.09F), 10.0F);
				tall_icon(bitmap, x - (0.5F * width), middle, 1.05F * line, on ? UI_ON_ACCENT_COLOR : UI_DIM_COLOR);
				x -= width + (0.35F * lx);
			};
	if (m_preview_live)
		round(tall_state::SPEED, TOOLBAR_BITMAP_FAST, ui_options::PREVIEW_FAST == ui().options().preview_mode());
	round(tall_state::CLOSE, TOOLBAR_BITMAP_CLOSE, false);

	// what it is; a tap shows more
	tall_hit(tall_state::ABOUT, left, m_t.picture_bottom, x, m_t.card_bottom);
	float text_left(left + (0.7F * lx));
	if (m_preview_live)
	{
		// it is running: bars that go up and down
		float const now(std::fmod(std::chrono::duration<float>(std::chrono::steady_clock::now().time_since_epoch()).count(), 1000.0F));
		for (int i = 0; 3 > i; ++i)
		{
			float const up(0.35F + (0.65F * std::abs(std::sin((now * (3.1F + (float(i) * 0.9F))) + (float(i) * 1.7F)))));
			float const from(text_left + (float(i) * 0.27F * lx)), base(middle + (0.4F * line));
			container().add_rect(from, base - (0.8F * line * up), from + (0.15F * lx), base, UI_ACCENT_COLOR, PRIMFLAG_BLENDMODE(BLENDMODE_ALPHA));
		}
		text_left += 1.1F * lx;
	}
	float const width(x - text_left);
	std::string const title(item((selected_index() < m_available_items) ? selected_index() : 0).text());
	std::string about;
	if (is_software)
	{
		about = string_format("%s \u00b7 %s", software->year, software->publisher);
	}
	else if (driver)
	{
		system_flags const &details(get_system_flags(*driver));
		about = string_format(
				"%s \u00b7 %s \u00b7 %s",
				(details.emulation_flags() & device_t::flags::NOT_WORKING) ? _("selmenu-tall", "Doesn't work") : m_preview_live ? _("selmenu-tall", "Preview") : _("selmenu-tall", "Works"),
				driver->year, driver->manufacturer);
	}
	tall_text(title, text_left, middle - (1.05F * line), width, text_layout::text_justify::LEFT, UI_INK_COLOR, 1.02F * line);
	tall_text(about, text_left, middle + (0.14F * line), width, text_layout::text_justify::LEFT, UI_DIM_COLOR, 0.82F * line);

	if (m_preview_live && !is_software && driver)
		tall_watch(*driver, title);
}


//-------------------------------------------------
//  the systems, as covers or as cards
//-------------------------------------------------

void menu_select_launch::draw_tall_items(u32 flags)
{
	float const line(line_height()), lx(line * x_aspect());
	bool const wall(ui().options().list_wall());
	ui_palette const &colors(palette());
	bool const dark(colors.dark);
	int const motion(ui().options().ui_motion());
	auto const now(std::chrono::steady_clock::now());
	float const seconds(tall_time());
	float const breath((1 < motion) ? (0.5F + (0.5F * std::sin(seconds * 2.6F))) : 0.5F);

	// the selected box turns to the front, and the last one back
	if (m_t.facing != selected_index())
	{
		m_t.last_facing = std::exchange(m_t.facing, selected_index());
		m_t.facing_since = now;
	}
	float turn(motion ? std::clamp(std::chrono::duration<float>(now - m_t.facing_since).count() / 0.42F, 0.0F, 1.0F) : 1.0F);
	turn = 1.0F - ((1.0F - turn) * (1.0F - turn) * (1.0F - turn));
	float tilt_yaw(0.0F), tilt_pitch(0.0F);
	if ((1 < motion) && ui().options().cover_tilt())
		myosd_cover_tilt(tilt_yaw, tilt_pitch);
	float const wall_age(motion ? std::chrono::duration<float, std::milli>(now - m_t.wall_since).count() : 10000.0F);
	bool const coming(1200.0F > wall_age);
	favorite_manager const &favorites(mame_machine_manager::instance()->favorite());
	for (int i = m_t.first; m_t.last > i; ++i)
	{
		menu_item const &entry(item(i));
		game_driver const *const driver(item_driver(i));
		bool const current(i == selected_index());
		bool const pressed((pointer_action::TALL_ITEM == m_pointer_action) && (m_clicked_line == i));
		bool const broken(entry.flags() & FLAG_NOT_WORKING);
		bool const favorite(driver && favorites.is_favorite_system(*driver));
		std::string const about(driver ? util::string_format("%s \u00b7 %s", driver->year, driver->manufacturer) : std::string());
		float const cell_left(m_t.left + (float(i % m_t.columns) * (m_t.cell_width + m_t.gap)));
		float x0(cell_left);
		float y0(m_t.content_top + ((float(i / m_t.columns) - m_t.position) * m_t.cell_height));
		float x1(x0 + m_t.cell_width);
		rgb_t color(current ? UI_ACCENT_COLOR : broken ? colors.unavailable : wall ? colors.on_page : colors.text);
		if (current && wall && !colors.flat)
			color = colors.on_page;

		// each comes into its place a little after the one before
		float in(1.0F);
		if (coming)
		{
			int const n(i - m_t.first);
			in = std::clamp((wall_age - float(((n % m_t.columns) * 45) + ((n / m_t.columns) * 50))) / 420.0F, 0.0F, 1.0F);
			in = 1.0F - ((1.0F - in) * (1.0F - in) * (1.0F - in));
			y0 += (1.0F - in) * 0.75F * line;
			color = tall_fade(color, in);
		}
		tall_box &box(tall_cover_of(driver, entry.text(), (driver && entry.subtext().empty()) ? driver->year : ""));

		if (wall)
		{
			float y1(y0 + m_t.cover_height);
			float const caption(y1 + (0.35F * line));
			if (pressed)
			{
				x0 += 0.1F * lx;
				x1 -= 0.1F * lx;
				y0 += 0.13F * line;
				y1 -= 0.13F * line;
			}
			if (current)
			{
				// light around it
				tall_soft(x0, y0, x1, y1, (TALL_FLAT == m_t.style) ? TALL_CORNER : 0.1F, 1.05F, tall_fade(UI_PRIMARY_COLOR, in * (0.34F + (0.45F * breath))));
			}
			else if (TALL_BORDER == m_t.style)
			{
				// it shines
				tall_soft(x0, y0, x1, y1, 0.2F, 0.5F, rgb_t(u8(in * (110.0F + (50.0F * breath))), 0xff, 0x2f, 0xa8));
			}
			else if (TALL_FLAT == m_t.style)
			{
				// it floats a little above the page
				float const size(pressed ? 0.26F : 0.52F), down(size * line / 3.0F);
				tall_soft(x0, y0 + down, x1, y1 + down, TALL_CORNER, size, rgb_t(u8(in * (dark ? 0x8c : 0x33)), 0x00, 0x00, 0x00));
			}
			else
			{
				// it stands on something
				float const d((x1 - x0) / 14.0F), size(pressed ? 0.32F : 0.65F), down(size * line / 3.0F);
				tall_soft(x0 + d, y0 + (2.0F * d / x_aspect()) + down, x1 - (0.5F * d), y1 + down, 0.4F, size, rgb_t(u8(in * (dark ? 0x8c : 0x33)), 0x00, 0x00, 0x00));
				tall_glow(0.5F * (x0 + x1), y1, 0.55F * (x1 - x0), 0.4F * line, rgb_t(u8(in * (dark ? 0xc0 : 0x6a)), 0x00, 0x00, 0x00));
			}

			// turned a little with the phone, the finger and where it is on the page, the selected one to the front
			{
				float const forward((i == m_t.facing) ? turn : (i == m_t.last_facing) ? (1.0F - turn) : 0.0F);
				float yaw((tall_turned(m_t.style) * (1.0F - (0.55F * forward))) + (0.8F * tilt_yaw)), pitch(0.8F * tilt_pitch);
				pitch -= (0.5F * (y0 + y1) - (0.5F * (m_t.content_top + 1.0F))) * 0.16F / (1.0F - m_t.content_top);
				if (1 < motion)
				{
					yaw += std::sin(seconds * 1.1F) * 0.13F * forward;
					pitch += std::sin(seconds * 0.8F) * 0.05F * forward;
				}
				if (pressed && motion)
				{
					yaw -= 0.22F * (m_base_pointer.first - (0.5F * (x0 + x1))) / (x1 - x0);
					pitch += 0.22F * (m_base_pointer.second - (0.5F * (y0 + y1))) / (y1 - y0);
				}
				yaw += (1.0F - in) * 1.1F;
				if (TALL_FLAT == m_t.style)
					yaw = pitch = 0.0F;
				int const n(i - m_t.first);
				float const sheen(((1 < motion) && !coming) ? ((std::fmod(seconds, 6.5F) - (0.13F * float((n % m_t.columns) + (n / m_t.columns)))) / 1.1F) : 0.0F);
				draw_tall_box(box, driver, x0, y0, x1, y1, yaw, pitch, in, sheen);
			}
			if (broken)
				ui().draw_round_box(container(), x0, y0, x1, y1, tall_fade(ui().colors().panel_color(), 0.55F), 0.1F);

			// a frame around the selected one, and what is special about it
			float const inset(0.35F * lx), inset_y(0.4F * line);
			if (current)
			{
				float const pixel(1.0F / float(target_size().second));
				for (float by = 0.19F * line; by > (0.06F * line); by -= pixel)
					ui().draw_round_frame(container(), x0 - (by * x_aspect()), y0 - by, x1 + (by * x_aspect()), y1 + by, tall_fade(UI_PRIMARY_COLOR, in), (TALL_FLAT == m_t.style) ? (TALL_CORNER + (by / line)) : 0.45F);
				float const badge(1.85F * line);
				ui().draw_round_box(container(), x1 - inset - (badge * x_aspect()), y0 + inset_y, x1 - inset, y0 + inset_y + badge, UI_PRIMARY_COLOR, 10.0F);
				tall_icon(TOOLBAR_BITMAP_PLAY, x1 - inset - (0.48F * badge * x_aspect()), y0 + inset_y + (0.5F * badge), 0.55F * badge, colors.on_primary);
			}
			if (driver && (favorite || current))
			{
				float const badge(1.5F * line);
				if (current)
					tall_hit(tall_state::FAVORITE, x0, y0, x0 + inset + (1.7F * lx), y0 + inset_y + (1.7F * line));
				ui().draw_round_box(container(), x0 + inset, y0 + inset_y, x0 + inset + (badge * x_aspect()), y0 + inset_y + badge, rgb_t(0xb0, 0x14, 0x08, 0x08), 10.0F);
				tall_icon(favorite ? TOOLBAR_BITMAP_HEART_FILLED : TOOLBAR_BITMAP_HEART, x0 + inset + (0.5F * badge * x_aspect()), y0 + inset_y + (0.52F * badge), 0.6F * badge, favorite ? rgb_t(0xff, 0x7a, 0x7a) : rgb_t(0xe0, 0xff, 0xff, 0xff));
			}
			if (!entry.subtext().empty())
			{
				float const size(0.72F * line);
				float const width((std::min)(ui().get_string_width(target(), entry.subtext(), size) + (0.7F * lx), x1 - x0 - (1.1F * lx)));
				bool const plain(TALL_FLAT == m_t.style);
				float const base(y1 - ((plain ? 0.42F : 0.55F) * line)), from(x0 + ((plain ? 0.4F : 0.75F) * lx));
				ui().draw_round_box(container(), from, base - (1.05F * line), from + width, base, rgb_t(0xa8, 0x00, 0x00, 0x00), 0.3F);
				tall_text(entry.subtext(), from + (0.35F * lx), base - (0.525F * line) - (0.5F * size), width - (0.6F * lx), text_layout::text_justify::LEFT, rgb_t::white(), size);
			}

			// two lines of its name, and what is known about it
			float const size(0.93F * line);
			float const space(m_t.cell_width + (0.45F * m_t.gap));
			text_layout layout(*ui().get_font(), size * x_aspect(), size, space, text_layout::text_justify::LEFT, text_layout::word_wrapping::WORD);
			layout.add_text(entry.text(), color);
			int const lines((std::min)(int(layout.lines()), 2));
			layout.emit(container(), 0, lines, cell_left, caption);
			tall_text(about, cell_left, caption + (float(lines) * size) + (0.08F * line), space, text_layout::text_justify::LEFT, tall_fade(colors.on_page_dim, in), 0.78F * line);
			continue;
		}

		// a card
		float const height(m_t.cell_height);
		float const space((std::min)(0.06F * height, 0.16F * line));
		float const y1(y0 + height - space);
		y0 += space;
		float const middle(0.5F * (y0 + y1));
		ui().draw_round_box(container(), x0, y0, x1, y1, tall_fade((current || pressed) ? colors.card_chosen : colors.card, in), 0.5F);
		ui().draw_round_frame(container(), x0, y0, x1, y1, tall_fade(current ? colors.accent : colors.line, in), 0.5F);
		float left(x0 + (0.6F * lx)), right(x1 - (0.6F * lx));
		if (height >= (2.2F * line))
		{
			float const high(y1 - y0 - (0.44F * line)), wide(0.75F * high * x_aspect());
			left -= 0.25F * lx;
			render_texture *const front(tall_front(box, driver, (std::max)(int(wide * float(target_size().first)), 8), (std::max)(int(high * float(target_size().second)), 8), 8, false));
			if (front && box.found)
				container().add_quad(left, middle - (0.5F * high), left + wide, middle + (0.5F * high), rgb_t::white(), front, PRIMFLAG_BLENDMODE(BLENDMODE_ALPHA));
			else
				tall_thumb(left, middle - (0.5F * high), left + wide, middle + (0.5F * high), box);
			left += wide + (0.45F * lx);
		}
		float const text((std::min)(line, 0.76F * height));
		if (height >= (1.5F * line))
		{
			tall_icon(TOOLBAR_BITMAP_PLAY, right - (0.35F * lx), middle, 1.0F * line, broken ? ui().colors().unavailable_color() : UI_PRIMARY_COLOR);
			right -= 1.25F * lx;
		}
		if (driver && (favorite || current))
		{
			if (current)
				tall_hit(tall_state::FAVORITE, right - (1.6F * lx), y0, right + (0.2F * lx), y1);
			tall_icon(favorite ? TOOLBAR_BITMAP_HEART_FILLED : TOOLBAR_BITMAP_HEART, right - (0.5F * lx), middle, 0.95F * line, favorite ? rgb_t(0xe0, 0x4a, 0x4a) : UI_DIM_COLOR);
			right -= 1.35F * lx;
		}
		if (!entry.subtext().empty())
		{
			float const size(0.8F * text);
			float const width((std::min)(ui().get_string_width(target(), entry.subtext(), size) + (0.1F * lx), 0.45F * (right - left)));
			tall_text(entry.subtext(), right - width, middle - (0.5F * size), width, text_layout::text_justify::RIGHT, UI_DIM_COLOR, size);
			right -= width + (0.4F * lx);
		}
		bool const two(height >= (2.2F * line));
		tall_text(entry.text(), left, two ? (middle - (1.02F * line)) : (middle - (0.5F * text)), right - left, text_layout::text_justify::LEFT, color, text);
		if (two)
			tall_text(about, left, middle + (0.16F * line), right - left, text_layout::text_justify::LEFT, UI_DIM_COLOR, 0.78F * line);
	}
}


//-------------------------------------------------
//  letters beside them
//-------------------------------------------------

void menu_select_launch::draw_tall_letters(u32 flags)
{
	float const line(line_height()), lx(line * x_aspect());
	if (1.0F <= m_t.letters_left)
	{
		// or where this is in the list
		if (0.05F < m_t.last_position)
		{
			float const height(1.0F - m_t.content_top - (0.6F * line));
			float const part((1.0F - m_t.content_top) / (1.0F - m_t.content_top + (m_t.last_position * m_t.cell_height)));
			float const size((std::max)(height * part, 1.2F * line));
			float const y(m_t.content_top + ((height - size) * (m_t.position - m_t.first_position) / (m_t.last_position - m_t.first_position)));
			ui().draw_round_box(container(), 1.0F - (0.3F * lx), y, 1.0F - (0.14F * lx), y + size, tall_fade(UI_ACCENT_COLOR, 0.5F), 10.0F);
		}
		return;
	}
	int const count(m_index_items.size() + 1);
	bool const tracked(pointer_action::TALL_LETTERS == m_pointer_action);

	// where the list is
	int current(0);
	if (tracked)
	{
		current = m_clicked_line;
	}
	else if (0.3F < m_t.position)
	{
		int const at((std::min)(int(m_t.position + 0.5F) * m_t.columns, m_available_items - 1));
		for (int i = 0; m_index_items.size() > i; ++i)
		{
			if ((0 <= m_index_items[i]) && (at >= m_index_items[i]) && (!current || (m_index_items[i] >= m_index_items[current - 1])))
				current = i + 1;
		}
	}

	float const middle(0.5F * (m_t.letters_left + 1.0F));
	auto const name = [] (int i) { return !i ? std::string(_("selmenu-tall", "All")) : std::string(1, (1 == i) ? '#' : char('A' + i - 2)); };
	int const step((std::max)(int(std::ceil((0.62F * line) / m_t.letter_height)), 1));
	float const size(std::clamp(0.95F * m_t.letter_height * float(step), 0.55F * line, 0.93F * line));
	if (0 <= current)
	{
		float const y(m_t.letters_top + (m_t.letter_height * (float(current) + 0.5F))), half((std::max)(0.5F * (std::min)(m_t.letter_height, 1.25F * line), 0.52F * size));
		ui().draw_round_box(container(), middle - (0.75F * lx), y - half, middle + (0.75F * lx), y + half, UI_PRIMARY_COLOR, 0.35F);
	}
	for (int i = 0; count > i; ++i)
	{
		if ((i % step) && (i != current))
			continue;
		if ((1 < step) && (i != current) && (step > std::abs(i - current)))
			continue;
		bool const used(!i || (0 <= m_index_items[i - 1]));
		tall_text(
				name(i), m_t.letters_left, m_t.letters_top + (m_t.letter_height * (float(i) + 0.5F)) - (0.5F * size), 1.0F - m_t.letters_left,
				text_layout::text_justify::CENTER, (i == current) ? palette().on_primary : tall_fade(palette().on_page, used ? 0.85F : 0.28F), size, text_layout::word_wrapping::NEVER);
	}

	// a large one, as a finger covers the letter it is on
	if (tracked)
	{
		float const box(3.4F * line);
		float const x(m_t.letters_left - (0.8F * lx)), y(std::clamp(m_t.letters_top + (m_t.letter_height * (float(current) + 0.5F)), 0.6F * box, 1.0F - (0.6F * box)));
		ui().draw_shadow(container(), x - (box * x_aspect()), y - (0.5F * box), x, y + (0.5F * box), 0.8F);
		ui().draw_round_box(container(), x - (box * x_aspect()), y - (0.5F * box), x, y + (0.5F * box), UI_PRIMARY_COLOR, 0.8F);
		tall_text(name(current), x - (box * x_aspect()), y - (1.1F * line), box * x_aspect(), text_layout::text_justify::CENTER, palette().on_primary, 2.2F * line, text_layout::word_wrapping::NEVER);
	}
}


//-------------------------------------------------
//  fingers
//-------------------------------------------------

std::tuple<int, bool, bool> menu_select_launch::tall_down(ui_event const &uievt)
{
	if (m_ui_error)
	{
		m_ui_error = false;
		m_error_text.clear();
		return std::make_tuple(IPT_CUSTOM, false, true);
	}

	auto const [x, y] = pointer_location();
	m_tap_stopped_list = 0.0F != m_fling_speed;
	m_fling_speed = 0.0F;
	m_base_pointer = m_last_pointer = std::make_pair(x, y);
	m_t.pressed_at = std::chrono::steady_clock::now();

	// the filters are over all the rest
	if (show_left_panel())
	{
		if ((x >= m_left_items_hbounds.first) && (x < m_left_items_hbounds.second) && (y >= m_left_items_top))
		{
			int const line((y - m_left_items_top) / left_line_height());
			if (line < m_left_visible_lines)
			{
				m_pointer_action = pointer_action::LEFT_TRACK_LINE;
				m_clicked_line = line;
				return std::make_tuple(IPT_INVALID, true, true);
			}
		}
		toggle_left_panel();
		return std::make_tuple(IPT_CUSTOM, false, true);
	}

	// the small things first
	for (auto it = m_t.hits.rbegin(); m_t.hits.rend() != it; ++it)
	{
		if ((x >= it->x0) && (x < it->x1) && (y >= it->y0) && (y < it->y1))
		{
			m_pointer_action = pointer_action::TALL_BUTTON;
			m_clicked_line = it->what;
			return std::make_tuple(IPT_INVALID, true, true);
		}
	}
	if (m_t.card && (x >= m_t.card_left) && (x < m_t.card_right) && (y >= m_t.card_top) && (y < m_t.picture_bottom))
	{
		m_pointer_action = pointer_action::TALL_PICTURE;
		m_t.base_size = m_t.picture_bottom - m_t.card_top;
		m_t.base_width = ui().options().picture_size(false);
		m_t.base_topline = m_topline_datsview;
		return std::make_tuple(IPT_INVALID, true, false);
	}
	if ((1.0F > m_t.letters_left) && (x >= m_t.letters_left) && (y >= m_t.content_top))
	{
		m_pointer_action = pointer_action::TALL_LETTERS;
		m_clicked_line = -1;
		return tall_letters(uievt);
	}
	if ((x >= (m_t.left - m_t.pad)) && (y >= m_t.content_top))
	{
		m_pointer_action = pointer_action::TALL_ITEM;
		m_clicked_line = tall_item_at(x, y);
		m_t.base_position = m_t.position;
		return std::make_tuple(IPT_INVALID, true, true);
	}
	return std::make_tuple(IPT_INVALID, false, false);
}

std::tuple<int, bool, bool> menu_select_launch::tall_letters(ui_event const &uievt)
{
	int const count(m_index_items.size() + 1);
	int const letter(std::clamp(int((pointer_location().second - m_t.letters_top) / m_t.letter_height), 0, count - 1));
	if (letter != m_clicked_line)
	{
		// to that letter, or the next one that something starts with; what is selected stays
		m_clicked_line = letter;
		int found(letter);
		while (found && (count > found) && (0 > m_index_items[found - 1]))
			++found;
		if (count > found)
			m_t.position = (found ? float(m_index_items[found - 1] / m_t.columns) : 0.0F) + m_t.first_position;
		else
			m_t.position = m_t.last_position;
		m_t.scrolled_at = std::chrono::steady_clock::now();
	}
	if ((uievt.pointer_released & 0x01) || (uievt.pointer_pressed & ~u32(0x01)))
		m_pointer_action = pointer_action::NONE;
	return std::make_tuple(IPT_INVALID, pointer_action::NONE != m_pointer_action, true);
}

std::tuple<int, bool, bool> menu_select_launch::tall_picture(ui_event const &uievt)
{
	auto const [x, y] = pointer_location();
	bool const released(uievt.pointer_released & 0x01);
	bool const wide(target_size().first > target_size().second);
	auto const [h, v] = check_drag_conversion(x, y, m_base_pointer.first, m_base_pointer.second, 0.6F * line_height());
	int key(IPT_INVALID);
	if (RP_INFOS == m_right_panel)
	{
		// scroll the text
		if (v)
			m_topline_datsview = std::clamp(m_t.base_topline + int((m_base_pointer.second - y) / m_info_line_height), 0, (std::max)(m_total_lines - m_right_visible_lines, 0));
		if (released && h && (x < m_base_pointer.first))
			next_info_view();
		else if (released && h)
			previous_info_view();
	}
	else if (v || (m_t.resizing && !released))
	{
		// make it larger or smaller
		m_t.resizing = true;
		float const usual((std::min)(TALL_PICTURE * (m_t.card_right - m_t.card_left) / x_aspect(), 0.36F)), moved(y - m_base_pointer.second);
		int const size(
				wide ? std::clamp(m_t.base_width + int(moved * 600.0F), 280, 620) :
				std::clamp(int(float(TALL_PICTURE_SIZE) * (m_t.base_size + moved) / usual), 200, 760));
		if (6 < std::abs(size - ui().options().picture_size(!wide)))
			ui().options().set_value(wide ? OPTION_PICTURE_SIZE_WIDE : OPTION_PICTURE_SIZE_UPRIGHT, size, OPTION_PRIORITY_CMDLINE);
	}
	else if (released && !m_t.resizing)
	{
		if (h)
		{
			// another one
			if (x < m_base_pointer.first)
				next_image_view();
			else
				previous_image_view();
			key = IPT_CUSTOM;
		}
		else
		{
			// the next larger one of three sizes, or back to the smallest
			int const sizes[] = { wide ? 330 : 270, wide ? 450 : TALL_PICTURE_SIZE, wide ? 580 : 660 };
			int const size(ui().options().picture_size(!wide));
			auto const next(std::find_if(std::begin(sizes), std::end(sizes), [size] (int s) { return s > (size + 30); }));
			ui().options().set_value(wide ? OPTION_PICTURE_SIZE_WIDE : OPTION_PICTURE_SIZE_UPRIGHT, (std::end(sizes) != next) ? *next : sizes[0], OPTION_PRIORITY_CMDLINE);
			ui().save_ui_options();
		}
	}
	if (released && m_t.resizing)
		ui().save_ui_options();
	if (released || (uievt.pointer_pressed & ~u32(0x01)))
	{
		m_pointer_action = pointer_action::NONE;
		m_t.resizing = false;
		m_switch_image = true;
	}
	return std::make_tuple(key, pointer_action::NONE != m_pointer_action, true);
}

std::tuple<int, bool, bool> menu_select_launch::tall_pointer_updated(bool changed, ui_event const &uievt)
{
	if (ui_event::type::POINTER_ABORT == uievt.event_type)
	{
		m_t.resizing = false;
		return std::make_tuple(IPT_INVALID, false, false);
	}
	if (pointer_idle())
	{
		if ((uievt.pointer_pressed & 0x01) && !(uievt.pointer_buttons & ~u32(0x01)))
			return tall_down(uievt);
		return std::make_tuple(IPT_INVALID, false, false);
	}

	auto const [x, y] = pointer_location();
	bool const released(uievt.pointer_released & 0x01);
	switch (m_pointer_action)
	{
	case pointer_action::LEFT_TRACK_LINE:
		return update_left_track_line(changed, uievt);
	case pointer_action::LEFT_DRAG:
		return update_left_drag(changed, uievt);
	case pointer_action::TALL_LETTERS:
		return tall_letters(uievt);
	case pointer_action::TALL_PICTURE:
		return tall_picture(uievt);

	case pointer_action::TALL_BUTTON:
		if (released)
		{
			m_pointer_action = pointer_action::NONE;
			for (tall_state::hit const &hit : m_t.hits)
			{
				if ((hit.what == m_clicked_line) && (x >= hit.x0) && (x < hit.x1) && (y >= hit.y0) && (y < hit.y1))
					return std::make_tuple(tall_button(hit.what), false, true);
			}
		}
		break;

	case pointer_action::TALL_ITEM:
		{
			auto const [h, v] = check_drag_conversion(x, y, m_base_pointer.first, m_base_pointer.second, 0.45F * line_height());
			if (v)
			{
				m_pointer_action = pointer_action::TALL_DRAG;
				m_drag_y = y;
				m_fling_position = 0.0F;
				m_fling_time = std::chrono::steady_clock::now();
				m_t.base_position = m_t.position;
				m_base_pointer.second = y;
				break;
			}
			if (h)
			{
				m_pointer_action = pointer_action::NONE;
				break;
			}
			if (released)
			{
				m_pointer_action = pointer_action::NONE;
				int const index(m_clicked_line);
				if ((0 > index) || (index >= m_available_items))
					break;
				bool const again((index == selected_index()) && (focused_menu::MAIN == get_focus()) && !m_tap_stopped_list);
				set_selected_index(index);
				set_focus(focused_menu::MAIN);
				return std::make_tuple(again ? IPT_UI_SELECT : IPT_CUSTOM, false, true);
			}
		}
		break;

	case pointer_action::TALL_DRAG:
		{
			auto const now(std::chrono::steady_clock::now());
			float const elapsed(std::chrono::duration<float>(now - m_fling_time).count());
			if ((0.008F < elapsed) && (y != m_drag_y))
			{
				m_fling_position = (0.5F * m_fling_position) + (0.5F * (m_drag_y - y) / (m_t.cell_height * elapsed));
				m_drag_y = y;
				m_fling_time = now;
			}
			m_t.position = std::clamp(m_t.base_position + ((m_base_pointer.second - y) / m_t.cell_height), m_t.first_position, m_t.last_position);
			m_t.scrolled_at = now;
			if (released)
			{
				// it goes on after a finger let go in motion
				float const lines(m_fling_position * m_t.cell_height / line_height());
				if ((0.1F > elapsed) && (6.0F < std::abs(lines)))
					m_fling_speed = std::clamp(lines, -260.0F, 260.0F) * line_height() / m_t.cell_height;
				m_fling_time = now;
			}
		}
		break;

	default:
		break;
	}

	if (released || (uievt.pointer_pressed & ~u32(0x01)))
		m_pointer_action = pointer_action::NONE;
	return std::make_tuple(IPT_INVALID, pointer_action::NONE != m_pointer_action, true);
}


//-------------------------------------------------
//  what the buttons do
//-------------------------------------------------

int menu_select_launch::tall_button(int what)
{
	if (tall_state::TAB <= what)
	{
		tab_selected(what - tall_state::TAB);
		return IPT_CUSTOM;
	}
	switch (what)
	{
	case tall_state::OPTIONS:
		if (is_special_main_menu())
			myosd_request_options();
		else
			stack_pop();
		break;
	case tall_state::SEARCH:
		prepare_search();
		myosd_request_search(m_search.c_str());
		break;
	case tall_state::CLEAR:
		m_search.clear();
		reset(reset_options::REMEMBER_REF);
		break;
	case tall_state::REFRESH:
		return m_is_swlist ? IPT_INVALID : IPT_UI_AUDIT;
	case tall_state::SKIN:
		tall_skins();
		break;
	case tall_state::CLOSE:
		m_t.closed_for = selected_index();
		break;
	case tall_state::MORE:
		tall_more();
		break;
	case tall_state::START:
		set_focus(focused_menu::MAIN);
		if (selected_index() >= m_available_items)
			select_prev();
		return IPT_UI_SELECT;
	case tall_state::FAVORITE:
		{
			// sparks if it becomes one
			game_driver const *const driver((selected_index() < m_available_items) ? item_driver(selected_index()) : nullptr);
			if (driver && ui().options().ui_motion() && !mame_machine_manager::instance()->favorite().is_favorite_system(*driver))
			{
				m_t.sparks_since = std::chrono::steady_clock::now();
				++m_t.sparks_seed;
				std::tie(m_t.sparks_x, m_t.sparks_y) = pointer_location();
			}
		}
		return IPT_UI_FAVORITES;
	case tall_state::SPEED:
		ui().options().set_value(
				OPTION_PREVIEW_MODE,
				int((ui_options::PREVIEW_FAST == ui().options().preview_mode()) ? ui_options::PREVIEW_SOUND : ui_options::PREVIEW_FAST),
				OPTION_PRIORITY_CMDLINE);
		ui().save_ui_options();
		machine().popmessage((ui_options::PREVIEW_FAST == ui().options().preview_mode()) ? _("Preview: fast, without sound") : _("Preview: with sound"));
		break;
	case tall_state::ABOUT:
		m_right_panel = (RP_IMAGES == m_right_panel) ? RP_INFOS : RP_IMAGES;
		m_switch_image = true;
		break;
	}
	return IPT_CUSTOM;
}

void menu_select_launch::tall_skins()
{
	show_looks(ui(), target());
}

void menu_select_launch::show_looks(mame_ui_manager &mui, render_target &target)
{
	menu::stack_push<tall_looks>(mui, target);
}

void menu_select_launch::animate_tall_wall()
{
	m_t.wall_since = std::chrono::steady_clock::now();
}

namespace {

constexpr char const *COVER_SIZE_NAMES[] = { N_p("selmenu-tall", "Small"), N_p("selmenu-tall", "Medium"), N_p("selmenu-tall", "Large") };
constexpr char const *COVER_STYLE_NAMES[] = { N_p("sheet", "Plain"), N_p("sheet", "Box"), N_p("sheet", "Cartridge"), N_p("sheet", "Picture Frame"), N_p("sheet", "Neon Border") };
constexpr char const *DISPLAY_NAMES[] = { N_p("sheet", "Wall of Covers"), N_p("sheet", "Preview and Covers"), N_p("sheet", "Preview and List"), N_p("sheet", "List") };

} // anonymous namespace

std::string menu_select_launch::tall_count()
{
	return string_format(_("sheet", "%1$d games"), m_available_items);
}

// a whole page of covers or a list, with or without what is played above it
void menu_select_launch::tall_displays()
{
	menu::stack_push<tall_choices>(
			ui(), target(), _("sheet", "Show Games as"),
			std::vector<tall_choices::choice>{
					{ ICON_GRID, DISPLAY_NAMES[0], N_p("sheet", "Covers on the whole page. Tap one twice to play") },
					{ ICON_PREVIEW_WALL, DISPLAY_NAMES[1], N_p("sheet", "The chosen game plays above, covers below") },
					{ ICON_PREVIEW_ROWS, DISPLAY_NAMES[2], N_p("sheet", "The chosen game plays above, one line for each game below") },
					{ ICON_ROWS, DISPLAY_NAMES[3], N_p("sheet", "One line for each game on the whole page") } },
			[this] () { return ui().options().list_wall() ? (show_right_panel() ? 1 : 0) : (show_right_panel() ? 2 : 3); },
			[this] (int chosen)
			{
				ui().options().set_value(OPTION_LIST_WALL, (2 > chosen) ? 1 : 0, OPTION_PRIORITY_CMDLINE);
				bool const preview((1 == chosen) || (2 == chosen));
				if (preview != show_right_panel())
					m_panels_status ^= HIDE_RIGHT_PANEL;
				m_t.closed_for = -1;
				m_t.shown_selection = -1;
				animate_tall_wall();
			});
}

void menu_select_launch::tall_cover_sizes()
{
	menu::stack_push<tall_choices>(
			ui(), target(), _("selmenu-tall", "Size of the Covers"),
			std::vector<tall_choices::choice>{
					{ ICON_GRID, N_p("sheet", "Small"), nullptr }, { ICON_IMAGE, N_p("sheet", "Medium"), nullptr }, { ICON_BOX, N_p("sheet", "Large"), nullptr } },
			[this] () { return std::clamp(ui().options().cover_size(), 0, 2); },
			[this] (int chosen)
			{
				ui().options().set_value(OPTION_COVER_SIZE, chosen, OPTION_PRIORITY_CMDLINE);
				animate_tall_wall();
			},
			m_t.choosing_looks);
}

void menu_select_launch::tall_cover_styles()
{
	menu::stack_push<tall_choices>(
			ui(), target(), _("sheet", "Style of the Covers"),
			std::vector<tall_choices::choice>{
					{ ICON_IMAGE, COVER_STYLE_NAMES[0], N_p("sheet", "Only the picture") },
					{ ICON_BOX, COVER_STYLE_NAMES[1], N_p("sheet", "Like a real game box, with a thick side") },
					{ ICON_SAVE, COVER_STYLE_NAMES[2], N_p("sheet", "On the label of a cartridge") },
					{ ICON_CROP, COVER_STYLE_NAMES[3], N_p("sheet", "In a golden frame on the wall") },
					{ ICON_GAMEPAD, COVER_STYLE_NAMES[4], N_p("sheet", "With a border in the colours of the arcade") } },
			[this] () { return std::clamp(ui().options().cover_style(), 0, TALL_STYLES - 1); },
			[this] (int chosen)
			{
				ui().options().set_value(OPTION_COVER_STYLE, chosen, OPTION_PRIORITY_CMDLINE);
				animate_tall_wall();
			},
			m_t.choosing_looks);
}

void menu_select_launch::tall_filters(std::vector<tall_filter> &&filters, int current, std::function<void (int)> &&choose)
{
	menu::stack_push<tall_actions>(
			ui(), target(), _("sheet", "Which Games Are Listed"), tall_count(),
			[filters = std::move(filters), current, choose = std::move(choose)] ()
			{
				std::vector<tall_actions::action> actions;
				for (int i = 0; int(filters.size()) > i; ++i)
					actions.emplace_back(tall_actions::action{ filters[i].icon, filters[i].name, "", filters[i].value, [choose, i] () { choose(i); }, false, (current == i) ? 1 : 0 });
				return actions;
			});
}

void menu_select_launch::tall_more()
{
	menu::stack_push<tall_actions>(
			ui(), target(), _("sheet", "Games"), tall_count(),
			[this] ()
			{
				using action = tall_actions::action;
				std::vector<action> actions;
				bool const wall(ui().options().list_wall());
				actions.emplace_back(action{
						ICON_GRID, _("sheet", "Show Games as"), "",
						_("sheet", DISPLAY_NAMES[wall ? (show_right_panel() ? 1 : 0) : (show_right_panel() ? 2 : 3)]),
						[this] () { tall_displays(); } });
				if (wall)
				{
					actions.emplace_back(action{ ICON_IMAGE, _("selmenu-tall", "Size of the Covers"), "", _("selmenu-tall", COVER_SIZE_NAMES[std::clamp(ui().options().cover_size(), 0, 2)]), [this] () { tall_cover_sizes(); } });
					actions.emplace_back(action{ ICON_BOX, _("sheet", "Style of the Covers"), "", _("sheet", COVER_STYLE_NAMES[std::clamp(ui().options().cover_style(), 0, TALL_STYLES - 1)]), [this] () { tall_cover_styles(); } });
				}
				if (!m_is_swlist)
				{
					actions.emplace_back(action{
							ICON_GLOBE, _("Download Covers"), _("sheet", "Looks for covers of all games as soon as it's on, those on the display first. The names of the games are sent to the servers with the covers"),
							myosd_covers_on() ? _("On") : _("Off"), [this] () { m_t.wanted.clear(); m_t.wanted_items = -1; myosd_request_covers(); }, true });
					if (preview::available())
						actions.emplace_back(action{ ICON_WAND, _("cover-fill", "Find the Missing Covers"), _("sheet", "Plays every game without a cover for a moment and takes a picture of its title"), "", [this] () { tall_fill_covers(); } });
					actions.emplace_back(action{ ICON_DICE, _("lucky", "Lucky Draw"), _("sheet", "Don't know what to play? Three machines, play what they stop at"), "", [this] () { tall_lucky(); } });
				}
				actions.emplace_back(action{ ICON_PALETTE, _("selmenu-tall", "Skins and Effects"), "", skin_name(ui().options().ui_skin()), [this] () { tall_skins(); } });
				if (!m_is_swlist)
				{
					actions.emplace_back(action{ ICON_SHIELD, _("Check ROMs"), _("sheet", "Looks through all files again, needed after new games were added"), "", [this] () { m_t.pending_key = IPT_UI_AUDIT; } });
					actions.emplace_back(action{ ICON_EXPORT, _("Export the List"), "", "", [this] () { inkey_export(); } });
				}
				if (is_special_main_menu())
				{
					actions.emplace_back(action{ ICON_GEAR, _("App Options"), _("sheet", "Buttons on the display, controllers, sound, folders"), "", [] () { myosd_request_options(); } });
					actions.emplace_back(action{ ICON_EXIT, _("Exit"), "", "", [this] () { menu::stack_push<menu_confirm_exit_frontend>(ui(), target()); } });
				}
				return actions;
			});
}

void menu_select_launch::tall_held(int index)
{
	set_focus(focused_menu::MAIN);
	set_selected_index(index);
	game_driver const *const held(item_driver(index));
	menu::stack_push<tall_actions>(
			ui(), target(), item(index).text(), held ? string_format("%s \u00b7 %s", held->year, held->manufacturer) : std::string(),
			[this, index] ()
			{
				using action = tall_actions::action;
				std::vector<action> actions;
				game_driver const *const driver(item_driver(index));
				bool const favorite(driver && mame_machine_manager::instance()->favorite().is_favorite_system(*driver));
				actions.emplace_back(action{ ICON_PLAY, _("Enter Game"), "", "", [this] () { m_t.pending_key = IPT_UI_SELECT; } });
				actions.emplace_back(action{ ICON_HEART, favorite ? _("Remove from Favorites") : _("Add to Favorites"), "", "", [this] () { m_t.pending_key = IPT_UI_FAVORITES; } });
				actions.emplace_back(action{ ICON_GEAR, _("System Settings"), "", "", [this, index] () { show_config_menu(index); } });
				if (driver && (m_cache.preview_driver == driver) && m_cache.preview_width)
				{
					actions.emplace_back(action{
							ICON_CAMERA, _("cover", "Use the Preview as the Cover"), _("sheet", "Takes what is played right now. In a game, the menu has the same for the picture of the game"), "",
							[this, driver] ()
							{
								bitmap_rgb32 const &shown(m_cache.preview_bitmap());
								bitmap_rgb32 picture(m_cache.preview_width, m_cache.preview_height);
								for (int y = 0; picture.height() > y; ++y)
									std::copy_n(&shown.pix(y), picture.width(), &picture.pix(y));
								bool const done(ui().picture_as_cover(&picture, driver->name));
								tall_forget_cover(*driver);
								machine().popmessage(done ? _("cover", "This is the cover of the game now") : _("cover", "The picture couldn't be saved"));
							} });
				}
				if (driver)
				{
					std::string const own(util::path_concat(ui().own_covers_path(), std::string(driver->name) + ".png"));
					if (osd_stat(own))
					{
						actions.emplace_back(action{
								ICON_UNDO, _("cover", "Back to the Usual Cover"), "", "",
								[this, driver, own] ()
								{
									osd_file::remove(own);
									tall_forget_cover(*driver);
								} });
					}
				}
				actions.emplace_back(action{
						ICON_INFO, _("About This Game"), "", "",
						[this] ()
						{
							m_right_panel = RP_INFOS;
							if (!show_right_panel())
								m_panels_status ^= HIDE_RIGHT_PANEL;
						} });
				return actions;
			});
}


//-------------------------------------------------
//  called for every frame: scrolling that goes on,
//  a finger that stays, what was chosen in a menu
//-------------------------------------------------

void menu_select_launch::tall_tick(event &ev)
{
	auto const now(std::chrono::steady_clock::now());
	if (0.0F != m_fling_speed)
	{
		float const elapsed((std::min)(std::chrono::duration<float>(now - m_fling_time).count(), 0.1F));
		m_fling_time = m_t.scrolled_at = now;
		m_t.position += m_fling_speed * elapsed;
		m_fling_speed *= std::exp(-2.0F * elapsed);
		if (((0.6F * line_height()) > (std::abs(m_fling_speed) * m_t.cell_height)) || (m_t.first_position > m_t.position) || (m_t.last_position < m_t.position))
			m_fling_speed = 0.0F;
		m_t.position = std::clamp(m_t.position, m_t.first_position, m_t.last_position);
	}
	if ((pointer_action::TALL_ITEM == m_pointer_action) && (0 <= m_clicked_line) && (m_clicked_line < m_available_items) && ((now - m_t.pressed_at) >= TALL_HOLD))
	{
		m_pointer_action = pointer_action::NONE;
		if (!m_tap_stopped_list)
			tall_held(m_clicked_line);
	}
	if ((IPT_INVALID != m_t.pending_key) && (IPT_INVALID == ev.iptkey))
		ev.iptkey = std::exchange(m_t.pending_key, IPT_INVALID);
}

// up, down, left and right on the wall
bool menu_select_launch::tall_keys(int &iptkey)
{
	if ((2 > m_t.columns) || (focused_menu::MAIN != m_focus) || (selected_index() >= m_available_items) || m_ui_error)
		return false;
	int const selected(selected_index());
	int to;
	if (exclusive_input_pressed(iptkey, IPT_UI_LEFT, 6))
		to = selected - 1;
	else if (exclusive_input_pressed(iptkey, IPT_UI_RIGHT, 6))
		to = selected + 1;
	else if (exclusive_input_pressed(iptkey, IPT_UI_UP, 6))
		to = (selected >= m_t.columns) ? (selected - m_t.columns) : selected;
	else if (exclusive_input_pressed(iptkey, IPT_UI_DOWN, 6))
		to = selected + m_t.columns;
	else
		return false;
	if ((to >= m_available_items) && ((selected / m_t.columns) == ((m_available_items - 1) / m_t.columns)) && (IPT_UI_DOWN == iptkey) && m_skip_main_items)
		to = item_count() - 1; // the settings
	else
		to = std::clamp(to, 0, m_available_items - 1);
	set_selected_index(to);
	iptkey = IPT_CUSTOM;
	return true;
}
