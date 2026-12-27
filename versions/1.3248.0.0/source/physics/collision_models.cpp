#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_features.h"
#include "physics/collision_model_definitions.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* ---------- public code */

bool collision_model_test_point(
	collision_model_instance const *instance,
	real_point3d const *point)
{
	collision_model_bsp_iterator iterator;

	collision_model_bsp_iterator_new(&iterator, instance->model, instance->collision_model, instance->region_permutation_indices);

	while (collision_model_bsp_iterator_next(&iterator))
	{
		real_point3d transformed_point;
		long node_index = iterator.bsp_reference & 0xFF;

		matrix4x3_inverse_transform_point(&instance->matrices[node_index], point, &transformed_point);

		if (bsp3d_test_point(&iterator.bsp->bsp3d, 0, &transformed_point) == NONE)
		{
			return true;
		}
	}

	return false;
}

bool collision_model_test_sphere(
	collision_model_instance const *instance,
	real_point3d const *center,
	real radius)
{
	collision_model_bsp_iterator iterator;

	collision_model_bsp_iterator_new(&iterator, instance->model, instance->collision_model, instance->region_permutation_indices);

	while (collision_model_bsp_iterator_next(&iterator))
	{
		long node_index = iterator.bsp_reference & 0xFF;
		real_matrix4x3 inverted_matrix;
		real_point3d transformed_center;
		real transformed_radius;

		matrix4x3_inverse(&instance->matrices[node_index], &inverted_matrix);
		matrix4x3_transform_point(&inverted_matrix, center, &transformed_center);

		transformed_radius = inverted_matrix.scale * radius;
	}

	return false;
}
