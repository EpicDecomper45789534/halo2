#include "mcc/vista.h"

/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_reference_frame.h"
#include "ai/character_definitions.h"
#include "ai/path.h"
#include "ai/sector.h"
#include "ai/sector_environment_objects.h"
#include "ai/sector_geometry.h"
#include "ai/zone.h"
#include "game/game_globals.h"
#include "items/projectiles.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/collision_models.h"
#include "physics/collisions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_animation.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\ai_hint_definitions.cpp"

enum
{
	_user_hint_well_point_jump = 0,
	_user_hint_well_point_climb,
	_user_hint_well_point_hoist,
	k_user_hint_well_point_type_count
};

enum
{
	k_max_object_hint_markers = 32
};

#ifdef TAG_BUILD
#define CLIMB_HINT_COLLISION_FLAGS 0x84000D

enum
{
	_user_hint_bidirectional_bit = 0,
	_user_hint_closed_bit
};

enum
{
	k_max_points_per_flight_hint = 10,
	k_max_flight_hints_per_bsp = 50
};
#endif

#ifdef TAG_BUILD
struct user_hint_jump
{
	word flags;
	short geometry_index;
	short force_jump_height;
	word control_flags;
};

struct user_hint_climb
{
	word flags;
	short geometry_index;
};

struct user_hint_point_v1
{
	real_point3d point;
};

struct user_hint_ray_v1
{
	real_point3d point;
	real_vector3d vector;
};

struct user_hint_line_segment_v1
{
	long flags;
	real_point3d point0;
	real_point3d point1;
};

struct user_hint_parallelogram_v1
{
	long flags;
	real_point3d point0;
	real_point3d point1;
	real_point3d point2;
	real_point3d point3;
};

struct pathfinding_hint_data_v1
{
	short type;
	union
	{
		struct
		{
			long unknown0;
			hint_intersection_data data;
		} intersection;

		struct
		{
			byte unknown0[0x34];
			word destination_sector_index;
		} jump;

		struct
		{
			word sector_index;
			byte unknown2[0x1A];
			short mode;
		} climb;

		long unknown4[21];
	};
	short next_hint;
};
#endif

/* ---------- prototypes */

bool ai_hint_get_hoist_height(short height_index, real *min, real *max);
bool ai_hint_get_vault_height(short height_index, real *min, real *max);
static bool ai_hint_find_closest_point(object_marker *marker, real_point3d const *point, real radius, real_point3d *result);
static bool ai_hint_find_root_entry_matrix(long unit_index, string_id mode_name, string_id state_name, real_point3d const *anchor_point, real_vector3d const *anchor_alignment, real_matrix4x3 *world_root_matrix);
static void render_hoist_hints(long object_index, dword flags, bool active_only);
static void render_vault_hints(long object_index, dword flags, bool active_only);
static void render_mount_hints(long object_index, dword flags, bool active_only);

#ifdef TAG_BUILD
bool create_jump_hints(pathfinding_data *pf_data, collision_bsp *bsp, user_hint_parallelogram *parallelogram, char const *name, real_vector3d const *normal0, real_vector3d const *normal1, unsigned long const *jump_height_flags, bool magic_lift, bool report_errors);
bool create_climb_hints(pathfinding_data *pf_data, collision_bsp *bsp, user_hint_line_segment *line_segment, char const *name, real_vector3d const *normal0, real_vector3d const *normal1, bool report_errors);
static bool climb_hint_find_wall_normal(real_point3d const *start, real_vector3d const *surface_normal, real_vector3d const *direction, real_vector3d const *vector, real_vector3d *normal, real distance);

/* sector_analysis.cpp and sector_geometry.cpp */
bool sector_is_perch(pathfinding_data *pf_data, firing_position_definition *firing_position, long sector_index);
bool sector_test_ray(pathfinding_data const *pf_data, real_point3d const *start, long sector_index, real_vector3d const *direction, real distance, path_collision_result *result, long *next_sector_index_ref);

/* sector_environment_objects.cpp */
bool test_environment_object(scenario *scenario, short index, long runtime_object_index, long bsp_index, short *policy_out, collision_model_bsp_iterator *iterator);
#endif

/* ---------- tag definitions */

#ifdef TAG_BUILD

extern enum_definition character_jump_height_enum;
extern char const *character_jump_height_enum_strings[];
extern char const *object_ai_size_enum_strings[];

static bool translate_user_hint_point_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool translate_user_hint_ray_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool translate_user_hint_line_segment_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool translate_user_hint_parallelogram_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool translate_pathfinding_hint_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool translate_pathfinding_hint_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool translate_pathfinding_hint_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

/* whether an actor climbs or jumps to this point */

/* cuts the two rails of a jump at the borders of the sectors, and leaves a hint for each pair of sectors */

/* follows the wall from the lower to the upper end of the line, and leaves a hint in every sector on the way */

#endif

