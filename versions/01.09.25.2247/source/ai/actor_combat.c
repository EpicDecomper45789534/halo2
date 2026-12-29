/*
ACTOR_COMBAT.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_definitions.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/encounters.h"
#include "ai/props.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\actor_combat.c"

enum
{
	_comm_hostility_friend = 2,
	_comm_hostility_enemy
};

#define MAXIMUM_COLLATERAL_DAMAGE_ENEMY_ACTORS 32

/* ---------- prototypes */

static boolean actor_combat_enable_special_fire_situation(long actor_index, short special_fire_situation);
static boolean actor_combat_allow_special_fire_situation(long actor_index, short special_fire_situation);
static void actor_get_weapon_vector(long actor_index, real_vector3d *weapon_vector);
static void actor_combat_find_nearby_target(real_point3d *target_point, real miss_distance);
static void actor_start_burst(long actor_index);
static void actor_start_pause(long actor_index);
static boolean actor_start_first_burst_delay(long actor_index, struct actor_variant_definition *variant_definition);
static void actor_combat_get_firing_parameters(long actor_index, struct actor_variant_definition *variant_definition, struct actor_burst_geometry **burst_geometry_reference, struct actor_firing_pattern **firing_pattern_reference);
static struct projectile_definition *actor_get_grenade_definition(short grenade_type);
static boolean actor_combat_retarget_grenade(long actor_index, real_point3d const *desired_grenade_target);
static boolean actor_combat_reaim_grenade(long actor_index, real_point3d const *grenade_origin);
static boolean actor_combat_build_grenade_trajectory(short grenade_type, real_point3d const *grenade_origin, real velocity_max, real_point3d const *desired_impact_point, real *optional_ballistic_fraction_min, boolean lob, real_vector3d *aim_vector, real *aim_speed, real *arc_time, real_vector3d *arc_initial_velocity, real *arc_acceleration);

/* ---------- code */

