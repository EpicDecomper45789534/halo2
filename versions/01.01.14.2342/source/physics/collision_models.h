#ifndef __COLLISION_MODELS_H__
#define __COLLISION_MODELS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/collision_bsp.h"

/* ---------- forward declarations */

struct collision_feature_list;
struct collision_model;

/* ---------- types */

struct collision_model_instance
{
	long object_index;
	struct collision_model const *model;
	byte const *region_permutation_indices;
	real_matrix4x3 const *matrices;
};

struct collision_model_test_vector_result
{
	short node_index;
	short region_index;
	short bsp_index;
	struct collision_bsp_test_vector_result bsp_result;
};

struct collision_model_test_pill_result
{
	short node_index;
	short region_index;
	short bsp_index;
	struct collision_bsp_test_pill_result bsp_result;
};

/* ---------- prototypes */

boolean collision_model_instance_new(struct collision_model_instance *instance, long object_index);
boolean collision_model_test_point(struct collision_model_instance const *instance, real_point3d const *point);
boolean collision_model_test_sphere(struct collision_model_instance const *instance, real_point3d const *center, real radius);
boolean collision_model_test_vector(struct collision_model_instance const *instance, unsigned long flags, real_point3d const *point, real_vector3d const *vector, struct collision_model_test_vector_result *result);
boolean collision_model_test_pill(struct collision_model_instance const *instance, real_point3d const *point, real_vector3d const *vector, real radius, struct collision_model_test_pill_result *result);
boolean collision_model_get_features_in_sphere(struct collision_model_instance const *instance, real_point3d const *center, real radius, real height, real width, struct collision_feature_list *features);
void render_debug_collision_model(struct collision_model_instance const *instance);

#endif
