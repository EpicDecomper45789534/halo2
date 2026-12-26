/*
STRUCTURE_VISIBILITY.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "math/color_math.h"
#include "math/geometry.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_geometry.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "scenario/sky_definitions.h"
#include "shaders/shader_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_visibility.h"
#include "structures/structures.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\structures\\structure_visibility.c"

#define PORTAL_HULL_EPSILON 0.0001f

enum
{
	MAXIMUM_PORTAL_HULL_VERTICES = 256
};

enum
{
	_rectangle_outside,
	_rectangle_intersects,
	_rectangle_inside
};

enum
{
	_portal_hull_valid,
	_portal_hull_empty,
	_portal_hull_near_eye
};

/* ---------- macros */

#define valid_portal_hull(hull) ((hull) && (hull)->vertex_count>=0 && (hull)->vertex_count<=MAXIMUM_PORTAL_HULL_VERTICES)

#define RECTANGLE_CORNER_BEHIND(x, y, z, bit) \
	if (plane.n.i*(x) + plane.n.j*(y) + plane.n.k*(z) - plane.d<0.0f) \
	{ \
		behind_flags|= FLAG(bit); \
	}

/* rendered_cluster_get() is expanded in place in builds without asserts */
#ifndef DEBUG
#define rendered_cluster_get(index) (&render.rendered_clusters[index])
#endif

/* ---------- types */

struct portal_hull
{
	short vertex_count;
	real_point2d vertices[MAXIMUM_PORTAL_HULL_VERTICES];
};

/* ---------- prototypes */

static void structure_visibility_traverse_subclusters(struct structure_bsp *structure_bsp);
static void structure_visibility_traverse_surface_lists(struct structure_bsp *structure_bsp);
static long bounding_rectangles_intersect(real_rectangle3d const *rectangle1, real_rectangle3d const *rectangle0);
static long planes_intersect_rectangle(real_rectangle3d const *bounds, short plane_count, real_plane3d const *planes);
static void grow_clipping_rectangle_by_portal_hull(real_rectangle2d *rectangle, struct portal_hull const *hull);
static void render_debug_hull(struct portal_hull const *hull, real_argb_color const *color, real depth);
static short structure_visibility_build_surfaces_traverse_clusters(long *surface_indices, short maximum_surface_count, real_point3d const *cull_sphere_center, real cull_sphere_radius, real_rectangle3d const *cull_bounds, short plane_count, real_plane3d const *planes, unsigned long *surface_flags, short cluster_count, short const *cluster_indices);
static short structure_visibility_build_surfaces_traverse_leaf(long leaf_index, real_rectangle3d const *parent_bounds, unsigned long *surface_flags, long *surface_indices, short maximum_surface_count, real_point3d const *cull_sphere_center, real cull_sphere_radius, real_rectangle3d const *cull_bounds, short plane_count, real_plane3d const *planes, short intersection);
static long portal_hull_from_points(struct render_camera const *camera, struct render_frustum const *frustum, real_plane3d const *plane, short vertex_count, real_point3d const *vertices, short sign, struct portal_hull *result);
static short portal_hull_from_portal(short portal_index, boolean reverse, struct portal_hull *result);
static boolean points_within_distance(short point_count, real_point3d const *points, real distance);
static short structure_visibility_build_surfaces_traverse_node(long node_index, real_rectangle3d const *parent_bounds, unsigned long *surface_flags, long *surface_indices, short maximum_surface_count, real_point3d const *cull_sphere_center, real cull_sphere_radius, real_rectangle3d const *cull_bounds, short plane_count, real_plane3d const *planes, short intersection);
static void structure_visibility_traverse_cluster(short cluster_index, struct portal_hull const *visible_region);
static void structure_visibility_find_clusters(void);

/* ---------- globals */

boolean structures_use_pvs_for_vs;
boolean debug_portals;
real structure_sphere_threshold= 2.0f;

static real_plane3d const portal_near_plane= { 0.0f, 0.0f, -1.0f, 0.0f };

static boolean reimport_warning_issued;
static unsigned long *cluster_visited_flags;
static word rendered_cluster_indices[MAXIMUM_CLUSTERS_PER_STRUCTURE];

/* ---------- public code */

void debug_pvs(
	boolean enable)
{
	structures_use_pvs_for_vs= debug_portals= enable;

	return;
}

void structure_visibility_find_camera(
	struct render_camera const *camera)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();
	long leaf_index= bsp3d_test_point(&TAG_BLOCK_GET_ELEMENT(&structure_bsp->collision_bsp, 0, struct collision_bsp)->bsp3d, 0, &camera->position);

	if (leaf_index!=NONE)
	{
		render.leaf_index= leaf_index;
	}
	else if (render.leaf_index>=structure_bsp->leaves.count)
	{
		render.leaf_index= NONE;
	}

	render.cluster_index= NONE;
	render.visible_sky_index= NONE;
	render.visible_sky_model= FALSE;

	if (render.leaf_index!=NONE)
	{
		struct sky *sky;

		render.cluster_index= TAG_BLOCK_GET_ELEMENT(&structure_bsp->leaves, render.leaf_index&LONG_MAX, struct structure_leaf)->cluster_index;
		render.visible_sky_index= TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, render.cluster_index, struct structure_cluster)->sky_index;
		sky= scenario_get_sky(render.visible_sky_index);
		if (sky && sky->model.index!=NONE)
		{
			render.visible_sky_model= TRUE;
		}
	}

	return;
}

