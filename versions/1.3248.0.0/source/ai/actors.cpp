#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_dynamic_firing_position.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_structures.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_creatures.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_orders.h"
#include "ai/ai_profile.h"
#include "ai/ai_reference_frame.h"
#ifdef TAG_BUILD
#include "ai/ai_scenario_definitions.h"
#endif
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/firing_positions.h"
#include "ai/gravemind.h"
#include "ai/joint_behavior.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/squads.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "creatures/creatures.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/campaign.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/hashtable.h"
#include "memory/static_arrays.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_owner.h"
#include "objects/object_early_movers.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/simulation.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/emotion_animation.h"
#include "units/unit_action_system.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\actors.cpp"

enum
{
	k_actor_firing_position_hash_buckets = 1024,
	k_actor_firing_position_hash_maximum_elements = 256,
	k_maximum_character_variants = 64
};

/* ---------- prototypes */

long swarm_actor_create(long swarm_index, long character_definition_index, long squad_index, bool initially_braindead);
long actor_create_internal(long unit_index, long swarm_index, long character_definition_index, long squad_index, bool initially_braindead);
bool actor_is_leaping(long actor_index);
void actor_freeze(long actor_index);
static void actor_freeze_unit(long actor_index, long unit_index);
static void actor_randomly_control_unit(long actor_index, long unit_index);
bool actor_is_active(actor_datum *actor);

/* ---------- globals */

long global_updating_actor_index = NONE;
short g_combat_status_values[NUMBER_OF_ACTOR_COMBAT_STATUS_LEVELS] =
{
	_actor_combat_status_asleep,
	_actor_combat_status_idle,
	_actor_combat_status_alert,
	_actor_combat_status_active,
	_actor_combat_status_uninspected,
	_actor_combat_status_definite,
	_actor_combat_status_certain,
	_actor_combat_status_visible,
	_actor_combat_status_clear_los,
	_actor_combat_status_dangerous
};
short g_movement_mode_numbers[k_actor_movement_mode_count] =
{
	_actor_movement_mode_patrol,
	_actor_movement_mode_asleep,
	_actor_movement_mode_combat,
	_actor_movement_mode_flee,
	_actor_movement_mode_flaming,
	_actor_movement_mode_stunned,
	_actor_movement_mode_berserk
};
long g_movement_mode_names[k_actor_movement_mode_count] =
{
	_string_id_patrol,
	_string_id_asleep,
	_string_id_combat,
	_string_id_flee,
	_string_id_flaming,
	_string_id_stunned,
	_string_id_berserk
};

static profile_section g_profile_actor_delete = { "actor_delete", NONE, true };
static profile_section g_profile_actor_died = { "actor_died", NONE, true };
static profile_section g_profile_ai_general_output = { "ai_general_output", NONE, true };
static profile_section g_profile_ai_general_behavior = { "ai_general_behavior", NONE, true };
static profile_section g_profile_ai_general_processing = { "ai_general_processing", NONE, true };
static profile_section g_profile_ai_general_input = { "ai_general_input", NONE, true };
static profile_section g_profile_ai_general_actor_update = { "ai_general_actor_update", NONE, true };

s_data_array *actor_data;
c_hash_table<long, long> g_actor_firing_position_hash;

/* ---------- code */

long actor_create(
	long unit_index,
	long character_definition_index,
	long squad_index,
	bool initially_braindead)
{
	return actor_create_internal(unit_index, NONE, character_definition_index, squad_index, initially_braindead);
}

long swarm_actor_create(
	long swarm_index,
	long character_definition_index,
	long squad_index,
	bool initially_braindead)
{
	return actor_create_internal(NONE, swarm_index, character_definition_index, squad_index, initially_braindead);
}

long actor_create_internal(
	long unit_index,
	long swarm_index,
	long character_definition_index,
	long squad_index,
	bool initially_braindead);

long actor_place(
	long character_definition_index,
	long squad_index,
	actor_starting_location_definition *starting_location,
	bool allow_major_upgrade);

