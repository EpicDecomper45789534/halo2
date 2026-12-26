/*
STRUCTURE_RENDER.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "cseries/sort.h"
#include "physics/breakable_surfaces.h"
#include "rasterizer/rasterizer.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "structures/leaf_map.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_render.h"
#include "structures/structure_visibility.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\structures\\structure_render.c"

enum
{
	MAXIMUM_LIGHT_SURFACES = 4096
};

/* ---------- types */

typedef void (*structure_render_begin_proc)(struct bitmap_data const *lightmap);
typedef void (*structure_render_draw_proc)(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffers);
typedef void (*structure_render_end_proc)(void);
typedef void (*structure_render_submit_proc)(struct shader const *shader, short shader_permutation_index, struct bitmap_data const *lightmap, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffers, real_point3d const *centroid, real_plane3d const *plane, real_vector3d const *offset, struct render_lighting const *render_lighting, unsigned long geometry_flags);

/* ---------- prototypes */

static boolean compare_surface_indices(long surface_index0, long surface_index1);
static void structure_render_dynamic_triangles_from_bitvector(short surface_count, long *surface_indices, unsigned long const *surface_flags, struct rasterizer_triangle *triangles);
static void structure_render_dynamic_triangles_from_indices(short surface_count, long *surface_indices, struct rasterizer_triangle *triangles);
static long structure_render_build_dynamic_triangles(long *surface_indices, short surface_count, unsigned long const *surface_flags);
static void structure_render_pass(long *surface_indices, short surface_count, long dynamic_triangle_buffer_index, structure_render_begin_proc begin, structure_render_draw_proc draw, structure_render_end_proc end, structure_render_submit_proc submit);

/* ---------- globals */

long debug_leaf_index= NONE;
long debug_leaf_portal_index= NONE;
boolean debug_leaf_portals;

static struct
{
	boolean dynamic_triangles_valid;
	long dynamic_triangle_buffer_index;
	boolean fog_offset_valid;
	real_vector3d fog_offset;
} structure_render_globals;

/* ---------- public code */

void structure_render_set_fog_offset(
	real_vector3d const *offset)
{
	match_assert(THIS_FILE, 103, !structure_render_globals.fog_offset_valid);

	structure_render_globals.fog_offset_valid= TRUE;
	structure_render_globals.fog_offset= *offset;

	return;
}

void structure_render_preprocess(
	void)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();

	profile_function_enter(render_structure_build_triangle_arrays);
	structure_render_globals.dynamic_triangle_buffer_index= structure_render_build_dynamic_triangles(
		render.environment_surface_indices, render.environment_surface_count, render.environment_surface_flags);
	profile_function_exit(render_structure_build_triangle_arrays);

	structure_render_globals.dynamic_triangles_valid= structure_render_globals.dynamic_triangle_buffer_index!=NONE;

	if (debug_leaf_index>=0 && debug_leaf_index<structure_bsp->leaf_map.leaves.count)
	{
		render_debug_leaf_portals(&structure_bsp->leaf_map, debug_leaf_index);
	}

	if (debug_leaf_portal_index>=0 && debug_leaf_portal_index<structure_bsp->leaf_map.portals.count)
	{
		render_debug_leaf_portal(&structure_bsp->leaf_map, debug_leaf_portal_index);
	}

	if (debug_leaf_portals)
	{
		long portal_index;

		for (portal_index= 0; portal_index<structure_bsp->leaf_map.portals.count; portal_index++)
		{
			TAG_BLOCK_GET_ELEMENT(&structure_bsp->leaf_map.portals, portal_index, struct map_portal);
			render_debug_leaf_portal(&structure_bsp->leaf_map, portal_index);
		}
	}

	structure_render_globals.fog_offset_valid= FALSE;
	structure_render_globals.fog_offset= *global_zero_vector3d;

	return;
}

