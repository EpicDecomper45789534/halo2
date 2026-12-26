/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "cseries/profile.h"
#include "effects/contrails.h"
#include "effects/effects.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/damage.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/physics.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/sound_definitions.h"
#include "sound/sound_manager.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\items\\projectiles.c"

enum
{
	MAXIMUM_PROJECTILE_COLLISIONS_PER_UPDATE = 10,
	SUPER_DETONATION_PROJECTILE_COUNT = 6
};

/* effect markers */
enum
{
	_effect_vector_normal = 0,
	_effect_vector_incident,
	_effect_vector_negative_incident,
	_effect_vector_reflected,
	_effect_vector_gravity,
	NUMBER_OF_EFFECT_MARKERS
};

/* ---------- prototypes */

static void projectile_set_action(long projectile_index, short action);
static void projectile_effect_new(long projectile_index, long definition_index, struct collision_result *collision, real_point3d *points, real_vector3d *vectors, real scale_a, real scale_b);
static real projectile_calculate_deceleration_from_distances(struct projectile_definition *projectile_definition, real minimum_distance, real maximum_distance);
static void projectile_adjust_for_angular_velocity_change(long projectile_index);
static void projectile_calculate_deceleration(long projectile_index);
static boolean projectile_collision_test_line(long projectile_index, real_point3d const *new_position, struct collision_result *collision);
static void projectile_detonate(long projectile_index, boolean first_collision, real time_left);
static void projectile_collision(long projectile_index, struct collision_result *collision, real_point3d *new_position, real_vector3d *new_velocity, real time_left);

/* ---------- globals */

static char const *global_effect_marker_names[NUMBER_OF_EFFECT_MARKERS] =
{
	"normal",
	"incident",
	"negative incident",
	"reflection",
	"gravity"
};

static real const seconds_per_tick = 1.0f / TICKS_PER_SECOND;

/* ---------- public code */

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
	struct projectile_datum *projectile = projectile_get(projectile_index);

	SET_FLAG(projectile->projectile.flags, _projectile_tracer_bit, FALSE);
}

void projectiles_delete_all(void)
{
	struct object_iterator iterator;

	object_iterator_new(&iterator, _object_mask_projectile, 0);

	while (object_iterator_next(&iterator))
	{
		object_delete(iterator.index);
	}
}

void projectile_delete(long projectile_index)
{
}

void projectile_set_target_object_index(long projectile_index, long target_object_index)
{
	struct projectile_datum *projectile = projectile_get(projectile_index);

	projectile->projectile.target_object_index = target_object_index;
}

void projectile_make_tracer(long projectile_index)
{
	struct projectile_datum *projectile = projectile_get(projectile_index);

	SET_FLAG(projectile->projectile.flags, _projectile_tracer_bit, TRUE);
}

real projectile_get_ballistic_acceleration(struct projectile_definition const *projectile_definition)
{
	return -global_gravity * projectile_definition->projectile.air_gravity_scale;
}

real projectile_estimate_time_to_target(struct projectile_definition const *projectile_definition, real target_distance)
{
	real time = 0.0f;

	if (projectile_definition->projectile.initial_velocity > 0.0f)
	{
		time = target_distance / projectile_definition->projectile.initial_velocity;
	}

	return time;
}

boolean dangerous_projectiles_near_player(void)
{
	struct object_iterator iterator;
	struct projectile_datum *projectile;

	object_iterator_new(&iterator, _object_mask_projectile, 0);

	if ((projectile = (struct projectile_datum *)object_iterator_next(&iterator)) != NULL)
	{
		struct projectile_definition *definition = projectile_definition_get(projectile->definition_index);

		return TRUE;
	}

	return FALSE;
}

void projectile_handle_deleted_object(long projectile_index, long deleted_object_index)
{
	struct projectile_datum *projectile = projectile_get(projectile_index);

	if (projectile->projectile.target_object_index == deleted_object_index)
	{
		projectile->projectile.target_object_index = NONE;
	}
}

static void projectile_set_action(long projectile_index, short action)
{
	struct projectile_datum *projectile = projectile_get(projectile_index);

	if (action > projectile->projectile.action)
	{
		projectile->projectile.action = action;
	}
}

static void projectile_effect_new(long projectile_index, long definition_index, struct collision_result *collision, real_point3d *points, real_vector3d *vectors, real scale_a, real scale_b)
{
	if (collision->type == _collision_result_object)
	{
		effect_new_attached_from_markers(
			definition_index,
			projectile_index,
			collision->object_index,
			collision->node_index,
			NUMBER_OF_EFFECT_MARKERS,
			global_effect_marker_names,
			points,
			vectors,
			scale_a,
			scale_b,
			NULL,
			NULL);
	}
	else
	{
		effect_new_unattached_from_markers(
			definition_index,
			projectile_index,
			NULL,
			NUMBER_OF_EFFECT_MARKERS,
			global_effect_marker_names,
			points,
			vectors,
			scale_a,
			scale_b,
			NULL,
			NULL,
			TRUE);
	}
}

void projectile_export_function_values(long projectile_index)
{
	struct projectile_datum *projectile = projectile_get(projectile_index);
	struct projectile_definition *definition = projectile_definition_get(projectile->definition_index);
	short function_index;

	for (function_index = 0; function_index < NUMBER_OF_INCOMING_OBJECT_FUNCTIONS; function_index++)
	{
		if (definition->projectile.function_modes[function_index] != _projectile_function_none)
		{
			real value;

			switch (definition->projectile.function_modes[function_index])
			{
			case _projectile_function_range_remaining:
				value = (definition->projectile.detonation_maximum_range != 0.0f) ? projectile->projectile.odometer / definition->projectile.detonation_maximum_range : 0.0f;
				break;
			case _projectile_function_time_remaining:
				value = projectile->projectile.detonation_timer;
				break;
			case _projectile_function_tracer:
				value = TEST_FLAG(projectile->projectile.flags, _projectile_tracer_bit) ? 1.0f : 0.0f;
				break;
			default:
				match_halt(THIS_FILE, 1570);
			}

			projectile->object.incoming_function_values[function_index] = value;
		}
	}
}

static real projectile_calculate_deceleration_from_distances(struct projectile_definition *projectile_definition, real minimum_distance, real maximum_distance)
{
	real distance_delta = maximum_distance - minimum_distance;
	real deceleration = 0.0f;

	if (projectile_definition->projectile.initial_velocity != projectile_definition->projectile.final_velocity && distance_delta != 0.0f)
	{
		deceleration = (projectile_definition->projectile.initial_velocity * projectile_definition->projectile.initial_velocity -
			projectile_definition->projectile.final_velocity * projectile_definition->projectile.final_velocity) / (2.0f * distance_delta);
	}

	return deceleration;
}