/* ---------- private code */

static void structure_visibility_traverse_subclusters(
	struct structure_bsp *structure_bsp)
{
	short rendered_cluster_index;

	profile_function_enter(render_structure_visibility_subcluster_traversal);

	for (rendered_cluster_index= 0; rendered_cluster_index<render.rendered_cluster_count; rendered_cluster_index++)
	{
		struct rendered_cluster *rendered_cluster;
		struct structure_cluster *cluster;
		struct render_frustum const *frustum;
		short subcluster_index;

		if (render.environment_surface_count>=MAXIMUM_RENDERED_ENVIRONMENT_SURFACES) break;

		rendered_cluster= rendered_cluster_get(rendered_cluster_index);
		cluster= TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, rendered_cluster->cluster_index, struct structure_cluster);
		frustum= (!structures_use_pvs_for_vs && render.cluster_index!=NONE) ? &rendered_cluster->frustum : &render.frustum;

		for (subcluster_index= 0; subcluster_index<cluster->subclusters.count; subcluster_index++)
		{
			struct structure_subcluster *subcluster;

			if (render.environment_surface_count>=MAXIMUM_RENDERED_ENVIRONMENT_SURFACES) break;

			subcluster= TAG_BLOCK_GET_ELEMENT(&cluster->subclusters, subcluster_index, struct structure_subcluster);

			if (render_frustum_cube_visible(frustum, &subcluster->world_bounds, FALSE))
			{
				long const *surface_indices= TAG_BLOCK_GET_ELEMENT(&subcluster->surface_indices, 0, long);
				short index;

				for (index= 0; index<subcluster->surface_indices.count; surface_indices++, index++)
				{
					long surface_index= *surface_indices;

					if (!BIT_VECTOR_TEST_FLAG(render.environment_surface_flags, surface_index))
					{
						if (render.environment_surface_count>=MAXIMUM_RENDERED_ENVIRONMENT_SURFACES) break;

						BIT_VECTOR_SET_FLAG(render.environment_surface_flags, surface_index, TRUE);
						render.environment_surface_count++;
					}
				}
			}
		}
	}

	profile_function_exit(render_structure_visibility_subcluster_traversal);

	return;
}

static void structure_visibility_traverse_surface_lists(
	struct structure_bsp *structure_bsp)
{
	short rendered_cluster_index;

	profile_function_enter(render_structure_visibility_surface_traversal);

	for (rendered_cluster_index= 0; rendered_cluster_index<render.rendered_cluster_count; rendered_cluster_index++)
	{
		struct rendered_cluster *rendered_cluster= rendered_cluster_get(rendered_cluster_index);
		struct structure_cluster *cluster= TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, rendered_cluster->cluster_index, struct structure_cluster);
		long const *surface_index_buffer= (long const *)cluster->surface_indices.address;
		struct render_frustum const *frustum= (!structures_use_pvs_for_vs && render.cluster_index!=NONE) ? &rendered_cluster->frustum : &render.frustum;
		long index= 0;

		while (index<cluster->surface_indices.count)
		{
			struct structure_material *material= TAG_BLOCK_GET_ELEMENT(
				&TAG_BLOCK_GET_ELEMENT(&structure_bsp->lightmaps, surface_index_buffer[0], struct structure_lightmap)->materials,
				surface_index_buffer[1], struct structure_material);
			long end_index;

			surface_index_buffer+= 2;
			end_index= index+*surface_index_buffer+3;
			surface_index_buffer++;
			index+= 3;

			for (; index<end_index; index++)
			{
				long surface_index;

				if (render.environment_surface_count>=MAXIMUM_RENDERED_ENVIRONMENT_SURFACES) break;

				surface_index= *surface_index_buffer++;
				match_assert(THIS_FILE, 416, surface_index_buffer-(long *) cluster->surface_indices.address<=cluster->surface_indices.count);

				if (!BIT_VECTOR_TEST_FLAG(render.environment_surface_flags, surface_index))
				{
					struct structure_surface *surface= TAG_BLOCK_GET_ELEMENT(&structure_bsp->surfaces, surface_index, struct structure_surface);
					struct environment_vertex_compressed const *vertices= (struct environment_vertex_compressed const *)material->compressed_vertex_data.address;

					real_point3d const *p0= &vertices[surface->vertex_indices[0]].position;
					real_point3d const *p1= &vertices[surface->vertex_indices[1]].position;
					real_point3d const *p2= &vertices[surface->vertex_indices[2]].position;

					if (render_frustum_triangle_visible(frustum, p0, p1, p2))
					{
						BIT_VECTOR_SET_FLAG(render.environment_surface_flags, surface_index, TRUE);
						render.environment_surface_count++;
					}
				}
			}
		}
	}

	profile_function_exit(render_structure_visibility_surface_traversal);

	return;
}

