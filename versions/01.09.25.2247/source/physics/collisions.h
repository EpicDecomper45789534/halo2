#ifndef __COLLISIONS_H__
#define __COLLISIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "scenario/scenario.h"

/* ---------- constants */

/* collision_result.type, or NONE */
enum
{
	_collision_result_media = 0,
	_collision_result_mesh,
	_collision_result_structure,
	_collision_result_object,
	NUMBER_OF_COLLISION_RESULT_TYPES
};

/* What a test looks for. The object types follow e_object_type. */
enum
{
	_collision_test_front_facing_surfaces_bit = 0,
	_collision_test_back_facing_surfaces_bit,
	_collision_test_ignore_two_sided_surfaces_bit,
	_collision_test_ignore_invisible_surfaces_bit,
	_collision_test_ignore_breakable_surfaces_bit,
	_collision_test_structure_bit,
	_collision_test_media_bit,
	_collision_test_objects_bit,
	_collision_test_objects_first_type_bit,
	_collision_test_objects_bipeds_bit = _collision_test_objects_first_type_bit,
	_collision_test_objects_vehicles_bit,
	_collision_test_objects_weapons_bit,
	_collision_test_objects_equipment_bit,
	_collision_test_objects_garbage_bit,
	_collision_test_objects_projectiles_bit,
	_collision_test_objects_scenery_bit,
	_collision_test_objects_machines_bit,
	_collision_test_objects_controls_bit,
	_collision_test_objects_light_fixtures_bit,
	_collision_test_objects_placeholders_bit,
	_collision_test_objects_sound_scenery_bit,
	_collision_test_objects_last_type_bit = _collision_test_objects_sound_scenery_bit,
	_collision_test_try_to_keep_location_valid_bit,
	_collision_test_skip_passthrough_bipeds_bit,
	_collision_test_use_vehicle_physics_bit,
	NUMBER_OF_COLLISION_TEST_FLAGS
};

enum
{
	_collision_test_for_line_of_sight_flags =
		FLAG(_collision_test_front_facing_surfaces_bit) |
		FLAG(_collision_test_ignore_two_sided_surfaces_bit) |
		FLAG(_collision_test_ignore_invisible_surfaces_bit) |
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_objects_vehicles_bit) |
		FLAG(_collision_test_objects_scenery_bit) |
		FLAG(_collision_test_objects_machines_bit),

	_collision_test_objects_all_types_flags = 0xfff00,

	_collision_test_for_projectiles_flags =
		FLAG(_collision_test_front_facing_surfaces_bit) |
		FLAG(_collision_test_ignore_invisible_surfaces_bit) |
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_media_bit) |
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_try_to_keep_location_valid_bit),

	_collision_test_for_projectiles_fat_flags =
		FLAG(_collision_test_front_facing_surfaces_bit) |
		FLAG(_collision_test_ignore_invisible_surfaces_bit) |
		FLAG(_collision_test_objects_bit),

	_collision_test_for_vehicles_flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_objects_scenery_bit) |
		FLAG(_collision_test_objects_machines_bit),

	_collision_test_for_bipeds_living_flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_objects_bipeds_bit) |
		FLAG(_collision_test_objects_vehicles_bit) |
		FLAG(_collision_test_objects_scenery_bit) |
		FLAG(_collision_test_objects_machines_bit) |
		FLAG(_collision_test_skip_passthrough_bipeds_bit)
};

/* ---------- forward declarations */

struct collision_feature_list;

/* ---------- types */

/* object_index to bsp_index are those of an object. surface_index and plane_designator are those of the bsp that was hit. */
struct collision_result
{
	short type;
	struct location start_location;
	struct location location;
	real t;
	real_point3d point;
	real_plane3d plane;
	short material_type;
	long object_index;
	short region_index;
	short node_index;
	short bsp_index;
	long surface_index;
	long plane_designator;
	byte flags;
	byte breakable_surface_index;
	short material_index;
};

struct collision_plane
{
	real t;
	real_point3d point;
	real_plane3d plane;
	long object_index;
	long surface_index;
	byte flags;
	byte breakable_surface_index;
	short material_index;
};

/* ---------- prototypes */

boolean collision_test_point(unsigned long flags, real_point3d const *point, long ignore_object_index);
boolean collision_test_sphere(real_point3d const *center, real radius, long ignore_object_index);
boolean collision_test_vector(unsigned long flags, real_point3d const *point, real_vector3d const *vector, long ignore_object_index, struct collision_result *collision);
boolean collision_test_vector_exit(struct collision_result const *previous_collision, real_point3d const *point, real_vector3d const *vector, struct collision_result *exit_collision);
boolean collision_test_pill(unsigned long flags, real_point3d const *point, real_vector3d const *vector, real radius, long ignore_object_index, struct collision_result *collision);
boolean collision_test_pill_new(unsigned long flags, real_point3d const *point, real_vector3d const *vector, real radius, long ignore_object_index, struct collision_result *collision);
boolean collision_get_features_in_sphere(unsigned long flags, real_point3d const *center, real radius, real height, real width, long ignore_object_index, struct collision_feature_list *features);
short collision_move_point(real_point3d const *old_position, real_vector3d const *old_velocity, struct collision_feature_list const *features, real_point3d *new_position, real_vector3d *new_velocity, short maximum_collision_count, struct collision_plane *collisions);
short collision_move_pill(unsigned long flags, real_point3d const *old_position, real_vector3d const *old_velocity, real height, real width, long ignore_object_index, real_point3d *new_position, real_vector3d *new_velocity, short maximum_collision_count, struct collision_plane *collisions);
short collision_move_sphere(unsigned long flags, real_point3d const *old_position, real_vector3d const *old_velocity, real radius, long ignore_object_index, real_point3d *new_position, real_vector3d *new_velocity, short maximum_collision_count, struct collision_plane *collisions);
boolean collision_fix_pill(unsigned long flags, real_point3d const *old_position, real distance, real height, real width, long ignore_object_index, real_point3d *new_position);

/* ---------- inline code */

__inline boolean collision_test_line(unsigned long flags, real_point3d const *point0, real_point3d const *point1, long ignore_object_index, struct collision_result *collision)
{
	real_vector3d vector;

	vector_from_points3d(point0, point1, &vector);

	return collision_test_vector(flags, point0, &vector, ignore_object_index, collision);
}

/* ---------- globals */

extern boolean debug_collision_skip_objects;
extern boolean debug_collision_skip_vectors;

#endif
