#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_manager.h"
#include "ai/ai.h"
#include "ai/event_handling.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);
#include "effects/contrails.h"
#include "effects/effect_definitions.h"
#include "effects/effects.h"
#include "effects/material_effect_definitions.h"
#include "effects/material_effects.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_owner.h"
#include "objects/damage_reporting.h"
#include "objects/object_definitions.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "objects/widgets/widgets.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_usage.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collisions.h"
#include "physics/physics_constants.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_projectiles.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\items\\projectiles.cpp"

static real const k_bounce_surface_k_threshold = 0.3f;

#define GUIDED_PROJECTILE_RANGE_INNER_DISTANCE 2.0f
#define GUIDED_PROJECTILE_RANGE_OUTER_DISTANCE 10.0f
#define GUIDED_PROJECTILE_RANGE_INNER_RADIUS 0.0f
#define GUIDED_PROJECTILE_RANGE_OUTER_RADIUS 0.8f
#define GUIDED_PROJECTILE_WANDER_PERIOD 3.0f

#define MAXIMUM_PROJECTILE_LEADING_TIME 2.0f
#define MAXIMUM_PROJECTILE_LEADING_DISTANCE 2.0f
#define MAXIMUM_ROBOTRON_STEERING_RADIUS 2.0f

enum
{
	MAXIMUM_PROJECTILE_COLLISIONS_PER_UPDATE = 10
};

/* ---------- prototypes */

void projectile_translate(long projectile_index, real_vector3d *unswept_velocity, bool initial_update, real_point3d *out_collision_point);
static void projectile_set_action(long projectile_index, short action);
__declspec(noinline) void projectile_adjust_for_angular_velocity_change(long object_index);
void projectile_calculate_maximum_damage_distance(long projectile_index);
void projectile_detonate(long projectile_index, bool first_collision, real time_left, bool force_ground);
__declspec(noinline) long projectile_get_tracer_contrail_index(long projectile_index);
s_projectile_material_response_definition const *projectile_definition_find_material_response(projectile_definition *projectile_definition, c_global_material_type root_global_material_type);
void projectile_get_effects(real_point3d const *origin, projectile_definition *projectile_definition, e_effect_type effect_type, c_global_material_type material_type, long *base_effect_index, long *sweetener_effect_index, long *secondary_effect_index, long *base_sound_index, long *sweetener_sound_index, long *secondary_sound_index);
real projectile_definition_get_velocity_multiplier(long projectile_definition_index, long player_index);

/* ---------- globals */

static profile_section projectile_action_update = { "projectile_action_update", NONE, true };
static profile_section projectile_update_c = { "projectile_update_c", NONE, true };
static profile_section projectile_update_bf = { "projectile_update_bf", NONE, true };
static profile_section projectile_update_be = { "projectile_update_be", NONE, true };
static profile_section projectile_update_bd = { "projectile_update_bd", NONE, true };
static profile_section projectile_update_bc = { "projectile_update_bc", NONE, true };
static profile_section projectile_update_bb = { "projectile_update_bb", NONE, true };
static profile_section projectile_update_ba = { "projectile_update_ba", NONE, true };
static profile_section projectile_inner_update = { "projectile_inner_update", NONE, true };
static profile_section projectile_update_b = { "projectile_update_b", NONE, true };
static profile_section projectile_update_a = { "projectile_update_a", NONE, true };
static profile_section projectile_update_section = { "projectile_update", NONE, true };

static profile_section projectile_collision_f_section = { "projectile_collision_f", NONE, true };
static profile_section projectile_collision_timer_effect_section = { "projectile_collision_effect", NONE, true };
static profile_section projectile_collision_effect_section = { "projectile_collision_effect", NONE, true };
static profile_section projectile_collision_e_section = { "projectile_collision_e", NONE, true };
static profile_section projectile_collision_d_section = { "projectile_collision_d", NONE, true };
static profile_section projectile_collision_c_section = { "projectile_collision_c", NONE, true };
static profile_section projectile_collision_b_section = { "projectile_collision_b", NONE, true };
static profile_section projectile_collision_a_section = { "projectile_collision_a", NONE, true };
static profile_section projectile_collision_section = { "projectile_collision", NONE, true };

/* ---------- code */

void projectiles_initialize(void)
{
}

void projectiles_initialize_for_new_map(void)
{
}

void projectiles_dispose_from_old_map(void)
{
}

void projectiles_dispose(void)
{
}

void projectile_kill_tracer(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	projectile->projectile.flags.set(_projectile_tracer_bit, false);
}

void projectiles_delete_all(void)
{
	if (!game_is_predicted())
	{
		c_object_iterator<projectile_datum> iterator;

		iterator.begin(_object_mask_projectile, 0);
		while (iterator.next())
		{
			object_delete(iterator.get_index());
		}
	}
}

void projectile_targeting_data_new(s_projectile_targeting_data *targeting_data)
{
	targeting_data->object_index = NONE;
	*(long *)&targeting_data->model_target_index = NONE;
}

bool projectile_targeting_data_valid(s_projectile_targeting_data const *targeting_data)
{
	return targeting_data->object_index != NONE && object_try_and_get_and_verify_type(targeting_data->object_index, _object_mask_all) != NULL;
}

void projectile_targeting_data_get_ideal_point(s_projectile_targeting_data const *targeting_data, real_point3d *ideal_point)
{
	long target_object_index = targeting_data->object_index;
	object_datum const *target_object = object_get(target_object_index);

	if (*(long const *)&targeting_data->model_target_index == NONE)
	{
		unit_get_body_position(target_object_index, ideal_point);
	}
	else
	{
		object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, target_object->definition_index);
		match_assert(THIS_FILE, 418, object_definition);
		s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
		s_model_target *target = TAG_BLOCK_GET_ELEMENT(&model_definition->targets, *(long const *)&targeting_data->model_target_index, s_model_target);
		match_assert(THIS_FILE, 425, target);
		object_marker markers[2];
		long marker_count = object_get_markers_by_string_id(target_object_index, target->marker_name, markers, 2);

		if (marker_count > 0)
		{
			*ideal_point = markers[0].matrix.origin;
		}
		else
		{
			unit_get_body_position(target_object_index, ideal_point);
		}
	}
}

