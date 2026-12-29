// license:GPL-3.0+
// copyright-holders:Robert Broglia, contributors of the Chinese version
/***************************************************************************

    ui/lucky.ipp

    A machine that picks a game: a ring of games with a light going round,
    three reels, or a wheel with a ball. They are those of the EX emulators
    in the version of the same translator.

    Part of selmenu.cpp.

***************************************************************************/

namespace {

constexpr float LUCKY_TURN = 6.2831853F;

struct lucky_point { float x, y; };

struct lucky_rect
{
	float x, y, x2, y2;
	float width() const { return x2 - x; }
	float height() const { return y2 - y; }
	lucky_point center() const { return lucky_point{ 0.5F * (x + x2), 0.5F * (y + y2) }; }
	lucky_rect grown(float by) const { by = std::round(by); return lucky_rect{ x - by, y - by, x2 + by, y2 + by }; }
	bool contains(float px, float py) const { return (px >= x) && (px < x2) && (py >= y) && (py < y2); }
};

struct lucky_color { float r, g, b, a = 1.0F; };

constexpr lucky_color LUCKY_WHITE{ 1.0F, 1.0F, 1.0F, 1.0F };

constexpr lucky_color lucky_hex(u32 color, float alpha = 1.0F)
{
	return lucky_color{ float((color >> 16) & 0xff) / 255.0F, float((color >> 8) & 0xff) / 255.0F, float(color & 0xff) / 255.0F, alpha };
}

constexpr lucky_color lucky_black(float alpha) { return lucky_color{ 0.0F, 0.0F, 0.0F, alpha }; }
constexpr lucky_color lucky_faded(lucky_color c, float alpha) { c.a *= alpha; return c; }
constexpr lucky_color lucky_alpha(lucky_color c, float alpha) { c.a = alpha; return c; }
// a colour as it is under that much light
constexpr lucky_color lucky_lit(lucky_color c, float light) { return lucky_color{ c.r * light, c.g * light, c.b * light, c.a }; }
constexpr lucky_color lucky_mix(lucky_color a, lucky_color b, float t)
{
	return lucky_color{ a.r + ((b.r - a.r) * t), a.g + ((b.g - a.g) * t), a.b + ((b.b - a.b) * t), a.a + ((b.a - a.a) * t) };
}

rgb_t lucky_rgb(lucky_color c)
{
	auto const part = [] (float v) { return u8((std::clamp(v, 0.0F, 1.0F) * 255.0F) + 0.5F); };
	return rgb_t(part(c.a), part(c.r), part(c.g), part(c.b));
}

float lucky_fraction(float x) { return x - std::floor(x); }
// up to one in half the time and down again
float lucky_pulse(float t, float period) { return 0.5F - (0.5F * std::cos(t * LUCKY_TURN / period)); }

float lucky_random()
{
	static std::minstd_rand s_random{ std::random_device{ }() };
	return float(std::uniform_int_distribution<int>{ 0, (1 << 20) - 1 }(s_random)) / float(1 << 20);
}

int lucky_random(int below) { return int(lucky_random() * float(below)); }

// how far a CSS cubic-bezier(x1, y1, x2, y2) has come at a time from 0 to 1
float lucky_bezier(float t, float x1, float y1, float x2, float y2)
{
	if ((0.0F >= t) || (1.0F <= t))
		return std::clamp(t, 0.0F, 1.0F);
	auto const curve = [] (float s, float a, float b) { return (3.0F * (1.0F - s) * (1.0F - s) * s * a) + (3.0F * (1.0F - s) * s * s * b) + (s * s * s); };
	float from(0.0F), to(1.0F);
	for (int i = 0; 22 > i; ++i)
	{
		float const mid(0.5F * (from + to));
		((curve(mid, x1, x2) < t) ? from : to) = mid;
	}
	return curve(from, y1, y2);
}

// the first characters of a name
std::string lucky_short(std::string_view name, int most)
{
	std::u32string text(ustr_from_utf8(name));
	if (int(text.length()) > most)
	{
		text.resize(most - 1);
		text.push_back(0x2026);
	}
	std::string result;
	for (char32_t const ch : text)
		result.append(utf8_from_uchar(ch));
	return result;
}

// three colours, the second at `mid`
struct lucky_stops
{
	lucky_color a, b, c;
	float mid = 0.5F;
	lucky_color at(float t) const
	{
		t = std::clamp(t, 0.0F, 1.0F);
		return (t < mid) ? lucky_mix(a, b, t / mid) : lucky_mix(b, c, (t - mid) / (std::max)(0.001F, 1.0F - mid));
	}
};

// a machine's colours
struct lucky_skin
{
	char const *name;
	u32 swatch[2], root[3], body[3], reels[3], frame[3], glow;
	float glow_alpha;
	u32 bowl[3], track[3];
};

constexpr lucky_skin LUCKY_SKINS[] = {
	{ N_p("lucky", "Classic Red"), { 0xd0281e, 0x4a0604 }, { 0x3a1e12, 0x1a0f0a, 0x0b0705 }, { 0x8e1a12, 0x4a0a06, 0x2a0503 }, { 0xc4211a, 0x7d0c08, 0x4a0604 },
		{ 0xf2d58a, 0x7a5216, 0xe9c46a }, 0xff5a28, 0.25F, { 0x7a3e1a, 0x4a220c, 0x2a1206 }, { 0x8a4f22, 0x5a2e10, 0x3a1a08 } },
	{ N_p("lucky", "Neon Purple"), { 0xff2fa8, 0x3a0a6a }, { 0x3a0f4e, 0x160624, 0x07020c }, { 0x6a1aa8, 0x2e0a52, 0x14031f }, { 0x6a1aa8, 0x2e0a52, 0x14031f },
		{ 0xff7ad0, 0x3a0a5a, 0x2fe7ff }, 0xff2fa8, 0.40F, { 0x4a1a6a, 0x24083a, 0x10031c }, { 0x5a2a8a, 0x34105a, 0x1a0630 } },
	{ N_p("lucky", "Pure Gold"), { 0xffe08a, 0x8a5a0a }, { 0x4a3410, 0x1f1406, 0x0b0703 }, { 0xf2d27a, 0xb07e1e, 0x5a3a06 }, { 0xf2d27a, 0xb07e1e, 0x5a3a06 },
		{ 0xfff3c4, 0x6a4a0a, 0xffe08a }, 0xffc83c, 0.35F, { 0xd9a840, 0x8a5e12, 0x4a3006 }, { 0xe0b44a, 0xa07418, 0x5a3e08 } },
	{ N_p("lucky", "Ice Blue"), { 0x8fe3ff, 0x0d4a7a }, { 0x0f3a5a, 0x061a2c, 0x020a12 }, { 0x4ab8ee, 0x165a8a, 0x072a42 }, { 0x4ab8ee, 0x165a8a, 0x072a42 },
		{ 0xd8f6ff, 0x0d3a5a, 0x8fe3ff }, 0x50c8ff, 0.35F, { 0x1e6a9a, 0x0c3a5a, 0x041a2a }, { 0x3a8ac0, 0x1a5a88, 0x0a2a44 } },
	{ N_p("lucky", "Black and Gold"), { 0x4a4a52, 0x050506 }, { 0x2a2622, 0x12100e, 0x050404 }, { 0x45454c, 0x1a1a1e, 0x060607 }, { 0x45454c, 0x1a1a1e, 0x060607 },
		{ 0xf2d58a, 0x1a1a1a, 0xc9a24a }, 0xffc864, 0.15F, { 0x3a3a40, 0x18181c, 0x060607 }, { 0x4a4a52, 0x26262c, 0x101012 } } };

// the lamps while it runs
constexpr u32 LUCKY_LAMPS[] = { 0xff3b5c, 0xffd23a, 0x3bff7a, 0x3bd8ff, 0xc05cff, 0xff8a2a };


//-------------------------------------------------
//  small shapes that everything is made of, all in
//  one texture
//-------------------------------------------------

constexpr int LUCKY_CELL = 128;
constexpr int LUCKY_ATLAS_WIDTH = 8 * LUCKY_CELL, LUCKY_ATLAS_HEIGHT = 2 * LUCKY_CELL;
constexpr float LUCKY_DIGIT = 44.0F;        // height of the line
enum { LUCKY_CELL_SOLID, LUCKY_CELL_CIRCLE, LUCKY_CELL_DOT, LUCKY_CELL_STAR, LUCKY_CELL_HEART, LUCKY_CELL_DIGITS };

void lucky_render_atlas(bitmap_argb32 &dest, bitmap_argb32 &source, rectangle const &sbounds, void *param)
{
	render_font &font(*reinterpret_cast<render_font *>(param));
	dest.fill(rgb_t(0x00, 0xff, 0xff, 0xff));
	auto const cell =
			[&dest] (int index, auto &&cover)
			{
				int const left((index % 8) * LUCKY_CELL), top((index / 8) * LUCKY_CELL);
				for (int y = 0; (LUCKY_CELL > y) && (dest.height() > (top + y)); ++y)
				{
					for (int x = 0; (LUCKY_CELL > x) && (dest.width() > (left + x)); ++x)
						dest.pix(top + y, left + x) = rgb_t(u8(255.0F * std::clamp(float(cover(float(x) + 0.5F - 64.0F, float(y) + 0.5F - 64.0F)), 0.0F, 1.0F)), 0xff, 0xff, 0xff);
				}
			};
	auto const sampled =
			[] (auto &&inside)
			{
				return
						[inside] (float x, float y)
						{
							int count(0);
							for (int i = 0; 16 > i; ++i)
								count += inside(x + ((float(i % 4) - 1.5F) / 4.0F), y + ((float(i / 4) - 1.5F) / 4.0F)) ? 1 : 0;
							return float(count) / 16.0F;
						};
			};
	cell(LUCKY_CELL_SOLID, [] (float x, float y) { return 1.0F; });
	cell(LUCKY_CELL_CIRCLE, [] (float x, float y) { return 62.5F - std::hypot(x, y); });
	cell(LUCKY_CELL_DOT, [] (float x, float y) { return 14.5F - std::hypot(x, y); });
	cell(
			LUCKY_CELL_STAR,
			sampled(
					[] (float x, float y)
					{
						// (the distance to the edge between a point and the next notch)
						float const angle(std::abs(std::remainder(std::atan2(x, -y), LUCKY_TURN / 5.0F))), radius(std::hypot(x, y));
						constexpr float OUTER(56.0F), INNER(24.0F), STEP(LUCKY_TURN / 10.0F);
						float const edge(OUTER * INNER * std::sin(STEP) / ((OUTER * std::sin(angle)) + (INNER * std::sin(STEP - angle))));
						return radius < edge;
					}));
	cell(
			LUCKY_CELL_HEART,
			sampled(
					[] (float x, float y)
					{
						float const px(x / 44.0F), py(-(y - 6.0F) / 44.0F), q((px * px) + (py * py) - 1.0F);
						return ((q * q * q) - (px * px * py * py * py)) < 0.0F;
					}));
	for (int digit = 0; 10 > digit; ++digit)
	{
		int const index(LUCKY_CELL_DIGITS + digit), left((index % 8) * LUCKY_CELL), top((index / 8) * LUCKY_CELL);
		bitmap_argb32 glyph(LUCKY_CELL, LUCKY_CELL);
		rectangle bounds;
		font.get_scaled_bitmap_and_bounds(glyph, LUCKY_DIGIT, 1.0F, U'0' + digit, bounds);
		if ((glyph.width() < bounds.width()) || (glyph.height() < bounds.height()))
			continue;
		for (int y = 0; (glyph.height() > y) && (bounds.height() > y); ++y)
		{
			for (int x = 0; (glyph.width() > x) && (bounds.width() > x); ++x)
			{
				int const to_x(left + 4 + bounds.left() + x), to_y(top + 4 + bounds.top() + y);
				if ((0 <= to_x) && (dest.width() > to_x) && (0 <= to_y) && (dest.height() > to_y))
					dest.pix(to_y, to_x) = glyph.pix(y, x) | 0x00ffffff;
			}
		}
	}
}


//-------------------------------------------------
//  shapes in pixels, drawn many at a time
//-------------------------------------------------

class lucky_batch
{
public:
	lucky_batch(float width, float height) : m_width(width), m_height(height) { clear(); }

	bool empty() const { return m_quads->empty(); }

	void draw(render_container &container, render_texture *texture, float texture_width, float texture_height)
	{
		if (!empty())
			container.add_mesh(std::move(m_quads), texture, PRIMFLAG_BLENDMODE(BLENDMODE_ALPHA), texture_width / m_width, texture_height / m_height);
		clear();
	}

	// what follows is turned around the origin, enlarged and moved
	void place(lucky_point to, float angle = 0.0F, float scale = 1.0F)
	{
		m_move = to;
		m_cos = std::cos(angle) * scale;
		m_sin = std::sin(angle) * scale;
	}
	void copy_place(lucky_batch const &other)
	{
		m_move = other.m_move;
		m_cos = other.m_cos;
		m_sin = other.m_sin;
		m_clip_top = other.m_clip_top;
		m_clip_bottom = other.m_clip_bottom;
	}
	// only between these on the display
	void clip(float top, float bottom) { m_clip_top = top; m_clip_bottom = bottom; }