boolean projectile_handle_parent_destroyed(long projectile_index)
{
	struct projectile_datum *projectile = projectile_get(projectile_index);

	match_assert(THIS_FILE, 1845, projectile->object.parent_object_index != NONE);
	projectile->projectile.arming_time = 1.0f;
	projectile->projectile.detonation_timer = 1.0f;
	SET_FLAG(projectile->projectile.flags, _projectile_attached_bit, FALSE);
	object_detach(projectile_index);

	return TRUE;
}

boolean projectile_aim_ballistic(real base_velocity, real gravity_scale, real_point3d const *origin, real_point3d const *target_point, real *target_velocity_min, real *target_ballistic_fraction_min, real *forced_velocity, boolean lob, real_vector3d *result_aim_vector, real *result_velocity, real *result_ticks, real *result_distance, real *result_vertical_velocity, real *result_horizontal_velocity)
{
	real calculated_velocity = base_velocity;
	real calculated_ticks;
	real calculated_distance;
	real horizontal_velocity;
	real vertical_velocity;
	real_vector3d aim_vector;
	real_vector3d target_vector;
	real vertical_distance;
	real horizontal_distance_squared;
	real gravity;
	boolean aiming_successful = TRUE;

	vector_from_points3d(origin, target_point, &target_vector);
	vertical_distance = target_vector.k;
	horizontal_distance_squared = magnitude_squared2d((real_vector2d const *)&target_vector);
	gravity = MAX(0.0f, global_gravity * gravity_scale);

	{
		real a = gravity * gravity / 4.0f;
		real c = vertical_distance * vertical_distance + horizontal_distance_squared;
		real t_max;
		real v_min;
		boolean found_solution = FALSE;

		match_assert(THIS_FILE, 760, 4.0f * a * c > 0.0f);

		{
			real b_max = -square_root(4.0f * a * c);
			real t_squared_max = -b_max / (2.0f * a);
			real v_squared_min;

			match_assert(THIS_FILE, 764, t_squared_max >= 0.0f);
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

				t_desired_sq = t_desired * t_desired;
				b_desired = -(a * t_desired_sq + c / t_desired_sq);
				v_desired_sq = gravity * vertical_distance - b_desired;
				match_assert(THIS_FILE, 806, v_desired_sq > 0.0f);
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
					calculated_ticks = square_root(t_squared);
					found_solution = TRUE;
				}
			}
		}

		if (!found_solution)
		{
			aiming_successful = FALSE;
			calculated_ticks = t_max;
			calculated_velocity = v_min;
		}
	}

	aim_vector.i = target_vector.i / calculated_ticks;
	aim_vector.j = target_vector.j / calculated_ticks;
	aim_vector.k = vertical_distance / calculated_ticks + 0.5f * gravity * calculated_ticks;

	horizontal_velocity = magnitude2d((real_vector2d const *)&aim_vector);
	vertical_velocity = aim_vector.k;
	calculated_distance = calculated_ticks * calculated_velocity;

	if (normalize3d(&aim_vector) == 0.0f)
	{
		aiming_successful = FALSE;
		aim_vector = target_vector;
		if (normalize3d(&aim_vector) == 0.0f)
		{
			aim_vector = *global_up3d;
		}
	}

	match_assert(THIS_FILE, 867, result_aim_vector);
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

	if (result_ticks)
	{
		*result_ticks = calculated_ticks;
	}

	return aiming_successful;
}

boolean projectile_aim_linear(real base_velocity, real_point3d const *origin, real_point3d const *target_point, real_vector3d *result_aim_vector, real *result_velocity, real *result_ticks, real *result_distance)
{
	real_vector3d aim_vector;
	real calculated_distance;
	real calculated_ticks;
	real calculated_velocity = base_velocity;

	vector_from_points3d(origin, target_point, &aim_vector);
	calculated_distance = normalize3d(&aim_vector);

	if (calculated_velocity > 0.0f)
	{
		calculated_ticks = calculated_distance / calculated_velocity;
	}
	else
	{
		calculated_ticks = 0.0f;
	}

	match_assert(THIS_FILE, 921, result_aim_vector);
	*result_aim_vector = aim_vector;

	if (result_distance)
	{
		*result_distance = calculated_distance;
	}

	if (result_velocity)
	{
		*result_velocity = calculated_velocity;
	}

	if (result_ticks)
	{
		*result_ticks = calculated_ticks;
	}

	return TRUE;
}

boolean projectile_aim(struct projectile_definition const *projectile_definition, real_point3d const *origin, real_point3d const *target_point, real *override_velocity_max, real *target_velocity_min, real *target_ballistic_fraction_min, real *forced_velocity, boolean lob, real_vector3d *result_aim_vector, real *result_velocity, real *result_ticks, real *result_distance, boolean *result_linear)
{
	boolean aiming_successful;
	real base_velocity;

	if (!override_velocity_max)
	{
		base_velocity = projectile_definition->projectile.initial_velocity;
	}
	else
	{
		base_velocity = *override_velocity_max;
	}

	if (TEST_FLAG(projectile_definition->projectile.flags, _projectile_aim_ballistic_bit) && projectile_definition->projectile.air_gravity_scale > 0.0f)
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
			result_ticks,
			result_distance,
			NULL,
			NULL);

		if (result_linear)
		{
			*result_linear = FALSE;
		}
	}
	else
	{
		aiming_successful = projectile_aim_linear(base_velocity, origin, target_point, result_aim_vector, result_velocity, result_ticks, result_distance);

		if (result_linear)
		{
			*result_linear = TRUE;
		}
	}

	return aiming_successful;
}

static void projectile_adjust_for_angular_velocity_change(long projectile_index)
{
	struct projectile_datum *projectile = projectile_get(projectile_index);
	real angular_velocity_magnitude = magnitude3d(&projectile->object.angular_velocity);

	if (angular_velocity_magnitude != 0.0f)
	{
		SET_FLAG(projectile->projectile.flags, _projectile_has_nonzero_angular_velocity_bit, TRUE);
		scale_vector3d(&projectile->object.angular_velocity, 1.0f / angular_velocity_magnitude, &projectile->projectile.rotation_axis);
		projectile->projectile.rotation_sine = sine(angular_velocity_magnitude);
		projectile->projectile.rotation_cosine = cosine(angular_velocity_magnitude);
	}
	else
	{
		SET_FLAG(projectile->projectile.flags, _projectile_has_nonzero_angular_velocity_bit, FALSE);
		projectile->projectile.rotation_sine = 0.0f;
		projectile->projectile.rotation_cosine = 1.0f;
	}
}