void actor_combat_update(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	struct actor_variant_definition *variant_definition = actor_variant_definition_get(actor->meta.variant_definition_index);
	struct actor_variant_definition *firing_variant_definition = actor_combat_get_firing_variant_definition(actor_index);
	struct weapon_definition *weapon_definition = actor_get_weapon_definition(actor_index);
	struct unit_datum *unit = unit_get(actor->meta.unit_index);
	boolean hold_burst_start = FALSE;
	long weapon_index = actor_get_weapon(actor_index);
#ifdef DEBUG
	struct actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
#endif
	short firing_decision = NONE;
	boolean clear_to_fire;
	short new_state = NONE;

	if (actor->control.fire_state_timer > 0)
	{
		actor->control.fire_state_timer--;
	}

	if (actor->control.burst_disable_timer > 0)
	{
		actor->control.burst_disable_timer--;
	}

	if (actor->control.trigger_delay_timer > 0)
	{
		actor->control.trigger_delay_timer--;
	}

	if (actor->control.special_fire_delay > 0)
	{
		actor->control.special_fire_delay--;
	}

	if (actor->control.current_fire_target_type > _actor_fire_target_none)
	{
		actor->control.current_fire_target_timer++;
	}

	if (actor->control.fire_state != _actor_fire_state_bursting)
	{
		short desired_fire_target_type = _actor_fire_target_none;
		boolean new_target = FALSE;

		if (actor->orders.combat.shoot_at_target)
		{
			if (actor->orders.combat.use_manual_target_point)
			{
				desired_fire_target_type = _actor_fire_target_manual_point;
			}
			else if (actor->target.target_prop_index != NONE)
			{
				desired_fire_target_type = _actor_fire_target_prop;
			}
		}

		if (desired_fire_target_type != actor->control.current_fire_target_type)
		{
			new_target = TRUE;
		}
		else if (desired_fire_target_type == _actor_fire_target_prop)
		{
			new_target = actor->target.target_prop_index != actor->control.current_fire_target_prop_index;
		}
		else if (desired_fire_target_type == _actor_fire_target_manual_point)
		{
			new_target = distance_squared3d(&actor->orders.combat.target_point, &actor->control.current_fire_target_manual_point) > 0.25f;
		}

		if (new_target)
		{
			actor->control.current_fire_target_timer = 0;
		}

		actor->control.current_fire_target_type = desired_fire_target_type;

		if (desired_fire_target_type == _actor_fire_target_prop)
		{
			actor->control.current_fire_target_prop_index = actor->target.target_prop_index;
			match_assert(THIS_FILE, 133, actor->control.current_fire_target_prop_index != NONE);
		}
		else if (desired_fire_target_type == _actor_fire_target_manual_point)
		{
			actor->control.current_fire_target_manual_point = actor->orders.combat.target_point;
		}
	}

	actor->control.aiming_at_fire_target = FALSE;
	actor->control.weapon_maximum_range = actor_has_ranged_weapon(actor_index) ? firing_variant_definition->ranged_combat.maximum_firing_range : 0.0f;

	if (actor->orders.combat.throw_grenade)
	{
		if (variant_definition->grenade_combat.grenade_type != NONE &&
			unit_get_grenade_count(actor->meta.unit_index, variant_definition->grenade_combat.grenade_type) == 0)
		{
			unit_add_grenade_type_to_inventory(actor->meta.unit_index, variant_definition->grenade_combat.grenade_type, 1);
		}

		actor_unit_control_throw_grenade(actor_index);
		ai_communication_event(_ai_communication_grenade_throwing, actor->meta.unit_index, NONE, NONE, NONE, NONE, NULL);
		clear_to_fire = FALSE;
	}
	else if (!actor_has_ranged_weapon(actor_index))
	{
		clear_to_fire = FALSE;
	}
	else if (actor->control.fire_state == _actor_fire_state_wild)
	{
		clear_to_fire = TRUE;
	}
	else
	{
		boolean weapon_linear = TRUE;

		match_assert(THIS_FILE, 173, weapon_index != NONE);

		if (firing_variant_definition->ranged_combat.special_fire_mode > _actor_special_fire_mode_none &&
			actor->control.fire_state != _actor_fire_state_bursting &&
			actor->control.fire_state != _actor_fire_state_wild &&
			actor->control.special_fire_delay <= 0 &&
			actor->control.special_fire_deny_attempts <= 0)
		{
			struct weapon_datum *weapon = weapon_get(weapon_index);
			struct weapon_definition *special_weapon_definition = weapon_definition_get(weapon->definition_index);
			boolean allow_special_firing = TRUE;

			game_difficulty_get_team_value(_game_difficulty_special_fire_delay_scale, actor->meta.team_index);

			switch (firing_variant_definition->ranged_combat.special_fire_mode)
			{
				case _actor_special_fire_mode_overcharge:
					game_difficulty_get_team_value(_game_difficulty_overcharge_chance_scale, actor->meta.team_index);

					if (special_weapon_definition->weapon.triggers.count > 0)
					{
						struct weapon_trigger_definition *trigger = TAG_BLOCK_GET_ELEMENT(&special_weapon_definition->weapon.triggers, 0, struct weapon_trigger_definition);
					}
					else
					{
						allow_special_firing = FALSE;
					}
					break;

				case _actor_special_fire_mode_secondary:
					allow_special_firing = special_weapon_definition->weapon.triggers.count > 1;
					break;
			}

			if (allow_special_firing &&
				actor_combat_enable_special_fire_situation(actor_index, firing_variant_definition->ranged_combat.special_fire_situation))
			{
				real random_delay_time = real_random_range(0.0f, 1.5f) + firing_variant_definition->ranged_combat.special_fire_delay;
				real random_value = real_random();

				actor->control.special_fire_delay = (short)(random_delay_time * TICKS_PER_SECOND);

				if (random_value < firing_variant_definition->ranged_combat.special_fire_chance &&
					actor_combat_allow_special_fire_situation(actor_index, firing_variant_definition->ranged_combat.special_fire_situation))
				{
					if (firing_variant_definition->ranged_combat.special_fire_situation == _actor_special_fire_situation_strafing)
					{
						actor->control.special_fire_deny_attempts = 3;
					}

					switch (firing_variant_definition->ranged_combat.special_fire_mode)
					{
						case _actor_special_fire_mode_overcharge:
							actor->control.overcharging_weapon = TRUE;
							break;

						case _actor_special_fire_mode_secondary:
							actor->control.next_burst_secondary = TRUE;
							break;
					}
				}
			}
		}

		if (actor->control.current_fire_target_type > _actor_fire_target_none)
		{
			if (actor->control.current_fire_target_type == _actor_fire_target_prop)
			{
				struct prop_datum *prop = prop_get(actor->control.current_fire_target_prop_index);

				actor->control.current_fire_target_range = prop->distance;
				actor->control.current_fire_target_position = prop->center_of_mass;
				actor->control.current_fire_target_line_of_sight = prop->line_of_sight;
				actor->control.current_fire_target_underwater = prop->underwater;

				{
					unsigned long const *combined_pvs = players_get_combined_pvs();

					actor->control.current_fire_target_outside_active_area = TRUE;

					if (prop->body_location.cluster_index != NONE)
					{
						actor->control.current_fire_target_outside_active_area = !BIT_VECTOR_TEST_FLAG(combined_pvs, prop->body_location.cluster_index);
					}
				}
			}
			else
			{
				match_assert(THIS_FILE, 296, actor->control.current_fire_target_type == _actor_fire_target_manual_point);

				actor->control.current_fire_target_position = actor->control.current_fire_target_manual_point;
				actor->control.current_fire_target_range = distance3d(&actor->input.position.head_position, &actor->control.current_fire_target_manual_point);
				actor->control.current_fire_target_underwater = FALSE;
				actor->control.current_fire_target_outside_active_area = FALSE;

				if (actor->control.current_fire_target_timer % 10 == 0)
				{
					actor->control.current_fire_target_line_of_sight = ai_test_line_of_sight(
						&actor->input.position.head_position,
						actor->input.position.body_location.cluster_index,
						&actor->control.current_fire_target_position,
						NONE,
						0,
						FALSE,
						NONE,
						actor->input.vehicle_index != NONE);
				}
			}

			actor->control.current_fire_target_superballistic = FALSE;

			if (firing_variant_definition->ranged_combat.weapon_super_ballistic_range > 0.0f &&
				actor->control.current_fire_target_range > firing_variant_definition->ranged_combat.weapon_super_ballistic_range)
			{
				actor->control.current_fire_target_superballistic = TRUE;
			}

			actor->control.current_fire_target_bombardment = actor->orders.combat.bombard_target &&
				firing_variant_definition->ranged_combat.weapon_bombardment_range > 0.0f;

			if (!weapon_aim(
				weapon_index,
				0,
				&actor->input.position.head_position,
				&actor->control.current_fire_target_position,
				actor->control.current_fire_target_superballistic,
				&actor->control.current_fire_target_aim_vector,
				NULL,
				&actor->control.current_fire_target_distance,
				&weapon_linear))
			{
				actor->control.current_fire_target_type = _actor_fire_target_none;
			}
		}

		if (actor->control.current_fire_target_type == _actor_fire_target_none)
		{
			clear_to_fire = FALSE;
			firing_decision = _firing_decision_no_target;
		}
		else if (actor->control.current_fire_target_outside_active_area)
		{
			clear_to_fire = FALSE;
			firing_decision = _firing_decision_outside_active_region;
		}
		else if (!actor->orders.combat.override_firing_restrictions && actor->control.burst_disable_timer > 0)
		{
			clear_to_fire = FALSE;
			firing_decision = _firing_decision_disabled;
		}
		else if (actor_move_animation_busy(actor_index))
		{
			clear_to_fire = FALSE;
			firing_decision = _firing_decision_animation_busy;
		}
		else if (!actor->orders.combat.override_firing_restrictions &&
			actor->input.in_midair &&
			!actor->state.flying &&
			!TEST_FLAG(variant_definition->flags, _actor_variant_definition_can_shoot_while_flying_bit))
		{
			clear_to_fire = FALSE;
			firing_decision = _firing_decision_in_midair;
		}
		else if (!actor->orders.combat.override_firing_restrictions &&
			TEST_FLAG(actor_definition->flags, _actor_definition_must_crouch_to_fire_bit) &&
			!actor->control.crouching)
		{
			clear_to_fire = FALSE;
			firing_decision = _firing_decision_must_crouch;
		}
		else if (!actor->orders.combat.override_firing_restrictions &&
			TEST_FLAG(actor_definition->flags2, _actor_definition_flags2_must_stand_to_fire_bit) &&
			actor->control.crouching)
		{
			clear_to_fire = FALSE;
			firing_decision = _firing_decision_must_stand;
		}
		else if (!actor->orders.combat.override_firing_restrictions &&
			TEST_FLAG(actor_definition->flags2, _actor_definition_flags2_must_stop_to_fire_bit) &&
			actor->control.moving)
		{
			clear_to_fire = FALSE;
			firing_decision = _firing_decision_must_stop;
		}
		else if (actor->control.current_fire_target_underwater || actor->input.underwater)
		{
			clear_to_fire = FALSE;
			firing_decision = _firing_decision_underwater;
		}
		else if (weapon_definition &&
			weapon_definition->weapon.ai_minimum_target_range > 0.0f &&
			actor->control.current_fire_target_range < weapon_definition->weapon.ai_minimum_target_range)
		{
			clear_to_fire = FALSE;
			firing_decision = _firing_decision_minimum_range;
		}
		else if (actor->orders.look.primary_priority == 0 ||
			actor->orders.look.primary_direction.type != _direction_specification_target ||
			actor->control.aiming_away_from_primary)
		{
			clear_to_fire = FALSE;
			firing_decision = _firing_decision_wrong_target;
		}
		else if (actor->control.fire_state == _actor_fire_state_bursting)
		{
			clear_to_fire = TRUE;
		}
		else
		{
			actor->control.current_fire_target_visible =
				actor->control.current_fire_target_line_of_sight == _ai_line_of_sight_clear ||
				actor->control.current_fire_target_line_of_sight == _ai_line_of_sight_occluded;

			if (!actor->control.current_fire_target_visible &&
				!actor->control.current_fire_target_bombardment)
			{
				clear_to_fire = FALSE;
				firing_decision = _firing_decision_not_visible;
			}
			else if (!actor->orders.combat.override_firing_restrictions &&
				actor->control.current_fire_target_range >= actor->control.weapon_maximum_range)
			{
				clear_to_fire = FALSE;
				firing_decision = _firing_decision_outside_range;
			}
			else
			{
				clear_to_fire = TRUE;
				actor->control.aiming_at_fire_target = TRUE;
#ifdef DEBUG
				actor_debug->fire_alignment_time = game_time_get();
#endif

				if (TEST_FLAG(actor_definition->flags, _actor_definition_start_firing_before_aligned_bit))
				{
#ifdef DEBUG
					actor_debug->fire_alignment_aligned = TRUE;
					actor_debug->fire_alignment_ignored = TRUE;
#endif
				}
				else
				{
					real acceptable_firing_deviation;
					real current_firing_deviation;
					real_vector3d weapon_vector;

					if (actor->control.current_fire_target_range < 1.5f)
					{
						acceptable_firing_deviation = actor->control.current_fire_target_range * ((0.97f - 0.70710677f) / 1.5f) + 0.70710677f;
					}
					else
					{
						acceptable_firing_deviation = 0.97f;
					}

					actor_get_weapon_vector(actor_index, &weapon_vector);
					current_firing_deviation = dot_product3d(&actor->control.current_fire_target_aim_vector, &weapon_vector);

					if (current_firing_deviation < acceptable_firing_deviation)
					{
						hold_burst_start = TRUE;
					}

#ifdef DEBUG
					actor_debug->fire_alignment_weapon_vector = weapon_vector;
					actor_debug->fire_alignment_aim_vector = actor->control.current_fire_target_aim_vector;
					actor_debug->fire_alignment_dot_product = current_firing_deviation;
					actor_debug->fire_alignment_threshold = acceptable_firing_deviation;
					actor_debug->fire_alignment_aligned = current_firing_deviation >= acceptable_firing_deviation;
					actor_debug->fire_alignment_ignored = FALSE;
#endif
				}
			}
		}
	}

	if (!clear_to_fire)
	{
		actor->control.fire_state = _actor_fire_state_none;
	}

	if (actor->control.fire_state != _actor_fire_state_none)
	{
		match_assert(THIS_FILE, 517, firing_decision == NONE);

		switch (actor->control.fire_state)
		{
			case _actor_fire_state_wild:
				firing_decision = _firing_decision_firing_wildly;
				break;

			case _actor_fire_state_holding:
				firing_decision = actor->control.fire_state_timer ? _firing_decision_first_burst_delay : _firing_decision_first_burst_align;
				break;

			case _actor_fire_state_bursting:
				firing_decision = _firing_decision_bursting;
				break;

			case _actor_fire_state_pausing:
				firing_decision = actor->control.fire_state_timer ? _firing_decision_burst_pause : _firing_decision_burst_pause_align;
				break;

			default:
				match_halt(THIS_FILE, 538);
				break;
		}
	}

	switch (actor->control.fire_state)
	{
		case _actor_fire_state_none:
			if (clear_to_fire)
			{
				new_state = _actor_fire_state_holding;
			}
			break;

		case _actor_fire_state_holding:
			if (!hold_burst_start && actor->control.fire_state_timer == 0)
			{
				new_state = _actor_fire_state_bursting;
			}
			break;

		case _actor_fire_state_bursting:
			if (actor->control.fire_state_timer == 0)
			{
				new_state = _actor_fire_state_pausing;
			}
			break;

		case _actor_fire_state_pausing:
			if (!hold_burst_start && actor->control.fire_state_timer == 0)
			{
				new_state = _actor_fire_state_bursting;
			}
			break;

		case _actor_fire_state_wild:
			if (actor->control.fire_state_timer == 0)
			{
				new_state = _actor_fire_state_none;
			}
			break;

		default:
			match_halt(THIS_FILE, 582);
			break;
	}

	if (new_state != NONE)
	{
		match_assert(THIS_FILE, 588, new_state!=actor->control.fire_state);

		switch (new_state)
		{
			case _actor_fire_state_holding:
				if (!actor_start_first_burst_delay(actor_index, firing_variant_definition) && !hold_burst_start)
				{
					new_state = _actor_fire_state_bursting;
					actor_start_burst(actor_index);
				}
				break;

			case _actor_fire_state_bursting:
				match_assert(THIS_FILE, 611, !hold_burst_start);
				actor_start_burst(actor_index);
				break;

			case _actor_fire_state_pausing:
				actor_start_pause(actor_index);
				break;
		}

		actor->control.fire_state = new_state;
	}

	{
		boolean shoot_primary = FALSE;
		boolean shoot_secondary = FALSE;

		actor->control.burst_aim_by_vector = FALSE;

		if (actor->control.fire_state == _actor_fire_state_wild)
		{
			shoot_primary = TRUE;
		}
		else if (actor->control.fire_state == _actor_fire_state_bursting)
		{
			long line_of_fire_ignore_unit_index = NONE;
			long blocking_prop_index;
			real_point3d gun_position;
			real_vector3d fire_vector;

			match_assert(THIS_FILE, 640, weapon_index != NONE);

			actor->control.burst_origin = actor->control.burst_initial_position;
#ifdef DEBUG
			actor_debug->burst_tracked_position = actor->control.burst_initial_position;
			actor_debug->burst_lead_vector = *global_zero_vector3d;
#endif

			if (actor->control.current_fire_target_type == _actor_fire_target_prop)
			{
				struct prop_datum *prop = prop_get(actor->control.current_fire_target_prop_index);
				real target_track_fraction;
				real target_lead_fraction;

#ifdef DEBUG
				actor_debug->burst_last_known_position = prop->center_of_mass;
#endif
				line_of_fire_ignore_unit_index = prop->attached_to_unit_index;

				target_track_fraction = firing_variant_definition->ranged_combat.target_track_fraction;
				target_track_fraction += game_difficulty_get_team_value(_game_difficulty_target_tracking_bonus, actor->meta.team_index);
				target_track_fraction = MIN(1.0f, target_track_fraction);

				if (target_track_fraction > 0.0f && !actor->control.current_fire_target_bombardment)
				{
					real_vector3d target_motion;

					vector_from_points3d(&actor->control.burst_initial_position, &prop->center_of_mass, &target_motion);
					point_from_line3d(&actor->control.burst_origin, &target_motion, firing_variant_definition->ranged_combat.target_track_fraction, &actor->control.burst_origin);
				}

#ifdef DEBUG
				actor_debug->burst_tracked_position = actor->control.burst_origin;
#endif

				target_lead_fraction = firing_variant_definition->ranged_combat.target_lead_fraction;
				target_lead_fraction += game_difficulty_get_team_value(_game_difficulty_target_leading_bonus, actor->meta.team_index);
				target_lead_fraction = MIN(1.0f, target_lead_fraction);

				if (target_lead_fraction > 0.0f)
				{
					real lead_time = weapon_estimate_time_to_target(weapon_index, actor->control.fire_burst_secondary ? 1 : 0, actor->control.current_fire_target_distance);
					real_vector3d lead_vector;

					scale_vector3d(&prop->velocity, lead_time, &lead_vector);
#ifdef DEBUG
					actor_debug->burst_lead_vector = lead_vector;
#endif
					point_from_line3d(&actor->control.burst_origin, &lead_vector, firing_variant_definition->ranged_combat.target_lead_fraction, &actor->control.burst_origin);
				}
			}
			else
			{
				match_assert(THIS_FILE, 707, actor->control.current_fire_target_type == _actor_fire_target_manual_point);
#ifdef DEBUG
				actor_debug->burst_last_known_position = actor->control.burst_origin;
#endif
			}

			add_vectors3d(&actor->control.burst_adjustment, &actor->control.burst_relative_position, &actor->control.burst_relative_position);
			point_from_line3d(&actor->control.burst_origin, &actor->control.burst_relative_position, 1.0f, &actor->control.burst_target);

			if (actor->input.vehicle_index != NONE)
			{
				unit_get_camera_position(actor->meta.unit_index, &gun_position);
			}
			else
			{
				real_vector3d *gun_offset = NULL;

				if (actor->control.crouching)
				{
					if (magnitude_squared3d(&firing_variant_definition->ranged_combat.gun_offset_crouch) > 0.0001f)
					{
						gun_offset = &firing_variant_definition->ranged_combat.gun_offset_crouch;
					}
					else if (magnitude_squared3d(&actor_definition->perception.gun_offset_crouch) > 0.0001f)
					{
						gun_offset = &actor_definition->perception.gun_offset_crouch;
					}
				}
				else
				{
					if (magnitude_squared3d(&firing_variant_definition->ranged_combat.gun_offset_stand) > 0.0001f)
					{
						gun_offset = &firing_variant_definition->ranged_combat.gun_offset_stand;
					}
					else if (magnitude_squared3d(&actor_definition->perception.gun_offset_stand) > 0.0001f)
					{
						gun_offset = &actor_definition->perception.gun_offset_stand;
					}
				}

				if (!gun_offset)
				{
					gun_position = actor->input.position.head_position;
				}
				else
				{
					real_vector3d horizontal_aiming_vector;

					vector_from_points3d(&actor->control.burst_target, &actor->input.position.body_position, &horizontal_aiming_vector);

					if (normalize2d((real_vector2d *)&horizontal_aiming_vector) > 0.0f)
					{
						horizontal_aiming_vector.k = 0.0f;
					}
					else
					{
						horizontal_aiming_vector = actor->input.facing_vector;
					}

					unit_estimate_position(
						actor->meta.unit_index,
						_unit_estimate_gun_position,
						&actor->input.position.body_position,
						&horizontal_aiming_vector,
						gun_offset,
						&gun_position);
				}
			}

			{
				boolean aim_linear;
				boolean aiming_success = weapon_aim(
					weapon_index,
					actor->control.fire_burst_secondary ? 1 : 0,
					&gun_position,
					&actor->control.burst_target,
					actor->control.current_fire_target_superballistic,
					&actor->control.burst_aim_vector,
					NULL,
					NULL,
					&aim_linear);

				match_assert(THIS_FILE, 784, aiming_success);
				match_assert_valid_real_normal3d(THIS_FILE, 785, &actor->control.burst_aim_vector);

				actor->control.burst_aim_by_vector = !aim_linear;
			}

			vector_from_points3d(&gun_position, &actor->control.burst_target, &fire_vector);

			if (ai_test_line_of_fire(actor_index, line_of_fire_ignore_unit_index, &gun_position, &fire_vector, &blocking_prop_index))
			{
				actor->control.blocked_communication_timer = 0;

				if (actor->control.fire_burst_secondary)
				{
					shoot_secondary = TRUE;
				}
				else
				{
					shoot_primary = TRUE;
				}
			}
			else
			{
				actor->control.blocked_communication_timer++;
				actor->control.fire_state_timer++;
				firing_decision = _firing_decision_blocked;

				if (actor->control.blocked_communication_timer >= 45 && actor->target.target_type >= 7)
				{
					long blocking_unit_index = NONE;

					if (blocking_prop_index != NONE)
					{
						blocking_unit_index = prop_get(blocking_prop_index)->unit_index;
					}

					ai_communication_event(_ai_communication_blocked, actor->meta.unit_index, blocking_unit_index, _comm_hostility_friend, NONE, NONE, NULL);
					actor->control.blocked_communication_timer = 0;
				}
			}
		}

		{
			boolean primary_trigger = FALSE;
			boolean secondary_trigger = FALSE;
			real analog_trigger = 0.0f;
			real rate_of_fire;

			if (shoot_primary)
			{
				rate_of_fire = firing_variant_definition->ranged_combat.rate_of_fire;

				if (actor->control.overcharging_weapon)
				{
					actor->control.overcharging_weapon = FALSE;
				}
				else if (rate_of_fire == 0.0f)
				{
					primary_trigger = TRUE;
					analog_trigger = 1.0f;
				}
				else if (actor->control.trigger_delay_timer == 0)
				{
					struct actor_burst_geometry *burst_geometry;
					struct actor_firing_pattern *firing_pattern;
					short delay;

					primary_trigger = TRUE;
					analog_trigger = 1.0f;
					rate_of_fire *= game_difficulty_get_team_value(_game_difficulty_rate_of_fire_scale, actor->meta.team_index);
					actor_combat_get_firing_parameters(actor_index, firing_variant_definition, &burst_geometry, &firing_pattern);

					if (firing_pattern && firing_pattern->rate_of_fire_modifier > 0.0f)
					{
						rate_of_fire *= firing_pattern->rate_of_fire_modifier;
					}

#ifdef DEBUG
					actor_debug->shooting_rof = rate_of_fire;
#endif
					delay = (short)fast_ftol(TICKS_PER_SECOND / rate_of_fire);
					actor->control.trigger_delay_timer = MAX(2, delay);
				}
			}
			else if (shoot_secondary)
			{
				if (actor->control.overcharging_weapon)
				{
					actor->control.overcharging_weapon = FALSE;
				}
				else
				{
					secondary_trigger = TRUE;
				}
			}
			else if (actor->control.overcharging_weapon)
			{
				primary_trigger = TRUE;
				analog_trigger = 1.0f;
			}

			actor_unit_control_primary_trigger(actor_index, primary_trigger, analog_trigger);
			actor_unit_control_secondary_trigger(actor_index, secondary_trigger);
		}
	}

#ifdef DEBUG
	actor_debug->firing_decision = firing_decision;
#endif

	return;
}

