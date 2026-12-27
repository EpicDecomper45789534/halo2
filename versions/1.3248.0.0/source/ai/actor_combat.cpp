#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_structures.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_reference_frame.h"
#include "ai/behavior_misc.h"
#include "ai/character_definitions.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/campaign.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_animation.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\actor_combat.cpp"

/* ---------- prototypes */

bool actor_combat_allow_special_fire_situation(long actor_index, short special_fire_situation);
long actor_get_grenade_definition(short grenade_type);
static bool actor_combat_build_grenade_trajectory(short grenade_type, real_point3d const *grenade_origin, real velocity_ideal, real velocity_max, real_point3d const *desired_impact_point, real *optional_ballistic_fraction_min, bool lob, real_vector3d *aim_vector, real *aim_speed, real *arc_time, real_vector3d *arc_initial_velocity, real *arc_acceleration);
bool actor_target_get_target_point(long actor_index, long pref_index, real_point3d *world_position_ref, ai_point3d *target_position_ref);

/* ---------- code */

void actor_get_gun_position(
	long actor_index,
	bool primary_trigger,
	real_point3d *gun_position)
{
	actor_datum *actor = actor_get(actor_index);

	/* an original bug: primary_trigger is ignored, so for the secondary trigger the position of the primary one is returned */
	if (actor->input.gunning_unit_index != NONE)
	{
		if (!unit_get_gun_position(actor->input.gunning_unit_index, true, gun_position))
		{
			unit_get_camera_position(actor->meta.unit_index, gun_position);
		}
	}
	else if (!unit_get_gun_position(actor->meta.unit_index, true, gun_position))
	{
		*gun_position = actor->input.position.head_position;
	}
}

bool actor_combat_allow_special_fire_situation(
	long actor_index,
	short special_fire_situation)
{
	actor_datum *actor = actor_get(actor_index);
	bool allow_special_firing = true;

	switch (special_fire_situation)
	{
	case _actor_special_fire_situation_strafing:
		{
			match_assert(THIS_FILE, 1267, actor->control.current_fire_target_type == _actor_fire_target_prop);

			prop_ref_datum *target_prop = PROP_REF_GET(actor->control.current_fire_target_prop_index);
			prop_state *state = prop_state_get(target_prop);

			if (state->vehicle_index != NONE)
			{
				allow_special_firing = true;
			}
			else if (PROP_GET(target_prop->prop_index)->player)
			{
				allow_special_firing = false;
			}
			else
			{
				short enemies_nearby = 0;
				actor_combat_check_collateral_damage(actor_index, 6.0f, 0.0f, &state->body_position, &enemies_nearby);
				allow_special_firing = enemies_nearby >= 3;
			}
		}
		break;
	}

	return allow_special_firing;
}

void actor_combat_fire_wildly(
	long actor_index,
	long fire_ticks)
{
	actor_datum *actor = actor_get(actor_index);

	actor->control.fire_state = _actor_fire_state_wild;
	actor->control.fire_state_timer = (short)fire_ticks;
}

void actor_combat_disable_bursts(
	long actor_index,
	long disable_timer)
{
	actor_datum *actor = actor_get(actor_index);

	actor->control.burst_disable_timer = (short)(actor->control.burst_disable_timer > disable_timer ? actor->control.burst_disable_timer : disable_timer);
}

bool actor_firing_blindly(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	return actor->control.fire_state == _actor_fire_state_wild;
}

bool actor_combat_currently_firing_burst(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool firing = false;

	if (actor->control.current_fire_target_type > _actor_fire_target_none)
	{
		firing = actor->control.fire_state == _actor_fire_state_bursting;
	}

	return firing;
}

weapon_definition *actor_get_weapon_definition(
	long actor_index)
{
	struct weapon_definition *weapon_definition = NULL;
	long weapon_index = actor_get_weapon(actor_index);

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition = weapon_definition_get(weapon->definition_index);
	}

	return weapon_definition;
}

long actor_get_grenade_definition(
	short grenade_type);

bool actor_combat_find_grenade_target(
	long actor_index,
	real_point3d const *grenade_target,
	long grenade_target_prop_index,
	long *grenade_ignore_object_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = false;
	character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);

	if (grenade_properties == NULL)
	{
		goto exit;
	}

	{
		real distance = distance3d(&actor->input.position.body_position, grenade_target);

		if (distance > grenade_properties->grenade_range_lower_bound &&
			distance < grenade_properties->grenade_range_upper_bound)
		{
			if (grenade_target_prop_index != NONE)
			{
				prop_ref_datum *target_prop = PROP_REF_GET(grenade_target_prop_index);
				prop_state *state = prop_state_get(target_prop);

				if (PROP_GET(target_prop->prop_index)->enemy &&
					!state->dead &&
					((target_prop->status >= _prop_status_acknowledged && target_prop->status <= _prop_status_becoming_orphaned) || uninspected_orphan(target_prop)))
				{
					*grenade_ignore_object_index = state->vehicle_index;
					success = true;
				}
			}
			else
			{
				success = true;
			}
		}
	}

exit:
	return success;
}

bool actor_combat_check_collateral_damage(
	long actor_index,
	real enemy_radius,
	real collateral_damage_radius,
	real_point3d const *target_point,
	short *enemy_count_reference);