static void projectile_calculate_deceleration(long projectile_index)
{
	struct projectile_datum *projectile = projectile_get(projectile_index);
	struct projectile_definition *definition = projectile_definition_get(projectile->definition_index);

	if (TEST_FLAG(projectile->object.flags, _object_wholly_under_media_bit))
	{
		projectile->projectile.deceleration = projectile_calculate_deceleration_from_distances(definition, definition->projectile.water_minimum_damage_distance, definition->projectile.water_maximum_damage_distance);
		projectile->projectile.maximum_damage_distance = definition->projectile.water_maximum_damage_distance;

		if (definition->projectile.water_minimum_damage_distance > 0.0f)
		{
			projectile->projectile.deceleration_timer_delta = definition->projectile.water_minimum_damage_distance / definition->projectile.initial_velocity;
		}
		else
		{
			projectile->projectile.deceleration_timer = 1.0f;
			projectile->projectile.deceleration_timer_delta = 0.0f;
		}
	}
	else
	{
		projectile->projectile.deceleration = projectile_calculate_deceleration_from_distances(definition, definition->projectile.air_minimum_damage_distance, definition->projectile.air_maximum_damage_distance);
		projectile->projectile.maximum_damage_distance = definition->projectile.air_maximum_damage_distance;

		if (definition->projectile.air_minimum_damage_distance > 0.0f)
		{
			projectile->projectile.deceleration_timer_delta = definition->projectile.air_minimum_damage_distance / definition->projectile.initial_velocity;
		}
		else
		{
			projectile->projectile.deceleration_timer = 1.0f;
			projectile->projectile.deceleration_timer_delta = 0.0f;
		}
	}
}

static boolean projectile_collision_test_line(long projectile_index, real_point3d const *new_position, struct collision_result *collision)
{
	struct projectile_datum *projectile = projectile_get(projectile_index);
	struct projectile_definition *definition = projectile_definition_get(projectile->definition_index);

	boolean collided;

	if (collision_test_line(_collision_test_for_projectiles_flags, &projectile->object.position, new_position, projectile->projectile.ignore_object_index, collision))
	{
		collided = TRUE;
	}
	else if (definition->projectile.collision_radius < _real_epsilon)
	{
		collided = FALSE;
	}
	else
	{
		real_vector3d velocity;
		real_vector3d left;
		real_point3d p0_left;
		real_point3d p1_left;
		real_point3d p0_right;
		real_point3d p1_right;

		vector_from_points3d(&projectile->object.position, new_position, &velocity);

		if (normalize3d(cross_product3d(global_up3d, &velocity, &left)) == 0.0f)
		{
			left = *global_left3d;
		}

		point_from_line3d(&projectile->object.position, &left, definition->projectile.collision_radius, &p0_left);
		point_from_line3d(new_position, &left, definition->projectile.collision_radius, &p1_left);
		point_from_line3d(&projectile->object.position, &left, -definition->projectile.collision_radius, &p0_right);
		point_from_line3d(new_position, &left, -definition->projectile.collision_radius, &p1_right);

		collided = collision_test_line(_collision_test_for_projectiles_fat_flags, &p0_left, &p1_left, projectile->projectile.ignore_object_index, collision) || collision_test_line(_collision_test_for_projectiles_fat_flags, &p0_right, &p1_right, projectile->projectile.ignore_object_index, collision);
	}

	return collided;
}

static void projectile_detonate(long projectile_index, boolean first_collision, real time_left)
{
	struct projectile_datum *projectile = projectile_get(projectile_index);
	struct projectile_definition *definition = projectile_definition_get(projectile->definition_index);
	char const *effect_marker_names[2] = { "", "gravity" };
	long detonation_effect_index = definition->projectile.detonation_effect.index;
	real_point3d effect_points[2];
	real_vector3d effect_vectors[2];
	real_vector3d up;

	if (TEST_FLAG(definition->projectile.flags, _projectile_super_combining_explosion_bit) &&
		!TEST_FLAG(projectile->projectile.flags, _projectile_already_super_exploded_bit) &&
		projectile->object.parent_object_index != NONE)
	{
		struct object_datum *parent_object = object_get(projectile->object.parent_object_index);
		short child_projectile_count = 0;
		long child_projectile_index = parent_object->object.first_child_object_index;

		while (child_projectile_index != NONE)
		{
			struct object_datum *child_object = object_get(child_projectile_index);

			if (child_object->definition_index == projectile->definition_index &&
				!TEST_FLAG(projectile_get(child_projectile_index)->projectile.flags, _projectile_already_super_exploded_bit))
			{
				child_projectile_count += 1;
			}

			child_projectile_index = child_object->object.next_object_index;
		}

		if (parent_object->object.type == _object_type_biped &&
			(biped_get(projectile->object.parent_object_index)->unit.player_index == NONE || game_engine_running()) &&
			child_projectile_count > SUPER_DETONATION_PROJECTILE_COUNT)
		{
			long child_projectile_index = parent_object->object.first_child_object_index;

			while (child_projectile_index != NONE)
			{
				struct object_datum *child_object = object_get(child_projectile_index);

				if (child_object->definition_index == projectile->definition_index &&
					!TEST_FLAG(projectile_get(child_projectile_index)->projectile.flags, _projectile_already_super_exploded_bit))
				{
					struct projectile_datum *child_projectile = projectile_get(child_projectile_index);

					if (child_projectile_count <= SUPER_DETONATION_PROJECTILE_COUNT)
					{
						SET_FLAG(child_projectile->projectile.flags, _projectile_already_super_exploded_bit, TRUE);
						child_projectile->projectile.detonation_timer *= real_random();
						child_projectile->projectile.arming_time *= real_random();
					}
					else
					{
						child_projectile->projectile.detonation_timer = 0.0f;
						child_projectile->projectile.arming_time = 0.0f;
					}

					child_projectile_count -= 1;
				}

				child_projectile_index = child_object->object.next_object_index;
			}

			detonation_effect_index = definition->projectile.super_detonation_effect.index;

			{
				real_point3d parents_feet;
				real_point3d known_good_point;

				object_get_origin(projectile->object.parent_object_index, &parents_feet);
				object_detach(projectile_index);
				known_good_point = projectile->object.position;
				object_translate(projectile_index, &parents_feet, NULL);
				object_force_inside_bsp(projectile_index, &known_good_point);
				object_compute_node_matrices_recursive(projectile_index);
			}
		}
	}

	if (first_collision &&
		projectile->projectile.tracer_attachment_index_index != NONE &&
		projectile->object.attachment_indices[projectile->projectile.tracer_attachment_index_index] != NONE)
	{
		object_compute_node_matrices(projectile_index);
		contrail_owner_collision(projectile->object.attachment_indices[projectile->projectile.tracer_attachment_index_index], FALSE, (1.0f - time_left) * seconds_per_tick);
	}

	object_get_origin(projectile_index, effect_points);
	object_get_orientation(projectile_index, effect_vectors, &up);
	effect_points[1] = effect_points[0];
	effect_vectors[1] = *global_down3d;
	effect_new_unattached_from_markers(
		detonation_effect_index,
		projectile->object.owner_object_index,
		NULL,
		NUMBEROF(effect_marker_names),
		effect_marker_names,
		effect_points,
		effect_vectors,
		0.0f,
		0.0f,
		NULL,
		NULL,
		TRUE);

	if (projectile->object.parent_object_index != NONE && definition->projectile.detonation_damage.index != NONE)
	{
		struct damage_data damage_data;

		damage_data_new(&damage_data, definition->projectile.detonation_damage.index);
		SET_FLAG(damage_data.flags, _damage_from_weapon_bit, TRUE);
		object_get_orientation(projectile_index, &damage_data.direction, NULL);
		object_get_origin(projectile_index, &damage_data.origin);
		damage_data.epicenter = damage_data.origin;
		damage_data.owner_object_index = projectile->object.owner_object_index;
		damage_data.owner_player_index = projectile->object.owner_player_index;
		damage_data.owner_team_index = projectile->object.owner_team_index;
		object_cause_damage(&damage_data, projectile->object.parent_object_index, NONE, NONE, NONE, NULL);
	}

	if (projectile->projectile.hit_material_type != NONE)
	{
		struct projectile_material_response_definition *material_response;

		material_response = projectile->projectile.hit_material_type >= 0 && projectile->projectile.hit_material_type < definition->projectile.material_responses.count ?
			TAG_BLOCK_GET_ELEMENT(&definition->projectile.material_responses, projectile->projectile.hit_material_type, struct projectile_material_response_definition) :
			&default_projectile_material_response;

		effect_new_unattached_from_markers(
			material_response->detonation_effect.index,
			projectile->object.owner_object_index,
			NULL,
			NUMBEROF(effect_marker_names),
			effect_marker_names,
			effect_points,
			effect_vectors,
			0.0f,
			0.0f,
			NULL,
			NULL,
			TRUE);
	}

	ai_handle_spatial_effect(projectile_index, effect_points, _ai_spatial_effect_weapon_detonation, definition->projectile.detonation_noise, 1);
}

