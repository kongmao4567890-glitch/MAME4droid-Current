// license:GPL-3.0+
// copyright-holders:Robert Broglia, contributors of the Chinese version
/***************************************************************************

    ui/coverfill.ipp

    A cover for each game that has none: it is run for some seconds as fast
    as it can, without sound and without touching what it saves, for a
    picture of its title. A card over the list, closing it stops.

    Part of selmenu.cpp.

***************************************************************************/

class menu_select_launch::cover_fill : public menu
{
public:
	cover_fill(mame_ui_manager &mui, render_target &target, menu_select_launch &list) :
		menu(mui, target),
		m_list(list),
		m_games(list.playable_systems())
	{
		set_process_flags(PROCESS_CUSTOM_NAV);
		m_total = int(m_games.size());
		m_list.m_t.covered = true;

		preview::stop();
	}

	virtual ~cover_fill()
	{
		m_list.m_t.covered = false;
		preview::stop();
		m_list.m_cache.preview_driver = nullptr; // (its picture is of another one now)
		m_list.m_t.pictured = nullptr;
		for (auto &cover : m_list.m_t.covers)
			cover.second.looked = cover.second.found;
		cover_loader::instance().forget_folders();
	}

private:
	virtual void populate() override { item_append("", 0, reinterpret_cast<void *>(uintptr_t(1))); }

	virtual bool handle(event const *ev) override
	{
		if (ev && (IPT_UI_SELECT == ev->iptkey))
			stack_pop();
		else
			run();
		return true;
	}

	virtual std::tuple<int, bool, bool> custom_pointer_updated(bool changed, ui_event const &uievt) override
	{
		// (a tap beside the button doesn't stop it, that's too easily done)
		auto const [x, y] = pointer_location();
		if ((uievt.pointer_pressed & 0x01) && !(uievt.pointer_buttons & ~u32(0x01)))
			m_held = m_button.contains(x * float(target_size().first), y * float(target_size().second));
		bool const over(m_held && m_button.contains(x * float(target_size().first), y * float(target_size().second)));
		if (!(uievt.pointer_buttons & 0x01))
			m_held = false;
		return std::make_tuple((over && (uievt.pointer_released & 0x01)) ? IPT_UI_SELECT : IPT_INVALID, m_held, true);
	}

	// those that have no picture yet
	void look()
	{
		// (what was taken while playing may show anything, those are looked for again)
		std::unordered_set<std::string> have;
		m_list.tall_find_folders();
		for (tall_folder const &folder : m_list.m_t.folders)
		{
			if (&folder == &m_list.m_t.folders.back())
				break;
			osd::directory::ptr const directory(osd::directory::open(folder.path));
			while (osd::directory::entry const *const entry = directory ? directory->read() : nullptr)
			{
				std::string_view name(entry->name);
				name = name.substr(0, name.rfind('.'));
				have.emplace(strmakelower(name));
			}
		}
		m_games.erase(
				std::remove_if(
					m_games.begin(), m_games.end(),
					[&have] (auto const &game)
					{
						return have.count(game.first->name) || (game.first->parent && strcmp(game.first->parent, "0") && have.count(game.first->parent));
					}),
				m_games.end());
		m_looked = true;
	}

	void run()
	{
		// covers that are being downloaded come first, those that can't be found are taken from the games
		if (!m_looked && myosd_covers_progress(m_loaded, m_loading) && (m_loaded < m_loading))
			return;
		if (!m_looked)
			look();
		if (m_next >= m_games.size())
		{
			if (!m_finished)
				preview::stop();
			m_finished = true;
			return;
		}
		auto const now(std::chrono::steady_clock::now());
		auto const &[driver, name] = m_games[m_next];
		if (m_picker.driver != driver)
		{
			m_picker = title_picker();
			m_picker.driver = driver;
			m_width = m_height = 0;
			m_started = now;
		}
		preview::show(driver->name, 11, false);
		bool done((now - m_started) > std::chrono::seconds(m_width ? 25 : 12));
		if (preview::fetch(m_list.m_cache.preview_bitmap(), m_width, m_height))
		{
			m_list.m_cache.preview_texture()->set_bitmap(m_list.m_cache.preview_bitmap(), rectangle(0, m_width - 1, 0, m_height - 1), TEXFORMAT_RGB32);
			done = m_picker.add(m_list.m_cache.preview_bitmap(), m_width, m_height, preview::picture_time()) || done;
		}
		else if (((now - m_started) > std::chrono::milliseconds(700)) && preview::failed())
		{
			done = true;
		}
		if (done)
		{
			if (m_picker.best.valid())
			{
				++m_found;
				m_list.tall_keep_title(m_picker, name, false);
			}
			m_picker.driver = nullptr;
			++m_next;
		}
	}

