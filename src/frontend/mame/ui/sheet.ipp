// license:BSD-3-Clause
// copyright-holders:David Valdeita
/***************************************************************************

    ui/sheet.ipp

    Outside a game, menus are sheets that come up from the bottom of the
    display, with a card for every item. This is a part of menu.cpp.

***************************************************************************/

namespace {

// pictures and explanations for items that many menus have
struct sheet_look { char const *context, *text; int icon; char const *note; };

sheet_look const SHEET_LOOKS[] = {
		{ nullptr,          "System Settings",                  ICON_GEAR,      N_p("sheet", "BIOS, version and controls of the chosen game only") },
		{ "picture",        "Picture Size and Place",           ICON_MOVE,      N_p("sheet", "Shape, size and place of the picture of games") },
		{ "effect",         "Display Filter",                   ICON_SPARKLES,  N_p("sheet", "Smoother pixels, or the look of an old picture tube") },
		{ "menu-quick",     "Quick Settings of Games",          ICON_SLIDERS,   N_p("sheet", "Volume, menu opacity, pause, CPU speed") },
		{ nullptr,          "System Filter",                    ICON_FUNNEL,    N_p("sheet", "Which games are listed") },
		{ "selmenu-tall",   "Skins and Effects",                ICON_PALETTE,   N_p("sheet", "Colours, moving effects, covers") },
		{ "selmenu-tall",   "Size of the Covers",               ICON_IMAGE,     nullptr },
		{ nullptr,          "Games per Screen",                 ICON_ROWS,      nullptr },
		{ nullptr,          "Picture Size",                     ICON_IMAGE,     nullptr },
		{ nullptr,          "Other Versions of a Game",         ICON_LAYERS,    nullptr },
		{ nullptr,          "Game Preview",                     ICON_PLAY,      nullptr },
		{ "menu-quick",     "Save on Exit, Continue Next Time", ICON_SAVE,      nullptr },
		{ nullptr,          "Choose IPS Patch When Starting",   ICON_PUZZLE,    nullptr },
		{ nullptr,          "Customize UI",                     ICON_PEN,       nullptr },
		{ nullptr,          "Configure Folders",                ICON_FOLDER,    nullptr },
		{ nullptr,          "Video Options",                    ICON_MONITOR,   nullptr },
		{ nullptr,          "Sound Options",                    ICON_SPEAKER,   nullptr },
		{ nullptr,          "Miscellaneous Options",            ICON_LIST,      nullptr },
		{ nullptr,          "Control Options",                  ICON_GAMEPAD,   nullptr },
		{ nullptr,          "Input Assignments",                ICON_KEYBOARD,  nullptr },
		{ nullptr,          "Advanced Options",                 ICON_CHIP,      nullptr },
		{ nullptr,          "Plugins",                          ICON_PUZZLE,    nullptr },
		{ nullptr,          "Input Devices",                    ICON_GAMEPAD,   nullptr },
		{ nullptr,          "Save Settings",                    ICON_SAVE,      nullptr },
		{ "menu-quick",     "Same Volume for All Games",        ICON_SPEAKER,   nullptr },
		{ "menu-quick",     "Menu Opacity",                     ICON_LAYERS,    nullptr },
		{ "menu-quick",     "Pause While Menus Are Open",       ICON_CLOCK,     nullptr },
		{ "menu-quick",     "CPU Speed (All Games)",            ICON_CHIP,      nullptr },
		{ "picture",        "Adjust with a Finger",             ICON_MOVE,      nullptr },
		{ "picture",        "Shape",                            ICON_MONITOR,   nullptr },
		{ "picture",        "Width to Height",                  ICON_MONITOR,   nullptr },
		{ "picture",        "Size",                             ICON_IMAGE,     nullptr },
		{ "picture",        "Place Across",                     ICON_SLIDERS,   nullptr },
		{ "picture",        "Place Down",                       ICON_SLIDERS,   nullptr },
		{ "picture",        "Put It at the Top, Middle or Bottom", ICON_LAYERS, nullptr },
		{ "picture",        "Back to the Usual",                ICON_REFRESH,   nullptr },
		{ "effect",         "Filter",                           ICON_SPARKLES,  nullptr },
		{ "effect",         "Choose from All",                  ICON_LIST,      nullptr },
		{ "effect",         "Glow",                             ICON_SPARKLES,  nullptr },
		{ "effect",         "Lines and Dots",                   ICON_ROWS,      nullptr },
		{ "effect",         "Curvature",                        ICON_MONITOR,   nullptr },
		{ "effect",         "Laid Over",                        ICON_LAYERS,    nullptr },
		{ "effect",         "Its Strength",                     ICON_SLIDERS,   nullptr },
		{ "effect",         "Turn Everything Off",              ICON_REFRESH,   nullptr },
		{ "selmenu-tall",   "Light or Dark",                    ICON_EYE,       nullptr },
		{ "selmenu-tall",   "Moving Effects",                   ICON_SPARKLES,  nullptr },
		{ "selmenu-tall",   "Covers Turn with the Phone",       ICON_MOVE,      nullptr },
		{ "selmenu-tall",   "Games Are Shown as",               ICON_GRID,      nullptr } };

sheet_look const *find_sheet_look(std::string const &text)
{
	static std::unordered_map<std::string, sheet_look const *> const looks(
			[] ()
			{
				std::unordered_map<std::string, sheet_look const *> result;
				for (sheet_look const &look : SHEET_LOOKS)
					result.emplace(look.context ? _(look.context, look.text) : _(look.text), &look);
				return result;
			}());
	auto const found(looks.find(text));
	return (looks.end() != found) ? found->second : nullptr;
}

rgb_t sheet_mix(rgb_t a, rgb_t b, float part)
{
	auto const channel = [part] (u8 x, u8 y) { return u8(std::clamp(std::lround(float(x) + ((float(y) - float(x)) * part)), 0L, 255L)); };
	return rgb_t(channel(a.r(), b.r()), channel(a.g(), b.g()), channel(a.b(), b.b()));
}

constexpr float SHEET_SIDE = 0.8F, SHEET_GAP = 0.4F, SHEET_TILE = 1.9F, SHEET_NOTE = 0.78F; // lines of text

} // anonymous namespace