static boolean actor_combat_enable_special_fire_situation(long actor_index, short special_fire_situation)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean enable_special_firing = FALSE;

	switch (special_fire_situation)
	{
		case _actor_special_fire_situation_enemy_visible:
			enable_special_firing = actor->control.current_fire_target_type == _actor_fire_target_prop &&
				actor->target.target_type >= 8;
			break;

		case _actor_special_fire_situation_enemy_out_of_sight:
			enable_special_firing = actor->control.current_fire_target_type == _actor_fire_target_none &&
				actor->target.target_type >= 5 &&
				actor->target.target_really_alive &&
				actor->target.since_any_target_visible_timer >= 75;
			break;

		case _actor_special_fire_situation_strafing:
			enable_special_firing = actor->control.current_fire_target_type == _actor_fire_target_prop &&
				actor->target.target_type >= 8 &&
				actor->input.vehicle_gunner;
			break;
	}

	return enable_special_firing;
}

static boolean actor_combat_allow_special_fire_situation(long actor_index, short special_fire_situation)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean allow_special_firing = TRUE;

	if (special_fire_situation == _actor_special_fire_situation_strafing)
	{
		struct prop_datum *prop;

		match_assert(THIS_FILE, 970, actor->control.current_fire_target_type == _actor_fire_target_prop);

		prop = prop_get(actor->control.current_fire_target_prop_index);

		if (prop->vehicle_index != NONE)
		{
			allow_special_firing = TRUE;
		}
		else if (prop->player)
		{
			allow_special_firing = FALSE;
		}
		else
		{
			short enemy_count = 0;

			actor_combat_check_collateral_damage(actor_index, 6.0f, 0.0f, &prop->body_position, &enemy_count);
			allow_special_firing = enemy_count >= 3;
		}
	}

	return allow_special_firing;
}