bool actor_combat_plan_grenade_trajectory(
	long actor_index,
	short trajectory_type,
	ai_point3d const *grenade_target,
	long grenade_target_prop_index,
	long grenade_ignore_object_index,
	bool aim_at_prop)
{
	actor_datum *actor = actor_get(actor_index);
	character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);
	bool success = false;
	real_point3d world_grenade_target;

	ai_point_get_position(grenade_target, &world_grenade_target);

	if (grenade_properties == NULL)
	{
		goto exit;
	}

	real_vector3d to_target;
	vector_from_points3d(&actor->input.position.body_position, &world_grenade_target, &to_target);

	if (normalize2d((real_vector2d *)&to_target) == 0.0f)
	{
		*(real_vector2d *)&to_target = *(real_vector2d *)&actor->input.facing_vector;
	}
	to_target.k = 0.0f;

	real_point3d origin;
	origin = actor->input.position.head_position;
	{
		real aim_speed;
		real arc_time;
		real_vector3d aim_vector;
		real_vector3d arc_initial_velocity;
		real arc_acceleration;

		if (actor_combat_build_grenade_trajectory(
			grenade_properties->grenade_type,
			&origin,
			grenade_properties->grenade_ideal_velocity,
			grenade_properties->grenade_maximum_velocity,
			&world_grenade_target,
			NULL,
			false,
			&aim_vector,
			&aim_speed,
			&arc_time,
			&arc_initial_velocity,
			&arc_acceleration))
		{
			if (ai_test_ballistic_line_of_fire(
				actor_index,
				&origin,
				arc_time,
				&arc_initial_velocity,
				arc_acceleration,
				grenade_ignore_object_index,
				actor->input.root_vehicle_index != NONE))
			{
				actor->control.grenade_request_ticks = (short)game_seconds_integer_to_ticks(1);
				actor->control.grenade_current_target = *grenade_target;
				actor->control.grenade_current_prop_index = grenade_target_prop_index;
				actor->control.grenade_current_ignore_object_index = grenade_ignore_object_index;
				actor->control.grenade_current_aim_vector = aim_vector;
				actor->control.grenade_current_aim_speed = aim_speed;
				actor->control.grenade_current_lob = false;
				actor->control.grenade_aim_at_prop = aim_at_prop;
				success = true;
			}
		}
	}

exit:
	return success;
}

static bool actor_combat_build_grenade_trajectory(
	short grenade_type,
	real_point3d const *grenade_origin,
	real velocity_ideal,
	real velocity_max,
	real_point3d const *desired_impact_point,
	real *optional_ballistic_fraction_min,
	bool lob,
	real_vector3d *aim_vector,
	real *aim_speed,
	real *arc_time,
	real_vector3d *arc_initial_velocity,
	real *arc_acceleration)
{
	bool success = false;

	/* an original bug: velocity_ideal is not used, so the ideal grenade velocity of the character has no effect */
	match_assert(THIS_FILE, 2055, grenade_origin && desired_impact_point && aim_vector && aim_speed);

	long projectile_definition_index = actor_get_grenade_definition(grenade_type);
	real min_velocity;

	if (projectile_definition_index != NONE)
	{
		bool linear = false;

		if (projectile_aim(
			projectile_definition_index,
			grenade_origin,
			desired_impact_point,
			&velocity_max,
			&min_velocity,
			optional_ballistic_fraction_min,
			NULL,
			lob,
			aim_vector,
			aim_speed,
			arc_time,
			NULL,
			&linear))
		{
			success = true;
		}

		if (!success && min_velocity > 0.0f && min_velocity < velocity_max)
		{
			min_velocity += 0.01f;

			if (projectile_aim(
				projectile_definition_index,
				grenade_origin,
				desired_impact_point,
				&min_velocity,
				NULL,
				optional_ballistic_fraction_min,
				NULL,
				lob,
				aim_vector,
				aim_speed,
				arc_time,
				NULL,
				&linear))
			{
				success = true;
			}
		}

		if (success)
		{
			if (arc_initial_velocity != NULL)
			{
				scale_vector3d(aim_vector, *aim_speed, arc_initial_velocity);
			}

			if (arc_acceleration != NULL)
			{
				*arc_acceleration = linear ? 0.0f : projectile_get_ballistic_acceleration(projectile_definition_index);
			}
		}
	}

	return success;
}

bool actor_target_get_target_point(
	long actor_index,
	long pref_index,
	real_point3d *world_position_ref,
	ai_point3d *target_position_ref)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	prop_state *prop_state = prop_state_get(pref);
	bool success = false;
	short reference_frame_index = NONE;
	real_point3d world_target_position;

	if (target_position_ref != NULL)
	{
		prop_find_pathfinding_location(pref_index);
		reference_frame_index = prop_state->pathfinding_point.reference_frame;
	}

	if (actor->target.target_region_chosen_this_tick &&
		pref_index == actor->target.target_prop_index &&
		actor->target.target_marker != _string_id_empty_string)
	{
		long ultimate_parent = object_get_ultimate_parent(pref->object_index);
		object_marker marker;

		if (object_get_markers_by_string_id(ultimate_parent, actor->target.target_marker, &marker, 1) != 0)
		{
			world_target_position = marker.matrix.position;
			success = true;
		}
	}

	if (!success)
	{
		struct prop_state *target_prop_state = prop_state_get(pref);
		world_target_position = target_prop_state->center_of_mass;
		success = true;
	}

	if (success)
	{
		if (world_position_ref != NULL)
		{
			*world_position_ref = world_target_position;
		}

		if (target_position_ref != NULL)
		{
			success = ai_point_from_world_position(reference_frame_index, &world_target_position, target_position_ref);
		}
	}

	return success;
}

void actor_suppress_shooting(
	long actor_index,
	short ticks)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->control.suppress_shooting_ticks < ticks)
	{
		actor->control.suppress_shooting_ticks = ticks;
	}
}

bool actor_firing_blocked(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	return actor->control.blocked_timer > game_seconds_integer_to_ticks(1) ||
		actor->control.blocked_projectiles_count > 6;
}
