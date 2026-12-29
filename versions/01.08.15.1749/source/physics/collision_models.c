/*
COLLISION_MODELS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_features.h"
#include "physics/collision_model_definitions.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "tag_files/tag_groups.h"

/* ---------- public code */

boolean collision_model_instance_new(
	struct collision_model_instance *instance,
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition const *definition = object_definition_get(object->definition_index);

	if (definition->object.collision_model.index != NONE)
	{
		instance->object_index = object_index;
		instance->model = (struct collision_model const *)tag_get(COLLISION_MODEL_DEFINITION_TAG, definition->object.collision_model.index);
		instance->region_permutation_indices = object->object.region_permutations;
		instance->matrices = object_get_node_matrices(object_index);

		return TRUE;
	}

	return FALSE;
}

boolean collision_model_test_point(
	struct collision_model_instance const *instance,
	real_point3d const *point)
{
	short node_index;

	for (node_index = 0; node_index < instance->model->nodes.count; node_index++)
	{
		struct collision_node const *node = TAG_BLOCK_GET_ELEMENT(&instance->model->nodes, node_index, struct collision_node);

		if (node->region_index != NONE)
		{
			short permutation_index = instance->region_permutation_indices[node->region_index];

			if (permutation_index != NONE && node->bsps.count > 0)
			{
				short bsp_index = PIN(permutation_index, 0, node->bsps.count - 1);
				struct collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&node->bsps, bsp_index, struct collision_bsp);

				if (bsp->bsp3d.nodes.count > 0)
				{
					real_point3d transformed_point;

					matrix4x3_inverse_transform_point(&instance->matrices[node_index], point, &transformed_point);

					if (bsp3d_test_point(&bsp->bsp3d, 0, &transformed_point) == NONE)
					{
						return TRUE;
					}
				}
			}
		}
	}

	return FALSE;
}

boolean collision_model_test_sphere(
	struct collision_model_instance const *instance,
	real_point3d const *center,
	real radius)
{
	short node_index;

	for (node_index = 0; node_index < instance->model->nodes.count; node_index++)
	{
		struct collision_node const *node = TAG_BLOCK_GET_ELEMENT(&instance->model->nodes, node_index, struct collision_node);

		if (node->region_index != NONE)
		{
			short permutation_index = instance->region_permutation_indices[node->region_index];

			if (permutation_index != NONE && node->bsps.count > 0)
			{
				short bsp_index = PIN(permutation_index, 0, node->bsps.count - 1);
				struct collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&node->bsps, bsp_index, struct collision_bsp);

				if (bsp->bsp3d.nodes.count > 0)
				{
					real_matrix4x3 inverted_matrix;
					real_point3d transformed_center;

					matrix4x3_inverse(&instance->matrices[node_index], &inverted_matrix);
					matrix4x3_transform_point(&inverted_matrix, center, &transformed_center);
				}
			}
		}
	}

	return FALSE;
}

boolean collision_model_test_vector(
	struct collision_model_instance const *instance,
	unsigned long flags,
	real_point3d const *point,
	real_vector3d const *vector,
	struct collision_model_test_vector_result *result)
{
	boolean hit = FALSE;

	collision_log_begin_function(_collision_function_model_vector);

	{
		short node_index;

		result->bsp_result.t = REAL_MAX;

		for (node_index = 0; node_index < instance->model->nodes.count; node_index++)
		{
			struct collision_node const *node = TAG_BLOCK_GET_ELEMENT(&instance->model->nodes, node_index, struct collision_node);

			if (node->region_index != NONE)
			{
				short permutation_index = instance->region_permutation_indices[node->region_index];

				if (permutation_index != NONE && node->bsps.count > 0)
				{
					short bsp_index = PIN(permutation_index, 0, node->bsps.count - 1);
					struct collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&node->bsps, bsp_index, struct collision_bsp);

					if (bsp->bsp3d.nodes.count > 0)
					{
						real_matrix4x3 inverted_matrix;
						real_point3d transformed_point;
						real_vector3d transformed_vector;

						matrix4x3_inverse(&instance->matrices[node_index], &inverted_matrix);
						matrix4x3_transform_point(&inverted_matrix, point, &transformed_point);
						matrix4x3_transform_vector(&inverted_matrix, vector, &transformed_vector);

						if (collision_bsp_test_vector(flags, bsp, 0, NULL, &transformed_point, &transformed_vector, result->bsp_result.t, &result->bsp_result))
						{
							result->node_index = node_index;
							result->region_index = node->region_index;
							result->bsp_index = bsp_index;
							hit = TRUE;
						}
					}
				}
			}
		}
	}

	collision_log_end_function(_collision_function_model_vector);

	return hit;
}