static long bounding_rectangles_intersect(
	real_rectangle3d const *rectangle1,
	real_rectangle3d const *rectangle0)
{
	long result;

	if (rectangle0->x1<rectangle1->x0 || rectangle0->x0>rectangle1->x1 ||
		rectangle0->y1<rectangle1->y0 || rectangle0->y0>rectangle1->y1 ||
		rectangle0->z1<rectangle1->z0 || rectangle0->z0>rectangle1->z1)
	{
		result= _rectangle_outside;
	}
	else if (rectangle1->x0<rectangle0->x0 || rectangle1->x1>rectangle0->x1 ||
		rectangle1->y0<rectangle0->y0 || rectangle1->y1>rectangle0->y1 ||
		rectangle1->z0<rectangle0->z0 || rectangle1->z1>rectangle0->z1)
	{
		result= _rectangle_intersects;
	}
	else
	{
		result= _rectangle_inside;
	}

	return result;
}

static long planes_intersect_rectangle(
	real_rectangle3d const *bounds,
	short plane_count,
	real_plane3d const *planes)
{
	real_rectangle3d rectangle= *bounds;
	long partial_flags= 0;
	long plane_index;

	for (plane_index= 0; plane_index<plane_count; plane_index++)
	{
		real_plane3d plane= planes[plane_index];
		short behind_flags= 0;

		RECTANGLE_CORNER_BEHIND(rectangle.x0, rectangle.y0, rectangle.z0, 0);
		RECTANGLE_CORNER_BEHIND(rectangle.x1, rectangle.y0, rectangle.z0, 1);
		RECTANGLE_CORNER_BEHIND(rectangle.x0, rectangle.y1, rectangle.z0, 2);
		RECTANGLE_CORNER_BEHIND(rectangle.x1, rectangle.y1, rectangle.z0, 3);
		RECTANGLE_CORNER_BEHIND(rectangle.x0, rectangle.y0, rectangle.z1, 4);
		RECTANGLE_CORNER_BEHIND(rectangle.x1, rectangle.y0, rectangle.z1, 5);
		RECTANGLE_CORNER_BEHIND(rectangle.x0, rectangle.y1, rectangle.z1, 6);
		RECTANGLE_CORNER_BEHIND(rectangle.x1, rectangle.y1, rectangle.z1, 7);

		if (behind_flags==0xff) return _rectangle_outside;

		partial_flags|= behind_flags;
	}

	if (partial_flags)
	{
		return _rectangle_intersects;
	}

	return _rectangle_inside;
}

/* ---------- public code */

short structure_visibility_find_objects(
	long *object_indices,
	short maximum_object_count,
	long (*get_first_object)(long *iterator, short cluster_index),
	long (*get_next_object)(long *iterator),
	void (*get_bounding_sphere)(long object_index, real_point3d *center, real *radius),
	boolean (*object_unmarked)(long object_index),
	void (*object_mark)(long object_index))
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();
	short object_count= 0;
	short rendered_cluster_index;

	for (rendered_cluster_index= 0; rendered_cluster_index<render.rendered_cluster_count; rendered_cluster_index++)
	{
		struct rendered_cluster *rendered_cluster= rendered_cluster_get(rendered_cluster_index);
		long iterator;
		long object_index;

		for (object_index= get_first_object(&iterator, rendered_cluster->cluster_index);
			object_index!=NONE;
			object_index= get_next_object(&iterator))
		{
			if (object_unmarked(object_index))
			{
				real_point3d center;
				real radius;

				get_bounding_sphere(object_index, &center, &radius);

				if (object_count<maximum_object_count &&
					(render.cluster_index==NONE || render_frustum_sphere_visible(&rendered_cluster->frustum, &center, radius)))
				{
					object_indices[object_count++]= object_index;
					object_mark(object_index);
				}
			}
		}
	}

	return object_count;
}

/* ---------- private code */

static void grow_clipping_rectangle_by_portal_hull(
	real_rectangle2d *rectangle,
	struct portal_hull const *hull)
{
	short vertex_index;
	real_point2d const *vertex;

	match_assert(THIS_FILE, 1231, rectangle);
	match_assert(THIS_FILE, 1232, valid_portal_hull(hull));

	for (vertex_index= 0, vertex= hull->vertices; vertex_index<hull->vertex_count; vertex++, vertex_index++)
	{
		if (rectangle->x0>vertex->x) rectangle->x0= vertex->x;
		if (rectangle->x1<vertex->x) rectangle->x1= vertex->x;
		if (rectangle->y0>vertex->y) rectangle->y0= vertex->y;
		if (rectangle->y1<vertex->y) rectangle->y1= vertex->y;
	}

	return;
}

static void render_debug_hull(
	struct portal_hull const *hull,
	real_argb_color const *color,
	real depth)
{
	real_point3d previous_point;
	short vertex_index;

	if (hull->vertex_count)
	{
		previous_point.x= hull->vertices[hull->vertex_count-1].x;
		previous_point.y= hull->vertices[hull->vertex_count-1].y;
		previous_point.z= -1.0f;
		matrix4x3_transform_point(&render.frustum.view_to_world, &previous_point, &previous_point);
	}

	for (vertex_index= 0; vertex_index<hull->vertex_count; vertex_index++)
	{
		real_point3d point;

		point.x= hull->vertices[vertex_index].x;
		point.y= hull->vertices[vertex_index].y;
		point.z= -1.0f;
		matrix4x3_transform_point(&render.frustum.view_to_world, &point, &point);
		render_debug_line(TRUE, &point, &previous_point, color);
		previous_point= point;
	}

	return;
}

