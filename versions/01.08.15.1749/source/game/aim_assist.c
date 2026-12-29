/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "game/aim_assist.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\game\\aim_assist.c"

enum
{
	MAXIMUM_AIM_ASSIST_TARGETS = 64
};

/* ---------- prototypes */

static boolean unit_get_aim_assist_parameters(long unit_index, short zoom_level, struct aim_assist_parameters *parameters);
static int __cdecl compare_targets(void const *vt0, void const *vt1);
static void object_compute_autoaim_target(long object_index, real_point3d const *position, real_vector3d const *direction, real_point3d *target);
static short find_aim_assist_targets_recursive(struct aim_assist_parameters const *parameters, long object_index, real_point3d const *position, real_vector3d const *direction, real distance, real angle_sine, real angle_cosine, long ignore_object_index, short ignore_team_index, short maximum_target_count, struct aim_assist_target *targets);
static short find_aim_assist_targets(struct aim_assist_parameters const *parameters, short position_cluster_index, real_point3d const *position, real_vector3d const *direction, long ignore_object_index, short ignore_team_index, short maximum_target_count, struct aim_assist_target *targets);

/* ---------- code */

real compute_attenuation(real variable, real maximum)
{
	real minimum = 0.5f * maximum;

	if (variable >= maximum)
	{
		return 0.0f;
	}

	if (variable <= minimum)
	{
		return 1.0f;
	}

	return (maximum - variable) / (maximum - minimum);
}

real compute_composite_attenuation(real angle, real maximum_angle, real distance, real maximum_distance)
{
	return compute_attenuation(angle, maximum_angle) * compute_attenuation(distance, maximum_distance);
}

static boolean unit_get_aim_assist_parameters(long unit_index, short zoom_level, struct aim_assist_parameters *parameters)
{
	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);
		long weapon_index = unit_inventory_get_weapon(unit_index, unit->unit.current_weapon_index);

		if (weapon_index != NONE)
		{
			struct weapon_datum *weapon = weapon_get(weapon_index);
			struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

			if (zoom_level != NONE || !TEST_FLAG(definition->weapon.flags, _weapon_aim_assists_only_when_zoomed_bit))
			{
				real magnification = weapon_get_zoom_magnification(weapon_index, zoom_level);
				real oomagnification = 1.0f / magnification;

				parameters->autoaim_angle = oomagnification * definition->weapon.aim_assist_parameters.autoaim_angle;
				parameters->autoaim_distance = magnification * definition->weapon.aim_assist_parameters.autoaim_distance;
				parameters->magnetism_angle = oomagnification * definition->weapon.aim_assist_parameters.magnetism_angle;
				parameters->magnetism_distance = magnification * definition->weapon.aim_assist_parameters.magnetism_distance;
				parameters->deviation_angle = MAX(definition->weapon.aim_assist_parameters.deviation_angle, definition->weapon.aim_assist_parameters.autoaim_angle) * oomagnification;

				return TRUE;
			}
		}
	}

	return FALSE;
}

static int __cdecl compare_targets(void const *vt0, void const *vt1)
{
	struct aim_assist_target const *target0 = (struct aim_assist_target const *)vt0;
	struct aim_assist_target const *target1 = (struct aim_assist_target const *)vt1;

	if (target0->autoaim_level > target1->autoaim_level)
	{
		return -1;
	}

	if (target0->autoaim_level < target1->autoaim_level)
	{
		return 1;
	}

	if (target0->magnetism_level > target1->magnetism_level)
	{
		return -1;
	}

	if (target0->magnetism_level < target1->magnetism_level)
	{
		return 1;
	}

	if (target0->distance < target1->distance)
	{
		return -1;
	}

	if (target0->distance > target1->distance)
	{
		return 1;
	}

	if (target0->angle < target1->angle)
	{
		return -1;
	}

	if (target0->angle > target1->angle)
	{
		return 1;
	}

	return DATUM_INDEX_TO_ABSOLUTE_INDEX(target0->object_index) - DATUM_INDEX_TO_ABSOLUTE_INDEX(target1->object_index);
}

boolean aim_assist_clear_line_of_sight(real_point3d const *p0, real_point3d const *p1, long ignore_object_index, long target_object_index)
{
	boolean visible = FALSE;
	struct collision_result collision;

	global_current_collision_user = _collision_user_aim_assist;

	if (!collision_test_line(_collision_test_for_line_of_sight_flags, p0, p1, object_get_ultimate_parent(ignore_object_index), &collision))
	{
		visible = TRUE;
	}
	else if (collision.type == _collision_result_object && object_get_ultimate_parent(collision.object_index) == object_get_ultimate_parent(target_object_index))
	{
		visible = TRUE;
	}

	global_current_collision_user = _collision_user_unknown;

	return visible;
}