bool ai_hint_marker_valid(object_marker *marker)
{
	bool result = false;
	if (dot_product3d(&marker->matrix.forward, global_up3d) > 0.95f)
	{
		result = true;
	}
	return result;
}

short ai_hint_get_vault_markers(long object_index, object_marker *markers, short max_vault_hints, short movement_flags)
{
	short current_index = 0;
	if (TEST_BIT(movement_flags, _movement_hint_vault_step_bit))
	{
		current_index = object_get_markers_by_string_id(object_index, _string_id_hint_vault_step, &markers[current_index], max_vault_hints - current_index);
	}
	if (current_index < max_vault_hints && TEST_BIT(movement_flags, _movement_hint_vault_crouch_bit))
	{
		current_index += object_get_markers_by_string_id(object_index, _string_id_hint_vault_crouch, &markers[current_index], max_vault_hints - current_index);
	}
	return current_index;
}

short ai_hint_get_mount_markers(long object_index, object_marker *markers, short max_mount_hints, short movement_flags)
{
	short current_index = 0;
	if (TEST_BIT(movement_flags, _movement_hint_mount_step_bit))
	{
		current_index = object_get_markers_by_string_id(object_index, _string_id_hint_mount_step, &markers[current_index], max_mount_hints - current_index);
	}
	if (current_index < max_mount_hints)
	{
		if (TEST_BIT(movement_flags, _movement_hint_mount_crouch_bit))
		{
			current_index += object_get_markers_by_string_id(object_index, _string_id_hint_mount_crouch, &markers[current_index], max_mount_hints - current_index);
		}
		if (current_index < max_mount_hints && TEST_BIT(movement_flags, _movement_hint_mount_stand_bit))
		{
			current_index += object_get_markers_by_string_id(object_index, _string_id_hint_mount_stand, &markers[current_index], max_mount_hints - current_index);
		}
	}
	return current_index;
}

short ai_hint_get_hoist_markers(long object_index, object_marker *markers, short max_hoist_hints, short movement_flags)
{
	short current_index = 0;
	if (TEST_BIT(movement_flags, _movement_hint_hoist_crouch_bit))
	{
		current_index += object_get_markers_by_string_id(object_index, _string_id_hint_hoist_crouch, &markers[current_index], max_hoist_hints - current_index);
	}
	if (current_index < max_hoist_hints && TEST_BIT(movement_flags, _movement_hint_hoist_stand_bit))
	{
		current_index += object_get_markers_by_string_id(object_index, _string_id_hint_hoist_stand, &markers[current_index], max_hoist_hints - current_index);
	}
	return current_index;
}

static bool ai_hint_find_root_entry_matrix(long unit_index, string_id mode_name, string_id state_name, real_point3d const *anchor_point, real_vector3d const *anchor_alignment, real_matrix4x3 *world_root_matrix)
{
	bool result = false;
	real_matrix4x3 root_animation_matrix;
	if (unit_animation_build_root_matrix_by_seat_and_state(unit_index, mode_name, state_name, false, 3, &root_animation_matrix))
	{
		real_matrix4x3 anchor_matrix;
		matrix4x3_from_point_and_vectors(&anchor_matrix, anchor_point, anchor_alignment, global_up3d);
		matrix4x3_multiply(&anchor_matrix, &root_animation_matrix, world_root_matrix);
		result = true;
	}
	return result;
}

bool ai_hint_find_pill_entry_point(long actor_index, string_id mode_name, string_id state_name, string_id exiting_mode_name, string_id exiting_state_name, real_point3d const *anchor_point, real_vector3d const *anchor_alignment, real_point3d *point_ref, ai_point3d *ai_point_ref, real_vector3d *alignment_ref, long *sector_ref)
{
	bool result = false;
	real_matrix4x3 world_root_matrix;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	if (ai_hint_find_root_entry_matrix(actor->meta.unit_index, mode_name, state_name, anchor_point, anchor_alignment, &world_root_matrix))
	{
		real_matrix4x3 pose_matrix;
		if (unit_animation_build_root_matrix_by_seat_and_state(actor->meta.unit_index, exiting_mode_name, exiting_state_name, false, 3, &pose_matrix))
		{
			real_matrix4x3 inverse_pose_matrix;
			real_matrix4x3 result_matrix;
			matrix4x3_inverse(&pose_matrix, &inverse_pose_matrix);
			matrix4x3_multiply(&world_root_matrix, &inverse_pose_matrix, &result_matrix);
			if (point_ref)
			{
				*point_ref = result_matrix.position;
			}
			if (alignment_ref)
			{
				*alignment_ref = result_matrix.forward;
			}
			if (ai_point_ref || sector_ref)
			{
				long sector = sector_index_from_point(global_pathfinding_data_get(), &result_matrix.position, ai_point_ref);
				if (sector_ref)
				{
					*sector_ref = sector;
				}
			}
			result = true;
		}
	}
	return result;
}

