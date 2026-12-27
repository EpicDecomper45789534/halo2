#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_group_tags.h"

#ifdef TAG_BUILD
#include "cache/geometry_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/runtime_platform.h"
#include "geometry/geometry_block.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_types.h"
#include "shaders/shaders.h"
#include "shell/shell.h"
#include "tag_files/tag_groups.h"
#endif

#include "cseries/system_headers.h"

#include "architect/h2alang/h2alang.h"

#include <float.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\geometry\\geometry_definitions_new.cpp"

#ifdef TAG_BUILD

enum
{
	_geometry_vertex_buffer_position = 0,
	_geometry_vertex_buffer_texcoord,
	_geometry_vertex_buffer_tangent_space,
	NUMBER_OF_GEOMETRY_VERTEX_BUFFERS
};

enum
{
	k_maximum_structure_bsp_cluster_visibility_mopp_size = 393216,
	MAXIMUM_RESOURCES_PER_GEOMETRY_BLOCK = 1024
};

/* constants, not enumerators: the compiler fills the table that uses them at run time */
static long const k_vertices_per_edge_count = 2;
static long const k_triangles_per_edge_count = 2;

/* ---------- macros */

/* 2007 has the number of a string resource as the name of a field. In tables that are filled at run time the number stands in the code; the other tables here still have the text of 2004. */
#define FIELD_NAME_RESOURCE(number, text) ((char const *)(number))

/* from the bounds to [-1,1] */
#define compress_real_to_bounds(value, lower_bound, upper_bound) \
	PIN(2.0f * ((value) - (lower_bound)) / ((upper_bound) - (lower_bound)) + -1.0f, -1.0f, 1.0f)

/* NULL when nothing has set it */
#define geometry_is_prebuilt() \
	(global_vertex_buffer_interface->geometry_is_prebuilt && global_vertex_buffer_interface->geometry_is_prebuilt())

/* ---------- structures */

struct geometry_part_centroid
{
	real_point3d position;
	byte node_indices[MAXIMUM_NODES_PER_GEOMETRY_VERTEX];
	real node_weights[MAXIMUM_NODES_PER_GEOMETRY_VERTEX - 1];
};

struct geometry_part_old
{
	word type;
	word flags;
	short material_index;
	word geometry_subclassification;
	word strip_start_index;
	word strip_length;
	word first_strip_segment_index;
	word strip_segment_count;
	word first_vertex_index;
	word vertex_count;
	word first_triangle_index;
	word triangle_count;
	char maximum_nodes_per_vertex;
	char contributing_compound_node_count;
	word vertex_usage_flags;
	byte pad1C[0x10];
	geometry_part_centroid centroid;
	real lod_mipmap_magic_number;
	real_rectangle3d bounds;
};

struct geometry_section_old
{
	/* geometry_vertex */
	tag_block raw_vertices;

	rasterizer_vertex_buffer opaque_vertex_buffers[NUMBER_OF_GEOMETRY_VERTEX_BUFFERS];
	rasterizer_vertex_buffer transparent_position_vertex_buffer;

	/* rasterizer_vertex_buffer */
	tag_block vertex_buffers;

	/* word */
	tag_block strip_indices;

	/* geometry_part_old */
	tag_block parts;

	byte padB0[0x60];
};

/* ---------- globals */

static geometry_vertex_buffer_interface default_vertex_buffer_interface =
{
	NULL,
	rasterizer_vertex_buffer_new,
	rasterizer_vertex_buffer_delete,
	rasterizer_vertex_buffer_lock,
	rasterizer_vertex_buffer_unlock
};

static geometry_vertex_buffer_interface const *global_vertex_buffer_interface = &default_vertex_buffer_interface;

extern tag_reference_definition global_shader_reference;

/* ---------- inline functions */

#endif

/* ---------- tag definitions */

#ifdef TAG_BUILD

/* An invalid number becomes 0. The name is ours. */

/* No program calls it, so its name is a guess. */

/* How much of the texture a part shows in relation to its size in the section. */

#endif

bool geometry_part_type_is_opaque(long part_type)
{
	bool result = false;

	switch (part_type)
	{
	case _geometry_part_type_opaque_shadow_only:
	case _geometry_part_type_opaque_shadow_casting:
	case _geometry_part_type_opaque_non_shadowing:
		result = true;
		break;

	case _geometry_part_type_transparent:
	case _geometry_part_type_lightmap_only:
		result = false;
		break;

	default:
		result = true;
		break;
	}

	return result;
}

bool geometry_part_type_is_renderable(long part_type)
{
	return part_type != _geometry_part_type_not_drawn && part_type != _geometry_part_type_lightmap_only;
}

bool geometry_part_type_is_transparent(long part_type)
{
	return !geometry_part_type_is_opaque(part_type);
}

geometry_material_property const *geometry_material_get_property_by_type(geometry_material const *material, word property_type)
{
	geometry_material_property const *result = NULL;

	if (material)
	{
		for (long property_index = 0; property_index < material->properties.count; property_index++)
		{
			geometry_material_property const *property = TAG_BLOCK_GET_ELEMENT(&material->properties, property_index, geometry_material_property);

			if (property->type == property_type)
			{
				result = property;
				break;
			}
		}
	}

	return result;
}
