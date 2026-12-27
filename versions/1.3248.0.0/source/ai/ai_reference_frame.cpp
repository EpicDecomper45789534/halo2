#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_reference_frame.h"
#include "ai/cl_engine.h"
#include "ai/firing_positions.h"
#include "ai/sector.h"
#include "ai/sector_environment_objects.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "physics/collision_models.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\ai_reference_frame.cpp"

enum
{
	k_maximum_environment_objects_per_scenario = 2000
};

/* ---------- globals */

ai_reference_frame *g_ai_reference_frame_data;

/* ---------- public code */

collision_bsp const *ai_reference_frame_get_collision_bsp(short ai_reference_frame_index)
{
	collision_bsp const *bsp = NULL;
	if (ai_reference_frame_index != NONE)
	{
		match_assert(THIS_FILE, 160, (ai_reference_frame_index >= 0) && (ai_reference_frame_index < k_maximum_reference_frames_per_map));
		ai_reference_frame *frame = &g_ai_reference_frame_data[ai_reference_frame_index];
		if (frame->object_index != NONE)
		{
			collision_model_instance instance;
			if (collision_model_instance_new(&instance, frame->object_index))
			{
				collision_model_bsp_iterator iterator;
				collision_model_bsp_iterator_new(&iterator, instance.model, instance.collision_model, instance.region_permutation_indices);
				while (collision_model_bsp_iterator_next(&iterator))
				{
					if (collision_model_get_bsp_node_index(&instance, iterator.bsp_reference) == frame->node_index)
					{
						bsp = collision_model_get_bsp(&instance, iterator.bsp_reference);
						break;
					}
				}
			}
		}
	}
	else
	{
		bsp = global_collision_bsp_get();
	}
	return bsp;
}

bool ai_reference_frame_transform_point(short ai_reference_frame_index, real_point3d const *point_in, real_point3d *point_out)
{
	bool result = false;
	if (ai_reference_frame_index != NONE)
	{
		match_assert(THIS_FILE, 242, (ai_reference_frame_index >= 0) && (ai_reference_frame_index < k_maximum_reference_frames_per_map));
		ai_reference_frame *frame = &g_ai_reference_frame_data[ai_reference_frame_index];
		if (frame->object_index != NONE)
		{
			long node_count;
			real_matrix4x3 *node_matrices = object_get_node_matrices(frame->object_index, &node_count);
			if (frame->node_index >= 0 && frame->node_index < node_count)
			{
				real_point3d temp_point;
				inverse_project_point3d(point_in, frame->projection_axis, frame->projection_sign, &temp_point);
				matrix4x3_transform_point(&node_matrices[frame->node_index], &temp_point, point_out);
				result = true;
			}
			else
			{
				*point_out = *point_in;
#ifdef DEBUG
				if (ai_debug.naimad_spew)
				{
					object_datum *object = (object_datum *)object_get_and_verify_type(frame->object_index, _object_mask_all);
					error(_error_silent, "AI ERROR: Reference frame node reference out of bounds for object %s", tag_get_name(object->definition_index));
				}
#endif
			}
		}
		else
		{
			*point_out = *point_in;
		}
	}
	else
	{
		*point_out = *point_in;
		result = true;
	}
	return result;
}

bool ai_reference_frame_transform_vector(short ai_reference_frame_index, real_vector3d const *vector_in, real_vector3d *vector_out)
{
	bool result = false;
	if (ai_reference_frame_index != NONE)
	{
		match_assert(THIS_FILE, 344, (ai_reference_frame_index >= 0) && (ai_reference_frame_index < k_maximum_reference_frames_per_map));
		ai_reference_frame *frame = &g_ai_reference_frame_data[ai_reference_frame_index];
		if (frame->object_index != NONE)
		{
			long node_count;
			real_matrix4x3 *node_matrices = object_get_node_matrices(frame->object_index, &node_count);
			if (frame->node_index >= 0 && frame->node_index < node_count)
			{
				real_vector3d temp_vector;
				inverse_project_point3d((real_point3d const *)vector_in, frame->projection_axis, frame->projection_sign, (real_point3d *)&temp_vector);
				matrix4x3_transform_vector(&node_matrices[frame->node_index], &temp_vector, vector_out);
				result = true;
			}
			else
			{
				*vector_out = *vector_in;
#ifdef DEBUG
				if (ai_debug.naimad_spew)
				{
					object_datum *object = (object_datum *)object_get_and_verify_type(frame->object_index, _object_mask_all);
					error(_error_silent, "AI ERROR: Reference frame node reference out of bounds for object %s", tag_get_name(object->definition_index));
				}
#endif
			}
		}
		else
		{
			*vector_out = *vector_in;
		}
	}
	else
	{
		*vector_out = *vector_in;
		result = true;
	}
	return result;
}

