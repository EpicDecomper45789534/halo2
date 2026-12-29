#ifndef __HUD_H__
#define __HUD_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/hud_definitions.h"

/* ---------- types */

struct hud_scripted_globals_definition
{
	boolean show_hud;
	boolean show_hud_help_text;
	byte pad[2];
};

/* ---------- prototypes */

void hud_initialize(void);
void hud_dispose(void);
void hud_initialize_for_new_map(void);
void hud_dispose_from_old_map(void);
void hud_update(void);
void hud_draw_screen(void);
boolean scripted_show_hud(boolean show);
boolean scripted_show_hud_help_text(boolean show);
word *hud_get_item_string(long index);
void hud_picked_up_grenade(short local_player_index, long grenade_type);
void hud_picked_up_ammunition(short local_player_index, long weapon_definition_index, short rounds);
void hud_picked_up_weapon(short local_player_index, long weapon_definition_index);
void hud_picked_up_powerup(short local_player_index, long equipment_definition_index);
void hud_load(boolean loading);
void hud_autosave(boolean saving);

/* ---------- globals */

extern struct hud_scripted_globals_definition *hud_scripted_globals;
void numeric_countdown_timer_update(void);

#endif
