/*
ACTION_CHARGE.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "game/game_time.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"
#include "ai/actions.h"
#include "ai/actor_combat.h"
#include "ai/actor_definitions.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/path.h"
#include "ai/props.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\action_charge.c"

enum
{
	_charge_goal_attack= 0,
	_charge_goal_stalk,
	_charge_goal_melee,
	_charge_goal_leap,
	_charge_goal_vehicle,
	_charge_goal_vehicle_ram
};

/* ---------- prototypes */

static real action_charge_find_target_range(long actor_index, short goal, struct charge_state_data *state_data);
static boolean action_charge_valid_melee_destination(long actor_index, short goal, real_point3d *destination);

/* ---------- public code */

void action_charge_begin(
	long actor_index)
{
	struct actor_datum *actor= actor_get(actor_index);

	if (actor->state.action_data.charge.goal == _charge_goal_vehicle &&
		actor_combat_get_firing_variant_definition(actor_index)->ranged_combat.special_fire_situation == 3 &&
		actor->control.special_fire_deny_attempts > 0)
	{
		actor->control.special_fire_deny_attempts--;
	}

	return;
}

static real action_charge_find_target_range(
	long actor_index,
	short goal,
	struct charge_state_data *state_data)
{
	struct actor_datum *actor= actor_get(actor_index);
	real range= 0.f;

	if (goal != _charge_goal_melee && goal != _charge_goal_leap)
	{
		if (goal == _charge_goal_vehicle ||
			(goal == _charge_goal_attack && actor_has_ranged_weapon(actor_index) && actor->target.target_type >= 7))
		{
			range= MAX(range, actor->control.weapon_maximum_range);
		}
	}
	else
	{
		struct actor_definition *definition= (struct actor_definition *)tag_get('actr', actor->meta.definition_index);

		if (goal == _charge_goal_leap)
		{
			range= MAX(range, definition->berserk.melee_leap_range_upper_bound);
		}

		if (state_data->melee_suicide)
		{
			range= MAX(range, definition->berserk.melee_attack_range + state_data->melee_danger_range);
		}
		else
		{
			range= MAX(range, definition->berserk.melee_attack_range);
		}
	}

	return range;
}

void action_charge_update(
	long actor_index)
{
	struct actor_datum *actor= actor_get(actor_index);

	if (actor->state.action_data.charge.goal == _charge_goal_leap &&
		actor->state.action_data.charge.launched_leap &&
		!actor->state.action_data.charge.launched_melee_attack &&
		!actor->input.in_midair)
	{
		actor->state.action_data.charge.leap_failure_timer++;
	}

	return;
}

void action_charge_control(
	long actor_index)
{
	struct actor_datum *actor= actor_get(actor_index);
	struct actor_definition *definition= (struct actor_definition *)tag_get('actr', actor->meta.definition_index);
	struct charge_state_data *state_data= &actor->state.action_data.charge;

	actor->orders.look.primary_direction.type= 2;
	actor->orders.look.idle_look_type= 4;

	if ((state_data->goal == _charge_goal_melee || state_data->goal == _charge_goal_leap) &&
		state_data->alignment_incorrect &&
		!actor->control.moving &&
		!actor_path_has_path(actor_index))
	{
		actor->orders.look.primary_priority= 4;
	}
	else if (actor->state.combat_status >= 5 && state_data->goal != _charge_goal_stalk)
	{
		actor->orders.look.primary_priority= 7;
	}
	else
	{
		actor->orders.look.primary_priority= 5;
	}

	if (state_data->goal == _charge_goal_stalk)
	{
		actor->orders.move.stationary_crouch= !state_data->stalking_catch_target;
		actor->orders.move.moving_crouch= !state_data->stalking_catch_target;
	}
	else if (!actor->orders.move.panicked && definition->flags & 0x10000)
	{
		actor->orders.move.stationary_crouch= actor->emotions.defensive_crouch;
		actor->orders.move.moving_crouch= actor->emotions.defensive_crouch;
	}
	else
	{
		actor->orders.move.stationary_crouch= FALSE;
		actor->orders.move.moving_crouch= FALSE;
	}

	if (state_data->leap_pending)
	{
		actor->orders.move.jump= TRUE;
		actor->orders.move.jump_leap= state_data->leap_horizontal_velocity * 0.7f > state_data->leap_vertical_velocity;
		actor->orders.move.jump_targeted= TRUE;
		actor->orders.move.jump_alignment_vector= state_data->leap_alignment_vector;
		actor->orders.move.jump_target_horizontal_vel= state_data->leap_horizontal_velocity;
		actor->orders.move.jump_target_vertical_vel= state_data->leap_vertical_velocity;
		state_data->launched_leap= TRUE;
		state_data->leap_pending= FALSE;
		state_data->leap_start_time= game_time_get();
		state_data->leap_failure_timer= 0;
	}

	if (definition->flags & 0x100000 &&
		(actor->emotions.berserk ||
		state_data->goal == _charge_goal_melee ||
		state_data->goal == _charge_goal_leap))
	{
		actor->orders.move.panicked= state_data->advancing && !actor->orders.move.moving_crouch;
	}

	actor->orders.move.move_face_exactly= TRUE;
	actor->orders.move.dive_into_cover= FALSE;
	actor->orders.move.emerge_from_cover= FALSE;
	actor->orders.combat.shoot_at_target= state_data->goal != _charge_goal_stalk;

	return;
}