	struct vertex { float x, y, u, v; lucky_color color; };

	// from the top left clockwise
	void add(vertex const (&points)[4])
	{
		std::array<vertex, 8> polygon;
		int count(4);
		float top(1e9F), bottom(-1e9F);
		for (int i = 0; 4 > i; ++i)
		{
			polygon[i] = points[i];
			polygon[i].x = m_move.x + (points[i].x * m_cos) - (points[i].y * m_sin);
			polygon[i].y = m_move.y + (points[i].x * m_sin) + (points[i].y * m_cos);
			top = (std::min)(top, polygon[i].y);
			bottom = (std::max)(bottom, polygon[i].y);
		}
		if ((bottom <= m_clip_top) || (top >= m_clip_bottom))
			return;
		if (top < m_clip_top)
			cut(polygon, count, [this] (vertex const &v) { return v.y - m_clip_top; });
		if (bottom > m_clip_bottom)
			cut(polygon, count, [this] (vertex const &v) { return m_clip_bottom - v.y; });
		for (int i = 0; (count - 2) > i; i += 2)
			emit(polygon[0], polygon[i + 1], polygon[i + 2], polygon[(std::min)(i + 3, count - 1)]);
	}

	// a colour at each corner
	void quad(lucky_point tl, lucky_point tr, lucky_point br, lucky_point bl, lucky_color ctl, lucky_color ctr, lucky_color cbr, lucky_color cbl)
	{
		constexpr float U(64.0F / LUCKY_ATLAS_WIDTH), V(64.0F / LUCKY_ATLAS_HEIGHT);
		add({ { tl.x, tl.y, U, V, ctl }, { tr.x, tr.y, U, V, ctr }, { br.x, br.y, U, V, cbr }, { bl.x, bl.y, U, V, cbl } });
	}
	void quad(lucky_point tl, lucky_point tr, lucky_point br, lucky_point bl, lucky_color top, lucky_color bottom) { quad(tl, tr, br, bl, top, top, bottom, bottom); }
	void rect(lucky_rect const &r, lucky_color c) { v_gradient(r, c, c); }
	void v_gradient(lucky_rect const &r, lucky_color top, lucky_color bottom) { quad({ r.x, r.y }, { r.x2, r.y }, { r.x2, r.y2 }, { r.x, r.y2 }, top, bottom); }
	void h_gradient(lucky_rect const &r, lucky_color left, lucky_color right) { quad({ r.x, r.y }, { r.x2, r.y }, { r.x2, r.y2 }, { r.x, r.y2 }, left, right, right, left); }

	// one of the shapes of the texture around a point; `extent` is how far it reaches of the cell's 64
	void symbol(int cell, lucky_point center, float half, float extent, lucky_color c)
	{
		float const u((float((cell % 8) * LUCKY_CELL) + 64.0F) / LUCKY_ATLAS_WIDTH), v((float((cell / 8) * LUCKY_CELL) + 64.0F) / LUCKY_ATLAS_HEIGHT);
		float const du(extent / LUCKY_ATLAS_WIDTH), dv(extent / LUCKY_ATLAS_HEIGHT);
		add({
				{ center.x - half, center.y - half, u - du, v - dv, c }, { center.x + half, center.y - half, u + du, v - dv, c },
				{ center.x + half, center.y + half, u + du, v + dv, c }, { center.x - half, center.y + half, u - du, v + dv, c } });
	}
	void circle(lucky_point center, float radius, lucky_color c)
	{
		if (22.0F > radius)
			symbol(LUCKY_CELL_DOT, center, radius * 17.0F / 14.0F, 17.0F, c);
		else
			symbol(LUCKY_CELL_CIRCLE, center, radius * 63.4F / 62.0F, 63.4F, c);
	}

	void round(lucky_rect const &r, lucky_color c, float radius) { round_gradient(r, c, c, radius); }
	void round_gradient(lucky_rect const &r, lucky_color top, lucky_color bottom, float radius)
	{
		radius = (std::min)({ radius, 0.5F * r.width(), 0.5F * r.height() });
		if ((0.0F >= r.width()) || (0.0F >= r.height()))
			return;
		auto const at = [&] (float y) { return lucky_mix(top, bottom, (y - r.y) / r.height()); };
		if (1.0F > radius)
		{
			v_gradient(r, top, bottom);
			return;
		}
		int const cell((22.0F > radius) ? LUCKY_CELL_DOT : LUCKY_CELL_CIRCLE);
		float const extent((22.0F > radius) ? 14.0F : 62.0F);
		float const u((float(cell * LUCKY_CELL) + 64.0F) / LUCKY_ATLAS_WIDTH), v(64.0F / LUCKY_ATLAS_HEIGHT), du(extent / LUCKY_ATLAS_WIDTH), dv(extent / LUCKY_ATLAS_HEIGHT);
		float const xs[4] = { r.x, r.x + radius, r.x2 - radius, r.x2 }, ys[4] = { r.y, r.y + radius, r.y2 - radius, r.y2 };
		for (int corner = 0; 4 > corner; ++corner)
		{
			bool const right(corner & 1), low(corner & 2);
			float const x(xs[right ? 2 : 0]), x2(xs[right ? 3 : 1]), y(ys[low ? 2 : 0]), y2(ys[low ? 3 : 1]);
			float const u0(right ? u : (u - du)), u1(right ? (u + du) : u), v0(low ? v : (v - dv)), v1(low ? (v + dv) : v);
			add({ { x, y, u0, v0, at(y) }, { x2, y, u1, v0, at(y) }, { x2, y2, u1, v1, at(y2) }, { x, y2, u0, v1, at(y2) } });
		}
		if (xs[1] < xs[2])
		{
			v_gradient({ xs[1], ys[0], xs[2], ys[1] }, at(ys[0]), at(ys[1]));
			v_gradient({ xs[1], ys[2], xs[2], ys[3] }, at(ys[2]), at(ys[3]));
		}
		if (ys[1] < ys[2])
			v_gradient({ xs[0], ys[1], xs[3], ys[2] }, at(ys[1]), at(ys[2]));
	}

	// a thin line around a rounded rectangle
	void hairline(lucky_rect const &r, lucky_color c, float radius)
	{
		radius = (std::min)({ radius, 0.5F * r.width(), 0.5F * r.height() });
		constexpr float T(1.5F);
		rect({ r.x + radius, r.y, r.x2 - radius, r.y + T }, c);
		rect({ r.x + radius, r.y2 - T, r.x2 - radius, r.y2 }, c);
		rect({ r.x, r.y + radius, r.x + T, r.y2 - radius }, c);
		rect({ r.x2 - T, r.y + radius, r.x2, r.y2 - radius }, c);
		int const steps(std::clamp(int(radius / 2.0F), 4, 14));
		struct { float x, y, sx, sy; } const corners[] = {
				{ r.x + radius, r.y + radius, -1.0F, -1.0F }, { r.x2 - radius, r.y + radius, 1.0F, -1.0F },
				{ r.x + radius, r.y2 - radius, -1.0F, 1.0F }, { r.x2 - radius, r.y2 - radius, 1.0F, 1.0F } };
		for (auto const &k : corners)
		{
			for (int i = 0; steps > i; ++i)
			{
				auto const point =
						[&k, steps] (int step, float at)
						{
							float const a(float(step) * 0.25F * LUCKY_TURN / float(steps));
							return lucky_point{ k.x + (k.sx * at * std::cos(a)), k.y + (k.sy * at * std::sin(a)) };
						};
				quad(point(i, radius - T), point(i, radius), point(i + 1, radius), point(i + 1, radius - T), c, c);
			}
		}
	}

	// light around a shape, fading outwards
	void aura(lucky_rect const &r, float radius, float size, lucky_color c)
	{
		if ((0.0F >= r.width()) || (0.0F >= r.height()) || (0.0F >= c.a))
			return;
		radius = std::clamp(radius, 0.0F, 0.5F * (std::min)(r.width(), r.height()));
		static constexpr float AT[] = { 0.0F, 0.28F, 0.6F, 1.0F }, LEFT[] = { 1.0F, 0.56F, 0.17F, 0.0F };
		int const steps(std::clamp(int((radius + size) / 7.0F), 3, 8));
		auto const point =
				[&] (int i, int ring)
				{
					int const total(4 * (steps + 1)), n(i % total), corner(n / (steps + 1));
					float const cx(((1 == corner) || (2 == corner)) ? (r.x2 - radius) : (r.x + radius)), cy((2 <= corner) ? (r.y2 - radius) : (r.y + radius));
					float const a((0.5F + (0.25F * (float(corner) + (float(n % (steps + 1)) / float(steps))))) * LUCKY_TURN), d(radius + (size * AT[ring]));
					return lucky_point{ cx + (std::cos(a) * d), cy + (std::sin(a) * d) };
				};
		round(r, c, radius);
		for (int ring = 0; 3 > ring; ++ring)
		{
			for (int i = 0; (4 * (steps + 1)) > i; ++i)
				quad(point(i, ring), point(i + 1, ring), point(i + 1, ring + 1), point(i, ring + 1), lucky_faded(c, LEFT[ring]), lucky_faded(c, LEFT[ring + 1]));
		}
	}
	void shadow(lucky_rect r, float radius, float size, float alpha)
	{
		r.y += size / 3.0F;
		r.y2 += size / 3.0F;
		aura(r, radius, size, lucky_black(alpha));
	}

	// a soft round light: the colour in the middle, nothing at the edge
	void glow(lucky_point center, float rx, float ry, lucky_color c, int sectors = 20)
	{
		static constexpr float AT[] = { 0.0F, 0.3F, 0.62F, 1.0F }, ALPHA[] = { 1.0F, 0.66F, 0.2F, 0.0F };
		auto const point =
				[&] (int i, float d)
				{
					float const a(float(i) * LUCKY_TURN / float(sectors));
					return lucky_point{ center.x + (std::cos(a) * rx * d), center.y + (std::sin(a) * ry * d) };
				};
		for (int ring = 0; 3 > ring; ++ring)
		{
			for (int i = 0; sectors > i; ++i)
				quad(point(i, AT[ring]), point(i + 1, AT[ring]), point(i + 1, AT[ring + 1]), point(i, AT[ring + 1]), lucky_faded(c, ALPHA[ring]), lucky_faded(c, ALPHA[ring + 1]));
		}
	}

	// between two radii, clockwise from the top
	void ring(lucky_point o, float r0, float r1, lucky_color inner, lucky_color outer, int sectors, float from = 0.0F, float to = LUCKY_TURN)
	{
		auto const point =
				[&] (int i, float r)
				{
					float const a(from + ((to - from) * float(i) / float(sectors)));
					return lucky_point{ o.x + (std::sin(a) * r), o.y - (std::cos(a) * r) };
				};
		for (int i = 0; sectors > i; ++i)
			quad(point(i, r0), point(i + 1, r0), point(i + 1, r1), point(i, r1), inner, outer);
	}

	// a round thing shaded outwards from a point on it
	void disc(lucky_point o, float r, lucky_stops const &colors, lucky_point light = { 0.0F, 0.0F }, int sectors = 48, float feather = 0.0F)
	{
		lucky_point const l{ o.x + (light.x * r), o.y + (light.y * r) };
		auto const point =
				[&] (int i, float t)
				{
					float const a(float(i) * LUCKY_TURN / float(sectors));
					return lucky_point{ l.x + ((o.x + (std::cos(a) * r) - l.x) * t), l.y + ((o.y + (std::sin(a) * r) - l.y) * t) };
				};
		float const steps[] = { 0.0F, colors.mid * 0.5F, colors.mid, (1.0F + colors.mid) * 0.5F, 1.0F };
		for (int i = 0; 4 > i; ++i)
		{
			lucky_color const inner(colors.at(steps[i])), outer(colors.at(steps[i + 1]));
			for (int n = 0; sectors > n; ++n)
				quad(point(n, steps[i]), point(n + 1, steps[i]), point(n + 1, steps[i + 1]), point(n, steps[i + 1]), inner, outer);
		}
		if (0.0F < feather)
			ring(o, r, r + feather, colors.c, lucky_alpha(colors.c, 0.0F), sectors, 0.25F * LUCKY_TURN, 1.25F * LUCKY_TURN);
	}

	// a bar pointing outwards
	void spoke(lucky_point o, float angle, float r0, float r1, float width, lucky_color inner, lucky_color outer)
	{
		float const s(std::sin(angle)), c(std::cos(angle));
		auto const point = [&] (float side, float r) { return lucky_point{ o.x + (s * r) + (c * side), o.y - (c * r) + (s * side) }; };
		quad(point(-0.5F * width, r0), point(0.5F * width, r0), point(0.5F * width, r1), point(-0.5F * width, r1), inner, outer);
	}

