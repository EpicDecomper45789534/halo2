#include "mcc/vista.h"

/*
NETWORK_GAME_DEFINITIONS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine_util.h"
#include "game/multiplayer_game_hopper.h"
#include "game/players.h"
#include "interface/user_interface_controller.h"
#include "memory/bitstream.h"
#include "memory/static_arrays.h"
#include "networking/logic/logic_matchmaking_composition.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_team_picker.h"
#include "networking/network_utilities.h"
#include "networking/session/network_session.h"
#include "networking/transport/transport.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "text/unicode.h"

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\network_game_definitions.cpp"

/* ---------- prototypes */

long bit_count_from_max_count(long max_count);

/* ---------- public code */

long bit_count_from_max_count(long max_count)
{
	long bit_count = 0;

	while ((1 << bit_count) - 1 < max_count)
	{
		bit_count++;
	}

	return bit_count;
}

/* Without matchmaking nobody fills in the players any more, so little is left of this. */
