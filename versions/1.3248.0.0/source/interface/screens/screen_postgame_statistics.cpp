#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "achievements/achievement_events.h"
#include "achievements/achievement_manager.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_util.h"
#include "game/game_results.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_postgame_statistics.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_widget_tab_view.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_cheater.h"
#include "networking/online/voice_xbox.h"
#include "networking/panorama/panorama_favorites.h"
#include "networking/panorama/xlive_interface.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_postgame_statistics.cpp"

enum
{
	k_maximum_postgame_players = 16,
	k_maximum_postgame_teams = 16,
	k_number_of_displayable_medals = 24,
	k_maximum_displayed_medals = 8,
	k_postgame_button_key_count = 4
};

/* ---------- types */

struct s_postgame_statistics_entry
{
	c_static_wchar_string<32> name;
	c_static_wchar_string<16> score_string;
	long kills;
	long deaths;
	long assists;
	long suicides;
	short standing;
	short team_index;
	bool observer;
	long skill_level;
	long medals_count;
	unsigned long medals_flags;
	long shots_fired;
	long shots_hit;
	long headshots;
	long pvp_kills[k_maximum_postgame_players];
	s_player_appearance appearance;
	c_static_wchar_string<16> place_string;
	s_player_identifier identifier;
	long game_type_stat0;
	long game_type_stat1;
};

struct s_postgame_statistics_team_entry
{
	c_static_wchar_string<32> name;
	c_static_wchar_string<16> score_string;
	short standing;
	short team_index;
	c_static_wchar_string<16> place_string;
};

/* ---------- globals */

static long g_postgame_player_count = 0;
static s_postgame_statistics_entry g_postgame_players[k_maximum_postgame_players];
static s_postgame_statistics_team_entry g_postgame_teams[k_maximum_postgame_teams];

/* ---------- code */

bool user_interface_get_multiplayer_postgame_statistics_valid(void)
{
	return g_postgame_player_count > 0;
}

void c_screen_pcr::pre_initialize()
{
	c_screen_widget::pre_initialize();
	m_team_stats_pane.pre_initialize();
	m_player_stats_pane.pre_initialize();
	m_kill_stats_pane.pre_initialize();
	m_player_vs_player_pane.pre_initialize();
	m_medals_pane.pre_initialize();
	m_damage_stats_pane.pre_initialize();
}

void c_base_pcr_screen::post_initialize()
{
	set_tab_widgets(try_and_get_nth_bitmap_widget(1), try_and_get_nth_bitmap_widget(2));

	c_screen_pcr *pcr_screen = (c_screen_pcr *)get_parent_screen();
	m_special_widgets[_special_widget_dedicated_server] = try_and_get_nth_bitmap_widget(pcr_screen->is_pre_game_version() ? 5 : 3);
	if (m_special_widgets[_special_widget_dedicated_server] != NULL)
	{
		m_special_widgets[_special_widget_dedicated_server]->set_visible(user_interface_squad_session_class_is_xbox_live());
	}
}