/* ---------- private code */

static short structure_visibility_build_surfaces_traverse_clusters(
	long *surface_indices,
	short maximum_surface_count,
	real_point3d const *cull_sphere_center,
	real cull_sphere_radius,
	real_rectangle3d const *cull_bounds,
	short plane_count,
	real_plane3d const *planes,
	unsigned long *surface_flags,
	short cluster_count,
	short const *cluster_indices)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();
	short surface_count= 0;
	short index;

	for (index= 0; index<cluster_count && surface_count<maximum_surface_count; index++)
	{
		struct structure_cluster *cluster;
		short subcluster_index;

		cluster= TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_indices[index], struct structure_cluster);

		for (subcluster_index= 0; subcluster_index<cluster->subclusters.count && surface_count<maximum_surface_count; subcluster_index++)
		{
			struct structure_subcluster *subcluster;

			subcluster= TAG_BLOCK_GET_ELEMENT(&cluster->subclusters, subcluster_index, struct structure_subcluster);

			if ((short)bounding_rectangles_intersect(cull_bounds, &subcluster->world_bounds) &&
				(short)planes_intersect_rectangle(&subcluster->world_bounds, plane_count, planes))
			{
				long const *subcluster_surface_indices= TAG_BLOCK_GET_ELEMENT(&subcluster->surface_indices, 0, long);
				short subcluster_surface_index;

				for (subcluster_surface_index= 0; subcluster_surface_index<subcluster->surface_indices.count; subcluster_surface_indices++, subcluster_surface_index++)
				{
					if (BIT_VECTOR_TEST_FLAG(render.environment_surface_flags, *subcluster_surface_indices) &&
						!BIT_VECTOR_TEST_FLAG(surface_flags, *subcluster_surface_indices))
					{
						if (surface_count>=maximum_surface_count) break;

						BIT_VECTOR_SET_FLAG(surface_flags, *subcluster_surface_indices, TRUE);
						surface_indices[surface_count++]= *subcluster_surface_indices;
					}
				}
			}
		}
	}

	return surface_count;
}

static short structure_visibility_build_surfaces_traverse_leaf(
	long leaf_index,
	real_rectangle3d const *parent_bounds,
	unsigned long *surface_flags,
	long *surface_indices,
	short maximum_surface_count,
	real_point3d const *cull_sphere_center,
	real cull_sphere_radius,
	real_rectangle3d const *cull_bounds,
	short plane_count,
	real_plane3d const *planes,
	short intersection)
{
	short surface_count= 0;
	struct structure_bsp *structure= global_structure_bsp_get();
	struct structure_leaf *leaf= TAG_BLOCK_GET_ELEMENT(&structure->leaves, leaf_index&LONG_MAX, struct structure_leaf);
	real_rectangle3d bounds;

	match_assert(THIS_FILE, 752, intersection);
	match_assert(THIS_FILE, 753, parent_bounds);
	match_assert(THIS_FILE, 754, cull_sphere_center);
	match_assert(THIS_FILE, 755, cull_bounds);
	match_assert(THIS_FILE, 756, leaf->cluster_index>=0 && leaf->cluster_index<structure->clusters.count);

	dequantize_byte_to_real_rectangle3d(parent_bounds, &leaf->bounds, &bounds);

	if (intersection!=_rectangle_inside)
	{
		short bounds_intersection= bounding_rectangles_intersect(&bounds, cull_bounds);
		short plane_intersection= planes_intersect_rectangle(&bounds, plane_count, planes);

		intersection= MIN(bounds_intersection, plane_intersection);
	}

	if (intersection)
	{
		long reference_index;

		for (reference_index= leaf->first_surface_reference_index;
			reference_index<leaf->first_surface_reference_index+leaf->surface_reference_count;
			reference_index++)
		{
			long surface_index= TAG_BLOCK_GET_ELEMENT(&structure->surface_references, reference_index, struct structure_surface_reference)->surface_index;

			if (BIT_VECTOR_TEST_FLAG(render.environment_surface_flags, surface_index) &&
				!BIT_VECTOR_TEST_FLAG(surface_flags, surface_index))
			{
				if (surface_count>=maximum_surface_count) break;

				BIT_VECTOR_SET_FLAG(surface_flags, surface_index, TRUE);
				surface_indices[surface_count++]= surface_index;
			}
		}
	}

	return surface_count;
}

