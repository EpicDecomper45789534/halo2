#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_creatures.h"
#include "ai/ai_flocks.h"
#include "ai/ai_reference_frame.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/props.h"
#include "ai/squads.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "items/projectiles.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/damage_effect_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "physics/character_physics_mode_ground.h"
#include "render/render_debug.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\swarms.cpp"

enum
{
	k_maximum_swarm_spawners = 5,
	k_default_swarm_count = 10
};

static real const k_swarm_jump_ideal_velocity = 0.9f;
static real const k_swarm_jump_max_velocity = 2.7f;
static real const k_spawner_creation_delay_min = 0.1f;
static real const k_spawner_creation_delay_max = 0.5f;

/* ---------- macros */

#define CREATURE_GET_SWARM_STATE(creature_index, creature) \
	((creature)->creature.ai_state_type == _ai_creature_state_swarm \
		? (swarm_creature_state *)OBJECT_HEADER_BLOCK_GET((creature_index), (creature), &(creature)->creature.ai_state_storage) \
		: NULL)

/* ---------- types */

struct s_swarm_spawner
{
	long object_index;
	short node_index;
	real_matrix4x3 local_transform;
	long character_definition_index;
	real velocity_min;
	real velocity_max;
	long swarm_index;
	short remaining_count;
	short ticks_until_next_creation;
};

/* ---------- prototypes */

static void initialize_creature_state(swarm_creature_state *creature_state);
static bool swarm_add_creature(long swarm_index, long creature_index);
static bool swarm_remove_creature(long swarm_index, long creature_index, bool allow_creature_delete, bool allow_actor_delete);
bool swarm_target_get_info(short target_type, long target_index, long *object_index, real_point3d *position, real_point3d *head_position);
void creature_generate_up_vector(long creature_index, swarm_creature_state *creature_state);
bool swarm_creature_infect(long creature_index, long object_index, object_marker const *marker, real_vector3d const *forward_ref);
bool swarm_action_execute_command_script(long actor_index, long creature_index, real_vector3d *facing_direction, real_vector3d *throttle);
void creature_state_refresh(long creature_index, swarm_creature_state *creature_state);
void swarm_freeze_creature(long creature_index);
bool swarm_creature_moving_jump(long creature_index, real ideal_velocity, real max_velocity, real_point3d const *target_position, real_vector3d *jump_velocity);
void swarm_spawner_new_at_index(long character_definition_index, short count, long object_index, short node_index, real velocity_min, real velocity_max, real_matrix4x3 *local_transform, short spawner_index);
bool swarm_spawner_starting_location_new(actor_starting_location_definition *starting_location, long object_index, short node_index, real_matrix4x3 *local_transform);
void swarm_spawner_accelerate_creature(short spawner_index, long creature_index);
static void swarm_spawner_end(short spawner_index);

/* ---------- globals */

s_data_array *swarm_data;
s_swarm_spawner *g_swarm_spawners;

char *swarm_action_names[k_swarm_action_count] =
{
	"none",
	"attack target",
	"swarm target",
	"hound",
	"attached to enemy",
	"infect",
	"scatter",
	"obey"
};

/* ---------- code */

void swarms_initialize(void)
{
	swarm_data = data_new("swarm", k_maximum_swarms_per_map, sizeof(swarm_datum), 0, THIS_FILE, 91, (c_allocation_base *)g_gamestate_allocation);
	match_assert(THIS_FILE, 92, swarm_data);
	g_swarm_spawners = (s_swarm_spawner *)game_state_malloc("swarm_spawner", NULL, sizeof(s_swarm_spawner) * k_maximum_swarm_spawners);
	match_assert(THIS_FILE, 95, g_swarm_spawners);

	for (short spawner_index = 0; spawner_index < k_maximum_swarm_spawners; spawner_index++)
	{
		s_swarm_spawner *spawner = &g_swarm_spawners[spawner_index];
		spawner->remaining_count = 0;
		spawner->object_index = NONE;
	}
}

void swarms_initialize_for_new_map(void);

void swarms_dispose_from_old_map(void);

