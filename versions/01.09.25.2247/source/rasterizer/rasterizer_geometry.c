/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "rasterizer/rasterizer_geometry.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\rasterizer_geometry.c"

/* ---------- globals */

static short const vertex_type_sizes[NUMBER_OF_RASTERIZER_VERTEX_TYPES] =
{
	sizeof(struct environment_vertex_uncompressed),
	sizeof(struct environment_vertex_compressed),
	sizeof(struct environment_lightmap_vertex_uncompressed),
	sizeof(struct environment_lightmap_vertex_compressed),
	sizeof(struct model_vertex_uncompressed),
	sizeof(struct model_vertex_compressed),
	24,
	36,
	20,
	16,
	16,
	8
};

/* ---------- public code */

real uncompress_int8_to_real(unsigned char value)
{
	return value * (1.0f / 255.0f);
}

real uncompress_int16_to_real(short value)
{
	return (value * 2.0f + 1.0f) * (1.0f / 65535.0f);
}

real_vector3d uncompress_int32_to_real_vector3d(unsigned long value)
{
	real_vector3d result;

	result.i = ((long)(value << 21) * (1.0f / 1048576.0f) + 1.0f) * (1.0f / 2047.0f);
	value >>= 11;
	result.j = ((long)(value << 21) * (1.0f / 1048576.0f) + 1.0f) * (1.0f / 2047.0f);
	value >>= 11;
	result.k = ((long)(value << 22) * (1.0f / 2097152.0f) + 1.0f) * (1.0f / 1023.0f);

	return result;
}

long rasterizer_geometry_get_vertex_size(short type)
{
	match_assert(THIS_FILE, 170, type>=0 && type<NUMBER_OF_RASTERIZER_VERTEX_TYPES);

	return vertex_type_sizes[type];
}

void rasterizer_geometry_byte_swap_vertices(short type, long count, void *vertices, long vertices_size)
{
}

void rasterizer_geometry_uncompress_vertices(short type, long count, void *uncompressed, long uncompressed_size, void const *compressed, long compressed_size)
{
	long i;

	match_assert(THIS_FILE, 280, uncompressed);
	match_assert(THIS_FILE, 281, compressed);

	switch (type)
	{
	case _rasterizer_vertex_type_environment_compressed:
	{
		match_assert(THIS_FILE, 287, count*sizeof(struct environment_vertex_uncompressed)==uncompressed_size);
		match_assert(THIS_FILE, 288, count*sizeof(struct environment_vertex_compressed)==compressed_size);

		for (i = 0; i < count; i++)
		{
			struct environment_vertex_uncompressed *dst = &((struct environment_vertex_uncompressed *)uncompressed)[i];
			struct environment_vertex_compressed const *src = &((struct environment_vertex_compressed const *)compressed)[i];

			dst->position = src->position;
			dst->normal = uncompress_int32_to_real_vector3d(src->normal);
			dst->binormal = uncompress_int32_to_real_vector3d(src->binormal);
			dst->tangent = uncompress_int32_to_real_vector3d(src->tangent);
			dst->texcoord = src->texcoord;
		}
		break;
	}
	case _rasterizer_vertex_type_environment_lightmap_compressed:
	{
		match_assert(THIS_FILE, 307, count*sizeof(struct environment_lightmap_vertex_uncompressed)==uncompressed_size);
		match_assert(THIS_FILE, 308, count*sizeof(struct environment_lightmap_vertex_compressed)==compressed_size);

		for (i = 0; i < count; i++)
		{
			struct environment_lightmap_vertex_uncompressed *dst = &((struct environment_lightmap_vertex_uncompressed *)uncompressed)[i];
			struct environment_lightmap_vertex_compressed const *src = &((struct environment_lightmap_vertex_compressed const *)compressed)[i];

			dst->incident_radiosity = uncompress_int32_to_real_vector3d(src->incident_radiosity);
			dst->texcoord.x = uncompress_int16_to_real(src->lightmap_u);
			dst->texcoord.y = uncompress_int16_to_real(src->lightmap_v);
		}
		break;
	}
	case _rasterizer_vertex_type_model_compressed:
	{
		match_assert(THIS_FILE, 325, count*sizeof(struct model_vertex_uncompressed)==uncompressed_size);
		match_assert(THIS_FILE, 326, count*sizeof(struct model_vertex_compressed)==compressed_size);

		for (i = 0; i < count; i++)
		{
			struct model_vertex_uncompressed *dst = &((struct model_vertex_uncompressed *)uncompressed)[i];
			struct model_vertex_compressed const *src = &((struct model_vertex_compressed const *)compressed)[i];

			dst->position = src->position;
			dst->normal = uncompress_int32_to_real_vector3d(src->normal);
			dst->binormal = uncompress_int32_to_real_vector3d(src->binormal);
			dst->tangent = uncompress_int32_to_real_vector3d(src->tangent);
			dst->texcoord.x = uncompress_int16_to_real(src->texcoord_u);
			dst->texcoord.y = uncompress_int16_to_real(src->texcoord_v);
			match_assert(THIS_FILE, 341, src->nodes[0]%3==0);
			match_assert(THIS_FILE, 342, src->nodes[1]%3==0);
			dst->nodes[0] = src->nodes[0] / 3;
			dst->nodes[1] = src->nodes[1] / 3;
			dst->weights[0] = uncompress_int8_to_real((unsigned char)src->weights[0]);
			dst->weights[1] = 1.0f - dst->weights[0];
		}
		break;
	}
	default:
		error(_error_silent, "### ERROR can't uncompress this type of vertex buffer");
		break;
	}
}

