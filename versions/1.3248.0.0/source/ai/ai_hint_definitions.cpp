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

static bool ai_hint_find_root_entry_matrix(long unit_index, string_id mode_name, string_id state_name, real_point3d const *anchor_point, real_vector3d const *anchor_alignment, real_matrix4x3 *world_root_matrix);
void render_hoist_hints(long object_index, dword flags, bool active_only);
void render_vault_hints(long object_index, dword flags, bool active_only);
void render_mount_hints(long object_index, dword flags, bool active_only);

#ifdef TAG_BUILD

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

void render_arrow(real_point3d *point, real_vector3d *vector, real length, real_argb_color const *color);

void render_arrow(real_point3d *point0, real_point3d *point1, real_argb_color const *color);

void user_hint_render_point(user_hint_point *point)
{
	real_point3d world_point;
	ai_point_get_position(&point->point, &world_point);
	render_debug_sphere(true, &world_point, 0.06f, global_real_argb_blue);
	render_debug_string_at_point(&world_point, "point", global_real_argb_blue);
}

void user_hint_render_ray(user_hint_ray *ray)
{
	real_point3d world_point;
	ai_point_get_position(&ray->point, &world_point);
	render_debug_sphere(true, &world_point, 0.06f, global_real_argb_blue);
	render_arrow(&world_point, &ray->vector, 1.0f, global_real_argb_blue);
	render_debug_string_at_point(&world_point, "ray", global_real_argb_blue);
}

void user_hint_render_line_segment(user_hint_line_segment *line_segment)
{
	real_point3d world_point0;
	real_point3d world_point1;
	ai_point_get_position(&line_segment->point0, &world_point0);
	ai_point_get_position(&line_segment->point1, &world_point1);
	render_debug_sphere(true, &world_point0, 0.06f, global_real_argb_blue);
	render_debug_sphere(true, &world_point1, 0.06f, global_real_argb_blue);
	render_debug_line(true, &world_point0, &world_point1, global_real_argb_yellow);
	{
		real_point3d guide_point;
		if (world_point0.z < world_point1.z)
		{
			guide_point = world_point0;
			guide_point.z = world_point1.z;
			render_debug_line(true, &world_point0, &guide_point, global_real_argb_white);
		}
		else
		{
			guide_point = world_point1;
			guide_point.z = world_point0.z;
			render_debug_line(true, &world_point1, &guide_point, global_real_argb_white);
		}
	}
}

void user_hint_render_parallelogram(user_hint_parallelogram *parallelogram)
{
	real_point3d wp0;
	real_point3d wp1;
	real_point3d wp2;
	real_point3d wp3;
	real_point3d mean;
	ai_point_get_position(&parallelogram->point0, &wp0);
	ai_point_get_position(&parallelogram->point1, &wp1);
	ai_point_get_position(&parallelogram->point2, &wp2);
	ai_point_get_position(&parallelogram->point3, &wp3);
	render_debug_sphere(true, &wp0, 0.06f, global_real_argb_blue);
	render_debug_sphere(true, &wp1, 0.06f, global_real_argb_blue);
	render_debug_sphere(true, &wp2, 0.06f, global_real_argb_blue);
	render_debug_sphere(true, &wp3, 0.06f, global_real_argb_blue);
	render_debug_line(true, &wp0, &wp1, global_real_argb_blue);
	render_debug_line(true, &wp2, &wp3, global_real_argb_blue);
	render_arrow(&wp0, &wp2, global_real_argb_yellow);
	render_arrow(&wp1, &wp3, global_real_argb_yellow);
	add_vectors3d((real_vector3d const *)&wp0, (real_vector3d const *)&wp1, (real_vector3d *)&mean);
	add_vectors3d((real_vector3d const *)&mean, (real_vector3d const *)&wp2, (real_vector3d *)&mean);
	add_vectors3d((real_vector3d const *)&mean, (real_vector3d const *)&wp3, (real_vector3d *)&mean);
	scale_vector3d((real_vector3d const *)&mean, 0.25f, (real_vector3d *)&mean);
	render_debug_string_at_point(&mean, "parallelogram", global_real_argb_blue);
}

void render_flight_hint(user_flight_hint *flight_hint)
{
	for (short point_index = 0; point_index < flight_hint->points.count; point_index++)
	{
		real_point3d *flight_point0 = &TAG_BLOCK_GET_ELEMENT(&flight_hint->points, point_index, user_hint_flight_point)->point;
		if (point_index < flight_hint->points.count - 1)
		{
			real_point3d *flight_point1 = &TAG_BLOCK_GET_ELEMENT(&flight_hint->points, point_index + 1, user_hint_flight_point)->point;
			render_debug_line(true, flight_point0, flight_point1, global_real_argb_yellow);
		}
		render_debug_point(true, flight_point0, 0.1f, global_real_argb_yellow);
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