static void object_compute_autoaim_target(long object_index, real_point3d const *position, real_vector3d const *direction, real_point3d *target)
{
	real_point3d base;
	real_vector3d height;
	real width;
	real_vector3d hd;
	real hd_squared;

	biped_get_autoaim_pill(object_index, &base, &height, &width);
	cross_product3d(&height, direction, &hd);
	hd_squared = magnitude_squared3d(&hd);

	if (hd_squared > 0.0f)
	{
		real_vector3d x;
		real_vector3d xd;
		real t;

		vector_from_points3d(&base, position, &x);
		cross_product3d(&x, direction, &xd);
		t = dot_product3d(&xd, &hd) / hd_squared;
		point_from_line3d(&base, &height, PIN(t, 0.0f, 1.0f), target);
	}
	else
	{
		*target = base;
	}

	{
		real_vector3d x;
		real_vector3d r;

		vector_from_points3d(position, target, &x);
		point_from_line3d((real_point3d *)&x, direction, -dot_product3d(&x, direction), (real_point3d *)&r);
		limit3d(&r, width);
		point_from_line3d(target, &r, -1.0f, target);
	}
}

boolean aim_assist_compute_target(struct aim_assist_parameters const *parameters, long object_index, real_point3d const *position, real_vector3d const *direction, struct aim_assist_target *target)
{
	real cosine;
	real angle;
	real distance;

	target->object_index = object_index;
	object_compute_autoaim_target(object_index, position, direction, &target->position);
	vector_from_points3d(position, &target->position, &target->vector);
	target->direction = target->vector;
	distance = normalize3d(&target->direction);
	target->distance = distance;
	cosine = dot_product3d(&target->direction, direction);
	angle = arccosine(PIN(cosine, -1.0f, 1.0f));
	target->angle = angle;

	if (parameters)
	{
		target->autoaim_level = compute_composite_attenuation(angle, parameters->autoaim_angle, distance, parameters->autoaim_distance);
		target->magnetism_level = compute_composite_attenuation(angle, parameters->magnetism_angle, distance, parameters->magnetism_distance);

		if (target->magnetism_level > 0.0f)
		{
			struct unit_datum *unit = unit_get(target->object_index);
			struct unit_definition *definition = unit_definition_get(unit->definition_index);

			if (TEST_FLAG(definition->unit.flags, _unit_is_inconsequential_bit))
			{
				target->magnetism_level *= TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, struct game_globals_player_control)->magnetism_inconsequential_target_scale;
			}
		}
	}
	else
	{
		target->autoaim_level = 0.0f;
		target->magnetism_level = 0.0f;
	}

	return target->autoaim_level > 0.0f || target->magnetism_level > 0.0f;
}

boolean autoaim_compute_target(long object_index, real_point3d const *position, real_vector3d const *direction, long ignore_object_index, real_point3d *target_point, real_vector3d *vector, real *distance, real *angle)
{
	boolean result = FALSE;

	object_compute_autoaim_target(object_index, position, direction, target_point);

	if (aim_assist_clear_line_of_sight(position, target_point, ignore_object_index, object_index))
	{
		vector_from_points3d(position, target_point, vector);
		*distance = normalize3d(vector);

		if (*distance != 0.0f)
		{
			real cosine = dot_product3d(direction, vector);

			*angle = arccosine(PIN(cosine, -1.0f, 1.0f));
			result = TRUE;
		}
	}

	return result;
}