boolean action_charge_is_leaping(
	long actor_index)
{
	struct charge_state_data *state_data= &actor_get(actor_index)->state.action_data.charge;
	boolean result= FALSE;

	if (state_data->goal == _charge_goal_leap && state_data->launched_leap)
	{
		result= state_data->leap_start_time + 30 >= game_time_get();
	}

	return result;
}

boolean action_charge_perform(
	long actor_index)
{
	struct actor_datum *actor= actor_get(actor_index);
	struct actor_definition *definition= (struct actor_definition *)tag_get('actr', actor->meta.definition_index);
	struct actor_variant_definition *firing_variant;
	struct actor_variant_definition *variant= actor_variant_definition_get(actor->meta.variant_definition_index);
	struct charge_state_data *state_data= &actor->state.action_data.charge;
	struct prop_datum *prop= NULL;
	boolean result= FALSE;
	long time;
	real target_range;

	firing_variant= actor_combat_get_firing_variant_definition(actor_index);

	if (actor->target.target_prop_index != NONE)
	{
		prop= prop_get(actor->target.target_prop_index);

		if (actor->input.delayed_attached_projectile_index != NONE)
		{
			state_data->advancing= TRUE;
		}
		else
		{
			if (state_data->goal == _charge_goal_vehicle_ram || state_data->goal == _charge_goal_vehicle)
			{
				state_data->advancing= TRUE;
			}
			else if (state_data->goal == _charge_goal_melee || state_data->goal == _charge_goal_leap)
			{
				boolean berserk= actor->emotions.berserk;
				real abort_range= REAL_MAX;
				boolean can_abort= TRUE;

				if (!actor_has_ranged_weapon(actor_index))
				{
					berserk= TRUE;
				}

				match_assert(THIS_FILE, 288, !actor->meta.swarm);

				if (state_data->launched_melee_attack || state_data->launched_leap || state_data->leap_pending)
				{
					can_abort= FALSE;
				}
				else if (actor->emotions.berserk || !actor_has_ranged_weapon(actor_index))
				{
					abort_range= berserk ? variant->ranged_combat.berserk_melee_abort_range : variant->ranged_combat.melee_abort_range;
				}

				if (actor->external_orders.disable_charging)
				{
					real charge_range= MAX(0.f, definition->berserk.melee_attack_range) + 0.8f;

					abort_range= MIN(abort_range, charge_range);
				}

				if (can_abort && abort_range < prop->distance)
				{
					state_data->aborted_melee_attack= TRUE;
				}
				else
				{
					actor->emotions.last_melee_attack_time= game_time_get();
					state_data->advancing= TRUE;

					if (can_abort)
					{
						if (state_data->goal == _charge_goal_melee)
						{
							if (definition->berserk.melee_leap_range_upper_bound != 0.f && definition->berserk.melee_leap_chance != 0.f)
							{
								if (prop->flying || prop->unreachable_ticks > 0)
								{
									state_data->leap_possible_if_at_range= TRUE;
								}
							}
							else
							{
								state_data->leap_possible_if_at_range= FALSE;
							}

							if (state_data->leap_possible_if_at_range &&
								(prop->unreachable_ticks > 0 || definition->berserk.melee_leap_range_lower_bound * 1.5f < prop->distance))
							{
								state_data->goal= _charge_goal_leap;
							}
						}
						else if (prop->distance < definition->berserk.melee_leap_range_lower_bound)
						{
							state_data->goal= _charge_goal_melee;
							state_data->leap_possible_if_at_range= TRUE;
						}
					}
				}
			}
			else
			{
				state_data->goal= (definition->flags & 0x20000 && actor->state.combat_status >= 5 && !actor->emotions.berserk) ? _charge_goal_stalk : _charge_goal_attack;

				if (state_data->goal == _charge_goal_stalk)
				{
					boolean exposed= (prop->line_of_sight == 0 || prop->line_of_sight == 1) && prop->quantized_facing <= 2;

					state_data->stalking_currently_exposed= exposed;

					if (exposed && definition->flags & 0x40000)
					{
						state_data->advancing= FALSE;
					}
					else
					{
						state_data->advancing= TRUE;
					}

					if (exposed)
					{
						state_data->stalking_discovery_timer++;
					}

					state_data->stalking_catch_target= FALSE;

					if (!exposed && prop->quantized_closing_speed <= 1)
					{
						state_data->stalking_catch_target= TRUE;
					}
					else if (definition->defensive.stalking_max_distance > 0.f && prop->distance >= definition->defensive.stalking_max_distance)
					{
						state_data->stalking_catch_target= TRUE;
					}
				}
				else if (actor_has_ranged_weapon(actor_index) && !actor->input.underwater)
				{
					real range_lower_bound;
					real range_upper_bound;
					struct weapon_definition *weapon;

					if (actor->emotions.berserk)
					{
						range_lower_bound= firing_variant->ranged_combat.berserk_firing_range_lower_bound;
						range_upper_bound= firing_variant->ranged_combat.berserk_firing_range_upper_bound;
					}
					else
					{
						range_lower_bound= firing_variant->ranged_combat.combat_range_lower_bound;
						range_upper_bound= firing_variant->ranged_combat.combat_range_upper_bound;
					}

					weapon= actor_get_weapon_definition(actor_index);
					if (weapon && weapon->weapon.ai_minimum_target_range > 0.f)
					{
						range_lower_bound= MAX(range_lower_bound, weapon->weapon.ai_minimum_target_range);
					}

					if (state_data->advancing)
					{
						if (prop->distance < range_lower_bound)
						{
							state_data->advancing= FALSE;
						}
					}
					else if (prop->distance > range_upper_bound)
					{
						state_data->advancing= TRUE;
					}

					if (prop->distance > 0.7f && prop->line_of_sight != 0 && prop->line_of_sight != 1)
					{
						state_data->advancing= TRUE;
					}
				}
				else
				{
					state_data->advancing= TRUE;
				}
			}
		}
	}
	else
	{
		state_data->advancing= FALSE;
	}

	if (state_data->launched_melee_attack)
	{
		state_data->finished_melee_attack= actor->meta.unit_index == NONE || !unit_is_busy(actor->meta.unit_index);
	}
	else if (!state_data->leap_pending &&
		(state_data->goal == _charge_goal_melee || state_data->goal == _charge_goal_leap) &&
		prop)
	{
#ifdef DEBUG
		struct actor_debug_info *debug_info= &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
#endif
		boolean attack= FALSE;
		real_vector3d vector;
		real_point3d estimated_position;
		real distance;

#ifdef DEBUG
		debug_info->last_melee_time= game_time_get();
		point_from_line3d(&actor->input.position.body_position, global_up3d, 0.05f, &debug_info->melee_origin);
		debug_info->melee_facing_vector= actor->input.facing_vector;
		point_from_line3d(&prop->body_position, global_up3d, 0.05f, &debug_info->melee_target_position);
#endif

		match_assert(THIS_FILE, 487, !actor->meta.swarm);

		if (prop->distance < 0.8f)
		{
#ifdef DEBUG
			debug_info->melee_point_blank= TRUE;
#endif
			vector= prop->actor_to_prop;
			attack= TRUE;
		}
		else
		{
			struct unit_datum *unit= (struct unit_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);
			real speed;
			real factor= 0.f;

#ifdef DEBUG
			debug_info->melee_point_blank= FALSE;
#endif

			speed= magnitude3d(&prop->velocity);
			if (speed > 0.f)
			{
				factor= (dot_product3d(&prop->velocity, &prop->actor_to_prop) / speed + 1.f) * 0.5f;
			}

			point_from_line3d(&prop->body_position, &prop->velocity, state_data->melee_ticks_until_dangerous * factor, &estimated_position);
			vector_from_points3d(&actor->input.position.body_position, &estimated_position, &vector);
#ifdef DEBUG
			point_from_line3d(&estimated_position, global_up3d, 0.05f, &debug_info->melee_estimated_target_position);
#endif

			if (dot_product3d(&vector, &prop->actor_to_prop) < 0.f)
			{
				vector= prop->actor_to_prop;
				distance= 0.f;
			}
			else
			{
				distance= normalize3d(&vector);
				if (distance == 0.f)
				{
					vector= prop->actor_to_prop;
				}
			}

			if (state_data->goal == _charge_goal_leap && !state_data->launched_leap)
			{
#ifdef DEBUG
				debug_info->melee_minimum_range= definition->berserk.melee_leap_range_lower_bound;
				debug_info->melee_maximum_range= definition->berserk.melee_leap_range_upper_bound;
#endif

				if (distance < definition->berserk.melee_leap_range_lower_bound && prop->unreachable_ticks == 0 && !prop->flying)
				{
					state_data->aborted_melee_attack= TRUE;
					actor->emotions.last_melee_attack_time= NONE;
				}
				else if (distance < definition->berserk.melee_leap_range_upper_bound)
				{
					real velocity_minimum= definition->berserk.melee_leap_velocity * 0.3f;
					real vertical_velocity;
					real horizontal_velocity;

					if (projectile_aim_ballistic(definition->berserk.melee_leap_velocity, 1.f,
						&actor->input.position.body_position, &prop->body_position,
						&velocity_minimum, &definition->berserk.melee_leap_ballistic, NULL, FALSE,
						(real_vector3d *)&estimated_position, NULL, NULL, NULL,
						&vertical_velocity, &horizontal_velocity))
					{
						if (normalize2d((real_vector2d *)&estimated_position) == 0.f)
						{
							*(real_vector3d *)&estimated_position= actor->input.facing_vector;
							if (normalize2d((real_vector2d *)&estimated_position) == 0.f)
							{
								*(real_vector3d *)&estimated_position= *global_forward3d;
							}
						}

						state_data->leap_alignment_vector= *(real_vector2d *)&estimated_position;
						state_data->leap_pending= TRUE;
						state_data->leap_horizontal_velocity= horizontal_velocity;
						state_data->leap_vertical_velocity= vertical_velocity;
					}
				}
			}
			else if (state_data->melee_suicide)
			{
#ifdef DEBUG
				debug_info->melee_minimum_range= 0.f;
				debug_info->melee_maximum_range= definition->berserk.melee_attack_range;
#endif

				if (distance < definition->berserk.melee_attack_range)
				{
					attack= TRUE;
				}
				else if (distance < definition->berserk.suicide_sensing_distance)
				{
					real_vector3d relative_velocity;

					subtract_vectors3d(&prop->velocity, &unit->object.translational_velocity, &relative_velocity);
					if (dot_product3d(&relative_velocity, &vector) > 0.0233333334f)
					{
						attack= TRUE;
					}
				}
			}
			else
			{
				if (state_data->goal == _charge_goal_leap && state_data->launched_leap)
				{
					distance-= dot_product3d(&unit->object.translational_velocity, &vector) * state_data->melee_ticks_until_dangerous;
				}

#ifdef DEBUG
				debug_info->melee_minimum_range= state_data->melee_danger_range;
				debug_info->melee_maximum_range= state_data->melee_danger_range + definition->berserk.melee_attack_range;
#endif

				if (distance < state_data->melee_danger_range + definition->berserk.melee_attack_range)
				{
					attack= TRUE;
				}
			}
		}

		if ((state_data->leap_pending || attack) && !state_data->melee_suicide)
		{
			real_vector2d direction;

			direction= *(real_vector2d *)&vector;
			if (normalize2d(&direction) > 0.f)
			{
				real cosine= state_data->launched_leap ? 0.f : 0.8660254f;

				if (dot_product2d((real_vector2d *)&actor->input.facing_vector, &direction) < cosine)
				{
					attack= FALSE;
					state_data->leap_pending= FALSE;
					state_data->alignment_incorrect= TRUE;
				}
			}
		}

#ifdef DEBUG
		debug_info->melee_vector_to_target= vector;
		debug_info->melee_attack= attack;
#endif

		if (attack)
		{
			real_vector2d direction;

			direction= *(real_vector2d *)&vector;
			if (normalize2d(&direction) == 0.f)
			{
				direction= *(real_vector2d *)&actor->input.facing_vector;
			}

			if (unit_melee_attack_begin(actor->meta.unit_index, 0, &direction))
			{
				ai_communication_event(0x2b, actor->meta.unit_index, prop->unit_index, 3, NONE, NONE, 0);
				state_data->launched_melee_attack= TRUE;
			}
		}
	}

	time= game_time_get();

	if ((state_data->goal == _charge_goal_melee || state_data->goal == _charge_goal_leap) &&
		!state_data->launched_melee_attack &&
		!state_data->leap_pending)
	{
		if (state_data->launched_leap)
		{
			if (state_data->leap_failure_timer > 15)
			{
				state_data->aborted_melee_attack= TRUE;
			}
		}
		else if (definition->berserk.melee_attack_charge_timer > 0.f &&
			definition->berserk.melee_attack_charge_timer * 30.f + state_data->charge_start_time < time)
		{
			state_data->aborted_melee_attack= TRUE;
		}
	}

	if (state_data->goal == _charge_goal_vehicle || state_data->goal == _charge_goal_vehicle_ram)
	{
		actor->emotions.last_vehicle_charge_time= time;
	}

	target_range= action_charge_find_target_range(actor_index, state_data->goal, state_data);
	state_data->acceptable_target_range= target_range;

	if (!actor->meta.swarm && actor->meta.timeslice)
	{
		state_data->unable_to_advance= FALSE;

		if (!state_data->launched_melee_attack && !state_data->launched_leap && !state_data->leap_pending && state_data->advancing)
		{
			real accept_radius= MAX(state_data->goal == _charge_goal_leap ? 4.f : 1.5f, target_range);

			if (actor_move_to_prop(actor_index, actor->target.target_prop_index, accept_radius))
			{
				actor_move_keep_moving_past_destination(actor_index);
			}
			else
			{
				state_data->unable_to_advance= TRUE;
				state_data->advancing= FALSE;
				actor_move_halt(actor_index);
			}
		}
		else
		{
			actor_move_halt(actor_index);
		}

		if (actor->target.target_type >= 7)
		{
			struct prop_datum *target_prop= prop_get(actor->target.target_prop_index);
			boolean out_of_range= target_prop->distance > state_data->acceptable_target_range;
			boolean unreachable= FALSE;

			if (((state_data->goal != _charge_goal_melee && state_data->goal != _charge_goal_leap) ||
				(!state_data->launched_leap && !state_data->leap_pending)) &&
				!state_data->launched_melee_attack &&
				out_of_range)
			{
				if (state_data->unable_to_advance ||
					!actor_path_has_path(actor_index) ||
					actor->control.path.path.endpoint.target_radius > state_data->acceptable_target_range)
				{
					unreachable= TRUE;
				}
			}

			actor_perception_unreachable(actor_index, actor->target.target_prop_index, unreachable);
		}
	}

	if (state_data->goal == _charge_goal_melee || state_data->goal == _charge_goal_leap)
	{
		result= state_data->aborted_melee_attack || state_data->finished_melee_attack || state_data->unable_to_advance;
	}
	else if (state_data->goal == _charge_goal_vehicle || state_data->goal == _charge_goal_vehicle_ram)
	{
		result= state_data->unable_to_advance;
	}

	return result;
}

