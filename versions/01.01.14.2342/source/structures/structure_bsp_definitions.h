#ifndef __STRUCTURE_BSP_DEFINITIONS_H__
#define __STRUCTURE_BSP_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/integer_math.h"
#include "math/real_math_types.h"
#include "physics/collision_bsp_definitions.h"
#include "rasterizer/rasterizer.h"
#include "render/render.h"
#include "structures/leaf_map.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_cluster_portal_ai_deafening_bit = 0,
	_cluster_portal_one_way_bit,
	_cluster_portal_door_bit,
	_cluster_portal_no_way_bit,
	_cluster_portal_one_way_reversed_bit,
	_cluster_portal_blocks_sound_bit,
	NUMBER_OF_CLUSTER_PORTAL_FLAGS
};

enum
{
	MAXIMUM_CLUSTERS_PER_STRUCTURE = 512,
	MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE = 512,
	MAXIMUM_VERTICES_PER_CLUSTER_PORTAL = 128,
	MAXIMUM_CLUSTER_PORTALS_PER_CLUSTER = 512,
	MAXIMUM_LENS_FLARES_PER_STRUCTURE = 256,
	MAXIMUM_LENS_FLARE_MARKERS_PER_STRUCTURE = 65536
};

/* A cluster's fog_designator is a fog region, or a fog plane if this is set. */
enum
{
	_cluster_fog_designator_plane_bit = 15
};

/* ---------- types */

struct structure_leaf
{
	byte_rectangle3d bounds;
	word pad;
	short cluster_index;
	short surface_reference_count;
	long first_surface_reference_index;
};

struct structure_surface_reference
{
	long surface_index;
	long bsp3d_node_index;
};

struct structure_surface
{
	word vertex_indices[3];
};

struct structure_material
{
	struct tag_reference shader;
	short permutation_index;
	word flags;
	long first_surface_index;
	long surface_count;
	real_point3d centroid;
	struct render_lighting lighting;
	real_plane3d plane;
	short breakable_surface_index;
	word copious_unused_space;
	struct vertex_buffer vertices;
	struct vertex_buffer lightmap_vertices;
	struct tag_data uncompressed_vertex_data;
	struct tag_data compressed_vertex_data;
};

struct structure_lightmap
{
	short bitmap_index;
	word pad;
	long unused[4];
	struct tag_block materials;                          /* structure_material */
};

struct structure_collision_material
{
	struct tag_reference shader;
	word pad;
	short runtime_physics_material_type;
};

struct structure_lens_flare
{
	struct tag_reference lens_flare;
};

struct structure_lens_flare_marker
{
	real_point3d position;
	char direction[3];
	char lens_flare_index;
};

struct structure_cluster
{
	short sky_index;
	short fog_designator;
	short background_sound_palette_index;
	short sound_environment_palette_index;
	short weather_palette_index;
	short transitions_to_structure_bsp_index;
	short first_runtime_decal_index;
	word runtime_decal_count;
	long unused1[6];
	struct tag_block predicted_resources;
	struct tag_block subclusters;                        /* structure_subcluster */
	word first_lens_flare_marker_index;
	word lens_flare_marker_count;
	struct tag_block surface_indices;                    /* long */
	struct tag_block mirrors;                            /* structure_mirror */
	struct tag_block portal_indices;                     /* short */
};

struct structure_cluster_portal
{
	short cluster_indices[2];
	long plane_index;
	real_point3d centroid;
	real bounding_radius;
	unsigned long flags;
	long unused[6];
	struct tag_block vertices;                           /* real_point3d */
};

struct structure_subcluster
{
	real_rectangle3d world_bounds;
	struct tag_block surface_indices;                    /* long */
};

struct structure_mirror
{
	real_plane3d plane;
	long unused[5];
	struct tag_reference shader;
	struct tag_block points;                             /* real_point3d */
};

struct structure_breakable_surface
{
	real_point3d centroid;
	real bounding_radius;
	long collision_surface_index;
	long unused[7];
};

struct structure_fog_plane
{
	short region_index;
	short runtime_material_type;
	real_plane3d plane;
	struct tag_block vertices;                           /* real_point3d */
};

struct structure_fog_region
{
	long unused[9];
	short fog_palette_index;
	short weather_palette_index;
};

