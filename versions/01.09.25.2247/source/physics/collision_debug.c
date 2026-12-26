/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_debug.h"
#include "physics/collision_features.h"
#include "physics/collision_model_definitions.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\physics\\collision_debug.c"

enum
{
	COLLISION_DEBUG_SPRAY_ROWS = 30,
	COLLISION_DEBUG_SPRAY_COLUMNS = 40,
	COLLISION_DEBUG_SPRAY_COUNT = COLLISION_DEBUG_SPRAY_ROWS * COLLISION_DEBUG_SPRAY_COLUMNS,

	MAXIMUM_COLLISION_DEBUG_MOVE_COLLISIONS = 14,

	NUMBER_OF_COLLISION_DEBUG_CUBE_VERTICES = 8
};

/* ---------- globals */

boolean collision_debug;
boolean collision_debug_spray;
boolean collision_debug_features;
boolean collision_debug_repeat;

boolean collision_debug_flag_front_facing_surfaces = TRUE;
boolean collision_debug_flag_back_facing_surfaces;
boolean collision_debug_flag_ignore_two_sided_surfaces;
boolean collision_debug_flag_ignore_invisible_surfaces = TRUE;
boolean collision_debug_flag_ignore_breakable_surfaces;
boolean collision_debug_flag_structure = TRUE;
boolean collision_debug_flag_media = TRUE;
boolean collision_debug_flag_objects = TRUE;
boolean collision_debug_flag_objects_bipeds;
boolean collision_debug_flag_objects_vehicles;
boolean collision_debug_flag_objects_weapons;
boolean collision_debug_flag_objects_equipment;
boolean collision_debug_flag_objects_projectiles;
boolean collision_debug_flag_objects_scenery;
boolean collision_debug_flag_objects_machines;
boolean collision_debug_flag_objects_controls;
boolean collision_debug_flag_objects_light_fixtures;
boolean collision_debug_flag_objects_placeholders;
boolean collision_debug_flag_try_to_keep_location_valid;
boolean collision_debug_flag_skip_passthrough_bipeds;
boolean collision_debug_flag_use_vehicle_physics;

real_point3d collision_debug_point;
real_vector3d collision_debug_vector;
real_point3d collision_debug_center;
real collision_debug_radius;
real collision_debug_length = 100.0f;
real collision_debug_width = 0.0f;
real collision_debug_height = 0.0f;
long collision_debug_ignore_object_index = NONE;
unsigned long collision_debug_flags;

boolean collision_debug_phantom_bsp = FALSE;
boolean collision_debug_phantom_bsp_found = FALSE;
real_point3d collision_debug_phantom_bsp_point;

/* ---------- public code */

