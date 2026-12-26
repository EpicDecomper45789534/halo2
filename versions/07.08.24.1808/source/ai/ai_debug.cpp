/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"

/* ---------- globals */

ai_debug_state ai_debug;

/* ---------- public code */

void ai_debug_initialize(void)
{
	csmemset(&ai_debug, 0, sizeof(ai_debug));
	ai_debug.selected_actor_index = NONE;
	ai_debug.selected_clump_index = NONE;
	ai_debug.selected_squad_index = NONE;
	ai_debug.selected_zone_index = NONE;
	ai_debug.render_link_specific = NONE;
	ai_debug.current_render_id = 1;
	ai_debug.render = true;
	ai_debug.render_sectors_max = NONE;
	ai_debug.render_sectors_min = NONE;
	ai_debug.break_on_vocalization = (string_id)NONE;
}
