// license:GPL-3.0+
// copyright-holders:Robert Broglia, contributors of the Chinese version
/***************************************************************************

    ui/luckydraw.ipp

    The page of the machines that pick a game, see lucky.ipp: the machine,
    what it picked, and which games it picks from.

    Part of selmenu.cpp.

***************************************************************************/

class menu_select_launch::lucky_draw : public menu
{
public:
	lucky_draw(mame_ui_manager &mui, render_target &target, menu_select_launch &list) :
		menu(mui, target),
		m_list(list)
	{
		set_process_flags(PROCESS_CUSTOM_NAV | PROCESS_LR_ALWAYS);

		// all in one number: from its lowest bits on the machine (2), its colours (3), which games (1), which of them (2), how many (3)
		unsigned value(ui().options().int_value(OPTION_LUCKY_DRAW));
		auto const take = [&value] (unsigned bits, std::size_t count) { unsigned const n(value & ((1U << bits) - 1)); value >>= bits; return int((count > n) ? n : 0); };
		m_style = take(2, std::size(STYLES));
		m_skin = take(3, std::size(LUCKY_SKINS));
		m_range = take(1, 2);
		m_mode = take(2, std::size(MODES));
		m_count = take(3, std::size(COUNTS));
		make_machine();
		fill();
		m_list.m_t.covered = true;
		preview::stop();
	}

	virtual ~lucky_draw() { m_list.m_t.covered = false; }

private:
	struct style { char const *name, *title, *about, *hint; };
	struct hit { lucky_rect place; bool scrolls; std::function<void ()> act; };
	enum { LEFT = -1, MIDDLE = 0, RIGHT = 1 };

	static constexpr style STYLES[] = {
			{ N_p("lucky", "Fruit Machine"), N_p("lucky", "Lucky Draw"), N_p("lucky", "What to play today? Leave it to fate"), N_p("lucky", "Press the red button in the middle") },
			{ N_p("lucky", "777 Reels"), N_p("lucky", "777 Reels"), N_p("lucky", "Three of a kind win, and that is what you play"), N_p("lucky", "Pull the lever on the right, or press the button") },
			{ N_p("lucky", "Roulette"), N_p("lucky", "Roulette"), N_p("lucky", "Play the game whose pocket the ball falls into"), N_p("lucky", "Press the button in the middle of the wheel") } };
	static constexpr char const *RANGES[] = { N_p("lucky", "What Is Listed"), N_p("lucky", "All Games") };
	static constexpr char const *MODES[] = { N_p("lucky", "Any"), N_p("lucky", "Never Played"), N_p("lucky", "Played"), N_p("lucky", "Favorites") };
	static constexpr int COUNTS[] = { 8, 12, 16, 20, 24, 32, 40, 48 };
	static constexpr lucky_color CREAM = lucky_hex(0xf4ead6), SAND = lucky_hex(0xe8d8b4), GOLD = lucky_hex(0xe9c46a), DARK = lucky_hex(0x2a1404);
	static constexpr float SMALL = 19.0F, BOLD = 24.0F, TITLE = 29.0F; // text, in 1/540 of the short side of the display

	virtual void populate() override { item_append("", 0, reinterpret_cast<void *>(uintptr_t(1))); }

	virtual void menu_dismissed() override
	{
		ui().options().set_value(OPTION_LUCKY_DRAW, m_style | (m_skin << 2) | (m_range << 5) | (m_mode << 6) | (m_count << 8), OPTION_PRIORITY_CMDLINE);
		ui().save_ui_options();
	}

	void make_machine()
	{
		m_machine = lucky_machine::make(m_style, m_names);
		m_machine->set_skin(LUCKY_SKINS[m_skin]);
		m_machine->set_rounds(m_rounds);
		m_result = -1;
	}