void structure_render_lightmaps(
	void)
{
	profile_function_enter(render_structure_lightmaps);

	if (structure_render_globals.dynamic_triangles_valid)
	{
		short lightmap_mode= rasterizer_globals.lightmap_mode;

		if (global_structure_bsp_get()->lightmap_group.index==NONE && rasterizer_globals.lightmap_mode==0)
		{
			rasterizer_globals.lightmap_mode= 1;
		}

		rasterizer_environment_lightmaps_begin();
		structure_render_pass(render.environment_surface_indices, render.environment_surface_count, structure_render_globals.dynamic_triangle_buffer_index,
			rasterizer_environment_lightmap_begin, rasterizer_environment_lightmap_draw, rasterizer_environment_lightmap_end, NULL);
		rasterizer_environment_lightmaps_end();
		rasterizer_globals.lightmap_mode= lightmap_mode;
	}

	profile_function_exit(render_structure_lightmaps);

	return;
}

void structure_render_diffuse_texture(
	void)
{
	profile_function_enter(render_structure_diffuse_textures);

	if (structure_render_globals.dynamic_triangles_valid)
	{
		rasterizer_environment_diffuse_textures_begin();
		structure_render_pass(render.environment_surface_indices, render.environment_surface_count, structure_render_globals.dynamic_triangle_buffer_index,
			NULL, rasterizer_environment_diffuse_texture_draw, NULL, NULL);
		rasterizer_environment_diffuse_textures_end();
	}

	profile_function_exit(render_structure_diffuse_textures);

	return;
}

void structure_render_specular_lightmaps(
	void)
{
	if (structure_render_globals.dynamic_triangles_valid)
	{
		short lightmap_mode= rasterizer_globals.lightmap_mode;

		if (global_structure_bsp_get()->lightmap_group.index==NONE && rasterizer_globals.lightmap_mode==0)
		{
			rasterizer_globals.lightmap_mode= 1;
		}

		rasterizer_environment_specular_lightmaps_begin();
		structure_render_pass(render.environment_surface_indices, render.environment_surface_count, structure_render_globals.dynamic_triangle_buffer_index,
			rasterizer_environment_specular_lightmap_begin, rasterizer_environment_specular_lightmap_draw, rasterizer_environment_specular_lightmap_end, NULL);
		rasterizer_environment_specular_lightmaps_end();
		rasterizer_globals.lightmap_mode= lightmap_mode;
	}

	return;
}

void structure_render_reflection_lightmap_masks(
	void)
{
	if (structure_render_globals.dynamic_triangles_valid)
	{
		rasterizer_environment_reflection_lightmap_masks_begin();
		structure_render_pass(render.environment_surface_indices, render.environment_surface_count, structure_render_globals.dynamic_triangle_buffer_index,
			rasterizer_environment_reflection_lightmap_mask_begin, rasterizer_environment_reflection_lightmap_mask_draw, rasterizer_environment_reflection_lightmap_mask_end, NULL);
		rasterizer_environment_reflection_lightmap_masks_end();
	}

	return;
}

void structure_render_reflection_mirrors(
	void)
{
	if (structure_render_globals.dynamic_triangles_valid)
	{
		rasterizer_environment_reflection_mirrors_begin();
		structure_render_pass(render.environment_surface_indices, render.environment_surface_count, structure_render_globals.dynamic_triangle_buffer_index,
			NULL, rasterizer_environment_reflection_mirror_draw, NULL, NULL);
		rasterizer_environment_reflection_mirrors_end();
	}

	return;
}

void structure_render_reflections(
	void)
{
	profile_function_enter(render_structure_reflections);

	if (structure_render_globals.dynamic_triangles_valid)
	{
		rasterizer_environment_reflections_begin();
		structure_render_pass(render.environment_surface_indices, render.environment_surface_count, structure_render_globals.dynamic_triangle_buffer_index,
			NULL, rasterizer_environment_reflection_draw, NULL, NULL);
		rasterizer_environment_reflections_end();
	}

	profile_function_exit(render_structure_reflections);

	return;
}

void structure_render_transparent_geometry(
	void)
{
	profile_function_enter(render_structure_transparent_geometry);

	if (structure_render_globals.dynamic_triangles_valid)
	{
		rasterizer_environment_transparent_geometry_begin();
		structure_render_pass(render.environment_surface_indices, render.environment_surface_count, structure_render_globals.dynamic_triangle_buffer_index,
			NULL, NULL, NULL, rasterizer_environment_transparent_geometry_submit);
		rasterizer_environment_transparent_geometry_end();
	}

	profile_function_exit(render_structure_transparent_geometry);

	return;
}