bool menu::as_sheet() const
{
	return !m_special_main_menu && !(m_process_flags & (PROCESS_CUSTOM_ONLY | PROCESS_CUSTOM_NAV)) && !ui().in_game() && stack_has_special_main_menu();
}

// 0 when it's still below the display, 1 when it's there
float menu::sheet_in() const
{
	if (!ui().options().ui_motion())
		return 1.0F;
	float const part(std::clamp(std::chrono::duration<float>(std::chrono::steady_clock::now() - m_sheet.opened).count() / 0.24F, 0.0F, 1.0F));
	return 1.0F - ((1.0F - part) * (1.0F - part) * (1.0F - part));
}

bool menu::sheet_moving() const
{
	return m_sheet.drawn && ((1.0F > sheet_in()) || (0.0F != m_sheet.speed) || (sheet_state::finger::NONE != m_sheet.touch));
}


//-------------------------------------------------
//  lay_out_sheet - where all of the text goes
//-------------------------------------------------

void menu::lay_out_sheet()
{
	u32 generation(palette_revision());
	for (menu_item const &i : m_items)
		generation = (generation * 31) + i.generation() + 1;
	if (m_sheet.valid && (m_sheet.generation == generation))
		return;
	m_sheet.valid = true;
	m_sheet.generation = generation;

	ui_palette const &colors(palette());
	float const line(line_height()), lx(line * x_aspect());
	float const width((std::min)(1.0F, 30.0F * lx));
	m_sheet.left = 0.5F * (1.0F - width);
	m_sheet.right = 0.5F * (1.0F + width);
	float const card_left(m_sheet.left + (SHEET_SIDE * lx)), card_right(m_sheet.right - (SHEET_SIDE * lx));

	auto const text =
			[this] (std::optional<text_layout> &layout, std::string_view s, float size, float space, rgb_t color, text_layout::text_justify justify)
			{
				layout.emplace(*ui().get_font(), size * line_height() * x_aspect(), size * line_height(), space, justify, text_layout::word_wrapping::WORD);
				layout->add_text(s, color, rgb_t::transparent());
				return size * line_height() * float(layout->lines());
			};

	float const head_space(card_right - card_left - lx);
	float head(1.25F * line);
	m_sheet.title.reset();
	m_sheet.subtitle.reset();
	if (m_heading)
		head += text(m_sheet.title, *m_heading, 1.2F, head_space, colors.text, text_layout::text_justify::LEFT);
	if (!m_subheading.empty())
		head += (0.15F * line) + text(m_sheet.subtitle, m_subheading, 0.85F, head_space, colors.dim, text_layout::text_justify::LEFT);
	m_sheet.head = head + (0.6F * line);

	// small pictures if most of the items have one
	int const last(int(m_items.size()) - 1);
	int pictures(0), selectable(0);
	for (int i = 0; last >= i; ++i)
	{
		menu_item const &item(m_items[i]);
		if ((menu_item_type::SEPARATOR == item.type()) || (item.flags() & FLAG_UI_HEADING) || (m_needs_prev_menu_item && (last == i)))
			continue;
		++selectable;
		if ((0 <= item.icon()) || (item.flags() & FLAG_COLOR_BOX) || find_sheet_look(item.text()))
			++pictures;
	}
	bool const tiles((pictures * 2) >= selectable && pictures);

	m_sheet.rows.clear();
	m_sheet.rows.reserve(m_items.size());
	float y(0.0F);
	for (int i = 0; last >= i; ++i)
	{
		menu_item const &item(m_items[i]);
		if (menu_item_type::SEPARATOR == item.type())
		{
			if (!m_sheet.rows.empty() && (last != i))
				y += 0.45F * line;
			continue;
		}
		sheet_row &row(m_sheet.rows.emplace_back());
		row.item = i;
		row.y = y;
		if (item.flags() & FLAG_UI_HEADING)
		{
			row.kind = sheet_row::HEADING;
			row.height = (0.5F * line) + text(row.title, item.text(), 0.9F, card_right - card_left, colors.heading, text_layout::text_justify::LEFT);
			row.text_left = card_left + (0.5F * lx);
			y += row.height + (0.2F * line);
			continue;
		}
		if (m_needs_prev_menu_item && (last == i))
		{
			row.kind = sheet_row::BACK;
			row.height = 1.9F * line;
			row.text_left = card_left;
			text(row.title, item.text(), 1.0F, card_right - card_left, colors.dim, text_layout::text_justify::CENTER);
			y += row.height;
			continue;
		}

		sheet_look const *const look(find_sheet_look(item.text()));
		bool const enabled(is_selectable(item)), dim(item.flags() & FLAG_DEEMPHASIZE);
		row.kind = sheet_row::CARD;
		row.icon = !tiles ? -1 : (0 <= item.icon()) ? item.icon() : look ? look->icon : int(ICON_SLIDERS);
		row.text_left = card_left + ((tiles ? (0.55F + SHEET_TILE + 0.65F) : 0.9F) * lx);
		row.right = card_right - (0.7F * lx);
		std::string_view const value(item.subtext());
		u32 const arrows(enabled ? (item.flags() & (FLAG_LEFT_ARROW | FLAG_RIGHT_ARROW)) : 0);
		row.is_switch = (value == _("On")) || (value == _("Off"));
		row.color = (item.flags() & FLAG_COLOR_BOX) ? rgb_t(u32(strtoul(item.subtext().c_str(), nullptr, 16))) : rgb_t::transparent();
		bool const show_value(!value.empty() && !row.is_switch && !(item.flags() & FLAG_COLOR_BOX));
		row.arrows = arrows && !row.is_switch;
		float const chevron(1.25F * lx);
		float const beside(
				row.is_switch ? (2.4F * lx) : (menu_item::choice::NONE != item.picked()) ? (1.6F * lx) : row.arrows ? (2.0F * chevron) : enabled ? (0.8F * lx) : 0.0F);
		float const space(row.right - row.text_left - beside);
		float const title_width(get_string_width(item.text())), value_width(show_value ? get_string_width(value) : 0.0F);
		bool const below(show_value && ((title_width + value_width + (0.8F * lx)) > space));
		rgb_t const ink((dim || !enabled) ? colors.dim : colors.text);
		float const beside_value((std::max)(space - ((show_value && !below) ? (value_width + (0.6F * lx)) : 0.0F), 4.0F * lx));
		row.title_height = text(row.title, item.text(), 1.0F, beside_value, ink, text_layout::text_justify::LEFT);
		row.value_below = below;
		row.value_height = 0.0F;
		if (show_value)
		{
			rgb_t const tint(dim ? colors.dim : colors.subitem);
			row.value_height = below
					? text(row.value, value, 0.95F, space, tint, text_layout::text_justify::LEFT)
					: text(row.value, value, 1.0F, value_width * 1.01F, tint, text_layout::text_justify::LEFT);
			row.value_left = below ? row.text_left : (row.right - (row.arrows ? chevron : enabled ? (0.9F * lx) : 0.0F) - value_width);
		}
		row.arrow_right = row.right - (0.35F * lx);
		row.arrow_left = (show_value && !below) ? (row.value_left - (0.75F * lx)) : (row.arrow_right - chevron);
		std::string_view const note(!item.note().empty() ? std::string_view(item.note()) : (look && look->note) ? std::string_view(_("sheet", look->note)) : std::string_view());
		row.note_height = note.empty() ? 0.0F : text(row.note, note, SHEET_NOTE, beside_value, colors.dim, text_layout::text_justify::LEFT);
		float const block(row.title_height + (below ? ((0.1F * line) + row.value_height) : 0.0F) + (note.empty() ? 0.0F : ((0.15F * line) + row.note_height)));
		row.height = (std::max)((tiles ? (SHEET_TILE + 0.8F) : 2.3F) * line, block + (0.95F * line));
		row.block = block;
		y += row.height + (SHEET_GAP * line);
	}
	m_sheet.content = (std::max)(y - (SHEET_GAP * line), line);
}