	// other games, any of those that are let in
	void fill()
	{
		std::vector<std::pair<game_driver const *, std::string> > from;
		if (m_range)
		{
			from = m_list.playable_systems();
		}
		else
		{
			for (int i = 0; m_list.m_available_items > i; ++i)
			{
				if (game_driver const *const driver = m_list.item_driver(i))
					from.emplace_back(driver, m_list.item(i).text());
			}
		}
		if (m_mode)
		{
			std::string const played(std::string(",") + ui().options().recent_systems() + ',');
			favorite_manager &favorites(mame_machine_manager::instance()->favorite());
			from.erase(
					std::remove_if(
						from.begin(), from.end(),
						[this, &played, &favorites] (auto const &game)
						{
							bool const known(played.find(',' + std::string(game.first->name) + ',') != std::string::npos);
							return (1 == m_mode) ? known : (2 == m_mode) ? !known : !favorites.is_favorite_system(*game.first);
						}),
					from.end());
		}
		int const count((std::min)(COUNTS[m_count], int(from.size())));
		m_games.clear();
		m_names.clear();
		for (int i = 0; count > i; ++i)
		{
			std::swap(from[i], from[i + lucky_random(int(from.size()) - i)]);
			m_games.emplace_back(from[i].first);
			m_names.emplace_back(tall_short_name(from[i].second));
		}
		m_result = -1;
		m_machine->reset();
	}

	void spin()
	{
		if (m_machine->is_running() || (2 > m_games.size()))
			return;
		m_result = -1;
		m_scroll_to = 0.0F; // (back up to the machine)
		m_machine->set_rounds(++m_rounds);
		m_machine->spin(lucky_random(int(m_games.size())));
	}

	int listed() const
	{
		for (int i = 0; (0 <= m_result) && (m_list.m_available_items > i); ++i)
		{
			if (m_list.item_driver(i) == m_games[m_result])
				return i;
		}
		return -1;
	}

	void play()
	{
		if (0 > m_result)
			return;
		int const index(listed());
		if (0 <= index)
		{
			m_list.set_focus(focused_menu::MAIN);
			m_list.set_selected_index(index);
			m_list.m_t.pending_key = IPT_UI_SELECT;
		}
		else
		{
			m_list.start_unlisted(*m_games[m_result]);
		}
		stack_pop();
	}

	// it runs in the list
	void preview()
	{
		int const index(listed());
		if (0 > index)
			return;
		m_list.set_focus(focused_menu::MAIN);
		m_list.set_selected_index(index);
		if (!m_list.show_right_panel())
			m_list.m_panels_status ^= HIDE_RIGHT_PANEL;
		stack_pop();
	}

	void choose(int lucky_draw::*option, int value)
	{
		if (m_machine->is_running() || (this->*option == value))
			return;
		this->*option = value;
		if (&lucky_draw::m_style == option)
			make_machine();
		else if (&lucky_draw::m_skin == option)
			m_machine->set_skin(LUCKY_SKINS[value]);
		else
			fill();
	}

	virtual bool handle(event const *ev) override
	{
		if (!ev)
			return true;
		auto const next = [] (int now, int by, std::size_t count) { return (now + by + int(count)) % int(count); };
		switch (ev->iptkey)
		{
		case IPT_UI_SELECT:
			if (0 <= m_result)
				play();
			else
				spin();
			break;
		case IPT_UI_FAVORITES:
			if (0 <= m_result)
				spin();
			else if (!m_machine->is_running())
				fill();
			break;
		case IPT_UI_LEFT: choose(&lucky_draw::m_mode, next(m_mode, -1, std::size(MODES))); break;
		case IPT_UI_RIGHT: choose(&lucky_draw::m_mode, next(m_mode, 1, std::size(MODES))); break;
		case IPT_UI_UP: choose(&lucky_draw::m_range, m_range ^ 1); break;
		case IPT_UI_DOWN: choose(&lucky_draw::m_count, next(m_count, 1, std::size(COUNTS))); break;
		case IPT_UI_PAGE_UP:
		case IPT_UI_PREV_GROUP: choose(&lucky_draw::m_style, next(m_style, -1, std::size(STYLES))); break;
		case IPT_UI_PAGE_DOWN:
		case IPT_UI_NEXT_GROUP: choose(&lucky_draw::m_style, next(m_style, 1, std::size(STYLES))); break;
		default: break;
		}
		return true;
	}