static long portal_hull_from_points(
	struct render_camera const *camera,
	struct render_frustum const *frustum,
	real_plane3d const *plane,
	short vertex_count,
	real_point3d const *vertices,
	short sign,
	struct portal_hull *result)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();
	real distance;
	long result_code;

	result->vertex_count= 0;
	distance= plane3d_distance_to_point(plane, &camera->position)*sign;

	if (camera->mirrored)
	{
		sign= -sign;
	}

	if (fabs(distance)<0.1f)
	{
		result_code= _portal_hull_near_eye;
	}
	else if (distance>0.0f)
	{
		real_point3d view_vertices[MAXIMUM_PORTAL_HULL_VERTICES];
		short vertex_index;
		short end_index;
		short first_index;
		short hull_index;

		for (vertex_index= 0; vertex_index<vertex_count; vertex_index++)
		{
			matrix4x3_transform_point(&frustum->world_to_view, &vertices[vertex_index], &view_vertices[vertex_index]);
		}

		result->vertex_count= convex_polygon3d_clip_to_plane(vertex_count, view_vertices, &portal_near_plane,
			MAXIMUM_PORTAL_HULL_VERTICES, view_vertices, NULL, PORTAL_HULL_EPSILON, TRUE);
		match_assert(THIS_FILE, 1157, result->vertex_count!=NONE);

		if (sign==1)
		{
			first_index= 0;
			end_index= result->vertex_count;
		}
		else
		{
			first_index= result->vertex_count-1;
			end_index= NONE;
		}

		for (hull_index= 0, vertex_index= first_index; vertex_index!=end_index; vertex_index+= sign, hull_index++)
		{
			real ooz= -1.0f/view_vertices[vertex_index].z;

			match_assert(THIS_FILE, 1175, ooz>0.f);

			result->vertices[hull_index].x= ooz*view_vertices[vertex_index].x;
			result->vertices[hull_index].y= ooz*view_vertices[vertex_index].y;
		}

		result_code= result->vertex_count<3;
	}
	else
	{
		result_code= _portal_hull_empty;
	}

	return result_code;
}

static short portal_hull_from_portal(
	short portal_index,
	boolean reverse,
	struct portal_hull *result)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();
	struct structure_cluster_portal *portal= TAG_BLOCK_GET_ELEMENT(&structure_bsp->cluster_portals, portal_index, struct structure_cluster_portal);

	return portal_hull_from_points(&render.camera, &render.frustum,
		TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure_bsp->collision_bsp, 0, struct collision_bsp)->bsp3d.planes, portal->plane_index, real_plane3d),
		(short)portal->vertices.count, (real_point3d const *)portal->vertices.address, reverse ? -1 : 1, result);
}

static boolean points_within_distance(
	short point_count,
	real_point3d const *points,
	real distance)
{
	short point_index;

	for (point_index= 0; point_index<point_count; point_index++)
	{
		real_vector3d vector;

		vector_from_points3d(&render.camera.position, &points[point_index], &vector);
		if (dot_product3d(&render.camera.forward, &vector)<=distance)
		{
			return TRUE;
		}
	}

	return FALSE;
}

/* ---------- public code */

boolean structure_visibility_find_mirror(
	struct render_camera const *camera,
	struct render_frustum const *frustum,
	struct render_mirror *mirror)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();
	boolean result= FALSE;

	if (render.cluster_index!=NONE)
	{
		real_rectangle2d bounds;
		struct portal_hull frustum_hull;
		unsigned long const *cluster_pvs;
		short cluster_index;

		render_frustum_get_projection_bounds(frustum, &bounds);
		frustum_hull.vertex_count= 4;
		frustum_hull.vertices[0].x= bounds.x0;
		frustum_hull.vertices[0].y= bounds.y0;
		frustum_hull.vertices[1].x= bounds.x1;
		frustum_hull.vertices[1].y= bounds.y0;
		frustum_hull.vertices[2].x= bounds.x1;
		frustum_hull.vertices[2].y= bounds.y1;
		frustum_hull.vertices[3].x= bounds.x0;
		frustum_hull.vertices[3].y= bounds.y1;

		cluster_pvs= structure_bsp_get_cluster_pvs(structure_bsp, (word)render.cluster_index);

		for (cluster_index= 0; cluster_index<structure_bsp->clusters.count; cluster_pvs++)
		{
			if (*cluster_pvs)
			{
				short bit_index;

				for (bit_index= 0; bit_index<32 && cluster_index<structure_bsp->clusters.count; bit_index++, cluster_index++)
				{
					if (TEST_FLAG(*cluster_pvs, bit_index))
					{
						struct structure_cluster *cluster= TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, struct structure_cluster);
						short mirror_index;

						for (mirror_index= 0; mirror_index<cluster->mirrors.count; mirror_index++)
						{
							struct structure_mirror *structure_mirror= TAG_BLOCK_GET_ELEMENT(&cluster->mirrors, mirror_index, struct structure_mirror);
							struct portal_hull mirror_hull;
							struct portal_hull intersection;
							short hull_result= portal_hull_from_points(camera, frustum, &structure_mirror->plane,
								(short)structure_mirror->points.count, (real_point3d const *)structure_mirror->points.address, 1, &mirror_hull);

							if ((hull_result==_portal_hull_valid &&
								(intersection.vertex_count= convex_hull2d_intersect(frustum_hull.vertex_count, frustum_hull.vertices,
									mirror_hull.vertex_count, mirror_hull.vertices, MAXIMUM_PORTAL_HULL_VERTICES, intersection.vertices, PORTAL_HULL_EPSILON))!=0) ||
								hull_result==_portal_hull_near_eye)
							{
								struct shader *shader= (struct shader *)tag_get('shdr', structure_mirror->shader.index);

								if (shader->base.type==_shader_type_environment)
								{
									struct shader_environment *environment= (struct shader_environment *)shader_get_and_verify_type(shader, _shader_type_environment);

									mirror->index_of_refraction= environment->environment.reflection.mirror_index_of_refraction;
									mirror->depth= environment->environment.reflection.mirror_depth;
								}
								else
								{
									mirror->index_of_refraction= 0.0f;
									mirror->depth= 0.0f;
								}

								if (result &&
									!(fabs(structure_mirror->plane.n.i-mirror->plane.n.i)<PORTAL_HULL_EPSILON &&
									fabs(structure_mirror->plane.n.j-mirror->plane.n.j)<PORTAL_HULL_EPSILON &&
									fabs(structure_mirror->plane.n.k-mirror->plane.n.k)<PORTAL_HULL_EPSILON &&
									fabs(structure_mirror->plane.d-mirror->plane.d)<PORTAL_HULL_EPSILON))
								{
									error(_error_silent, "two mirrors visible with different planes");
								}

								mirror->plane= structure_mirror->plane;
								mirror->cluster_index= cluster_index;
								result= TRUE;
							}
						}
					}
				}
			}
			else
			{
				cluster_index+= 32;
			}
		}
	}

	return result;
}