void projectile_targeting_data_get_target_velocity(s_projectile_targeting_data const *targeting_data, real_vector3d *velocity)
{
	object_get_velocities(targeting_data->object_index, velocity, NULL);
}

void projectile_set_targeting_data(long projectile_object_index, s_projectile_targeting_data *targeting_data)
{
	projectile_datum *projectile = projectile_get(projectile_object_index);

	projectile->projectile.targeting_data = *targeting_data;
}

void projectile_set_as_boarding(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	projectile->projectile.flags.set(_projectile_boarding_bit, true);
}

void projectile_make_tracer(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	projectile->projectile.flags.set(_projectile_tracer_bit, true);
}

bool projectile_update(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	bool at_rest_on_early_mover = projectile->projectile.flags.test(_projectile_at_rest_on_early_mover_object_bit);
	bool at_rest = projectile->object.physics_flags.test(_object_at_rest_bit);
	real_vector3d unswept_velocity = projectile->object.translational_velocity;
	bool accepted_local_space;
	real_vector3d local_space_velocity;

	accepted_local_space = (!at_rest || at_rest_on_early_mover) &&
		object_move_in_early_mover_local_space(projectile_index, &local_space_velocity, &unswept_velocity, projectile->projectile.flags.test(_projectile_has_local_space_velocity_bit));

	projectile_translate(projectile_index, &unswept_velocity, false, NULL);

	if (accepted_local_space)
	{
		add_vectors3d(&projectile->object.translational_velocity, &local_space_velocity, &projectile->object.translational_velocity);
	}

	match_assert_valid_real_vector3d_axes2(THIS_FILE, 603, &projectile->object.forward, &projectile->object.up);

	return true;
}

void projectile_initial_update(long projectile_index, real_point3d *out_collision_point)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
	match_assert(THIS_FILE, 1133, projectile_definition);

	if (projectile_definition->projectile.flags.test(_projectile_instantaneous_update_bit))
	{
		real_vector3d unswept_velocity = projectile->object.translational_velocity;

		projectile_translate(projectile_index, &unswept_velocity, true, out_collision_point);
	}
}

real projectile_get_ballistic_acceleration(long projectile_definition_index)
{
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	match_assert(THIS_FILE, 1150, projectile_definition);

	return -global_gravity_get() * projectile_definition->projectile.air_gravity_scale;
}

bool projectile_aim_ballistic(
	real base_velocity,
	real gravity_scale,
	real_point3d const *origin,
	real_point3d const *target_point,
	real *result_velocity_min,
	real *target_ballistic_fraction_min,
	real *forced_velocity,
	bool lob,
	real_vector3d *result_aim_vector,
	real *result_velocity,
	real *result_time,
	real *result_distance,
	real *result_vertical_velocity,
	real *result_horizontal_velocity)
{
	real calculated_velocity = base_velocity;
	real calculated_distance;
	real calculated_time;
	real_vector3d aim_vector;
	real_vector3d target_vector;
	real vertical_distance;
	real horizontal_distance_squared;
	real horizontal_distance;
	real gravity;
	real vertical_velocity;
	real horizontal_velocity;
	bool aiming_successful = true;

	vector_from_points3d(origin, target_point, &target_vector);
	vertical_distance = target_vector.k;
	horizontal_distance_squared = magnitude_squared2d((real_vector2d const *)&target_vector);
	horizontal_distance = square_root(horizontal_distance_squared);
	gravity = _tmpl_MAX<real>(0.0f, global_gravity_get() * gravity_scale);

	if (gravity > 0.0f && (horizontal_distance > 0.0001f || vertical_distance > 0.0001f))
	{
		{
			real a = gravity * gravity / 4.0f;
			real c = vertical_distance * vertical_distance + horizontal_distance_squared;
			real t_max;
			real v_min;
			bool found_solution = false;

			match_assert(THIS_FILE, 1216, 4.0f * a * c >= 0.0f);

			{
				real b_max = -square_root(4.0f * a * c);
				real t_squared_max = -b_max / (2.0f * a);
				real v_squared_min;

				match_assert(THIS_FILE, 1220, t_squared_max >= 0.0f);
				t_max = square_root(t_squared_max);

				v_squared_min = gravity * vertical_distance - b_max;
				if (v_squared_min < 0.0f)
				{
					v_min = 0.0f;
				}
				else
				{
					v_min = square_root(v_squared_min);
				}
			}

			if (result_velocity_min)
			{
				*result_velocity_min = v_min;
			}

			if (forced_velocity)
			{
				calculated_velocity = *forced_velocity;
			}
			else
			{
				calculated_velocity = base_velocity;

				if (target_ballistic_fraction_min && *target_ballistic_fraction_min > 0.0f)
				{
					real t_desired = *target_ballistic_fraction_min * t_max;
					real t_desired_sq;
					real b_desired;
					real v_desired_sq;
					real v_desired;

					t_desired = PIN(t_desired, 0.001f, t_max);
					t_desired_sq = t_desired * t_desired;
					b_desired = -(a * t_desired_sq + c / t_desired_sq);
					v_desired_sq = gravity * vertical_distance - b_desired;
					match_assert(THIS_FILE, 1267, v_desired_sq > 0.0f);
					v_desired = square_root(v_desired_sq);

					calculated_velocity = MIN(calculated_velocity, v_desired);
				}
			}

			if (calculated_velocity >= v_min)
			{
				real b = gravity * vertical_distance - calculated_velocity * calculated_velocity;
				real disc = b * b - 4.0f * a * c;
				real t_squared;

				if (b < 0.0f && disc >= 0.0f)
				{
					t_squared = (-b + (lob ? 1 : -1) * square_root(disc)) / (2.0f * a);
					if (t_squared > 0.0f)
					{
						calculated_time = square_root(t_squared);
						found_solution = true;
					}
				}
			}

			if (!found_solution)
			{
				aiming_successful = false;
				calculated_time = t_max;
				calculated_velocity = v_min;
			}
		}

		match_assert(THIS_FILE, 1303, calculated_time>0.0f);

		aim_vector.i = target_vector.i / calculated_time;
		aim_vector.j = target_vector.j / calculated_time;
		aim_vector.k = vertical_distance / calculated_time + 0.5f * gravity * calculated_time;

		horizontal_velocity = magnitude2d((real_vector2d const *)&aim_vector);
		vertical_velocity = aim_vector.k;
		calculated_distance = calculated_time * calculated_velocity;

		if (normalize3d(&aim_vector) == 0.0f)
		{
			aiming_successful = false;
			aim_vector = target_vector;
			if (normalize3d(&aim_vector) == 0.0f)
			{
				aim_vector = *global_up3d;
			}
		}

		match_assert(THIS_FILE, 1323, result_aim_vector);
		match_assert_valid_real_normal3d(THIS_FILE, 1324, &aim_vector);
		*result_aim_vector = aim_vector;

		if (result_distance)
		{
			*result_distance = calculated_distance;
		}

		if (result_velocity)
		{
			*result_velocity = calculated_velocity;
		}

		if (result_vertical_velocity)
		{
			*result_vertical_velocity = vertical_velocity;
		}

		if (result_horizontal_velocity)
		{
			*result_horizontal_velocity = horizontal_velocity;
		}

		if (result_time)
		{
			*result_time = calculated_time;
		}
	}
	else
	{
		aiming_successful = projectile_aim_linear(
			base_velocity,
			origin,
			target_point,
			result_aim_vector,
			result_velocity,
			result_time,
			result_distance);
	}

	return aiming_successful;
}

