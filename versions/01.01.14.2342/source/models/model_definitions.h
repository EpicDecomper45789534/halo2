#ifndef __MODEL_DEFINITIONS_H__
#define __MODEL_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/rasterizer.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define MODEL_DEFINITION_TAG 'mode'

enum
{
	NUMBER_OF_MODEL_DETAIL_LEVELS = 5,
	MAXIMUM_NODES_PER_MODEL = 64,
	MAXIMUM_REGIONS_PER_MODEL = 8,
	NUMBER_OF_DETAIL_LEVELS_PER_MODEL = NUMBER_OF_MODEL_DETAIL_LEVELS
};

/* ---------- types */

struct model
{
	unsigned long flags;
	unsigned long node_list_checksum;
	real detail_cutoff_pixels[NUMBER_OF_MODEL_DETAIL_LEVELS];
	short node_counts[NUMBER_OF_MODEL_DETAIL_LEVELS];
	unsigned short pad;
	long unused1[2];
	real_vector2d base_map_scale;
	long unused2[29];
	struct tag_block markers;
	struct tag_block nodes;
	struct tag_block regions;
	struct tag_block geometries;
	struct tag_block shaders;
};

struct model_node
{
	char name[32];
	short next_sibling_node_index;
	short first_child_node_index;
	short parent_node_index;
	unsigned short pad;
	real_point3d default_translation;
	real_quaternion default_rotation;
	real node_distance_from_parent;
	long unused[8];
	real_matrix4x3 runtime_default_inverse_matrix;
};

struct model_region
{
	char name[32];
	long unused[8];
	struct tag_block permutations;
};

struct model_region_permutation
{
	char name[32];
	unsigned long flags;
	short variant_number;
	unsigned short pad;
	long unused[6];
	short geometry_indices[NUMBER_OF_MODEL_DETAIL_LEVELS];
	unsigned short pad2;
	struct tag_block markers;
};

struct model_geometry
{
	unsigned long flags;
	long unused[8];
	struct tag_block parts;
};

struct model_marker
{
	char name[32];
	long unused[5];
	struct tag_block instances;
};

struct model_marker_instance
{
	unsigned char region_index;
	unsigned char permutation_index;
	unsigned char node_index;
	unsigned char pad;
	real_point3d translation;
	real_quaternion rotation;
};

struct model_shader_reference
{
	struct tag_reference shader;
	short permutation_index;
	unsigned short pad;
	long unused[3];
};

struct model_vertex_uncompressed
{
	real_point3d position;
	real_vector3d normal;
	real_vector3d binormal;
	real_vector3d tangent;
	real_point2d texcoord;
	short nodes[2];
	real weights[2];
};

struct model_vertex_compressed
{
	real_point3d position;
	unsigned long normal;
	unsigned long binormal;
	unsigned long tangent;
	short texcoord_u;
	short texcoord_v;
	unsigned char nodes[2];
	short weights[1];
};

struct model_geometry_part
{
	unsigned long flags;
	short shader_index;
	char prev_filthy_part_index;
	char next_filthy_part_index;
	short centroid_primary_node_index;
	short centroid_secondary_node_index;
	real centroid_primary_weight;
	real centroid_secondary_weight;
	real_point3d centroid;
	byte unknown_20[0xC];
	struct tag_block compressed_vertices;
	struct tag_block triangles;
	struct triangle_buffer triangle_buffer;
	struct vertex_buffer vertex_buffer;
};

#endif