/* ---------- private code */

static short structure_visibility_build_surfaces_traverse_node(
	long node_index,
	real_rectangle3d const *parent_bounds,
	unsigned long *surface_flags,
	long *surface_indices,
	short maximum_surface_count,
	real_point3d const *cull_sphere_center,
	real cull_sphere_radius,
	real_rectangle3d const *cull_bounds,
	short plane_count,
	real_plane3d const *planes,
	short intersection)
{
	short surface_count= 0;
	struct structure_bsp *structure_bsp= global_structure_bsp_get();
	struct collision_bsp *collision_bsp= TAG_BLOCK_GET_ELEMENT(&structure_bsp->collision_bsp, 0, struct collision_bsp);
	real_rectangle3d bounds;

	match_assert(THIS_FILE, 683, parent_bounds);
	match_assert(THIS_FILE, 684, cull_sphere_center);
	match_assert(THIS_FILE, 685, cull_bounds);
	match_assert(THIS_FILE, 686, intersection);

	dequantize_byte_to_real_rectangle3d(parent_bounds, TAG_BLOCK_GET_ELEMENT(&structure_bsp->nodes, node_index, byte_rectangle3d), &bounds);

	if (intersection!=_rectangle_inside)
	{
		intersection= bounding_rectangles_intersect(&bounds, cull_bounds);
		if (intersection)
		{
			short plane_intersection= planes_intersect_rectangle(&bounds, plane_count, planes);

			if (plane_intersection==_rectangle_inside)
			{
				plane_count= 0;
			}

			if (intersection>plane_intersection)
			{
				intersection= plane_intersection;
			}
		}
	}

	if (intersection)
	{
		struct bsp3d_node *node= TAG_BLOCK_GET_ELEMENT(&collision_bsp->bsp3d.nodes, node_index, struct bsp3d_node);
		real_plane3d *plane= TAG_BLOCK_GET_ELEMENT(&collision_bsp->bsp3d.planes, node->plane_index, real_plane3d);
		real distance= plane3d_distance_to_point(plane, cull_sphere_center);
		boolean child_visible[2];
		short child_index;

		child_visible[0]= distance<cull_sphere_radius;
		child_visible[1]= distance>-cull_sphere_radius;

		for (child_index= 0; child_index<2; child_index++)
		{
			if (child_visible[child_index])
			{
				long child= node->child_indices[child_index];

				if (!(child&LONG_MIN))
				{
					surface_count+= structure_visibility_build_surfaces_traverse_node(child, &bounds, surface_flags,
						surface_indices+surface_count, maximum_surface_count-surface_count, cull_sphere_center, cull_sphere_radius,
						cull_bounds, plane_count, planes, intersection);
				}
				else if (child!=NONE)
				{
					surface_count+= structure_visibility_build_surfaces_traverse_leaf(child, &bounds, surface_flags,
						surface_indices+surface_count, maximum_surface_count-surface_count, cull_sphere_center, cull_sphere_radius,
						cull_bounds, plane_count, planes, intersection);
				}
			}
		}
	}

	return surface_count;
}