bool ai_reference_frame_inverse_transform_point(short ai_reference_frame_index, real_point3d const *point_in, real_point3d *point_out)
{
	bool result = false;
	if (ai_reference_frame_index != NONE)
	{
		match_assert(THIS_FILE, 401, (ai_reference_frame_index >= 0) && (ai_reference_frame_index < k_maximum_reference_frames_per_map));
		ai_reference_frame *frame = &g_ai_reference_frame_data[ai_reference_frame_index];
		if (frame->object_index != NONE)
		{
			long node_count;
			real_matrix4x3 *node_matrices = object_get_node_matrices(frame->object_index, &node_count);
			if (frame->node_index >= 0 && frame->node_index < node_count)
			{
				real_point3d temp_point;
				matrix4x3_inverse_transform_point(&node_matrices[frame->node_index], point_in, &temp_point);
				project_point3d(&temp_point, frame->projection_axis, frame->projection_sign, point_out);
				result = true;
			}
			else
			{
				*point_out = *point_in;
#ifdef DEBUG
				if (ai_debug.naimad_spew)
				{
					object_datum *object = (object_datum *)object_get_and_verify_type(frame->object_index, _object_mask_all);
					error(_error_silent, "AI ERROR: Reference frame node reference out of bounds for object %s", tag_get_name(object->definition_index));
				}
#endif
			}
		}
		else
		{
			*point_out = *point_in;
		}
	}
	else
	{
		*point_out = *point_in;
		result = true;
	}
	return result;
}

bool ai_reference_frame_inverse_transform_vector(short ai_reference_frame_index, real_vector3d const *vector_in, real_vector3d *vector_out)
{
	bool result = false;
	if (ai_reference_frame_index != NONE)
	{
		match_assert(THIS_FILE, 458, (ai_reference_frame_index >= 0) && (ai_reference_frame_index < k_maximum_reference_frames_per_map));
		ai_reference_frame *frame = &g_ai_reference_frame_data[ai_reference_frame_index];
		if (frame->object_index != NONE)
		{
			long node_count;
			real_matrix4x3 *node_matrices = object_get_node_matrices(frame->object_index, &node_count);
			if (frame->node_index >= 0 && frame->node_index < node_count)
			{
				real_vector3d temp_vector;
				matrix4x3_inverse_transform_vector(&node_matrices[frame->node_index], vector_in, &temp_vector);
				project_point3d((real_point3d const *)&temp_vector, frame->projection_axis, frame->projection_sign, (real_point3d *)vector_out);
				result = true;
			}
			else
			{
				*vector_out = *vector_in;
#ifdef DEBUG
				if (ai_debug.naimad_spew)
				{
					object_datum *object = (object_datum *)object_get_and_verify_type(frame->object_index, _object_mask_all);
					error(_error_silent, "AI ERROR: Reference frame node reference out of bounds for object %s", tag_get_name(object->definition_index));
				}
#endif
			}
		}
		else
		{
			*vector_out = *vector_in;
		}
	}
	else
	{
		*vector_out = *vector_in;
		result = true;
	}
	return result;
}

real_point3d *ai_point_get_position(ai_point3d const *position, real_point3d *result)
{
	if (match_assert_return(THIS_FILE, 539, position)->reference_frame != NONE)
	{
		if (ai_reference_frame_transform_point(position->reference_frame, &position->point, result))
		{
		}
		else
		{
			*result = position->point;
		}
	}
	else
	{
		*result = position->point;
	}
	return result;
}

#ifdef TAG_BUILD

/* numbers the frames again, and gives all points of the scenario the new numbers of their frames */

#endif // TAG_BUILD
