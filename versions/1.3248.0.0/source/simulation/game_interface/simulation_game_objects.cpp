#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_engine.h"
#include "items/items.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "networking/network_event.h"
#include "objects/damage.h"
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/simulation.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_type_collection.h"
#include "simulation/simulation_world.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_objects.cpp"

enum
{
	k_object_constraint_count = 16,
	k_maximum_number_of_model_states = 12
};

/* ---------- globals */

static long const k_object_region_state_size_bits = 3;
static long const k_object_constraint_count_bit_count = 5;
static real const k_object_translational_velocity_magnitude_maximum = 350.0f;
static real const k_object_translational_velocity_magnitude_minimum = 0.03f;
static real const k_object_angular_velocity_magnitude_maximum = 30.0f;
static real const k_object_angular_velocity_magnitude_minimum = 0.03f;
static real const k_object_body_vitality_maximum = 1.0f;
static real const k_object_body_vitality_minimum = -1.0f;
static real const k_object_shield_vitality_maximum = 3.0f;
static real const k_object_shield_vitality_minimum = 0.0f;
static real const k_object_scale_maximum = 10.0f;

/* ---------- public code */

bool c_simulation_object_entity_definition::object_setup_placement_data(s_simulation_object_creation_data const *object_creation_data, s_simulation_object_state_data const *object_state_data, unsigned long *initial_update_mask, object_placement_data *placement_data)
{
	bool setup_placement = false;

	match_assert(THIS_FILE, 622, object_creation_data);
	match_assert(THIS_FILE, 623, placement_data);

	if (object_creation_data->scenario_datum_index != NONE)
	{
		/* scenario objects are placed from their scenario datum */
	}
	else
	{
		object_placement_data_new(placement_data, object_creation_data->object_definition_index, NONE, NULL);
		SET_BIT(placement_data->flags, _new_object_exact_placement_bit, true);
		SET_BIT(placement_data->flags, _new_object_disable_automatic_deletion_bit, true);
		placement_data->emblem_info = object_creation_data->emblem_info;

		if (TEST_BIT(*initial_update_mask, _simulation_object_update_position_bit))
		{
			placement_data->position = object_state_data->position;
			SET_BIT(*initial_update_mask, _simulation_object_update_position_bit, false);
		}
		if (TEST_BIT(*initial_update_mask, _simulation_object_update_forward_and_up_bit))
		{
			placement_data->forward = object_state_data->forward;
			placement_data->up = object_state_data->up;
			SET_BIT(*initial_update_mask, _simulation_object_update_forward_and_up_bit, false);
		}
		if (TEST_BIT(*initial_update_mask, _simulation_object_update_scale_bit))
		{
			placement_data->scale = object_state_data->scale;
			SET_BIT(*initial_update_mask, _simulation_object_update_scale_bit, false);
		}
		if (TEST_BIT(*initial_update_mask, _simulation_object_update_translational_velocity_bit))
		{
			placement_data->translational_velocity = object_state_data->translational_velocity;
			SET_BIT(*initial_update_mask, _simulation_object_update_translational_velocity_bit, false);
		}
		if (TEST_BIT(*initial_update_mask, _simulation_object_update_angular_velocity_bit))
		{
			placement_data->angular_velocity = object_state_data->angular_velocity;
			SET_BIT(*initial_update_mask, _simulation_object_update_angular_velocity_bit, false);
		}

		setup_placement = true;
	}

	return setup_placement;
}

void c_simulation_object_entity_definition::object_calculate_update_requirements(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *out_minimum_required_bits)
{
	long minimum_required_bits = LONG_MAX;
	unsigned long update_mask = update_data->update_mask;

	if (TEST_BIT(update_mask, _simulation_object_update_position_bit))
	{
		long required_bits = 58;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_forward_and_up_bit))
	{
		long required_bits = 31;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_scale_bit))
	{
		long required_bits = 17;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_translational_velocity_bit) || TEST_BIT(update_mask, _simulation_object_update_angular_velocity_bit))
	{
		long required_bits = 33;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_body_vitality_bit))
	{
		long required_bits = 19;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_shield_vitality_bit))
	{
		long required_bits = 19;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_dead_bit))
	{
		long required_bits = 11;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_region_state_bit))
	{
		long required_bits = 14;
		required_bits += k_object_region_state_size_bits * MAXIMUM_REGIONS_PER_MODEL;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}
	if (TEST_BIT(update_mask, _simulation_object_update_constraints_bit))
	{
		long required_bits = 15;
		required_bits += 2 * k_object_constraint_count;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}

	if (minimum_required_bits == LONG_MAX)
	{
		minimum_required_bits = 0;
	}

	*out_minimum_required_bits = minimum_required_bits;
}