	virtual std::tuple<int, bool, bool> custom_pointer_updated(bool changed, ui_event const &uievt) override
	{
		if (ui_event::type::POINTER_ABORT == uievt.event_type)
		{
			m_held = false;
			return std::make_tuple(IPT_INVALID, false, false);
		}
		auto const [at_x, at_y] = pointer_location();
		float const x(at_x * float(target_size().first)), y(at_y * float(target_size().second));
		if (!m_held)
		{
			if (!(uievt.pointer_pressed & 0x01) || (uievt.pointer_buttons & ~u32(0x01)))
				return std::make_tuple(IPT_INVALID, false, false);
			m_held = true;
			m_dragged = false;
			m_down_x = x;
			m_down_y = m_drag_y = y;
			m_scroll_speed = 0.0F;
			m_scroll_to = -1.0F;
			return std::make_tuple(IPT_INVALID, true, true);
		}
		if (!m_dragged && (std::abs(y - m_down_y) > px(12.0F)))
			m_dragged = true;
		if (m_dragged)
		{
			m_scroll = std::clamp(m_scroll - (y - m_drag_y), 0.0F, m_scroll_most);
			m_scroll_speed = (0.7F * m_scroll_speed) + (0.3F * (m_drag_y - y) * 60.0F);
			m_drag_y = y;
		}
		if (uievt.pointer_buttons & 0x01)
			return std::make_tuple(IPT_INVALID, true, true);
		m_held = false;
		if (!m_dragged)
		{
			for (hit const &h : m_hits)
			{
				if (is_hit(h, x, y) && is_hit(h, m_down_x, m_down_y))
				{
					std::function<void ()> const act(h.act);
					act();
					break;
				}
			}
		}
		return std::make_tuple(IPT_INVALID, false, true);
	}

	bool is_hit(hit const &h, float x, float y) const
	{
		if (!h.scrolls)
			return h.place.contains(x, y);
		return (y >= m_scroll_top) && h.place.contains(x, y + m_scroll);
	}
	bool is_held(lucky_rect const &place, bool scrolls) const { return m_held && !m_dragged && is_hit(hit{ place, scrolls, nullptr }, m_down_x, m_down_y); }

	float px(float units) const { return units * m_unit; }
	float text_width(std::string_view text, float size) { return ui().get_string_width(target(), text, line_of(size)) * float(target_size().first); }
	// a line is higher than its text is said to be
	float line_of(float size) const { return size * 1.22F / float(target_size().second); }

