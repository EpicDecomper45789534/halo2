#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "saved_games/determinism_debug/determinism_debug_consumer_effects.h"
#include "../../effects/effect_data.h"

/* ---------- code */

bool c_game_state_consumer_effects::next(void *iterator)
{
	return c_game_state_consumer_datum_array<effect_datum>::next_in_range(iterator, 0, 256);
}

bool c_game_state_consumer_effect_locations::next(void *iterator)
{
	return c_game_state_consumer_datum_array<effect_location_datum>::next_in_range(iterator, 0, 512);
}