	virtual void draw(uint32_t flags) override
	{
		float const width(target_size().first), height(target_size().second), unit((std::max)(0.5F, (std::min)(width, height) / 540.0F));
		auto const px = [unit] (float units) { return units * unit; };
		if (!m_atlas)
			m_atlas = m_list.make_tall_texture(&lucky_render_atlas, ui().get_font());
		ui_palette const &colors(palette());
		auto const color = [] (rgb_t c) { return lucky_color{ float(c.r()) / 255.0F, float(c.g()) / 255.0F, float(c.b()) / 255.0F, float(c.a()) / 255.0F }; };
		auto const text =
				[&] (std::string_view str, float x, float y, float wide, float size, rgb_t c, text_layout::text_justify justify)
				{
					m_list.tall_text(str, x / width, (y - (0.61F * size)) / height, wide / width, justify, c, size * 1.22F / height);
				};

		draw_background();
		m_list.draw_tall_lights(2.0F);
		m_list.draw_tall_dust(2.0F);
		lucky_batch batch(width, height);
		bool const wide(width > height);
		float const pad(px(24.0F)), panel_width((std::min)(width - px(32.0F), wide ? px(820.0F) : px(500.0F)));
		float const picture_width(wide ? px(360.0F) : (panel_width - (2.0F * pad))), picture_height(picture_width * 0.75F), below(px(196.0F));
		float const panel_height(wide ? (picture_height + (2.0F * pad)) : (picture_height + below + (2.0F * pad)));
		lucky_rect const panel{ std::round(0.5F * (width - panel_width)), std::round(0.5F * (height - panel_height)), std::round(0.5F * (width + panel_width)), std::round(0.5F * (height + panel_height)) };
		lucky_rect const picture{ panel.x + pad, panel.y + pad, panel.x + pad + picture_width, panel.y + pad + picture_height };
		float const x(wide ? (picture.x2 + pad) : (panel.x + pad)), x2(panel.x2 - pad), top(wide ? (panel.y + pad) : (picture.y2 + px(8.0F))), bottom(panel.y2 - pad);
		batch.shadow(panel, px(20.0F), px(22.0F), 0.5F);
		batch.round(panel, color(colors.card), px(20.0F));
		batch.hairline(panel, color(colors.line), px(20.0F));
		batch.round(picture, lucky_black(1.0F), px(10.0F));

		float const part(!m_looked ? (float(m_loaded) / float((std::max)(m_loading, 1))) : m_games.empty() ? 1.0F : (float(m_next) / float(m_games.size()))), bar_y(top + px(98.0F));
		lucky_rect const bar{ x, bar_y, x2, bar_y + px(9.0F) };
		batch.round(bar, color(colors.switch_off), px(4.5F));
		if (0.0F < part)
			batch.round_gradient({ bar.x, bar.y, bar.x + (std::max)(bar.width() * part, bar.height()), bar.y2 }, color(colors.accent), color(colors.accent2), px(4.5F));
		m_button = { x, bottom - px(48.0F), x2, bottom };
		bool const primary(m_finished);
		batch.round(m_button, color(primary ? colors.primary : colors.raised), px(24.0F));
		if (m_held)
			batch.round(m_button, lucky_alpha(LUCKY_WHITE, 0.15F), px(24.0F));
		batch.draw(container(), m_atlas.get(), LUCKY_ATLAS_WIDTH, LUCKY_ATLAS_HEIGHT);

		if (m_width && !m_finished)
		{
			float const shape((m_width > m_height) ? (4.0F / 3.0F) : 0.75F), high((std::min)(picture.height(), picture.width() / shape)), across(high * shape);
			lucky_point const o(picture.center());
			container().add_quad(
					(o.x - (0.5F * across)) / width, (o.y - (0.5F * high)) / height, (o.x + (0.5F * across)) / width, (o.y + (0.5F * high)) / height,
					rgb_t::white(), m_list.m_cache.preview_texture(), PRIMFLAG_BLENDMODE(BLENDMODE_NONE));
		}

		auto const LEFT(text_layout::text_justify::LEFT);
		text(_("cover-fill", "Find the Missing Covers"), x, top + px(16.0F), x2 - x, px(26.0F), colors.heading, LEFT);
		text(
				!m_looked ? std::string(_("cover-fill", "Looking for covers on the net...")) :
				m_finished ? std::string(m_games.empty() ? _("cover-fill", "Every game has a cover") : _("cover-fill", "Done")) :
				util::string_format(_("cover-fill", "Running: %1$s"), (m_next < m_games.size()) ? m_games[m_next].second : std::string()),
				x, top + px(50.0F), x2 - x, px(20.0F), colors.text, LEFT);
		text(
				!m_looked ? string_format("%d / %d", m_loaded, m_loading) :
				m_finished ? util::string_format(_("cover-fill", "%1$d games, %2$d new pictures, %3$d without one"), m_total, m_found, int(m_games.size()) - m_found) :
				util::string_format(_("cover-fill", "%1$d of %2$d, %3$d new pictures"), int(m_next) + 1, int(m_games.size()), m_found),
				x, top + px(76.0F), x2 - x, px(18.0F), colors.dim, LEFT);
		text(m_finished ? _("cover-fill", "Close") : _("cover-fill", "Stop"), m_button.x, m_button.center().y, m_button.width(), px(21.0F), primary ? colors.on_primary : colors.text, text_layout::text_justify::CENTER);
	}

	menu_select_launch &m_list;
	std::vector<std::pair<game_driver const *, std::string> > m_games;
	tall_texture m_atlas;
	title_picker m_picker;
	std::chrono::steady_clock::time_point m_started;
	std::size_t m_next = 0;
	int m_total = 0, m_found = 0, m_width = 0, m_height = 0;
	int m_loaded = 0, m_loading = 0;
	bool m_looked = false, m_finished = false, m_held = false;
	lucky_rect m_button{ 0.0F, 0.0F, 0.0F, 0.0F };
};


void menu_select_launch::tall_fill_covers()
{
	menu::stack_push<cover_fill>(ui(), target(), *this);
}