boolean rasterizer_geometry_stripify(void const *unknown0, long unknown1)
{
	return TRUE;
}

void environment_vertex_compressed_get_point(struct environment_vertex_compressed const *vertex, real_point3d *point)
{
	match_assert(THIS_FILE, 438, vertex);
	match_assert(THIS_FILE, 439, point);

	*point = vertex->position;
}

void environment_vertex_compressed_get_normal(struct environment_vertex_compressed const *vertex, real_vector3d *normal)
{
	match_assert(THIS_FILE, 450, vertex);
	match_assert(THIS_FILE, 451, normal);

	*normal = uncompress_int32_to_real_vector3d(vertex->normal);
}

void environment_vertex_compressed_get_texcoord(struct environment_vertex_compressed const *vertex, real_point2d *texcoord)
{
	match_assert(THIS_FILE, 462, vertex);
	match_assert(THIS_FILE, 463, texcoord);

	*texcoord = vertex->texcoord;
}

void environment_lightmap_vertex_compressed_get_incident_radiosity(struct environment_lightmap_vertex_compressed const *vertex, real_vector3d *normal)
{
	match_assert(THIS_FILE, 474, vertex);
	match_assert(THIS_FILE, 475, normal);

	*normal = uncompress_int32_to_real_vector3d(vertex->incident_radiosity);
}

void environment_lightmap_vertex_compressed_get_texcoord(struct environment_lightmap_vertex_compressed const *vertex, real_point2d *texcoord)
{
	match_assert(THIS_FILE, 486, vertex);
	match_assert(THIS_FILE, 487, texcoord);

	texcoord->x = uncompress_int16_to_real(vertex->lightmap_u);
	texcoord->y = uncompress_int16_to_real(vertex->lightmap_v);
}

unsigned char compress_real_to_int8(real z)
{
	match_assert(THIS_FILE, 42, z>=0.0f && z<=1.0f);

	return (unsigned char)fast_ftol(z * 255.0f);
}

unsigned char compress_real_to_int8_clamp(real z)
{
	return (unsigned char)fast_ftol(PIN(z, 0.0f, 1.0f) * 255.0f);
}

short compress_real_to_int16(real z)
{
	match_assert(THIS_FILE, 55, z>=-1.0f && z<=1.0f);

	return (short)fast_ftol((real)floor(z * 32767.5f));
}

short compress_real_to_int16_clamp(real z)
{
	return (short)fast_ftol((real)floor(PIN(z, -1.0f, 1.0f) * 32767.5f));
}

unsigned long compress_real_vector3d_to_int32(real_vector3d const *v)
{
	long i;
	long j;
	long k;

	match_assert(THIS_FILE, 69, v);
	match_vassert(THIS_FILE, 78,
		v->i>=-1.0f && v->i<=1.0f && v->j>=-1.0f && v->j<=1.0f && v->k>=-1.0f && v->k<=1.0f,
		csprintf(temporary, "invalid vector= [%f %f %f] 0x%x%x%x", v->i, v->j, v->k,
			*(unsigned long const *)&v->i, *(unsigned long const *)&v->j, *(unsigned long const *)&v->k));

	i = fast_ftol((real)floor(v->i * 1023.5f)) & 0x7FF;
	j = fast_ftol((real)floor(v->j * 1023.5f)) & 0x7FF;
	k = fast_ftol((real)floor(v->k * 511.5f)) & 0x3FF;
	{
		real_vector3d v2 = uncompress_int32_to_real_vector3d((k << 22) | (j << 11) | i);

		match_assert(THIS_FILE, 92, fabs(v2.i - v->i)<0.01f);
		match_assert(THIS_FILE, 93, fabs(v2.j - v->j)<0.01f);
		match_assert(THIS_FILE, 94, fabs(v2.k - v->k)<0.01f);
	}

	return (k << 22) | (j << 11) | i;
}