boolean projectile_new(long projectile_index)
{
	struct projectile_datum *projectile = projectile_get(projectile_index);
	struct projectile_definition *definition = projectile_definition_get(projectile->definition_index);

	SET_FLAG(projectile->object.flags, _object_dynamic_lighting_recompute_bit, TRUE);
	projectile->projectile.flags = FLAG(_projectile_tracer_bit);
	projectile->projectile.target_object_index = NONE;
	projectile->projectile.action = _projectile_action_none;
	projectile->projectile.hit_material_type = NONE;
	projectile->projectile.ignore_object_index = object_get_ultimate_parent(projectile->object.owner_object_index);

	{
		real detonation_time_in_ticks;

		if (TEST_FLAG(definition->projectile.flags, _projectile_detonation_max_time_if_attached_bit))
		{
			detonation_time_in_ticks = definition->projectile.detonation_minimum_time * TICKS_PER_SECOND;
		}
		else
		{
			detonation_time_in_ticks = real_random_range(definition->projectile.detonation_minimum_time, definition->projectile.detonation_maximum_time) * TICKS_PER_SECOND;
		}

		if (detonation_time_in_ticks >= 1.0f)
		{
			projectile->projectile.detonation_timer_delta = 1.0f / detonation_time_in_ticks;
		}
	}

	{
		real arming_time_in_ticks = definition->projectile.arming_time * TICKS_PER_SECOND;

		if (arming_time_in_ticks >= 1.0f)
		{
			projectile->projectile.arming_time_delta = 1.0f / arming_time_in_ticks;
		}
	}

	projectile->projectile.tracer_attachment_index_index = NONE;

	{
		short attachment_index;

		for (attachment_index = 0; attachment_index < definition->object.attachments.count; attachment_index++)
		{
			struct object_attachment_definition *attachment = TAG_BLOCK_GET_ELEMENT(&definition->object.attachments, attachment_index, struct object_attachment_definition);

			if (attachment->type.group_tag == 'cont')
			{
				projectile->projectile.tracer_attachment_index_index = attachment_index;
				break;
			}
		}
	}

	point_from_line3d((real_point3d const *)&projectile->object.translational_velocity, &projectile->object.forward, definition->projectile.initial_velocity, (real_point3d *)&projectile->object.translational_velocity);
	SET_FLAG(projectile->object.flags, _object_wholly_under_media_bit, scenario_location_underwater(&projectile->object.location, &projectile->object.bounding_sphere_center, NULL));
	projectile_adjust_for_angular_velocity_change(projectile_index);
	projectile_export_function_values(projectile_index);
	projectile_calculate_deceleration(projectile_index);
	SET_FLAG(projectile->object.flags, _object_shadowless_bit, TRUE);
	SET_FLAG(projectile->object.flags, _object_deleted_when_deactivated_bit, TRUE);

	return TRUE;
}

void projectile_accelerate(long projectile_index, real_vector3d const *acceleration)
{
	struct projectile_datum *projectile = projectile_get(projectile_index);
	struct projectile_definition *definition = projectile_definition_get(projectile->definition_index);

	match_assert_valid_real_vector3d(THIS_FILE, 1007, acceleration);

	if (projectile->object.parent_object_index == NONE)
	{
		match_assert_valid_real_vector3d(THIS_FILE, 1011, &projectile->object.translational_velocity);
		add_vectors3d(&projectile->object.translational_velocity, acceleration, &projectile->object.translational_velocity);

		{
			real_vector3d random_angular_velocity;

			random_direction3d(&random_angular_velocity);
			scale_vector3d(&random_angular_velocity, real_random() * (_pi / 2) * magnitude3d(acceleration), &random_angular_velocity);
			add_vectors3d(&projectile->object.angular_velocity, &random_angular_velocity, &projectile->object.angular_velocity);
		}

		projectile_adjust_for_angular_velocity_change(projectile_index);
		SET_FLAG(projectile->object.flags, _object_at_rest_bit, FALSE);
		match_assert_valid_real_vector3d(THIS_FILE, 1029, &projectile->object.translational_velocity);
	}
}

