#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/runtime_platform.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_types.h"

/* ---------- constants */

enum
{
	_geometry_subclassification_opaque_default = 0,
	_geometry_subclassification_opaque_faceted,
	_geometry_subclassification_transparent_default,
	_geometry_subclassification_transparent_normal,
	_geometry_subclassification_transparent_tangent_space,

	NUMBER_OF_GEOMETRY_SUBCLASSIFICATIONS
};

enum
{
	_geometry_vertex_buffer_index_position = 0,
	_geometry_vertex_buffer_index_texcoord,
	_geometry_vertex_buffer_index_tangent_space,

	NUMBER_OF_GEOMETRY_VERTEX_BUFFERS
};

enum
{
	_geometry_auxiliary_vertex_buffer_index_anisotropic_binormal = 0,
	_geometry_auxiliary_vertex_buffer_index_secondary_texcoord,

	NUMBER_OF_GEOMETRY_AUXILIARY_VERTEX_BUFFERS,

	_geometry_auxiliary_vertex_buffer_index_transparent_texcoord = 0
};

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_vertex_definitions.cpp"

/* ---------- types */

#ifndef TAG_BUILD
struct geometry_point
{
	real_point3d position;
	long node_indices_OLD[MAXIMUM_NODES_PER_GEOMETRY_VERTEX];
	real node_weights[MAXIMUM_NODES_PER_GEOMETRY_VERTEX];
	long node_indices_NEW[MAXIMUM_NODES_PER_GEOMETRY_VERTEX];
	long use_new_node_indices;
	long adjusted_compound_node_index;
};

struct geometry_vertex
{
	geometry_point point;
	real_point2d texcoord;
	real_vector3d normal;
	real_vector3d binormal;
	real_vector3d tangent;
	real_vector3d anisotropic_binormal;
	real_point2d secondary_texcoord;
	byte unknown84[64];
};
#endif

/* ---------- prototypes */

__declspec(noinline) long real_to_long_floor(real x);

void rasterizer_vertex_write_skip_bytes(rasterizer_vertex_register_mapping const *register_mapping, void **data);
void rasterizer_vertex_write_real_point3d(rasterizer_vertex_register_mapping const *register_mapping, real_point3d const *point, void **data);
void rasterizer_vertex_write_real_point2d(rasterizer_vertex_register_mapping const *register_mapping, real_point2d const *point, void **data);
void rasterizer_vertex_write_real_vector3d(rasterizer_vertex_register_mapping const *register_mapping, real_vector3d const *vector, void **data);
void rasterizer_vertex_write_color(rasterizer_vertex_register_mapping const *register_mapping, unsigned long color, void **data);
void rasterizer_vertex_write_node_indices(rasterizer_vertex_register_mapping const *register_mapping, long const *node_indices, void **data);
void rasterizer_vertex_write_node_weights(rasterizer_vertex_register_mapping const *register_mapping, real const *node_weights, void **data);
void rasterizer_vertex_write(rasterizer_vertex_declaration const *declaration, geometry_vertex const *vertex, void **data);
bool rasterizer_vertex_type_is_always_compressed(long type);

/* ---------- globals */

extern rasterizer_vertex_declaration const rasterizer_vertex_declaration_table[NUMBER_OF_RASTERIZER_VERTEX_DECLARATIONS];

/* ---------- public code */

void rasterizer_vertex_write_skip_bytes(
	rasterizer_vertex_register_mapping const *register_mapping,
	void **data)
{
	match_assert(THIS_FILE, 25, register_mapping);
	match_assert(THIS_FILE, 26, data && *data);
}

void rasterizer_vertex_write_real_point3d(
	rasterizer_vertex_register_mapping const *register_mapping,
	real_point3d const *point,
	void **data)
{
	match_assert(THIS_FILE, 37, register_mapping);
	match_assert(THIS_FILE, 38, point);
	match_assert(THIS_FILE, 39, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_float3:
		*(real_point3d *)*data= *point;
		*data= (real_point3d *)*data + 1;
		break;
	case _vertex_element_type_normalized_short3:
		match_vassert(THIS_FILE, 47, false, "###bernief $TODO");
		*(short *)*data= compress_real_to_int16_clamp(point->x);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(point->y);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(point->z);
		*data= (short *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 53);
	}
}

void rasterizer_vertex_write_real_point2d(
	rasterizer_vertex_register_mapping const *register_mapping,
	real_point2d const *point,
	void **data)
{
	match_assert(THIS_FILE, 64, register_mapping);
	match_assert(THIS_FILE, 65, point);
	match_assert(THIS_FILE, 66, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_float2:
		*(real_point2d *)*data= *point;
		*data= (real_point2d *)*data + 1;
		break;
	case _vertex_element_type_normalized_short2:
		*(short *)*data= compress_real_to_int16_clamp(point->x);
		*data= (short *)*data + 1;
		*(short *)*data= compress_real_to_int16_clamp(point->y);
		*data= (short *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 79);
	}
}