void structure_render_fog(
	void)
{
	profile_function_enter(render_structure_fog);

	if (structure_render_globals.dynamic_triangles_valid)
	{
		rasterizer_environment_fog_begin();
		structure_render_pass(render.environment_surface_indices, render.environment_surface_count, structure_render_globals.dynamic_triangle_buffer_index,
			NULL, rasterizer_environment_fog_draw, NULL, NULL);
		rasterizer_environment_fog_end();
	}

	profile_function_exit(render_structure_fog);

	return;
}

void structure_render_fog_screen(
	void)
{
	if (structure_render_globals.dynamic_triangles_valid)
	{
		rasterizer_environment_fog_screen_begin(0);
		structure_render_pass(render.environment_surface_indices, render.environment_surface_count, structure_render_globals.dynamic_triangle_buffer_index,
			NULL, rasterizer_environment_fog_screen_draw, NULL, NULL);
		rasterizer_environment_fog_screen_end();
		rasterizer_environment_fog_screen_begin(1);
		structure_render_pass(render.environment_surface_indices, render.environment_surface_count, structure_render_globals.dynamic_triangle_buffer_index,
			NULL, rasterizer_environment_fog_screen_draw, NULL, NULL);
		rasterizer_environment_fog_screen_end();
	}

	return;
}

void structure_render_specular_light(
	struct rasterizer_light_submit_parameters const *light,
	real_point3d const *center,
	real radius,
	short cluster_count,
	short *cluster_indices)
{
	long local_surface_indices[MAXIMUM_LIGHT_SURFACES];
	long *surface_indices= local_surface_indices;

	profile_function_enter(render_structure_specular_lights);
	{
		long surface_count;
		long dynamic_triangle_buffer_index;

		if (cluster_indices)
		{
			surface_count= structure_visibility_build_surfaces(local_surface_indices, MAXIMUM_LIGHT_SURFACES, center, radius, NULL, 0, NULL, cluster_count, cluster_indices);
			dynamic_triangle_buffer_index= structure_render_build_dynamic_triangles(local_surface_indices, surface_count, NULL);
		}
		else
		{
			dynamic_triangle_buffer_index= structure_render_globals.dynamic_triangle_buffer_index;
			surface_count= render.environment_surface_count;
			surface_indices= render.environment_surface_indices;
		}

		if (dynamic_triangle_buffer_index!=NONE)
		{
			profile_function_enter(render_structure_specular_lights_draw);
			rasterizer_environment_specular_light_begin((long)light);
			structure_render_pass(surface_indices, surface_count, dynamic_triangle_buffer_index, NULL, rasterizer_environment_specular_light_draw, NULL, NULL);
			rasterizer_environment_specular_light_end();
			if (cluster_indices)
			{
				rasterizer_dynamic_triangles_delete(dynamic_triangle_buffer_index);
			}
			profile_function_exit(render_structure_specular_lights_draw);
		}
	}
	profile_function_exit(render_structure_specular_lights);

	return;
}

void structure_render_diffuse_light(
	struct rasterizer_light_submit_parameters const *light,
	real_point3d const *center,
	real radius,
	short cluster_count,
	short *cluster_indices)
{
	long local_surface_indices[MAXIMUM_LIGHT_SURFACES];
	long *surface_indices= local_surface_indices;

	profile_function_enter(render_structure_diffuse_lights);
	{
		long surface_count;
		long dynamic_triangle_buffer_index;

		if (cluster_indices)
		{
			surface_count= structure_visibility_build_surfaces(local_surface_indices, MAXIMUM_LIGHT_SURFACES, center, radius, NULL, 0, NULL, cluster_count, cluster_indices);
			dynamic_triangle_buffer_index= structure_render_build_dynamic_triangles(local_surface_indices, surface_count, NULL);
		}
		else
		{
			dynamic_triangle_buffer_index= structure_render_globals.dynamic_triangle_buffer_index;
			surface_count= render.environment_surface_count;
			surface_indices= render.environment_surface_indices;
		}

		if (dynamic_triangle_buffer_index!=NONE)
		{
			profile_function_enter(render_structure_diffuse_lights_draw);
			rasterizer_environment_diffuse_light_begin((long)light);
			structure_render_pass(surface_indices, surface_count, dynamic_triangle_buffer_index, NULL, rasterizer_environment_diffuse_light_draw, NULL, NULL);
			if (cluster_indices)
			{
				rasterizer_dynamic_triangles_delete(dynamic_triangle_buffer_index);
			}
			rasterizer_environment_diffuse_light_end();
			profile_function_exit(render_structure_diffuse_lights_draw);
		}
	}
	profile_function_exit(render_structure_diffuse_lights);

	return;
}

