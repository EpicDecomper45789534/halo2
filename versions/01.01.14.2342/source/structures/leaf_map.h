#ifndef __LEAF_MAP_H__
#define __LEAF_MAP_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

struct bsp3d;

/* ---------- types */

struct leaf_map
{
	struct bsp3d const *bsp;
	struct tag_block leaves;                             /* map_leaf */
	struct tag_block portals;                            /* leaf_connection */
};

struct map_leaf
{
	struct tag_block faces;                              /* map_leaf_face */
	struct tag_block portal_designators;                 /* long */
};

struct map_leaf_face
{
	long node_index;
	struct tag_block vertices;                           /* real_point2d */
};

struct map_portal
{
	long plane_index;
	long leaf_indices[2];
	struct tag_block vertices;                           /* real_point3d */
};

/* ---------- prototypes */

void leaf_map_delete(struct leaf_map *map);
void leaf_map_close_portal(struct leaf_map *map, long portal_index);
boolean leaf_map_leaf_is_closed(struct leaf_map const *map, long leaf_index);
void render_debug_leaf_portal(struct leaf_map const *leaf_map, long portal_index);
void render_debug_leaf_portals(struct leaf_map const *leaf_map, long leaf_index);
void leaf_map_get_leaf_bounds(struct leaf_map const *map, long leaf_index, real_point3d *bounding_sphere_center, real *bounding_sphere_radius);
boolean leaf_map_closure(struct leaf_map const *map, unsigned long const *marked_leaves, unsigned long *result);
boolean leaf_map_leaf_spans_polygon(struct leaf_map const *map, long leaf_index, real_plane3d const *plane, short projection, boolean projection_sign, short point_count, real_point2d const *points);
void render_debug_leaf_faces(struct leaf_map const *map, long leaf_index);
boolean leaf_map_initialize_from_bsp(struct leaf_map *map, struct bsp3d const *bsp, long leaf_count);

#endif