static void structure_visibility_traverse_cluster(
	short cluster_index,
	struct portal_hull const *visible_region)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();
	struct structure_cluster *cluster= TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, struct structure_cluster);
	unsigned long const *cluster_pvs= structure_bsp_get_cluster_pvs(structure_bsp, (word)render.cluster_index);
	struct rendered_cluster *rendered_cluster;
	short index;

	match_assert(THIS_FILE, 1006, valid_portal_hull(visible_region));

	BIT_VECTOR_SET_FLAG(cluster_visited_flags, cluster_index, TRUE);

	if (!BIT_VECTOR_TEST_FLAG(render.visible_cluster_flags, cluster_index))
	{
		match_vassert(THIS_FILE, 1013, render.rendered_cluster_count<MAXIMUM_RENDERED_CLUSTERS, "raise MAXIMUM_RENDERED_CLUSTERS");
		match_assert(THIS_FILE, 1016, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

		rendered_cluster_indices[cluster_index]= render.rendered_cluster_count++;
		rendered_cluster= rendered_cluster_get(rendered_cluster_indices[cluster_index]);
		rendered_cluster->cluster_index= cluster_index;
		rendered_cluster->bounds= *global_null_rectangle2d;
	}
	else
	{
		rendered_cluster= rendered_cluster_get(rendered_cluster_indices[cluster_index]);
		match_assert(THIS_FILE, 1027, rendered_cluster->cluster_index==cluster_index);
	}

	BIT_VECTOR_SET_FLAG(render.visible_cluster_flags, cluster_index, TRUE);
	grow_clipping_rectangle_by_portal_hull(&rendered_cluster->bounds, visible_region);

#ifdef DEBUG
	{
		real_argb_color const *color;

		if (debug_portals)
		{
			render_debug_hull(visible_region, global_real_argb_red, 0.05f);
		}
		else if (ai_debug_highlight_cluster(cluster_index, &color))
		{
			render_debug_hull(visible_region, color, 0.05f);
		}
	}
#endif

	for (index= 0; index<cluster->portal_indices.count; index++)
	{
		short portal_index= *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, index, short);
		struct structure_cluster_portal *portal= TAG_BLOCK_GET_ELEMENT(&structure_bsp->cluster_portals, portal_index, struct structure_cluster_portal);
		boolean side= portal->cluster_indices[0]==cluster_index;
		short neighbor_index= portal->cluster_indices[side];

		if (neighbor_index>=0 && neighbor_index<structure_bsp->clusters.count &&
			!BIT_VECTOR_TEST_FLAG(cluster_visited_flags, neighbor_index) &&
			BIT_VECTOR_TEST_FLAG(cluster_pvs, neighbor_index))
		{
			struct portal_hull hull;
			short hull_result= portal_hull_from_portal(portal_index, side, &hull);

			if (hull_result==_portal_hull_near_eye)
			{
				structure_visibility_traverse_cluster(neighbor_index, visible_region);
			}
			else if (hull_result==_portal_hull_valid &&
				(render.visible_sky_model || points_within_distance((short)portal->vertices.count, (real_point3d const *)portal->vertices.address, render.camera.z_far)))
			{
				struct portal_hull intersection;

				intersection.vertex_count= convex_hull2d_intersect(visible_region->vertex_count, visible_region->vertices,
					hull.vertex_count, hull.vertices, MAXIMUM_PORTAL_HULL_VERTICES, intersection.vertices, PORTAL_HULL_EPSILON);

				if (intersection.vertex_count>0)
				{
					structure_visibility_traverse_cluster(neighbor_index, &intersection);
				}
				else if (intersection.vertex_count==NONE)
				{
					error(_error_silent, "portal intersection failed.");
					structure_visibility_traverse_cluster(neighbor_index, visible_region);
				}
			}
		}
	}

	BIT_VECTOR_SET_FLAG(cluster_visited_flags, cluster_index, FALSE);

	return;
}

/* ---------- public code */

short structure_visibility_build_surfaces(
	long *surface_indices,
	short maximum_surface_count,
	real_point3d const *bounding_sphere_center,
	real bounding_sphere_radius,
	real_rectangle3d const *bounds,
	short bounding_surface_count,
	real_plane3d const *bounding_surfaces,
	short cluster_count,
	short *cluster_indices)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();
	unsigned long surface_flags[BIT_VECTOR_SIZE_IN_LONGS(131072)];
	real_rectangle3d sphere_bounds;
	short surface_count;

	match_assert(THIS_FILE, 613, bounding_sphere_center);
	match_assert(THIS_FILE, 614, !bounding_surface_count || bounding_surfaces);

	csmemset(surface_flags, 0, BIT_VECTOR_SIZE_IN_BYTES(structure_bsp->surfaces.count));

	if (!bounds)
	{
		sphere_bounds.x0= bounding_sphere_center->x-bounding_sphere_radius;
		sphere_bounds.x1= bounding_sphere_radius+bounding_sphere_center->x;
		sphere_bounds.y0= bounding_sphere_center->y-bounding_sphere_radius;
		sphere_bounds.y1= bounding_sphere_radius+bounding_sphere_center->y;
		sphere_bounds.z0= bounding_sphere_center->z-bounding_sphere_radius;
		sphere_bounds.z1= bounding_sphere_radius+bounding_sphere_center->z;
		bounds= &sphere_bounds;
	}

	if (bounding_sphere_radius<structure_sphere_threshold)
	{
		surface_count= structure_visibility_build_surfaces_traverse_node(0, &structure_bsp->world_bounds, surface_flags,
			surface_indices, maximum_surface_count, bounding_sphere_center, bounding_sphere_radius, bounds,
			bounding_surface_count, bounding_surfaces, _rectangle_intersects);
	}
	else if (cluster_indices)
	{
		surface_count= structure_visibility_build_surfaces_traverse_clusters(surface_indices, maximum_surface_count,
			bounding_sphere_center, bounding_sphere_radius, bounds, bounding_surface_count, bounding_surfaces, surface_flags,
			cluster_count, cluster_indices);
	}
	else
	{
		struct location location;

		scenario_location_from_point(&location, bounding_sphere_center);
		if (location.cluster_index!=NONE)
		{
			short sphere_cluster_indices[MAXIMUM_CLUSTERS_PER_STRUCTURE];
			short sphere_cluster_count= structure_clusters_in_sphere(location.cluster_index, bounding_sphere_center,
				bounding_sphere_radius, MAXIMUM_CLUSTERS_PER_STRUCTURE, sphere_cluster_indices);

			surface_count= structure_visibility_build_surfaces_traverse_clusters(surface_indices, maximum_surface_count,
				bounding_sphere_center, bounding_sphere_radius, bounds, bounding_surface_count, bounding_surfaces, surface_flags,
				sphere_cluster_count, sphere_cluster_indices);
		}
		else
		{
			surface_count= structure_visibility_build_surfaces_traverse_node(0, &structure_bsp->world_bounds, surface_flags,
				surface_indices, maximum_surface_count, bounding_sphere_center, bounding_sphere_radius, bounds,
				bounding_surface_count, bounding_surfaces, _rectangle_intersects);
		}
	}

	return surface_count;
}