	// a convex shape, its colour from its top to its bottom, its edges fading out
	template <std::size_t N>
	void convex(lucky_point const (&p)[N], lucky_color top, lucky_color bottom, float feather)
	{
		float y(p[0].y), y2(p[0].y);
		lucky_point mid{ 0.0F, 0.0F };
		for (lucky_point const &q : p)
		{
			y = (std::min)(y, q.y);
			y2 = (std::max)(y2, q.y);
			mid.x += q.x / float(N);
			mid.y += q.y / float(N);
		}
		auto const color_at = [&] (lucky_point q) { return lucky_mix(top, bottom, (q.y - y) / (std::max)(1.0F, y2 - y)); };
		lucky_color const middle(color_at(mid));
		for (std::size_t i = 0; N > i; ++i)
		{
			lucky_point const q(p[i]), r(p[(i + 1) % N]);
			quad(mid, q, r, mid, middle, color_at(q), color_at(r), middle);
			float nx(r.y - q.y), ny(q.x - r.x), length((std::max)(0.001F, std::hypot(nx, ny)));
			if (((nx * (q.x - mid.x)) + (ny * (q.y - mid.y))) < 0.0F)
				length = -length;
			nx *= feather / length;
			ny *= feather / length;
			quad(q, r, { r.x + nx, r.y + ny }, { q.x + nx, q.y + ny }, color_at(q), color_at(r), lucky_alpha(color_at(r), 0.0F), lucky_alpha(color_at(q), 0.0F));
		}
	}

	// a 7 as slot machines have it
	void seven(lucky_point o, float h, lucky_color fill, lucky_color edge, lucky_color shade, float edge_width)
	{
		auto const one =
				[&] (lucky_point at, float g, lucky_color c)
				{
					auto const lean = [&] (float x, float y) { return lucky_point{ at.x + x + ((h - y) * 0.16F), at.y + y }; };
					float const w(h * 0.62F), bar(h * 0.25F);
					convex({ lean(-g, -g), lean(w + g, -g), lean(w + g, bar + g), lean(-g, bar + g) }, c, c, 1.0F);
					convex({ lean((w * 0.50F) - g, bar * 0.6F), lean(w + g, bar * 0.6F), lean((w * 0.52F) + g, h + g), lean((w * 0.10F) - g, h + g) }, c, c, 1.0F);
				};
		one({ o.x + (edge_width * 1.2F), o.y + (edge_width * 1.5F) }, edge_width, shade);
		one(o, edge_width, edge);
		one(o, 0.0F, fill);
	}

	// a rounded rectangle in three colours from the top left to the bottom right
	void round_stops(lucky_rect const &r, float radius, lucky_stops const &colors)
	{
		radius = (std::min)({ radius, 0.5F * r.width(), 0.5F * r.height() });
		auto const color_at = [&] (float x, float y) { return colors.at((((x - r.x) / r.width() * 0.574F) + ((y - r.y) / r.height() * 0.819F)) / 1.393F); };
		auto const indent =
				[&] (float y)
				{
					float const d((std::min)((std::max)(r.y + radius - y, y - (r.y2 - radius)), radius));
					return (0.0F >= d) ? 0.0F : (radius - std::sqrt((std::max)(0.0F, (radius * radius) - (d * d))));
				};
		constexpr int CORNER(8), MIDDLE(8), COLUMNS(4);
		std::array<float, (CORNER * 2) + MIDDLE + 1> rows;
		for (int i = 0; CORNER > i; ++i)
		{
			float const y(radius * (1.0F - std::cos(float(i) * 0.25F * LUCKY_TURN / float(CORNER))));
			rows[i] = r.y + y;
			rows[rows.size() - 1 - i] = r.y2 - y;
		}
		for (int i = 0; MIDDLE >= i; ++i)
			rows[CORNER + i] = r.y + radius + ((r.height() - (radius * 2.0F)) * float(i) / float(MIDDLE));
		for (std::size_t i = 0; rows.size() > (i + 1); ++i)
		{
			float const y(rows[i]), y2(rows[i + 1]);
			float const in(indent(y)), in2(indent(y2));
			for (int c = 0; COLUMNS > c; ++c)
			{
				auto const x = [&] (int column, float by) { return r.x + by + ((r.width() - (by * 2.0F)) * float(column) / float(COLUMNS)); };
				quad(
						{ x(c, in), y }, { x(c + 1, in), y }, { x(c + 1, in2), y2 }, { x(c, in2), y2 },
						color_at(x(c, in), y), color_at(x(c + 1, in), y), color_at(x(c + 1, in2), y2), color_at(x(c, in2), y2));
			}
		}
	}

	// a picture with round corners, only the middle of it that has the shape
	void picture(lucky_rect const &r, float radius, float picture_aspect, float u0, float v0, float u1, float v1, lucky_color c)
	{
		float const aspect(r.width() / (std::max)(r.height(), 1.0F));
		if (picture_aspect > aspect)
		{
			float const cut(0.5F * (u1 - u0) * (1.0F - (aspect / picture_aspect)));
			u0 += cut;
			u1 -= cut;
		}
		else
		{
			float const cut(0.5F * (v1 - v0) * (1.0F - (picture_aspect / aspect)));
			v0 += cut;
			v1 -= cut;
		}
		radius = (std::min)({ radius, 0.5F * r.width(), 0.5F * r.height() });
		constexpr int STEPS(5);
		float rows[(2 * STEPS) + 2], indents[(2 * STEPS) + 2];
		for (int i = 0; STEPS >= i; ++i)
		{
			float const a(float(i) * 0.25F * LUCKY_TURN / float(STEPS)), y(radius * (1.0F - std::cos(a))), in(radius * (1.0F - std::sin(a)));
			rows[i] = r.y + y;
			indents[i] = in;
			rows[(2 * STEPS) + 1 - i] = r.y2 - y;
			indents[(2 * STEPS) + 1 - i] = in;
		}
		for (int i = 0; ((2 * STEPS) + 1) > i; ++i)
		{
			if (rows[i + 1] <= rows[i])
				continue;
			auto const point =
					[&] (bool right, int row)
					{
						float const x(right ? (r.x2 - indents[row]) : (r.x + indents[row])), y(rows[row]);
						return vertex{ x, y, u0 + ((u1 - u0) * (x - r.x) / r.width()), v0 + ((v1 - v0) * (y - r.y) / r.height()), c };
					};
			add({ point(false, i), point(true, i), point(true, i + 1), point(false, i + 1) });
		}
	}

private:
	void clear()
	{
		m_quads = std::make_shared<render_mesh>();
		m_quads->reserve(1024);
	}

	template <typename T>
	static void cut(std::array<vertex, 8> &polygon, int &count, T &&distance)
	{
		std::array<vertex, 8> result;
		int n(0);
		for (int i = 0; count > i; ++i)
		{
			vertex const &a(polygon[i]), &b(polygon[(i + 1) % count]);
			float const da(distance(a)), db(distance(b));
			if (0.0F <= da)
				result[n++] = a;
			if (((0.0F < da) && (0.0F > db)) || ((0.0F > da) && (0.0F < db)))
			{
				float const t(da / (da - db));
				result[n++] = vertex{ a.x + ((b.x - a.x) * t), a.y + ((b.y - a.y) * t), a.u + ((b.u - a.u) * t), a.v + ((b.v - a.v) * t), lucky_mix(a.color, b.color, t) };
			}
			if (int(result.size()) == n)
				break;
		}
		polygon = result;
		count = n;
	}

	void emit(vertex const &a, vertex const &b, vertex const &c, vertex const &d)
	{
		render_mesh_quad &quad(m_quads->emplace_back());
		vertex const *const points[4] = { &a, &b, &c, &d };
		for (int i = 0; 4 > i; ++i)
		{
			quad.corners[2 * i] = points[i]->x / m_width;
			quad.corners[(2 * i) + 1] = points[i]->y / m_height;
			quad.uv[2 * i] = points[i]->u;
			quad.uv[(2 * i) + 1] = points[i]->v;
			quad.colors[i] = lucky_rgb(points[i]->color);
		}
	}

	float m_width, m_height;
	std::shared_ptr<render_mesh> m_quads;
	lucky_point m_move{ 0.0F, 0.0F };
	float m_cos = 1.0F, m_sin = 0.0F;
	float m_clip_top = -1e9F, m_clip_bottom = 1e9F;
};


//-------------------------------------------------
//  behind the machine: slow rays, lights sweeping
//  across, motes rising, all of it livelier and in
//  colour while it runs; coins and ribbons for a
//  win
//-------------------------------------------------

class lucky_stage
{
public:
	void set_size(float width, float height, float unit)
	{
		if ((width == m_width) && (height == m_height))
			return;
		m_width = width;
		m_height = height;
		m_unit = unit;
		m_bits.clear();
		m_motes.clear();
		for (int i = 0; 40 > i; ++i)
			m_motes.emplace_back(new_mote(true));
	}

	void burst()
	{
		static constexpr u32 COLORS[] = { 0xffd34a, 0xff4f6d, 0x4fc3ff, 0x7cff7a, 0xffffff, 0xff9a2a };
		for (int i = 0; 90 > i; ++i)
		{
			bool const coin(lucky_random() < 0.45F);
			bit b;
			b.x = m_width * (0.15F + (lucky_random() * 0.7F));
			b.y = (-20.0F * m_unit) - (lucky_random() * m_height * 0.3F);
			b.vx = (lucky_random() - 0.5F) * 3.0F * m_unit;
			b.vy = (1.0F + (lucky_random() * 3.0F)) * m_unit;
			b.rot = lucky_random() * LUCKY_TURN;
			b.vr = (lucky_random() - 0.5F) * 0.3F;
			b.w = (coin ? (7.0F + (lucky_random() * 5.0F)) : (5.0F + (lucky_random() * 4.0F))) * m_unit;
			b.h = (10.0F + (lucky_random() * 8.0F)) * m_unit;
			b.age = 0.0F;
			b.color = coin ? 0xffcf3a : COLORS[lucky_random(6)];
			b.coin = coin;
			m_bits.emplace_back(b);
		}
		m_hot = 2.6F;
	}

	void update(float dt, bool running, int motion)
	{
		float const steps(dt * 60.0F);
		m_hot = (std::max)(0.0F, m_hot - dt);
		bool const show(running || (0.0F < m_hot));
		m_lively += ((show ? 1.0F : 0.0F) - m_lively) * (std::min)(1.0F, 0.05F * steps);
		if ((1 < motion) || show)
		{
			m_time += dt;
			m_sweep += dt * (show ? 4.5F : 1.0F);
			float const speed((running ? 3.2F : 1.0F) * steps);
			for (mote &m : m_motes)
			{
				m.t += 0.02F * speed;
				m.y -= m.v * speed;
				m.x += std::sin(m.t) * 0.3F * m_unit * steps;
				if (m.y < (-10.0F * m_unit))
					m = new_mote(false);
			}
		}
		if (0.02F < m_lively)
		{
			for (spot &s : m_spots)
			{
				s.t += s.speed * ((0.0F < m_hot) ? 2.2F : 1.4F) * steps;
				if (lucky_random() < (0.012F * steps))
					s.color = (s.color + 1) % 6;
			}
		}
		for (bit &b : m_bits)
		{
			b.age += steps;
			b.vy += 0.08F * m_unit * steps;
			b.vx *= std::pow(0.99F, steps);
			b.x += (b.vx + (b.coin ? 0.0F : (std::sin(b.age * 0.05F) * 0.8F * m_unit))) * steps;
			b.y += b.vy * steps;
			b.rot += b.vr * steps;
		}
		m_bits.erase(std::remove_if(m_bits.begin(), m_bits.end(), [this] (bit const &b) { return b.y > (m_height + (30.0F * m_unit)); }), m_bits.end());
	}

