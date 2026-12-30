#ifndef __RASTERIZER_GEOMETRY_H__
#define __RASTERIZER_GEOMETRY_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

enum
{
	_rasterizer_vertex_type_environment_uncompressed = 0,
	_rasterizer_vertex_type_environment_compressed,
	_rasterizer_vertex_type_environment_lightmap_uncompressed,
	_rasterizer_vertex_type_environment_lightmap_compressed,
	_rasterizer_vertex_type_model_uncompressed,
	_rasterizer_vertex_type_model_compressed,
	_rasterizer_vertex_type_dynamic_unlit,
	_rasterizer_vertex_type_dynamic_lit,
	_rasterizer_vertex_type_dynamic_screen,
	_rasterizer_vertex_type_debug,
	_rasterizer_vertex_type_decal,
	_rasterizer_vertex_type_detail_object,
	NUMBER_OF_RASTERIZER_VERTEX_TYPES
};

/* ---------- types */

struct environment_vertex_uncompressed
{
	real_point3d position;
	real_vector3d normal;
	real_vector3d binormal;
	real_vector3d tangent;
	real_point2d texcoord;
};

struct environment_vertex_compressed
{
	real_point3d position;
	unsigned long normal;
	unsigned long binormal;
	unsigned long tangent;
	real_point2d texcoord;
};

struct environment_lightmap_vertex_uncompressed
{
	real_vector3d incident_radiosity;
	real_point2d texcoord;
};

struct environment_lightmap_vertex_compressed
{
	unsigned long incident_radiosity;
	short lightmap_u;
	short lightmap_v;
};

/* ---------- prototypes */

real uncompress_int8_to_real(unsigned char value);
real uncompress_int16_to_real(short value);
real_vector3d uncompress_int32_to_real_vector3d(unsigned long value);
long rasterizer_geometry_get_vertex_size(short type);
void rasterizer_geometry_byte_swap_vertices(short type, long count, void *vertices, long vertices_size);
void rasterizer_geometry_uncompress_vertices(short type, long count, void *uncompressed, long uncompressed_size, void const *compressed, long compressed_size);
boolean rasterizer_geometry_stripify(void const *unknown0, long unknown1);
void environment_vertex_compressed_get_point(struct environment_vertex_compressed const *vertex, real_point3d *point);
void environment_vertex_compressed_get_normal(struct environment_vertex_compressed const *vertex, real_vector3d *normal);
void environment_vertex_compressed_get_texcoord(struct environment_vertex_compressed const *vertex, real_point2d *texcoord);
void environment_lightmap_vertex_compressed_get_incident_radiosity(struct environment_lightmap_vertex_compressed const *vertex, real_vector3d *normal);
void environment_lightmap_vertex_compressed_get_texcoord(struct environment_lightmap_vertex_compressed const *vertex, real_point2d *texcoord);
unsigned char compress_real_to_int8(real value);
unsigned char compress_real_to_int8_clamp(real value);
short compress_real_to_int16(real value);
short compress_real_to_int16_clamp(real value);
unsigned long compress_real_vector3d_to_int32(real_vector3d const *vector);
unsigned long compress_real_vector3d_to_int32_clamp(real_vector3d const *vector);
void rasterizer_geometry_compress_vertices(short type, long count, void *compressed, long compressed_size, void const *uncompressed, long uncompressed_size);

#endif
