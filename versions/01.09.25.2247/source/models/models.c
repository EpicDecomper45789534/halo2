/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "objects/objects.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\models\\models.c"

/* ---------- macros */

#define model_definition_get(index) ((struct model *)tag_get(MODEL_DEFINITION_TAG, index))

/* ---------- prototypes */

static void model_geometry_part_build_tangent_matrices(struct model_geometry_part *part);

/* ---------- public code */

void model_interpolate_node_orientations(struct model const *model, real_orientation const *previous_orientations, real_orientation *node_orientations, short frame_index, short frame_count)
{
	real t = (real)(frame_index + 1) / (real)frame_count;
	real one_minus_t = 1.0f - t;
	short node_index;

	match_assert(THIS_FILE, 579, frame_count>0);
	match_assert(THIS_FILE, 580, frame_index<frame_count);

	for (node_index = 0; node_index < model->nodes.count; node_index++)
	{
		real_orientation *orientation = &node_orientations[node_index];
		real_orientation const *previous = &previous_orientations[node_index];

		orientation->scale = one_minus_t * previous->scale + t * orientation->scale;
		quaternions_interpolate_and_normalize(&previous->rotation, &orientation->rotation, t, &orientation->rotation);
		orientation->translation.x = one_minus_t * previous->translation.x + t * orientation->translation.x;
		orientation->translation.y = one_minus_t * previous->translation.y + t * orientation->translation.y;
		orientation->translation.z = one_minus_t * previous->translation.z + t * orientation->translation.z;
	}
}

void model_get_node_orientations(struct model const *model, real_orientation *node_orientations)
{
	short node_index;

	for (node_index = 0; node_index < model->nodes.count; node_index++)
	{
		struct model_node const *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, struct model_node);

		node_orientations[node_index].rotation = node->default_rotation;
		node_orientations[node_index].translation = node->default_translation;
		node_orientations[node_index].scale = 1.0f;
	}
}

void model_get_node_matrices(struct model const *model, real_matrix4x3 *node_matrices, real_point3d const *translation, real_vector3d const *forward, real_vector3d const *up)
{
	short node_queue[MAXIMUM_NODES_PER_MODEL];
	short read_index;
	short write_index;

	node_queue[0] = 0;
	read_index = 0;
	write_index = 1;

	do
	{
		short node_index = node_queue[read_index++];
		struct model_node const *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, struct model_node);
		real_matrix4x3 matrix;

		matrix4x3_from_point_and_quaternion(&matrix, &node->default_translation, &node->default_rotation);

		if (node_index == 0)
		{
			matrix4x3_from_point_and_vectors(node_matrices,
				translation ? translation : global_origin3d,
				forward ? forward : global_forward3d,
				up ? up : global_up3d);
			matrix4x3_multiply(node_matrices, &matrix, node_matrices);
		}
		else
		{
			match_assert(THIS_FILE, 650, node->parent_node_index!=NONE);
			matrix4x3_multiply(&node_matrices[node->parent_node_index], &matrix, &node_matrices[node_index]);
		}

		if (node->next_sibling_node_index != NONE)
		{
			node_queue[write_index++] = node->next_sibling_node_index;
		}

		if (node->first_child_node_index != NONE)
		{
			node_queue[write_index++] = node->first_child_node_index;
		}
	}
	while (read_index != write_index);
}

void model_node_matrices_from_orientations(struct model const *model, real_matrix4x3 *node_matrices, real_orientation const *node_orientations, real_point3d const *translation, real_vector3d const *forward, real_vector3d const *up)
{
	real_matrix4x3 root_matrix;

	matrix4x3_from_point_and_vectors(&root_matrix, translation, forward, up);

	if (model->nodes.count > 0)
	{
		short node_queue[MAXIMUM_NODES_PER_MODEL];
		short read_index = 0;
		short write_index = 1;

		node_queue[0] = 0;

		do
		{
			short node_index = node_queue[read_index++];
			struct model_node const *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, struct model_node);
			real_matrix4x3 const *parent_matrix = node_index == 0 ? &root_matrix : &node_matrices[node->parent_node_index];
			real_matrix4x3 matrix;

			matrix4x3_from_orientation(&matrix, &node_orientations[node_index]);
			matrix4x3_multiply(parent_matrix, &matrix, &node_matrices[node_index]);

			if (node->next_sibling_node_index != NONE)
			{
				node_queue[write_index++] = node->next_sibling_node_index;
			}

			if (node->first_child_node_index != NONE)
			{
				node_queue[write_index++] = node->first_child_node_index;
			}
		}
		while (read_index != write_index);
	}
}

