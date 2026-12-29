#ifndef __RASTERIZER_TRANSPARENT_GEOMETRY_H__
#define __RASTERIZER_TRANSPARENT_GEOMETRY_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "rasterizer/rasterizer.h"

/* ---------- constants */

enum
{
	MAXIMUM_TRANSPARENT_GEOMETRY_GROUPS = 384,
	MAXIMUM_TRANSPARENT_GEOMETRY_GROUPS2 = 32
};

/* ---------- types */

struct transparent_geometry_group
{
	unsigned long geometry_flags;
	long object_index;
	long source_object_index;
	struct shader const *shader;
	short shader_permutation_index;
	struct render_model_effect effect;
	real_vector2d model_base_map_scale;
	long dynamic_triangle_buffer_index;
	struct triangle_buffer const *triangle_buffer;
	long first_triangle_index;
	long triangle_count;
	long dynamic_vertex_buffer_index;
	struct vertex_buffer const *vertex_buffers;
	struct bitmap_data const *lightmap;
	real_matrix4x3 const *node_matrices;
	short node_matrix_count;
	struct render_lighting const *lighting;
	struct render_animation const *animation;
	real z_sort;
	real_point3d centroid;
	real_plane3d plane;
	long sorted_index;
	short prev_group_presorted_index;
	short next_group_presorted_index;
	long active_camouflage_transparent_source_object_index;
	boolean sort_last;
	boolean cortana_hack;
};

/* ---------- prototypes */

boolean rasterizer_transparent_geometry_initialize(void);
void rasterizer_transparent_geometry_begin(void);
struct transparent_geometry_group *rasterizer_transparent_geometry_new_group(void);
struct transparent_geometry_group *rasterizer_transparent_geometry_new_group2(void);
struct transparent_geometry_group *rasterizer_transparent_geometry_get_groups2(short *group_count);
struct transparent_geometry_group const *rasterizer_transparent_geometry_next_group(struct transparent_geometry_group const *group);
struct transparent_geometry_group *rasterizer_transparent_geometry_get_groups(void);
struct transparent_geometry_group *rasterizer_transparent_geometry_get_group_from_presorted_index(short group_presorted_index);
short rasterizer_transparent_geometry_get_group_presorted_index(struct transparent_geometry_group const *group);
boolean rasterizer_transparent_geometry_get_group_pending_status(struct transparent_geometry_group const *group);
void rasterizer_transparent_geometry_set_group_pending_status(struct transparent_geometry_group const *group, boolean pending);
short rasterizer_transparent_geometry_get_primary_vertex_type(struct transparent_geometry_group const *group);
void rasterizer_transparent_geometry_end(void);
void rasterizer_transparent_geometry_dispose(void);
void rasterizer_transparent_geometry_stop(void);
void rasterizer_transparent_geometry_draw(boolean water);

#endif
