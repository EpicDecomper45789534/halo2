/*
STRUCTURES.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "math/color_math.h"
#include "math/geometry.h"
#include "math/real_math.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer.h"
#include "render/render.h"
#include "scenario/fog_definitions.h"
#include "scenario/scenario.h"
#include "scenario/sky_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_detail_objects.h"
#include "structures/structure_render.h"
#include "structures/structure_runtime_decals.h"
#include "structures/structures.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\structures\\structures.c"

enum
{
	_render_fog_planar_mode_none = 0,
	_render_fog_planar_mode_surface,
	_render_fog_planar_mode_immersed
};

enum
{
	_render_fog_runtime_screen_use_sky_interpolator_bit = 0
};

#define STRUCTURE_TEST_VECTOR_STEP (1.0f / 4096.0f)

/* ---------- prototypes */

static short structure_clusters_in_sphere_recursive(short cluster_index, real_point3d const *position, real radius, short maximum_count, short *intersected_indices);

/* ---------- globals */

boolean debug_fog_planes;

static struct
{
	boolean initialized;
	boolean cluster_marker_initialized;
	long cluster_marker;
	long cluster_magic_numbers[MAXIMUM_CLUSTERS_PER_STRUCTURE];
} structure_globals;

/* ---------- public code */

void structures_initialize(
	void)
{
	structure_detail_objects_initialize();
	structure_decals_initialize();

	return;
}

void structures_initialize_for_new_map(
	void)
{
	structure_detail_objects_initialize_for_new_map();
	structure_decals_initialize_for_new_map();

	return;
}

void structures_dispose_from_old_map(
	void)
{
	structure_decals_dispose_from_old_map();
	structure_detail_objects_dispose_from_old_map();

	return;
}

void structures_dispose(
	void)
{
	structure_decals_dispose();
	structure_detail_objects_dispose();

	return;
}

void structure_cluster_marker_begin(
	void)
{
	match_assert(THIS_FILE, 259, !structure_globals.cluster_marker_initialized);

	structure_globals.cluster_marker++;
	structure_globals.cluster_marker_initialized= TRUE;

	return;
}

boolean structure_cluster_unmarked(
	short cluster_index)
{
	match_assert(THIS_FILE, 270, structure_globals.cluster_marker_initialized);
	match_assert(THIS_FILE, 271, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

	if (structure_globals.cluster_magic_numbers[cluster_index]!=structure_globals.cluster_marker)
	{
		return TRUE;
	}
	else
	{
		return FALSE;
	}
}

boolean structure_cluster_mark(
	short cluster_index)
{
	boolean result;

	match_assert(THIS_FILE, 286, structure_globals.cluster_marker_initialized);
	match_assert(THIS_FILE, 287, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

	if (structure_globals.cluster_magic_numbers[cluster_index]!=structure_globals.cluster_marker)
	{
		structure_globals.cluster_magic_numbers[cluster_index]= structure_globals.cluster_marker;
		result= TRUE;
	}
	else
	{
		result= FALSE;
	}

	return result;
}

void structure_cluster_marker_end(
	void)
{
	match_assert(THIS_FILE, 304, structure_globals.cluster_marker_initialized);

	structure_globals.cluster_marker_initialized= FALSE;

	return;
}

boolean structure_render_surface_from_point_and_leaf(
	real_point3d const *point,
	long leaf_index,
	long plane_index,
	short *lightmap_index,
	short *material_index,
	long *surface_index,
	real *s,
	real *t)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();
	struct structure_leaf *leaf= TAG_BLOCK_GET_ELEMENT(&structure_bsp->leaves, leaf_index&LONG_MAX, struct structure_leaf);
	boolean success= FALSE;
	long surface_reference_index;

	for (surface_reference_index= leaf->first_surface_reference_index;
		surface_reference_index<leaf->surface_reference_count+leaf->first_surface_reference_index;
		surface_reference_index++)
	{
		struct structure_surface_reference *reference= TAG_BLOCK_GET_ELEMENT(&structure_bsp->surface_references, surface_reference_index, struct structure_surface_reference);

		if (reference->bsp3d_node_index!=NONE)
		{
			struct bsp3d_node *node= TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure_bsp->collision_bsp, 0, struct collision_bsp)->bsp3d.nodes, reference->bsp3d_node_index, struct bsp3d_node);

			if (node->plane_index==plane_index)
			{
				struct structure_surface *surface= TAG_BLOCK_GET_ELEMENT(&structure_bsp->surfaces, reference->surface_index, struct structure_surface);
				struct structure_lightmap *lightmap;
				struct structure_material *material;

				structure_bsp_find_material_for_surface(structure_bsp, reference->surface_index, lightmap_index, material_index);
				lightmap= TAG_BLOCK_GET_ELEMENT(&structure_bsp->lightmaps, *lightmap_index, struct structure_lightmap);
				material= TAG_BLOCK_GET_ELEMENT(&lightmap->materials, *material_index, struct structure_material);

				if (material->vertices.type==0 || material->vertices.type==1)
				{
					real_point3d points[3];

					environment_vertex_compressed_get_point((struct environment_vertex_compressed *)material->compressed_vertex_data.address+surface->vertex_indices[0], &points[0]);
					environment_vertex_compressed_get_point((struct environment_vertex_compressed *)material->compressed_vertex_data.address+surface->vertex_indices[1], &points[1]);
					environment_vertex_compressed_get_point((struct environment_vertex_compressed *)material->compressed_vertex_data.address+surface->vertex_indices[2], &points[2]);

					if (point_in_triangle3d(point, &points[0], &points[1], &points[2], s, t))
					{
						*surface_index= reference->surface_index;
						success= TRUE;
						break;
					}
				}
			}
		}
	}

	return success;
}