long swarm_place(
	long character_definition_index,
	actor_starting_location_definition *starting_location)
{
	struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, character_definition_index);
	character_general_properties *general_properties = character_definition_general_properties_get(character_definition_index);
	long swarm_index = NONE;

	match_assert(THIS_FILE, 162, general_properties);

	if (TEST_BIT(general_properties->flags, _character_general_swarm_bit) && match_assert_return(THIS_FILE, 166, character_definition)->creature_reference.index != NONE)
	{
		swarm_index = datum_new(swarm_data);
		if (swarm_index != NONE)
		{
			swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);
			short swarm_count = k_default_swarm_count;
			long creature_definition_index = character_definition->creature_reference.index;

			swarm->actor_index = NONE;
			swarm->first_swarm_creature_index = NONE;
			swarm->member_count = 0;
			swarm->original_member_count = 0;
			swarm->swarm_center = *global_origin3d;
			swarm->num_killed = 0;
			swarm->anchor = *global_origin3d;
			swarm->anchor_valid = false;
			swarm->connected_to_spawner = true;

			if (starting_location->swarm_count > 0)
			{
				swarm_count = starting_location->swarm_count;
			}

			for (short placement_index = 0; placement_index < swarm_count; placement_index++)
			{
				if (swarm_create_creature(swarm_index, character_definition_index, creature_definition_index, starting_location, placement_index == 0) != NONE)
				{
				}
				else
				{
					error(_error_category_ai, _error_silent, "AI WARNING: Unable to create creature for swarm!");
				}
			}

			if (swarm->member_count <= 0)
			{
				swarm_delete(swarm_index);
				swarm_index = NONE;
			}
			else
			{
				swarm->original_member_count = swarm->member_count;
			}
		}
	}

	return swarm_index;
}

long swarm_create_creature(
	long swarm_index,
	long character_definition_index,
	long creature_definition_index,
	actor_starting_location_definition *starting_location,
	bool place_exactly)
{
	long creature_index;
	object_placement_data placement_data;
	bool success;

	creature_index = NONE;
	success = false;

	object_placement_data_new(&placement_data, creature_definition_index, NONE, NULL);
	ai_point_get_position(&starting_location->position, &placement_data.position);

	if (TEST_BIT(starting_location->flags, _actor_swarm_lock_on_position_bit))
	{
		vectors3d_from_euler_angles2d(&placement_data.forward, &placement_data.up, &starting_location->facing_angles);
	}
	else
	{
		real_vector3d forward;
		real facing_angle = _real_random_range(get_random_seed_address(), "swarm-place-random-facing", THIS_FILE, 243, -_pi, _pi);

		vector3d_from_angle(&forward, facing_angle);

		if (TEST_BIT(starting_location->flags, _actor_infection_form_explode_bit))
		{
			real velocity = _real_random_range(get_random_seed_address(), "swarm-exploding-placement-velocity", THIS_FILE, 249, 2.0f, 3.0f);
			real pitch_angle = _real_random_range(get_random_seed_address(), "swarm-exploding-placement-pitch", THIS_FILE, 250, k_degrees_to_radians * 15.0f, 0.5f * _pi);
			real_vector3d right_vector;

			placement_data.forward = forward;
			cross_product3d(&forward, global_up3d, &right_vector);
			rotate_vector_about_axis(&forward, &right_vector, sine(pitch_angle), cosine(pitch_angle));
			point_from_line3d(&placement_data.position, &forward, 0.1f, &placement_data.position);
			point_from_line3d(&placement_data.position, global_up3d, 0.1f, &placement_data.position);
			scale_vector3d(&forward, velocity, &placement_data.translational_velocity);
		}
		else
		{
			if (!place_exactly)
			{
				real_vector3d offset;
				offset.i = _real_random_range(get_random_seed_address(), "random-swarm-member-placement", THIS_FILE, 265, -0.5f, 0.5f);
				offset.j = _real_random_range(get_random_seed_address(), "random-swarm-member-placement", THIS_FILE, 266, -0.5f, 0.5f);
				offset.k = 0.0f;

				point_from_line3d(&placement_data.position, &offset, 1.0f, &placement_data.position);
			}

			placement_data.forward = forward;
		}
	}

	if (starting_location->variant_name == _string_id_empty_string)
	{
		placement_data.variant_name = actor_select_character_variant(character_definition_index);
	}
	else
	{
		placement_data.variant_name = starting_location->variant_name;
	}
	placement_data.ai_state_type = _ai_creature_state_swarm;
	placement_data.ai_state_size = sizeof(swarm_creature_state);

	creature_index = object_new(&placement_data);
	if (creature_index != NONE)
	{
		creature_datum *creature = creature_get(creature_index);
		swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

		if (creature_state != NULL)
		{
			initialize_creature_state(creature_state);

			if (swarm_add_creature(swarm_index, creature_index))
			{
				creature_state_refresh(creature_index, creature_state);
				success = true;
			}
		}

		if (!success)
		{
			object_delete(creature_index);
			creature_index = NONE;
		}
	}

	return creature_index;
}