//-------------------------------------------------
//  draw_sheet - draw all of it
//-------------------------------------------------

void menu::draw_sheet(uint32_t flags)
{
	ui_palette const &colors(palette());
	auto const now(std::chrono::steady_clock::now());
	bool const topmost(!(flags & PROCESS_NOINPUT));
	float const line(line_height()), lx(line * x_aspect());
	if (!m_sheet.drawn)
		m_sheet.opened = m_sheet.moved = now;
	lay_out_sheet();

	// how much of it fits
	float const foot(0.55F * line), around(m_sheet.head + m_customtop + m_custombottom + foot);
	float most(m_over_sample ? 0.56F : 0.88F);
	if ((most - around) < (std::min)(m_sheet.content, 5.0F * line))
		most = 0.97F;
	float const list(std::clamp(most - around, line, m_sheet.content));
	float const height(around + list), furthest((std::max)(m_sheet.content - list, 0.0F));
	float const shift(topmost ? (((1.0F - sheet_in()) * height) + (std::max)(m_sheet.pull, 0.0F)) : 0.0F);
	float const top(1.0F - height + shift);
	float const list_top(top + m_sheet.head + m_customtop), list_bottom(list_top + list);
	m_sheet.height = height;
	m_sheet.top = top;
	m_sheet.list_top = list_top;
	m_sheet.list_bottom = list_bottom;

	// a finger that let go of it, or keys that went to another item
	if (0.0F != m_sheet.speed)
	{
		float const elapsed((std::min)(std::chrono::duration<float>(now - m_sheet.moved).count(), 0.05F));
		m_sheet.scroll += m_sheet.speed * elapsed;
		m_sheet.speed *= std::exp(-3.4F * elapsed);
		if ((line > std::abs(m_sheet.speed)) || (0.0F >= m_sheet.scroll) || (furthest <= m_sheet.scroll))
			m_sheet.speed = 0.0F;
	}
	m_sheet.moved = now;
	if (m_sheet.shown_selection != m_selected)
	{
		for (sheet_row const &row : m_sheet.rows)
		{
			if (row.item != m_selected)
				continue;
			// (some of the one before or after it is seen, too)
			if (!m_sheet.drawn && (row.y > (0.6F * list)))
				m_sheet.scroll = row.y - (0.5F * (list - row.height));
			else if ((row.y - line) < m_sheet.scroll)
				m_sheet.scroll = row.y - line;
			else if ((row.y + row.height + line) > (m_sheet.scroll + list))
				m_sheet.scroll = row.y + row.height + line - list;
		}
		m_sheet.shown_selection = m_selected;
	}
	m_sheet.scroll = std::clamp(m_sheet.scroll, 0.0F, furthest);

	// (light menus may be over a dark page, a hint of the skin's colour does then)
	rgb_t const behind(colors.page_color(0.5F, 0.7F));
	bool const fits(colors.dark || (0x480 < ((behind.r() * 3) + (behind.g() * 6) + behind.b())));
	rgb_t const page(fits ? sheet_mix(behind, colors.panel, 0.5F) : sheet_mix(colors.panel, colors.accent, 0.13F));
	rgb_t const card(sheet_mix(page, colors.dark ? rgb_t::white() : rgb_t(0xff, 0xff, 0xff), colors.dark ? 0.055F : 0.72F));
	rgb_t const edge(sheet_mix(page, colors.dark ? rgb_t::white() : rgb_t::black(), colors.dark ? 0.13F : 0.10F));
	u32 const blend(PRIMFLAG_BLENDMODE(BLENDMODE_ALPHA));
	float const x0(m_sheet.left), x1(m_sheet.right);
	bool const whole(0.999F < (x1 - x0));
	auto const panel =
			[&] (float bottom)
			{
				ui().draw_round_box(container(), whole ? 0.0F : x0, top, whole ? 1.0F : x1, bottom, page, 1.5F, mame_ui_manager::ROUND_TOP);
			};
	auto const icon =
			[this] (int which, float x, float y, float size, rgb_t color)
			{
				if (render_texture *const texture = m_global_state.icon_texture(which, int(std::ceil(1.3F * line_height() * target().ui_height()))))
					container().add_quad(x - (0.5F * size * x_aspect()), y - (0.5F * size), x + (0.5F * size * x_aspect()), y + (0.5F * size), color, texture, PRIMFLAG_BLENDMODE(BLENDMODE_ALPHA));
			};
	// lines of text that are at least partly inside; the head and the foot cover the rest
	auto const text =
			[this, top] (std::optional<text_layout> &layout, float x, float y)
			{
				for (std::size_t i = 0; layout && (layout->lines() > i); ++i)
				{
					float const line_y(y + (layout->yscale() * float(i)));
					if ((line_y >= top) && (line_y < 1.0F))
						layout->emit(container(), i, 1, x, line_y);
				}
			};
	ui().draw_shadow(container(), x0, top + line, x1, 1.0F, 1.5F);
	panel(1.0F);

	float const card_left(x0 + (SHEET_SIDE * lx)), card_right(x1 - (SHEET_SIDE * lx));
	int visible(0);
	for (sheet_row &row : m_sheet.rows)
	{
		float const y0(list_top + row.y - m_sheet.scroll), y1(y0 + row.height);
		if ((y1 <= list_top) || (y0 >= (std::min)(list_bottom, 1.0F)))
			continue;
		++visible;
		menu_item const &item(m_items[row.item]);
		bool const pressed(topmost && (sheet_state::finger::PRESS == m_sheet.touch) && (m_sheet.line == row.item));
		bool const chosen(topmost && is_selected(row.item) && m_global_state.by_keys());
		float const middle(0.5F * (y0 + y1));
		if (sheet_row::HEADING == row.kind)
		{
			text(row.title, row.text_left, y0 + (0.35F * line));
			continue;
		}
		if (sheet_row::BACK == row.kind)
		{
			if (pressed || chosen)
				ui().draw_round_box(container(), card_left, (std::max)(y0, top + line), card_right, (std::min)(y1, 1.0F), rgb_t(0x30, colors.accent.r(), colors.accent.g(), colors.accent.b()), 0.8F);
			text(row.title, row.text_left, middle - (0.5F * line));
			continue;
		}

		float const c0((std::max)(y0, top + (0.5F * line))), c1((std::min)(y1, 1.0F));
		ui().draw_round_box(container(), card_left, c0, card_right, c1, chosen ? colors.accent : edge, 0.8F);
		float const px(1.0F / float(target().width())), py(1.0F / target().ui_height()), rim(chosen ? (std::max)(2.0F, 0.1F * line / py) : 1.0F);
		ui().draw_round_box(
				container(), card_left + (rim * px), c0 + (rim * py), card_right - (rim * px), c1 - (rim * py),
				pressed ? sheet_mix(card, colors.accent, 0.18F) : (menu_item::choice::PICKED == item.picked()) ? sheet_mix(card, colors.accent, 0.22F) : card, 0.8F);

		if (0 <= row.icon)
		{
			float const left(card_left + (0.55F * lx)), size(SHEET_TILE * line);
			float const t0(middle - (0.5F * size)), t1(t0 + size);
			if ((t1 > list_top) && (t0 < 1.0F))
			{
				bool const own(row.color != rgb_t::transparent());
				ui().draw_round_box(container(), left, (std::max)(t0, top), left + (SHEET_TILE * lx), t1, own ? row.color : sheet_mix(card, colors.accent, colors.dark ? 0.16F : 0.12F), 0.55F);
				int const luma((row.color.r() * 3) + (row.color.g() * 6) + row.color.b());
				if (t0 >= top)
					icon(row.icon, left + (0.5F * SHEET_TILE * lx), middle, 1.15F * line, !own ? (is_selectable(item) ? colors.accent : colors.dim) : (1300 < luma) ? rgb_t(0xc0, 0x00, 0x00, 0x00) : rgb_t::white());
			}
		}

		float y(middle - (0.5F * row.block));
		text(row.title, row.text_left, y);
		y += row.title_height;
		if (row.value && row.value_below)
		{
			y += 0.1F * line;
			text(row.value, row.value_left, y);
			y += row.value_height;
		}
		else if (row.value)
		{
			text(row.value, row.value_left, middle - (0.5F * line));
		}
		if (row.note)
			text(row.note, row.text_left, y + (0.15F * line));

		if ((middle - line) < top)
			continue;
		if (row.is_switch)
		{
			float const h(0.95F * line);
			ui().draw_switch(container(), row.right - (1.9F * h * x_aspect()), middle - (0.5F * h), row.right, middle + (0.5F * h), item.subtext() == _("On"));
		}
		else if (menu_item::choice::NONE != item.picked())
		{
			bool const picked(menu_item::choice::PICKED == item.picked());
			float const x(row.right - (0.5F * lx)), r(0.5F * line), rx(r * x_aspect()), thin((std::max)(py, 0.05F * line)), thin_x(thin * x_aspect());
			rgb_t const fill(picked ? sheet_mix(card, colors.accent, 0.22F) : card);
			ui().draw_round_box(container(), x - rx, middle - r, x + rx, middle + r, picked ? colors.accent : colors.dim, 10.0F);
			ui().draw_round_box(container(), x - rx + thin_x, middle - r + thin, x + rx - thin_x, middle + r - thin, fill, 10.0F);
			if (picked)
				ui().draw_round_box(container(), x - (0.52F * rx), middle - (0.52F * r), x + (0.52F * rx), middle + (0.52F * r), colors.accent, 10.0F);
		}
		else if (row.arrows)
		{
			auto const arrow =
					[&] (int which, float x, bool possible, int key)
					{
						bool const held(topmost && (sheet_state::finger::HOLD == m_sheet.touch) && (m_sheet.line == row.item) && (m_sheet.key == key));
						if (held)
							ui().draw_round_box(container(), x - (0.65F * lx), middle - (0.65F * line), x + (0.65F * lx), middle + (0.65F * line), sheet_mix(card, colors.accent, 0.35F), 10.0F);
						icon(which, x, middle, 1.1F * line, possible ? colors.accent : sheet_mix(card, colors.dim, 0.35F));
					};
			arrow(ICON_LEFT, row.arrow_left, item.flags() & FLAG_LEFT_ARROW, IPT_UI_LEFT);
			arrow(ICON_RIGHT, row.arrow_right, item.flags() & FLAG_RIGHT_ARROW, IPT_UI_RIGHT);
		}
		else if (is_selectable(item) && (menu_item::choice::NONE == item.picked()) && !(item.flags() & FLAG_COLOR_BOX))
		{
			icon(ICON_RIGHT, row.arrow_right, middle, 0.95F * line, colors.dim);
		}
	}

	// over what is partly scrolled out
	panel(list_top - m_customtop);
	if (0.0F < m_customtop)
		container().add_rect(x0, list_top - m_customtop, x1, list_top, page, PRIMFLAG_BLENDMODE(BLENDMODE_NONE));
	if (list_bottom < 1.0F)
		container().add_rect(x0, list_bottom, x1, 1.0F, page, PRIMFLAG_BLENDMODE(BLENDMODE_NONE));
	if (0.0F < m_sheet.scroll)
		container().add_line(x0, list_top, x1, list_top, UI_LINE_WIDTH, edge, blend);
	ui().draw_round_box(container(), 0.5F - (0.85F * lx), top + (0.45F * line), 0.5F + (0.85F * lx), top + (0.65F * line), sheet_mix(page, colors.dim, 0.6F), 10.0F);
	float y(top + (1.25F * line));
	if (m_sheet.title)
	{
		// a little heavier than the rest
		text(m_sheet.title, card_left + (0.5F * lx), y);
		text(m_sheet.title, card_left + (0.5F * lx) + (1.0F / float(target().width())), y);
		y += m_sheet.title->yscale() * float(m_sheet.title->lines());
	}
	text(m_sheet.subtitle, card_left + (0.5F * lx), y + (0.15F * line));
	if (0.0F < furthest)
	{
		float const part(list / m_sheet.content), from(list_top + (list * m_sheet.scroll / m_sheet.content));
		ui().draw_round_box(container(), x1 - (0.36F * lx), from, x1 - (0.2F * lx), (std::min)(from + (list * part), 1.0F), sheet_mix(page, colors.dim, 0.45F), 10.0F);
	}

	// what the rest of this goes by
	m_sheet.drawn = true;
	m_items_drawn = true;
	m_show_up_arrow = m_show_down_arrow = false;
	top_line = 0;
	m_visible_lines = m_visible_items = (std::max)(visible, 1);
	custom_render(flags, get_selection_ref(), m_customtop, m_custombottom, card_left, list_top, card_right, list_bottom);
}


