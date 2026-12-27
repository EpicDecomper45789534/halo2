#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievements/achievement_manager.h"
#include "game/game.h"
#include "objects/objects.h"
#include "units/units.h"

long vehicle_get_driver(long vehicle_index);

struct s_achievement_event_vehicle_entry : s_achievement_event
{
	s_achievement_event_vehicle_entry(long vehicle_index, long player_index) :
		s_achievement_event((e_achievement_event_type)16),
		vehicle_index(vehicle_index),
		player_index(player_index)
	{
	}

	long vehicle_index;
	long player_index;
};

achievement_manager *achievement_manager::get(void)
{
	return m_singleton;
}

void achievement_handle_vehicle_entry(long unit_index, long vehicle_index)
{
	if (game_is_campaign())
	{
		unit_datum *unit = unit_try_and_get(unit_index);
		if (unit && unit->unit.player_index != NONE && object_get_type(vehicle_index) == _object_type_vehicle
			&& vehicle_get_driver(vehicle_index) == unit_index)
		{
			s_achievement_event_vehicle_entry event(vehicle_index, unit->unit.player_index);
			achievement_manager::get()->handle_event(&event, unit->unit.player_index);
		}
	}
}