void structure_render_shadow(
	real_point3d const *center,
	real radius,
	real_rectangle3d const *bounds,
	short plane_count,
	real_plane3d const *planes)
{
	long surface_indices[MAXIMUM_LIGHT_SURFACES];

	profile_function_enter(render_structure_shadows);
	{
		long surface_count= structure_visibility_build_surfaces(surface_indices, MAXIMUM_LIGHT_SURFACES, center, radius, bounds, plane_count, planes, 0, NULL);
		long dynamic_triangle_buffer_index= structure_render_build_dynamic_triangles(surface_indices, surface_count, NULL);

		if (dynamic_triangle_buffer_index!=NONE)
		{
			profile_function_enter(render_structure_shadows_draw);
			structure_render_pass(surface_indices, surface_count, dynamic_triangle_buffer_index, NULL, rasterizer_environment_shadow_draw, NULL, NULL);
			rasterizer_dynamic_triangles_delete(dynamic_triangle_buffer_index);
			profile_function_exit(render_structure_shadows_draw);
		}
	}
	profile_function_exit(render_structure_shadows);

	return;
}

/* ---------- private code */

static boolean compare_surface_indices(
	long surface_index0,
	long surface_index1)
{
	if (surface_index1>surface_index0)
	{
		return FALSE;
	}
	else if (surface_index1<surface_index0)
	{
		return TRUE;
	}

	return FALSE;
}

static void structure_render_dynamic_triangles_from_bitvector(
	short surface_count,
	long *surface_indices,
	unsigned long const *surface_flags,
	struct rasterizer_triangle *triangles)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();
	short surface_index_index= 0;
	long surface_index= 0;

	while (surface_index<structure_bsp->surfaces.count)
	{
		if (*surface_flags)
		{
			short bit_index;

			for (bit_index= 0; bit_index<32 && surface_index<structure_bsp->surfaces.count; bit_index++, surface_index++)
			{
				if (TEST_FLAG(*surface_flags, bit_index))
				{
					struct structure_surface *surface= TAG_BLOCK_GET_ELEMENT(&structure_bsp->surfaces, surface_index, struct structure_surface);

					match_assert(THIS_FILE, 421, surface_index_index>=0 && surface_index_index<surface_count);

					*surface_indices++= surface_index;
					triangles[surface_index_index].vertex_indices[0]= surface->vertex_indices[0];
					triangles[surface_index_index].vertex_indices[1]= surface->vertex_indices[1];
					triangles[surface_index_index].vertex_indices[2]= surface->vertex_indices[2];
					surface_index_index++;
				}
			}
		}
		else
		{
			surface_index+= 32;
		}

		surface_flags++;
	}

	return;
}

static void structure_render_dynamic_triangles_from_indices(
	short surface_count,
	long *surface_indices,
	struct rasterizer_triangle *triangles)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();
	short surface_index_index;

	qsort_4byte(surface_indices, surface_count, compare_surface_indices);

	for (surface_index_index= 0; surface_index_index<surface_count; surface_index_index++, triangles++)
	{
		struct structure_surface *surface= TAG_BLOCK_GET_ELEMENT(&structure_bsp->surfaces, surface_indices[surface_index_index], struct structure_surface);

		triangles->vertex_indices[0]= surface->vertex_indices[0];
		triangles->vertex_indices[1]= surface->vertex_indices[1];
		triangles->vertex_indices[2]= surface->vertex_indices[2];
	}

	return;
}