//-------------------------------------------------
//  sheet_pointer - fingers on it
//-------------------------------------------------

std::pair<int, bool> menu::close_sheet()
{
	if (custom_ui_back())
	{
		m_sheet.pull = 0.0F;
		return std::make_pair(IPT_INVALID, true);
	}
	stack_pop();
	return std::make_pair(IPT_UI_BACK, true);
}

std::pair<int, bool> menu::sheet_pointer(ui_event const &uievt)
{
	using finger = sheet_state::finger;
	auto const [x, y] = pointer_location();
	auto const now(std::chrono::steady_clock::now());
	float const line(line_height()), lx(line * x_aspect());
	sheet_state &s(m_sheet);

	if (finger::NONE == s.touch)
	{
		if (!uievt.pointer_pressed)
			return std::make_pair(IPT_INVALID, false);
		if (uievt.pointer_buttons & ~u32(0x01))
		{
			m_pointer_state = track_pointer::IGNORED;
			return std::make_pair(IPT_INVALID, false);
		}
		m_global_state.set_by_keys(false);
		m_pointer_state = track_pointer::TRACK_LINE;
		s.stopped = 0.0F != s.speed;
		s.speed = 0.0F;
		s.down_x = x;
		s.down_y = s.last_y = y;
		s.base = s.scroll;
		s.touched = now;
		s.line = -1;
		s.repeated = false;
		if ((y < s.top) || (x < s.left) || (x >= s.right))
		{
			s.touch = finger::OUTSIDE;
		}
		else if (y < s.list_top)
		{
			s.touch = finger::PULL;
		}
		else
		{
			s.touch = finger::PRESS;
			float const at(y - s.list_top + s.scroll);
			for (sheet_row const &row : s.rows)
			{
				if ((at < row.y) || (at >= (row.y + row.height)) || (y >= s.list_bottom) || !is_selectable(m_items[row.item]))
					continue;
				s.line = row.item;
				if (row.arrows)
				{
					bool const left(std::abs(x - row.arrow_left) < std::abs(x - row.arrow_right));
					bool const near((1.2F * lx) > std::abs(x - (left ? row.arrow_left : row.arrow_right)));
					if (near && (m_items[row.item].flags() & (left ? FLAG_LEFT_ARROW : FLAG_RIGHT_ARROW)))
					{
						s.touch = finger::HOLD;
						s.key = left ? IPT_UI_LEFT : IPT_UI_RIGHT;
						s.repeat = now + std::chrono::milliseconds(420);
					}
				}
			}
		}
		return std::make_pair(IPT_INVALID, true);
	}

	bool const released(uievt.pointer_released & 0x01);
	finger const touch(s.touch);
	float const dx((x - s.down_x) / x_aspect()), dy(y - s.down_y);
	if (released || (uievt.pointer_buttons & ~u32(0x01)))
	{
		s.touch = finger::NONE;
		m_pointer_state = uievt.pointer_buttons ? track_pointer::COMPLETED : track_pointer::IDLE;
	}
	switch (touch)
	{
	case finger::OUTSIDE:
		if (released && ((y < s.top) || (x < s.left) || (x >= s.right)) && (std::chrono::milliseconds(250) < (now - m_activated)))
			return close_sheet();
		break;

	case finger::PULL:
		s.pull = (std::max)(dy, 0.0F);
		if (released)
		{
			bool const quick((std::chrono::milliseconds(260) > (now - s.touched)) && ((1.5F * line) < s.pull));
			if (quick || ((0.22F * s.height) < s.pull))
				return close_sheet();
			s.pull = 0.0F;
		}
		break;

	case finger::PRESS:
	case finger::HOLD:
		if (!released && ((0.55F * line) < std::abs(dy)) && (std::abs(dy) >= std::abs(dx)))
		{
			// scrolls, or closes it at the top of the list
			bool const closes((0.0F < dy) && (0.0F >= s.scroll));
			s.touch = closes ? finger::PULL : finger::SCROLL;
			s.down_y = s.last_y = y;
			s.touched = now;
			s.base = s.scroll;
			break;
		}
		if (finger::HOLD == touch)
		{
			if (released && !s.repeated && (m_items.size() > s.line))
			{
				m_selected = s.shown_selection = s.line;
				return std::make_pair(s.key, true);
			}
			break;
		}
		if (!released && (line < std::abs(dx)) && (0 <= s.line) && (m_items.size() > s.line) && (m_items[s.line].flags() & (FLAG_LEFT_ARROW | FLAG_RIGHT_ARROW)))
		{
			s.touch = finger::ADJUST;
			s.down_x = x;
			break;
		}
		if (released && (0 <= s.line) && (m_items.size() > s.line) && !s.stopped && (line > std::hypot(dx, dy)))
		{
			if ((2 == uievt.pointer_clicks) && (std::chrono::milliseconds(500) > (now - m_activated)))
				break; // the second half of a double tap is not for the menu the first one opened
			m_selected = s.shown_selection = s.line;
			menu_item const &tapped(m_items[s.line]);
			if (((tapped.subtext() == _("On")) || (tapped.subtext() == _("Off"))) && (tapped.flags() & (FLAG_LEFT_ARROW | FLAG_RIGHT_ARROW)))
				return std::make_pair((tapped.flags() & FLAG_LEFT_ARROW) ? IPT_UI_LEFT : IPT_UI_RIGHT, true);
			if (!is_last_selected() || !m_needs_prev_menu_item)
				return std::make_pair(IPT_UI_SELECT, true);
			stack_pop();
			return std::make_pair(IPT_UI_BACK, true);
		}
		break;

	case finger::ADJUST:
		if ((0.9F * line) < std::abs(dx))
		{
			s.down_x = x;
			u32 const flag((0.0F < dx) ? FLAG_RIGHT_ARROW : FLAG_LEFT_ARROW);
			if ((m_items.size() > s.line) && (m_items[s.line].flags() & flag))
			{
				m_selected = s.shown_selection = s.line;
				return std::make_pair((0.0F < dx) ? IPT_UI_RIGHT : IPT_UI_LEFT, true);
			}
		}
		break;

	case finger::SCROLL:
		{
			float const elapsed(std::chrono::duration<float>(now - s.touched).count());
			if ((0.008F < elapsed) && (y != s.last_y))
			{
				s.velocity = (0.5F * s.velocity) + (0.5F * (s.last_y - y) / elapsed);
				s.last_y = y;
				s.touched = now;
			}
			s.scroll = (std::max)(s.base - dy, 0.0F);
			if (released)
			{
				if ((0.1F > elapsed) && ((5.0F * line) < std::abs(s.velocity)))
					s.speed = std::clamp(s.velocity, -220.0F * line, 220.0F * line);
				s.velocity = 0.0F;
			}
		}
		break;

	case finger::NONE:
		break;
	}
	return std::make_pair(IPT_INVALID, true);
}

// a finger that stays on an arrow
bool menu::repeat_sheet(event &ev)
{
	if (!m_sheet.drawn || (sheet_state::finger::HOLD != m_sheet.touch) || (std::chrono::steady_clock::now() < m_sheet.repeat) || (IPT_INVALID != ev.iptkey))
		return false;
	if ((m_items.size() <= m_sheet.line) || !(m_items[m_sheet.line].flags() & ((IPT_UI_LEFT == m_sheet.key) ? FLAG_LEFT_ARROW : FLAG_RIGHT_ARROW)))
		return false;
	m_sheet.repeat = std::chrono::steady_clock::now() + std::chrono::milliseconds(75);
	m_sheet.repeated = true;
	m_selected = m_sheet.shown_selection = m_sheet.line;
	ev.iptkey = m_sheet.key;
	return true;
}

void menu::release_sheet()
{
	m_sheet.touch = sheet_state::finger::NONE;
	m_sheet.pull = 0.0F;
}