long structure_get_planar_fog_definition_index(
	struct structure_bsp const *structure_bsp,
	short cluster_index,
	boolean get_fog_from_sky)
{
	long definition_index= NONE;

	if (cluster_index!=NONE)
	{
		struct structure_cluster *cluster= TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, struct structure_cluster);

		if (get_fog_from_sky)
		{
			struct sky *sky= scenario_get_sky(0);

			if (sky)
			{
				definition_index= sky->indoor_fog_plane.index;
			}
		}
		else if (cluster->fog_designator!=NONE)
		{
			short region_index;

			if (cluster->fog_designator&FLAG(_cluster_fog_designator_plane_bit))
			{
				region_index= TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_planes, cluster->fog_designator&MASK(_cluster_fog_designator_plane_bit), struct structure_fog_plane)->region_index;
			}
			else
			{
				region_index= cluster->fog_designator&MASK(_cluster_fog_designator_plane_bit);
			}

			if (region_index!=NONE)
			{
				struct structure_fog_region *region= TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_regions, region_index, struct structure_fog_region);

				if (region->fog_palette_index!=NONE)
				{
					definition_index= TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_palette, region->fog_palette_index, struct structure_fog_palette_entry)->fog.index;
				}
			}
		}
	}

	return definition_index;
}

boolean sphere_intersects_cluster_portal(
	struct structure_bsp *structure_bsp,
	short portal_index,
	real_point3d const *point,
	real radius)
{
	struct structure_cluster_portal *portal= TAG_BLOCK_GET_ELEMENT(&structure_bsp->cluster_portals, portal_index, struct structure_cluster_portal);
	real planar_distance= (real)fabs(plane3d_distance_to_point(
		TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure_bsp->collision_bsp, 0, struct collision_bsp)->bsp3d.planes, portal->plane_index, real_plane3d),
		point));

	if (planar_distance<radius)
	{
		if (distance_squared3d(point, &portal->centroid)<(radius+portal->bounding_radius)*(radius+portal->bounding_radius))
		{
			real_point2d projected_points[MAXIMUM_VERTICES_PER_CLUSTER_PORTAL];
			real_point2d projected_centroid;
			real_plane3d *plane= TAG_BLOCK_GET_ELEMENT(&global_bsp3d_get()->planes, portal->plane_index, real_plane3d);
			short projection= projection_from_vector3d(&plane->n);
			short sign= projection_sign_from_vector3d(&plane->n, projection);
			short vertex_index;

			project_point3d(point, projection, sign, &projected_centroid);

			for (vertex_index= 0; vertex_index<portal->vertices.count; vertex_index++)
			{
				project_point3d(
					TAG_BLOCK_GET_ELEMENT(&portal->vertices, vertex_index, real_point3d),
					projection,
					sign,
					&projected_points[vertex_index]);
			}

			if (convex_hull2d_test_circle((short)portal->vertices.count, projected_points, &projected_centroid, square_root(radius*radius-planar_distance*planar_distance)))
			{
				return TRUE;
			}
		}
	}

	return FALSE;
}

