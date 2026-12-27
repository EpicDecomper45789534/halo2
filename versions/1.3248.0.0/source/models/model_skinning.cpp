#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "objects/objects.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef _XBOX
#include <xmmintrin.h>
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\models\\model_skinning.cpp"

/* ---------- macros */

/* Only the Xbox has something to prefetch with, see sse_prefetch_L1 of collision_bsp.cpp. That the function is one for prefetching is inferred from the
	Vista build of August 2007, which calls an empty function with these addresses; its name is a guess. */
#ifdef _XBOX
#define sse_prefetch(address) _mm_prefetch((char const *)(address), _MM_HINT_T0)
#else
#endif

/* ---------- globals */

bool debug_render_model_skinning_disable = false;

/* ---------- public code */

long render_model_get_skinning_size_in_bytes(long skinning_matrix_count)
{
	long result = 0;

	if (skinning_matrix_count > 0)
	{
		s_model_skinning z;
		long const k_header_size = sizeof(z) - sizeof(z.matrices);

		result = skinning_matrix_count * sizeof(s_model_skinning_matrix) + k_header_size;
	}

	return result;
}

s_model_skinning_matrix const *model_skinning_get_region_matrices(s_model_skinning const *skinning, long region_index, long *count)
{
	match_assert(THIS_FILE, 424, skinning);
	match_assert(THIS_FILE, 425, region_index>=0 && region_index<NUMBEROF(skinning->regions));
	match_assert(THIS_FILE, 426, count);

	*count = skinning->regions[region_index].matrix_count;

	return &skinning->matrices[skinning->regions[region_index].first_matrix_index];
}

s_model_skinning_matrix const *model_skinning_get_rigid_region_matrix(s_model_skinning const *skinning, long region_index)
{
	match_assert(THIS_FILE, 438, skinning);
	match_assert(THIS_FILE, 439, region_index>=0 && region_index<NUMBEROF(skinning->regions));
	match_assert(THIS_FILE, 441, skinning->regions[region_index].matrix_count==1);

	return &skinning->matrices[skinning->regions[region_index].first_matrix_index];
}

void model_skinning_inverse_transform_normal(s_model_skinning const *skinning, long node_index, real_vector3d const *normal, real_vector3d *result)
{
	real_matrix4x3 node_matrix;

	match_assert(THIS_FILE, 475, skinning);
	match_assert(THIS_FILE, 476, node_index>=0 && node_index<skinning->base_node_matrix_count);
	match_assert(THIS_FILE, 477, normal);
	match_assert(THIS_FILE, 478, result);

	model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
	matrix4x3_inverse_transform_normal(&node_matrix, normal, result);
}

void model_skinning_inverse_transform_point(s_model_skinning const *skinning, long node_index, real_point3d const *point, real_point3d *result)
{
	real_matrix4x3 node_matrix;

	match_assert(THIS_FILE, 494, skinning);
	match_assert(THIS_FILE, 495, node_index>=0 && node_index<skinning->base_node_matrix_count);
	match_assert(THIS_FILE, 496, point);
	match_assert(THIS_FILE, 497, result);

	model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
	matrix4x3_inverse_transform_point(&node_matrix, point, result);
}

void model_skinning_transform_normal(s_model_skinning const *skinning, long node_index, real_vector3d const *normal, real_vector3d *result)
{
	real_matrix4x3 node_matrix;

	match_assert(THIS_FILE, 513, skinning);
	match_assert(THIS_FILE, 514, node_index>=0 && node_index<skinning->base_node_matrix_count);
	match_assert(THIS_FILE, 515, normal);
	match_assert(THIS_FILE, 516, result);

	model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
	matrix4x3_transform_normal(&node_matrix, normal, result);
}

void model_skinning_transform_point(s_model_skinning const *skinning, long node_index, real_point3d const *point, real_point3d *result)
{
	real_matrix4x3 node_matrix;

	match_assert(THIS_FILE, 532, skinning);
	match_assert(THIS_FILE, 533, node_index>=0 && node_index<skinning->base_node_matrix_count);
	match_assert(THIS_FILE, 534, point);
	match_assert(THIS_FILE, 535, result);

	model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
	matrix4x3_transform_point(&node_matrix, point, result);
}

void real_matrix4x3_from_model_skinning_matrix(real_matrix4x3 *result, s_model_skinning_matrix const *matrix)
{
	match_assert(THIS_FILE, 625, result);
	match_assert(THIS_FILE, 626, matrix);

	result->forward.i = matrix->x.i;
	result->left.i = matrix->x.j;
	result->up.i = matrix->x.k;
	result->forward.j = matrix->y.i;
	result->left.j = matrix->y.j;
	result->up.j = matrix->y.k;
	result->forward.k = matrix->z.i;
	result->left.k = matrix->z.j;
	result->up.k = matrix->z.k;
	result->position.x = matrix->x.l;
	result->position.y = matrix->y.l;
	result->position.z = matrix->z.l;
	result->scale = 1.0f;
}