bool projectile_aim_linear(
	real base_velocity,
	real_point3d const *origin,
	real_point3d const *target_point,
	real_vector3d *result_aim_vector,
	real *result_velocity,
	real *result_time,
	real *result_distance)
{
	real_vector3d aim_vector;
	real calculated_distance;
	real calculated_velocity = base_velocity;
	real calculated_time;

	vector_from_points3d(origin, target_point, &aim_vector);
	calculated_distance = normalize3d(&aim_vector);
	if (calculated_distance == 0.0f)
	{
		aim_vector = *global_up3d;
	}

	if (calculated_velocity > 0.0001f)
	{
		calculated_time = calculated_distance / calculated_velocity;
	}
	else
	{
		calculated_time = 0.0f;
	}

	match_assert(THIS_FILE, 1389, result_aim_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 1390, &aim_vector);
	*result_aim_vector = aim_vector;

	if (result_distance)
	{
		*result_distance = calculated_distance;
	}

	if (result_velocity)
	{
		*result_velocity = calculated_velocity;
	}

	if (result_time)
	{
		*result_time = calculated_time;
	}

	return true;
}

bool projectile_aim(
	long projectile_definition_index,
	real_point3d const *origin,
	real_point3d const *target_point,
	real *override_velocity_max,
	real *target_velocity_min,
	real *target_ballistic_fraction_min,
	real *forced_velocity,
	bool lob,
	real_vector3d *result_aim_vector,
	real *result_velocity,
	real *result_time,
	real *result_distance,
	bool *result_linear)
{
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	real base_velocity;
	bool aiming_successful;
	match_assert(THIS_FILE, 1424, projectile_definition);

	if (!override_velocity_max)
	{
		base_velocity = projectile_definition_get_velocity_multiplier(projectile_definition_index, NONE) *
			projectile_definition->projectile.initial_velocity;
	}
	else
	{
		base_velocity = *override_velocity_max;
	}

	if (projectile_definition->projectile.flags.test(_projectile_aim_ballistic_bit) &&
		projectile_definition->projectile.air_gravity_scale > 0.0f)
	{
		aiming_successful = projectile_aim_ballistic(
			base_velocity,
			projectile_definition->projectile.air_gravity_scale,
			origin,
			target_point,
			target_velocity_min,
			target_ballistic_fraction_min,
			forced_velocity,
			lob,
			result_aim_vector,
			result_velocity,
			result_time,
			result_distance,
			NULL,
			NULL);
		if (result_linear)
		{
			*result_linear = false;
		}
	}
	else
	{
		aiming_successful = projectile_aim_linear(
			base_velocity,
			origin,
			target_point,
			result_aim_vector,
			result_velocity,
			result_time,
			result_distance);
		if (result_linear)
		{
			*result_linear = true;
		}
	}

	if (result_aim_vector)
	{
		match_assert_valid_real_normal3d(THIS_FILE, 1456, result_aim_vector);
	}

	return aiming_successful;
}

real projectile_estimate_time_to_target(long projectile_definition_index, real target_distance)
{
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	real initial_velocity = projectile_definition_get_velocity_multiplier(projectile_definition_index, NONE) *
		projectile_definition->projectile.initial_velocity;
	real time = 0.0f;

	if (initial_velocity > 0.0f)
	{
		time = target_distance / initial_velocity;
	}

	return time;
}

/* The code of the Anniversary engine shows an effect of its own where a projectile hits something. The names are ours. */
void (*g_h2a2_projectile_collided)(long projectile_index, long weapon_index, long unit_index, real_vector3d const *velocity, long user_index);

bool cache_file_suppresses_weather_callback(void);

void h2a2_projectile_collided(long projectile_index, real_vector3d const *velocity)
{
	if (g_h2a2_projectile_collided && !cache_file_suppresses_weather_callback())
	{
		s_damage_owner damage_owner;

		object_get_damage_owner(projectile_index, &damage_owner);

		long unit_index = NONE;
		long user_index = NONE;

		if (damage_owner.damage_owner_player_index != NONE)
		{
			player_datum const *player = player_try_and_get(damage_owner.damage_owner_player_index);

			if (player)
			{
				unit_index = player->unit_index;
				user_index = player->user_index;
			}
		}

		if (unit_index == NONE)
		{
			unit_index = damage_owner.damage_owner_object_index;
		}

		if (unit_index != NONE)
		{
			unit_datum const *unit = (unit_datum const *)object_try_and_get_unsafe_and_verify_type(unit_index, _object_mask_unit);

			if (unit)
			{
				long weapon_index = unit_inventory_get_weapon(unit_index, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]);

				g_h2a2_projectile_collided(projectile_index, weapon_index, unit_index, velocity, user_index);
			}
		}
	}
}

