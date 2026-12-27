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

/* ---------- prototypes */

bool ai_hint_get_hoist_height(short height_index, real *min, real *max);
bool ai_hint_get_vault_height(short height_index, real *min, real *max);
bool ai_hint_find_closest_point(object_marker *marker, real_point3d const *point, real radius, real_point3d *result);
static bool ai_hint_find_root_entry_matrix(long unit_index, string_id mode_name, string_id state_name, real_point3d const *anchor_point, real_vector3d const *anchor_alignment, real_matrix4x3 *world_root_matrix);
static void render_hoist_hints(long object_index, dword flags, bool active_only);
static void render_vault_hints(long object_index, dword flags, bool active_only);
void render_mount_hints(long object_index, dword flags, bool active_only);

/* ---------- tag definitions */

/* ---------- globals */

char const *g_jump_height_names[k_jump_height_count] =
{
	"down",
	"step",
	"crouch",
	"stand",
	"storey",
	"tower"
};

char const *g_hoist_height_names[k_jump_height_count] =
{
	"step",
	"crouch",
	"stand",
	NULL,
	NULL,
	NULL
};

/* ---------- code */

bool ai_hint_test_jump(real_point3d *point0, real_point3d *point1, real_point3d *point2, real_point3d *point3, short jump_height);

real ai_hint_get_jump_velocity(short height_index);

real ai_hint_get_max_jump_down_height(short height_index);

bool ai_hint_get_hoist_height(short height_index, real *min, real *max);

bool ai_hint_hoist_range_valid(real_point3d const *source, real_point3d const *target, special_movement const *movement);

bool ai_hint_get_vault_height(short height_index, real *min, real *max);

bool ai_hint_vault_range_valid(real_point3d const *source, real_point3d const *target, special_movement const *movement);

bool user_hint_get_maneuver_point(long actor_index, path_state *state, pathfinding_data const *pf_data, long hint_index, ai_point3d const *origin, long sector_index, ai_point3d *entry_point_reference, long *entry_sector_reference, ai_point3d *exit_point_reference, long *exit_sector_reference);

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

bool ai_hint_find_vault_marker(long actor_index, long object_index, real radius, object_marker *marker_ref, real_point3d *point_ref);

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

bool ai_hint_find_mount_marker(long actor_index, long object_index, real radius, object_marker *marker_ref, real_point3d *point_ref)
{
	bool result = false;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
	match_assert(THIS_FILE, 2742, marker_ref);
	if (movement_properties)
	{
		short num_markers = 0;
		real best_distance_sq = k_real_max;
		short best_marker_index = NONE;
		object_marker markers[k_max_object_hint_markers];
		num_markers = ai_hint_get_mount_markers(object_index, markers, NUMBEROF(markers), movement_properties->movement_hint_flags);
		for (short marker_index = 0; marker_index < num_markers; marker_index++)
		{
			if (ai_hint_marker_valid(&markers[marker_index]))
			{
				real temp_distance_sq = distance_squared3d(&markers[marker_index].matrix.position, &actor->input.position.body_position);
				if (temp_distance_sq < best_distance_sq)
				{
					best_distance_sq = temp_distance_sq;
					best_marker_index = marker_index;
				}
			}
		}
		if (best_marker_index != NONE)
		{
			*marker_ref = markers[best_marker_index];
			if (point_ref)
			{
				if (!ai_hint_find_closest_point(marker_ref, &actor->input.position.body_position, radius, point_ref))
				{
					*point_ref = marker_ref->matrix.position;
				}
			}
			result = true;
		}
	}
	return result;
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

bool ai_hint_find_hoist_marker(long actor_index, long object_index, real radius, object_marker *marker_ref, real_point3d *point_ref);

bool ai_hint_find_closest_point(object_marker *marker, real_point3d const *point, real radius, real_point3d *result)
{
	if (marker->radius > 0.0f)
	{
		real_vector3d v;
		vector_from_points3d(&marker->matrix.position, point, &v);
		real t = dot_product3d(&v, &marker->matrix.up);
		t = CLAMP(t, 0.0f, marker->radius);
		if (marker->radius > 2.0f * radius)
		{
			t = CLAMP(t, radius, marker->radius - radius);
		}
		else
		{
			t = CLAMP(t, 0.0f, marker->radius);
		}
		point_from_line3d(&marker->matrix.position, &marker->matrix.up, t, result);
	}
	else
	{
		*result = marker->matrix.position;
	}
	return true;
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

void render_arrow(real_point3d *point, real_vector3d *vector, real length, real_argb_color const *color)
{
	real_point3d center;
	for (short c = 1; c < 4; c++)
	{
		point_from_line3d(point, vector, length - (c * length) / 20.0f, &center);
		render_debug_sphere(true, &center, c * length / 40.0f, color);
	}
	render_debug_vector(true, point, vector, length, color);
}

void render_arrow(real_point3d *point0, real_point3d *point1, real_argb_color const *color)
{
	real_vector3d vector;
	vector_from_points3d(point0, point1, &vector);
	real length = normalize3d(&vector);
	render_arrow(point0, &vector, length, color);
}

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

void user_hint_render_polygon(user_hint_polygon *polygon);

void render_well_hint(user_hint_well *well);

void render_well_hints(pathfinding_data *pf_data);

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

void render_flight_hints(void);

void ai_render_user_hints(void);

void render_jump_hint(pathfinding_data *pf_data, long hint_index);

void render_climb_hint(pathfinding_data *pf_data, long hint_index);

void render_hoist_hint(pathfinding_data *pf_data, long hint_index);

void ai_render_hints(void);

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

void render_mount_hints(long object_index, dword flags, bool active_only)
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

void ai_render_object_properties(void);

void debug_hints_movement(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
	if (actor_debug->dynamic_hint_valid)
	{
		if (actor_debug->smash)
		{
			object_datum *object = (object_datum *)object_try_and_get_and_verify_type(actor_debug->dynamic_hint_object_index, _object_mask_all);
			if (object)
			{
				render_debug_sphere(true, &object->object.bounding_sphere_center, object->object.bounding_sphere_radius, global_real_argb_red);
				render_debug_string_at_point(&actor_debug->dynamic_hint_marker_point, "smash", global_real_argb_red);
			}
		}
		else
		{
			real_point3d disc_point = actor_debug->dynamic_hint_marker_point;
			disc_point.z = actor->input.position.body_position.z + 0.1f;
			real_point3d offset;
			point_from_line3d(&actor_debug->dynamic_hint_marker_point, global_up3d, 0.05f, &offset);
			render_debug_sphere(true, &actor_debug->dynamic_hint_marker_point, 0.15f, global_real_argb_red);
			render_debug_vector(true, &offset, &actor_debug->dynamic_hint_marker_alignment, 0.3f, global_real_argb_red);
			render_debug_circle(true, &disc_point, global_up3d, actor_debug->dynamic_hint_radius, global_real_argb_red);
			switch (actor_debug->dynamic_hint_type)
			{
			case _hint_type_vault:
				render_debug_string_at_point(&actor_debug->dynamic_hint_marker_point, "vault", global_real_argb_red);
				break;
			case _hint_type_hoist:
				render_debug_string_at_point(&actor_debug->dynamic_hint_marker_point, "hoist", global_real_argb_red);
				break;
			default:
				break;
			}
		}
	}
}
