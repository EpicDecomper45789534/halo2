#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "memory/data.h"

#include "game/game_time.h"
#include "physics/havok_component.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_component.cpp"
static real const k_havok_component_velocity_clipping_time = 0.35f;
#define IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(tick) ((game_time_get() - (tick)) < game_seconds_to_ticks_round(k_havok_component_velocity_clipping_time))

void havok_components_initialize_for_new_map()
{
	data_make_valid(g_havok_component_data);
}

bool c_havok_component::is_last_velocity_clipping_active() const
{
	return IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick);
}

real c_havok_component::get_last_velocity_clipped_change_in_speed() const
{
	match_assert(THIS_FILE, 967, is_last_velocity_clipping_active());
	return m_last_velocity_clipped_change_in_speed;
}