void projectile_accelerate(long projectile_index, real_vector3d const *acceleration)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	match_assert_valid_real_vector3d(THIS_FILE, 1484, acceleration);

	if (projectile->object.parent_object_index == NONE)
	{
		match_assert_valid_real_vector3d(THIS_FILE, 1488, &projectile->object.translational_velocity);
		add_vectors3d(
			&projectile->object.translational_velocity,
			acceleration,
			&projectile->object.translational_velocity);

		{
			real_vector3d random_angular_velocity;

			_random_direction3d(get_random_seed_address(), "projectile-acceleration", THIS_FILE, 1497, &random_angular_velocity);
			scale_vector3d(
				&random_angular_velocity,
				_real_random(get_random_seed_address(), "projectile-acceleration", THIS_FILE, 1498) * (_pi / 2.0f) * magnitude3d(acceleration),
				&random_angular_velocity);
			add_vectors3d(
				&projectile->object.angular_velocity,
				&random_angular_velocity,
				&projectile->object.angular_velocity);
		}

		projectile_adjust_for_angular_velocity_change(projectile_index);
		object_set_at_rest(projectile_index, false);
		match_assert_valid_real_vector3d(THIS_FILE, 1506, &projectile->object.translational_velocity);
	}
}

bool dangerous_projectiles_near_player(long *dangerous_object_index)
{
	c_object_iterator<projectile_datum> iterator;

	iterator.begin(_object_mask_projectile, 0);
	while (iterator.next())
	{
		*dangerous_object_index = iterator.get_index();
		return true;
	}

	return false;
}

void projectile_handle_deleted_object(long projectile_index, long deleted_object_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	if (projectile->projectile.targeting_data.object_index == deleted_object_index)
	{
		projectile_targeting_data_new(&projectile->projectile.targeting_data);
	}
}

void projectile_hide(long projectile_index)
{
	projectile_set_action(projectile_index, _projectile_action_disappear);
}

static void projectile_set_action(long projectile_index, short action)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	if (action > projectile->projectile.action)
	{
		projectile->projectile.action = action;
	}
}

void projectile_adjust_for_angular_velocity_change(long object_index)
{
	projectile_datum *projectile = projectile_get(object_index);
	real_vector3d angular_velocity_axis = projectile->object.angular_velocity;
	real angular_velocity_magnitude = normalize3d(&angular_velocity_axis);

	if (angular_velocity_magnitude > _real_epsilon)
	{
		real angle = game_tick_length() * angular_velocity_magnitude;

		projectile->projectile.flags.set(_projectile_has_nonzero_angular_velocity_bit, true);
		projectile->projectile.rotation_axis = angular_velocity_axis;
		projectile->projectile.rotation_sine = sine(angle);
		projectile->projectile.rotation_cosine = cosine(angle);
	}
	else
	{
		projectile->projectile.flags.set(_projectile_has_nonzero_angular_velocity_bit, false);
		projectile->projectile.rotation_sine = 0.0f;
		projectile->projectile.rotation_cosine = 1.0f;
	}
}

bool projectile_compute_function_value(long projectile_index, string_id function, real *value, bool *active)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
	real magnitude = 1.0f;
	bool exists = true;

	switch ((unsigned long)function)
	{
	case 0x0e00056e: // _string_id_time_remaining
		magnitude = projectile->projectile.detonation_timer;
		break;
	case 0x0f00056f: // _string_id_range_remaining
		magnitude = match_assert_return(THIS_FILE, 2276, projectile_definition)->projectile.detonation_maximum_range != 0.0f ? projectile->projectile.odometer / projectile_definition->projectile.detonation_maximum_range : 0.0f;
		break;
	case 0x06000570: // _string_id_tracer
		magnitude = projectile->projectile.flags.test(_projectile_tracer_bit) ? 1.0f : 0.0f;
		break;
	case 0x12000571: // _string_id_acceleration_range
		if (projectile->projectile.flags.test(_projectile_disable_deceleration_bit))
		{
			magnitude = 1.0f;
		}
		else if (match_assert_return(THIS_FILE, 2291, projectile_definition)->projectile.initial_velocity != 0.0f && projectile_definition->projectile.final_velocity != 0.0f)
		{
			real t = (projectile->projectile.odometer - projectile_definition->projectile.initial_velocity_end_distance) * projectile_definition->projectile.runtime_oo_acceleration_distance;

			magnitude = PIN(t, 0.0f, 1.0f);
		}
		else
		{
			magnitude = 1.0f;
		}
		break;
	case 0x11000572: // _string_id_projectile_attach
		magnitude = projectile->projectile.flags.test(_projectile_attached_bit) ? 1.0f : 0.0f;
		break;
	default:
		exists = false;
		break;
	}

	if (exists)
	{
		*value = magnitude;
		*active = magnitude > 0.0f;
	}

	return exists;
}

void projectile_calculate_maximum_damage_distance(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
	match_assert(THIS_FILE, 2327, projectile_definition);
	real definition_minimum_damage_distance;
	real definition_maximum_damage_distance;

	if (projectile->object.flags.test(_object_wholly_under_media_bit))
	{
		definition_minimum_damage_distance = projectile_definition->projectile.water_minimum_damage_distance;
		definition_maximum_damage_distance = projectile_definition->projectile.water_maximum_damage_distance;
	}
	else
	{
		definition_minimum_damage_distance = projectile_definition->projectile.air_minimum_damage_distance;
		definition_maximum_damage_distance = projectile_definition->projectile.air_maximum_damage_distance;
	}

	projectile->projectile.maximum_damage_distance = definition_maximum_damage_distance;
}

void projectile_detonate_external(long projectile_index)
{
	projectile_detonate(projectile_index, false, 0.0f, false);
}

