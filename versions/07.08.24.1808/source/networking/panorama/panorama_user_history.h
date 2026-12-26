#ifndef __PANORAMA_USER_HISTORY_H__
#define __PANORAMA_USER_HISTORY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "main/levels.h"

/* ---------- forward declarations */

struct s_game_variant;

/* ---------- types */

/* The names of the class and its functions are ours. */
class c_panorama_user_history
{
public:
	bool add_campaign_map(e_map_id map_id, short difficulty, short *lowest_difficulty);
	void add_multiplayer_map(e_map_id map_id, s_game_variant const *game_variant, bool *all_maps_played, bool *all_variants_played);
};

/* ---------- prototypes */

c_panorama_user_history *user_interface_controller_get_user_history(void);

#endif // __PANORAMA_USER_HISTORY_H__
