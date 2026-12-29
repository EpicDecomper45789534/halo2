/* ---------- headers */

#include "cseries/cseries.h"
#include "items/equipment.h"
#include "sound/game_sound.h"

/* ---------- code */

void equipment_place(long equipment_index, struct scenario_equipment_datum *scenario_equipment)
{
	struct item_datum *equipment = equipment_get(equipment_index);

	SET_FLAG(equipment->object.flags, _object_at_rest_bit, TEST_FLAG(scenario_equipment->object.misc_flags, _equipment_created_at_rest_bit));
	SET_FLAG(equipment->object.flags, _object_cannot_be_garbage_bit, TRUE);
	SET_FLAG(equipment->object.flags, _object_shadowless_bit, TRUE);
	SET_FLAG(equipment->item.flags, _item_does_not_accelerate_bit, !TEST_FLAG(scenario_equipment->object.misc_flags, _equipment_does_accelerate_bit));

	if (!TEST_FLAG(scenario_equipment->object.misc_flags, _equipment_created_at_rest_bit))
	{
		equipment->object.position.z += 0.05f;
	}
}

void equipment_handle_pickup(long equipment_index)
{
	struct item_datum const *equipment = equipment_get(equipment_index);
	struct equipment_definition const *definition = equipment_definition_get(equipment->definition_index);

	if (definition->equipment.pickup_sound.index != NONE)
	{
		unspatialized_impulse_sound_new(definition->equipment.pickup_sound.index, 1.0f);
	}
}

void equipment_definition_handle_pickup(long equipment_definition_index)
{
	struct equipment_definition const *equipment_definition = equipment_definition_get(equipment_definition_index);

	if (equipment_definition->equipment.pickup_sound.index != NONE)
	{
		unspatialized_impulse_sound_new(equipment_definition->equipment.pickup_sound.index, 1.0f);
	}
}