void actor_combat_fire_wildly(long actor_index, long fire_ticks)
{
	struct actor_datum *actor = actor_get(actor_index);

	actor->control.fire_state = _actor_fire_state_wild;
	actor->control.fire_state_timer = (short)fire_ticks;
}

void actor_combat_disable_bursts(long actor_index, long disable_timer)
{
	struct actor_datum *actor = actor_get(actor_index);

	actor->control.burst_disable_timer = (short)MAX(actor->control.burst_disable_timer, disable_timer);
}

boolean actor_firing_blindly(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	return actor->control.fire_state == _actor_fire_state_wild;
}

boolean actor_combat_currently_firing_burst(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean firing = FALSE;

	if (actor->control.current_fire_target_type > _actor_fire_target_none)
	{
		firing = actor->control.fire_state == _actor_fire_state_bursting;
	}

	return firing;
}

struct weapon_definition *actor_get_weapon_definition(long actor_index)
{
	struct weapon_definition *weapon_definition = NULL;
	long weapon_index = actor_get_weapon(actor_index);

	if (weapon_index != NONE)
	{
		struct weapon_datum *weapon = weapon_get(weapon_index);

		weapon_definition = weapon_definition_get(weapon->definition_index);
	}

	return weapon_definition;
}

static void actor_get_weapon_vector(long actor_index, real_vector3d *weapon_vector)
{
	struct actor_datum *actor = actor_get(actor_index);
	long unit_index = actor->meta.unit_index;
	boolean locked = FALSE;

	match_assert(THIS_FILE, 1166, weapon_vector);

	if (actor->input.vehicle_gunner)
	{
		struct vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
		struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

		unit_index = actor->input.vehicle_index;

		if (TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_ai_weapon_cannot_rotate_bit))
		{
			*weapon_vector = vehicle->object.forward;
			locked = TRUE;
		}
	}

	if (!locked)
	{
		struct unit_datum *unit = unit_get(unit_index);

		unit_get_aiming_vector(unit_index, weapon_vector);
		unit_clip_to_aiming_bounds(unit_index, weapon_vector, TRUE);
	}

	return;
}