static long structure_render_build_dynamic_triangles(
	long *surface_indices,
	short surface_count,
	unsigned long const *surface_flags)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();
	long dynamic_triangle_buffer_index= NONE;

	if (surface_count>0)
	{
		dynamic_triangle_buffer_index= rasterizer_dynamic_triangles_new(surface_count);
		if (dynamic_triangle_buffer_index!=NONE)
		{
			struct rasterizer_triangle *triangles= rasterizer_dynamic_triangles_lock(dynamic_triangle_buffer_index);

			match_assert(THIS_FILE, 486, triangles);

			if (surface_flags)
			{
				structure_render_dynamic_triangles_from_bitvector(surface_count, surface_indices, surface_flags, triangles);
			}
			else
			{
				structure_render_dynamic_triangles_from_indices(surface_count, surface_indices, triangles);
			}

			rasterizer_dynamic_triangles_unlock(dynamic_triangle_buffer_index);
		}
		else
		{
			static short error_count= 1;

			if (error_count)
			{
				error(_error_silent, "unable to allocate dynamic structure triangles.");
				error_count= 0;
			}
		}
	}

	return dynamic_triangle_buffer_index;
}

static void structure_render_pass(
	long *surface_indices,
	short surface_count,
	long dynamic_triangle_buffer_index,
	structure_render_begin_proc begin,
	structure_render_draw_proc draw,
	structure_render_end_proc end,
	structure_render_submit_proc submit)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();
	long *end_surface_index= surface_indices+surface_count;
	long first_triangle_index= 0;
	short lightmap_index;

	for (lightmap_index= 0; lightmap_index<structure_bsp->lightmaps.count && surface_indices<end_surface_index; lightmap_index++)
	{
		struct structure_lightmap *lightmap= TAG_BLOCK_GET_ELEMENT(&structure_bsp->lightmaps, lightmap_index, struct structure_lightmap);
		struct structure_material *last_material= TAG_BLOCK_GET_ELEMENT(&lightmap->materials, lightmap->materials.count-1, struct structure_material);

		if (*surface_indices<last_material->first_surface_index+last_material->surface_count)
		{
			struct bitmap_data *bitmap= structure_bsp->lightmap_group.index==NONE ? NULL :
				bitmap_group_try_and_get_bitmap(structure_bsp->lightmap_group.index, lightmap->bitmap_index);
			short material_index;

			if (begin)
			{
				begin(bitmap);
			}

			for (material_index= 0; material_index<lightmap->materials.count && surface_indices<end_surface_index; material_index++)
			{
				struct structure_material *material= TAG_BLOCK_GET_ELEMENT(&lightmap->materials, material_index, struct structure_material);

				if (*surface_indices<material->first_surface_index+material->surface_count)
				{
					long *first_surface_index= surface_indices;
					struct shader *shader= (struct shader *)tag_get('shdr', material->shader.index);
					short triangle_count;

					do
					{
						surface_indices++;
					}
					while (surface_indices<end_surface_index && *surface_indices<material->first_surface_index+material->surface_count);

					triangle_count= (short)(surface_indices-first_surface_index);

					if (breakable_surface_extant(material->breakable_surface_index))
					{
						if (!shader_type_is_transparent(shader->base.type))
						{
							if (draw)
							{
								draw(shader, material->permutation_index, dynamic_triangle_buffer_index, first_triangle_index, triangle_count, &material->vertices);
							}
						}
						else if (submit)
						{
							submit(shader, material->permutation_index, bitmap, dynamic_triangle_buffer_index, first_triangle_index, triangle_count, &material->vertices,
								&material->centroid,
								(material->flags&1) ? &material->plane : NULL,
								(material->flags&2) ? &structure_render_globals.fog_offset : global_zero_vector3d,
								&material->lighting, 0);
						}
					}

					first_triangle_index+= triangle_count;
				}
			}

			if (end)
			{
				end();
			}
		}
	}

	match_vassert(THIS_FILE, 599, surface_indices>=end_surface_index, "there are more surfaces than materials that reference them, stupid.");

	return;
}