c_base_pcr_list::c_base_pcr_list(bool hide_focus, long item_count, e_voice_icon_display voice_icon_display, short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_base_pcr_list::player_selected),
	m_hide_focus(hide_focus),
	m_item_count(item_count),
	m_voice_icon_display(voice_icon_display)
{
	match_assert(THIS_FILE, 1254, m_list_data==NULL);

	if (m_item_count > 0)
	{
		struct s_pcr_list_datum : s_datum_header
		{
			short index;
		};

		m_list_data = user_interface_data_new_tracked("pcr list", m_item_count, sizeof(s_pcr_list_datum), THIS_FILE, 1260);
		if (m_list_data != NULL)
		{
			data_make_valid(m_list_data);
			for (long i = 0; i < m_item_count; i++)
			{
				long datum_index = datum_new(m_list_data);
				if (datum_index != NONE)
				{
					(DATUM_GET(m_list_data, datum_index, s_pcr_list_datum))->index = (short)i;
				}
			}
		}
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_base_pcr_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	c_screen_pcr *pcr_screen = (c_screen_pcr *)get_parent()->get_parent()->get_parent();

	if (pcr_screen->is_pane_active((c_screen_widget *)get_parent()))
	{
		match_assert(THIS_FILE, 1304, item!=NULL);

		long data_index = item->get_data_index();
		long abs_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(data_index);

		if (abs_index >= 0 && abs_index < m_item_count)
		{
			format_entry(item, abs_index);

			if (m_voice_icon_display == _voice_icon_display_show)
			{
				if (pcr_screen->is_pre_game_version())
				{
					hide_voice_icon(item, abs_index);
				}
				else
				{
					format_voice_icon(item, abs_index);
				}
			}
		}
	}
}

__declspec(noinline) void c_base_pcr_list::format_player_widget(c_list_item_widget *item, long index)
{
	c_player_widget_representation representation;
	bool in_session = user_interface_networking_player_in_current_session(&g_postgame_players[index].identifier);
	bool is_local = false;

	if (in_session)
	{
		long player_index = user_interface_squad_get_player_index(&g_postgame_players[index].identifier);
		if (player_index != NONE)
		{
			is_local = user_interface_squad_is_local_player(player_index);
		}
	}

	representation.set_skill_level(g_postgame_players[index].skill_level);
	representation.set_player_appearance(&g_postgame_players[index].appearance);
	representation.set_player_name(g_postgame_players[index].name);
	representation.set_team_index(g_postgame_players[index].team_index);
	representation.set_observer(g_postgame_players[index].observer);

	if (!in_session)
	{
		real_rgb_color grey = { 0.3f, 0.3f, 0.3f };
		representation.set_text_override_color(grey);
	}

	item->update_player_widgets(&representation, 1);
}

void c_base_pcr_list::hide_voice_icon(c_list_item_widget *item, long index)
{
	c_bitmap_widget *voice_icon = item->try_and_get_nth_bitmap_widget(0);
	if (voice_icon != NULL)
	{
		voice_icon->set_visible(false);
	}
}

void c_base_pcr_list::format_voice_icon(c_list_item_widget *item, long index)
{
	c_bitmap_widget *voice_icon = item->try_and_get_nth_bitmap_widget(0);
	if (voice_icon != NULL)
	{
		bool has_voice = false;
		bool is_talking = false;
		long player_index = user_interface_network_player_get_player_index(&g_postgame_players[index].identifier);

		if (player_index != NONE)
		{
			has_voice = voice_player_has_voice_device(player_index);
			is_talking = has_voice && voice_player_is_talking(player_index);

			short frame;
			if (is_talking)
			{
				frame = 0;
			}
			else if (has_voice)
			{
				frame = 1;
			}
			else
			{
				frame = 2;
			}

			voice_icon->set_current_sprite_frame(frame);
			voice_icon->set_visible(true);
		}
		else
		{
			hide_voice_icon(item, index);
		}
	}
}

void c_team_stats_list::format_entry(c_list_item_widget *item, long index)
{
	c_text_widget *team_name_text = item->try_and_get_nth_text_widget(0);
	c_text_widget *team_place_text = item->try_and_get_nth_text_widget(1);
	c_text_widget *score_text = item->try_and_get_nth_text_widget(2);
	c_bitmap_widget *team_bitmap = item->try_and_get_nth_bitmap_widget(0);

	real_rgb_color team_color = network_get_team_color(g_postgame_teams[index].team_index);
	real_hsv_color hsv;
	real_rgb_color tint;

	hsv.hue = 0.0f;
	real_rgb_color_to_real_hsv_color(&team_color, &hsv);
	hsv.saturation = 5.0f / 24.0f;
	hsv.value = 19.0f / 24.0f;
	real_hsv_color_to_real_rgb_color(&hsv, &tint);

	if (team_name_text != NULL)
	{
		team_name_text->set_string(g_postgame_teams[index].name);
		team_name_text->set_tint_color(tint);
	}
	if (team_place_text != NULL)
	{
		team_place_text->set_string(g_postgame_teams[index].place_string);
		team_place_text->set_tint_color(tint);
	}
	if (score_text != NULL)
	{
		score_text->set_string(g_postgame_teams[index].score_string);
		score_text->set_tint_color(tint);
	}
	if (team_bitmap != NULL)
	{
		team_bitmap->set_tint_color(team_color);
		team_bitmap->set_visible(true);
	}
}

static long g_postgame_team_count = 0;

c_team_stats_list::c_team_stats_list(short controller_mask) :
	c_base_pcr_list(true, g_postgame_team_count, _voice_icon_display_hide, controller_mask)
{
}

c_player_vs_player_list::c_player_vs_player_list(bool is_pregame, short controller_mask) :
	c_base_pcr_list(false, g_postgame_player_count, _voice_icon_display_show, controller_mask),
	m_is_pregame(is_pregame)
{
}

void c_player_vs_player_list::format_entry(c_list_item_widget *item, long index)
{
	c_static_wchar_string<512> string;
	c_player_widget *player_widget = item->try_and_get_nth_player_widget(0);
	match_assert(THIS_FILE, 1710, player_widget);
	c_text_widget *player_name_text = player_widget->try_and_get_nth_text_widget(0);
	c_text_widget *you_killed_text = player_widget->try_and_get_nth_text_widget(1);
	c_text_widget *killed_by_text = player_widget->try_and_get_nth_text_widget(2);
	long focused = (get_focused_item_index() != NONE) ? DATUM_INDEX_TO_ABSOLUTE_INDEX(get_focused_item_index()) : 0;

	format_player_widget(item, index);

	if (player_name_text != NULL)
	{
		player_name_text->set_string(g_postgame_players[index].name);
	}
	if (you_killed_text != NULL)
	{
		string.print(L"%d", g_postgame_players[focused].pvp_kills[index]);
		you_killed_text->set_string(string.get_string());
	}
	if (killed_by_text != NULL)
	{
		string.print(L"%d", g_postgame_players[index].pvp_kills[focused]);
		killed_by_text->set_string(string.get_string());
	}
}

c_base_pcr_screen::c_base_pcr_screen(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(screen_id, channel, window_index, controller_mask)
{
}

bool c_base_pcr_list::list_item_is_focused_item(c_user_interface_widget *widget)
{
	bool is_focused = false;
	if (!get_hide_focus())
	{
		is_focused = c_list_widget::list_item_is_focused_item(widget);
	}
	return is_focused;
}

bool c_base_pcr_screen::handle_event(s_event_record *event)
{
	bool handled = handle_mouse_event_for_tabs(event);

	if (!handled)
	{
		handled = c_user_interface_widget::handle_event(event);
	}

	return handled;
}

c_screen_pcr_team_stats_pane::c_screen_pcr_team_stats_pane(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_base_pcr_screen(screen_id, channel, window_index, controller_mask),
	m_team_stats_list(controller_mask)
{
}

c_screen_pcr_player_vs_player_pane::c_screen_pcr_player_vs_player_pane(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_base_pcr_screen(screen_id, channel, window_index, controller_mask),
	m_player_vs_player_list(screen_id == _screen_pregame_statistics, controller_mask)
{
}

c_user_interface_widget *c_screen_pcr::get_widget_at_point(point2d const *point)
{
	c_user_interface_widget *widget = NULL;

	for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
	{
		if (child->get_type() == _widget_type_tab_view)
		{
			child = static_cast<c_tab_view_widget *>(child)->get_active_tab();
			if (m_tab_view.screen_is_active_tab(&m_player_stats_pane))
			{
				child = m_player_stats_pane.get_player_stats_list();
			}
			if (m_tab_view.screen_is_active_tab(&m_kill_stats_pane))
			{
				child = m_kill_stats_pane.get_kill_stats_list();
			}
			if (m_tab_view.screen_is_active_tab(&m_player_vs_player_pane))
			{
				child = m_player_vs_player_pane.get_player_vs_player_list();
			}
			if (m_tab_view.screen_is_active_tab(&m_medals_pane))
			{
				child = m_medals_pane.get_medals_list();
			}
			if (m_tab_view.screen_is_active_tab(&m_damage_stats_pane))
			{
				child = m_damage_stats_pane.get_damage_stats_list();
			}
		}

		widget = child->get_widget_at_point(point);
		if (widget != NULL)
		{
			break;
		}
	}

	if (widget == NULL && mouse_can_focus_at_point(point))
	{
		widget = this;
	}

	return widget;
}

c_user_interface_widget *c_screen_pcr::get_special_widget_at_cursor()
{
	c_user_interface_widget *widget = c_screen_widget::get_special_widget_at_cursor();

	if (widget == NULL)
	{
		c_screen_widget *active_tab = m_tab_view.get_active_tab();
		widget = active_tab != NULL ? active_tab->get_special_widget_at_cursor() : NULL;
	}

	return widget;
}

void user_interface_clear_multiplayer_game_statistics(void)
{
	g_postgame_player_count = 0;
	g_postgame_team_count = 0;
}

bool party_member_leave_pcr_callback(e_controller_index controller_index)
{
	bool immediate = false;
	user_interface_leave_squad(immediate);
	return true;
}