boolean collision_model_test_pill(
	struct collision_model_instance const *instance,
	real_point3d const *point,
	real_vector3d const *vector,
	real radius,
	struct collision_model_test_pill_result *result)
{
	boolean hit = FALSE;
	short node_index;

	result->bsp_result.t = REAL_MAX;

	for (node_index = 0; node_index < instance->model->nodes.count; node_index++)
	{
		struct collision_node const *node = TAG_BLOCK_GET_ELEMENT(&instance->model->nodes, node_index, struct collision_node);

		if (node->region_index != NONE)
		{
			short permutation_index = instance->region_permutation_indices[node->region_index];

			if (permutation_index != NONE && node->bsps.count > 0)
			{
				short bsp_index = PIN(permutation_index, 0, node->bsps.count - 1);
				struct collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&node->bsps, bsp_index, struct collision_bsp);

				if (bsp->bsp3d.nodes.count > 0)
				{
					real_matrix4x3 inverted_matrix;
					real_point3d transformed_point;
					real_vector3d transformed_vector;
					real transformed_radius;

					matrix4x3_inverse(&instance->matrices[node_index], &inverted_matrix);
					matrix4x3_transform_point(&inverted_matrix, point, &transformed_point);
					matrix4x3_transform_vector(&inverted_matrix, vector, &transformed_vector);
					transformed_radius = inverted_matrix.scale * radius;

					if (collision_bsp_test_pill(bsp, &transformed_point, &transformed_vector, transformed_radius, result->bsp_result.t, &result->bsp_result))
					{
						result->node_index = node_index;
						result->region_index = node->region_index;
						result->bsp_index = bsp_index;
						hit = TRUE;
					}
				}
			}
		}
	}

	return hit;
}

boolean collision_model_get_features_in_sphere(
	struct collision_model_instance const *instance,
	real_point3d const *center,
	real radius,
	real height,
	real width,
	struct collision_feature_list *features)
{
	boolean added_features = FALSE;
	short node_index;

	for (node_index = 0; node_index < instance->model->nodes.count; node_index++)
	{
		struct collision_node const *node = TAG_BLOCK_GET_ELEMENT(&instance->model->nodes, node_index, struct collision_node);

		if (node->region_index != NONE)
		{
			short permutation_index = instance->region_permutation_indices[node->region_index];

			if (permutation_index != NONE && node->bsps.count > 0)
			{
				short bsp_index = PIN(permutation_index, 0, node->bsps.count - 1);
				struct collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&node->bsps, bsp_index, struct collision_bsp);

				if (bsp->bsp3d.nodes.count > 0)
				{
					real_matrix4x3 const *matrix = &instance->matrices[node_index];
					real_matrix4x3 inverted_matrix;
					real_point3d transformed_center;
					struct collision_bsp_test_sphere_result result;
					real transformed_radius;

					matrix4x3_inverse(matrix, &inverted_matrix);
					matrix4x3_transform_point(&inverted_matrix, center, &transformed_center);
					transformed_radius = inverted_matrix.scale * radius;

					if (collision_bsp_test_sphere(bsp, 0, NULL, &transformed_center, transformed_radius, &result))
					{
						collision_bsp_get_features_in_sphere(bsp, &result, matrix, height, width, instance->object_index, features);
						added_features = TRUE;
					}
				}
			}
		}
	}

	return added_features;
}

void render_debug_collision_model(
	struct collision_model_instance const *instance)
{
	short node_index;

	for (node_index = 0; node_index < instance->model->nodes.count; node_index++)
	{
		struct collision_node const *node = TAG_BLOCK_GET_ELEMENT(&instance->model->nodes, node_index, struct collision_node);

		if (node->region_index != NONE)
		{
			short permutation_index = instance->region_permutation_indices[node->region_index];

			if (permutation_index != NONE && node->bsps.count > 0)
			{
				short bsp_index = PIN(permutation_index, 0, node->bsps.count - 1);
				struct collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&node->bsps, bsp_index, struct collision_bsp);

				if (bsp->surfaces.count > 0 && bsp->edges.count > 0 && bsp->vertices.count > 0)
				{
					render_debug_collision_bsp(bsp, &instance->matrices[node_index]);
				}
			}
		}
	}

	return;
}