static boolean action_charge_valid_melee_destination(
	long actor_index,
	short goal,
	real_point3d *destination)
{
	struct actor_datum *actor= actor_get(actor_index);
	real_point3d position;
	struct collision_result collision;

	if (actor->control.path.at_destination)
	{
		position= actor->input.position.head_position;
	}
	else if (actor->control.path.path.valid)
	{
		unit_estimate_position(actor->meta.unit_index, 1, &actor->control.path.path.endpoint.point, NULL, NULL, &position);
	}
	else
	{
		return FALSE;
	}

	collision_log_begin_user(THIS_FILE, 889, _collision_user_ai_melee);
	collision_test_line(0x33, &position, destination, NONE, &collision);
	collision_log_end_user(THIS_FILE, 897);

	return TRUE;
}

boolean action_charge_setup(
	long actor_index,
	short goal,
	struct charge_state_data *state_data)
{
	struct actor_datum *actor= actor_get(actor_index);
	struct actor_definition *definition= (struct actor_definition *)tag_get('actr', actor->meta.definition_index);
	boolean success= TRUE;
#ifdef DEBUG
	struct actor_debug_info *debug_info= &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
#endif

#ifdef DEBUG
	debug_info->charge_last_time= game_time_get();
#endif

	match_assert(THIS_FILE, 47, state_data);
	csmemset(state_data, 0, sizeof(struct charge_state_data));
	state_data->charge_start_time= game_time_get();