bool ai_hint_find_root_entry_point(long actor_index, string_id mode_name, string_id state_name, real_point3d const *anchor_point, real_vector3d const *anchor_alignment, real_point3d *point_ref, ai_point3d *ai_point_ref, real_vector3d *alignment_ref, long *sector_ref)
{
	bool result = false;
	if (actor_index != NONE)
	{
		real_matrix4x3 world_matrix;
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		if (ai_hint_find_root_entry_matrix(actor->meta.unit_index, mode_name, state_name, anchor_point, anchor_alignment, &world_matrix))
		{
			if (point_ref)
			{
				*point_ref = world_matrix.position;
			}
			if (alignment_ref)
			{
				*alignment_ref = world_matrix.forward;
			}
			if (ai_point_ref || sector_ref)
			{
				long sector = sector_index_from_point(global_pathfinding_data_get(), &world_matrix.position, ai_point_ref);
				if (sector_ref)
				{
					*sector_ref = sector;
				}
			}
			result = true;
		}
	}
	else
	{
		if (point_ref)
		{
			*point_ref = *anchor_point;
		}
		if (alignment_ref)
		{
			*alignment_ref = *anchor_alignment;
		}
		if (sector_ref || ai_point_ref)
		{
			long sector = sector_index_from_point(global_pathfinding_data_get(), anchor_point, ai_point_ref);
			if (sector_ref)
			{
				*sector_ref = sector;
			}
		}
		result = true;
	}
	return result;
}

static void render_hoist_hints(long object_index, dword flags, bool active_only)
{
	object_marker markers[k_max_object_hint_markers];
	short num_hoists = ai_hint_get_hoist_markers(object_index, markers, NUMBEROF(markers), (short)flags);
	for (short hoist_index = 0; hoist_index < num_hoists; hoist_index++)
	{
		object_marker *current = &markers[hoist_index];
		if (!active_only || ai_hint_marker_valid(current))
		{
			real_point3d point;
			point_from_line3d(&current->matrix.position, &current->matrix.forward, 0.01f, &point);
			render_debug_vector(true, &point, &current->matrix.forward, 0.2f, global_real_argb_red);
			render_debug_vector(true, &point, &current->matrix.up, current->radius, global_real_argb_blue);
			point_from_line3d(&point, &current->matrix.up, (current->radius / 2.0f), &point);
			render_debug_string_at_point(&point, "H", global_real_argb_blue);
		}
	}
}

static void render_vault_hints(long object_index, dword flags, bool active_only)
{
	object_marker markers[k_max_object_hint_markers];
	short num_vaults = ai_hint_get_vault_markers(object_index, markers, NUMBEROF(markers), (short)flags);
	for (short vault_index = 0; vault_index < num_vaults; vault_index++)
	{
		object_marker *current = &markers[vault_index];
		if (!active_only || ai_hint_marker_valid(current))
		{
			real_point3d point;
			point_from_line3d(&current->matrix.position, &current->matrix.forward, 0.01f, &point);
			render_debug_vector(true, &point, &current->matrix.forward, 0.2f, global_real_argb_red);
			render_debug_vector(true, &point, &current->matrix.up, current->radius, global_real_argb_green);
			point_from_line3d(&point, &current->matrix.up, (current->radius / 2.0f), &point);
			render_debug_string_at_point(&point, "V", global_real_argb_green);
		}
	}
}

static void render_mount_hints(long object_index, dword flags, bool active_only)
{
	object_marker markers[k_max_object_hint_markers];
	short num_mounts = ai_hint_get_mount_markers(object_index, markers, NUMBEROF(markers), (short)flags);
	for (short mount_index = 0; mount_index < num_mounts; mount_index++)
	{
		object_marker *current = &markers[mount_index];
		if (!active_only || ai_hint_marker_valid(current))
		{
			real_point3d point;
			point_from_line3d(&current->matrix.position, &current->matrix.forward, 0.01f, &point);
			render_debug_vector(true, &point, &current->matrix.forward, 0.2f, global_real_argb_red);
			render_debug_vector(true, &point, &current->matrix.up, current->radius, global_real_argb_orange);
			point_from_line3d(&point, &current->matrix.up, (current->radius / 2.0f), &point);
			render_debug_string_at_point(&point, "M", global_real_argb_orange);
		}
	}
}

void ai_render_object_hints(bool active_only)
{
	s_object_iterator iterator;
	dword flags = UNSIGNED_SHORT_MAX;
	object_iterator_begin(&iterator, _object_mask_unit | _object_mask_crate, 0);
	while (object_datum *object = object_iterator_next(&iterator))
	{
		render_hoist_hints(iterator.index, flags, active_only);
		render_vault_hints(iterator.index, flags, active_only);
		render_mount_hints(iterator.index, flags, active_only);
	}
}

#ifdef TAG_BUILD

/* the wall that is climbed: its normal, without the vertical part */

#endif // TAG_BUILD