static void projectile_collision(long projectile_index, struct collision_result *collision, real_point3d *new_position, real_vector3d *new_velocity, real time_left)
{
	struct projectile_datum *projectile = projectile_get(projectile_index);
	struct projectile_definition *definition = projectile_definition_get(projectile->definition_index);
	struct projectile_material_response_definition *material_response_definition;
	short material_type = collision->material_type;
	real material_effect_scale = 1.0f;
	real material_effect_error = 0.0f;
	real damage_scale;
	real_vector3d original_direction = *new_velocity;
	real speed = normalize3d(&original_direction);
	long effect_index;
	real velocity_into_surface;
	real angle_of_incidence;
	short response;

	if (speed == 0.0f)
	{
		original_direction = *global_up3d;
	}

	if (definition->projectile.final_velocity != definition->projectile.initial_velocity)
	{
		damage_scale = (speed - definition->projectile.final_velocity) / (definition->projectile.initial_velocity - definition->projectile.final_velocity);
		damage_scale = PIN(damage_scale, 0.0f, 1.0f);
	}
	else
	{
		damage_scale = 1.0f;
	}

	if (collision->type == _collision_result_object && definition->projectile.impact_damage.index != NONE)
	{
		struct damage_data damage_data;

		match_assert(THIS_FILE, 1148, collision->object_index!=NONE);
		damage_data_new(&damage_data, definition->projectile.impact_damage.index);
		SET_FLAG(damage_data.flags, _damage_from_weapon_bit, TRUE);
		damage_data.scale = damage_scale;
		damage_data.owner_player_index = projectile->object.owner_player_index;
		damage_data.owner_object_index = projectile->object.owner_object_index;
		damage_data.owner_team_index = projectile->object.owner_team_index;
		damage_data.epicenter = collision->point;
		damage_data.origin = damage_data.epicenter;
		damage_data.direction = *new_velocity;
		normalize3d(&damage_data.direction);
		object_cause_damage(&damage_data, collision->object_index, collision->node_index, collision->region_index, collision->material_index, &collision->plane.n);

		if (damage_data.material_type != NONE)
		{
			material_type = damage_data.material_type;
			material_effect_error = damage_data.material_effect_scale;
		}
	}

	projectile->projectile.hit_material_type = material_type;

	material_response_definition = material_type >= 0 && material_type < definition->projectile.material_responses.count ?
		TAG_BLOCK_GET_ELEMENT(&definition->projectile.material_responses, material_type, struct projectile_material_response_definition) :
		&default_projectile_material_response;

	velocity_into_surface = -dot_product3d(new_velocity, &collision->plane.n) + real_random_range(-material_response_definition->velocity_noise, 0.0f);
	angle_of_incidence = angle_between_vectors3d(new_velocity, &collision->plane.n) - _pi / 2 + real_random_range(-material_response_definition->angle_noise, material_response_definition->angle_noise);

	if (material_response_definition->possible_response != _projectile_response_disappear &&
		(material_response_definition->possible_response_maximum_angle == 0.0f || (angle_of_incidence >= material_response_definition->possible_response_minimum_angle && angle_of_incidence <= material_response_definition->possible_response_maximum_angle)) &&
		(material_response_definition->possible_response_maximum_velocity == 0.0f || (velocity_into_surface >= material_response_definition->possible_response_minimum_velocity && velocity_into_surface <= material_response_definition->possible_response_maximum_velocity)) &&
		(!TEST_FLAG(material_response_definition->possible_response_flags, _projectile_possible_response_only_against_units_bit) ||
		(collision->type == _collision_result_object && object_try_and_get_and_verify_type(collision->object_index, _object_mask_unit))) &&
		real_random() >= material_response_definition->possible_response_skip_fraction)
	{
		response = material_response_definition->possible_response;
		effect_index = material_response_definition->possible_response_effect.index;
	}
	else
	{
		response = material_response_definition->default_response;
		effect_index = material_response_definition->default_effect.index;
	}

	if (collision->type == _collision_result_structure && TEST_FLAG(collision->flags, _collision_surface_breakable_bit))
	{
		struct damage_data damage_data;

		damage_data_new(&damage_data, definition->projectile.impact_damage.index);
		SET_FLAG(damage_data.flags, _damage_from_weapon_bit, TRUE);
		damage_data.epicenter = collision->point;
		damage_data.origin = damage_data.epicenter;
		damage_data.direction = *new_velocity;
		normalize3d(&damage_data.direction);
		damage_data.material_type = collision->material_type;

		damage_data.material_response = damage_data.material_type >= 0 && damage_data.material_type < definition->projectile.material_responses.count ?
			TAG_BLOCK_GET_ELEMENT(&definition->projectile.material_responses, damage_data.material_type, struct projectile_material_response_definition) :
			&default_projectile_material_response;

		damage_data.location = collision->location;
		breakable_surface_damage(collision->breakable_surface_index, &damage_data, collision->surface_index);
	}

	*new_position = collision->point;

	if (response == _projectile_response_penetrate)
	{
		if (collision->type == _collision_result_media)
		{
			SET_FLAG(projectile->object.flags, _object_wholly_under_media_bit, !TEST_FLAG(projectile->object.flags, _object_wholly_under_media_bit));
			projectile_calculate_deceleration(projectile_index);
			point_from_line3d(new_position, &collision->plane.n, -0.001f, new_position);
		}
		else if (collision->type == _collision_result_object)
		{
			scale_vector3d(new_velocity, 1.0f - material_response_definition->penetration_initial_friction, new_velocity);
			projectile->projectile.ignore_object_index = collision->object_index;
		}
		else if (definition->projectile.detonation_maximum_time != 0.0f)
		{
			SET_FLAG(projectile->projectile.flags, _projectile_collided_once_bit, TRUE);
			SET_FLAG(projectile->projectile.flags, _projectile_stopped_after_collision_bit, TRUE);
			response = _projectile_response_attach;
		}
		else
		{
			response = _projectile_response_detonate;
		}
	}

	if (response == _projectile_response_reflect)
	{
		real_vector3d parallel_velocity;
		real_vector3d perpendicular_velocity;

		component_vectors_from_direction3d(new_velocity, &collision->plane.n, &parallel_velocity, &perpendicular_velocity);
		new_velocity->i = -parallel_velocity.i * (1.0f - material_response_definition->reflection_parallel_friction) + (1.0f - material_response_definition->reflection_perpendicular_friction) * perpendicular_velocity.i;
		new_velocity->j = -parallel_velocity.j * (1.0f - material_response_definition->reflection_parallel_friction) + (1.0f - material_response_definition->reflection_perpendicular_friction) * perpendicular_velocity.j;
		new_velocity->k = -parallel_velocity.k * (1.0f - material_response_definition->reflection_parallel_friction) + (1.0f - material_response_definition->reflection_perpendicular_friction) * perpendicular_velocity.k;
	}
	else if (response != _projectile_response_penetrate)
	{
		*new_velocity = *global_zero_vector3d;
	}

	if (material_response_definition->angle_noise != 0.0f)
	{
		random_vector_in_cone3d(new_velocity, 0.0f, material_response_definition->angle_noise, new_velocity);
	}

	if (material_response_definition->velocity_noise != 0.0f)
	{
		real new_velocity_speed;

		if ((new_velocity_speed = normalize3d(new_velocity)) != 0.0f)
		{
			scale_vector3d(
				new_velocity,
				real_random_range(-material_response_definition->velocity_noise, material_response_definition->velocity_noise) + new_velocity_speed,
				new_velocity);
		}
	}

	{
		real velocity_squared = magnitude_squared3d(new_velocity);

		if (response != _projectile_response_attach &&
			magnitude_squared3d(new_velocity) < definition->projectile.detonation_minimum_velocity * definition->projectile.detonation_minimum_velocity)
		{
			projectile_set_action(projectile_index, _projectile_action_detonate);
		}

		if (velocity_squared < _real_epsilon)
		{
			SET_FLAG(projectile->projectile.flags, _projectile_stopped_after_collision_bit, TRUE);

			if (collision->plane.n.k > 0.3f)
			{
				SET_FLAG(projectile->object.flags, _object_at_rest_bit, TRUE);

				if (definition->projectile.detonation_maximum_time == 0.0f)
				{
					projectile_set_action(projectile_index, _projectile_action_detonate);
				}
			}
		}
	}

	switch (material_response_definition->scale_effects_by)
	{
	case _projectile_material_response_scale_effects_by_damage:
		material_effect_scale = damage_scale;
		break;
	case _projectile_material_response_scale_effects_by_angle:
		material_effect_scale = angle_of_incidence * (1.0f / (_pi / 2));
		break;
	}

	material_effect_scale = PIN(material_effect_scale, 0.0f, 1.0f);
	material_effect_error = PIN(material_effect_error, 0.0f, 1.0f);

	{
		real_vector3d effect_vectors[NUMBER_OF_EFFECT_MARKERS];
		real_point3d effect_points[NUMBER_OF_EFFECT_MARKERS];
		short marker_index;

		effect_vectors[_effect_vector_negative_incident] = original_direction;
		scale_vector3d(&original_direction, -1.0f, &effect_vectors[_effect_vector_incident]);
		effect_vectors[_effect_vector_gravity] = *global_down3d;
		effect_vectors[_effect_vector_normal] = collision->plane.n;
		reflect_vector3d(&original_direction, &collision->plane.n, &effect_vectors[_effect_vector_reflected]);

		for (marker_index = 0; marker_index < NUMBER_OF_EFFECT_MARKERS; marker_index++)
		{
			effect_points[marker_index] = collision->point;
		}

		if (velocity_into_surface > SECONDS_PER_TICK / 4.0f)
		{
			projectile_effect_new(projectile_index, effect_index, collision, effect_points, effect_vectors, material_effect_scale, material_effect_error);
		}

		if (!TEST_FLAG(projectile->projectile.flags, _projectile_counting_down_bit) &&
			(TEST_FLAG(projectile->projectile.flags, _projectile_stopped_after_collision_bit) || response == _projectile_response_attach))
		{
			projectile_effect_new(
				projectile_index,
				definition->projectile.detonation_timer_started.index,
				collision,
				effect_points,
				effect_vectors,
				material_effect_scale,
				material_effect_error);
		}
	}

	switch (response)
	{
	case _projectile_response_disappear:
		projectile_set_action(projectile_index, _projectile_action_disappear);
		break;
	case _projectile_response_detonate:
		projectile_set_action(projectile_index, _projectile_action_detonate);
		break;
	case _projectile_response_attach:
		if (collision->type == _collision_result_object && TEST_FLAG(definition->projectile.flags, _projectile_super_combining_explosion_bit))
		{
			struct object_datum *collision_object = object_get(collision->object_index);
			long child_projectile_index = collision_object->object.first_child_object_index;
			short child_projectile_count = 0;

			while (child_projectile_index != NONE)
			{
				struct object_datum *child_object = object_get(child_projectile_index);

				if (child_object->definition_index == projectile->definition_index &&
					!TEST_FLAG(projectile_get(child_projectile_index)->projectile.flags, _projectile_already_super_exploded_bit))
				{
					struct projectile_datum *child_projectile = projectile_get(child_projectile_index);

					child_projectile->projectile.arming_time = 0.0f;
					child_projectile->projectile.detonation_timer = 0.0f;
					child_projectile_count += 1;
				}

				if (child_projectile_count >= SUPER_DETONATION_PROJECTILE_COUNT)
				{
					SET_FLAG(projectile->projectile.flags, _projectile_will_super_explode_bit, TRUE);
					break;
				}

				child_projectile_index = child_object->object.next_object_index;
			}
		}

		projectile->object.translational_velocity = *global_zero_vector3d;
		projectile->object.angular_velocity = *global_zero_vector3d;
		SET_FLAG(projectile->projectile.flags, _projectile_attached_bit, TRUE);
		SET_FLAG(projectile->object.flags, _object_at_rest_bit, TRUE);
		object_translate(projectile_index, new_position, &collision->location);

		if (collision->type == _collision_result_object)
		{
			object_attach_to_node(collision->object_index, projectile_index, collision->node_index);
		}

		if (TEST_FLAG(definition->projectile.flags, _projectile_detonation_max_time_if_attached_bit))
		{
			real detonation_time_in_ticks = definition->projectile.detonation_maximum_time * TICKS_PER_SECOND;

			if (detonation_time_in_ticks >= 1.0f)
			{
				projectile->projectile.detonation_timer_delta = 1.0f / detonation_time_in_ticks;
			}
		}
		break;
	case _projectile_response_reflect:
	case _projectile_response_penetrate:
		break;
	default:
		match_halt(THIS_FILE, 1487);
	}
}