	void add_back(lucky_batch &ui, lucky_skin const &skin, lucky_point o) const
	{
		float const w(m_width), h(m_height);
		lucky_stops const back{ lucky_hex(skin.root[0]), lucky_hex(skin.root[1]), lucky_hex(skin.root[2]), 0.55F };
		ui.rect({ 0.0F, 0.0F, w, h }, back.c);
		{
			// an ellipse as far as the farthest corner
			float const rx((std::max)(o.x, w - o.x) * 1.4142F), ry((std::max)(o.y, h - o.y) * 1.4142F);
			constexpr int SECTORS(40);
			auto const point = [&] (int i, float t) { float const a(float(i) * LUCKY_TURN / float(SECTORS)); return lucky_point{ o.x + (std::cos(a) * rx * t), o.y + (std::sin(a) * ry * t) }; };
			static constexpr float AT[] = { 0.0F, 0.28F, 0.55F, 0.78F, 1.0F };
			for (int ring = 0; 4 > ring; ++ring)
			{
				for (int i = 0; SECTORS > i; ++i)
					ui.quad(point(i, AT[ring]), point(i + 1, AT[ring]), point(i + 1, AT[ring + 1]), point(i, AT[ring + 1]), back.at(AT[ring]), back.at(AT[ring + 1]));
			}
		}
		float const far(std::hypot(w, h));
		constexpr lucky_color RAY{ 1.0F, 0.784F, 0.47F, 0.05F };
		for (int i = 0; 18 > i; ++i)
		{
			float const a((m_time * LUCKY_TURN / 60.0F) + (float(i) * LUCKY_TURN / 18.0F)), half(LUCKY_TURN / 90.0F);
			ui.quad(o, { o.x + (std::cos(a - half) * far), o.y + (std::sin(a - half) * far) }, { o.x + (std::cos(a + half) * far), o.y + (std::sin(a + half) * far) }, o, RAY, RAY);
		}

		// lights from below, sweeping
		float const most((std::max)(w, h));
		auto const beam =
				[&] (float x, float angle, lucky_color c, float alpha)
				{
					if (0.002F >= alpha)
						return;
					float const s(std::sin(angle)), k(std::cos(angle)), px(w * x), py(h * 1.10F), length(most * 1.3F);
					auto const point =
							[&] (float side, float t)
							{
								float const half((0.04F + (0.46F * t)) * most * 0.34F * side), up(length * t);
								return lucky_point{ px + (s * up) + (k * half), py - (k * up) + (s * half) };
							};
					static constexpr float AT[] = { 0.0F, 0.45F, 0.80F }, STRENGTH[] = { 1.0F, 0.3F, 0.0F };
					for (int i = 0; 2 > i; ++i)
						ui.quad(point(-1.0F, AT[i]), point(1.0F, AT[i]), point(1.0F, AT[i + 1]), point(-1.0F, AT[i + 1]), lucky_alpha(c, alpha * STRENGTH[i]), lucky_alpha(c, alpha * STRENGTH[i + 1]));
				};
		auto const swing =
				[this] (float seconds, float from, float to)
				{
					float const t(0.5F - (0.5F * std::cos(m_sweep * 0.5F * LUCKY_TURN / seconds)));
					return (from + ((to - from) * t)) * LUCKY_TURN / 360.0F;
				};
		static constexpr u32 LEFT[] = { 0xffdc96, 0xff468c, 0x50ff8c, 0x46c8ff }, RIGHT[] = { 0xc85aff, 0xffd23c, 0x3cdcff, 0xff783c };
		int const turn(int(m_time / 0.6F) & 3);
		bool const colored(0.3F < m_lively);
		beam(0.12F, swing(9.0F, -28.0F, 22.0F), lucky_hex(colored ? LEFT[turn] : 0xffdc96), 0.128F + (0.06F * m_lively));
		beam(0.88F, swing(11.0F, 26.0F, -24.0F), lucky_hex(colored ? RIGHT[turn] : 0xff8c78), 0.112F + (0.07F * m_lively));
		beam(0.35F, swing(13.0F, 26.0F, -24.0F), lucky_hex(0x3cdcff), 0.16F * m_lively);
		beam(0.65F, swing(15.0F, -28.0F, 22.0F), lucky_hex(0xd25aff), 0.16F * m_lively);

		// the floor in their light
		float const breath(0.75F + (0.25F * std::sin(m_time * (colored ? 5.2F : 0.8F))));
		ui.glow({ 0.5F * w, h }, w * 0.6F, h * 0.26F, { 1.0F, 0.667F, 0.275F, 0.14F * breath }, 24);
		if (0.02F < m_lively)
		{
			float const r(most * 0.32F);
			for (int i = 0; 4 > i; ++i)
			{
				spot const &s(m_spots[i]);
				ui.glow(
						{ w * (0.5F + (0.42F * std::sin(s.t * (1.0F + (float(i) * 0.17F))))), h * (0.5F + (0.38F * std::cos(s.t * (0.8F + (float(i) * 0.13F))))) },
						r, r, lucky_hex(LUCKY_LAMPS[s.color], 0.16F * m_lively), 24);
			}
		}
		for (std::size_t i = 0; m_motes.size() > i; ++i)
		{
			mote const &m(m_motes[i]);
			float const twinkle(m.a * (0.55F + (0.45F * std::sin(m.t * 2.3F))));
			lucky_color const c(lucky_hex(colored ? LUCKY_LAMPS[i % 6] : m.warm ? 0xffd98a : 0xff8a6a, twinkle));
			ui.circle({ m.x, m.y }, (std::max)(1.0F, m.r), c);
			if (m.r > (2.2F * m_unit))
				ui.glow({ m.x, m.y }, m.r * 4.0F, m.r * 4.0F, lucky_alpha(c, twinkle * 0.3F), 10);
		}
	}

	void add_shower(lucky_batch &ui) const
	{
		for (bit const &b : m_bits)
		{
			if (b.y < (b.h * -2.0F))
				continue;
			if (b.coin)
			{
				// (turning over)
				float const sx((std::max)(0.12F, std::abs(std::cos(b.rot * 2.0F))));
				auto const round =
						[&] (float x, float y, float r, lucky_color c)
						{
							float const cx(b.x + (x * sx)), cy(b.y + y);
							constexpr float U((LUCKY_CELL + 64.0F) / LUCKY_ATLAS_WIDTH), V(64.0F / LUCKY_ATLAS_HEIGHT), DU(63.0F / LUCKY_ATLAS_WIDTH), DV(63.0F / LUCKY_ATLAS_HEIGHT);
							ui.add({
									{ cx - (r * sx), cy - r, U - DU, V - DV, c }, { cx + (r * sx), cy - r, U + DU, V - DV, c },
									{ cx + (r * sx), cy + r, U + DU, V + DV, c }, { cx - (r * sx), cy + r, U - DU, V + DV, c } });
						};
				round(0.0F, 0.0F, b.w, lucky_hex(0xb8860b));
				round(0.0F, 0.0F, b.w * 0.82F, lucky_hex(b.color));
				round(b.w * -0.25F, b.w * -0.3F, b.w * 0.25F, { 1.0F, 1.0F, 1.0F, 0.55F });
			}
			else
			{
				float const s(std::sin(b.rot)), k(std::cos(b.rot)), hh(0.5F * b.h * std::cos(b.age * 0.15F)), hw(0.5F * b.w);
				auto const p = [&] (float x, float y) { return lucky_point{ b.x + (k * x) - (s * y), b.y + (s * x) + (k * y) }; };
				ui.quad(p(-hw, -hh), p(hw, -hh), p(hw, hh), p(-hw, hh), lucky_hex(b.color), lucky_hex(b.color));
			}
		}
	}

private:
	struct mote { float x, y, r, v, a, t; bool warm; };
	struct bit { float x, y, vx, vy, rot, vr, w, h, age; u32 color; bool coin; };
	struct spot { float t, speed; int color; };

	mote new_mote(bool anywhere) const
	{
		return mote{
				lucky_random() * m_width, anywhere ? (lucky_random() * m_height) : (m_height + (10.0F * m_unit)), (0.8F + (lucky_random() * 2.2F)) * m_unit,
				(0.15F + (lucky_random() * 0.45F)) * m_unit, 0.2F + (lucky_random() * 0.6F), lucky_random() * LUCKY_TURN, lucky_random() < 0.8F };
	}

	float m_width = 0.0F, m_height = 0.0F, m_unit = 1.0F;
	std::vector<mote> m_motes;
	std::vector<bit> m_bits;
	spot m_spots[4]{ { 0.0F, 0.011F, 0 }, { 1.6F, 0.014F, 1 }, { 3.2F, 0.017F, 2 }, { 4.8F, 0.020F, 3 } };
	float m_time = 0.0F, m_sweep = 0.0F, m_lively = 0.0F, m_hot = 0.0F;
};


//-------------------------------------------------
//  what the machines have in common
//-------------------------------------------------

// what they are drawn on; everything in `ui` is drawn before a text or a picture
struct lucky_canvas
{
	lucky_canvas(float width, float height) : ui(width, height) { }

	lucky_batch ui;
	std::function<void ()> flush;
	// in the middle of a place, or at its left or right
	std::function<void (std::string_view, lucky_point, int align, float size, lucky_color, float width)> text;
	std::function<void (int game, lucky_rect const &, float radius, float light, float size)> cover;
	std::function<float (char32_t)> digit;              // width of a digit in the texture

	// the page is scrolled that far, and nothing is drawn above that
	float offset = 0.0F, top = -1e9F;

	void place(lucky_point to, float angle, float scale) { ui.place({ to.x, to.y + offset }, angle, scale); }
	void straight() { place({ 0.0F, 0.0F }, 0.0F, 1.0F); }
	void clip_to(float from, float to) { ui.clip((std::max)(top, from + offset), to + offset); }
	void no_clip() { ui.clip(top, 1e9F); }
};

class lucky_machine
{
public:
	lucky_machine(std::vector<std::string> const &names) : m_names(names) { }
	virtual ~lucky_machine() = default;
	static std::unique_ptr<lucky_machine> make(int style, std::vector<std::string> const &names);

	void place(lucky_rect const &r) { m_rect = r; m_width = r.width(); }
	void set_skin(lucky_skin const &skin) { m_skin = &skin; }
	void set_rounds(int rounds) { m_rounds = rounds; }
	void set_pressed(bool pressed) { m_pressed = pressed; }
	virtual void reset() { m_running = m_won = false; m_target = -1; }
	void spin(int target)
	{
		m_target = target;
		m_running = true;
		m_won = false;
		on_spin();
	}
	bool is_running() const { return m_running; }
	int picked() const { return m_target; }

	// true when it has just stopped at the game; idles: moves a little while nobody plays
	bool update(float dt, bool idles)
	{
		m_quiet = !idles && !m_running;
		if (idles || m_running)
			m_time += dt;
		bool const stopped(step(dt, idles));
		if (stopped)
		{
			m_running = false;
			m_won = true;
		}
		return stopped;
	}
	virtual void draw(lucky_canvas &canvas) const = 0;
	virtual std::vector<lucky_rect> start_places() const = 0;

protected:
	virtual void on_spin() = 0;
	virtual bool step(float dt, bool idles) = 0;

	// a share (in hundredths) of the width
	float u(float hundredths) const { return m_width * hundredths / 100.0F; }
	lucky_point at(float x, float y) const { return lucky_point{ m_rect.x + u(x), m_rect.y + u(y) }; }
	lucky_rect box(float x, float y, float w, float h) const { return lucky_rect{ std::round(m_rect.x + u(x)), std::round(m_rect.y + u(y)), std::round(m_rect.x + u(x + w)), std::round(m_rect.y + u(y + h)) }; }
	int games() const { return int(m_names.size()); }

	void add_body(lucky_batch &ui, lucky_rect const &r, float radius, u32 const (&body)[3]) const
	{
		ui.aura(r.grown(u(1.8F)), radius, u(17.0F), lucky_hex(m_skin->glow, m_skin->glow_alpha));
		lucky_rect low(r);
		low.y += u(5.0F);
		low.y2 += u(5.0F);
		ui.shadow(low, radius, u(13.0F), 0.75F);
		static constexpr float WIDTHS[] = { 1.8F, 1.4F, 0.6F };
		for (int i = 0; 3 > i; ++i)
			ui.round(r.grown(u(WIDTHS[i])), lucky_hex(m_skin->frame[2 - i]), radius + u(WIDTHS[i]));
		ui.round_stops(r, radius, { lucky_hex(body[0]), lucky_hex(body[1]), lucky_hex(body[2]), 0.45F });
		// its upper edge in the light, its lower one in the shade
		ui.v_gradient({ r.x + radius, r.y + 1.0F, r.x2 - radius, r.y + 1.0F + (std::max)(1.0F, u(0.4F)) }, { 1.0F, 1.0F, 1.0F, 0.28F }, { 1.0F, 1.0F, 1.0F, 0.08F });
		ui.v_gradient({ r.x + (0.25F * radius), r.y2 - u(7.0F) - (0.5F * radius), r.x2 - (0.25F * radius), r.y2 - (0.5F * radius) }, lucky_black(0.0F), lucky_black(0.30F));
	}

	// n-th of a chain of lamps running after each other
	bool lamp_lit(int n, float idle_period, float run_period, float flash_period) const
	{
		if (m_won)
			return m_quiet || (0.5F > lucky_fraction(m_time / flash_period));
		return lucky_fraction((m_time / (m_running ? run_period : idle_period)) + (float(n % 3) / 3.0F)) < 0.34F;
	}

	// a small lamp; colour 0: the warm white of a resting machine
	void add_bulb(lucky_batch &ui, lucky_point c, float d, u32 color, bool on) const
	{
		lucky_color const body(lucky_hex(color ? color : 0xffb623)), rim(color ? lucky_lit(body, 0.5F) : lucky_hex(0xa85d06));
		auto const round = [&] (float dx, float dy, float size, lucky_color shade) { ui.circle({ c.x + (dx * d), c.y + (dy * d) }, 0.5F * size * d, shade); };
		if (!on)
		{
			round(0.0F, 0.0F, 1.0F, lucky_faded(lucky_mix(lucky_lit(rim, 0.55F), { 0.25F, 0.22F, 0.2F, 1.0F }, 0.4F), 0.85F));
			round(-0.14F, -0.16F, 0.42F, { 1.0F, 0.95F, 0.85F, 0.16F });
			return;
		}
		ui.glow(c, d * 1.5F, d * 1.5F, lucky_faded(color ? body : lucky_hex(0xffc440), 0.62F), 12);
		round(0.0F, 0.0F, 1.0F, rim);
		round(-0.03F, -0.03F, 0.84F, body);
		round(-0.11F, -0.13F, 0.50F, lucky_mix(body, LUCKY_WHITE, 0.62F));
		round(-0.14F, -0.17F, 0.26F, LUCKY_WHITE);
	}