static short find_aim_assist_targets_recursive(struct aim_assist_parameters const *parameters, long object_index, real_point3d const *position, real_vector3d const *direction, real distance, real angle_sine, real angle_cosine, long ignore_object_index, short ignore_team_index, short maximum_target_count, struct aim_assist_target *targets)
{
	short target_count = 0;

	do
	{
		struct object_datum *object = object_get(object_index);

		if (TEST_FLAG(_object_mask_unit, object->object.type) &&
			!TEST_FLAG(object->object.flags, _object_hidden_bit) &&
			unit_get(object_index)->unit.active_camouflage < 1.0f &&
			sphere_intersects_cone3d(&object->object.bounding_sphere_center, object->object.bounding_sphere_radius, position, direction, distance, angle_sine, angle_cosine))
		{
			if (TEST_FLAG(_object_mask_biped, object->object.type) &&
				!TEST_FLAG(object->object.damage_flags, _object_dead_bit) &&
				object_index != ignore_object_index &&
				game_team_is_enemy(ignore_team_index, object->object.owner_team_index) &&
				!TEST_FLAG(((struct unit_definition *)tag_get(BIPED_DEFINITION_TAG, object->definition_index))->unit.flags, _unit_ignored_by_autoaiming_bit))
			{
				struct aim_assist_target target;

				if (aim_assist_compute_target(parameters, object_index, position, direction, &target) && target_count < maximum_target_count)
				{
					targets[target_count++] = target;
				}
			}

			if (object->object.first_child_object_index != NONE && target_count < maximum_target_count)
			{
				target_count += find_aim_assist_targets_recursive(parameters, object->object.first_child_object_index, position, direction, distance, angle_sine, angle_cosine, ignore_object_index, ignore_team_index, maximum_target_count - target_count, &targets[target_count]);
			}
		}

		object_index = object->object.next_object_index;
	}
	while (object_index != NONE && target_count < maximum_target_count);

	return target_count;
}

static short find_aim_assist_targets(struct aim_assist_parameters const *parameters, short position_cluster_index, real_point3d const *position, real_vector3d const *direction, long ignore_object_index, short ignore_team_index, short maximum_target_count, struct aim_assist_target *targets)
{
	short target_count = 0;
	real distance = MAX(parameters->autoaim_distance, parameters->magnetism_distance);
	real angle = MAX(parameters->autoaim_angle, parameters->magnetism_angle);

	if (distance > 0.0f && angle > 0.0f)
	{
		real angle_sine = sine(angle);
		real angle_cosine = cosine(angle);
		short cluster_indices[MAXIMUM_CLUSTERS_PER_STRUCTURE];
		short cluster_count = structure_clusters_in_cone(position_cluster_index, position, direction, distance, angle_sine, angle_cosine, MAXIMUM_CLUSTERS_PER_STRUCTURE, cluster_indices);
		long object_indices[MAXIMUM_OBJECTS_PER_MAP];
		short object_count = objects_in_clusters_by_indices(FLAG(_object_class_collideable), cluster_count, cluster_indices, MAXIMUM_OBJECTS_PER_MAP, object_indices);
		short object_index_index;

		for (object_index_index = 0; object_index_index < object_count; object_index_index++)
		{
			long object_index = object_indices[object_index_index];

			target_count += find_aim_assist_targets_recursive(parameters, object_index, position, direction, distance, angle_sine, angle_cosine, ignore_object_index, ignore_team_index, maximum_target_count - target_count, &targets[target_count]);
			if (target_count >= maximum_target_count)
			{
				break;
			}
		}
	}

	return target_count;
}

boolean aim_assist(struct aim_assist_parameters const *parameters, real_point3d const *position, real_vector3d const *direction, long ignore_object_index, short ignore_team_index, struct aim_assist_target *target)
{
	boolean result = FALSE;

	if (scenario_leaf_index_from_point(position) != NONE)
	{
		short cluster_index = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->leaves, scenario_leaf_index_from_point(position) & LONG_MAX, struct structure_leaf)->cluster_index;

		if (cluster_index != NONE)
		{
			struct aim_assist_target targets[MAXIMUM_AIM_ASSIST_TARGETS];
			short target_count = find_aim_assist_targets(parameters, cluster_index, position, direction, ignore_object_index, ignore_team_index, MAXIMUM_AIM_ASSIST_TARGETS, targets);

			if (target_count > 0)
			{
				short target_index;

				qsort(targets, target_count, sizeof(struct aim_assist_target), compare_targets);

				for (target_index = 0; target_index < target_count; target_index++)
				{
					if (aim_assist_clear_line_of_sight(position, &targets[target_index].position, ignore_object_index, targets[target_index].object_index))
					{
						*target = targets[target_index];

						result = TRUE;
						break;
					}
				}
			}
		}
	}

	return result;
}