	if (goal != _charge_goal_vehicle && goal != _charge_goal_vehicle_ram)
	{
		if (goal == _charge_goal_melee)
		{
			if (actor->meta.swarm)
			{
				success= FALSE;
#ifdef DEBUG
				debug_info->charge_decision= 2;
#endif
			}
			else
			{
				struct unit_datum *unit= (struct unit_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);

				success= FALSE;

				if (TEST_FLAG(unit->object.damage_flags, 7))
				{
					success= FALSE;
#ifdef DEBUG
					debug_info->charge_decision= 3;
#endif
				}
				else if (actor->target.target_prop_index == NONE)
				{
					success= FALSE;
#ifdef DEBUG
					debug_info->charge_decision= 4;
#endif
				}
				else
				{
					struct prop_datum *prop= prop_get(actor->target.target_prop_index);
					boolean leaping;
					short start_tick_count;
					short end_tick_count;
					real start_range;
					real end_range;
					real accept_radius;

					if (definition->berserk.melee_leap_range_upper_bound != 0.f && definition->berserk.melee_leap_chance != 0.f)
					{
						if (prop->flying || prop->unreachable_ticks > 0)
						{
							state_data->leap_possible_if_at_range= TRUE;
							leaping= TRUE;
						}
						else
						{
							state_data->leap_possible_if_at_range= real_random() < definition->berserk.melee_leap_chance;
							leaping= state_data->leap_possible_if_at_range;
							if (prop->distance < definition->berserk.melee_leap_range_lower_bound)
							{
								leaping= FALSE;
							}
						}

						if (leaping)
						{
							goal= _charge_goal_leap;
						}
					}
					else
					{
						state_data->leap_possible_if_at_range= FALSE;
						leaping= FALSE;
					}

#ifdef DEBUG
					debug_info->charge_leaping= leaping;
#endif

					if (unit_get_melee_range_and_ticks(actor->meta.unit_index, leaping, &start_tick_count, &start_range, &end_tick_count, &end_range))
					{
						if (definition->flags & 0x8000000)
						{
							state_data->melee_ticks_until_dangerous= end_tick_count;
							state_data->melee_danger_range= 0.f;
							state_data->melee_suicide= TRUE;
						}
						else
						{
							if (start_tick_count == 0)
							{
								struct actor_variant_definition *variant= actor_variant_definition_get(actor->meta.variant_definition_index);

								if (variant->actor_reference.name)
								{
									error(2, "actor %s melee animation has no damage keyframe", variant->actor_reference.name);
								}

								start_tick_count= end_tick_count / 2;
								start_range= end_range * 0.5f;
							}

							state_data->melee_ticks_until_dangerous= start_tick_count;
							state_data->melee_danger_range= end_range - start_range;
						}

						accept_radius= action_charge_find_target_range(actor_index, goal, state_data);
						state_data->acceptable_target_range= accept_radius;
						accept_radius= MAX(goal == _charge_goal_leap ? 4.f : 1.5f, accept_radius);

						if (actor_move_to_prop(actor_index, actor->target.target_prop_index, accept_radius) &&
							(actor_move_keep_moving_past_destination(actor_index),
							action_charge_valid_melee_destination(actor_index, goal, &prop->center_of_mass)))
						{
							success= TRUE;
#ifdef DEBUG
							debug_info->charge_decision= 7;
#endif
						}
						else
						{
#ifdef DEBUG
							debug_info->charge_decision= 6;
							debug_info->charge_accept_radius= accept_radius;
#endif
						}
					}
					else
					{
#ifdef DEBUG
						debug_info->charge_decision= 5;
#endif
					}
				}
			}
		}
		else if (goal == _charge_goal_attack &&
			definition->flags & 0x20000 && actor->state.combat_status >= 5 && !actor->emotions.berserk)
		{
			goal= _charge_goal_stalk;
#ifdef DEBUG
			debug_info->charge_decision= 8;
#endif
		}
		else
		{
#ifdef DEBUG
			debug_info->charge_decision= 9;
#endif
		}
	}
	else
	{
		success= actor->input.vehicle_driver_type > 1;
#ifdef DEBUG
		debug_info->charge_decision= !success;
#endif
	}

	state_data->goal= goal;

	return success;
}