short structure_clusters_in_cone(
	short position_cluster_index,
	real_point3d const *position,
	real_vector3d const *direction,
	real distance,
	real sine,
	real cosine,
	short maximum_cluster_count,
	short *cluster_indices)
{
	short cluster_count= 0;

	structure_cluster_marker_begin();

	{
		struct structure_bsp *structure_bsp= global_structure_bsp_get();
		short cluster_stack[MAXIMUM_CLUSTERS_PER_STRUCTURE];
		short stack_depth= 0;

		structure_cluster_mark(position_cluster_index);
		match_assert(THIS_FILE, 223, stack_depth<MAXIMUM_CLUSTERS_PER_STRUCTURE);
		cluster_stack[stack_depth++]= position_cluster_index;

		while (stack_depth>0 && cluster_count<maximum_cluster_count)
		{
			short cluster_index= cluster_stack[--stack_depth];
			struct structure_cluster *cluster= TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, struct structure_cluster);
			short portal_index_index;

			cluster_indices[cluster_count++]= cluster_index;

			for (portal_index_index= 0; portal_index_index<cluster->portal_indices.count; portal_index_index++)
			{
				short portal_index= *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, portal_index_index, short);
				struct structure_cluster_portal *portal= TAG_BLOCK_GET_ELEMENT(&structure_bsp->cluster_portals, portal_index, struct structure_cluster_portal);
				short next_cluster_index= portal->cluster_indices[0]==cluster_index ? portal->cluster_indices[1] : portal->cluster_indices[0];

				if (structure_cluster_unmarked(next_cluster_index) &&
					sphere_intersects_cone3d(&portal->centroid, portal->bounding_radius, position, direction, distance, sine, cosine))
				{
					structure_cluster_mark(next_cluster_index);
					match_assert(THIS_FILE, 245, stack_depth<MAXIMUM_CLUSTERS_PER_STRUCTURE);
					cluster_stack[stack_depth++]= next_cluster_index;
				}
			}
		}
	}

	structure_cluster_marker_end();

	return cluster_count;
}

boolean structure_test_vector(
	real_point3d const *p,
	real_vector3d const *v,
	real_point3d *collision_point,
	short *lightmap_index,
	short *material_index,
	long *surface_index,
	real *s,
	real *t)
{
	boolean found= FALSE;
	struct collision_result collision;
	boolean done;

	match_assert(THIS_FILE, 392, p);
	match_assert(THIS_FILE, 393, v);
	match_assert(THIS_FILE, 394, material_index);
	match_assert(THIS_FILE, 395, surface_index);
	match_assert(THIS_FILE, 396, s);
	match_assert(THIS_FILE, 397, t);

	*collision_point= *p;

	do
	{
		done= TRUE;

		collision_log_begin_user(THIS_FILE, 406, _collision_user_structure_lighting);

		if (collision_test_vector(FLAG(_collision_test_front_facing_surfaces_bit)|FLAG(_collision_test_structure_bit), collision_point, v, NONE, &collision))
		{
			struct structure_bsp *structure_bsp= global_structure_bsp_get();

			*collision_point= collision.point;

			if (structure_render_surface_from_point_and_leaf(collision_point, collision.location.leaf_index, collision.plane_designator&LONG_MAX, lightmap_index, material_index, surface_index, s, t) &&
				TAG_BLOCK_GET_ELEMENT(&structure_bsp->lightmaps, *lightmap_index, struct structure_lightmap)->bitmap_index!=NONE)
			{
				found= TRUE;
			}
			else if (collision.flags&1)
			{
				point_from_line3d(collision_point, v, STRUCTURE_TEST_VECTOR_STEP, collision_point);
				done= FALSE;
			}
		}

		collision_log_end_user(THIS_FILE, 426);
	}
	while (!done);

	return found;
}

void structure_get_planar_fog(
	short cluster_index,
	struct render_fog *fog)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();
	boolean fog_from_sky= FALSE;
	long definition_index;

	match_assert(THIS_FILE, 497, fog);

	fog->planar_mode= _render_fog_planar_mode_none;
	fog->fog_definition_flags= 0;
	fog->screen= NULL;

	definition_index= structure_get_planar_fog_definition_index(structure_bsp, cluster_index, FALSE);
	if (definition_index==NONE)
	{
		definition_index= structure_get_planar_fog_definition_index(structure_bsp, cluster_index, TRUE);
		fog_from_sky= TRUE;
	}

	if (definition_index!=NONE)
	{
		struct structure_bsp *structure= global_structure_bsp_get();
		struct structure_cluster *cluster= TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, struct structure_cluster);
		struct fog_definition *definition= (struct fog_definition *)tag_get(FOG_DEFINITION_TAG, definition_index);

		if (fog_from_sky)
		{
			fog->runtime_flags|= FLAG(_render_fog_runtime_screen_use_sky_interpolator_bit);
			fog->fog_definition_flags= (word)definition->flags;
			fog->screen= &definition->screen;
		}
		else
		{
			if (cluster->fog_designator&FLAG(_cluster_fog_designator_plane_bit))
			{
				fog->planar_mode= _render_fog_planar_mode_surface;
				fog->plane= TAG_BLOCK_GET_ELEMENT(&structure->fog_planes, cluster->fog_designator&MASK(_cluster_fog_designator_plane_bit), struct structure_fog_plane)->plane;
			}
			else
			{
				fog->planar_mode= _render_fog_planar_mode_immersed;
			}

			fog->planar_color= definition->color;
			fog->planar_maximum_density= definition->maximum_density;
			fog->planar_maximum_depth= definition->maximum_depth;
			fog->planar_maximum_distance= definition->maximum_distance;

			if (cluster->fog_designator&FLAG(_cluster_fog_designator_plane_bit))
			{
				struct structure_fog_plane *plane= TAG_BLOCK_GET_ELEMENT(&structure->fog_planes, cluster->fog_designator&MASK(_cluster_fog_designator_plane_bit), struct structure_fog_plane);
				real offset= definition->animation_distance*0.0f;
				real_vector3d offset_vector;

				fog->plane.d+= offset;
				scale_vector3d(&fog->plane.n, offset, &offset_vector);
				structure_render_set_fog_offset(&offset_vector);
			}

			fog->fog_definition_flags= (word)definition->flags;
			fog->screen= &definition->screen;
		}
	}

	return;
}

