#include "mcc/vista.h"

/*
HUD_MESSAGING.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cutscene/cinematics.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_messaging.h"
#include "interface/hud_messaging_definitions.h"
#include "interface/new_hud.h"
#include "interface/new_hud_definitions.h"
#include "interface/user_interface_text.h"
#include "items/item_definitions.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\hud_messaging.cpp"

enum
{
	k_max_text_messages = 4,
	k_max_message_length = 63,
	k_max_state_text_panels = 7,
	k_hud_custom_message_length = 255,
	k_seconds_per_minute = 60,
	k_vertices_per_character = 6 /* two triangles */
};

enum
{
	_hud_message_type_text = 0,
	_hud_message_type_icon
};

/* ---------- types */

struct hud_message
{
	long time;
	wchar_t msg[k_max_message_length];
	bool valid;
	byte magic_number;
	bool is_item_message;
	bool frozen;
	short quantity;
};

union hud_state_message_info
{
	icon_hud_element_definition const *icon;
	struct
	{
		short string_index;
		bool uses_scenario_names;
	} text;
};

struct hud_state_message
{
	wchar_t message_buffer[k_hud_custom_message_length + 1];
	hud_state_message_info text;
	hud_state_message_info info[k_max_state_text_panels];
	hud_state_message_definition *state_message;
	bool valid;
	byte is_text_flags;
	short age;
	long state_id;
};

struct hud_messaging_datum
{
	hud_message messages[k_max_text_messages];
	hud_state_message state_message;
	short first_message;
	bool leave_first_line_blank;
	bool custom_message;
	hud_message primary_message;
	long primary_message_time;
	long primary_message_duration;
};

struct hud_objective_message
{
	hud_state_message_definition *message;
	short uptime;
	short pad;
};

struct hud_timer_data_definition
{
	long reference_time;
	short ticks;
	short flash_cutoff;
	point2d position;
	short corner;
	bool paused;
	bool enabled;
};

struct hud_messaging_globals_definition
{
	hud_messaging_datum message_data[k_number_of_users];
	long flash_start_time;
	bool use_flash;
	byte magic_number;
	byte pad[3];
	hud_state_message_definition *help_message;
	hud_objective_message objective;
	hud_timer_data_definition timer;
};

/* ---------- globals */

static hud_messaging_globals_definition *hud_messaging_globals;

/* ---------- code */

void hud_print_message(long user_index, string_id id)
{
	c_static_wchar_string<512> string;

	hud_get_string(id, &string);
	hud_print_message_from_buffer(user_index, string);
}

void hud_print_message_from_buffer(long user_index, wchar_t const *text);

void hud_broadcast_team_message(long victim_player_index, wchar_t const *message)
{
	if (game_is_multiplayer())
	{
		player_datum *player = player_get(victim_player_index);
		long user_index;

		for (user_index = 0; user_index < k_number_of_users; user_index++)
		{
			long player_index = player_index_from_user_index(user_index);

			if (player_index != NONE)
			{
				player_datum *other_player = player_get(player_index);

				if (other_player->configuration.team_index == player->configuration.team_index)
				{
					hud_print_message_from_buffer(user_index, message);
				}
			}
		}
	}
}