void projectile_detonate(long projectile_index, bool first_collision, real time_left, bool force_ground)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	if (!projectile->projectile.flags.test(_projectile_detonated_bit))
	{
		projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);
		match_assert(THIS_FILE, 2437, projectile_definition);
		bool super_detonation = false;
		long super_detonation_object_index = NONE;
		real_point3d origin;
		real_vector3d forward;
		real_vector3d up;
		bool explosion_is_airborne = !force_ground;
		real damage_scale = projectile->projectile.damage_scale;

		projectile->projectile.flags.set(_projectile_detonated_bit, true);

		if (projectile_definition->projectile.flags.test(_projectile_super_combining_explosion_bit) &&
			!projectile->projectile.flags.test(_projectile_already_super_exploded_bit) &&
			projectile->object.parent_object_index != NONE)
		{
			object_datum *parent_object = object_get(projectile->object.parent_object_index);
			short child_projectile_count = 0;

			if (!parent_object->object.damage_flags.test(_object_dead_bit))
			{
				long child_projectile_index = parent_object->object.first_child_object_index;

				while (child_projectile_index != NONE)
				{
					object_datum *child_object = object_get(child_projectile_index);

					if (child_object->definition_index == projectile->definition_index &&
						!projectile_get(child_projectile_index)->projectile.flags.test(_projectile_already_super_exploded_bit))
					{
						child_projectile_count += 1;
					}

					child_projectile_index = child_object->object.next_object_index;
				}
			}

			if (parent_object->object.object_identifier.get_type() == _object_type_biped &&
				projectile_definition->projectile.super_detonation_projectile_count != 0 &&
				child_projectile_count > projectile_definition->projectile.super_detonation_projectile_count &&
				(((unit_datum *)object_get_and_verify_type(projectile->object.parent_object_index, _object_mask_biped))->unit.player_index == NONE || !game_is_campaign()))
			{
				real_point3d detonation_point = *global_origin3d;
				long child_projectile_index = parent_object->object.first_child_object_index;

				while (child_projectile_index != NONE)
				{
					object_datum *child_object = object_get(child_projectile_index);

					if (child_object->definition_index == projectile->definition_index &&
						!projectile_get(child_projectile_index)->projectile.flags.test(_projectile_already_super_exploded_bit))
					{
						projectile_datum *child_projectile = projectile_get(child_projectile_index);

						if (child_projectile_count <= projectile_definition->projectile.super_detonation_projectile_count)
						{
							real_point3d projectile_origin;

							child_projectile->projectile.flags.set(_projectile_already_super_exploded_bit, true);
							child_projectile->projectile.flags.set(_projectile_detonated_bit, true);
							child_projectile->projectile.detonation_timer = 0.0f;
							child_projectile->projectile.arming_time = 0.0f;
							object_get_origin(child_projectile_index, &projectile_origin);
							add_vectors3d((real_vector3d const *)&projectile_origin, (real_vector3d const *)&detonation_point, (real_vector3d *)&detonation_point);
						}
						else
						{
							child_projectile->projectile.detonation_timer *= _real_random(get_random_seed_address(), "super-detonation-time", THIS_FILE, 2511);
							child_projectile->projectile.arming_time *= _real_random(get_random_seed_address(), "super-detonation-arm-time", THIS_FILE, 2512);
						}

						child_projectile_count -= 1;
					}

					child_projectile_index = child_object->object.next_object_index;
				}

				scale_vector3d((real_vector3d *)&detonation_point, 1.0f / projectile_definition->projectile.super_detonation_projectile_count, (real_vector3d *)&detonation_point);
				super_detonation_object_index = projectile->object.parent_object_index;
				object_detach(projectile_index);
				{
					real_point3d known_good_point = projectile->object.relative_position;

					object_set_position(projectile_index, &detonation_point, NULL, NULL, NULL);
					object_force_inside_bsp(projectile_index, &known_good_point, projectile->object.parent_object_index);
				}
				super_detonation = true;
			}
		}

		object_get_origin(projectile_index, &origin);
		object_get_orientation(projectile_index, &forward, &up);

		if (projectile_definition->projectile.detonation_sound.index != NONE)
		{
			s_sound_location sound_location;

			sound_location.position = origin;
			sound_location.quantized_forward = game_sound_quantize_normal3d(&forward);
			sound_location.translational_velocity = *global_zero_vector3d;
			sound_location.game_location = projectile->object.location;
			unattached_impulse_sound_new(projectile_definition->projectile.detonation_sound.index, &sound_location, 1.0f);
		}

		if (first_collision)
		{
			long contrail_index = projectile_get_tracer_contrail_index(projectile_index);

			if (contrail_index != NONE)
			{
				contrail_owner_collision(contrail_index, false, game_tick_length() - time_left);
			}
		}

		if (!game_is_predicted())
		{
			long attached_detonation_damage_index = projectile->projectile.flags.test(_projectile_boarding_bit) ?
				projectile_definition->projectile.boarding_attached_detonation_damage.index :
				(super_detonation ? projectile_definition->projectile.super_attached_detonation_damage.index : projectile_definition->projectile.attached_detonation_damage.index);
			long damaged_object_index = super_detonation ? super_detonation_object_index : projectile->object.parent_object_index;

			if (damaged_object_index != NONE && attached_detonation_damage_index != NONE)
			{
				s_damage_data damage_data;

				damage_data_new(&damage_data, attached_detonation_damage_index);
				damage_data.scale = damage_scale;
				damage_data.damage_reporting_info = damage_reporting_info_build(projectile_definition->projectile.damage_reporting_type, _damage_reporting_modifier_silent_melee_or_attached_damage);
				SET_FLAG(damage_data.flags, _damage_from_weapon_bit, true);
				SET_FLAG(damage_data.flags, _damage_attached_damage_bit, true);
				object_get_orientation(projectile_index, &damage_data.direction, NULL);
				object_get_origin(projectile_index, &damage_data.origin);
				damage_data.epicenter = damage_data.origin;
				damage_data.shot_id = projectile->projectile.shot_id;
				object_get_damage_owner(projectile_index, &damage_data.damage_owner);
				object_cause_damage_simple(&damage_data, damaged_object_index);
			}
		}

		{
			s_damage_owner projectile_damage_owner;
			c_global_material_type detonation_material = projectile->projectile.hit_global_material;
			real material_effect_radius = projectile_definition->projectile.material_effect_radius;
			long detonation_effect_index = NONE;
			unsigned long projectile_effect_detonate_flags = 0;

			if (material_effect_radius != 0.0f &&
				projectile->object.parent_object_index == NONE &&
				!projectile->object.physics_flags.test(_object_at_rest_bit))
			{
				static real_vector3d const k_test_vectors[] =
				{
					{ 0.0f, 0.0f, -1.0f }
				};

				detonation_material = k_global_material_type_invalid;

				collision_log_begin_user(THIS_FILE, 2619, _collision_user_projectiles);
				for (long vector_index = 0; vector_index < NUMBEROF(k_test_vectors); vector_index++)
				{
					collision_result collision;
					real_vector3d test_vector;

					scale_vector3d(&k_test_vectors[vector_index], material_effect_radius, &test_vector);
					if (collision_test_vector(_collision_test_for_projectiles_flags, &origin, &test_vector, projectile_index, NONE, &collision))
					{
						detonation_material = collision.global_material_type;
						explosion_is_airborne = false;
						break;
					}
				}
				collision_log_end_user(THIS_FILE, 2634);
			}
			else
			{
				explosion_is_airborne = false;
			}

			detonation_effect_index = super_detonation ?
				projectile_definition->projectile.super_detonation_effect.index :
				(explosion_is_airborne ? projectile_definition->projectile.airborne_detonation_effect.index : projectile_definition->projectile.ground_detonation_effect.index);
			object_get_damage_owner(projectile_index, &projectile_damage_owner);

			if (detonation_material.valid() &&
				!projectile->projectile.flags.test(_projectile_has_created_material_detonation_effect_bit))
			{
				projectile->projectile.flags.set(_projectile_has_created_material_detonation_effect_bit, true);
				SET_FLAG(projectile_effect_detonate_flags, _simulation_projectile_effect_material_response_bit, true);
				projectile_material_detonation_effect(projectile->definition_index, &origin, &forward, &projectile_damage_owner, detonation_material, &projectile->projectile.hit_normal);
			}

			if (detonation_effect_index != NONE)
			{
				if (super_detonation)
				{
					SET_FLAG(projectile_effect_detonate_flags, _simulation_projectile_effect_super_detonation_bit, true);
				}
				else
				{
					SET_FLAG(projectile_effect_detonate_flags, _simulation_projectile_effect_detonation_bit, true);
				}

				projectile_detonation_effect(projectile->definition_index, &origin, &forward, &projectile_damage_owner, super_detonation, explosion_is_airborne);
			}

			if (projectile_definition->projectile.detonation_sound.index != NONE)
			{
				SET_FLAG(projectile_effect_detonate_flags, _simulation_projectile_effect_detonation_sound_bit, true);
			}

			if (game_is_server() && projectile_effect_detonate_flags != 0)
			{
				simulation_action_projectile_detonate(projectile_index, projectile_effect_detonate_flags, &detonation_material, &projectile->projectile.hit_normal);
			}
		}

		if (!game_is_predicted())
		{
			long detonation_damage_index = NONE;

			if (super_detonation)
			{
				detonation_damage_index = projectile_definition->projectile.super_detonation_damage.index;
			}
			else if (projectile->projectile.flags.test(_projectile_boarding_bit))
			{
				detonation_damage_index = projectile_definition->projectile.boarding_detonation_damage.index;
			}
			else
			{
				detonation_damage_index = projectile_definition->projectile.detonation_damage.index;
			}

			if (detonation_damage_index != NONE)
			{
				s_damage_data damage_data;

				damage_data_new(&damage_data, detonation_damage_index);
				damage_data.damage_reporting_info = damage_reporting_info_build(projectile_definition->projectile.damage_reporting_type, _damage_reporting_modifier_none);
				object_get_damage_owner(projectile_index, &damage_data.damage_owner);
				damage_data.scale = damage_scale;
				object_get_location(projectile_index, &damage_data.location);
				damage_data.origin = damage_data.epicenter = origin;
				damage_data.direction = forward;
				damage_data.shot_id = projectile->projectile.shot_id;
				area_of_effect_cause_damage(&damage_data, NONE);
			}
		}

		widgets_new(projectile_index);
		ai_handle_spatial_effect(projectile_index, &origin, _sound_type_weapon_detonation, projectile_definition->projectile.detonation_noise, 1);
	}
}