boolean projectile_update(long projectile_index)
{
	struct projectile_datum *projectile = projectile_get(projectile_index);
	struct projectile_definition *definition = projectile_definition_get(projectile->definition_index);
	real time_left = 1.0f;
	short collision_count = 0;
	boolean flyby_latch = FALSE;

	profile_function_enter(projectile_update)

	if (!TEST_FLAG(projectile->projectile.flags, _projectile_tracer_bit) &&
		projectile->projectile.tracer_attachment_index_index != NONE)
	{
		if (projectile->object.attachment_indices[projectile->projectile.tracer_attachment_index_index] != NONE)
		{
			contrail_delete(projectile->object.attachment_indices[projectile->projectile.tracer_attachment_index_index]);
		}

		projectile->object.attachment_indices[projectile->projectile.tracer_attachment_index_index] = NONE;
		projectile->projectile.tracer_attachment_index_index = NONE;
	}

	projectile->projectile.arming_time += projectile->projectile.arming_time_delta;
	projectile->projectile.deceleration_timer += projectile->projectile.deceleration_timer_delta;

	{
		boolean update;

		switch (definition->projectile.detonation_timer_mode)
		{
		case _detonation_timer_once_bounced:
			update = TEST_FLAG(projectile->projectile.flags, _projectile_stopped_after_collision_bit);
			break;
		case _detonation_timer_when_at_rest:
			update = TEST_FLAG(projectile->projectile.flags, _projectile_stopped_after_collision_bit);
			break;
		default:
			update = TRUE;
			break;
		}

		if (TEST_FLAG(projectile->projectile.flags, _projectile_counting_down_bit) ||
			TEST_FLAG(projectile->projectile.flags, _projectile_attached_bit))
		{
			update = TRUE;
		}

		if (update)
		{
			if (!TEST_FLAG(projectile->projectile.flags, _projectile_counting_down_bit))
			{
				SET_FLAG(projectile->projectile.flags, _projectile_counting_down_bit, TRUE);
			}

			projectile->projectile.detonation_timer += projectile->projectile.detonation_timer_delta;

			if (projectile->projectile.detonation_timer >= 1.0f)
			{
				projectile_set_action(projectile_index, _projectile_action_detonate);
			}
		}
	}

	projectile_export_function_values(projectile_index);

	while (time_left > 0.0f &&
		(projectile->projectile.action == _projectile_action_none ||
		(projectile->projectile.action == _projectile_action_detonate && projectile->projectile.arming_time_delta != 0.0f && projectile->projectile.arming_time < 1.0f)) &&
		!TEST_FLAG(projectile->projectile.flags, _projectile_attached_bit) &&
		!TEST_FLAG(projectile->object.flags, _object_at_rest_bit) &&
		projectile->object.parent_object_index == NONE)
	{
		real speed = magnitude3d(&projectile->object.translational_velocity);
		real_vector3d new_velocity = projectile->object.translational_velocity;
		real_point3d new_position;
		struct collision_result collision;
		boolean collision_valid = FALSE;
		real new_speed = speed;
		real gravity;
		real average_speed = speed;
		real_vector3d average_velocity = projectile->object.translational_velocity;
		long flyby_ignore_object_index = projectile->projectile.ignore_object_index;

		match_assert_valid_real_vector3d(THIS_FILE, 326, &projectile->object.translational_velocity);

		if (projectile->projectile.target_object_index != NONE && definition->projectile.guided_angular_velocity > 0.0f)
		{
			struct object_datum *target_object = object_get(projectile->projectile.target_object_index);
			real guided_angular_velocity = definition->projectile.guided_angular_velocity * SECONDS_PER_TICK;
			real_point3d target_point;
			real_vector3d projectile_to_target;
			real_vector3d axis;
			real_vector3d offset_vector;
			real_euler_angles2d direction_angles;
			real error_radius;
			real distance;

			if (TEST_FLAG(_object_mask_unit, target_object->object.type) &&
				unit_get(projectile->projectile.target_object_index)->unit.player_index != NONE)
			{
				guided_angular_velocity *= game_difficulty_get_value(_game_difficulty_projectile_guidance_vs_player_scale);
			}

			distance = distance3d(&target_object->object.bounding_sphere_center, &projectile->object.bounding_sphere_center);

			if (distance > 10.0f)
			{
				error_radius = 1.0f;
			}
			else if (distance > 2.0f)
			{
				error_radius = (distance - 2.0f) * (1.0f / (10.0f - 2.0f));
				error_radius = PIN(error_radius, 0.0f, 1.0f);
			}
			else
			{
				error_radius = 0.0f;
			}

			unit_get_center_of_mass(projectile->projectile.target_object_index, &target_point);
			set_real_euler_angles2d(
				&direction_angles,
				_pi - periodic_function_evaluate(
					_periodic_function_wander,
					((game_time_get() + 3 * DATUM_INDEX_TO_IDENTIFIER(projectile_index)) & UNSIGNED_SHORT_MAX) / (3.0f * TICKS_PER_SECOND)) * (_pi / 2),
				periodic_function_evaluate(
					_periodic_function_wander,
					((game_time_get() + 7 * DATUM_INDEX_TO_IDENTIFIER(projectile_index)) & UNSIGNED_SHORT_MAX) / (3.0f * TICKS_PER_SECOND)) * (2.0f * _pi));
			vector3d_from_euler_angles2d(&offset_vector, &direction_angles);
			point_from_line3d(&target_point, &offset_vector, error_radius, &target_point);
			vector_from_points3d(&projectile->object.position, &target_point, &projectile_to_target);
			cross_product3d(&projectile->object.translational_velocity, &projectile_to_target, &axis);

			if (dot_product3d(&projectile->object.translational_velocity, &projectile_to_target) > 0.0f && normalize3d(&axis) > 0.0f)
			{
				rotate_vector_about_axis(&new_velocity, &axis, sine(guided_angular_velocity), cosine(guided_angular_velocity));
			}
		}

		match_vassert(THIS_FILE, 413, valid_real_vector3d(&new_velocity), "projectile velocity is bad after steering.");

		if (projectile->projectile.deceleration_timer >= 1.0f)
		{
			if (speed > definition->projectile.final_velocity && projectile->projectile.deceleration != 0.0f)
			{
				new_speed = speed - time_left * projectile->projectile.deceleration;

				if (new_speed <= definition->projectile.final_velocity)
				{
					real fraction = (speed - definition->projectile.final_velocity) / (time_left * projectile->projectile.deceleration);

					new_speed = 0.99f * definition->projectile.final_velocity;
					average_speed = fraction * 0.5f * (speed + new_speed) + (1.0f - fraction) * definition->projectile.final_velocity;
					scale_vector3d(&new_velocity, new_speed / speed, &new_velocity);
					average_velocity.i = fraction * 0.5f * (new_velocity.i + projectile->object.translational_velocity.i) + (1.0f - fraction) * new_velocity.i;
					average_velocity.j = fraction * 0.5f * (new_velocity.j + projectile->object.translational_velocity.j) + (1.0f - fraction) * new_velocity.j;
					average_velocity.k = fraction * 0.5f * (new_velocity.k + projectile->object.translational_velocity.k) + (1.0f - fraction) * new_velocity.k;
				}
				else
				{
					average_speed = speed - 0.5f * projectile->projectile.deceleration * time_left;
					scale_vector3d(&new_velocity, new_speed / speed, &new_velocity);
					average_velocity.i = (new_velocity.i + projectile->object.translational_velocity.i) * 0.5f;
					average_velocity.j = (new_velocity.j + projectile->object.translational_velocity.j) * 0.5f;
					average_velocity.k = (new_velocity.k + projectile->object.translational_velocity.k) * 0.5f;
				}
			}
			else if (definition->projectile.detonation_maximum_range == 0.0f &&
				definition->projectile.detonation_maximum_time == 0.0f &&
				definition->projectile.detonation_minimum_velocity <= definition->projectile.final_velocity &&
				(projectile->projectile.deceleration != 0.0f || projectile->projectile.odometer >= projectile->projectile.maximum_damage_distance))
			{
				projectile_set_action(projectile_index, _projectile_action_disappear);
			}
			else if (speed < definition->projectile.final_velocity && speed > 0.0f)
			{
				scale_vector3d(&new_velocity, 0.99f * definition->projectile.final_velocity / speed, &new_velocity);
			}
		}

		match_vassert(THIS_FILE, 461, valid_real_vector3d(&new_velocity), "projectile velocity is bad after deceleration.");

		if (TEST_FLAG(projectile->object.flags, _object_wholly_under_media_bit))
		{
			gravity = global_gravity * definition->projectile.water_gravity_scale;
		}
		else
		{
			gravity = global_gravity * definition->projectile.air_gravity_scale;
		}

		new_velocity.k -= gravity * time_left;
		average_velocity.k -= 0.5f * gravity * time_left;
		match_vassert(THIS_FILE, 476, valid_real_vector3d(&new_velocity), "projectile velocity is bad after gravity.");

		{
			real t;

			if (definition->projectile.detonation_maximum_range != 0.0f &&
				average_speed * time_left + projectile->projectile.odometer > definition->projectile.detonation_maximum_range)
			{
				if (average_speed != 0.0f)
				{
					t = (definition->projectile.detonation_maximum_range - projectile->projectile.odometer) / average_speed * time_left;
				}
				else
				{
					t = 0.0f;
				}

				projectile_set_action(projectile_index, _projectile_action_detonate);
			}
			else
			{
				t = 1.0f;
			}

			point_from_line3d(&projectile->object.position, &average_velocity, t * time_left, &new_position);
		}

		match_assert_valid_real_point3d(THIS_FILE, 505, &new_position);
		collision_log_begin_user(THIS_FILE, 507, _collision_user_projectiles);

		if (collision_count != MAXIMUM_PROJECTILE_COLLISIONS_PER_UPDATE &&
			projectile->projectile.action != _projectile_action_disappear &&
			(collision_valid = TRUE) == TRUE &&
			projectile_collision_test_line(projectile_index, &new_position, &collision))
		{
			time_left = 1.0f - collision.t;
			new_velocity.k += gravity * time_left;

			if (new_speed != 0.0f)
			{
				real collision_speed = time_left * projectile->projectile.deceleration + new_speed;

				collision_speed = CEILING(collision_speed, speed);
				scale_vector3d(&new_velocity, collision_speed / new_speed, &new_velocity);
			}

			if (collision.plane.n.k > 0.3f)
			{
				SET_FLAG(projectile->projectile.flags, _projectile_collided_once_bit, TRUE);
			}

			projectile->projectile.ignore_object_index = NONE;
			projectile_collision(projectile_index, &collision, &new_position, &new_velocity, time_left);
			collision_count++;
			ai_handle_spatial_effect(projectile_index, &collision.point, _ai_spatial_effect_weapon_impact, definition->projectile.impact_noise, 1);

			if (TEST_FLAG(projectile->projectile.flags, _projectile_attached_bit))
			{
				collision_valid = FALSE;
			}
		}
		else
		{
			if (collision_count == MAXIMUM_PROJECTILE_COLLISIONS_PER_UPDATE)
			{
				projectile_set_action(projectile_index, _projectile_action_detonate);
			}

			time_left = 0.0f;
		}

		collision_log_end_user(THIS_FILE, 560);

		if (collision_valid)
		{
			real_vector3d travel;

			vector_from_points3d(&projectile->object.position, &new_position, &travel);
			projectile->projectile.odometer += magnitude3d(&travel);

			if (!flyby_latch && definition->projectile.flyby_sound.index != NONE)
			{
				short local_player_index;

				for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
				{
					long unit_index = local_player_get_player_index(local_player_index) != NONE ? player_get(local_player_get_player_index(local_player_index))->unit_index : NONE;

					if (unit_index != NONE && unit_index != flyby_ignore_object_index)
					{
						real_vector3d perp;
						real_vector3d parallel;
						real_point3d const *first_person_position = &object_get(unit_index)->object.bounding_sphere_center;
						real_vector3d ps;
						real maximum_distance = sound_definition_get_maximum_distance(definition->projectile.flyby_sound.index);
						real dot;

						vector_from_points3d(&projectile->object.position, first_person_position, &ps);
						component_vectors_from_direction3d(&ps, &travel, &parallel, &perp);
						dot = dot_product3d(&parallel, &travel);

						if (dot >= 0.0f &&
							dot < magnitude_squared3d(&travel) &&
							magnitude_squared3d(&perp) < maximum_distance * maximum_distance)
						{
							struct sound_location sound_location;

							point_from_line3d(first_person_position, &perp, -1.0f, &sound_location.position);
							sound_location.forward = travel;
							normalize3d(&sound_location.forward);
							sound_location.translational_velocity = *global_zero_vector3d;
							sound_location.game_location = collision.location;
							unattached_impulse_sound_new(definition->projectile.flyby_sound.index, &sound_location, 1.0f);
							flyby_latch = TRUE;
						}
					}
				}
			}

			if (TEST_FLAG(definition->projectile.flags, _projectile_oriented_along_velocity_bit) &&
				(projectile->object.translational_velocity.i != 0.0f || projectile->object.translational_velocity.j != 0.0f || projectile->object.translational_velocity.k != 0.0f))
			{
				real_vector3d forward = projectile->object.translational_velocity;

				if (normalize3d(&forward) > 0.0f)
				{
					real_vector3d left;

					projectile->object.forward = forward;
					cross_product3d(&projectile->object.up, &projectile->object.forward, &left);

					if (normalize3d(cross_product3d(&projectile->object.forward, &left, &projectile->object.up)) == 0.0f)
					{
						normalize3d(perpendicular3d(&projectile->object.forward, &projectile->object.up));
					}
				}

				rotate_vector_about_axis(&projectile->object.up, &projectile->object.forward, projectile->projectile.rotation_sine, projectile->projectile.rotation_cosine);
			}
			else if (TEST_FLAG(projectile->projectile.flags, _projectile_has_nonzero_angular_velocity_bit))
			{
				real_vector3d left;

				rotate_vector_about_axis(
					&projectile->object.forward,
					&projectile->projectile.rotation_axis,
					projectile->projectile.rotation_sine,
					projectile->projectile.rotation_cosine);
				rotate_vector_about_axis(&projectile->object.up, &projectile->projectile.rotation_axis, projectile->projectile.rotation_sine, projectile->projectile.rotation_cosine);
				normalize3d(&projectile->object.forward);
				cross_product3d(&projectile->object.up, &projectile->object.forward, &left);
				cross_product3d(&projectile->object.forward, &left, &projectile->object.up);
				normalize3d(&projectile->object.up);
			}

			object_translate(projectile_index, &new_position, &collision.location);
			projectile->object.translational_velocity = new_velocity;

			if (time_left != 0.0f &&
				collision_count != 0 &&
				projectile->projectile.tracer_attachment_index_index != NONE &&
				projectile->object.attachment_indices[projectile->projectile.tracer_attachment_index_index] != NONE)
			{
				object_compute_node_matrices(projectile_index);
				contrail_owner_collision(projectile->object.attachment_indices[projectile->projectile.tracer_attachment_index_index], FALSE, (1.0f - time_left) * seconds_per_tick);
			}
		}

		match_assert_valid_real_vector3d(THIS_FILE, 672, &projectile->object.translational_velocity);
	}

	switch (projectile->projectile.action)
	{
	case _projectile_action_detonate:
		if (projectile->projectile.arming_time_delta != 0.0f && projectile->projectile.arming_time < 1.0f)
		{
			break;
		}

		projectile_detonate(projectile_index, collision_count == 0, time_left);
	case _projectile_action_disappear:
		object_delete(projectile_index);
		break;
	}

	match_assert_valid_real_vector3d_axes2(THIS_FILE, 688, &projectile->object.forward, &projectile->object.up);
	profile_function_exit(projectile_update)

	return TRUE;
}
