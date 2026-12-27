#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "memory/bitstream.h"
#include "models/model_definitions.h"
#include "networking/network_utilities.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/game_interface/simulation_game_vehicles.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_vehicles.cpp"

/* ---------- types */

struct s_simulation_vehicle_creation_data
{
	s_simulation_object_creation_data object_creation;
	string_id variant_name;
};

struct s_simulation_vehicle_state_data
{
	s_simulation_object_state_data object_state;
};

/* ---------- globals */

c_simulation_vehicle_entity_definition g_simulation_vehicle_entity_definition;

/* ---------- public code */

long c_simulation_vehicle_entity_definition::state_data_size()
{
	return sizeof(s_simulation_vehicle_state_data);
}

unsigned long c_simulation_vehicle_entity_definition::handle_object_update(
	long vehicle_index,
	unsigned long update_mask,
	long state_data_size,
	void *state_data)
{
	s_simulation_vehicle_state_data *vehicle_state_data = (s_simulation_vehicle_state_data *)state_data;
	unsigned long valid_update_mask = 0;
	unsigned long object_update_mask;

	match_assert(THIS_FILE, 176, (update_mask & ~MASK(k_simulation_vehicle_update_flag_count))==0);
	match_assert(THIS_FILE, 177, state_data_size==sizeof(struct s_simulation_vehicle_state_data));
	match_assert(THIS_FILE, 178, state_data);

	object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);
	valid_update_mask |= object_handle_update(vehicle_index, object_update_mask, &vehicle_state_data->object_state);

	return valid_update_mask;
}
