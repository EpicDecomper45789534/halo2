#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "items/items.h"
#include "memory/bitstream.h"
#include "networking/network_utilities.h"
#include "objects/objects.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_items.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_items.cpp"

/* ---------- globals */

c_simulation_item_entity_definition g_simulation_item_entity_definition;

/* ---------- public code */

long c_simulation_item_entity_definition::state_data_size()
{
	return sizeof(s_simulation_item_state_data);
}

unsigned long c_simulation_item_entity_definition::handle_object_update(long item_index, unsigned long update_mask, long state_data_size, void *state_data)
{
	s_simulation_item_state_data *item_state_data = (s_simulation_item_state_data *)state_data;
	object_datum *object = object_get(item_index);
	unsigned long valid_update_mask = 0;

	match_assert(THIS_FILE, 142, (update_mask & ~MASK(k_simulation_item_update_flag_count))==0);
	match_assert(THIS_FILE, 143, state_data_size==sizeof(struct s_simulation_item_state_data));
	match_assert(THIS_FILE, 144, state_data);

	unsigned long object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);
	valid_update_mask |= object_handle_update(item_index, object_update_mask, &item_state_data->object_state);

	if (TEST_BIT(update_mask, _simulation_item_update_at_rest_bit))
	{
		if (object->object.physics_flags.test(_object_at_rest_bit) != item_state_data->at_rest)
		{
			item_state_data->at_rest = object->object.physics_flags.test(_object_at_rest_bit);
			SET_BIT(valid_update_mask, _simulation_item_update_at_rest_bit, true);
		}
	}

	return valid_update_mask;
}