struct actor_variant_definition *actor_combat_get_firing_variant_definition(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_variant_definition *variant_definition = actor_variant_definition_get(actor->meta.variant_definition_index);
	struct weapon_definition *weapon_definition = actor_get_weapon_definition(actor_index);

	if (weapon_definition && weapon_definition->weapon.ai_firing_parameters.index != NONE)
	{
		variant_definition = actor_variant_definition_get(weapon_definition->weapon.ai_firing_parameters.index);
	}

	return variant_definition;
}

static void actor_combat_get_firing_parameters(long actor_index, struct actor_variant_definition *variant_definition, struct actor_burst_geometry **burst_geometry_reference, struct actor_firing_pattern **firing_pattern_reference)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_burst_geometry *burst_geometry = &variant_definition->ranged_combat.burst_geometry;
	struct actor_firing_pattern *firing_pattern = NULL;

	if (actor->emotions.berserk)
	{
		firing_pattern = &variant_definition->ranged_combat.berserk_pattern;
	}
	else if (actor->control.firing_at_new_target)
	{
		firing_pattern = &variant_definition->ranged_combat.new_target_pattern;
	}
	else if (actor->control.firing_while_moving)
	{
		firing_pattern = &variant_definition->ranged_combat.moving_pattern;
	}

	match_assert(THIS_FILE, 1677, burst_geometry_reference && firing_pattern_reference);

	*burst_geometry_reference = burst_geometry;
	*firing_pattern_reference = firing_pattern;

	return;
}

static struct projectile_definition *actor_get_grenade_definition(short grenade_type)
{
	struct game_globals_grenade *grenade = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->grenades, grenade_type, struct game_globals_grenade);
	struct projectile_definition *projectile_definition = NULL;

	if (grenade && grenade->projectile.index != NONE)
	{
		projectile_definition = projectile_definition_get(grenade->projectile.index);
	}

	return projectile_definition;
}

static void actor_combat_find_nearby_target(real_point3d *target_point, real miss_distance)
{
	real_vector3d offset_vector;
	real_point3d cast_from_point;
	real_point3d new_target;
	struct collision_result collision;

	point_from_line3d(target_point, global_up3d, 1.5f, &cast_from_point);
	vector3d_from_angle(&offset_vector, real_random_range(-_pi, _pi));
	point_from_line3d(&cast_from_point, &offset_vector, miss_distance, &new_target);

	if (collision_test_line(
		FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_back_facing_surfaces_bit) | FLAG(_collision_test_structure_bit),
		target_point,
		&cast_from_point,
		NONE,
		&collision))
	{
		cast_from_point = *target_point;
	}

	if (collision_test_line(
		FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_back_facing_surfaces_bit) | FLAG(_collision_test_structure_bit),
		&cast_from_point,
		&new_target,
		NONE,
		&collision))
	{
		real move_distance = MAX(0.0f, miss_distance * collision.t - 0.1f);

		point_from_line3d(&cast_from_point, &offset_vector, move_distance, &new_target);
	}

	*target_point = new_target;

	return;
}

static void actor_start_pause(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_burst_geometry *geometry;
	struct actor_firing_pattern *pattern;
	real burst_separation;

	actor_combat_get_firing_parameters(actor_index, actor_combat_get_firing_variant_definition(actor_index), &geometry, &pattern);

	burst_separation = real_random_range(geometry->burst_separation_lower_bound, geometry->burst_separation_upper_bound);
	burst_separation *= game_difficulty_get_team_value(_game_difficulty_burst_separation_delay_scale, actor->meta.team_index);

	if (pattern && pattern->burst_separation_modifier != 0.0f)
	{
		burst_separation *= pattern->burst_separation_modifier;
	}

	if (actor->external_orders.playfighting)
	{
		burst_separation *= 1.7f;
	}

	actor->control.fire_state_timer = (short)(burst_separation * TICKS_PER_SECOND);

	return;
}

static boolean actor_start_first_burst_delay(long actor_index, struct actor_variant_definition *variant_definition)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean fire_immediately = actor->orders.combat.override_firing_restrictions;

	if (actor->control.current_fire_target_type == _actor_fire_target_prop)
	{
		struct prop_datum *prop = prop_get(actor->control.current_fire_target_prop_index);

		if (prop_orphaned(prop))
		{
			actor->firing_positions.pursuit_fired_at_orphan = TRUE;
			fire_immediately = TRUE;
		}
	}

	if (fire_immediately)
	{
		actor->control.fire_state_timer = 0;
	}
	else
	{
		real first_burst_delay = real_random_range(variant_definition->ranged_combat.first_burst_delay_lower_bound, variant_definition->ranged_combat.first_burst_delay_upper_bound);

		actor->control.fire_state_timer = (short)(first_burst_delay * TICKS_PER_SECOND);
	}

	return !fire_immediately;
}

static boolean actor_combat_reaim_grenade(long actor_index, real_point3d const *grenade_origin)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_variant_definition *variant_definition = actor_variant_definition_get(actor->meta.variant_definition_index);
	struct projectile_definition *projectile_definition = actor_get_grenade_definition(variant_definition->grenade_combat.grenade_type);
	boolean success = FALSE;
	real_vector3d aim_vector;
	real aim_speed;
	real arc_time;
	boolean linear;

	match_assert(THIS_FILE, 1731, projectile_definition);

	if (projectile_aim(
		projectile_definition,
		grenade_origin,
		&actor->control.grenade_current_target,
		NULL,
		NULL,
		NULL,
		&actor->control.grenade_current_aim_speed,
		actor->control.grenade_current_lob,
		&aim_vector,
		&aim_speed,
		&arc_time,
		NULL,
		&linear))
	{
		real_vector2d horizontal_aiming_direction;

		horizontal_aiming_direction = *(real_vector2d *)&aim_vector;

		if (normalize2d(&horizontal_aiming_direction) > 0.0f &&
			dot_product2d(&horizontal_aiming_direction, (real_vector2d *)&actor->input.facing_vector) > 0.8660254f)
		{
			real_vector3d arc_initial_velocity;
			real arc_acceleration;

			scale_vector3d(&aim_vector, aim_speed, &arc_initial_velocity);
			arc_acceleration = linear ? 0.0f : projectile_get_ballistic_acceleration(projectile_definition);

			if (ai_test_ballistic_line_of_fire(
				actor_index,
				grenade_origin,
				arc_time,
				&arc_initial_velocity,
				arc_acceleration,
				actor->control.grenade_current_ignore_object_index,
				actor->input.vehicle_index != NONE))
			{
				actor->control.grenade_current_aim_vector = aim_vector;
				actor->control.grenade_current_aim_speed = aim_speed;
				success = TRUE;
			}
		}
	}

	return success;
}