long player_aim_projectile(long player_index, real_point3d const *position, real_vector3d *direction)
{
	long target_object_index = NONE;
	struct player_datum *player = player_get(player_index);
	long unit_index = unit_get_aiming_unit_index(player->unit_index);
	struct aim_assist_parameters parameters;

	match_assert_valid_real_normal3d(THIS_FILE, 77, direction);

	global_current_collision_user = _collision_user_aim_assist;

	if (unit_get_aim_assist_parameters(unit_index, unit_get_zoom_level(unit_index), &parameters))
	{
		real_vector3d target_direction;
		real_vector3d collision_direction;
		real_point3d camera_position;
		real_vector3d camera_direction;
		real autoaim_level;

		director_camera_deterministic(player->unit_index, &camera_position, &camera_direction);
		target_direction = *direction;
		autoaim_level = 0.0f;

		{
			struct aim_assist_target target;

			if (aim_assist(&parameters, &camera_position, &camera_direction, player->unit_index, player->team_index, &target))
			{
				vector_from_points3d(position, &target.position, &target_direction);

				if (normalize3d(&target_direction) == 0.0f)
				{
					target_direction = *direction;
				}

				autoaim_level = target.autoaim_level;
				target_object_index = target.object_index;
			}
		}

		{
			struct unit_datum *unit = unit_get(unit_index);
			real camera_to_unit_distance;
			real_vector3d camera_offset;
			real_vector3d ray_vector;
			struct collision_result collision;

			camera_to_unit_distance = distance3d(&unit->object.position, &camera_position);
			camera_offset = camera_direction;
			normalize3d(&camera_offset);
			scale_vector3d(&camera_offset, camera_to_unit_distance, &camera_offset);
			set_real_point3d(&camera_position, camera_position.x + camera_offset.i, camera_position.y + camera_offset.j, camera_position.z + camera_offset.k);

			scale_vector3d(&camera_direction, 128.0f, &ray_vector);
			collision_test_vector(_collision_test_for_projectiles_flags, &camera_position, &ray_vector, player->unit_index, &collision);
			vector_from_points3d(position, &collision.point, &collision_direction);

			if (normalize3d(&collision_direction) == 0.0f)
			{
				collision_direction = *direction;
			}

			fast_normals_interpolate(&collision_direction, &target_direction, autoaim_level, &ray_vector);
			pin_normal_to_cone3d(&ray_vector, direction, sine(parameters.deviation_angle), cosine(parameters.deviation_angle), direction);
		}
	}

	global_current_collision_user = _collision_user_unknown;

	player->aim_assist_unit_index = target_object_index;
	player->aim_assist_timestamp = game_time_get();

	return target_object_index;
}

long local_player_aim_assist(short local_player_index, real *autoaim_level, real *magnetism_level, real_euler_angles2d *angular_position, real_euler_angles2d *angular_velocity)
{
	long target_object_index = NONE;
	short perspective = director_get_perspective(local_player_index);

	*autoaim_level = 0.0f;
	*magnetism_level = 0.0f;
	set_real_euler_angles2d(angular_position, 0.0f, 0.0f);
	set_real_euler_angles2d(angular_velocity, 0.0f, 0.0f);

	if (perspective == _director_perspective_first_person || perspective == _director_perspective_third_person)
	{
		struct player_datum *player = player_get(local_player_get_player_index(local_player_index));
		long unit_index = unit_get_aiming_unit_index(player->unit_index);
		struct aim_assist_parameters parameters;

		if (unit_get_aim_assist_parameters(unit_index, player_control_get_zoom_level(local_player_index), &parameters))
		{
			struct observer_result const *camera = observer_get_camera(local_player_index);
			struct aim_assist_target target;

			if (aim_assist(&parameters, &camera->position, &camera->forward, unit_index, player->team_index, &target))
			{
				real_vector3d velocity;
				real_vector3d target_velocity;
				real_vector3d target_relative;

				*autoaim_level = target.autoaim_level;
				*magnetism_level = target.magnetism_level;

				euler_angles2d_from_vector3d(angular_position, &target.vector);

				object_get_velocities(player->unit_index, &velocity, NULL);
				object_get_velocities(target.object_index, &target_velocity, NULL);
				subtract_vectors3d(&target_velocity, &velocity, &target_relative);

				{
					real_vector3d const *p = &target.vector;
					real_vector3d const *v = &target_relative;
					real rr = p->i * p->i + p->j * p->j;
					real r = square_root(rr);

					angular_velocity->yaw = (p->i * v->j - p->j * v->i) / rr;
					angular_velocity->pitch = (r * v->k - p->k / r * (p->i * v->i + p->j * v->j)) / (p->k * p->k + rr);
				}

				target_object_index = target.object_index;
			}
		}
	}

	return target_object_index;
}
