#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "math/spherical_harmonics.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "render/render_debug.h"
#include "render/render_prt.h"
#include "scenario/scenario.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_prt.cpp"

enum
{
	k_maximum_prt_sh_order = 4,
	k_maximum_prt_sh_coefficient_count = k_maximum_prt_sh_order * k_maximum_prt_sh_order,
	k_maximum_prt_transforms_per_region = 2,
	k_reals_per_vertex_register = 4,

	/* the mean color, and the weights of the principal components for red, green and blue */
	k_prt_registers_per_cluster = 4,
	k_maximum_prt_clusters = 10
};

enum
{
	_prt_bump_direction_register = 68,
	_prt_constants_register,
	_prt_transforms_register
};

/* ---------- globals */

real c_prt_manager::m_overide_lightprobe[k_prt_color_channel_count][k_prt_sh_coefficient_count];
s_per_model_info_new c_prt_manager::m_model_info_new[k_maximum_prt_rendered_models];
long c_prt_manager::m_num_of_rendered_models;
real c_prt_manager::m_timer;
real c_prt_manager::m_t;
bool c_prt_manager::m_overide_sampling;
bool c_prt_manager::m_render_sh_dynamic_models;
bool c_prt_manager::m_debug_lightprobes;

/* ---------- public code */

inline real clamp(real value, real minimum, real maximum)
{
	real result = value;

	if (value > maximum)
	{
		result = maximum;
	}

	if (value < minimum)
	{
		result = minimum;
	}

	return result;
}

/* Returns how far along the segment the point is, as a fraction that can be outside of 0 to 1. */

void c_prt_manager::compute_pca_new(real const *red, real const *green, real const *blue, prt_info *info, real const *cluster_basis, real *transforms)
{
	real *region_transforms = transforms;
	bool uses_color = true;
	long num_channels = uses_color ? k_prt_color_channel_count : 1;
	long number_of_coefficients = info->m_sh_order * info->m_sh_order;
	long basis_size = number_of_coefficients * num_channels;
	long cluster_size = (info->pca_vectors_per_cluster + 1) * basis_size;
	long channel_size = (uses_color ? 1 : 0) * number_of_coefficients;

	for (long cluster_index = 0; cluster_index < info->number_of_clusters; cluster_index++)
	{
		match_vassert(THIS_FILE, 569, info->m_sh_order==3, "info->m_sh_order== 3");

		real mean_red = sh_dot_order3(&cluster_basis[cluster_index * cluster_size + 0 * channel_size], red);
		real mean_green = sh_dot_order3(&cluster_basis[cluster_index * cluster_size + channel_size], green);
		real mean_blue = sh_dot_order3(&cluster_basis[cluster_index * cluster_size + 2 * channel_size], blue);

		region_transforms[(info->pca_vectors_per_cluster * k_prt_color_channel_count + k_reals_per_vertex_register) * cluster_index] = mean_red;
		region_transforms[(info->pca_vectors_per_cluster * k_prt_color_channel_count + k_reals_per_vertex_register) * cluster_index + 1] = mean_green;
		region_transforms[(info->pca_vectors_per_cluster * k_prt_color_channel_count + k_reals_per_vertex_register) * cluster_index + 2] = mean_blue;

		real *pca_vectors = &region_transforms[(info->pca_vectors_per_cluster * k_prt_color_channel_count + k_reals_per_vertex_register) * cluster_index + k_reals_per_vertex_register];

		for (long vector_index = 0; vector_index < info->pca_vectors_per_cluster; vector_index++)
		{
			long basis_offset = cluster_index * cluster_size + (vector_index + 1) * basis_size;
			real r_pca_coefficient = sh_dot_order3(&cluster_basis[basis_offset + 0 * channel_size], red);
			real g_pca_coefficient = sh_dot_order3(&cluster_basis[basis_offset + channel_size], green);
			real b_pca_coefficient = sh_dot_order3(&cluster_basis[basis_offset + 2 * channel_size], blue);

			pca_vectors[0 * info->pca_vectors_per_cluster + vector_index] = r_pca_coefficient;
			pca_vectors[info->pca_vectors_per_cluster + vector_index] = g_pca_coefficient;
			pca_vectors[2 * info->pca_vectors_per_cluster + vector_index] = b_pca_coefficient;
		}
	}
}

bool c_prt_manager::sample_prt_lighting(long object_index, long region_index, s_pca_vertex const *vertex0, s_pca_vertex const *vertex1, s_pca_vertex const *vertex2, long node_index, real s, real t, real_vector3d *radiosity, real_rgb_color *color)
{
	bool result = false;
	long rendered_model_index = NONE;

	for (short model_index = 0; model_index < m_num_of_rendered_models; model_index++)
	{
		if (m_model_info_new[model_index].object_index == object_index)
		{
			rendered_model_index = model_index;
			break;
		}
	}

	if (rendered_model_index != NONE)
	{
		*radiosity = m_model_info_new[rendered_model_index].bump_direction;
		scale_vector3d(radiosity, 0.8f, radiosity);

		real_rgb_color colors[3];
		real *data = (real *)rasterizer_memory_get(m_model_info_new[rendered_model_index].memory_index);
		data += m_model_info_new[rendered_model_index].region_transform_offsets[region_index];

		/* an original bug: compute_pca_new packs info->number_of_clusters clusters, so with fewer than the maximum the second node is read from the wrong place */
		long region_size = k_maximum_prt_clusters * k_prt_registers_per_cluster * k_reals_per_vertex_register;

		if (node_index > m_model_info_new[rendered_model_index].region_transform_counts[region_index] - 1)
		{
			node_index = 0;
		}

		data += region_size * node_index;

		s_pca_vertex const *pca_vectors[3];

		pca_vectors[0] = vertex0;
		pca_vectors[1] = vertex1;
		pca_vectors[2] = vertex2;

		for (long vertex_index = 0; vertex_index < 3; vertex_index++)
		{
			real_vector4d const *cluster = (real_vector4d const *)data + (long)pca_vectors[vertex_index]->cluster_index * k_prt_registers_per_cluster;

			colors[vertex_index].red = pca_vectors[vertex_index]->weights[0] * cluster[1].i + pca_vectors[vertex_index]->weights[1] * cluster[1].j + pca_vectors[vertex_index]->weights[2] * cluster[1].k + pca_vectors[vertex_index]->weights[3] * cluster[1].l + cluster[0].i;
			colors[vertex_index].green = pca_vectors[vertex_index]->weights[0] * cluster[2].i + pca_vectors[vertex_index]->weights[1] * cluster[2].j + pca_vectors[vertex_index]->weights[2] * cluster[2].k + pca_vectors[vertex_index]->weights[3] * cluster[2].l + cluster[0].j;
			colors[vertex_index].blue = pca_vectors[vertex_index]->weights[0] * cluster[3].i + pca_vectors[vertex_index]->weights[1] * cluster[3].j + pca_vectors[vertex_index]->weights[2] * cluster[3].k + pca_vectors[vertex_index]->weights[3] * cluster[3].l + cluster[0].k;
		}

		color->red = clamp(shade_scalar(colors[0].red, colors[1].red, colors[2].red, s, t), 0.0f, 1.0f);
		color->green = clamp(shade_scalar(colors[0].green, colors[1].green, colors[2].green, s, t), 0.0f, 1.0f);
		color->blue = clamp(shade_scalar(colors[0].blue, colors[1].blue, colors[2].blue, s, t), 0.0f, 1.0f);
		result = true;
	}
	else
	{
		result = false;
	}

	return result;
}