static boolean actor_combat_build_grenade_trajectory(short grenade_type, real_point3d const *grenade_origin, real velocity_max, real_point3d const *desired_impact_point, real *optional_ballistic_fraction_min, boolean lob, real_vector3d *aim_vector, real *aim_speed, real *arc_time, real_vector3d *arc_initial_velocity, real *arc_acceleration)
{
	boolean success = FALSE;
	struct projectile_definition *projectile_definition;

	match_assert(THIS_FILE, 1780, grenade_origin && desired_impact_point && aim_vector && aim_speed);

	projectile_definition = actor_get_grenade_definition(grenade_type);

	if (projectile_definition)
	{
		boolean linear = FALSE;

		if (projectile_aim(
			projectile_definition,
			grenade_origin,
			desired_impact_point,
			&velocity_max,
			NULL,
			optional_ballistic_fraction_min,
			NULL,
			FALSE,
			aim_vector,
			aim_speed,
			arc_time,
			NULL,
			&linear))
		{
			success = TRUE;

			if (arc_initial_velocity)
			{
				scale_vector3d(aim_vector, *aim_speed, arc_initial_velocity);
			}

			if (arc_acceleration)
			{
				*arc_acceleration = linear ? 0.0f : projectile_get_ballistic_acceleration(projectile_definition);
			}
		}
	}

	return success;
}

boolean actor_combat_find_grenade_target(long actor_index, real_point3d *grenade_target, long *grenade_target_prop_index, long *grenade_ignore_object_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_variant_definition *variant_definition = actor_variant_definition_get(actor->meta.variant_definition_index);
	boolean success = FALSE;

	if (actor->target.target_prop_index != NONE)
	{
		struct prop_datum *prop = prop_get(actor->target.target_prop_index);

		if (prop->enemy &&
			!prop->dead &&
			(prop_acknowledged(prop) || prop->state == 4) &&
			prop->distance > variant_definition->grenade_combat.grenade_range_lower_bound &&
			prop->distance < variant_definition->grenade_combat.grenade_range_upper_bound)
		{
			*grenade_target = prop->body_position;
			grenade_target->z += 0.2f;
			success = TRUE;
			*grenade_target_prop_index = actor->target.target_prop_index;
			*grenade_ignore_object_index = prop->vehicle_index;

			if (actor->external_orders.playfighting)
			{
				actor_combat_find_nearby_target(grenade_target, 1.5f);
			}
		}
	}

	return success;
}

boolean actor_combat_check_collateral_damage(long actor_index, real enemy_radius, real collateral_damage_radius, real_point3d const *target_point, short *enemy_count_reference)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_variant_definition *variant_definition = actor_variant_definition_get(actor->meta.variant_definition_index);
	boolean success = TRUE;
	short enemy_count = 0;
	short enemy_actor_count = 0;
	long enemy_actor_indices[MAXIMUM_COLLATERAL_DAMAGE_ENEMY_ACTORS];

	{
		struct prop_iterator prop_iterator;
		struct prop_datum *prop;

		prop_iterator_new(&prop_iterator, actor_index);

		for (prop = prop_iterator_next(&prop_iterator); prop; prop = prop_iterator_next(&prop_iterator))
		{
			if (prop_acknowledged(prop) && !prop->dead)
			{
				if (prop->enemy)
				{
					if (distance_squared3d(&prop->body_position, target_point) < enemy_radius * enemy_radius)
					{
						if (prop->player)
						{
							enemy_count += 10;
						}
						else if (prop->vehicle_index != NONE)
						{
							enemy_count += 5;
						}
						else if (prop->actor_index != NONE)
						{
							if (enemy_actor_count < NUMBEROF(enemy_actor_indices))
							{
								enemy_actor_indices[enemy_actor_count++] = prop->actor_index;
							}

							if (prop->swarm)
							{
								enemy_count += actor_get(prop->actor_index)->meta.swarm_unit_count;
							}
							else
							{
								enemy_count++;
							}
						}
					}
				}
				else if (collateral_damage_radius > 0.0f)
				{
					if (distance_squared3d(&prop->body_position, target_point) < collateral_damage_radius * collateral_damage_radius)
					{
						success = FALSE;
						break;
					}
				}
			}
		}
	}

	if (enemy_radius > 0.0f && actor->target.target_prop_index != NONE)
	{
		struct prop_datum *target_prop = prop_get(actor->target.target_prop_index);

		if (target_prop->actor_index != NONE)
		{
			struct actor_datum *target_actor = actor_get(target_prop->actor_index);

			if (target_actor->meta.encounter_index != NONE)
			{
				struct encounter_actor_iterator iterator;
				struct actor_datum *friend_actor;

				encounter_actor_iterator_new(&iterator, target_actor->meta.encounter_index);

				for (friend_actor = encounter_actor_iterator_next(&iterator); friend_actor; friend_actor = encounter_actor_iterator_next(&iterator))
				{
					boolean found = FALSE;
					short i;

					for (i = 0; i < enemy_actor_count; i++)
					{
						if (enemy_actor_indices[i] == iterator.index)
						{
							found = TRUE;
							break;
						}
					}

					if (!found &&
						distance_squared3d(&friend_actor->input.position.body_position, target_point) < enemy_radius * enemy_radius)
					{
						if (friend_actor->meta.swarm)
						{
							enemy_count += friend_actor->meta.swarm_unit_count;
						}
						else
						{
							enemy_count++;
						}
					}
				}
			}
		}
	}

	if (success && actor->meta.encounter_index != NONE && collateral_damage_radius > 0.0f)
	{
		struct encounter_actor_iterator iterator;
		struct actor_datum *friend_actor;

		encounter_actor_iterator_new(&iterator, actor->meta.encounter_index);

		for (friend_actor = encounter_actor_iterator_next(&iterator); friend_actor; friend_actor = encounter_actor_iterator_next(&iterator))
		{
			if (distance_squared3d(&friend_actor->input.position.body_position, target_point) < collateral_damage_radius * collateral_damage_radius)
			{
				success = FALSE;
				break;
			}
		}
	}

	if (enemy_count_reference)
	{
		*enemy_count_reference = enemy_count;
	}

	return success;
}

boolean actor_combat_plan_grenade_trajectory(long actor_index, short trajectory_type, real_point3d const *grenade_target, long grenade_target_prop_index, long grenade_ignore_object_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_variant_definition *variant_definition = actor_variant_definition_get(actor->meta.variant_definition_index);
	real_point3d grenade_origin = actor->input.position.head_position;
	boolean success = FALSE;
	real_vector3d aim_vector;
	real aim_speed;
	real arc_time;
	real_vector3d arc_initial_velocity;
	real arc_acceleration;

	if (actor_combat_build_grenade_trajectory(
			variant_definition->grenade_combat.grenade_type,
			&grenade_origin,
			variant_definition->grenade_combat.grenade_maximum_velocity,
			grenade_target,
			NULL,
			FALSE,
			&aim_vector,
			&aim_speed,
			&arc_time,
			&arc_initial_velocity,
			&arc_acceleration))
	{
		if (ai_test_ballistic_line_of_fire(
			actor_index,
			&grenade_origin,
			arc_time,
			&arc_initial_velocity,
			arc_acceleration,
			grenade_ignore_object_index,
			actor->input.vehicle_index != NONE))
		{
			actor->control.grenade_current_target = *grenade_target;
			actor->control.grenade_current_prop_index = grenade_target_prop_index;
			actor->control.grenade_current_ignore_object_index = grenade_ignore_object_index;
			actor->control.grenade_current_aim_vector = aim_vector;
			actor->control.grenade_current_aim_speed = aim_speed;
			actor->control.grenade_current_lob = FALSE;
			success = TRUE;
		}
	}

	return success;
}