	// the red button in the middle
	void add_start_disc(lucky_batch &ui, lucky_point o, float r) const
	{
		float const pulse(m_quiet ? 0.0F : lucky_pulse(m_time, 1.4F)), light((m_running || (2 > games())) ? 0.72F : (1.0F + (0.18F * pulse)));
		auto const red =
				[&] (u32 c)
				{
					lucky_color const color(lucky_lit(lucky_hex(c), light));
					return m_running ? lucky_mix(color, { 0.45F, 0.3F, 0.28F, 1.0F }, 0.35F) : color;
				};
		if (!m_running && (1 < games()))
			ui.glow(o, r * 1.9F, r * 1.9F, lucky_hex(0xff4628, 0.20F + (0.45F * pulse)), 28);
		ui.disc(o, r, { red(0xff8a73), red(0xe0281a), red(0x8a0d06), 0.52F }, { -0.22F, -0.36F }, 48, 1.0F);
		ui.glow({ o.x - (r * 0.1F), o.y - (r * 0.52F) }, r * 0.62F, r * 0.30F, { 1.0F, 1.0F, 1.0F, 0.30F }, 24);
	}

	std::vector<std::string> const &m_names;
	lucky_skin const *m_skin = &LUCKY_SKINS[0];
	lucky_rect m_rect{ 0.0F, 0.0F, 0.0F, 0.0F };
	float m_width = 0.0F, m_time = 0.0F;
	int m_target = -1, m_rounds = 0;
	bool m_running = false, m_won = false, m_pressed = false, m_quiet = false;
};

constexpr lucky_color LUCKY_GOLD_TEXT = lucky_hex(0xffe9a8);


//-------------------------------------------------
//  a ring of games, a light going round
//-------------------------------------------------

class lucky_fruit : public lucky_machine
{
public:
	using lucky_machine::lucky_machine;

	virtual std::vector<lucky_rect> start_places() const override
	{
		middle_places const m(middle());
		lucky_point const o{ center().center().x, m.start_y };
		float const r(m.start_r + u(1.4F));
		return { { o.x - r, o.y - r, o.x + r, o.y + r } };
	}

	virtual void reset() override
	{
		lucky_machine::reset();
		m_light = 0;
		m_tails[0] = m_tails[1] = -1;
	}

	virtual void draw(lucky_canvas &canvas) const override
	{
		lucky_batch &ui(canvas.ui);
		add_body(ui, m_rect, u(6.0F), m_skin->body);
		constexpr int PER_SIDE(11);
		constexpr float EDGE(2.2F);
		for (int i = 0; (PER_SIDE * 4) > i; ++i)
		{
			float const t(EDGE + (float(i % PER_SIDE) * (100.0F - (EDGE * 2.0F)) / float(PER_SIDE))), far(100.0F - EDGE);
			lucky_point const p[] = { at(t, EDGE), at(far, t), at(100.0F - t, far), at(EDGE, 100.0F - t) };
			add_bulb(ui, p[i / PER_SIDE], u(3.1F), (m_running || m_won) ? LUCKY_LAMPS[i % 6] : 0, lamp_lit(i, 1.05F, 0.27F, 0.32F));
		}

		// the board
		lucky_rect const board(box(BOARD_AT, BOARD_AT, BOARD_SIZE, BOARD_SIZE));
		float const board_radius(u(3.5F));
		ui.round(board.grown(u(0.6F)), lucky_hex(0x3a0704), board_radius + u(0.6F));
		ui.round(board, lucky_hex(0xc79a3e), board_radius);
		ui.round(board.grown(-u(0.4F)), lucky_hex(0x0d0302), board_radius - u(0.4F));
		ui.glow(board.center(), board.width() * 0.46F, board.height() * 0.46F, lucky_hex(0x3a140c), 32);
		middle_places const m(middle());
		lucky_rect const mid(center());
		float const mid_radius(mid.width() * 0.06F);
		ui.round(mid, lucky_hex(0x7a2414), mid_radius);
		ui.round(mid.grown(-(std::max)(1.0F, u(0.4F))), lucky_hex(0x120302), mid_radius - u(0.4F));
		ui.glow({ mid.center().x, mid.y + (mid.height() * 0.38F) }, mid.width() * 0.47F, mid.height() * 0.37F, lucky_hex(0x4a140c), 28);

		// the display: dots of light behind dark glass
		float const led_radius(u(1.0F)), k(text_scale());
		std::string const led(
				(2 > games()) ? _("lucky", "Too few games") : m_running ? lucky_short(m_names[m_light], 8) : m_won ? lucky_short(m_names[m_target], 8) : std::string(_("lucky", "Press Start")));
		ui.round(m.led, lucky_hex(0x3a0d06), led_radius);
		lucky_rect const glass(m.led.grown(-(std::max)(1.0F, u(0.3F))));
		ui.round(glass, lucky_hex(0x0a0100), led_radius);
		float const dot((std::max)(3.0F, std::floor(u(0.8F))));
		for (float y = glass.y + dot; y < (glass.y2 - (0.5F * dot)); y += dot)
			ui.rect({ glass.x + led_radius, y, glass.x2 - led_radius, y + (std::max)(1.0F, 0.25F * dot) }, lucky_hex(0xff3c14, 0.10F));
		ui.glow({ glass.center().x, glass.y + (glass.height() * 0.66F) }, glass.width() * 0.42F, glass.height() * 0.45F, lucky_hex(0xff320a, 0.30F), 24);

		// the button in its steel ring
		lucky_point const o{ mid.center().x, m.start_y };
		float const ring(u(0.9F) * k), rim(u(1.4F) * k);
		ui.glow({ o.x, o.y + u(1.6F) }, m.start_r * 1.5F, m.start_r * 1.5F, lucky_black(0.7F), 28);
		ui.disc({ o.x, o.y + (u(1.2F) * k) }, m.start_r + rim, { lucky_hex(0x3a3a3a), lucky_hex(0x3a3a3a), lucky_hex(0x2a2a2a) }, { 0.0F, 0.0F }, 40, 1.0F);
		ui.disc(o, m.start_r + rim, { lucky_hex(0x6d6d6d), lucky_hex(0x6d6d6d), lucky_hex(0x6d6d6d) }, { 0.0F, 0.0F }, 40, 1.0F);
		ui.disc(o, m.start_r + ring, { lucky_hex(0xffffff), lucky_hex(0xe8e8e8), lucky_hex(0xa8a8a8), 0.8F }, { -0.3F, -0.5F }, 40, 1.0F);
		lucky_point const face{ o.x, o.y + (m_pressed ? (u(0.8F) * k) : 0.0F) };
		add_start_disc(ui, face, m.start_r);

		// the ring of games
		int const count(places());
		int on(-1);
		for (int i = 0; count > i; ++i)
		{
			if (is_lit(i))
				on = i;
			else
				draw_game(canvas, i, cell(i), brightness(i), false);
		}
		canvas.flush();
		float const led_width(m.led.width() * 0.92F);
		float const blink((m_running && (0.5F <= lucky_fraction(m_time / 0.18F))) ? 0.7F : 1.0F);
		canvas.text(m_running ? _("lucky", "Good Luck") : m_won ? _("lucky", "Fate's Choice") : _("lucky", "Lucky Draw"), { glass.center().x, glass.y + (glass.height() * 0.30F) }, 0, m_width * 0.024F * k, lucky_hex(0xffb02e), led_width);
		canvas.text(led, { glass.center().x, glass.y + (glass.height() * 0.68F) }, 0, m_width * 0.040F * k, lucky_hex(0xff4a24, blink), led_width);
		std::string const start(m_running ? "\xe2\x80\xa6" : _("lucky", "Start"));
		canvas.text(start, { face.x + 1.0F, face.y + u(0.4F) }, 0, m_width * 0.046F * k, lucky_black(0.45F), led_width);
		canvas.text(start, face, 0, m_width * 0.046F * k, { 1.0F, 1.0F, 1.0F, m_running ? 0.7F : 1.0F }, led_width);
		canvas.text(util::string_format(_("lucky", "Round %1$02d"), m_rounds), { o.x, m.round_y }, 0, m_width * 0.026F * k, lucky_hex(0xe9c46a), led_width);
		if (0 <= on)
			draw_game(canvas, on, cell(on).grown(cell(on).width() * 0.03F), 1.0F, true);
	}

private:
	static constexpr float BOARD_AT = 6.2F, BOARD_SIZE = 87.6F, BOARD_PAD = 2.4F;
	struct middle_places { lucky_rect led; float start_y, start_r, round_y; };

	int count() const { return (std::max)(2, games()); }
	int side() const
	{
		for (int const most : { 8, 12, 16, 20, 24, 32, 40 })
		{
			if (games() <= most)
				return (most / 4) + 1;
		}
		return 13;
	}
	int places() const { return (side() * 4) - 4; }
	float text_scale() const { return (4 > side()) ? 0.62F : 1.0F; }
	bool tiny() const { return 8 < side(); }
	float gap() const { return (BOARD_SIZE - (BOARD_PAD * 2.0F)) * (tiny() ? 0.014F : 0.022F); }
	float cell_size() const { return (BOARD_SIZE - (BOARD_PAD * 2.0F) - (gap() * float(side() - 1))) / float(side()); }

	// clockwise from the top left
	lucky_rect cell(int k) const
	{
		int const s(side());
		int row, col;
		if (k < s)
			{ row = 0; col = k; }
		else if (k < ((s * 2) - 1))
			{ row = k - s + 1; col = s - 1; }
		else if (k < ((s * 3) - 2))
			{ row = s - 1; col = (s * 3) - 3 - k; }
		else
			{ row = (s * 4) - 4 - k; col = 0; }
		float const step(cell_size() + gap()), from(BOARD_AT + BOARD_PAD);
		return box(from + (float(col) * step), from + (float(row) * step), cell_size(), cell_size());
	}

	lucky_rect center() const
	{
		float const from(BOARD_AT + BOARD_PAD + cell_size() + gap()), size(BOARD_SIZE - ((from - BOARD_AT) * 2.0F));
		return box(from, from, size, size);
	}

	// down the middle: the display, the button, the number of games played
	middle_places middle() const
	{
		lucky_rect const c(center());
		float const pad(c.width() * 0.04F), inner(c.width() - (pad * 2.0F)), k(text_scale());
		float const led_height((u(9.4F) * k) + (inner * 0.08F)), start_r(inner * 0.20F), row_height(u(3.6F) * k);
		float const free((std::max)(0.0F, inner - led_height - (start_r * 2.0F) - (u(2.8F) * k) - row_height) / 4.0F);
		float y(c.y + pad + free);
		middle_places m;
		m.led = { c.x + pad, y, c.x2 - pad, y + led_height };
		y += led_height + free + (u(1.0F) * k) + start_r;
		m.start_y = y;
		m.start_r = start_r;
		m.round_y = y + start_r + (u(1.8F) * k) + free + (0.5F * row_height);
		return m;
	}

	virtual void on_spin() override
	{
		int const n(count());
		if (m_light >= n)
			m_light = 0;
		// fewer rounds the more games there are: 4 to 7 seconds in all
		int const loops((std::max)(1, int(std::lround(36.0F / float(n)))) + lucky_random(2));
		m_total = (n * loops) + ((m_target - m_light + n) % n);
		m_steps = 0;
		m_wait = 0.22F;
		m_tails[0] = m_tails[1] = -1;
	}

	static float delay_at(int s, int total)
	{
		float const p(float(s) / float(total));
		if (0.12F > p)
			return 0.150F - (p / 0.12F * 0.112F);
		if (0.68F > p)
			return 0.038F;
		float const q((p - 0.68F) / 0.32F);
		return 0.038F + (q * q * q * 0.460F);
	}

	void go_on()
	{
		m_tails[1] = m_tails[0];
		m_tails[0] = m_light;
		m_light = (m_light + 1) % count();
	}

	virtual bool step(float dt, bool idles) override
	{
		if (m_running)
		{
			m_wait -= dt;
			while (0.0F >= m_wait)
			{
				if (m_steps >= m_total)
				{
					m_tails[0] = m_tails[1] = -1;
					m_light = m_target;
					return true;
				}
				go_on();
				++m_steps;
				m_wait += (m_steps >= m_total) ? 0.26F : delay_at(m_steps, m_total);
			}
		}
		else if (idles && !m_won && (1 < games()))
		{
			m_wait -= dt;
			if (0.0F >= m_wait)
			{
				go_on();
				m_wait = 0.52F;
			}
		}
		return false;
	}

	float brightness(int k) const
	{
		if (k >= games())
			return 0.35F;
		if (m_running && (m_tails[0] == k))
			return 0.85F;
		if (m_running && (m_tails[1] == k))
			return 0.68F;
		return 0.5F;
	}