static void initialize_creature_state(swarm_creature_state *creature_state)
{
	creature_state->flags = 0;
	creature_state->actor_index = NONE;
	creature_state->combat_target_prop_index = NONE;
	creature_state->next_swarm_creature_index = NONE;
	creature_state->surface_index = NONE;
	creature_state->swarm_index = NONE;
	creature_state->position = *global_origin3d;
	creature_state->infection_target_pref_index = NONE;
	creature_state->centering = false;
	perlin_state_reset(&creature_state->perlin);
}

void actor_attach_swarm(long actor_index, long swarm_index);

void actor_detach_swarm(long actor_index);

void swarm_delete(long swarm_index)
{
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);

	if (swarm->member_count > 0)
	{
		while (swarm->first_swarm_creature_index != NONE)
		{
			swarm_remove_creature(swarm_index, swarm->first_swarm_creature_index, true, false);
		}
	}

	if (swarm->actor_index != NONE)
	{
		actor_datum *actor = DATUM_GET(actor_data, swarm->actor_index, actor_datum);
		if (actor->meta.swarm_index == swarm_index)
		{
			actor->meta.swarm_index = NONE;
		}
	}

	if (swarm->connected_to_spawner)
	{
		for (short spawner_index = 0; spawner_index < k_maximum_swarm_spawners; spawner_index++)
		{
			s_swarm_spawner *spawner = &g_swarm_spawners[spawner_index];
			if (spawner->swarm_index == swarm_index)
			{
				spawner->swarm_index = NONE;
			}
		}
	}

	datum_delete(swarm_data, swarm_index);
}

void swarm_kill(long swarm_index, bool silent);

static bool swarm_add_creature(long swarm_index, long creature_index)
{
	bool result = false;
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);
	creature_datum *creature = creature_get(creature_index);
	swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

	if (creature_state != NULL && creature_state->swarm_index == NONE)
	{
		creature_state->next_swarm_creature_index = swarm->first_swarm_creature_index;
		swarm->first_swarm_creature_index = creature_index;
		creature_state->swarm_index = swarm_index;
		creature_state->actor_index = swarm->actor_index;
		creature_set_actively_controlled(creature_index, true);
		swarm->member_count++;
		result = true;
	}

	return result;
}

static bool swarm_remove_creature(long swarm_index, long creature_index, bool allow_creature_delete, bool allow_actor_delete)
{
	bool found = false;
	long *swarm_creature_index;
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);
	swarm_creature_index = &swarm->first_swarm_creature_index;

	while (*swarm_creature_index != NONE)
	{
		creature_datum *creature = creature_get(*swarm_creature_index);
		swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(*swarm_creature_index, creature);

		if (creature_state != NULL)
		{
			if (*swarm_creature_index == creature_index)
			{
				*swarm_creature_index = creature_state->next_swarm_creature_index;
				creature_set_actively_controlled(creature_index, false);
				found = true;
				break;
			}
			else
			{
				swarm_creature_index = &creature_state->next_swarm_creature_index;
			}
		}
		else
		{
			break;
		}
	}

	if (found)
	{
		creature_datum *creature = creature_get(creature_index);
		swarm_creature_state *creature_state = CREATURE_GET_SWARM_STATE(creature_index, creature);

		if (allow_creature_delete)
		{
			clump_handle_deleted_object(creature_index);
			object_delete(creature_index);
		}
		if (creature_state != NULL)
		{
			creature_state->swarm_index = NONE;
			creature_state->actor_index = NONE;
			creature_state->next_swarm_creature_index = NONE;
		}

		swarm->member_count--;
		if (swarm->member_count == 0 && allow_actor_delete)
		{
			if (swarm->actor_index != NONE)
			{
				actor_delete(swarm->actor_index, false);
			}
			swarm_delete(swarm_index);
		}
	}

	return found;
}