long actor_aim_projectile(long actor_index, real_point3d const *origin, real_vector3d *vector, real *error_reference)
{
	struct actor_datum *actor = actor_get(actor_index);
	long aim_unit_index = NONE;

	if (actor->control.fire_state == _actor_fire_state_bursting)
	{
#ifdef DEBUG
		struct actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];

		actor_debug->aim_last_time = game_time_get();
#endif

		if (actor->control.current_fire_target_type == _actor_fire_target_prop && actor->control.current_fire_target_prop_index != NONE)
		{
			struct prop_datum *prop = prop_get(actor->control.current_fire_target_prop_index);

			if (prop_acknowledged(prop))
			{
				aim_unit_index = prop->unit_index;
			}
		}

		match_assert(THIS_FILE, 1071, vector);

#ifdef DEBUG
		actor_debug->aim_last_by_vector = actor->control.burst_aim_by_vector;
		actor_debug->aim_last_origin = *origin;
#endif

		if (actor->control.burst_aim_by_vector)
		{
			*vector = actor->control.burst_aim_vector;
		}
		else
		{
#ifdef DEBUG
			actor_debug->aim_last_target = actor->control.burst_target;
#endif
			vector_from_points3d(origin, &actor->control.burst_target, vector);
			normalize3d(vector);
		}

		match_assert_valid_real_normal3d(THIS_FILE, 1090, vector);

#ifdef DEBUG
		actor_debug->aim_last_vector = *vector;
#endif

		{
			real_vector3d weapon_vector;

			actor_get_weapon_vector(actor_index, &weapon_vector);

			if (dot_product3d(vector, &weapon_vector) < 0.8660254f)
			{
				real_vector3d rotation_axis;
				boolean rotate = TRUE;

				cross_product3d(&weapon_vector, vector, &rotation_axis);

				if (normalize3d(&rotation_axis) == 0.0f)
				{
					perpendicular3d(&weapon_vector, &rotation_axis);

					if (normalize3d(&rotation_axis) == 0.0f)
					{
						rotate = FALSE;
					}
				}

				*vector = weapon_vector;

				if (rotate)
				{
					rotate_vector_about_axis(vector, &rotation_axis, 0.5f, 0.8660254f);
				}

#ifdef DEBUG
				actor_debug->aim_last_rotated = TRUE;
				actor_debug->aim_last_rotated_original_vector = weapon_vector;
				actor_debug->aim_last_rotated_vector = *vector;
#endif
			}
#ifdef DEBUG
			else
			{
				actor_debug->aim_last_rotated = FALSE;
			}
#endif
		}

		*error_reference = actor->control.burst_error;
	}

	return aim_unit_index;
}