long actor_spawn_death_character(
	long unit_index,
	long character_definition_index,
	short spawn_count,
	real_point3d *position)
{
	long actor_index = NONE;
	long squad_index = NONE;
	unit_datum *unit = unit_get(unit_index);
	bool disposable = false;
	actor_starting_location_definition starting_location;
	starting_location_new(&starting_location);
	starting_location.position.point = *position;
	starting_location.position.reference_frame = NONE;
	starting_location.facing_angles.yaw = 0.0f;
	starting_location.facing_angles.pitch = 0.0f;
	starting_location.flags = FLAG(_actor_infection_form_explode_bit);
	starting_location.swarm_count = spawn_count > 0 ? spawn_count : 3;
	if (unit->unit.actor_index != NONE)
	{
		actor_datum *old_actor = actor_get(unit->unit.actor_index);
		squad_index = old_actor->meta.squad_index;
		disposable = old_actor->meta.disposable;
	}
	actor_index = actor_place(character_definition_index, squad_index, &starting_location, false);
	if (actor_index != NONE)
	{
		actor_datum *new_actor = actor_get(actor_index);
		if (new_actor->meta.squad_index == NONE)
		{
			new_actor->meta.squad_adoption_timeout = (short)game_seconds_integer_to_ticks(1);
			new_actor->meta.squad_limbo = true;
			actor_set_active(actor_index, true);
		}
		new_actor->meta.disposable = disposable;
		if (new_actor->meta.swarm && new_actor->meta.swarm_index != NONE && TEST_BIT(_object_mask_biped, unit->object.object_identifier.get_type()))
		{
			real_vector3d velocity;
			if (biped_physics_are_localized(unit_index) && object_get_early_mover_local_space_velcotiy(unit_index, &velocity, true))
			{
				swarm_accelerate(new_actor->meta.swarm_index, &velocity);
			}
		}
	}
	return actor_index;
}

void actor_set_team(
	long actor_index,
	short team_index)
{
	actor_datum *actor = actor_get(actor_index);
	actor->meta.team_index = team_index;
	if (actor->meta.swarm)
	{
		swarm_set_team(actor->meta.swarm_index, team_index);
	}
	else if (actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		unit->unit.team_index = team_index;
	}
}

bool actor_set_active(
	long actor_index,
	bool active)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = true;
	if (actor->meta.active != active)
	{
		if (active)
		{
			if (actor_runtime_within_structure_bsp(actor_index))
			{
				if (actor->meta.clump_index != NONE)
				{
					clump_datum *clump = clump_get(actor->meta.clump_index);
					if (!clump->active)
					{
						clump_activate(actor->meta.clump_index);
					}
				}
			}
			else
			{
				success = false;
			}
		}
		if (success)
		{
			if (active)
			{
				actor->meta.active = true;
				ai_globals->active_ai_count++;
			}
			else
			{
				actor->meta.active = false;
				actor->meta.last_active_time = game_time_get();
				ai_globals->active_ai_count--;
			}
		}
	}
	return success;
}

real_argb_color const *actor_activation_debug_color(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	real_argb_color const *color = global_real_argb_white;
	if (actor->meta.active)
	{
		color = global_real_argb_white;
	}
	else
	{
		color = global_real_argb_purple;
	}
	return color;
}

bool actor_runtime_within_structure_bsp(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = false;
	if (actor->meta.unit_index != NONE)
	{
		long object_index = object_get_ultimate_parent(actor->meta.unit_index);
		object_datum *object = object_get(object_index);
		if (!object->object.flags.test(_object_outside_of_map_bit) && !object->object.flags.test(_object_in_limbo_bit))
		{
			success = true;
		}
	}
	else if (actor->meta.swarm_index != NONE)
	{
		swarm_creature_iterator iterator;
		swarm_creature_iterator_new(actor->meta.swarm_index, &iterator);
		creature_datum *creature;
		while ((creature = swarm_creature_iterator_next(&iterator)) != NULL)
		{
			long object_index = object_get_ultimate_parent(iterator.creature_index);
			object_datum *object = object_get(object_index);
			if (!object->object.flags.test(_object_outside_of_map_bit) && !object->object.flags.test(_object_in_limbo_bit))
			{
				success = true;
				break;
			}
		}
	}
	return success;
}

