#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_features.h"
#include "render/render_debug.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\collision_features.cpp"

enum
{
	NUMBER_OF_VERTICES_PER_QUADRILATERAL = 4
};

/* ---------- public code */

void collision_features_from_point(
	real_point3d const *point,
	real height,
	real width,
	long object_index,
	unsigned long bsp_reference,
	long surface_index,
	byte flags,
	byte breakable_surface_index,
	short material_index,
	collision_feature_list *features)
{
	if (features->count[_collision_feature_sphere] < MAXIMUM_COLLISION_FEATURES_PER_TEST)
	{
		collision_sphere *sphere = &features->spheres[features->count[_collision_feature_sphere]++];

		sphere->object_index = object_index;
		sphere->bsp_reference = bsp_reference;
		sphere->surface_index = surface_index;
		sphere->flags = flags;
		sphere->breakable_surface_index = breakable_surface_index;
		sphere->material_index = material_index;
		sphere->center = *point;
		sphere->radius = width;
	}

	if (height > 0.0f)
	{
		real z = point->z - height;

		if (features->count[_collision_feature_sphere] < MAXIMUM_COLLISION_FEATURES_PER_TEST)
		{
			collision_sphere *sphere = &features->spheres[features->count[_collision_feature_sphere]++];

			sphere->object_index = object_index;
			sphere->bsp_reference = bsp_reference;
			sphere->surface_index = surface_index;
			sphere->flags = flags;
			sphere->breakable_surface_index = breakable_surface_index;
			sphere->material_index = material_index;
			set_real_point3d(&sphere->center, point->x, point->y, z);
			sphere->radius = width;
		}

		if (features->count[_collision_feature_cylinder] < MAXIMUM_COLLISION_FEATURES_PER_TEST)
		{
			collision_cylinder *cylinder = &features->cylinders[features->count[_collision_feature_cylinder]++];

			cylinder->object_index = object_index;
			cylinder->bsp_reference = bsp_reference;
			cylinder->surface_index = surface_index;
			cylinder->flags = flags;
			cylinder->breakable_surface_index = breakable_surface_index;
			cylinder->material_index = material_index;
			set_real_point3d(&cylinder->base, point->x, point->y, z);
			set_real_vector3d(&cylinder->height, 0.0f, 0.0f, height);
			cylinder->width = width;
		}
	}
}

void collision_bsp_get_features_in_sphere(
	collision_bsp const *bsp,
	collision_bsp_test_sphere_result const *result,
	real_matrix4x3 const *matrix,
	real height,
	real width,
	long object_index,
	unsigned long bsp_reference,
	collision_feature_list *features)
{
	match_assert(THIS_FILE, 455, features->count[_collision_feature_sphere]>=0 && features->count[_collision_feature_sphere]<=MAXIMUM_COLLISION_FEATURES_PER_TEST);
	match_assert(THIS_FILE, 456, features->count[_collision_feature_cylinder]>=0 && features->count[_collision_feature_cylinder]<=MAXIMUM_COLLISION_FEATURES_PER_TEST);
	match_assert(THIS_FILE, 457, features->count[_collision_feature_prism]>=0 && features->count[_collision_feature_prism]<=MAXIMUM_COLLISION_FEATURES_PER_TEST);

	for (long vertex_index_index = 0; vertex_index_index < result->vertex_count; vertex_index_index++)
	{
		collision_features_from_vertex(bsp, result->vertex_indices[vertex_index_index], matrix, height, width, object_index, bsp_reference, features);
	}

	for (long edge_index_index = 0; edge_index_index < result->edge_count; edge_index_index++)
	{
		collision_features_from_edge(bsp, result->edge_indices[edge_index_index], matrix, height, width, object_index, bsp_reference, features);
	}

	for (long surface_index_index = 0; surface_index_index < result->surface_count; surface_index_index++)
	{
		collision_features_from_surface(bsp, result->surface_indices[surface_index_index], matrix, height, width, object_index, bsp_reference, features);
	}
}

void render_debug_collision_sphere(collision_sphere const *sphere, real_argb_color const *color)
{
	render_debug_sphere(true, &sphere->center, sphere->radius, color);
}

void render_debug_collision_cylinder(collision_cylinder const *cylinder, real_argb_color const *color)
{
	render_debug_cylinder(true, &cylinder->base, &cylinder->height, cylinder->width, color);
}

void render_debug_collision_features(collision_feature_list const *features)
{
	match_assert(THIS_FILE, 1138, features->count[_collision_feature_sphere]<=MAXIMUM_COLLISION_FEATURES_PER_TEST);
	match_assert(THIS_FILE, 1139, features->count[_collision_feature_cylinder]<=MAXIMUM_COLLISION_FEATURES_PER_TEST);
	match_assert(THIS_FILE, 1140, features->count[_collision_feature_prism]<=MAXIMUM_COLLISION_FEATURES_PER_TEST);

	for (short prism_index = 0; prism_index < features->count[_collision_feature_prism]; prism_index++)
	{
		collision_prism const *prism = &features->prisms[prism_index];

		render_debug_collision_prism(prism, global_real_argb_blue);
	}

	for (short cylinder_index = 0; cylinder_index < features->count[_collision_feature_cylinder]; cylinder_index++)
	{
		collision_cylinder const *cylinder = &features->cylinders[cylinder_index];

		render_debug_collision_cylinder(cylinder, global_real_argb_green);
	}

	for (short sphere_index = 0; sphere_index < features->count[_collision_feature_sphere]; sphere_index++)
	{
		collision_sphere const *sphere = &features->spheres[sphere_index];

		render_debug_collision_sphere(sphere, global_real_argb_red);
	}
}