	virtual void draw(uint32_t flags) override
	{
		auto const [target_width, target_height] = target_size();
		float const width(target_width), height(target_height);
		m_unit = (std::max)(0.5F, (std::min)(width, height) / 540.0F);
		if (!m_atlas)
			m_atlas = m_list.make_tall_texture(&lucky_render_atlas, ui().get_font());

		// time
		auto const now(std::chrono::steady_clock::now());
		float const dt(std::clamp(std::chrono::duration<float>(now - m_drawn).count(), 0.0F, 0.1F));
		m_drawn = now;
		int const motion(ui().options().ui_motion());
		if (m_machine->update(dt, 1 < motion))
		{
			m_result = m_machine->picked();
			m_stopped = now;
			if (motion)
				m_stage.burst();
			m_scroll_wait = 0.7F;
		}
		m_stage.set_size(width, height, m_unit);
		m_stage.update(dt, m_machine->is_running(), motion);

		++m_list.m_t.frame;
		m_list.m_t.old_textures.clear();
		m_list.tall_take_covers();

		lucky_canvas canvas(width, height);
		canvas.flush = [this, &canvas] () { canvas.ui.draw(container(), m_atlas.get(), LUCKY_ATLAS_WIDTH, LUCKY_ATLAS_HEIGHT); };
		canvas.digit = [this] (char32_t ch) { return ui().get_font()->char_width(LUCKY_DIGIT, 1.0F, ch); };
		canvas.text =
				[this, &canvas, width, height] (std::string_view text, lucky_point o, int align, float size, lucky_color color, float most)
				{
					float const y(o.y + canvas.offset), high(line_of(size) * height);
					if (((y - (0.5F * high)) < canvas.top) || ((y - (0.5F * high)) > height))
						return;
					float const x(o.x - ((LEFT == align) ? 0.0F : (MIDDLE == align) ? (0.5F * most) : most));
					m_list.tall_text(
							text, x / width, (y - (0.5F * high)) / height, most / width,
							(LEFT == align) ? text_layout::text_justify::LEFT : (MIDDLE == align) ? text_layout::text_justify::CENTER : text_layout::text_justify::RIGHT,
							lucky_rgb(color), line_of(size));
				};
		canvas.cover =
				[this, &canvas, width, height] (int game, lucky_rect const &place, float radius, float light, float size)
				{
					canvas.flush();
					tall_box &box(cover_of(game));
					float const wide(std::round(size) + (2 * TALL_RIM)), high(std::round(size * 4.0F / 3.0F) + (2 * TALL_RIM));
					lucky_batch picture(width, height);
					picture.copy_place(canvas.ui);
					// (without the fold at its left)
					picture.picture(place, radius, 0.75F, (TALL_RIM + (0.03F * size)) / wide, (TALL_RIM + (0.01F * size)) / high, (wide - TALL_RIM - (0.01F * size)) / wide, (high - TALL_RIM - (0.03F * size)) / high, { light, light, light, 1.0F });
					m_cover_wide = int(wide);
					m_cover_high = int(high);
					if (render_texture *const front = m_list.tall_front(box, m_games[game], m_cover_wide, m_cover_high, 8))
					{
						picture.draw(container(), front, wide, high);
					}
					else
					{
						rgb_t const plain(tall_mix(tall_poster_colors(box.hash).from, tall_poster_colors(box.hash).to, 0.45F));
						canvas.ui.round(place, { light * float(plain.r()) / 255.0F, light * float(plain.g()) / 255.0F, light * float(plain.b()) / 255.0F, 1.0F }, radius);
						canvas.flush();
					}
				};

		// where everything is
		m_wide = width > height;
		m_hits.clear();
		float const bar(px(m_wide ? 62.0F : 78.0F)), edge(px(m_wide ? 18.0F : 16.0F));
		m_scroll_top = bar;
		lucky_rect place;
		float x, x2, y;
		if (m_wide)
		{
			float const area(height - bar), w(std::round((std::min)(area * 0.90F, width * 0.45F))), gap(px(38.0F));
			float const side((std::min)(px(440.0F), width - w - gap - (edge * 3.0F) - px(16.0F)));
			float const left(std::round((std::max)(edge + px(12.0F), 0.5F * (width - w - gap - side)))), top(std::round(bar + (0.5F * (area - w)) - px(4.0F)));
			place = { left, top, left + w, top + w };
			x = place.x2 + gap;
			x2 = x + side;
			y = bar + px(4.0F);
		}
		else
		{
			float const w(std::round((std::min)(width * 0.84F, (height - bar) * 0.56F))), left(std::round(0.5F * (width - w))), top(std::round(bar + px(26.0F)));
			place = { left, top, left + w, top + w };
			x = edge;
			x2 = width - edge;
			y = place.y2 + px(30.0F);
		}
		m_machine->place(place);

		// scrolling
		if (0.0F < m_scroll_wait)
		{
			m_scroll_wait -= dt;
			if (0.0F >= m_scroll_wait)
				m_scroll_to = m_wide ? 0.0F : (std::max)(0.0F, m_result_bottom + px(16.0F) - height);
		}
		if (0.0F <= m_scroll_to)
		{
			m_scroll += (m_scroll_to - m_scroll) * (std::min)(1.0F, dt * 9.0F);
			if (1.0F > std::abs(m_scroll_to - m_scroll))
				m_scroll_to = -1.0F;
		}
		else if (!m_held && (0.0F != m_scroll_speed))
		{
			m_scroll += m_scroll_speed * dt;
			m_scroll_speed *= std::exp(-4.0F * dt);
			if (px(20.0F) > std::abs(m_scroll_speed))
				m_scroll_speed = 0.0F;
		}
		m_scroll = std::clamp(m_scroll, 0.0F, m_scroll_most);
		float const machine_offset(m_wide ? 0.0F : -m_scroll);

		// the show behind it all
		lucky_point const middle(place.center());
		m_stage.add_back(canvas.ui, LUCKY_SKINS[m_skin], { middle.x, middle.y + machine_offset });
		draw_bar(canvas, width, bar);
		canvas.top = m_scroll ? bar : -1e9F;
		canvas.offset = machine_offset;
		canvas.straight();
		canvas.no_clip();
		{
			bool held(false);
			for (lucky_rect const &start : m_machine->start_places())
			{
				held = held || is_held(start, !m_wide);
				m_hits.emplace_back(hit{ start, !m_wide, [this] () { spin(); } });
			}
			m_machine->set_pressed(held);
		}
		m_machine->draw(canvas);
		canvas.flush();

		canvas.offset = -m_scroll;
		canvas.top = m_scroll ? bar : -1e9F;
		canvas.straight();
		canvas.no_clip();
		m_result_bottom = draw_result(canvas, x, x2, y);
		float const bottom(draw_options(canvas, x, x2, m_result_bottom + px(14.0F)));
		m_scroll_most = (std::max)(0.0F, bottom + px(24.0F) - height);
		canvas.flush();

		canvas.offset = 0.0F;
		canvas.top = -1e9F;
		canvas.straight();
		canvas.no_clip();
		m_stage.add_shower(canvas.ui);
		canvas.flush();

		// those that come later, before they are seen
		for (std::size_t i = 0; m_cover_wide && (m_games.size() > i); ++i)
			m_list.tall_front(cover_of(int(i)), m_games[i], m_cover_wide, m_cover_high, 8);
		m_list.tall_send_jobs();
	}