struct structure_fog_palette_entry
{
	char name[32];
	struct tag_reference fog;
	word pad;
	short runtime_global_function_index;
	char global_function_name[32];
	long unused[13];
};

struct structure_background_sound_palette_entry
{
	char name[32];
	struct tag_reference background_sound;
	word pad;
	short runtime_global_function_index;
	char global_function_name[32];
	long unused[8];
};

struct structure_sound_environment_palette_entry
{
	char name[32];
	struct tag_reference sound_environment;
	long unused[8];
};

struct structure_weather_palette_entry
{
	char name[32];
	struct tag_reference particle_system;
	word pad1;
	short runtime_particle_system_global_function_index;
	char particle_system_global_function_name[32];
	long particle_system_unused[11];
	struct tag_reference wind;
	real_vector3d wind_direction;
	real wind_magnitude;
	word pad2;
	short wind_global_function_index;
	char wind_global_function_name[32];
	long wind_unused[11];
};

struct structure_weather_polyhedron
{
	real_point3d bounding_sphere_center;
	real bounding_sphere_radius;
	long unused;
	struct tag_block planes;                             /* real_plane3d */
};

struct structure_marker
{
	char name[32];
	real_quaternion rotation;
	real_point3d position;
};

struct structure_detail_object_data
{
	struct tag_block cells;
	struct tag_block detail_objects;
	struct tag_block detail_objects_counts;
	struct tag_block detail_object_z_reference_vectors;
	boolean valid;
	byte pad[3];
	long unused[3];
};

struct structure_runtime_decal
{
	real_point3d position;
	byte palette_index;
	byte unused;
	char yaw;
	char pitch;
};

struct structure_bsp
{
	struct tag_reference lightmap_group;
	real vehicle_floor;
	real vehicle_ceiling;
	long sad_unused[5];
	struct render_lighting default_lighting;
	long lonely_unused;
	struct tag_block collision_materials;                /* structure_collision_material */
	struct tag_block collision_bsp;                      /* collision_bsp */
	struct tag_block nodes;
	real_rectangle3d world_bounds;
	struct tag_block leaves;                             /* structure_leaf */
	struct tag_block surface_references;                 /* structure_surface_reference */
	struct tag_block surfaces;                           /* structure_surface */
	struct tag_block lightmaps;                          /* structure_lightmap */
	long render_unused[3];
	struct tag_block lens_flares;                        /* structure_lens_flare */
	struct tag_block lens_flare_markers;                 /* structure_lens_flare_marker */
	struct tag_block clusters;                           /* structure_cluster */
	struct tag_data cluster_data;
	struct tag_block cluster_portals;                    /* structure_cluster_portal */
	long cluster_unused[3];
	struct tag_block breakable_surfaces;                 /* structure_breakable_surface */
	struct tag_block fog_planes;                         /* structure_fog_plane */
	struct tag_block fog_regions;                        /* structure_fog_region */
	struct tag_block fog_palette;                        /* structure_fog_palette_entry */
	long fog_unused[6];
	struct tag_block weather_palette;                    /* structure_weather_palette_entry */
	struct tag_block weather_polyhedra;                  /* structure_weather_polyhedron */
	long weather_unused[6];
	struct tag_block pathfinding_surfaces;
	struct tag_block pathfinding_edges;
	struct tag_block background_sound_palette;
	struct tag_block sound_environment_palette;
	struct tag_data sound_cluster_data;
	long sound_unused[6];
	struct tag_block markers;                            /* structure_marker */
	struct tag_block detail_object_data;                 /* structure_detail_object_data */
	struct tag_block runtime_decals;                     /* structure_runtime_decal */
	long diminishing_misc_unused[2];
	struct leaf_map leaf_map;
};

/* ---------- prototypes */

unsigned long *structure_bsp_get_cluster_pvs(struct structure_bsp const *structure_bsp, short cluster_index);
void structure_bsp_find_material_for_surface(struct structure_bsp const *structure_bsp, long surface_index, short *lightmap_index, short *material_index);
void vertex_type_from_shader_tag(long shader_tag_index, short *vertex_type, short *lightmap_vertex_type, boolean compressed);
byte *structure_bsp_get_cluster_encoded_sound_data(struct structure_bsp const *structure_bsp, short row_index, short column_index);
byte structure_bsp_get_cluster_encoded_sound_distance(struct structure_bsp const *structure_bsp, short from_cluster_index, short to_cluster_index);

#endif