short model_find_marker(long model_index, char const *name)
{
	if (model_index != NONE && name && name[0])
	{
		struct model const *model = model_definition_get(model_index);
		short low = 0;
		short high = (short)model->markers.count - 1;

		while (low <= high)
		{
			short middle = (low + high) / 2;
			struct model_marker const *marker = TAG_BLOCK_GET_ELEMENT(&model->markers, middle, struct model_marker);
			int comparison = _stricmp(name, marker->name);

			if (comparison == 0)
			{
				return middle;
			}

			if (comparison < 0)
			{
				high = middle - 1;
			}
			else
			{
				low = middle + 1;
			}
		}
	}

	return NONE;
}

real_matrix4x3 *model_get_default_inverse_matrix(struct model *model, short node_index)
{
	return &TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, struct model_node)->runtime_default_inverse_matrix;
}

short model_find_node(long model_index, char const *name)
{
	if (model_index != NONE)
	{
		struct model const *model = model_definition_get(model_index);
		short node_index;

		for (node_index = 0; node_index < model->nodes.count; node_index++)
		{
			struct model_node const *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, struct model_node);

			if (csstrcmp(node->name, name) == 0)
			{
				return node_index;
			}
		}
	}

	return NONE;
}

short model_get_marker_by_name(long model_index, char const *name, byte const *region_permutation_indices, short const *node_remapping_table, short node_count, real_matrix4x3 const *node_matrices, boolean mirrored, struct object_marker *markers, short maximum_marker_count)
{
	short marker_count = 0;
	short marker_index = model_find_marker(model_index, name);

	match_assert(THIS_FILE, 760, node_matrices);
	match_assert(THIS_FILE, 761, markers);

	if (marker_index != NONE)
	{
		struct model const *model = model_definition_get(model_index);
		struct model_marker const *marker = TAG_BLOCK_GET_ELEMENT(&model->markers, marker_index, struct model_marker);
		short instance_index;

		for (instance_index = 0; instance_index < marker->instances.count; instance_index++)
		{
			struct model_marker_instance const *instance = TAG_BLOCK_GET_ELEMENT(&marker->instances, instance_index, struct model_marker_instance);

			if (!region_permutation_indices || region_permutation_indices[instance->region_index] == instance->permutation_index)
			{
				struct object_marker *object_marker;

				if (marker_count >= maximum_marker_count)
				{
					break;
				}

				object_marker = &markers[marker_count++];

				object_marker->node_index = node_remapping_table ? node_remapping_table[instance->node_index] : instance->node_index;
				matrix4x3_from_point_and_quaternion(&object_marker->node_matrix, &instance->translation, &instance->rotation);

				match_assert(THIS_FILE, 785, object_marker->node_index>=0 && object_marker->node_index<(node_remapping_table ? node_count : model->nodes.count));
				matrix4x3_multiply(&node_matrices[object_marker->node_index], &object_marker->node_matrix, &object_marker->matrix);

				if (mirrored)
				{
					object_marker->matrix.left.i = -object_marker->matrix.left.i;
					object_marker->matrix.left.j = -object_marker->matrix.left.j;
					object_marker->matrix.left.k = -object_marker->matrix.left.k;
				}
			}
		}
	}

	return marker_count;
}

void model_build_tangent_matrices(struct model *model)
{
	short geometry_index;

	for (geometry_index = 0; geometry_index < model->geometries.count; geometry_index++)
	{
		struct model_geometry *geometry = TAG_BLOCK_GET_ELEMENT(&model->geometries, geometry_index, struct model_geometry);
		short part_index;

		for (part_index = 0; part_index < geometry->parts.count; part_index++)
		{
			model_geometry_part_build_tangent_matrices(TAG_BLOCK_GET_ELEMENT(&geometry->parts, part_index, struct model_geometry_part));
		}
	}
}

/* ---------- private code */

static void model_geometry_part_build_tangent_matrices(struct model_geometry_part *part)
{
}