	bool is_lit(int k) const { return (k < games()) && (k == (m_won ? m_target : m_light)); }

	void draw_game(lucky_canvas &canvas, int k, lucky_rect const &r, float bright, bool on) const
	{
		lucky_batch &ui(canvas.ui);
		float const size(r.width()), radius(size * (tiny() ? 0.14F : 0.09F)), line((std::max)(1.0F, std::floor(u(tiny() ? 0.2F : 0.4F))));
		lucky_color const lamp(lucky_hex(LUCKY_LAMPS[k % 6]));
		lucky_color border(lucky_hex(0x5a3214));
		if (on)
		{
			bool const flash(m_won && !m_quiet && (0.5F <= lucky_fraction(m_time / 0.36F)));
			lucky_color const light(m_running ? lamp : lucky_hex(flash ? 0xfff0a0 : 0xffc83c));
			ui.aura(r, radius, u(flash ? 7.0F : 5.0F), lucky_faded(light, 0.95F));
			ui.aura(r, radius, u(10.0F), lucky_faded(m_running ? lamp : lucky_hex(0xff7814), 0.45F));
			ui.round(r.grown(u(0.4F)), m_running ? lamp : lucky_hex(flash ? 0xffffff : 0xffd24a), radius + u(0.4F));
			border = lucky_hex(m_running ? 0xffffff : 0xfff1b8);
		}
		else if (m_running && (m_tails[0] == k))
			border = lamp;
		else if (m_running && (m_tails[1] == k))
			border = lucky_faded(lamp, 0.8F);
		ui.round(r, border, radius);
		lucky_rect const in(r.grown(-line));
		ui.round_gradient(in, lucky_hex(0x3b1d12), lucky_hex(0x1a0b07), radius - line);
		if (k >= games())
		{
			ui.round(r, lucky_black(0.5F), radius);
			return;
		}
		canvas.cover(k, in, radius - line, on ? 1.0F : bright, size);
		if (!tiny())
		{
			float const d(size * 0.11F);
			lucky_point const o{ r.x2 - (size * 0.05F) - (0.5F * d), r.y + (size * 0.05F) + (0.5F * d) };
			if (on)
			{
				add_bulb(ui, o, d, m_running ? LUCKY_LAMPS[k % 6] : 0xff5a3c, true);
			}
			else
			{
				ui.circle(o, 0.5F * d, lucky_lit(lucky_hex(0x7a120a), bright * 1.4F));
				ui.circle({ o.x - (d * 0.14F), o.y - (d * 0.16F) }, d * 0.18F, lucky_lit(lucky_hex(0xff9a8a), bright));
			}
		}
	}

	int m_light = 0, m_tails[2]{ -1, -1 };
	int m_steps = 0, m_total = 0;
	float m_wait = 0.0F;
};


//-------------------------------------------------
//  three reels stopping one after the other, all
//  at the game
//-------------------------------------------------

class lucky_reels : public lucky_machine
{
public:
	using lucky_machine::lucky_machine;

	virtual std::vector<lucky_rect> start_places() const override { return { start_place(), part(100.0F, 0.0F, 11.0F, 0.0F, 22.0F, 62.0F) }; }

	virtual void reset() override
	{
		lucky_machine::reset();
		for (reel &r : m_reels)
		{
			r = reel();
			for (int i = 0; 3 > i; ++i)
				r.strip.emplace_back(filler());
		}
		m_pull = 1.0F;
	}

	virtual void draw(lucky_canvas &canvas) const override
	{
		lucky_batch &ui(canvas.ui);
		lucky_rect const body{ m_rect.x, m_rect.y, m_rect.x + std::round(c(100.0F)), m_rect.y2 };
		float const radius(u(5.6F));
		add_lever(ui, false); // (its arm comes out from behind)
		add_body(ui, body, radius, m_skin->reels);
		ui.h_gradient({ body.x, body.y + radius, body.x + (body.width() * 0.12F), body.y2 - radius }, { 1.0F, 1.0F, 1.0F, 0.10F }, { 1.0F, 1.0F, 1.0F, 0.0F });
		ui.h_gradient({ body.x2 - (body.width() * 0.12F), body.y + radius, body.x2, body.y2 - radius }, lucky_black(0.0F), lucky_black(0.25F));

		// the sign
		lucky_rect const sign(part(6.0F, 0.0F, 88.0F, 0.0F, 3.5F, 24.5F));
		float const sign_radius(c(2.6F));
		ui.shadow(sign, sign_radius, c(2.0F), 0.5F);
		ui.round(sign, lucky_hex(0xf2d58a), sign_radius);
		lucky_rect const dark(sign.grown(-(std::max)(1.0F, c(0.5F))));
		ui.round(dark, lucky_hex(0x16041c), sign_radius);
		ui.glow({ dark.center().x, dark.y + (dark.height() * 0.42F) }, dark.width() * 0.48F, dark.height() * 0.41F, lucky_hex(0x4a0e50), 32);
		for (int k = 0; 26 > k; ++k)
		{
			float x, y;
			if (10 > k)
				{ x = 3.0F + (float(k) * 10.4F); y = 9.0F; }
			else if (13 > k)
				{ x = 97.0F; y = 9.0F + (float(k - 9) * 20.5F); }
			else if (23 > k)
				{ x = 96.6F - (float(k - 13) * 10.4F); y = 91.0F; }
			else
				{ x = 3.0F; y = 91.0F - (float(k - 22) * 20.5F); }
			add_bulb(ui, { sign.x + (sign.width() * x / 100.0F), sign.y + (sign.height() * y / 100.0F) }, c(2.1F), (m_running || m_won) ? LUCKY_LAMPS[k % 6] : 0, lamp_lit(k, 0.9F, 0.3F, 0.48F));
		}
		add_sign(ui, sign);

		// the window of the reels
		lucky_rect const window(part(7.0F, 0.0F, 86.0F, (ROW * 3.0F) + 2.4F, 28.0F, 0.0F));
		float const window_radius(c(2.0F));
		ui.shadow(window, window_radius, c(2.0F), 0.6F);
		ui.round(window, lucky_hex(0xe9c46a), window_radius);
		ui.round(window.grown(-(std::max)(1.0F, c(0.45F))), lucky_hex(0x4a3008), window_radius);
		ui.round_gradient(window.grown(-(std::max)(2.0F, c(0.9F))), lucky_hex(0x1a1a1a), lucky_hex(0x3a3a3a), window_radius);
		for (int i = 0; 3 > i; ++i)
		{
			lucky_rect const r(reel_place(i));
			float const third(r.width() * 0.3F);
			constexpr lucky_color EDGE(lucky_hex(0xd8cdb4)), PAPER(lucky_hex(0xfffaf0));
			ui.h_gradient({ r.x, r.y, r.x + third, r.y2 }, EDGE, PAPER);
			ui.rect({ r.x + third, r.y, r.x2 - third, r.y2 }, PAPER);
			ui.h_gradient({ r.x2 - third, r.y, r.x2, r.y2 }, PAPER, EDGE);
		}

		// under the reels: the displays, the button
		lucky_rect const pan(panel());
		float const pan_radius(c(1.6F));
		ui.round(pan, lucky_hex(0xa88c58), pan_radius);
		ui.round_gradient(pan.grown(-(std::max)(1.0F, c(0.4F))), lucky_hex(0x2b0705), lucky_hex(0x1a0302), pan_radius);
		lucky_rect leds[2];
		for (int i = 0; 2 > i; ++i)
		{
			float const x(i ? (pan.x2 - c(18.0F)) : (pan.x + c(3.0F)));
			leds[i] = { x, pan.center().y - c(4.4F), x + c(15.0F), pan.center().y + c(4.4F) };
			ui.round(leds[i], lucky_hex(0x3a1408), c(0.9F));
			ui.round(leds[i].grown(-(std::max)(1.0F, c(0.25F))), lucky_hex(0x0c0303), c(0.8F));
			ui.glow({ leds[i].center().x, leds[i].y + (leds[i].height() * 0.66F) }, c(6.0F), c(3.0F), lucky_hex(0xff5a28, 0.35F), 18);
		}
		lucky_rect button(start_place());
		float const button_radius(0.5F * button.height());
		float const light((m_running || (2 > games())) ? 0.7F : (1.0F + (0.15F * (m_quiet ? 0.0F : lucky_pulse(m_time, 1.4F)))));
		lucky_rect under(button);
		under.y += c(0.9F);
		under.y2 += c(0.9F);
		ui.shadow(under, button_radius, c(1.6F), 0.6F);
		ui.round(under, lucky_hex(0x5a0000), button_radius);
		if (m_pressed)
		{
			button.y += c(0.7F);
			button.y2 += c(0.7F);
		}
		ui.round_gradient(button, lucky_lit(lucky_hex(0xff5a48), light), lucky_lit(lucky_hex(0xa00a0a), light), button_radius);
		ui.glow({ button.center().x, button.y + (button.height() * 0.28F) }, button.width() * 0.4F, button.height() * 0.24F, { 1.0F, 1.0F, 1.0F, 0.28F }, 24);

		// what is on the reels
		float const row_height(c(ROW));
		for (int i = 0; 3 > i; ++i)
		{
			lucky_rect const r(reel_place(i));
			reel const &on(m_reels[i]);
			int const first(int(std::floor(on.position)));
			for (int k = first; (first + 5) > k; ++k)
			{
				if ((0 > k) || (int(on.strip.size()) <= k))
					continue;
				float const y(r.y + ((float(k) - on.position) * row_height));
				if ((y >= r.y2) || ((y + row_height) <= r.y))
					continue;
				lucky_rect const cell{ r.x, y, r.x2, y + row_height };
				canvas.clip_to(r.y, r.y2);
				if (m_won && ((first + 1) == k))
					ui.rect(cell, lucky_hex(0xffd75a, 0.15F + (0.45F * (m_quiet ? 1.0F : lucky_pulse(m_time, 1.0F)))));
				ui.rect({ cell.x, cell.y2 - (std::max)(1.0F, c(0.2F)), cell.x2, cell.y2 }, lucky_hex(0x785a28, 0.18F));
				int const item(on.strip[k]);
				if ((0 > item) || (games() <= item))
				{
					add_symbol(ui, (std::min)(item, -1), cell.center());
				}
				else
				{
					// whole, as big as there's room for
					float const h(row_height - c(1.0F)), w(h * 0.75F);
					lucky_point const o(cell.center());
					lucky_rect const p{ o.x - (0.5F * w), o.y - (0.5F * h), o.x + (0.5F * w), o.y + (0.5F * h) };
					ui.shadow(p, c(0.5F), c(0.9F), 0.35F);
					canvas.cover(item, p, c(0.5F), 1.0F, w);
				}
				canvas.no_clip();
			}
		}
		for (int i = 0; 3 > i; ++i)
		{
			lucky_rect const r(reel_place(i));
			auto const y = [&r] (int percent) { return r.y + (r.height() * float(percent) / 100.0F); };
			ui.v_gradient({ r.x, r.y, r.x2, y(26) }, lucky_black(0.55F), lucky_black(0.08F));
			ui.v_gradient({ r.x, y(26), r.x2, y(40) }, lucky_black(0.08F), lucky_black(0.0F));
			ui.v_gradient({ r.x, y(60), r.x2, y(74) }, lucky_black(0.0F), lucky_black(0.08F));
			ui.v_gradient({ r.x, y(74), r.x2, r.y2 }, lucky_black(0.08F), lucky_black(0.55F));
			if (m_running && !m_reels[i].stopped)
			{
				for (float ly = r.y; ly < r.y2; ly += c(2.2F))
					ui.rect({ r.x, ly, r.x2, (std::min)(ly + c(0.6F), r.y2) }, { 1.0F, 1.0F, 1.0F, 0.18F });
			}
		}

		// the winning line, the glass, the lever's ball
		{
			float const y(reel_place(1).center().y), x(window.x - c(0.6F)), x2(window.x2 + c(0.6F)), blink((m_won && !m_quiet && (0.5F <= lucky_fraction(m_time / 0.48F))) ? 0.35F : 1.0F);
			lucky_color const line(lucky_hex(m_won ? 0xffe066 : 0xff2828, (m_won ? 1.0F : 0.6F) * blink));
			ui.glow({ window.center().x, y }, 0.5F * window.width(), c(1.3F), lucky_faded(line, 0.5F), 24);
			float const thick((std::max)(1.0F, c(0.18F)));
			ui.rect({ x + c(2.4F), y - thick, x2 - c(2.4F), y + thick }, line);
			constexpr lucky_color GOLD(lucky_hex(0xffcf4a));
			ui.convex({ { x, y - c(1.4F) }, { x + c(2.0F), y }, { x, y + c(1.4F) } }, GOLD, GOLD, 1.0F);
			ui.convex({ { x2, y - c(1.4F) }, { x2, y + c(1.4F) }, { x2 - c(2.0F), y } }, GOLD, GOLD, 1.0F);
			lucky_rect const glass{ reel_place(0).x, reel_place(0).y, reel_place(2).x2, reel_place(2).y2 };
			ui.quad({ glass.x, glass.y }, { glass.x2, glass.y }, { glass.x2, glass.y + (glass.height() * 0.14F) }, { glass.x, glass.y + (glass.height() * 0.46F) }, { 1.0F, 1.0F, 1.0F, 0.22F }, { 1.0F, 1.0F, 1.0F, 0.02F });
		}
		add_lever(ui, true);
		canvas.flush();

		float const w(c(80.0F));
		canvas.text(
				m_won ? _("lucky", "Jackpot!") : m_running ? _("lucky", "Good Luck") : _("lucky", "Lucky Reels"),
				{ sign.center().x, sign.y + (sign.height() * 0.77F) }, 0, m_width * 0.0255F, LUCKY_GOLD_TEXT, w);
		lucky_point const name{ body.center().x, 0.5F * (window.y2 + pan.y) };
		std::string const shown(
				m_running ? _("lucky", "Turning\xe2\x80\xa6") : m_won ? m_names[m_target] : std::string((2 > games()) ? _("lucky", "Too few games") : _("lucky", "Pull the lever or press the button")));
		if (m_won)
			canvas.text(shown, { name.x, name.y + (std::max)(1.0F, c(0.3F)) }, 0, m_width * 0.030F, lucky_black(0.6F), w);
		canvas.text(shown, name, 0, m_width * 0.030F, m_won ? LUCKY_WHITE : LUCKY_GOLD_TEXT, w);
		for (int i = 0; 2 > i; ++i)
		{
			canvas.text(i ? _("lucky", "Games") : _("lucky", "Rounds"), { leds[i].center().x, leds[i].y + (leds[i].height() * 0.27F) }, 0, m_width * 0.0190F, lucky_hex(0xc9a861), w);
			canvas.text(util::string_format("%03d", i ? games() : m_rounds), { leds[i].center().x, leds[i].y + (leds[i].height() * 0.67F) }, 0, m_width * 0.037F, lucky_hex(0xff5a2a), w);
		}
		std::string const start(m_running ? "\xe2\x80\xa6" : _("lucky", "Pull!"));
		canvas.text(start, { button.center().x, button.center().y + (std::max)(1.0F, c(0.3F)) }, 0, m_width * 0.0405F, lucky_black(0.4F), w);
		canvas.text(start, button.center(), 0, m_width * 0.0405F, { 1.0F, 1.0F, 1.0F, m_running ? 0.7F : 1.0F }, w);
	}

private:
	// a game (its number), or below 0 a symbol: 7, a star, a diamond, a heart
	struct reel
	{
		std::vector<int> strip;
		float position = 0.0F, seconds = 0.0F; // how many rows on, when it stops
		bool stopped = true;
	};
	static constexpr float ROW = 15.0F;

