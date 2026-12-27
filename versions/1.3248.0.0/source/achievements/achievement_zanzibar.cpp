#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievements/achievement_manager.h"
#include "achievement_mcc.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/terminal.h"
#include "math/real_math.h"
#include "units/units.h"

bool game_incidents_notify_map_51(long player_index, long value);

achievement_zanzibar::achievement_zanzibar(void) :
	m_look_start_time(0),
	m_part_earned(false),
	m_holiday(NONE)
{
}

/* A part of the achievement for every holiday: look at the sign from close by for half a second. */
void achievement_zanzibar::update_player(long player_index)
{
	player_datum *player = player_get(player_index);

	if (player->controller_index != NONE)
	{
		achievement_zanzibar *achievement = achievement_manager::get()->get_achievement<achievement_zanzibar>(21, player_index);

		if (achievement)
		{
			long holiday = game_time_get_holiday();

			if (holiday != _game_time_holiday_american_independence && holiday != _game_time_holiday_kenyan_independence)
			{
				if (achievement->m_holiday != holiday)
				{
					achievement->m_holiday = holiday;
					achievement->m_part_earned = false;
				}
				else if (achievement->m_part_earned)
				{
					return;
				}

				if (player->unit_index != NONE)
				{
					real_rectangle3d areas[2] =
					{
						{ -14.3077f, -12.70016f, 27.695f, 29.485f, -3.5704f, -1.7704f },
						{ 1.2077f, 3.10016f, 26.4f, 28.72f, -3.5704f, -1.7704f }
					};
					real_point3d targets[2] =
					{
						{ -13.63074f, 29.5836f, -2.63177f },
						{ 1.97074f, 28.7836f, -2.63177f }
					};
					real_point3d body_position;
					real_point3d head_position;
					real_vector3d aiming_vector;

					unit_get_body_position(player->unit_index, &body_position);
					unit_get_head_position(player->unit_index, &head_position);
					unit_get_aiming_vector(player->unit_index, &aiming_vector);
					scale_vector3d(&aiming_vector, 50.0f, &aiming_vector);

					for (long i = 0; i < 2; i++)
					{
						if (point_in_rectangle3d(&body_position, &areas[i])
							&& fast_vector_intersects_sphere(&head_position, &aiming_vector, &targets[i], 0.2f))
						{
							if (achievement->m_look_start_time == 0)
							{
								achievement->m_look_start_time = game_time_get();
							}

							if (game_ticks_to_seconds((real)(game_time_get() - achievement->m_look_start_time)) >= 0.5f
								&& game_incidents_notify_map_51(player_index, holiday))
							{
								achievement->m_part_earned = true;
								terminal_printf(global_real_argb_red, "get zanzibar achievement part: %i", holiday);
							}

							return;
						}
					}

					achievement->m_look_start_time = 0;
				}
			}
		}
	}
}

void achievement_zanzibar::handle_event(s_achievement_event const *event)
{
}

/* The program has all of these. */
template achievement_e_e_e *achievement_manager::get_achievement<achievement_e_e_e>(long, long);
template achievement_hi_ben *achievement_manager::get_achievement<achievement_hi_ben>(long, long);
template achievement_hippo *achievement_manager::get_achievement<achievement_hippo>(long, long);
template achievement_sid_graffiti *achievement_manager::get_achievement<achievement_sid_graffiti>(long, long);
template achievement_smiling_face *achievement_manager::get_achievement<achievement_smiling_face>(long, long);
template achievement_why_am_i_here *achievement_manager::get_achievement<achievement_why_am_i_here>(long, long);
template achievement_zanzibar *achievement_manager::get_achievement<achievement_zanzibar>(long, long);