void swarm_creature_update_timers(long actor_index, long creature_index, swarm_creature_state *creature_state);

void swarm_creature_update(long actor_index, long creature_index);

bool swarm_target_get_info(
	short target_type,
	long target_index,
	long *object_index,
	real_point3d *position,
	real_point3d *head_position);

void creature_generate_up_vector(long creature_index, swarm_creature_state *creature_state);

bool swarm_creature_infect(
	long creature_index,
	long object_index,
	object_marker const *marker,
	real_vector3d const *forward_ref);

bool swarm_action_execute_command_script(
	long actor_index,
	long creature_index,
	real_vector3d *facing_direction,
	real_vector3d *throttle);

void swarm_movement_update(long actor_index, long creature_index);

void swarm_creature_control(long creature_index);

void swarm_update(long actor_index);

void creature_state_refresh(long creature_index, swarm_creature_state *creature_state)
{
	creature_datum *creature = creature_get(creature_index);

	object_get_origin(creature_index, &creature_state->position);
	creature_state->surface_index = NONE;

	if (creature->object.parent_object_index != NONE)
	{
		SET_BIT(creature_state->flags, _swarm_creature_attached_to_object_bit, true);
	}
	else
	{
		SET_BIT(creature_state->flags, _swarm_creature_attached_to_object_bit, false);
	}
}

void swarm_input_update(long swarm_index);

bool swarm_perception_find_sense_position(
	long swarm_index,
	real_point3d const *position,
	actor_position_data *sense_position);

long swarm_perception_creature_from_swarm(
	long swarm_index,
	actor_position_data *sense_position,
	long existing_creature_index);

void swarm_handle_creature_death(long creature_index, long damage_owner_object_index, short damage_category);

void swarm_handle_delete_object(long object_index);

void swarm_flush_prop(long swarm_index, long pref_index);

void swarm_flush_structure_indices(long swarm_index);

void swarm_creature_handle_action_finished(long creature_index, string_id mode_name, string_id state_name);

bool swarm_is_active(long swarm_index)
{
	bool result = false;
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);

	if (swarm->actor_index != NONE)
	{
		actor_datum *actor = DATUM_GET(actor_data, swarm->actor_index, actor_datum);
		result = actor->meta.active;
	}

	return result;
}

void swarm_freeze(long swarm_index);

void swarm_freeze_creature(long creature_index);

bool swarm_creature_moving_jump(
	long creature_index,
	real ideal_velocity,
	real max_velocity,
	real_point3d const *target_position,
	real_vector3d *jump_velocity)
{
	bool result = false;
	real_point3d origin;
	real_vector3d aim_vector;
	real result_velocity;
	real minimum_velocity;

	object_get_origin(creature_index, &origin);
	result = projectile_aim_ballistic(ideal_velocity, 1.0f, &origin, target_position, &minimum_velocity, NULL, NULL, false, &aim_vector, &result_velocity, NULL, NULL, NULL, NULL);
	if (!result && minimum_velocity > 0.0f && minimum_velocity < max_velocity)
	{
		minimum_velocity += 0.01f;
		result = projectile_aim_ballistic(minimum_velocity, 1.0f, &origin, target_position, &minimum_velocity, NULL, NULL, false, &aim_vector, &result_velocity, NULL, NULL, NULL, NULL);
	}

	if (result)
	{
		scale_vector3d(&aim_vector, result_velocity, jump_velocity);
	}

	return result;
}