	// its own width is 88 hundredths; sizes in hundredths of that, heights of its parts in the square's
	float c(float x) const { return u(x * 0.88F); }
	lucky_rect part(float x, float y_own, float w, float h_own, float y_square, float y2_square) const
	{
		return lucky_rect{
				std::round(m_rect.x + c(x)), std::round(m_rect.y + u(y_square) + c(y_own)),
				std::round(m_rect.x + c(x + w)), std::round(m_rect.y + u((0.0F != y2_square) ? y2_square : y_square) + c(y_own + h_own)) };
	}
	lucky_rect reel_place(int i) const
	{
		constexpr float W((86.0F - 2.4F - 2.4F) / 3.0F);
		return part(8.2F + (float(i) * (W + 1.2F)), 1.2F, W, ROW * 3.0F, 28.0F, 0.0F);
	}
	lucky_rect panel() const { return part(7.0F, 0.0F, 86.0F, 0.0F, 81.5F, 96.5F); }
	lucky_rect start_place() const
	{
		lucky_point const o(panel().center());
		return lucky_rect{ o.x - c(12.0F), o.y - c(5.4F), o.x + c(12.0F), o.y + c(4.6F) };
	}
	int filler() const { return ((0 >= games()) || (0.34F > lucky_random())) ? (-1 - lucky_random(4)) : lucky_random(games()); }

	virtual void on_spin() override
	{
		static constexpr float SECONDS[] = { 1.7F, 2.45F, 3.25F };
		for (int i = 0; 3 > i; ++i)
		{
			reel &r(m_reels[i]);
			r.seconds = SECONDS[i] + (lucky_random() * 0.25F);
			r.position = 0.0F;
			r.stopped = false;
			for (int n = 17 + (i * 7); 0 < n; --n)
				r.strip.emplace_back(filler());
			r.strip.emplace_back(m_target);
			r.strip.emplace_back(filler());
		}
		m_spin_time = 0.0F;
		m_pull = 0.0F;
	}

	virtual bool step(float dt, bool idles) override
	{
		m_pull += dt;
		if (!m_running)
			return false;
		m_spin_time += dt;
		for (reel &r : m_reels)
		{
			// drawn back a little first, then a slight bounce at its end
			r.position = lucky_bezier(m_spin_time / r.seconds, 0.32F, -0.08F, 0.18F, 1.025F) * float(int(r.strip.size()) - 3);
			if (m_spin_time >= (r.seconds + 0.06F))
				r.stopped = true;
		}
		if (m_spin_time < (m_reels[2].seconds + 0.24F))
			return false;
		for (reel &r : m_reels)
		{
			r.strip.erase(r.strip.begin(), r.strip.end() - 3);
			r.position = 0.0F;
		}
		return true;
	}

	void add_symbol(lucky_batch &ui, int s, lucky_point o) const
	{
		float const h(c(9.0F)), d(c(0.4F));
		if (-1 == s)
		{
			ui.seven({ o.x - (h * 0.39F), o.y - (0.5F * h) }, h, lucky_hex(0xe01b1b), lucky_hex(0x8a0000), lucky_hex(0xf3c54a), (std::max)(1.0F, c(0.3F)));
			return;
		}
		if (-3 == s)
		{
			for (int i = 0; 2 > i; ++i)
			{
				float const by(i ? 0.0F : d);
				ui.convex(
						{ { o.x + by, o.y + by - (h * 0.52F) }, { o.x + by + (h * 0.40F), o.y + by }, { o.x + by, o.y + by + (h * 0.52F) }, { o.x + by - (h * 0.40F), o.y + by } },
						lucky_hex(i ? 0x4aa2ff : 0x0a2f66), lucky_hex(i ? 0x1560c0 : 0x0a2f66), 1.0F);
			}
			return;
		}
		int const cell((-2 == s) ? LUCKY_CELL_STAR : LUCKY_CELL_HEART);
		ui.symbol(cell, { o.x + d, o.y + d }, h * 0.62F, 63.0F, lucky_hex((-2 == s) ? 0x8a5a00 : 0x7a0a32));
		ui.symbol(cell, o, h * 0.62F, 63.0F, lucky_hex((-2 == s) ? 0xf2b51a : 0xff4f8b));
	}

	void add_sign(lucky_batch &ui, lucky_rect const &sign) const
	{
		// 777, each in a colour of its own while it runs
		static constexpr u32 HUES[][3] = { { 0xff3b3b, 0xff2a2a, 0x5a0000 }, { 0xffd23a, 0xffb000, 0x5a3a00 }, { 0xff4fd8, 0xff2fc0, 0x4a0040 }, { 0x3be3ff, 0x2fc8ff, 0x00324a } };
		float const h(c(8.6F)), w(h * 0.78F), gap(c(2.4F));
		for (int i = 0; 3 > i; ++i)
		{
			u32 const (&hue)[3](HUES[m_running ? ((int(m_time / 0.3F) + (i * 3)) % 4) : 0]);
			float glow(1.0F);
			if (!m_running && !m_won && !m_quiet)
			{
				// a tube that flickers now and then
				float const t(lucky_fraction((m_time - (float(i) * 0.25F)) / 2.6F));
				glow = ((0.47F < t) && (0.49F > t)) ? 0.55F : ((0.51F < t) && (0.53F > t)) ? 0.7F : 1.0F;
			}
			float const up((m_won && !m_quiet) ? (lucky_pulse(m_time - (float(i) * 0.12F), 1.0F) * c(0.9F)) : 0.0F);
			lucky_point const o{ sign.center().x + (float(i - 1) * (w + gap)) - (0.5F * w), sign.y + (sign.height() * 0.37F) - (0.5F * h) - up };
			ui.glow({ o.x + (0.5F * w), o.y + (0.5F * h) }, h * 0.95F, h * 0.85F, lucky_hex(hue[1], 0.42F * glow), 20);
			ui.seven(o, h, lucky_faded(lucky_hex(hue[0]), glow), lucky_hex(0xffe9a8), lucky_hex(hue[2]), (std::max)(1.0F, c(0.45F)));
		}
	}

	// pulled down at once, then springing back
	float pulled() const
	{
		if (0.16F > m_pull)
			return (m_pull / 0.16F) * (m_pull / 0.16F);
		if (0.42F > m_pull)
			return 1.0F;
		return 1.0F - lucky_bezier((m_pull - 0.42F) / 0.5F, 0.3F, 1.5F, 0.5F, 1.0F);
	}

	void add_lever(lucky_batch &ui, bool front) const
	{
		float const x(m_rect.x + c(100.0F)), y(m_rect.y + u(22.0F)), p(pulled());
		auto const steel =
				[&ui] (float x, float x2, float y, float y2)
				{
					if (y2 < y)
						std::swap(y, y2);
					float const mid(x + ((x2 - x) * 0.45F));
					ui.h_gradient({ x, y, mid, y2 }, lucky_hex(0x707070), lucky_hex(0xfafafa));
					ui.h_gradient({ mid, y, x2, y2 }, lucky_hex(0xfafafa), lucky_hex(0x888888));
				};
		if (!front)
		{
			ui.shadow({ x, y + c(18.0F), x + c(4.5F), y + c(30.0F) }, c(1.0F), c(1.5F), 0.6F);
			steel(x + c(1.7F), x + c(4.5F), y + c(18.0F), y + c(30.0F));
			return;
		}
		// seen from the front: it gets shorter towards us, then longer below
		float const foot(y + c(24.0F)), top(foot - (c(20.0F) * (1.0F - (1.6F * p))));
		steel(x + c(2.2F), x + c(4.0F), top, foot);
		ui.circle({ x + c(3.1F), foot }, c(1.4F), lucky_hex(0x9a9a9a));
		lucky_point const ball{ x + c(3.1F), y + c(4.0F) + (c(32.0F) * p) };
		float const r(c(3.6F) * (1.0F + (0.08F * p)));
		ui.glow({ ball.x, ball.y + c(0.8F) }, r * 1.35F, r * 1.35F, lucky_black(0.5F), 20);
		ui.disc(ball, r, { lucky_hex(0xffa596), lucky_hex(0xe01b1b), lucky_hex(0x6a0000), 0.45F }, { -0.3F, -0.4F }, 32, 1.0F);
	}

	reel m_reels[3];
	float m_spin_time = 0.0F, m_pull = 1.0F; // (seconds since the lever was pulled)
};


//-------------------------------------------------
//  the wheel turns one way, the ball the other
//  until it drops into the game's pocket
//-------------------------------------------------

class lucky_roulette : public lucky_machine
{
public:
	using lucky_machine::lucky_machine;

	virtual std::vector<lucky_rect> start_places() const override
	{
		lucky_point const o(center());
		float const r(b(9.5F));
		return { { o.x - r, o.y - r, o.x + r, o.y + r } };
	}

	virtual void reset() override
	{
		lucky_machine::reset();
		m_radius = m_bounce = 0.0F;
	}