static void actor_start_burst(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_variant_definition *variant_definition = actor_combat_get_firing_variant_definition(actor_index);
	boolean bombard = FALSE;
	struct actor_burst_geometry *geometry;
	struct actor_firing_pattern *pattern;
	real_point3d origin;
	real_vector3d offset;
	real_vector3d adjustment;

	if (actor->control.next_burst_secondary &&
		!actor_combat_allow_special_fire_situation(actor_index, variant_definition->ranged_combat.special_fire_situation))
	{
		actor->control.next_burst_secondary = FALSE;
	}

	actor->control.fire_burst_secondary = actor->control.next_burst_secondary;
	actor->control.next_burst_secondary = FALSE;

	if (actor->input.vehicle_index == NONE)
	{
		actor->control.firing_while_moving = actor->input.in_midair || actor->control.moving;
	}
	else
	{
		struct vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);

		actor->control.firing_while_moving = magnitude_squared3d(&vehicle->object.translational_velocity) > 1.0f;
	}

	{
		real new_target_time = variant_definition->ranged_combat.new_target_pattern_time;

		new_target_time *= game_difficulty_get_team_value(_game_difficulty_new_target_delay_scale, actor->meta.team_index);
		actor->control.firing_at_new_target = actor->control.current_fire_target_timer < new_target_time * TICKS_PER_SECOND;
	}

	actor_combat_get_firing_parameters(actor_index, variant_definition, &geometry, &pattern);

	{
		real burst_duration;

		if (actor->orders.combat.override_burst_duration > 0.0f)
		{
			burst_duration = actor->orders.combat.override_burst_duration;
		}
		else
		{
			burst_duration = real_random_range(geometry->burst_duration_lower_bound, geometry->burst_duration_upper_bound);

			if (pattern && pattern->burst_duration_modifier != 0.0f)
			{
				burst_duration *= pattern->burst_duration_modifier;
			}

			if (actor->external_orders.playfighting)
			{
				burst_duration *= 0.6f;
			}
		}

		actor->control.fire_state_timer = (short)(burst_duration * TICKS_PER_SECOND);
	}

	{
		real burst_error = variant_definition->ranged_combat.projectile_error_angle;

		burst_error *= game_difficulty_get_team_value(_game_difficulty_fire_projectile_error_scale, actor->meta.team_index);

		if (pattern && pattern->error_angle_modifier != 0.0f)
		{
			burst_error *= pattern->error_angle_modifier;
		}

		if (actor->external_orders.playfighting)
		{
			burst_error = burst_error * 2.0f + 0.017453292f;
		}

		actor->control.burst_error = burst_error;
	}

	actor->control.burst_damage_modifier = 0.0f;

	if (variant_definition->ranged_combat.weapon_damage_modifier > 0.0f)
	{
		actor->control.burst_damage_modifier = variant_definition->ranged_combat.weapon_damage_modifier;

#ifdef DEBUG
		if (ai_debug.print_damage_modifiers)
		{
			console_printf(FALSE, "%s: manual damage modifier %.2f",
				tag_name_strip_path(tag_get_name(actor->meta.variant_definition_index)),
				actor->control.burst_damage_modifier);
		}
#endif
	}
	else if (variant_definition->ranged_combat.damage_per_second > 0.0f)
	{
		long weapon_index = actor_get_weapon(actor_index);

		if (weapon_index != NONE)
		{
			struct weapon_datum *weapon = weapon_get(weapon_index);
			real rounds_per_second;
			real damage_potential = weapon_definition_get_damage_potential(weapon->definition_index, &rounds_per_second);
			real damage_per_second;

			if (variant_definition->ranged_combat.rate_of_fire > 0.0f && rounds_per_second > variant_definition->ranged_combat.rate_of_fire)
			{
				rounds_per_second = variant_definition->ranged_combat.rate_of_fire;
			}

			damage_per_second = rounds_per_second * damage_potential;

			if (damage_per_second > 0.0f)
			{
				actor->control.burst_damage_modifier = variant_definition->ranged_combat.damage_per_second / damage_per_second;

#ifdef DEBUG
				if (ai_debug.print_damage_modifiers)
				{
					console_printf(FALSE, "%s: proj %.1f rof %.1f dmg/s %.1f -> to get %.1f mod= %.2f",
						tag_name_strip_path(tag_get_name(actor->meta.variant_definition_index)),
						damage_potential,
						rounds_per_second,
						damage_per_second,
						variant_definition->ranged_combat.damage_per_second,
						actor->control.burst_damage_modifier);
				}
#endif
			}
		}
	}

	if (actor->control.fire_burst_secondary || actor->control.overcharging_weapon)
	{
		if (variant_definition->ranged_combat.special_damage_modifier > 0.0f)
		{
			actor->control.burst_damage_modifier *= variant_definition->ranged_combat.special_damage_modifier;
		}

		actor->control.burst_error += variant_definition->ranged_combat.special_projectile_error;
	}

	if (variant_definition->ranged_combat.weapon_bombardment_range > 0.0f &&
		actor->control.current_fire_target_type == _actor_fire_target_prop)
	{
		struct prop_datum *prop = prop_get(actor->control.current_fire_target_prop_index);

		bombard = !(prop_acknowledged(prop) && prop->visibility);
	}

	origin = actor->control.current_fire_target_position;

	if (bombard)
	{
		actor_combat_find_nearby_target(&origin, variant_definition->ranged_combat.weapon_bombardment_range);
	}

	{
		real_vector3d x;
		real_vector3d y;
		real_vector3d z;

		vector_from_points3d(&actor->input.position.head_position, &origin, &z);
		set_real_vector3d(&y, 0.0f, 0.0f, 1.0f);
		cross_product3d(&z, &y, &x);
		normalize3d(&x);

		if (random_boolean())
		{
			negate_vector3d(&x, &x);
		}

		{
			real offset_angle = real_random_range(-geometry->burst_origin_angle, geometry->burst_origin_angle);
			real return_angle = real_random_range(-geometry->burst_return_angle, geometry->burst_return_angle) + offset_angle;
			real offset_radius = game_difficulty_get_team_value(_game_difficulty_burst_error_scale, actor->meta.team_index) * geometry->burst_origin_radius;
			real return_radius = real_random_range(geometry->burst_return_length_lower_bound, geometry->burst_return_length_upper_bound);
			real cosine_offset_angle;
			real sine_offset_angle;
			real cosine_return_angle;
			real sine_return_angle;

			return_radius *= game_difficulty_get_team_value(_game_difficulty_burst_error_scale, actor->meta.team_index);

			if (actor->external_orders.playfighting)
			{
				offset_radius *= 2.0f;
				return_radius *= 2.0f;
			}

			if (actor->control.fire_state_timer > 0 && geometry->burst_maximum_angular_velocity > 0.0f)
			{
				real maximum_burst_angle = (real)actor->control.fire_state_timer * geometry->burst_maximum_angular_velocity * (1.0f / TICKS_PER_SECOND);
				real maximum_burst_size;

				maximum_burst_angle = MIN(maximum_burst_angle, _pi / 4.0f);
				maximum_burst_size = tangent(maximum_burst_angle) * actor->control.current_fire_target_range;

				if (offset_radius > maximum_burst_size)
				{
					if (offset_radius < maximum_burst_size * 1.5f)
					{
						real burst_length_adjustment = offset_radius / maximum_burst_size;

						actor->control.fire_state_timer = (short)fast_ftol((real)actor->control.fire_state_timer * burst_length_adjustment);
					}
					else
					{
						actor->control.fire_state_timer = (short)fast_ftol((real)actor->control.fire_state_timer * 1.5f);
						maximum_burst_size *= 1.5f;
						return_radius *= maximum_burst_size / offset_radius;
						offset_radius = maximum_burst_size;
					}
				}
			}

			cosine_offset_angle = cosine(offset_angle);
			sine_offset_angle = sine(offset_angle);
			cosine_return_angle = cosine(return_angle);
			sine_return_angle = sine(return_angle);

			offset.i = (x.i * cosine_offset_angle + y.i * sine_offset_angle) * offset_radius;
			offset.j = (x.j * cosine_offset_angle + y.j * sine_offset_angle) * offset_radius;
			offset.k = (x.k * cosine_offset_angle + y.k * sine_offset_angle) * offset_radius;

			adjustment.i = -return_radius * (x.i * cosine_return_angle + y.i * sine_return_angle);
			adjustment.j = -return_radius * (x.j * cosine_return_angle + y.j * sine_return_angle);
			adjustment.k = -return_radius * (x.k * cosine_return_angle + y.k * sine_return_angle);

			if (actor->control.fire_state_timer > 0)
			{
				scale_vector3d(&adjustment, 1.0f / (real)actor->control.fire_state_timer, &adjustment);
			}
		}
	}

	actor->control.burst_initial_position = origin;
	actor->control.burst_relative_position = offset;
	actor->control.burst_adjustment = adjustment;
	point_from_line3d(&actor->control.burst_initial_position, &actor->control.burst_relative_position, 1.0f, &actor->control.burst_target);

	if (actor->state.combat_status >= 7)
	{
		short communication_type;
		boolean is_ally = FALSE;
		long target_unit_index = NONE;

		if (actor->control.current_fire_target_type == _actor_fire_target_prop)
		{
			struct prop_datum *prop = prop_get(actor->control.current_fire_target_prop_index);

			is_ally = prop->ally;
			target_unit_index = prop->unit_index;
		}

		if (actor->emotions.berserk)
		{
			communication_type = _ai_communication_shooting_berserk;
		}
		else if (is_ally)
		{
			communication_type = _ai_communication_shooting_traitor;
		}
		else if (actor->situation.cumulative_threats[1] >= 5)
		{
			communication_type = _ai_communication_shooting_group;
		}
		else
		{
			communication_type = actor->input.vehicle_gunner ? _ai_communication_shooting_vehicle : _ai_communication_shooting;
		}

		ai_communication_event(communication_type, actor->meta.unit_index, target_unit_index, _comm_hostility_enemy, NONE, NONE, NULL);
	}

	return;
}

static boolean actor_combat_retarget_grenade(long actor_index, real_point3d const *desired_grenade_target)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_variant_definition *variant_definition = actor_variant_definition_get(actor->meta.variant_definition_index);
	boolean success = FALSE;

	if (actor_combat_check_collateral_damage(
		actor_index,
		variant_definition->grenade_combat.enemy_radius,
		variant_definition->grenade_combat.collateral_damage_radius,
		desired_grenade_target,
		NULL))
	{
		actor->control.grenade_current_target = *desired_grenade_target;
		success = TRUE;
	}

	return success;
}

long actor_aim_grenade(long actor_index, real_point3d const *origin, real_vector3d *initial_velocity)
{
	struct actor_datum *actor = actor_get(actor_index);
	long target_prop_index = actor->control.grenade_current_prop_index;
	long aim_unit_index = NONE;
	real_vector3d aim_vector;

	if (target_prop_index != NONE)
	{
		struct prop_datum *prop = prop_get(target_prop_index);

		if (prop_acknowledged(prop))
		{
			aim_unit_index = prop->unit_index;
		}

		if (prop->state < 0 || prop->state > 1)
		{
			real_point3d target_point = prop->body_position;

			target_point.z += 0.2f;
			actor_combat_retarget_grenade(actor_index, &target_point);
		}
	}

	actor_combat_reaim_grenade(actor_index, origin);

	if (actor->input.vehicle_index == NONE)
	{
		real_vector2d horizontal_direction;

		aim_vector = actor->control.grenade_current_aim_vector;
		horizontal_direction = *(real_vector2d *)&aim_vector;

		if (normalize2d(&horizontal_direction) > 0.0f &&
			dot_product2d(&horizontal_direction, (real_vector2d *)&actor->input.facing_vector) < 0.8660254f)
		{
			real_vector3d new_aim_vector = actor->input.facing_vector;
			boolean clockwise = cross_product2d((real_vector2d *)&actor->input.facing_vector, &horizontal_direction) > 0.0f;

			rotate_vector_about_axis(&new_aim_vector, global_up3d, (clockwise ? 1 : -1) * 0.5f, 0.8660254f);
			scale_vector2d((real_vector2d *)&new_aim_vector, magnitude2d((real_vector2d *)&aim_vector), (real_vector2d *)&new_aim_vector);
			new_aim_vector.k = aim_vector.k;

			match_assert_valid_real_normal3d(THIS_FILE, 1865, &new_aim_vector);

			aim_vector = new_aim_vector;
		}
	}

	scale_vector3d(&aim_vector, actor->control.grenade_current_aim_speed, initial_velocity);

	return aim_unit_index;
}