void projectile_detonation_effect(long projectile_definition_index, real_point3d const *projectile_origin, real_vector3d const *projectile_forward, s_damage_owner const *damage_owner, bool super_detonation, bool airborne)
{
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	match_assert(THIS_FILE, 2752, projectile_definition);
	long detonation_effect_index;
	s_effect_vector effect_vectors[4];

	match_assert(THIS_FILE, 2756, projectile_origin);
	match_assert(THIS_FILE, 2757, projectile_forward);

	effect_vectors[0].position = effect_vectors[1].position = effect_vectors[2].position = effect_vectors[3].position = *projectile_origin;
	effect_vectors[0].forward = *projectile_forward;
	effect_vectors[1].forward = *global_down3d;
	effect_vectors[2].forward = *global_up3d;
	negate_vector3d(projectile_forward, &effect_vectors[3].forward);
	effect_vectors[0].name = _string_id_forward;
	effect_vectors[1].name = _string_id_gravity;
	effect_vectors[2].name = _string_id_up;
	effect_vectors[3].name = _string_id_backward;

	detonation_effect_index = super_detonation ?
		projectile_definition->projectile.super_detonation_effect.index :
		(airborne ? projectile_definition->projectile.airborne_detonation_effect.index : projectile_definition->projectile.ground_detonation_effect.index);

	detonation_effect_index = detonation_effect_index;
	effect_new_unattached_from_markers_lite(detonation_effect_index, damage_owner, NUMBEROF(effect_vectors), effect_vectors, _effect_deterministic);
}

void projectile_sound_detonation_effect(long projectile_definition_index, real_point3d const *projectile_origin, real_vector3d const *projectile_forward)
{
	projectile_definition *projectile_definition = NULL;

	match_assert(THIS_FILE, 2788, projectile_origin);
	match_assert(THIS_FILE, 2789, projectile_forward);
	match_assert(THIS_FILE, 2790, projectile_definition_index != NONE);

	projectile_definition = projectile_definition_get(projectile_definition_index);
	match_assert(THIS_FILE, 2793, projectile_definition);

	if (projectile_definition->projectile.detonation_sound.index != NONE)
	{
		s_sound_location sound_location = { 0 };
		location computed_location = { 0 };

		scenario_location_from_point(&computed_location, projectile_origin);
		sound_location.position = *projectile_origin;
		sound_location.quantized_forward = game_sound_quantize_normal3d(projectile_forward);
		sound_location.translational_velocity = *global_zero_vector3d;
		sound_location.game_location = computed_location;
		unattached_impulse_sound_new(projectile_definition->projectile.detonation_sound.index, &sound_location, 1.0f);
	}
}