unsigned long compress_real_vector3d_to_int32_clamp(real_vector3d const *v)
{
	long i;
	long j;
	long k;

	match_assert(THIS_FILE, 104, v);

	i = fast_ftol((real)floor(PIN(v->i, -1.0f, 1.0f) * 1023.5f)) & 0x7FF;
	j = fast_ftol((real)floor(PIN(v->j, -1.0f, 1.0f) * 1023.5f)) & 0x7FF;
	k = fast_ftol((real)floor(PIN(v->k, -1.0f, 1.0f) * 511.5f)) & 0x3FF;
	{
		real_vector3d v2 = uncompress_int32_to_real_vector3d((k << 22) | (j << 11) | i);

		match_assert(THIS_FILE, 118, fabs(v2.i - v->i)<0.01f);
		match_assert(THIS_FILE, 119, fabs(v2.j - v->j)<0.01f);
		match_assert(THIS_FILE, 120, fabs(v2.k - v->k)<0.01f);
	}

	return (k << 22) | (j << 11) | i;
}

void rasterizer_geometry_compress_vertices(short type, long count, void *compressed, long compressed_size, void const *uncompressed, long uncompressed_size)
{
	long i;

	match_assert(THIS_FILE, 194, uncompressed);
	match_assert(THIS_FILE, 195, compressed);

	switch (type)
	{
	case _rasterizer_vertex_type_environment_uncompressed:
	{
		struct environment_vertex_uncompressed const *src = uncompressed;
		struct environment_vertex_compressed *dst = compressed;

		match_assert(THIS_FILE, 201, count*sizeof(struct environment_vertex_uncompressed)==uncompressed_size);
		match_assert(THIS_FILE, 202, count*sizeof(struct environment_vertex_compressed)==compressed_size);

		for (i = 0; i < count; i++, src++, dst++)
		{
			dst->position = src->position;
			dst->normal = compress_real_vector3d_to_int32_clamp(&src->normal);
			dst->binormal = compress_real_vector3d_to_int32_clamp(&src->binormal);
			dst->tangent = compress_real_vector3d_to_int32_clamp(&src->tangent);
			dst->texcoord = src->texcoord;
		}
		break;
	}
	case _rasterizer_vertex_type_environment_lightmap_uncompressed:
	{
		struct environment_lightmap_vertex_uncompressed const *src = uncompressed;
		struct environment_lightmap_vertex_compressed *dst = compressed;

		match_assert(THIS_FILE, 221, count*sizeof(struct environment_lightmap_vertex_uncompressed)==uncompressed_size);
		match_assert(THIS_FILE, 222, count*sizeof(struct environment_lightmap_vertex_compressed)==compressed_size);

		for (i = 0; i < count; i++, src++, dst++)
		{
			dst->incident_radiosity = compress_real_vector3d_to_int32_clamp(&src->incident_radiosity);
			dst->lightmap_u = compress_real_to_int16_clamp(src->texcoord.x);
			dst->lightmap_v = compress_real_to_int16_clamp(src->texcoord.y);
		}
		break;
	}
	case _rasterizer_vertex_type_model_uncompressed:
	{
		struct model_vertex_uncompressed const *src = uncompressed;
		struct model_vertex_compressed *dst = compressed;

		match_assert(THIS_FILE, 239, count*sizeof(struct model_vertex_uncompressed)==uncompressed_size);
		match_assert(THIS_FILE, 240, count*sizeof(struct model_vertex_compressed)==compressed_size);

		for (i = 0; i < count; i++, src++, dst++)
		{
			dst->position = src->position;
			dst->normal = compress_real_vector3d_to_int32_clamp(&src->normal);
			dst->binormal = compress_real_vector3d_to_int32_clamp(&src->binormal);
			dst->tangent = compress_real_vector3d_to_int32_clamp(&src->tangent);
			dst->texcoord_u = compress_real_to_int16_clamp(src->texcoord.x);
			dst->texcoord_v = compress_real_to_int16_clamp(src->texcoord.y);
			dst->nodes[0] = (unsigned char)(src->nodes[0] * 3);
			dst->nodes[1] = (unsigned char)(src->nodes[1] * 3);
			dst->weights[0] = compress_real_to_int16_clamp(src->weights[0]);
		}
		break;
	}
	default:
		error(_error_silent, "### ERROR can't compress this type of vertex buffer");
		break;
	}
}