	virtual void draw(lucky_canvas &canvas) const override
	{
		lucky_batch &ui(canvas.ui);
		lucky_point const o(center());
		float const bowl(b(50.0F)), wheel(b(37.5F));

		// the bowl in its gold ring
		ui.glow(o, bowl * 1.35F, bowl * 1.35F, lucky_hex(m_skin->glow, (std::max)(0.22F, m_skin->glow_alpha)), 48);
		ui.glow({ o.x, o.y + u(4.0F) }, bowl * 1.22F, bowl * 1.22F, lucky_black(0.8F), 48);
		static constexpr float WIDTHS[] = { 2.3F, 1.8F, 0.8F };
		for (int i = 0; 3 > i; ++i)
			ui.ring(o, bowl * 0.97F, bowl + u(WIDTHS[i]), lucky_hex(m_skin->frame[2 - i]), lucky_hex(m_skin->frame[2 - i]), 96);
		ui.ring(o, bowl + u(2.3F), bowl + u(2.3F) + 1.0F, lucky_hex(m_skin->frame[2]), lucky_hex(m_skin->frame[2], 0.0F), 96);
		ui.disc(o, bowl, { lucky_hex(m_skin->bowl[0]), lucky_hex(m_skin->bowl[1]), lucky_hex(m_skin->bowl[2]), 0.55F }, { -0.2F, -0.36F }, 96);

		// the track the ball runs on
		float const t0(wheel + b(0.6F)), t1(b(44.5F));
		ui.ring(o, t0, 0.5F * (t0 + t1), lucky_hex(m_skin->track[2]), lucky_hex(m_skin->track[1]), 96);
		ui.ring(o, 0.5F * (t0 + t1), t1, lucky_hex(m_skin->track[1]), lucky_hex(m_skin->track[0]), 96);
		ui.ring(o, t1 - b(0.4F), t1, lucky_black(0.0F), lucky_black(0.5F), 96);
		ui.ring(o, t1, t1 + b(1.6F), lucky_black(0.45F), lucky_black(0.0F), 96);
		for (int k = 0; 32 > k; ++k)
		{
			float const a(float(k) * LUCKY_TURN / 32.0F);
			add_bulb(ui, { o.x + (std::sin(a) * b(47.4F)), o.y - (std::cos(a) * b(47.4F)) }, b(1.9F), (m_running || m_won) ? LUCKY_LAMPS[k % 6] : 0, lamp_lit(k, 1.2F, 0.3F, 0.44F));
		}
		for (int k = 0; 8 > k; ++k)
		{
			float const a((float(k) + 0.5F) * LUCKY_TURN / 8.0F), s(std::sin(a)), co(std::cos(a)), r(b(40.4F)), h(b(2.3F)), w(b(1.3F));
			auto const p = [&] (float along, float across) { return lucky_point{ o.x + (s * (r + along)) + (co * across), o.y - (co * (r + along)) + (s * across) }; };
			ui.convex({ p(h, 0.0F), p(0.0F, w), p(-h, 0.0F), p(0.0F, -w) }, lucky_hex(0xfff2c0), lucky_hex(0x9a7628), 1.0F);
		}
		ui.ring(o, wheel - 1.0F, wheel + b(1.6F), lucky_black(0.7F), lucky_black(0.0F), 96);

		// the wheel, a thousand across
		int const count(this->count());
		float const step(LUCKY_TURN / float(count)), scale(wheel / 500.0F), turned(m_turned * LUCKY_TURN / 360.0F);
		canvas.place(o, turned, scale);
		add_wheel(ui, count);
		if (m_won)
		{
			float const flash(m_quiet ? 0.5F : lucky_pulse(m_time, 0.9F));
			lucky_color const gold(lucky_mix(lucky_hex(0xffd34a), lucky_hex(0xfff3b0), flash));
			ui.ring({ 0.0F, 0.0F }, 303.0F, 490.0F, gold, gold, (std::max)(2, 96 / count), (float(m_target) - 0.5F) * step, (float(m_target) + 0.5F) * step);
		}
		float const size((std::min)(100.0F, (std::max)(34.0F, (LUCKY_TURN * 365.0F / float(count)) - 12.0F)));
		for (int i = 0; games() > i; ++i)
		{
			canvas.place(o, turned + (float(i) * step), scale);
			if ((32 >= count) && (1 < games()))
				canvas.cover(i, { size * -0.375F, -368.0F - (0.5F * size), size * 0.375F, -368.0F + (0.5F * size) }, size * 0.06F, 1.0F, size * 0.75F * scale);
			// its number
			std::string const number(std::to_string(i + 1));
			float const high((32 < count) ? 26.0F : (20 < count) ? 31.0F : 37.0F), k(high / LUCKY_DIGIT);
			float width(0.0F);
			for (char const ch : number)
				width += canvas.digit(ch) * k;
			float x(width * -0.5F);
			lucky_color const color(lucky_hex((m_won && (i == m_target)) ? 0x3a1e08 : 0xf6e8c4));
			for (char const ch : number)
			{
				int const cell(LUCKY_CELL_DIGITS + (ch - '0'));
				float const wide(canvas.digit(ch)), left(float((cell % 8) * LUCKY_CELL) + 4.0F), top(float((cell / 8) * LUCKY_CELL) + 4.0F);
				float const u0(left / LUCKY_ATLAS_WIDTH), u1((left + wide) / LUCKY_ATLAS_WIDTH), v0(top / LUCKY_ATLAS_HEIGHT), v1((top + LUCKY_DIGIT) / LUCKY_ATLAS_HEIGHT);
				float const y(-462.0F - (0.5F * high));
				ui.add({ { x, y, u0, v0, color }, { x + (wide * k), y, u1, v0, color }, { x + (wide * k), y + high, u1, v1, color }, { x, y + high, u0, v1, color } });
				x += wide * k;
			}
		}
		canvas.straight();

		// the ball, the shine, the button
		{
			float const a((m_turned + m_ball) * LUCKY_TURN / 360.0F), path(b(32.2F + (m_radius * 9.4F) + m_bounce));
			lucky_point const p{ o.x + (std::sin(a) * path), o.y - (std::cos(a) * path) };
			ui.glow({ p.x, p.y + b(0.5F) }, b(2.7F), b(2.7F), lucky_black(0.75F), 16);
			ui.disc(p, b(1.8F), { lucky_hex(0xffffff), lucky_hex(0xe8e8e8), lucky_hex(0x9a9a9a), 0.4F }, { -0.3F, -0.4F }, 24, 1.0F);
		}
		ui.glow({ o.x - (bowl * 0.24F), o.y - (bowl * 0.50F) }, bowl * 0.60F, bowl * 0.38F, { 1.0F, 1.0F, 1.0F, 0.13F }, 32);
		float const start_r(b(8.5F) * (m_pressed ? 0.94F : 1.0F));
		ui.glow({ o.x, o.y + b(1.2F) }, start_r * 1.5F, start_r * 1.5F, lucky_black(0.7F), 28);
		ui.disc(o, start_r + b(1.5F), { lucky_hex(0x6e4810), lucky_hex(0x6e4810), lucky_hex(0x6e4810) }, { 0.0F, 0.0F }, 48, 1.0F);
		lucky_color const ring(lucky_mix(lucky_hex(0xe9c46a), lucky_hex(0xffe08a), m_quiet ? 0.0F : lucky_pulse(m_time, 1.4F)));
		ui.disc(o, start_r + b(1.0F), { ring, ring, ring }, { 0.0F, 0.0F }, 48, 1.0F);
		add_start_disc(ui, o, start_r);
		canvas.flush();

		std::string const start(m_running ? "\xe2\x80\xa6" : _("lucky", "Start"));
		canvas.text(start, { o.x, o.y + u(0.3F) }, 0, m_width * 0.037F, lucky_black(0.45F), u(20.0F));
		canvas.text(start, o, 0, m_width * 0.037F, { 1.0F, 1.0F, 1.0F, m_running ? 0.7F : 1.0F }, u(20.0F));
		std::string const shown(
				m_running ? std::string(_("lucky", "Turning\xe2\x80\xa6")) : m_won ? util::string_format(_("lucky", "No. %1$d \xc2\xb7 %2$s"), m_target + 1, m_names[m_target]) :
				std::string((2 > games()) ? _("lucky", "Too few games") : _("lucky", "Press Start to turn the wheel")));
		lucky_point const below{ o.x, m_rect.y2 - u(3.0F) };
		canvas.text(shown, { below.x, below.y + (std::max)(1.0F, u(0.3F)) }, 0, m_width * 0.036F, lucky_black(0.6F), u(92.0F));
		canvas.text(shown, below, 0, m_width * 0.036F, m_won ? LUCKY_WHITE : LUCKY_GOLD_TEXT, u(92.0F));
	}

private:
	static constexpr float IDLE_SPEED = 7.0F;

	// (the bowl's 88 hundredths across: sizes in hundredths of it)
	float b(float x) const { return u(x * 0.88F); }
	lucky_point center() const { return at(50.0F, 45.0F); }
	int count() const { return (std::max)(2, games()); }
	static float wrapped(float degrees) { return degrees - (std::floor(degrees / 360.0F) * 360.0F); }

	static void add_wheel(lucky_batch &wheel, int count)
	{
		constexpr lucky_color BRIGHT(lucky_hex(0xfff2c0)), GOLD(lucky_hex(0xd9b25a)), BROWN(lucky_hex(0x8a6420));
		constexpr lucky_point O{ 0.0F, 0.0F };
		wheel.ring(O, 0.0F, 498.0F, lucky_hex(0x1d120a), lucky_hex(0x1d120a), 72);
		int const pieces((std::max)(2, 96 / count));
		float const step(LUCKY_TURN / float(count));
		for (int i = 0; count > i; ++i)
		{
			lucky_color const c(lucky_hex(!i ? 0x0f7a3a : (i % 2) ? 0xb3141c : 0x161616));
			wheel.ring(O, 300.0F, 496.0F, lucky_lit(c, 0.82F), lucky_mix(c, LUCKY_WHITE, 0.05F), pieces, (float(i) - 0.5F) * step, (float(i) + 0.5F) * step);
		}
		for (int i = 0; count > i; ++i)
			wheel.spoke(O, (float(i) - 0.5F) * step, 300.0F, 496.0F, 4.0F, GOLD, BRIGHT);
		wheel.ring(O, 490.0F, 498.0F, GOLD, BROWN, 96);
		wheel.disc(O, 297.0F, { lucky_hex(0x8a5a2c), lucky_hex(0x4a2a10), lucky_hex(0x2a1608), 0.7F }, { -0.1F, -0.2F }, 72);
		wheel.ring(O, 286.0F, 297.0F, lucky_black(0.0F), lucky_black(0.5F), 72);
		wheel.ring(O, 297.0F, 303.0F, BRIGHT, BROWN, 96);
		for (int i = 0; 4 > i; ++i)
		{
			float const a(float(i) * LUCKY_TURN / 4.0F);
			wheel.spoke(O, a, 0.0F, 190.0F, 24.0F, GOLD, BRIGHT);
			wheel.spoke(O, a, 0.0F, 190.0F, 6.0F, BRIGHT, { 1.0F, 1.0F, 1.0F, 0.8F });
			wheel.disc({ std::sin(a) * 196.0F, std::cos(a) * -196.0F }, 24.0F, { BRIGHT, GOLD, BROWN, 0.5F }, { -0.3F, -0.35F }, 20);
		}
		wheel.disc(O, 62.0F, { BRIGHT, GOLD, BROWN, 0.5F }, { -0.3F, -0.35F }, 32);
	}

	virtual void on_spin() override
	{
		float const step(360.0F / float(count()));
		m_spin_time = 0.0F;
		m_seconds = 6.2F + (lucky_random() * 0.9F);
		m_from = m_turned;
		m_turn = (360.0F * 1.6F) + (lucky_random() * 120.0F);
		m_ball_from = wrapped(m_ball);
		// against the wheel, five or six times round and on to the pocket (not quite its middle)
		float const want((float(m_target) * step) + ((lucky_random() - 0.5F) * step * 0.5F));
		m_roll = -((360.0F * float(5 + lucky_random(2))) + wrapped(m_ball_from - want));
	}

	virtual bool step(float dt, bool idles) override
	{
		if (!m_running)
		{
			if (idles)
				m_turned = wrapped(m_turned + (IDLE_SPEED * dt));
			return false;
		}
		m_spin_time += dt;
		float const p((std::min)(1.0F, m_spin_time / m_seconds));
		m_turned = m_from + (m_turn * (1.0F - std::pow(1.0F - p, 3.0F))) + (IDLE_SPEED * m_spin_time);
		m_ball = m_ball_from + (m_roll * (1.0F - std::pow(1.0F - p, 2.2F)));
		if (0.55F > p)
		{
			// (up onto the track first)
			m_radius = (std::min)(1.0F, (std::max)(m_radius, 0.0F) + (dt * 5.0F));
			m_bounce = 0.0F;
		}
		else if (0.78F > p)
		{
			float const q((p - 0.55F) / 0.23F);
			m_radius = 1.0F - (q * q);
			m_bounce = std::sin(q * LUCKY_TURN * 1.5F) * 0.9F * (1.0F - q);
		}
		else
		{
			float const q((p - 0.78F) / 0.22F);
			m_radius = 0.0F;
			m_bounce = std::abs(std::sin(q * LUCKY_TURN * 2.0F)) * 1.1F * (1.0F - q) * (1.0F - q);
		}
		if (1.0F > p)
			return false;
		m_turned = wrapped(m_turned);
		m_ball = wrapped(m_ball);
		m_radius = m_bounce = 0.0F;
		return true;
	}

	// degrees, clockwise from the top; the ball's from the wheel
	float m_turned = 0.0F, m_ball = 0.0F;
	float m_radius = 0.0F, m_bounce = 0.0F; // of the ball's path: 1 out on the track, 0 in a pocket
	float m_spin_time = 0.0F, m_seconds = 0.0F, m_from = 0.0F, m_turn = 0.0F, m_ball_from = 0.0F, m_roll = 0.0F;
};

std::unique_ptr<lucky_machine> lucky_machine::make(int style, std::vector<std::string> const &names)
{
	std::unique_ptr<lucky_machine> result;
	if (1 == style)
		result = std::make_unique<lucky_reels>(names);
	else if (2 == style)
		result = std::make_unique<lucky_roulette>(names);
	else
		result = std::make_unique<lucky_fruit>(names);
	result->reset();
	return result;
}

} // anonymous namespace