void rasterizer_vertex_write_color(
	rasterizer_vertex_register_mapping const *register_mapping,
	unsigned long color,
	void **data)
{
	match_assert(THIS_FILE, 119, register_mapping);
	match_assert(THIS_FILE, 120, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_color:
		*(unsigned long *)*data= color;
		*data= (unsigned long *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 128);
	}
}

void rasterizer_vertex_write_node_indices(
	rasterizer_vertex_register_mapping const *register_mapping,
	long const *node_indices,
	void **data)
{
	match_assert(THIS_FILE, 139, register_mapping);
	match_assert(THIS_FILE, 140, node_indices);
	match_assert(THIS_FILE, 141, data && *data);

	switch (register_mapping->format)
	{
	case _vertex_element_type_byte1:
		*(byte *)*data= (byte)node_indices[0];
		*data= (byte *)*data + 1;
		break;
	case _vertex_element_type_byte2:
		*(byte *)*data= (byte)node_indices[0];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)node_indices[1];
		*data= (byte *)*data + 1;
		break;
	case _vertex_element_type_byte3:
		*(byte *)*data= (byte)node_indices[0];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)node_indices[1];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)node_indices[2];
		*data= (byte *)*data + 1;
		break;
	case _vertex_element_type_byte4:
		*(byte *)*data= (byte)node_indices[0];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)node_indices[1];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)node_indices[2];
		*data= (byte *)*data + 1;
		*(byte *)*data= (byte)node_indices[3];
		*data= (byte *)*data + 1;
		break;
	default:
		match_unreachable(THIS_FILE, 164);
	}
}

bool rasterizer_vertex_type_is_always_compressed(
	long type)
{
	bool always_compressed= false;

	if (get_runtime_platform_type()==_runtime_platform_xbox)
	{
		switch (type)
		{
		case _rasterizer_vertex_type_tangent_space:
		case _rasterizer_vertex_type_anisotropic_binormal:
			always_compressed= true;
			break;
		default:
			always_compressed= false;
		}
	}

	return always_compressed;
}

short compress_real_to_int16_clamp(
	real z)
{
	return (short)real_to_long_floor(PIN(z, -1.0f, 1.0f)*32767.5f);
}

real uncompress_int16_to_real(
	short i)
{
	return (i*2.0f + 1.0f)/65535.0f;
}

rasterizer_vertex_declaration const *rasterizer_vertex_get_declaration(
	long vertex_declaration_index)
{
	match_assert(THIS_FILE, 1154, vertex_declaration_index>=0 && vertex_declaration_index<NUMBER_OF_RASTERIZER_VERTEX_DECLARATIONS);
	match_assert(THIS_FILE, 1155, vertex_declaration_index!=_rasterizer_vertex_declaration_none);

	return &rasterizer_vertex_declaration_table[vertex_declaration_index];
}

short compress_real_to_int16(
	real z)
{
	match_assert(THIS_FILE, 1513, z>=-1.0f && z<=1.0f);

	return (short)real_to_long_floor(z*32767.5f);
}

void uncompress_int32_to_real_vector3d(
	unsigned long i,
	real_vector3d *result)
{
	match_assert(THIS_FILE, 1617, result);

	result->i= ((real)(long)((i&0x7ff)<<21)/1048576.0f + 1.0f)/2047.0f;
	i>>= 11;
	result->j= ((real)(long)((i&0x7ff)<<21)/1048576.0f + 1.0f)/2047.0f;
	i>>= 11;
	result->k= ((real)(long)(i<<22)/2097152.0f + 1.0f)/1023.0f;
}

unsigned long rasterizer_vertex_get_attributes(
	byte declaration_index)
{
	match_assert(THIS_FILE, 1628, declaration_index<NUMBEROF(rasterizer_vertex_declaration_table));
	match_assert(THIS_FILE, 1629, rasterizer_vertex_declaration_table[declaration_index].declaration_index==declaration_index);

	unsigned long result= 0;
	rasterizer_vertex_register_mapping const *register_mapping= rasterizer_vertex_declaration_table[declaration_index].register_mappings;

	while (register_mapping->attribute!=_rasterizer_vertex_attribute_terminator)
	{
		if (register_mapping->attribute>=0)
		{
			SET_FLAG(result, register_mapping->attribute, true);
		}
		register_mapping++;
	}

	return result;
}