void render_debug_fog_planes(
	void)
{
	if (debug_fog_planes)
	{
		if (render.fog.planar_mode==_render_fog_planar_mode_surface && render.cluster_index!=NONE)
		{
			struct structure_bsp *structure_bsp= global_structure_bsp_get();
			struct structure_cluster *cluster= TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, render.cluster_index, struct structure_cluster);
			struct structure_fog_plane *plane= TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_planes, cluster->fog_designator&MASK(_cluster_fog_designator_plane_bit), struct structure_fog_plane);
			short vertex_index;

			for (vertex_index= 0; vertex_index<plane->vertices.count; vertex_index++)
			{
				short next_vertex_index= (vertex_index+1)%plane->vertices.count;
				real_point3d *vertex= TAG_BLOCK_GET_ELEMENT(&plane->vertices, vertex_index, real_point3d);
				real_point3d *next_vertex= TAG_BLOCK_GET_ELEMENT(&plane->vertices, next_vertex_index, real_point3d);
				real_point3d offset_vertex;
				real_point3d next_offset_vertex;

				point_from_line3d(vertex, &plane->plane.n, -render.fog.planar_maximum_distance, &offset_vertex);
				point_from_line3d(next_vertex, &plane->plane.n, -render.fog.planar_maximum_distance, &next_offset_vertex);
				rasterizer_debug_line(vertex, next_vertex, global_real_argb_white);
				rasterizer_debug_line(&offset_vertex, &next_offset_vertex, global_real_argb_black);
				rasterizer_debug_line_shaded(vertex, &offset_vertex, global_real_argb_white, global_real_argb_black);
				rasterizer_debug_line_shaded(next_vertex, &next_offset_vertex, global_real_argb_white, global_real_argb_black);
			}
		}
	}

	return;
}

short structure_clusters_in_sphere(
	short cluster_index,
	real_point3d const *position,
	real radius,
	short maximum_count,
	short *intersected_indices)
{
	short intersected_count= 0;

	match_assert(THIS_FILE, 134, position);
	match_assert(THIS_FILE, 135, radius>=0.f);
	match_assert(THIS_FILE, 136, maximum_count>0);
	match_assert(THIS_FILE, 137, intersected_indices);

	if (cluster_index!=NONE)
	{
		if (radius>0.0f)
		{
			structure_cluster_marker_begin();
			intersected_count= structure_clusters_in_sphere_recursive(cluster_index, position, radius, maximum_count, intersected_indices);
			structure_cluster_marker_end();
		}
		else if (maximum_count>0)
		{
			intersected_count= 1;
			*intersected_indices= cluster_index;
		}
	}

	return intersected_count;
}

/* ---------- private code */

static short structure_clusters_in_sphere_recursive(
	short cluster_index,
	real_point3d const *position,
	real radius,
	short maximum_count,
	short *intersected_indices)
{
	short result_count= 0;
	struct structure_bsp *structure_bsp= global_structure_bsp_get();
	struct structure_cluster *cluster= TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, struct structure_cluster);
	short portal_index_index;

	if (maximum_count-->0)
	{
		*intersected_indices++= cluster_index;
	}

	structure_cluster_mark(cluster_index);
	result_count++;

	for (portal_index_index= 0; portal_index_index<cluster->portal_indices.count; portal_index_index++)
	{
		short portal_index= *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, portal_index_index, short);
		struct structure_cluster_portal *portal= TAG_BLOCK_GET_ELEMENT(&structure_bsp->cluster_portals, portal_index, struct structure_cluster_portal);
		short next_cluster_index= portal->cluster_indices[0]==cluster_index ? portal->cluster_indices[1] : portal->cluster_indices[0];

		if (structure_cluster_unmarked(next_cluster_index) &&
			sphere_intersects_cluster_portal(structure_bsp, portal_index, position, radius))
		{
			short count= structure_clusters_in_sphere_recursive(next_cluster_index, position, radius, maximum_count, intersected_indices);

			result_count+= count;
			maximum_count-= count;
			intersected_indices+= count;
		}
	}

	return result_count;
}