/* ---------- private code */

static void structure_visibility_find_clusters(
	void)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();

	if (render.cluster_index!=NONE)
	{
		real_rectangle2d bounds;
		struct portal_hull frustum_hull;
		unsigned long visited_flags[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
		short rendered_cluster_index;

		render_frustum_get_projection_bounds(&render.frustum, &bounds);
		frustum_hull.vertex_count= 4;
		frustum_hull.vertices[0].x= bounds.x0;
		frustum_hull.vertices[0].y= bounds.y0;
		frustum_hull.vertices[1].x= bounds.x1;
		frustum_hull.vertices[1].y= bounds.y0;
		frustum_hull.vertices[2].x= bounds.x1;
		frustum_hull.vertices[2].y= bounds.y1;
		frustum_hull.vertices[3].x= bounds.x0;
		frustum_hull.vertices[3].y= bounds.y1;

		cluster_visited_flags= visited_flags;
		csmemset(visited_flags, 0, sizeof(visited_flags));
		structure_visibility_traverse_cluster((word)render.cluster_index, &frustum_hull);

		for (rendered_cluster_index= 0; rendered_cluster_index<render.rendered_cluster_count; rendered_cluster_index++)
		{
			struct rendered_cluster *rendered_cluster= rendered_cluster_get(rendered_cluster_index);
			struct structure_cluster *cluster= TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, rendered_cluster->cluster_index, struct structure_cluster);
			real_rectangle2d frustum_bounds;

			render_camera_build_clipped_frustum_bounds(&render.camera, &rendered_cluster->bounds, &frustum_bounds);
			render_camera_build_frustum(&render.camera, &frustum_bounds, &rendered_cluster->frustum, TRUE);
		}
	}

	return;
}

/* ---------- public code */

void structure_visibility_compute(
	void)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();

	profile_function_enter(render_structure_visibility_portal_traversal);

	if (render.cluster_index!=NONE)
	{
		csmemset(render.visible_cluster_flags, 0, BIT_VECTOR_SIZE_IN_BYTES(structure_bsp->clusters.count));
	}
	else
	{
		csmemset(render.visible_cluster_flags, NONE, BIT_VECTOR_SIZE_IN_BYTES(structure_bsp->clusters.count));
	}

	render.environment_surface_count= 0;
	csmemset(render.environment_surface_flags, 0, BIT_VECTOR_SIZE_IN_BYTES(structure_bsp->surfaces.count));
	render.rendered_cluster_count= 0;

	structure_visibility_find_clusters();

	if (structures_use_pvs_for_vs)
	{
		short cluster_index;

		render.rendered_cluster_count= 0;
		csmemcpy(render.visible_cluster_flags, structure_bsp_get_cluster_pvs(structure_bsp, (word)render.cluster_index),
			BIT_VECTOR_SIZE_IN_BYTES(structure_bsp->clusters.count));

		for (cluster_index= 0; cluster_index<structure_bsp->clusters.count; cluster_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(render.visible_cluster_flags, cluster_index))
			{
				struct structure_cluster *cluster= TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, struct structure_cluster);
				struct rendered_cluster *rendered_cluster;

				match_vassert(THIS_FILE, 280, render.rendered_cluster_count<MAXIMUM_RENDERED_CLUSTERS, "raise MAXIMUM_RENDERED_CLUSTERS");
				match_assert(THIS_FILE, 283, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

				rendered_cluster_indices[cluster_index]= render.rendered_cluster_count++;
				rendered_cluster= rendered_cluster_get(rendered_cluster_indices[cluster_index]);
				rendered_cluster->cluster_index= cluster_index;
				render_frustum_get_projection_bounds(&render.frustum, &rendered_cluster->bounds);
			}
		}
	}

	profile_function_exit(render_structure_visibility_portal_traversal);

	if (TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, 0, struct structure_cluster)->subclusters.count)
	{
		structure_visibility_traverse_subclusters(structure_bsp);
	}
	else
	{
		if (!reimport_warning_issued)
		{
			if (structure_bsp->surfaces.count>0)
			{
				error(_error_silent, "### WARNING: this structure_bsp needs to be reimported for new, faster visibility.");
			}
			reimport_warning_issued= TRUE;
		}

		structure_visibility_traverse_surface_lists(structure_bsp);
	}

	return;
}