	tall_box &cover_of(int game)
	{
		return m_list.tall_cover_of(m_games[game], m_names[game], m_games[game]->year);
	}

	void icon(unsigned bitmap, lucky_point o, float size, lucky_color color)
	{
		m_list.tall_icon(bitmap, o.x / float(target_size().first), o.y / float(target_size().second), size / float(target_size().second), lucky_rgb(color));
	}

	// a dice, what it's called, the three machines (where there's room), close
	void draw_bar(lucky_canvas &canvas, float width, float high)
	{
		style const &shown(STYLES[m_style]);
		float const cy(0.5F * high), button(px(52.0F)), dice(px(m_wide ? 30.0F : 36.0F));
		float x(px(20.0F) + dice + px(14.0F)), x2(width - px(10.0F));
		lucky_rect const close{ x2 - button, cy - (0.5F * button), x2, cy + (0.5F * button) };
		if (is_held(close, false))
			canvas.ui.circle(close.center(), 0.5F * button, lucky_alpha(CREAM, 0.15F));
		m_hits.emplace_back(hit{ close, false, [this] () { stack_pop(); } });
		x2 -= button + px(14.0F);
		std::vector<std::pair<std::string_view, lucky_rect> > names;
		if (m_wide)
		{
			// the machines, one after the other in a groove
			float const groove_height(px(38.0F)), pad(px(4.0F));
			float w(pad * 2.0F), widths[std::size(STYLES)];
			for (std::size_t i = 0; std::size(STYLES) > i; ++i)
				w += widths[i] = text_width(_("lucky", STYLES[i].name), px(SMALL)) + px(30.0F);
			lucky_rect const groove{ x2 - w, cy - (0.5F * groove_height), x2, cy + (0.5F * groove_height) };
			canvas.ui.round(groove, lucky_black(0.35F), 0.5F * groove_height);
			canvas.ui.hairline(groove, lucky_hex(0xf2d58a, 0.25F), 0.5F * groove_height);
			float at(groove.x + pad);
			for (int i = 0; int(std::size(STYLES)) > i; ++i)
			{
				lucky_rect const t{ at, groove.y + pad, at + widths[i], groove.y2 - pad };
				if (m_style == i)
				{
					canvas.ui.aura(t, 0.5F * t.height(), px(9.0F), lucky_hex(0xffbe3c, 0.35F));
					canvas.ui.round_gradient(t, lucky_hex(0xffe08a), lucky_hex(0xe0a630), 0.5F * t.height());
				}
				names.emplace_back(_("lucky", STYLES[i].name), t);
				m_hits.emplace_back(hit{ { t.x, 0.0F, t.x2, high }, false, [this, i] () { choose(&lucky_draw::m_style, i); } });
				at += widths[i];
			}
			x2 = groove.x - px(8.0F);
		}
		canvas.flush();
		icon(TOOLBAR_BITMAP_DICE, { px(20.0F) + (0.5F * dice), cy }, dice, lucky_hex(0xf1c40f));
		icon(TOOLBAR_BITMAP_CLOSE, close.center(), px(29.0F), CREAM);
		for (std::size_t i = 0; names.size() > i; ++i)
			canvas.text(names[i].first, names[i].second.center(), MIDDLE, px(SMALL), (m_style == int(i)) ? DARK : SAND, names[i].second.width() + px(8.0F));
		if (m_wide)
		{
			canvas.text(_("lucky", shown.title), { x, cy }, LEFT, px(TITLE), CREAM, x2 - x);
		}
		else
		{
			canvas.text(_("lucky", shown.title), { x, cy - px(13.0F) }, LEFT, px(TITLE), CREAM, x2 - x);
			canvas.text(_("lucky", shown.about), { x, cy + px(17.0F) }, LEFT, px(SMALL), lucky_faded(CREAM, 0.65F), x2 - x);
		}
	}

