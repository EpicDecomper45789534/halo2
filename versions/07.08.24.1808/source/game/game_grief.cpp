/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "game/game_grief.h"
#include "game/players.h"
#include "interface/user_interface_controller.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "memory/data.h"
#include "networking/network_configuration.h"
#include "saved_games/player_profile.h"

/* ---------- constants */

enum
{
	k_maximum_game_grief_users = 1
};

/* ---------- types */

struct s_game_grief_user
{
	unsigned long last_betrayal_time;
	unsigned long last_ejection_time;
	long profile_index;
	unsigned long last_update_time;
};

struct s_game_grief_globals
{
	s_game_grief_user users[k_maximum_game_grief_users];
};

/* ---------- prototypes */

static s_game_grief_user *game_grief_get_user_from_player_index(long player_index);
static s_game_grief_user *game_grief_get_user_from_profile_index(long profile_index);

/* ---------- globals */

s_game_grief_globals game_grief_globals;

/* ---------- public code */

void game_grief_initialize(void)
{
	csmemset(&game_grief_globals, 0, sizeof(game_grief_globals));

	for (long user_index = 0; user_index < k_maximum_game_grief_users; user_index++)
	{
		game_grief_globals.users[user_index].profile_index = NONE;
	}
}

void game_grief_dispose(void)
{
}

void game_grief_update(void)
{
}

void game_grief_record_betrayal(long betraying_player_index)
{
	s_game_grief_user *user_data = game_grief_get_user_from_player_index(betraying_player_index);

	if (user_data)
	{
		user_data->last_betrayal_time = system_milliseconds();

		long betrayal_count = (long)global_preferences_get_betrayal_count();
		betrayal_count += 1.0f;
		global_preferences_set_betrayal_count((real)betrayal_count);
	}

	console_printf("local absolute player %d betrayed!", DATUM_INDEX_TO_ABSOLUTE_INDEX(betraying_player_index));
}

void game_grief_record_betrayal_assist(long player_index)
{
	s_game_grief_user *user_data = game_grief_get_user_from_player_index(player_index);

	if (user_data)
	{
		user_data->last_betrayal_time = system_milliseconds();

		long betrayal_count = (long)global_preferences_get_betrayal_count();
		global_preferences_set_betrayal_count((real)betrayal_count);
	}

	console_printf("local absolute player %d betrayed-by-assist!", DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index));
}

void game_grief_record_ejection(long ejecting_player_index)
{
	s_game_grief_user *user_data = game_grief_get_user_from_player_index(ejecting_player_index);

	if (user_data)
	{
		long eviction_count = global_preferences_get_eviction_count();

		user_data->last_ejection_time = system_milliseconds();
		eviction_count++;
		global_preferences_set_eviction_count(eviction_count);
	}

	console_printf("ejection recorded for player %d", DATUM_INDEX_TO_ABSOLUTE_INDEX(ejecting_player_index));
}

bool game_grief_can_eject(long player_index)
{
	bool ejection_enabled = false;

	return ejection_enabled;
}

/* ---------- private code */

static s_game_grief_user *game_grief_get_user_from_player_index(long player_index)
{
	s_game_grief_user *user = NULL;

	if (player_index != NONE)
	{
		player_datum *player = DATUM_GET(player_data, player_index, player_datum);
		if (player->controller_index != NONE)
		{
			s_player_profile profile;
			long profile_index;

			user_interface_controller_get_player_profile(player->controller_index, &profile, &profile_index);
			user = game_grief_get_user_from_profile_index(profile_index);
		}
	}

	return user;
}

static s_game_grief_user *game_grief_get_user_from_profile_index(long profile_index)
{
	s_game_grief_user *user = &game_grief_globals.users[0];

	return user;
}