void actor_delete(
	long actor_index,
	bool died);

bool actor_is_fighting(
	long actor_index)
{
	return actor_executing(actor_index, _engage_behavior);
}

bool actor_is_leaping(
	long actor_index)
{
	return actor_executing(actor_index, _melee_leaping_charge_behavior);
}

bool actor_uses_gravemind(
	long actor_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	character_general_properties *general_properties = character_definition_general_properties_get(actor->meta.character_definition_index);
	if (general_properties)
	{
		result = TEST_BIT(general_properties->flags, _character_general_gravemind_bit);
	}
	return result;
}

long actor_get_secondary_weapon(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	long secondary_weapon_index = NONE;
	if (actor->meta.unit_index != NONE)
	{
		secondary_weapon_index = unit_get_current_secondary_weapon(actor->meta.unit_index);
	}
	return secondary_weapon_index;
}

void actor_erase(
	long actor_index,
	bool immediate)
{
	actor_datum *actor = actor_get(actor_index);
	long unit_index = actor->meta.unit_index;
	long swarm_index = actor->meta.swarm_index;
	actor_died(actor_index);
	if (unit_index != NONE)
	{
		if (immediate)
		{
			object_delete_immediately(unit_index);
		}
		else
		{
			object_delete(unit_index);
		}
	}
	else if (swarm_index != NONE)
	{
		swarm_delete(swarm_index);
	}
}

void actor_kill(
	long actor_index,
	bool silent,
	bool delayed)
{
	actor_datum *actor = actor_get(actor_index);
	long squad_index = actor->meta.squad_index;
	if (actor->meta.swarm)
	{
		if (actor->meta.swarm_index != NONE)
		{
			swarm_kill(actor->meta.swarm_index, silent);
		}
	}
	else
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		if (silent)
		{
			unit->object.damage_flags.set(_object_die_act_of_god_silent_bit, true);
		}
		else
		{
			unit->object.damage_flags.set(_object_die_act_of_god_bit, true);
		}
		object_wake(actor->meta.unit_index);
	}
	if (!delayed)
	{
		actor_delete(actor_index, true);
		if (squad_index != NONE)
		{
			squad_update_status(squad_index);
		}
	}
}

void actor_died(
	long actor_index);

void actors_freeze(
	void)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	while (actor_iterator_next(&iterator))
	{
		actor_freeze(iterator.index);
	}
}

void actor_freeze(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.swarm && actor->meta.swarm_index != NONE)
	{
		swarm_freeze(actor->meta.swarm_index);
	}
	else
	{
		actor_freeze_unit(actor_index, actor->meta.unit_index);
	}
	actor->meta.frozen = true;
}

static void actor_freeze_unit(
	long actor_index,
	long unit_index)
{
	unit_control_data control_data;
	unit_control_clear(&control_data);
	control_data.animation_seat = _string_id_patrol;
	control_data.aiming_speed = _unit_aiming_speed_casual;
	unit_get_facing_vector(unit_index, &control_data.facing_vector);
	unit_get_aiming_vector(unit_index, &control_data.aiming_vector);
	unit_get_looking_vector(unit_index, &control_data.looking_vector);
	unit_control(unit_index, &control_data);
	unit_set_actively_controlled(unit_index, false);
}

bool actor_set_active_camo(
	long actor_index,
	bool enable)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;
	if (actor->meta.unit_index != NONE)
	{
		if (enable)
		{
			unit_active_camouflage_enable(actor->meta.unit_index, 1.0f, false);
		}
		else
		{
			unit_active_camouflage_disable(actor->meta.unit_index, 1.0f);
		}
		result = true;
	}
	return result;
}