	void add_panel(lucky_batch &ui, lucky_rect const &r, bool strong)
	{
		ui.round_gradient(r, { 1.0F, 0.93F, 0.82F, strong ? 0.15F : 0.10F }, { 1.0F, 0.93F, 0.82F, strong ? 0.07F : 0.05F }, px(16.0F));
		ui.hairline(r, lucky_hex(0xc9a25a, 0.45F), px(16.0F));
	}

	// the game it stopped at and what to do about it; before that how it's played
	float draw_result(lucky_canvas &canvas, float x, float x2, float y)
	{
		float const top(y), pad(px(m_wide ? 14.0F : 18.0F)), mid(0.5F * (x + x2)), small(px(SMALL) * 1.22F);
		if (0 > m_result)
		{
			std::string_view const hint(
					(2 > m_games.size()) ? _("lucky", "Too few games like that, try other ones") :
					m_machine->is_running() ? _("lucky", "Turning, good luck!") : _("lucky", STYLES[m_style].hint));
			y += small + (2.0F * pad);
			add_panel(canvas.ui, { x, top, x2, y }, false);
			canvas.flush();
			canvas.text(hint, { mid, 0.5F * (top + y) }, MIDDLE, px(SMALL), lucky_faded(CREAM, 0.85F), x2 - x - px(12.0F));
			return y;
		}

		game_driver const &driver(*m_games[m_result]);
		float const cover_height(m_wide ? (std::min)(px(170.0F), float(target_size().second) * 0.32F) : px(190.0F)), cover_width(cover_height * 0.75F);
		float const button_height(px(50.0F)), picture(px(22.0F)), gap(px(9.0F));
		struct button { unsigned icon; std::string_view label; bool main; std::function<void ()> act; float width; };
		std::vector<button> buttons;
		buttons.emplace_back(button{ TOOLBAR_BITMAP_PLAY, _("lucky", "Start Game"), true, [this] () { play(); }, 0.0F });
		if (0 <= listed())
			buttons.emplace_back(button{ TOOLBAR_BITMAP_MONITOR, _("lucky", "Preview"), false, [this] () { preview(); }, 0.0F });
		buttons.emplace_back(button{ TOOLBAR_BITMAP_REFRESH, _("lucky", "Once More"), false, [this] () { spin(); }, 0.0F });
		float total(-gap);
		for (button &b : buttons)
		{
			b.width = text_width(b.label, px(SMALL)) + picture + px(b.main ? 44.0F : 32.0F);
			total += b.width + gap;
		}

		float const heading(y + pad + (0.5F * small)), cover_top(y + pad + small + px(8.0F)), name(cover_top + cover_height + px(12.0F) + (0.61F * px(BOLD))), about(name + (0.61F * px(BOLD)) + px(4.0F) + (0.5F * small));
		float const buttons_top(about + (0.5F * small) + px(14.0F));
		y = buttons_top + button_height + pad;
		add_panel(canvas.ui, { x, top, x2, y }, true);

		// comes in growing
		float t(ui().options().ui_motion() ? std::clamp(std::chrono::duration<float>(m_drawn - m_stopped).count() / 0.4F, 0.0F, 1.0F) : 1.0F);
		t = 1.0F - ((1.0F - t) * (1.0F - t) * (1.0F - t));
		float const less(0.5F * cover_width * (1.0F - t) * 0.35F);
		lucky_rect const cover{ mid - (0.5F * cover_width) + less, cover_top + (less * 4.0F / 3.0F), mid + (0.5F * cover_width) - less, cover_top + cover_height - (less * 4.0F / 3.0F) };
		canvas.ui.aura(cover, px(9.0F), px(26.0F), lucky_hex(0xffc83c, 0.30F * t));
		canvas.ui.shadow(cover, px(9.0F), px(16.0F), 0.6F * t);
		canvas.cover(m_result, cover, px(9.0F), 1.0F, cover_width);

		float bx(mid - (0.5F * total));
		std::vector<std::pair<button const *, lucky_rect> > places;
		for (button const &b : buttons)
		{
			lucky_rect const r{ bx, buttons_top, bx + b.width, buttons_top + button_height };
			if (b.main)
			{
				canvas.ui.shadow(r, px(9.0F), px(8.0F), 0.4F);
				canvas.ui.round_gradient(r, lucky_hex(0xe8503e), lucky_hex(0xb8281c), px(9.0F));
			}
			else
			{
				canvas.ui.hairline(r, lucky_hex(0xf2d58a, 0.8F), px(9.0F));
			}
			if (is_held(r, true))
				canvas.ui.round(r, lucky_alpha(CREAM, 0.15F), px(9.0F));
			places.emplace_back(&b, r);
			m_hits.emplace_back(hit{ r, true, b.act });
			bx += b.width + gap;
		}
		canvas.flush();
		for (auto const &[b, r] : places)
		{
			lucky_color const color(b->main ? LUCKY_WHITE : lucky_hex(0xf2d58a));
			float const inner(picture + px(9.0F) + text_width(b->label, px(SMALL))), left(r.center().x - (0.5F * inner));
			if ((r.y + canvas.offset) >= canvas.top)
				icon(b->icon, { left + (0.5F * picture), r.center().y + canvas.offset }, picture, color);
			canvas.text(b->label, { left + picture + px(9.0F), r.center().y }, LEFT, px(SMALL), color, b->width);
		}
		canvas.text(_("lucky", "Fate's Choice"), { mid, heading }, MIDDLE, px(SMALL), GOLD, x2 - x);
		canvas.text(m_names[m_result], { mid, name }, MIDDLE, px(BOLD), CREAM, x2 - x - (2.0F * pad));
		std::string facts(driver.year);
		facts.append(" \xc2\xb7 ").append(driver.manufacturer);
		if ((std::string(",") + ui().options().recent_systems() + ',').find(',' + std::string(driver.name) + ',') == std::string::npos)
			facts.append(" \xc2\xb7 ").append(_("lucky", "never played"));
		canvas.text(facts, { mid, about }, MIDDLE, px(SMALL), lucky_faded(CREAM, 0.7F), x2 - x - (2.0F * pad));
		return y;
	}