bool swarm_creature_aim_jump(long creature_index, real_vector3d *jump_velocity);

void swarm_accelerate(long swarm_index, real_vector3d const *acceleration);

void swarm_spawner_new(
	long character_definition_index,
	short count,
	long object_index,
	short node_index,
	real velocity_min,
	real velocity_max,
	real_matrix4x3 *local_transform);

void swarm_spawner_new_at_index(
	long character_definition_index,
	short count,
	long object_index,
	short node_index,
	real velocity_min,
	real velocity_max,
	real_matrix4x3 *local_transform,
	short spawner_index)
{
	s_swarm_spawner *spawner = &g_swarm_spawners[spawner_index];
	actor_starting_location_definition starting_location;
	bool success = true;
	success = swarm_spawner_starting_location_new(&starting_location, object_index, node_index, local_transform);

	if (count <= 1)
	{
		starting_location.flags = FLAG(_actor_infection_form_explode_bit);
		starting_location.swarm_count = 3;
	}

	if (success)
	{
		long actor_index = actor_place(character_definition_index, NONE, &starting_location, false);
		if (actor_index != NONE)
		{
			actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
			actor_set_active(actor_index, true);

			long swarm_index = actor->meta.swarm_index;
			if (swarm_index != NONE)
			{
				swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);
				match_assert(THIS_FILE, 1836, swarm->first_swarm_creature_index != NONE);

				swarm->connected_to_spawner = true;
				spawner->local_transform = *local_transform;
				spawner->node_index = node_index;
				spawner->object_index = object_index;
				spawner->swarm_index = swarm_index;
				spawner->character_definition_index = character_definition_index;
				spawner->velocity_min = velocity_min;
				spawner->velocity_max = velocity_max;
				spawner->remaining_count = count;
				spawner->ticks_until_next_creation = (short)game_seconds_to_ticks_round(_real_random_range(get_random_seed_address(), "swarm-spawn-delay", THIS_FILE, 1848, k_spawner_creation_delay_min, k_spawner_creation_delay_max));
				swarm_spawner_accelerate_creature(spawner_index, swarm->first_swarm_creature_index);
			}
		}
	}
}

bool swarm_spawner_starting_location_new(
	actor_starting_location_definition *starting_location,
	long object_index,
	short node_index,
	real_matrix4x3 *local_transform)
{
	bool success = true;
	real_point3d world_position = *global_origin3d;
	real_vector3d world_forward;

	if (object_index != NONE)
	{
		long node_count;
		real_matrix4x3 *node_matrices = object_get_node_matrices(object_index, &node_count);
		if (node_index >= 0 && node_index < node_count)
		{
			real_matrix4x3 *node_matrix = &node_matrices[node_index];
			matrix4x3_transform_point(node_matrix, &local_transform->position, &world_position);
			matrix4x3_transform_vector(node_matrix, &local_transform->forward, &world_forward);
		}
		else
		{
			success = false;
		}
	}
	else
	{
		world_position = local_transform->position;
		world_forward = local_transform->forward;
	}

	if (success)
	{
		starting_location_new(starting_location);
		starting_location->position.point = world_position;
		starting_location->position.reference_frame = NONE;
		euler_angles2d_from_vector3d(&starting_location->facing_angles, &world_forward);
		starting_location->flags = FLAG(_actor_swarm_lock_on_position_bit);
		starting_location->swarm_count = 1;
	}

	return success;
}

void swarm_spawners_update(void);

void swarm_spawner_accelerate_creature(short spawner_index, long creature_index)
{
	s_swarm_spawner *spawner = &g_swarm_spawners[spawner_index];
	real_vector3d forward;

	object_get_orientation(creature_index, &forward, NULL);
	real velocity = _real_random_range(get_random_seed_address(), "swarm-spawner-random-velocity", THIS_FILE, 1967, spawner->velocity_min, spawner->velocity_max);
	scale_vector3d(&forward, velocity, &forward);
	object_set_velocities(creature_index, &forward, NULL);
}

