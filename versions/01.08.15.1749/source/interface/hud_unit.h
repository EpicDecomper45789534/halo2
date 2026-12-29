#ifndef __HUD_UNIT_H__
#define __HUD_UNIT_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct player_datum;

void unit_hud_shield_meter_mapper_init(void);
void hud_initialize_unit_interface(void);
void hud_initialize_unit_interface_for_new_map(void);
void hud_dispose_unit_interface_from_old_map(void);
void hud_dispose_unit_interface(void);
void scripted_hud_show_health(boolean show);
void scripted_hud_blink_health(boolean blink);
void scripted_hud_show_shield(boolean show);
void scripted_hud_blink_shield(boolean blink);
void scripted_hud_show_motion_sensor(boolean show);
void scripted_hud_blink_motion_sensor(boolean blink);
void hud_play_unit_sounds(struct player_datum *player, boolean show_hud);
void hud_fix_unit_data(short old_local_player_index, short new_local_player_index);
void hud_render_damage_indicators(short local_player_index);
void hud_tick_shield(long player_index, real amount);
void hud_update_unit(void);
void hud_tick_shield(long player_index, real amount);
void hud_render_unit_interface(struct player_datum *player);

#endif