void projectile_material_detonation_effect(long projectile_definition_index, real_point3d const *projectile_origin, real_vector3d const *projectile_forward, s_damage_owner const *damage_owner, c_global_material_type hit_global_material, real_vector3d const *hit_normal)
{
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	long effects[3];
	long sounds[3];
	location computed_location;

	scenario_location_from_point(&computed_location, projectile_origin);
	projectile_get_effects(
		projectile_origin,
		projectile_definition,
		_material_effect_impact,
		hit_global_material,
		&effects[0],
		&effects[1],
		&effects[2],
		&sounds[0],
		&sounds[1],
		&sounds[2]);

	for (long effect_index_index = 0; effect_index_index < NUMBEROF(effects); effect_index_index++)
	{
		long effect_index = effects[effect_index_index];

		if (effect_index != NONE)
		{
			s_effect_vector effect_vectors[6];

			match_assert(THIS_FILE, 2841, projectile_origin);
			match_assert(THIS_FILE, 2842, projectile_forward);
			match_assert(THIS_FILE, 2843, hit_normal);

			build_common_effect_vectors(projectile_origin, projectile_forward, hit_normal, effect_vectors);
			effect_new_unattached_from_markers_lite(effect_index, damage_owner, NUMBEROF(effect_vectors), effect_vectors, _effect_deterministic);
		}
	}

	for (long sound_index_index = 0; sound_index_index < NUMBEROF(sounds); sound_index_index++)
	{
		long sound_index = sounds[sound_index_index];

		if (sound_index != NONE)
		{
			s_sound_location sound_location;

			sound_location.position = *projectile_origin;
			sound_location.quantized_forward = game_sound_quantize_normal3d(projectile_forward);
			sound_location.translational_velocity = *global_zero_vector3d;
			sound_location.game_location = computed_location;
			unattached_impulse_sound_new(sound_index, &sound_location, 1.0f);
		}
	}
}

void projectile_impact_detonation_effect(long projectile_definition_index, real material_effect_scale, real material_effect_error, real_vector3d const *impact_direction_normal, real_point3d const *collision_point, real_vector3d const *collision_plane_normal, c_global_material_type material_type, bool collision_type_is_object, long collision_object_index, long collision_node_index, bool detonation_timer_started)
{
	s_effect_creation_data creation_data;
	s_effect_vector effect_vectors[6];
	long effects[3] = { NONE, NONE, NONE };
	long sounds[3] = { NONE, NONE, NONE };
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	location computed_location;

	match_assert(THIS_FILE, 2895, impact_direction_normal);
	match_assert(THIS_FILE, 2896, collision_point);
	match_assert(THIS_FILE, 2897, collision_plane_normal);

	scenario_location_from_point(&computed_location, collision_point);
	build_common_effect_vectors(collision_point, impact_direction_normal, collision_plane_normal, effect_vectors);

	effect_creation_data_initialize(&creation_data);
	creation_data.flags.clear();
	if (collision_type_is_object)
	{
		creation_data.flags.set(_effect_creation_create_attached_bit, true);
		creation_data.object_index = collision_object_index;
		creation_data.node_index = (short)collision_node_index;
	}
	creation_data.scale_a = material_effect_scale;
	creation_data.scale_b = material_effect_error;
	creation_data.effect_vector_count = NUMBEROF(effect_vectors);
	creation_data.effect_vectors = effect_vectors;

	projectile_get_effects(
		collision_point,
		projectile_definition,
		_material_effect_impact,
		material_type,
		&effects[0],
		&effects[1],
		&effects[2],
		&sounds[0],
		&sounds[1],
		&sounds[2]);

	if (detonation_timer_started && projectile_definition->projectile.detonation_timer_started.index != NONE)
	{
		creation_data.flags.set(_effect_creation_create_deterministic_bit, true);
		creation_data.definition_index = projectile_definition->projectile.detonation_timer_started.index;
		effect_new_from_creation_data(&creation_data);
	}
	else
	{
		for (long effect_index_index = 0; effect_index_index < NUMBEROF(effects); effect_index_index++)
		{
			long effect_index = effects[effect_index_index];

			if (effect_index != NONE)
			{
				creation_data.definition_index = effect_index;
				effect_new_from_creation_data(&creation_data);
			}
		}

		creation_data.flags.set(_effect_creation_create_deterministic_bit, true);
		if (projectile_definition->projectile.impact_effect.index != NONE)
		{
			creation_data.definition_index = projectile_definition->projectile.impact_effect.index;
			effect_new_from_creation_data(&creation_data);
		}

		for (long sound_index_index = 0; sound_index_index < NUMBEROF(sounds); sound_index_index++)
		{
			long sound_index = sounds[sound_index_index];

			if (sound_index != NONE)
			{
				s_sound_location sound_location;

				sound_location.position = *collision_point;
				sound_location.quantized_forward = game_sound_quantize_normal3d(impact_direction_normal);
				sound_location.translational_velocity = *global_zero_vector3d;
				sound_location.game_location = computed_location;
				unattached_impulse_sound_new(sound_index, &sound_location, 1.0f);
			}
		}
	}
}

bool projectile_handle_parent_destroyed(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);

	match_assert(THIS_FILE, 2990, projectile->object.parent_object_index != NONE);

	projectile->projectile.arming_time = 1.0f;
	projectile->projectile.detonation_timer = 1.0f;
	projectile->projectile.flags.set(_projectile_attached_bit, false);
	object_detach(projectile_index);

	return true;
}

long projectile_get_tracer_contrail_index(long projectile_index)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	long contrail_index = NONE;

	if (projectile->projectile.tracer_attachment_index_index != NONE)
	{
		long attachment_count;
		s_object_attachment *attachments = (s_object_attachment *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(projectile_index, projectile, &match_assert_return(THIS_FILE, 2897, projectile)->object.attachments, sizeof(s_object_attachment), &attachment_count);

		if (projectile->projectile.tracer_attachment_index_index >= 0 &&
			projectile->projectile.tracer_attachment_index_index < attachment_count &&
			attachments[projectile->projectile.tracer_attachment_index_index].attachment_type == _object_attachment_type_contrail)
		{
			contrail_index = attachments[projectile->projectile.tracer_attachment_index_index].attachment_index;
		}
	}

	return contrail_index;
}