void collision_debug_render(void)
{
	unsigned long flags;
	long ignore_object_index;
	real_point3d point;
	real_vector3d vector;

	collision_log_begin_user(THIS_FILE, 76, _collision_user_debugging);

	if (collision_debug || collision_debug_spray || collision_debug_features || collision_debug_phantom_bsp)
	{
		flags = 0;
		SET_FLAG(flags, _collision_test_front_facing_surfaces_bit, collision_debug_flag_front_facing_surfaces);
		SET_FLAG(flags, _collision_test_back_facing_surfaces_bit, collision_debug_flag_back_facing_surfaces);
		SET_FLAG(flags, _collision_test_ignore_two_sided_surfaces_bit, collision_debug_flag_ignore_two_sided_surfaces);
		SET_FLAG(flags, _collision_test_ignore_invisible_surfaces_bit, collision_debug_flag_ignore_invisible_surfaces);
		SET_FLAG(flags, _collision_test_ignore_breakable_surfaces_bit, collision_debug_flag_ignore_breakable_surfaces);
		SET_FLAG(flags, _collision_test_structure_bit, collision_debug_flag_structure);
		SET_FLAG(flags, _collision_test_media_bit, collision_debug_flag_media);
		SET_FLAG(flags, _collision_test_objects_bit, collision_debug_flag_objects);
		SET_FLAG(flags, _collision_test_objects_bipeds_bit, collision_debug_flag_objects_bipeds);
		SET_FLAG(flags, _collision_test_objects_vehicles_bit, collision_debug_flag_objects_vehicles);
		SET_FLAG(flags, _collision_test_objects_weapons_bit, collision_debug_flag_objects_weapons);
		SET_FLAG(flags, _collision_test_objects_equipment_bit, collision_debug_flag_objects_equipment);
		SET_FLAG(flags, _collision_test_objects_projectiles_bit, collision_debug_flag_objects_projectiles);
		SET_FLAG(flags, _collision_test_objects_scenery_bit, collision_debug_flag_objects_scenery);
		SET_FLAG(flags, _collision_test_objects_machines_bit, collision_debug_flag_objects_machines);
		SET_FLAG(flags, _collision_test_objects_controls_bit, collision_debug_flag_objects_controls);
		SET_FLAG(flags, _collision_test_objects_light_fixtures_bit, collision_debug_flag_objects_light_fixtures);
		SET_FLAG(flags, _collision_test_objects_placeholders_bit, collision_debug_flag_objects_placeholders);
		SET_FLAG(flags, _collision_test_try_to_keep_location_valid_bit, collision_debug_flag_try_to_keep_location_valid);
		SET_FLAG(flags, _collision_test_skip_passthrough_bipeds_bit, collision_debug_flag_skip_passthrough_bipeds);
		SET_FLAG(flags, _collision_test_use_vehicle_physics_bit, collision_debug_flag_use_vehicle_physics);

		if (collision_debug_flags)
		{
			flags = collision_debug_flags;
		}

		if (!collision_debug_repeat)
		{
			collision_debug_ignore_object_index = local_player_get_player_index(render.local_player_index) == NONE ?
				NONE : player_get(local_player_get_player_index(render.local_player_index))->unit_index;
			collision_debug_point = render.camera.position;
			collision_debug_vector = render.camera.forward;
		}

		point = collision_debug_point;
		vector = collision_debug_vector;
		scale_vector3d(&vector, fabs(collision_debug_length), &vector);
		ignore_object_index = collision_debug_ignore_object_index;
	}

	if (collision_debug_phantom_bsp)
	{
		struct collision_bsp_test_vector_result result;

		if (collision_bsp_test_vector(flags, global_collision_bsp_get(), MAXIMUM_BREAKABLE_SURFACES_PER_MAP, breakable_surface_flags_get(), &point, &vector, 1.0f, &result))
		{
			real_point3d collision_point;
			struct collision_feature_list features;

			point_from_line3d(&point, &vector, result.t, &collision_point);
			if (!collision_get_features_in_sphere(flags, &collision_point, 0.01f, 0.0f, 0.01f, ignore_object_index, &features))
			{
				collision_debug_phantom_bsp_found = TRUE;
				collision_debug_phantom_bsp_point = collision_point;
			}
		}

		if (collision_debug_phantom_bsp_found)
		{
			real theta = fmod(game_time_get() * 1.0f * _pi / 30.0f, 2.0f * _pi);
			real phi = fmod(game_time_get() * -0.7f * _pi / 30.0f, 2.0f * _pi);
			real_point3d rotated_points[NUMBER_OF_COLLISION_DEBUG_CUBE_VERTICES];
			real rho = fmod(game_time_get() * 1.4f * _pi / 30.0f, 2.0f * _pi);
			real_matrix4x3 rotation_matrix;
			static real_vector3d const cube_vectors[NUMBER_OF_COLLISION_DEBUG_CUBE_VERTICES] =
			{
				{ -1.0f, -1.0f, -1.0f },
				{ -1.0f, -1.0f, 1.0f },
				{ -1.0f, 1.0f, -1.0f },
				{ -1.0f, 1.0f, 1.0f },
				{ 1.0f, -1.0f, -1.0f },
				{ 1.0f, -1.0f, 1.0f },
				{ 1.0f, 1.0f, -1.0f },
				{ 1.0f, 1.0f, 1.0f }
			};
			short index;

			render_debug_string_at_point(TRUE, &collision_debug_phantom_bsp_point, "phantom bsp", global_real_argb_pink);
			matrix4x3_rotation_from_angles(&rotation_matrix, theta, phi, rho);

			for (index = 0; index < NUMBER_OF_COLLISION_DEBUG_CUBE_VERTICES; index++)
			{
				real_vector3d cube_vector;

				matrix4x3_transform_vector(&rotation_matrix, &cube_vectors[index], &cube_vector);
				point_from_line3d(&collision_debug_phantom_bsp_point, &cube_vector, 0.15f, &rotated_points[index]);
			}

			render_debug_line(TRUE, &rotated_points[0], &rotated_points[1], global_real_argb_pink);
			render_debug_line(TRUE, &rotated_points[1], &rotated_points[3], global_real_argb_pink);
			render_debug_line(TRUE, &rotated_points[3], &rotated_points[2], global_real_argb_pink);
			render_debug_line(TRUE, &rotated_points[2], &rotated_points[0], global_real_argb_pink);
			render_debug_line(TRUE, &rotated_points[4], &rotated_points[5], global_real_argb_pink);
			render_debug_line(TRUE, &rotated_points[5], &rotated_points[7], global_real_argb_pink);
			render_debug_line(TRUE, &rotated_points[7], &rotated_points[6], global_real_argb_pink);
			render_debug_line(TRUE, &rotated_points[6], &rotated_points[4], global_real_argb_pink);
			render_debug_line(TRUE, &rotated_points[0], &rotated_points[4], global_real_argb_pink);
			render_debug_line(TRUE, &rotated_points[1], &rotated_points[5], global_real_argb_pink);
			render_debug_line(TRUE, &rotated_points[2], &rotated_points[6], global_real_argb_pink);
			render_debug_line(TRUE, &rotated_points[3], &rotated_points[7], global_real_argb_pink);
		}
	}

	if (collision_debug)
	{
		if (collision_debug_length <= 0.0f)
		{
			add_vectors3d((real_vector3d *)&point, &vector, (real_vector3d *)&point);
			if (collision_debug_width <= 0.0f)
			{
				if (collision_test_point(flags, &point, ignore_object_index))
				{
					render_debug_point(TRUE, &point, 0.1f, global_real_argb_red);
				}
				else
				{
					render_debug_point(TRUE, &point, 0.1f, global_real_argb_green);
				}
			}
			else
			{
				if (collision_test_sphere(&point, collision_debug_width, ignore_object_index))
				{
					render_debug_sphere(TRUE, &point, collision_debug_width, global_real_argb_red);
				}
				else
				{
					render_debug_sphere(TRUE, &point, collision_debug_width, global_real_argb_green);
				}
			}
		}
		else if (collision_debug_width <= 0.0f)
		{
			struct collision_result collision;

			if (collision_test_vector(flags, &point, &vector, ignore_object_index, &collision))
			{
				struct collision_bsp const *bsp = NULL;
				real_matrix4x3 const *matrix = NULL;

				render_debug_vector(TRUE, &point, &vector, collision.t, global_real_argb_red);
				render_debug_point(TRUE, &collision.point, 0.125f, global_real_argb_red);
				render_debug_vector(TRUE, &collision.point, &collision.plane.n, 0.25f, global_real_argb_red);

				if (collision.type == _collision_result_structure)
				{
					bsp = global_collision_bsp_get();
				}
				else if (collision.type == _collision_result_object && collision.node_index != NONE)
				{
					struct collision_model_instance instance;

					if (collision_model_instance_new(&instance, collision.object_index))
					{
						struct collision_node const *node = TAG_BLOCK_GET_ELEMENT(&instance.model->nodes, collision.node_index, struct collision_node);

						bsp = TAG_BLOCK_GET_ELEMENT(&node->bsps, collision.bsp_index, struct collision_bsp);
						matrix = &instance.matrices[collision.node_index];
					}
				}

				if (bsp)
				{
					struct collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, collision.surface_index, struct collision_surface);
					char string[2048];

					render_debug_collision_surface(bsp, collision.surface_index, matrix, global_real_argb_red);

					_snprintf(string, sizeof(string), "plane #%d%s|nsurface #%d%s%s%s%s|n%s|n%f degrees",
						surface->plane_designator & LONG_MAX,
						(surface->plane_designator & LONG_MIN) ? " negated" : "",
						collision.surface_index,
						TEST_FLAG(collision.flags, _collision_surface_two_sided_bit) ? " two-sided" : "",
						TEST_FLAG(collision.flags, _collision_surface_invisible_bit) ? " invisible" : "",
						TEST_FLAG(collision.flags, _collision_surface_climbable_bit) ? " climbable" : "",
						TEST_FLAG(collision.flags, _collision_surface_breakable_bit) ? " breakable" : "",
						material_get_name(collision.material_type),
						arccosine(collision.plane.n.k) * 57.295776f);
					render_debug_string(TRUE, string);
				}
			}
			else
			{
				render_debug_line(TRUE, &point, &collision.point, global_real_argb_green);
				render_debug_point(TRUE, &collision.point, 0.125f, global_real_argb_green);
			}
		}
		else
		{
			real_vector3d velocity;
			real_vector3d new_velocity;
			real_point3d new_position;
			struct collision_plane collisions[MAXIMUM_COLLISION_DEBUG_MOVE_COLLISIONS + 2];
			real_point3d position;
			short count;
			short index;

			position = point;
			velocity = vector;
			count = collision_debug_height <= 0.0f ?
				collision_move_sphere(flags, &position, &velocity, collision_debug_width, ignore_object_index, &new_position, &new_velocity, MAXIMUM_COLLISION_DEBUG_MOVE_COLLISIONS, collisions) :
				collision_move_pill(flags, &position, &velocity, collision_debug_height, collision_debug_width, ignore_object_index, &new_position, &new_velocity, MAXIMUM_COLLISION_DEBUG_MOVE_COLLISIONS, collisions);

			render_debug_vector(TRUE, &position, &velocity, 1.0f, global_real_argb_blue);
			match_assert(THIS_FILE, 297, count<=14);

			csmemmove(collisions + 1, collisions, sizeof(*collisions) * count);
			collisions[0].point = position;
			csmemset(&collisions[0].plane, 0, sizeof(collisions[0].plane));
			count += 1;
			collisions[count].point = new_position;
			csmemset(&collisions[count].plane, 0, sizeof(collisions[count].plane));
			count += 1;

			for (index = 0; index < count; index++)
			{
				render_debug_point(TRUE, &collisions[index].point, 0.0625f, global_real_argb_red);
				if (index > 0)
				{
					render_debug_line(TRUE, &collisions[index - 1].point, &collisions[index].point, global_real_argb_red);
				}
				render_debug_vector(TRUE, &collisions[index].point, &collisions[index].plane.n, 0.125f, global_real_argb_red);
			}

			render_debug_vector(TRUE, &new_position, &new_velocity, 1.0f, global_real_argb_green);
		}
	}

	if (collision_debug_spray)
	{
		if (collision_debug_length <= 0.0f)
		{
			real const range = 0.125f;
			real const delta = 0.0625f;
			real_point3d o;
			real_point3d p;

			point_from_line3d(&render.camera.position, &render.camera.forward, 2.0f, &o);
			for (p.z = o.z - range; p.z <= o.z + range; p.z += delta)
			{
				for (p.y = o.y - range; p.y <= o.y + range; p.y += delta)
				{
					for (p.x = o.x - range; p.x <= o.x + range; p.x += delta)
					{
						render_debug_point(TRUE, &p, delta,
							collision_test_point(flags, &p, NONE) ? global_real_argb_red : global_real_argb_green);
					}
				}
			}
		}
		else
		{
			static real_vector3d saved_normals[COLLISION_DEBUG_SPRAY_ROWS][COLLISION_DEBUG_SPRAY_COLUMNS] = { 0 };
			static real_point3d saved_points[COLLISION_DEBUG_SPRAY_ROWS][COLLISION_DEBUG_SPRAY_COLUMNS] = { 0 };
			static unsigned long saved_flags[BIT_VECTOR_SIZE_IN_LONGS(COLLISION_DEBUG_SPRAY_COUNT)] = { 0 };

			short x, y;

			if (!collision_debug_repeat)
			{
				real_vector3d i;
				real_vector3d j;
				real_vector3d k;

				{
					real_rectangle2d bounds;

					render_frustum_get_projection_bounds(&render.frustum, &bounds);

					set_real_vector3d(&i, (bounds.x1 - bounds.x0) * collision_debug_length / COLLISION_DEBUG_SPRAY_COLUMNS, 0.0f, 0.0f);
					set_real_vector3d(&j, 0.0f, (bounds.y1 - bounds.y0) * collision_debug_length / COLLISION_DEBUG_SPRAY_ROWS, 0.0f);
					set_real_vector3d(&k, collision_debug_length * bounds.x0, collision_debug_length * bounds.y0, -collision_debug_length);

					matrix4x3_transform_vector(&render.frustum.view_to_world, &i, &i);
					matrix4x3_transform_vector(&render.frustum.view_to_world, &j, &j);
					matrix4x3_transform_vector(&render.frustum.view_to_world, &k, &k);
				}

				for (y = 0; y < COLLISION_DEBUG_SPRAY_ROWS; y++)
				{
					for (x = 0; x < COLLISION_DEBUG_SPRAY_COLUMNS; x++)
					{
						struct collision_result result;
						real_vector3d v;

						v.i = x * i.i + k.i + y * j.i;
						v.j = x * i.j + k.j + y * j.j;
						v.k = x * i.k + k.k + y * j.k;
						if (collision_test_vector(flags, &render.camera.position, &v, ignore_object_index, &result))
						{
							BIT_VECTOR_SET_FLAG(saved_flags, y * COLLISION_DEBUG_SPRAY_COLUMNS + x, TRUE);
							saved_points[y][x] = result.point;
							saved_normals[y][x] = result.plane.n;
						}
						else
						{
							BIT_VECTOR_SET_FLAG(saved_flags, y * COLLISION_DEBUG_SPRAY_COLUMNS + x, FALSE);
						}
					}
				}
			}

			for (y = 0; y < COLLISION_DEBUG_SPRAY_ROWS; y++)
			{
				for (x = 0; x < COLLISION_DEBUG_SPRAY_COLUMNS; x++)
				{
					if (BIT_VECTOR_TEST_FLAG(saved_flags, y * COLLISION_DEBUG_SPRAY_COLUMNS + x))
					{
						render_debug_point(TRUE, &saved_points[y][x], 0.03125f, global_real_argb_red);
						render_debug_vector(TRUE, &saved_points[y][x], &saved_normals[y][x], 0.0625f, global_real_argb_red);
					}
				}
			}
		}
	}

	if (collision_debug_features)
	{
		struct collision_feature_list features;

		if (collision_get_features_in_sphere(flags, &collision_debug_center, collision_debug_radius, collision_debug_height, collision_debug_width, collision_debug_ignore_object_index, &features))
		{
			render_debug_collision_features(&features);
		}
	}

	collision_log_end_user(THIS_FILE, 444);
}