void actors_move_randomly(
	void)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	actor_datum *actor;
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.swarm)
		{
		}
		else
		{
			actor_randomly_control_unit(iterator.index, actor->meta.unit_index);
		}
	}
}

static void actor_randomly_control_unit(
	long actor_index,
	long unit_index)
{
	unit_control_data control_data;
	unit_control_clear(&control_data);
	control_data.animation_seat = _string_id_combat;
	control_data.aiming_speed = _unit_aiming_speed_casual;
	unit_get_facing_vector(unit_index, &control_data.facing_vector);
	rotate_vector_about_axis(&control_data.facing_vector, global_up3d, 0.5f, 0.8660254f);
	control_data.aiming_vector = control_data.facing_vector;
	control_data.looking_vector = control_data.facing_vector;
	if ((game_time_get() + unit_index) % game_seconds_to_ticks_round(0.2f) == 0)
	{
		SET_BIT_64(control_data.control_flags, _unit_control_primary_weapon_primary_trigger_bit, true);
		control_data.primary_trigger = 1.0f;
	}
	unit_control(unit_index, &control_data);
	unit_set_actively_controlled(unit_index, false);
}

void actor_relinquish_pathfinding_timeslice(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	actor->meta.pathfinding_timeslice = false;
}

void actor_input_sample_position(
	long actor_index,
	long object_index,
	actor_position_data *position)
{
	object_datum *object = object_get(object_index);
	object_get_origin(object_index, &position->body_position);
	position->body_facing = object->object.forward;
	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		unit_get_head_position(object_index, &position->head_position);
	}
	else
	{
		position->head_position = position->body_position;
	}
	object_get_velocities(object_index, &position->velocity, NULL);
	{
		long parent_object_index = object_get_ultimate_parent(object_index);
		object_datum *parent_object = object_get(parent_object_index);
		position->body_location = parent_object->object.location;
	}
}

void actor_estimate_position(
	long object_index,
	short estimate_mode,
	real_point3d const *body_position,
	real_vector3d const *desired_facing_vector,
	real_vector3d const *desired_gun_offset,
	real_point3d *estimated_position)
{
	object_datum *object = object_get(object_index);
	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		unit_estimate_position(object_index, estimate_mode, body_position, desired_facing_vector, desired_gun_offset, estimated_position);
	}
	else
	{
		*estimated_position = object->object.bounding_sphere_center;
	}
}

bool actor_is_active(
	actor_datum *actor)
{
	return actor->meta.active;
}

long actor_handle_berserk_weapon_change(
	long character_definition_index)
{
	character_charge_properties *charge_properties = character_definition_charge_multi_properties_get(character_definition_index);
	long weapon_index = NONE;
	if (charge_properties)
	{
		weapon_index = charge_properties->berserk_weapon.index;
	}
	return weapon_index;
}

void actor_iterator_new(
	actor_iterator *iterator,
	bool active_only)
{
	if (ai_globals->ai_initialized_for_map)
	{
		iterator->iterator.begin(actor_data);
		iterator->active_only = active_only;
	}
}

actor_datum *actor_iterator_next(
	actor_iterator *iterator)
{
	actor_datum *actor = NULL;
	if (ai_globals->ai_initialized_for_map)
	{
		while (iterator->iterator.next())
		{
			if (!iterator->active_only || actor_is_active(iterator->iterator.m_datum))
			{
				actor = iterator->iterator.m_datum;
				break;
			}
		}
		iterator->index = iterator->iterator.get_index();
	}
	return actor;
}

void actor_nearby_actors_iterator_new(
	actor_nearby_actors_iterator *iterator,
	real_point3d const *origin,
	real distance,
	short team_index,
	short search_type)
{
	iterator->distance = distance;
	iterator->distance_squared = SQR(distance);
	iterator->team_index = team_index;
	iterator->type = search_type;
	iterator->origin = *origin;
	iterator->clump_index = NONE;
	iterator->actor_index = NONE;
	clump_iterator_new(&iterator->clump_iterator);
	iterator->clump_index = NONE;
}
