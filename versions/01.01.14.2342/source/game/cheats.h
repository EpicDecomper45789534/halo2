#ifndef __CHEATS_H__
#define __CHEATS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct cheat_globals
{
	boolean deathless_player;
	boolean jetpack;
	boolean infinite_ammo;
	boolean bump_possession;
	boolean super_jump;
	boolean reflexive_damage_effects;
	boolean medusa;
	boolean omnipotent;
	boolean controller_enabled;
	boolean bottomless_clip;
};

/* ---------- prototypes */

void cheats_initialize(void);
void cheats_dispose(void);
void cheats_initialize_for_new_map(void);
void cheats_dispose_from_old_map(void);
void cheats_update(void);
void cheats_load(void);
void cheat_active_camouflage_local_player(short local_player_index);
void cheat_teleport_to_camera(void);
void cheat_active_camouflage(void);
void cheat_all_weapons(void);
void cheat_all_powerups(void);
void cheat_all_vehicles(void);

/* ---------- globals */

extern struct cheat_globals cheat;

#endif