static void swarm_spawner_end(short spawner_index)
{
	s_swarm_spawner *spawner = &g_swarm_spawners[spawner_index];

	if (spawner->swarm_index != NONE)
	{
		swarm_datum *swarm = DATUM_GET(swarm_data, spawner->swarm_index, swarm_datum);
		swarm->connected_to_spawner = false;
	}

	spawner->object_index = NONE;
	spawner->swarm_index = NONE;
	spawner->remaining_count = 0;
}

void swarm_spawners_handle_deleted_object(long deleted_object_index)
{
	for (short spawner_index = 0; spawner_index < k_maximum_swarm_spawners; spawner_index++)
	{
		s_swarm_spawner *spawner = &g_swarm_spawners[spawner_index];
		if (spawner->object_index == deleted_object_index)
		{
			swarm_spawner_end(spawner_index);
		}
	}
}

void swarm_set_team(long swarm_index, short team_index);

void swarm_iterator_new(swarm_iterator *iterator)
{
	if (ai_globals->ai_initialized_for_map)
	{
		iterator->iterator.begin(swarm_data);
		iterator->index = NONE;
	}
}

swarm_datum *swarm_iterator_next(swarm_iterator *iterator);

void swarm_creature_iterator_new(long swarm_index, swarm_creature_iterator *iterator)
{
	swarm_datum *swarm = DATUM_GET(swarm_data, swarm_index, swarm_datum);

	iterator->creature_index = NONE;
	iterator->next_creature_index = swarm->first_swarm_creature_index;
}

creature_datum *swarm_creature_iterator_next(swarm_creature_iterator *iterator);

void swarm_render_debug(long actor_index);

void swarm_spawner_new(
	long character_definition_index,
	short count,
	long object_index,
	short node_index,
	real velocity_min,
	real velocity_max,
	real_matrix4x3 *local_transform)
{
	short spawner_index = NONE;

	for (short index = 0; index < k_maximum_swarm_spawners; index++)
	{
		s_swarm_spawner *spawner = &g_swarm_spawners[index];
		if (spawner->remaining_count <= 0)
		{
			spawner_index = index;
			break;
		}
	}

	if (spawner_index != NONE)
	{
		swarm_spawner_new_at_index(character_definition_index, count, object_index, node_index, velocity_min, velocity_max, local_transform, spawner_index);
	}
}

void swarm_spawners_update(void)
{
	for (short spawner_index = 0; spawner_index < k_maximum_swarm_spawners; spawner_index++)
	{
		s_swarm_spawner *spawner = &g_swarm_spawners[spawner_index];
		if (spawner->remaining_count > 0)
		{
			spawner->ticks_until_next_creation--;
			if (spawner->ticks_until_next_creation <= 0)
			{
				if (spawner->swarm_index == NONE)
				{
					swarm_spawner_new_at_index(
						spawner->character_definition_index,
						spawner->remaining_count,
						spawner->object_index,
						spawner->node_index,
						spawner->velocity_min,
						spawner->velocity_max,
						&spawner->local_transform,
						spawner_index);
				}
				else
				{
					actor_starting_location_definition starting_location;
					if (swarm_spawner_starting_location_new(&starting_location, spawner->object_index, spawner->node_index, &spawner->local_transform))
					{
						struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, spawner->character_definition_index);
						match_assert(THIS_FILE, 1934, character_definition->creature_reference.index != NONE);

						long creature_index = swarm_create_creature(spawner->swarm_index, spawner->character_definition_index, character_definition->creature_reference.index, &starting_location, false);
						if (creature_index != NONE)
						{
							swarm_spawner_accelerate_creature(spawner_index, creature_index);
						}
					}
				}

				spawner->ticks_until_next_creation = (short)game_seconds_to_ticks_round(_real_random_range(get_random_seed_address(), "swarm-spawn-delay", THIS_FILE, 1945, k_spawner_creation_delay_min, k_spawner_creation_delay_max));
			}
			spawner->remaining_count--;
			if (spawner->remaining_count <= 0)
			{
				swarm_spawner_end(spawner_index);
			}
		}
	}
}