s_projectile_material_response_definition const *projectile_definition_find_material_response(projectile_definition *projectile_definition, c_global_material_type root_global_material_type)
{
	s_projectile_material_response_definition const *result = NULL;
	long material_responses_count = projectile_definition->projectile.material_responses.count;
	c_global_material_type current_global_material_type = root_global_material_type;

	profile_enter(L"projectile_get_response");

	while (result == NULL && global_get_material(current_global_material_type) != NULL)
	{
		s_global_material_definition *material = global_get_material(current_global_material_type);

		for (long index = 0; index < material_responses_count; index++)
		{
			s_projectile_material_response_definition *material_response = TAG_BLOCK_GET_ELEMENT(&projectile_definition->projectile.material_responses, index, s_projectile_material_response_definition);

			if (material_response->material_type == current_global_material_type)
			{
				result = material_response;
				break;
			}
		}

		current_global_material_type = material->parent_type;
	}

	if (result == NULL)
	{
		result = &default_projectile_material_response;
	}

	profile_exit();

	return result;
}

void projectile_attach(long projectile_index, long parent_index, short parent_node_index, real_point3d const *position, location const *location)
{
	projectile_datum *projectile = projectile_get(projectile_index);
	projectile_definition *projectile_definition = projectile_definition_get(projectile->definition_index);

	if (parent_index != NONE && match_assert_return(THIS_FILE, 3093, projectile_definition)->projectile.flags.test(_projectile_super_combining_explosion_bit))
	{
		object_datum *new_parent = object_get(parent_index);
		long child_projectile_index = new_parent->object.first_child_object_index;
		short child_projectile_count = 0;

		while (child_projectile_index != NONE)
		{
			object_datum *child_object = object_get(child_projectile_index);

			if (child_object->definition_index == projectile->definition_index &&
				!projectile_get(child_projectile_index)->projectile.flags.test(_projectile_already_super_exploded_bit))
			{
				projectile_datum *child_projectile = projectile_get(child_projectile_index);

				child_projectile->projectile.arming_time = 0.0f;
				child_projectile->projectile.detonation_timer = 0.0f;
				child_projectile_count += 1;
			}

			if (projectile_definition->projectile.super_detonation_projectile_count != 0 &&
				child_projectile_count >= projectile_definition->projectile.super_detonation_projectile_count)
			{
				projectile->projectile.flags.set(_projectile_will_super_explode_bit, true);
				break;
			}

			child_projectile_index = child_object->object.next_object_index;
		}
	}

	object_set_position(projectile_index, position, NULL, NULL, location);
	object_set_velocities(projectile_index, global_zero_vector3d, global_zero_vector3d);
	projectile->projectile.flags.set(_projectile_attached_bit, true);
	object_set_at_rest(projectile_index, true);

	if (parent_index != NONE)
	{
		object_attach_to_node(parent_index, projectile_index, parent_node_index);

		if (TEST_FLAG(_object_mask_unit, object_get_type(parent_index)))
		{
			unit_datum *unit = unit_get(parent_index);

			if (unit->unit.actor_index != NONE)
			{
				ai_handle_projectile_attach(unit->unit.actor_index, projectile_index);

				if (game_is_campaign())
				{
					struct s_achievement_event_projectile_attach : s_achievement_event
					{
						s_achievement_event_projectile_attach(long projectile_index, long parent_index) :
							s_achievement_event((e_achievement_event_type)17),
							projectile_index(projectile_index),
							parent_index(parent_index)
						{
						}

						long projectile_index;
						long parent_index;
					};
					s_achievement_event_projectile_attach event(projectile_index, parent_index);

					achievement_manager::get()->handle_event(&event, NONE);
				}
			}
		}
	}

	{
		real detonation_time = 0.0f;

		if (projectile->projectile.flags.test(_projectile_boarding_bit))
		{
			detonation_time = projectile_definition->projectile.boarding_detonation_time;
		}
		else if (projectile_definition->projectile.flags.test(_projectile_detonation_max_time_if_attached_bit))
		{
			detonation_time = projectile_definition->projectile.detonation_maximum_time;
		}

		real detonation_time_in_ticks = game_seconds_to_ticks_real(detonation_time);

		if (detonation_time_in_ticks >= 1.0f)
		{
			projectile->projectile.detonation_timer_delta = 1.0f / detonation_time_in_ticks;
		}
	}

	simulation_action_projectile_attached(projectile_index, parent_index, parent_node_index, position, location);
}

void projectile_get_effects(real_point3d const *origin, projectile_definition *projectile_definition, e_effect_type effect_type, c_global_material_type material_type, long *base_effect_index, long *sweetener_effect_index, long *secondary_effect_index, long *base_sound_index, long *sweetener_sound_index, long *secondary_sound_index)
{
	match_assert(THIS_FILE, 3202, projectile_definition);

	long material_effects_index = projectile_definition->object.material_effects.index;

	if (material_effects_index != NONE)
	{
		material_effect_find_effects(
			false,
			origin,
			material_effects_index,
			k_global_material_type_invalid,
			material_type,
			effect_type,
			_small_sweetener,
			base_sound_index,
			base_effect_index,
			sweetener_sound_index,
			sweetener_effect_index,
			secondary_sound_index,
			secondary_effect_index);
	}
	else
	{
		if (base_effect_index)
		{
			*base_effect_index = NONE;
		}
		if (sweetener_effect_index)
		{
			*sweetener_effect_index = NONE;
		}
		if (secondary_effect_index)
		{
			*secondary_effect_index = NONE;
		}
		if (base_sound_index)
		{
			*base_sound_index = NONE;
		}
		if (sweetener_sound_index)
		{
			*sweetener_sound_index = NONE;
		}
		if (secondary_sound_index)
		{
			*secondary_sound_index = NONE;
		}
	}
}

real projectile_definition_get_velocity_multiplier(long projectile_definition_index, long player_index)
{
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	match_assert(THIS_FILE, 3304, projectile_definition);

	if (projectile_definition->projectile.flags.test(_projectile_faster_when_owned_by_player_bit))
	{
		if (player_index == NONE)
		{
			return game_difficulty_get_value(_game_difficulty_rate_of_fire_scale);
		}
		else
		{
			return 1.5f;
		}
	}
	else
	{
		return 1.0f;
	}
}
