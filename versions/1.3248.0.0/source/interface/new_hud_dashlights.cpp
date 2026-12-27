#include "mcc/vista.h"

/*
NEW_HUD_DASHLIGHTS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "game/game_time.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/new_hud.h"
#include "interface/new_hud_dashlights.h"
#include "interface/new_hud_definitions.h"
#include "interface/new_hud_draw.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "render/render.h"
#include "sound/game_sound.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\new_hud_dashlights.cpp"

static real const k_dashlight_pulse_duration = 0.5f;
static real const k_dashlight_fade_duration = 0.66f;

/* ---------- public code */

void new_hud_update_user_dashlights(long user_index)
{
	s_new_hud_persistent_user_state *user_state = new_hud_get_persistent_user_state(user_index);

	for (long dashlight_index = 0; dashlight_index < k_hud_dashlight_count; dashlight_index++)
	{
		s_new_hud_persistent_dashlight_state *state = &user_state->dashlights[dashlight_index];

		if (state->pulse_ticks > 0)
		{
			state->pulse_ticks--;
			if (state->pulse_ticks == 0)
			{
				state->pulse_count--;
				if (state->pulse_count > 0)
				{
					state->pulse_ticks = (char)game_seconds_to_ticks_round(k_dashlight_pulse_duration);
				}
				else
				{
					state->fade_ticks = (char)game_seconds_to_ticks_round(k_dashlight_fade_duration);
				}
			}
			else if (state->fade_ticks != 0)
			{
				state->fade_ticks += 2;
				if (game_ticks_to_seconds((real)state->fade_ticks) > k_dashlight_fade_duration)
				{
					state->fade_ticks = 0;
				}
			}
		}
		else if (state->fade_ticks > 0)
		{
			state->fade_ticks--;
		}
	}
}