	// which games, how many of them, and what the machine looks like
	float draw_options(lucky_canvas &canvas, float x, float x2, float y)
	{
		struct chip { std::string text; bool on; std::function<void ()> act; u32 const *swatch; lucky_rect place; };
		struct row { std::string_view label; std::vector<chip> chips; float y; };
		std::vector<row> rows;
		auto const add =
				[this, &rows] (char const *label, int lucky_draw::*option, std::vector<std::string> &&names)
				{
					row &r(rows.emplace_back());
					r.label = _("lucky", label);
					for (int i = 0; int(names.size()) > i; ++i)
						r.chips.emplace_back(chip{ std::move(names[i]), this->*option == i, [this, option, i] () { choose(option, i); }, (&lucky_draw::m_skin == option) ? LUCKY_SKINS[i].swatch : nullptr, { } });
				};
		std::vector<std::string> names;
		if (!m_wide)
		{
			for (style const &s : STYLES)
				names.emplace_back(_("lucky", s.name));
			add(N_p("lucky", "Machine"), &lucky_draw::m_style, std::move(names));
		}
		names.clear();
		for (char const *const name : RANGES)
			names.emplace_back(_("lucky", name));
		add(N_p("lucky", "From"), &lucky_draw::m_range, std::move(names));
		names.clear();
		for (int const count : COUNTS)
			names.emplace_back(std::to_string(count));
		add(N_p("lucky", "How Many"), &lucky_draw::m_count, std::move(names));
		names.clear();
		for (char const *const name : MODES)
			names.emplace_back(_("lucky", name));
		add(N_p("lucky", "Only"), &lucky_draw::m_mode, std::move(names));
		names.clear();
		for (lucky_skin const &skin : LUCKY_SKINS)
			names.emplace_back(_("lucky", skin.name));
		add(N_p("lucky", "Colors"), &lucky_draw::m_skin, std::move(names));

		float const top(y), pad(px(16.0F)), high((px(SMALL) * 1.22F) + px(13.0F)), swatch(px(15.0F));
		float label_width(0.0F);
		for (row const &r : rows)
			label_width = (std::max)(label_width, text_width(r.label, px(SMALL)) + px(16.0F));
		y += pad;
		for (row &r : rows)
		{
			r.y = y;
			float cx(x + pad + label_width);
			for (chip &c : r.chips)
			{
				float const w((std::max)(text_width(c.text, px(SMALL)) + px((6 < r.chips.size()) ? 22.0F : 28.0F), high) + (c.swatch ? (swatch + px(3.0F)) : 0.0F));
				if ((cx > (x + pad + label_width)) && ((cx + w) > (x2 - pad)))
				{
					cx = x + pad + label_width;
					y += high + px(7.0F);
				}
				c.place = { cx, y, cx + w, y + high };
				cx += w + px(8.0F);
			}
			y += high + px(9.0F);
		}
		std::string_view const others(_("lucky", "Other Games"));
		lucky_rect const reroll{ x + pad, y, x + pad + text_width(others, px(SMALL)) + px(56.0F), y + high + px(6.0F) };
		y = reroll.y2 + pad - px(4.0F);
		add_panel(canvas.ui, { x, top, x2, y }, false);

		float const ready(m_machine->is_running() ? 0.45F : 1.0F); // (not now)
		for (row const &r : rows)
		{
			for (chip const &c : r.chips)
			{
				float const radius(0.5F * c.place.height());
				if (c.on)
					canvas.ui.round_gradient(c.place, lucky_hex(0xf2c95a), lucky_hex(0xc08f22), radius);
				else
					canvas.ui.hairline(c.place, lucky_hex(0xf2d58a, 0.32F * ready), radius);
				lucky_rect touch(c.place);
				touch.y -= px(4.0F);
				touch.y2 += px(4.0F);
				if (is_held(touch, true))
					canvas.ui.round(c.place, lucky_alpha(CREAM, 0.15F), radius);
				if (c.swatch)
				{
					lucky_point const o{ c.place.x + px(9.0F) + (0.5F * swatch), c.place.center().y };
					canvas.ui.circle(o, (0.5F * swatch) + 1.0F, { 1.0F, 1.0F, 1.0F, 0.7F });
					canvas.ui.round_gradient({ o.x - (0.5F * swatch), o.y - (0.5F * swatch), o.x + (0.5F * swatch), o.y + (0.5F * swatch) }, lucky_hex(c.swatch[0]), lucky_hex(c.swatch[1]), 0.5F * swatch);
				}
				m_hits.emplace_back(hit{ touch, true, c.act });
			}
		}
		if (is_held(reroll, true))
			canvas.ui.round(reroll, lucky_alpha(CREAM, 0.15F), 0.5F * reroll.height());
		m_hits.emplace_back(hit{ reroll, true, [this] () { if (!m_machine->is_running()) fill(); } });
		canvas.flush();

		for (row const &r : rows)
		{
			canvas.text(r.label, { x + pad, r.y + (0.5F * high) }, LEFT, px(SMALL), lucky_faded(CREAM, 0.7F), label_width);
			for (chip const &c : r.chips)
			{
				float const left(c.swatch ? (swatch + px(5.0F)) : 0.0F);
				canvas.text(c.text, { c.place.center().x + (0.5F * left), c.place.center().y }, MIDDLE, px(SMALL), c.on ? DARK : lucky_faded(SAND, ready), c.place.width() + px(8.0F));
			}
		}
		if ((reroll.y + canvas.offset) >= canvas.top)
			icon(TOOLBAR_BITMAP_SHUFFLE, { reroll.x + px(17.5F), reroll.center().y + canvas.offset }, px(23.0F), lucky_faded(GOLD, ready));
		canvas.text(others, { reroll.x + px(38.0F), reroll.center().y }, LEFT, px(SMALL), lucky_faded(GOLD, ready), reroll.width());
		return y;
	}

	menu_select_launch &m_list;
	std::vector<game_driver const *> m_games;
	int m_cover_wide = 0, m_cover_high = 0;
	std::vector<std::string> m_names;
	std::unique_ptr<lucky_machine> m_machine;
	lucky_stage m_stage;
	tall_texture m_atlas;
	int m_style = 0, m_skin = 0, m_range = 0, m_mode = 0, m_count = 0;
	int m_rounds = 0, m_result = -1;
	float m_unit = 1.0F;
	bool m_wide = false;
	std::vector<hit> m_hits;
	std::chrono::steady_clock::time_point m_drawn, m_stopped;
	bool m_held = false, m_dragged = false;
	float m_down_x = 0.0F, m_down_y = 0.0F, m_drag_y = 0.0F;
	float m_scroll = 0.0F, m_scroll_most = 0.0F, m_scroll_speed = 0.0F, m_scroll_to = -1.0F, m_scroll_wait = 0.0F, m_scroll_top = 0.0F, m_result_bottom = 0.0F;
};


void menu_select_launch::tall_lucky()
{
	menu::stack_push<lucky_draw>(ui(), target(), *this);
}
