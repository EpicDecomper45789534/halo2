/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "main/main.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_frame_statistics.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_draw_primitives.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_draw_primitives.c"

#ifdef DEBUG
#define RASTERIZER_MAXIMUM_DYNAMIC_DEBUG_VERTICES 0x6000
#else
#define RASTERIZER_MAXIMUM_DYNAMIC_DEBUG_VERTICES 0
#endif
#define RASTERIZER_DYNAMIC_BUFFER_USAGE (D3DUSAGE_DYNAMIC|D3DUSAGE_WRITEONLY)
#define RASTERIZER_DYNAMIC_BUFFER_POOL 0

enum
{
	RASTERIZER_MAXIMUM_DYNAMIC_TRIANGLES = 32768,
	RASTERIZER_MAXIMUM_DYNAMIC_UNLIT_VERTICES = 8192,
	RASTERIZER_MAXIMUM_DYNAMIC_BUFFERS = 1024,
	RASTERIZER_MAXIMUM_PRIMITIVES_PER_DRAW_COMMAND = 10000,

	NUMBER_OF_VERTICES_PER_TRIANGLE = 3
};

enum
{
	_triangle_buffer_type_triangle_list = 0,
	_triangle_buffer_type_triangle_strip,
	NUMBER_OF_TRIANGLE_BUFFER_TYPES
};

/* ---------- types */

struct dynamic_vertex_group
{
	long vertex_count;
	long vertex_count_limit;
	long maximum_vertex_count;
	IDirect3DVertexBuffer8 *d3d_vertex_buffer;
	boolean discard;
};

struct dynamic_vertex_buffer
{
	short type;
	long vertex_start_index;
	long vertex_count;
	void *vertices;
};

struct dynamic_vertex_globals
{
	struct dynamic_vertex_group groups[NUMBER_OF_RASTERIZER_VERTEX_TYPES];
	struct dynamic_vertex_buffer buffers[RASTERIZER_MAXIMUM_DYNAMIC_BUFFERS];
	long buffer_count;
};

struct dynamic_triangle_buffer
{
	long triangle_start_index;
	long triangle_count;
	struct rasterizer_triangle *triangles;
};

struct dynamic_triangle_globals
{
	struct dynamic_triangle_buffer buffers[RASTERIZER_MAXIMUM_DYNAMIC_BUFFERS];
	long buffer_count;
	long triangle_count;
	IDirect3DIndexBuffer8 *d3d_index_buffer;
	boolean discard;
};

/* ---------- globals */

static struct dynamic_vertex_globals dynamic_vertices;
static struct dynamic_triangle_globals dynamic_triangles;
static IDirect3DVertexBuffer8 *aux_dynamic_unlit_vb;
static boolean dynamic_triangles_warning_issued;
static boolean dynamic_vertices_warning_issued;

static D3DPRIMITIVETYPE const d3d_primitive_type_table[NUMBER_OF_TRIANGLE_BUFFER_TYPES] =
{
	D3DPT_TRIANGLELIST,
	D3DPT_TRIANGLESTRIP
};

/* ---------- public code */

void rasterizer_dynamic_geometry_begin(void)
{
	long type;

	if (rasterizer_debug_options.splitscreen_VB_optimization_enabled)
	{
		match_assert(THIS_FILE, 198, global_window_parameters.window_index>=0);
		match_assert(THIS_FILE, 199, global_window_parameters.window_index<main_get_window_count());

		for (type = 0; type < NUMBER_OF_RASTERIZER_VERTEX_TYPES; type++)
		{
			if (global_window_parameters.window_index == 0)
			{
				dynamic_vertices.groups[type].vertex_count = 0;
				dynamic_vertices.groups[type].discard = TRUE;
			}
			else
			{
				dynamic_vertices.groups[type].vertex_count_limit = (global_window_parameters.window_index + 1) * dynamic_vertices.groups[type].maximum_vertex_count / main_get_window_count();
			}
		}

		dynamic_triangles.triangle_count = 0;
		dynamic_triangles.discard = TRUE;

		if (global_window_parameters.window_index == 0)
		{
			dynamic_vertices.buffer_count = 0;
		}
		dynamic_triangles.buffer_count = 0;
	}
	else
	{
		for (type = 0; type < NUMBER_OF_RASTERIZER_VERTEX_TYPES; type++)
		{
			dynamic_vertices.groups[type].vertex_count = 0;
			dynamic_vertices.groups[type].discard = TRUE;
		}

		dynamic_triangles.triangle_count = 0;
		dynamic_triangles.discard = TRUE;
		dynamic_vertices.buffer_count = 0;
		dynamic_triangles.buffer_count = 0;
	}
}

void rasterizer_dynamic_geometry_end(void)
{
}

long _rasterizer_dynamic_triangles_new(long count)
{
	long dynamic_triangle_buffer_index = NONE;

	match_assert(THIS_FILE, 284, count>=0);
	match_assert(THIS_FILE, 285, dynamic_triangles.d3d_index_buffer);
	match_assert(THIS_FILE, 286, global_d3d_device);

	if (count > 0)
	{
		if (dynamic_triangles.triangle_count < RASTERIZER_MAXIMUM_DYNAMIC_TRIANGLES - count &&
			dynamic_triangles.buffer_count < RASTERIZER_MAXIMUM_DYNAMIC_BUFFERS - 1)
		{
			struct dynamic_triangle_buffer *dynamic_triangle_buffer;

			dynamic_triangle_buffer_index = dynamic_triangles.buffer_count;
			dynamic_triangle_buffer = &dynamic_triangles.buffers[dynamic_triangle_buffer_index];
			dynamic_triangle_buffer->triangle_start_index = dynamic_triangles.triangle_count;
			dynamic_triangle_buffer->triangle_count = count;
			dynamic_triangles.triangle_count += count;
			dynamic_triangles.buffer_count++;

			if (rasterizer_debug_options.statistics_mode == 2)
			{
				rasterizer_frame_statistics.dynamic_triangle_count += count;
				rasterizer_frame_statistics.dynamic_triangle_buffer_count++;
			}
		}
		else if (!dynamic_triangles_warning_issued)
		{
			error(_error_silent, "### ERROR too many dynamic triangles requested from rasterizer");
			dynamic_triangles_warning_issued = TRUE;
		}
	}

	return dynamic_triangle_buffer_index;
}

void _rasterizer_dynamic_triangles_delete(long dynamic_triangle_buffer_index)
{
}

long _rasterizer_dynamic_vertices_new(short type, long count)
{
	long dynamic_vertex_buffer_index = NONE;

	match_assert(THIS_FILE, 426, count>=0);
	match_assert(THIS_FILE, 427, type>=0 && type<NUMBER_OF_RASTERIZER_VERTEX_TYPES);
	match_assert(THIS_FILE, 429, dynamic_vertices.groups[type].d3d_vertex_buffer);
	match_assert(THIS_FILE, 430, global_d3d_device);

	if (count > 0)
	{
		struct dynamic_vertex_group *group = &dynamic_vertices.groups[type];

		if (group->vertex_count < group->vertex_count_limit - count &&
			dynamic_vertices.buffer_count < RASTERIZER_MAXIMUM_DYNAMIC_BUFFERS - 1)
		{
			struct dynamic_vertex_buffer *dynamic_vertex_buffer;
			long vertex_size = rasterizer_geometry_get_vertex_size(type);

			dynamic_vertex_buffer_index = dynamic_vertices.buffer_count;
			dynamic_vertex_buffer = &dynamic_vertices.buffers[dynamic_vertex_buffer_index];
			dynamic_vertex_buffer->type = type;
			dynamic_vertex_buffer->vertex_start_index = group->vertex_count;
			dynamic_vertex_buffer->vertex_count = count;
			group->vertex_count += count;
			dynamic_vertices.buffer_count++;

			if (rasterizer_debug_options.statistics_mode == 2)
			{
				rasterizer_frame_statistics.dynamic_vertex_count += count;
				rasterizer_frame_statistics.dynamic_vertex_buffer_count++;
			}
		}
		else if (!dynamic_vertices_warning_issued)
		{
			error(_error_silent, "### ERROR too many dynamic vertices requested from rasterizer");
			dynamic_vertices_warning_issued = TRUE;
		}
	}

	return dynamic_vertex_buffer_index;
}

short _rasterizer_dynamic_vertices_get_type(long dynamic_vertex_buffer_index)
{
	short type = NONE;

	match_assert(THIS_FILE, 478, global_d3d_device);

	if (dynamic_vertex_buffer_index != NONE)
	{
		match_assert(THIS_FILE, 484, dynamic_vertex_buffer_index>=0);
		match_assert(THIS_FILE, 485, dynamic_vertex_buffer_index<dynamic_vertices.buffer_count);

		type = dynamic_vertices.buffers[dynamic_vertex_buffer_index].type;
	}
	else
	{
		error(_error_silent, "### WARNING tried to query dynamic vertices with index=NONE");
	}

	return type;
}

static IDirect3DVertexBuffer8 *rasterizer_dynamic_vertices_get_buffer(struct dynamic_vertex_group *group)
{
	match_assert(THIS_FILE, 504, group);

	if (group == &dynamic_vertices.groups[_rasterizer_vertex_type_dynamic_unlit] && (rasterizer_globals.unknown_18 & 1))
	{
		return aux_dynamic_unlit_vb;
	}

	return group->d3d_vertex_buffer;
}

void _rasterizer_dynamic_vertices_delete(long dynamic_vertex_buffer_index)
{
}

void rasterizer_draw_dynamic_vertices(long first_primitive_index, long primitive_count, long dynamic_vertex_buffer_index, short vertices_per_primitive)
{
	boolean success = TRUE;

	match_assert(THIS_FILE, 651, global_d3d_device);

	while (primitive_count > 0 && dynamic_vertex_buffer_index != NONE)
	{
		struct dynamic_vertex_buffer *dynamic_vertex_buffer;
		struct dynamic_vertex_group *group;
		IDirect3DVertexBuffer8 *d3d_vertex_buffer;
		D3DPRIMITIVETYPE d3d_primitive_type;
		long vertex_size;
		long local_primitive_count;

		match_assert(THIS_FILE, 666, dynamic_vertex_buffer_index>=0);
		match_assert(THIS_FILE, 667, dynamic_vertex_buffer_index<dynamic_vertices.buffer_count);

		switch (vertices_per_primitive)
		{
		case 4:
			d3d_primitive_type = D3DPT_QUADLIST;
			break;
		case 3:
			d3d_primitive_type = D3DPT_TRIANGLELIST;
			break;
		case 2:
			d3d_primitive_type = D3DPT_LINELIST;
			break;
		default:
			match_assert(THIS_FILE, 682, primitive_count==1);
			primitive_count = vertices_per_primitive - 2;
			match_assert(THIS_FILE, 686, first_primitive_index==0);
			match_assert(THIS_FILE, 687, vertices_per_primitive<=RASTERIZER_MAXIMUM_PRIMITIVES_PER_DRAW_COMMAND);
			d3d_primitive_type = D3DPT_TRIANGLESTRIP;
			break;
		}

		dynamic_vertex_buffer = &dynamic_vertices.buffers[dynamic_vertex_buffer_index];
				vertex_size = rasterizer_geometry_get_vertex_size(dynamic_vertex_buffer->type);
		group = &dynamic_vertices.groups[dynamic_vertex_buffer->type];
		d3d_vertex_buffer = rasterizer_dynamic_vertices_get_buffer(group);

		match_assert(THIS_FILE, 701, d3d_vertex_buffer);
		match_assert(THIS_FILE, 704, dynamic_vertex_buffer->vertex_start_index>=0);
		match_assert(THIS_FILE, 705, dynamic_vertex_buffer->vertex_start_index<=group->vertex_count - dynamic_vertex_buffer->vertex_count);

		local_primitive_count = MIN(primitive_count, RASTERIZER_MAXIMUM_PRIMITIVES_PER_DRAW_COMMAND);

		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, d3d_vertex_buffer, vertex_size));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_DrawPrimitive(global_d3d_device, d3d_primitive_type, first_primitive_index*vertices_per_primitive + dynamic_vertex_buffer->vertex_start_index, local_primitive_count));

		first_primitive_index += local_primitive_count;
		primitive_count -= local_primitive_count;
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_draw_dynamic_vertices failed");
	}
}

void rasterizer_draw_dynamic_triangles_dynamic_vertices(long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, long dynamic_vertex_buffer_index)
{
	boolean success = TRUE;

	match_assert(THIS_FILE, 741, global_d3d_device);

	while (triangle_count > 0 && dynamic_triangle_buffer_index != NONE && dynamic_vertex_buffer_index != NONE)
	{
		struct dynamic_vertex_buffer *dynamic_vertex_buffer;
		struct dynamic_triangle_buffer *dynamic_triangle_buffer;
		struct dynamic_vertex_group *group;
		IDirect3DVertexBuffer8 *d3d_vertex_buffer;
		long vertex_size;
		long local_triangle_count;

		match_assert(THIS_FILE, 756, dynamic_triangles.d3d_index_buffer);
		match_assert(THIS_FILE, 759, dynamic_triangle_buffer_index>=0);
		match_assert(THIS_FILE, 760, dynamic_triangle_buffer_index<dynamic_triangles.buffer_count);
		match_assert(THIS_FILE, 761, dynamic_vertex_buffer_index>=0);
		match_assert(THIS_FILE, 762, dynamic_vertex_buffer_index<dynamic_vertices.buffer_count);

		dynamic_vertex_buffer = &dynamic_vertices.buffers[dynamic_vertex_buffer_index];
		dynamic_triangle_buffer = &dynamic_triangles.buffers[dynamic_triangle_buffer_index];
		vertex_size = rasterizer_geometry_get_vertex_size(dynamic_vertex_buffer->type);
		group = &dynamic_vertices.groups[dynamic_vertex_buffer->type];
		d3d_vertex_buffer = rasterizer_dynamic_vertices_get_buffer(group);

		match_assert(THIS_FILE, 773, d3d_vertex_buffer);
		match_assert(THIS_FILE, 776, dynamic_vertex_buffer->vertex_start_index>=0);
		match_assert(THIS_FILE, 777, dynamic_vertex_buffer->vertex_start_index<=group->vertex_count - dynamic_vertex_buffer->vertex_count);

		match_assert(THIS_FILE, 780, dynamic_triangle_buffer->triangle_start_index>=0);
		match_assert(THIS_FILE, 781, triangle_count>=0);
		match_assert(THIS_FILE, 782, triangle_count<=dynamic_triangle_buffer->triangle_count - first_triangle_index);

		local_triangle_count = MIN(triangle_count, RASTERIZER_MAXIMUM_PRIMITIVES_PER_DRAW_COMMAND);

		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, d3d_vertex_buffer, vertex_size));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetIndices(global_d3d_device, dynamic_triangles.d3d_index_buffer, dynamic_vertex_buffer->vertex_start_index));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_DrawIndexedPrimitive(global_d3d_device, D3DPT_TRIANGLELIST, 0, dynamic_vertex_buffer->vertex_count, NUMBER_OF_VERTICES_PER_TRIANGLE*(first_triangle_index + dynamic_triangle_buffer->triangle_start_index), local_triangle_count));

		first_triangle_index += local_triangle_count;
		triangle_count -= local_triangle_count;
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_draw_dynamic_triangles_dynamic_vertices failed");
	}
}

void rasterizer_draw_dynamic_triangles_static_vertices(long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer)
{
	boolean success = TRUE;

	match_assert(THIS_FILE, 823, global_d3d_device);

	while (triangle_count > 0 && dynamic_triangle_buffer_index != NONE && vertex_buffer && vertex_buffer->hardware_format)
	{
		struct dynamic_triangle_buffer *dynamic_triangle_buffer;
		long vertex_size;
		long local_triangle_count;

		match_assert(THIS_FILE, 834, dynamic_triangles.d3d_index_buffer);
		match_assert(THIS_FILE, 837, dynamic_triangle_buffer_index>=0);
		match_assert(THIS_FILE, 838, dynamic_triangle_buffer_index<dynamic_triangles.buffer_count);

		dynamic_triangle_buffer = &dynamic_triangles.buffers[dynamic_triangle_buffer_index];
		vertex_size = rasterizer_geometry_get_vertex_size(vertex_buffer->type);

		match_assert(THIS_FILE, 845, dynamic_triangle_buffer->triangle_start_index>=0);
		match_assert(THIS_FILE, 846, triangle_count>=0);
		match_assert(THIS_FILE, 847, triangle_count<=dynamic_triangle_buffer->triangle_count - first_triangle_index);

		local_triangle_count = MIN(triangle_count, RASTERIZER_MAXIMUM_PRIMITIVES_PER_DRAW_COMMAND);

		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, (IDirect3DVertexBuffer8*)vertex_buffer->hardware_format, vertex_size));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetIndices(global_d3d_device, dynamic_triangles.d3d_index_buffer, 0));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_DrawIndexedPrimitive(global_d3d_device, D3DPT_TRIANGLELIST, 0, vertex_buffer->count, NUMBER_OF_VERTICES_PER_TRIANGLE*(first_triangle_index + dynamic_triangle_buffer->triangle_start_index), local_triangle_count));

		first_triangle_index += local_triangle_count;
		triangle_count -= local_triangle_count;
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_draw_dynamic_triangles_static_vertices failed");
	}
}

void rasterizer_draw_dynamic_triangles_static_vertices2(long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer0, struct vertex_buffer const *vertex_buffer1)
{
	boolean success = TRUE;

	match_assert(THIS_FILE, 890, global_d3d_device);

	while (triangle_count > 0 && dynamic_triangle_buffer_index != NONE && vertex_buffer0 && vertex_buffer0->hardware_format && vertex_buffer1 && vertex_buffer1->hardware_format)
	{
		struct dynamic_triangle_buffer *dynamic_triangle_buffer;
		long vertex_size0;
		long vertex_size1;
		long local_triangle_count;

		match_assert(THIS_FILE, 903, dynamic_triangles.d3d_index_buffer);
		match_assert(THIS_FILE, 906, dynamic_triangle_buffer_index>=0);
		match_assert(THIS_FILE, 907, dynamic_triangle_buffer_index<dynamic_triangles.buffer_count);

		dynamic_triangle_buffer = &dynamic_triangles.buffers[dynamic_triangle_buffer_index];
		vertex_size0 = rasterizer_geometry_get_vertex_size(vertex_buffer0->type);
		vertex_size1 = rasterizer_geometry_get_vertex_size(vertex_buffer1->type);

		match_assert(THIS_FILE, 915, dynamic_triangle_buffer->triangle_start_index>=0);
		match_assert(THIS_FILE, 916, triangle_count>=0);
		match_assert(THIS_FILE, 917, triangle_count<=dynamic_triangle_buffer->triangle_count - first_triangle_index);

		local_triangle_count = MIN(triangle_count, RASTERIZER_MAXIMUM_PRIMITIVES_PER_DRAW_COMMAND);

		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, (IDirect3DVertexBuffer8*)vertex_buffer0->hardware_format, vertex_size0));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, 1, (IDirect3DVertexBuffer8*)vertex_buffer1->hardware_format, vertex_size1));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetIndices(global_d3d_device, dynamic_triangles.d3d_index_buffer, 0));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_DrawIndexedPrimitive(global_d3d_device, D3DPT_TRIANGLELIST, 0, vertex_buffer0->count, NUMBER_OF_VERTICES_PER_TRIANGLE*(first_triangle_index + dynamic_triangle_buffer->triangle_start_index), local_triangle_count));

		first_triangle_index += local_triangle_count;
		triangle_count -= local_triangle_count;
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_draw_dynamic_triangles_static_vertices2 failed");
	}
}

void rasterizer_draw_static_triangles_dynamic_vertices(struct triangle_buffer const *triangle_buffer, long first_triangle_index, long triangle_count, long dynamic_vertex_buffer_index)
{
	boolean success = TRUE;
	long local_triangle_vertex_indices_offset = 0;

	match_assert(THIS_FILE, 963, global_d3d_device);

	while (triangle_count > 0 && triangle_buffer && triangle_buffer->hardware_format && dynamic_vertex_buffer_index != NONE)
	{
		struct dynamic_vertex_buffer *dynamic_vertex_buffer;
		struct dynamic_vertex_group *group;
		IDirect3DVertexBuffer8 *d3d_vertex_buffer;
		long vertex_size;
		long local_triangle_count;

		match_assert(THIS_FILE, 977, dynamic_triangles.d3d_index_buffer);
		match_assert(THIS_FILE, 980, dynamic_vertex_buffer_index>=0);
		match_assert(THIS_FILE, 981, dynamic_vertex_buffer_index<dynamic_vertices.buffer_count);

		dynamic_vertex_buffer = &dynamic_vertices.buffers[dynamic_vertex_buffer_index];
				vertex_size = rasterizer_geometry_get_vertex_size(dynamic_vertex_buffer->type);
		group = &dynamic_vertices.groups[dynamic_vertex_buffer->type];
		d3d_vertex_buffer = rasterizer_dynamic_vertices_get_buffer(group);

		match_assert(THIS_FILE, 991, d3d_vertex_buffer);
		match_assert(THIS_FILE, 994, dynamic_vertex_buffer->vertex_start_index>=0);
		match_assert(THIS_FILE, 995, dynamic_vertex_buffer->vertex_start_index<=group->vertex_count - dynamic_vertex_buffer->vertex_count);
		match_assert(THIS_FILE, 998, first_triangle_index==0);
		match_assert(THIS_FILE, 999, triangle_buffer->type>=0 && triangle_buffer->type<NUMBER_OF_TRIANGLE_BUFFER_TYPES);

		local_triangle_count = MIN(triangle_count, RASTERIZER_MAXIMUM_PRIMITIVES_PER_DRAW_COMMAND);

		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, d3d_vertex_buffer, vertex_size));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetIndices(global_d3d_device, (IDirect3DIndexBuffer8*)triangle_buffer->hardware_format, dynamic_vertex_buffer->vertex_start_index));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_DrawIndexedPrimitive(global_d3d_device, d3d_primitive_type_table[triangle_buffer->type], 0, dynamic_vertex_buffer->vertex_count, local_triangle_vertex_indices_offset, local_triangle_count));

		triangle_count -= local_triangle_count;

		switch (triangle_buffer->type)
		{
		case _triangle_buffer_type_triangle_strip:
			local_triangle_vertex_indices_offset += local_triangle_count;
			break;
		case _triangle_buffer_type_triangle_list:
			local_triangle_vertex_indices_offset += local_triangle_count * NUMBER_OF_VERTICES_PER_TRIANGLE;
			break;
		default:
			match_vassert(THIS_FILE, 1030, FALSE, "### ERROR unsupported triangle buffer type");
			break;
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_draw_static_triangles_dynamic_vertices failed");
	}
}

void rasterizer_draw_static_triangles_static_vertices(struct triangle_buffer const *triangle_buffer, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer)
{
	boolean success = TRUE;
	long local_triangle_vertex_indices_offset = 0;

	match_assert(THIS_FILE, 1063, global_d3d_device);

	while (triangle_count > 0 && triangle_buffer && triangle_buffer->hardware_format && vertex_buffer && vertex_buffer->hardware_format)
	{
		long vertex_size;
		long local_triangle_count;

		match_assert(THIS_FILE, 1073, dynamic_triangles.d3d_index_buffer);
		match_assert(THIS_FILE, 1078, first_triangle_index==0);
		match_assert(THIS_FILE, 1079, triangle_buffer->type>=0 && triangle_buffer->type<NUMBER_OF_TRIANGLE_BUFFER_TYPES);

		vertex_size = rasterizer_geometry_get_vertex_size(vertex_buffer->type);
		local_triangle_count = MIN(triangle_count, RASTERIZER_MAXIMUM_PRIMITIVES_PER_DRAW_COMMAND);

		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, (IDirect3DVertexBuffer8*)vertex_buffer->hardware_format, vertex_size));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetIndices(global_d3d_device, (IDirect3DIndexBuffer8*)triangle_buffer->hardware_format, 0));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_DrawIndexedPrimitive(global_d3d_device, d3d_primitive_type_table[triangle_buffer->type], 0, vertex_buffer->count, local_triangle_vertex_indices_offset, local_triangle_count));

		triangle_count -= local_triangle_count;

		switch (triangle_buffer->type)
		{
		case _triangle_buffer_type_triangle_strip:
			local_triangle_vertex_indices_offset += local_triangle_count;
			break;
		case _triangle_buffer_type_triangle_list:
			local_triangle_vertex_indices_offset += local_triangle_count * NUMBER_OF_VERTICES_PER_TRIANGLE;
			break;
		default:
			match_vassert(THIS_FILE, 1113, FALSE, "### ERROR unsupported triangle buffer type");
			break;
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_draw_static_triangles_static_vertices failed");
	}
}

void rasterizer_draw(struct triangle_buffer const *triangle_buffer, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer, long dynamic_vertex_buffer_index)
{
	match_assert(THIS_FILE, 1145, triangle_buffer || dynamic_triangle_buffer_index!=NONE);
	match_assert(THIS_FILE, 1146, !triangle_buffer || dynamic_triangle_buffer_index==NONE);
	match_assert(THIS_FILE, 1149, vertex_buffer || dynamic_vertex_buffer_index!=NONE);
	match_assert(THIS_FILE, 1150, !vertex_buffer || dynamic_vertex_buffer_index==NONE);

	if (triangle_buffer)
	{
		if (vertex_buffer)
		{
			rasterizer_draw_static_triangles_static_vertices(triangle_buffer, first_triangle_index, triangle_count, vertex_buffer);
		}
		else
		{
			rasterizer_draw_static_triangles_dynamic_vertices(triangle_buffer, first_triangle_index, triangle_count, dynamic_vertex_buffer_index);
		}
	}
	else
	{
		if (vertex_buffer)
		{
			rasterizer_draw_dynamic_triangles_static_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);
		}
		else
		{
			rasterizer_draw_dynamic_triangles_dynamic_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count, dynamic_vertex_buffer_index);
		}
	}
}

boolean rasterizer_dynamic_geometry_initialize(void)
{
	boolean success = TRUE;
	short vertex_type;

	match_assert(THIS_FILE, 93, global_d3d_device);

	RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateIndexBuffer(global_d3d_device, sizeof(struct rasterizer_triangle)*RASTERIZER_MAXIMUM_DYNAMIC_TRIANGLES, RASTERIZER_DYNAMIC_BUFFER_USAGE, D3DFMT_INDEX16, RASTERIZER_DYNAMIC_BUFFER_POOL, &dynamic_triangles.d3d_index_buffer));

	if (!dynamic_triangles.d3d_index_buffer)
	{
		success = FALSE;
	}

	if (!success)
	{
		dynamic_triangles.d3d_index_buffer = NULL;
		error(_error_silent, "### ERROR failed to create dynamic triangle buffer");
	}

	for (vertex_type = 0; success && vertex_type < NUMBER_OF_RASTERIZER_VERTEX_TYPES; vertex_type++)
	{
		struct dynamic_vertex_group *group = &dynamic_vertices.groups[vertex_type];
		long count;

		switch (vertex_type)
		{
		case _rasterizer_vertex_type_dynamic_unlit:
			count = RASTERIZER_MAXIMUM_DYNAMIC_UNLIT_VERTICES;
			break;
		case _rasterizer_vertex_type_debug:
			count = RASTERIZER_MAXIMUM_DYNAMIC_DEBUG_VERTICES;
			break;
		case _rasterizer_vertex_type_model_compressed:
			count = 0x800;
			break;
		case _rasterizer_vertex_type_dynamic_lit:
			count = 0;
			break;
		case _rasterizer_vertex_type_dynamic_screen:
			count = 0;
			break;
		default:
			count = 0;
			break;
		}

		if (count)
		{
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateVertexBuffer(global_d3d_device, rasterizer_geometry_get_vertex_size(vertex_type)*count, RASTERIZER_DYNAMIC_BUFFER_USAGE, 0, RASTERIZER_DYNAMIC_BUFFER_POOL, &group->d3d_vertex_buffer));

			if (!group->d3d_vertex_buffer)
			{
				success = FALSE;
			}

			if (!success)
			{
				group->d3d_vertex_buffer = NULL;
				error(_error_silent, "### ERROR failed to create dynamic vertex buffer");
			}
		}
		else
		{
			group->d3d_vertex_buffer = NULL;
		}

		group->vertex_count_limit = count;
		group->maximum_vertex_count = count;
	}

	if (success)
	{
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateVertexBuffer(global_d3d_device, rasterizer_geometry_get_vertex_size(_rasterizer_vertex_type_dynamic_unlit)*RASTERIZER_MAXIMUM_DYNAMIC_UNLIT_VERTICES, RASTERIZER_DYNAMIC_BUFFER_USAGE, 0, RASTERIZER_DYNAMIC_BUFFER_POOL, &aux_dynamic_unlit_vb));

		if (!aux_dynamic_unlit_vb)
		{
			success = FALSE;
		}

		if (!success)
		{
			aux_dynamic_unlit_vb = NULL;
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR failed to initialize rasterizer dynamic geometry");
	}

	return success;
}

void rasterizer_dynamic_geometry_dispose(void)
{
	short type;

	match_assert(THIS_FILE, 263, global_d3d_device);

	for (type = 0; type < NUMBER_OF_RASTERIZER_VERTEX_TYPES; type++)
	{
		if (dynamic_vertices.groups[type].d3d_vertex_buffer)
		{
			IDirect3DVertexBuffer8_Release(dynamic_vertices.groups[type].d3d_vertex_buffer);
			dynamic_vertices.groups[type].d3d_vertex_buffer = NULL;
		}
	}

	if (aux_dynamic_unlit_vb)
	{
		IDirect3DVertexBuffer8_Release(aux_dynamic_unlit_vb);
		aux_dynamic_unlit_vb = NULL;
	}

	if (dynamic_triangles.d3d_index_buffer)
	{
		IDirect3DIndexBuffer8_Release(dynamic_triangles.d3d_index_buffer);
		dynamic_triangles.d3d_index_buffer = NULL;
	}
}

struct rasterizer_triangle *_rasterizer_dynamic_triangles_lock(long dynamic_triangle_buffer_index)
{
	struct rasterizer_triangle *triangles = NULL;

	match_assert(THIS_FILE, 331, global_d3d_device);

	if (dynamic_triangle_buffer_index != NONE)
	{
		struct dynamic_triangle_buffer *dynamic_triangle_buffer;

		match_assert(THIS_FILE, 337, dynamic_triangle_buffer_index>=0);
		match_assert(THIS_FILE, 338, dynamic_triangle_buffer_index<dynamic_triangles.buffer_count);
		match_assert(THIS_FILE, 340, dynamic_triangles.d3d_index_buffer);

		dynamic_triangle_buffer = &dynamic_triangles.buffers[dynamic_triangle_buffer_index];
		match_assert(THIS_FILE, 344, dynamic_triangle_buffer->triangle_count>0);

		IDirect3DIndexBuffer8_Lock(dynamic_triangles.d3d_index_buffer,
			dynamic_triangle_buffer->triangle_start_index * sizeof(struct rasterizer_triangle),
			dynamic_triangle_buffer->triangle_count * sizeof(struct rasterizer_triangle),
			(byte **)&dynamic_triangle_buffer->triangles,
			dynamic_triangles.discard ? 0 : D3DLOCK_NOOVERWRITE);
		dynamic_triangles.discard = FALSE;
		triangles = dynamic_triangle_buffer->triangles;
	}
	else
	{
		error(_error_silent, "### WARNING tried to lock dynamic triangles with index=NONE");
	}

	return triangles;
}

void _rasterizer_dynamic_triangles_unlock(long dynamic_triangle_buffer_index)
{
	match_assert(THIS_FILE, 373, global_d3d_device);

	if (dynamic_triangle_buffer_index != NONE)
	{
		match_assert(THIS_FILE, 377, dynamic_triangle_buffer_index>=0);
		match_assert(THIS_FILE, 378, dynamic_triangle_buffer_index<dynamic_triangles.buffer_count);
		match_assert(THIS_FILE, 380, dynamic_triangles.d3d_index_buffer);

		IDirect3DIndexBuffer8_Unlock(dynamic_triangles.d3d_index_buffer);
	}
	else
	{
		error(_error_silent, "### WARNING tried to unlock dynamic triangles with index=NONE");
	}
}

void *_rasterizer_dynamic_vertices_lock(long dynamic_vertex_buffer_index)
{
	void *vertices = NULL;

	match_assert(THIS_FILE, 519, global_d3d_device);

#ifdef DEBUG
	if (!rasterizer_globals.current_lock_operation)
	{
		error(_error_silent, "### WARNING: tried to lock dynamic vertices without specifying a lock operation");
	}
#endif

	if (dynamic_vertex_buffer_index != NONE)
	{
		struct dynamic_vertex_buffer *dynamic_vertex_buffer;
		struct dynamic_vertex_group *group;
		IDirect3DVertexBuffer8 *d3d_vertex_buffer;
		long vertex_size;

		match_assert(THIS_FILE, 535, dynamic_vertex_buffer_index>=0);
		match_assert(THIS_FILE, 536, dynamic_vertex_buffer_index<dynamic_vertices.buffer_count);
		match_assert(THIS_FILE, 539, dynamic_triangles.d3d_index_buffer);

		dynamic_vertex_buffer = &dynamic_vertices.buffers[dynamic_vertex_buffer_index];
		vertex_size = rasterizer_geometry_get_vertex_size(dynamic_vertex_buffer->type);

		match_assert(THIS_FILE, 544, dynamic_vertex_buffer->type>=0);
		match_assert(THIS_FILE, 545, dynamic_vertex_buffer->type<NUMBER_OF_RASTERIZER_VERTEX_TYPES);
		match_assert(THIS_FILE, 546, dynamic_vertex_buffer->vertex_count>0);

		group = &dynamic_vertices.groups[dynamic_vertex_buffer->type];
		d3d_vertex_buffer = rasterizer_dynamic_vertices_get_buffer(group);
		match_assert(THIS_FILE, 551, d3d_vertex_buffer);

		IDirect3DVertexBuffer8_Lock(d3d_vertex_buffer,
			dynamic_vertex_buffer->vertex_start_index * vertex_size,
			dynamic_vertex_buffer->vertex_count * vertex_size,
			(byte **)&dynamic_vertex_buffer->vertices,
			group->discard ? 0 : D3DLOCK_READONLY);
		group->discard = FALSE;
		vertices = dynamic_vertex_buffer->vertices;
	}
	else
	{
		error(_error_silent, "### WARNING tried to lock dynamic vertices with index=NONE");
	}

	return vertices;
}

void _rasterizer_dynamic_vertices_unlock(long dynamic_vertex_buffer_index)
{
	match_assert(THIS_FILE, 582, global_d3d_device);

	if (dynamic_vertex_buffer_index != NONE)
	{
		struct dynamic_vertex_buffer *buffer;
		IDirect3DVertexBuffer8 *d3d_vertex_buffer;

		match_assert(THIS_FILE, 588, dynamic_vertex_buffer_index>=0);
		match_assert(THIS_FILE, 589, dynamic_vertex_buffer_index<dynamic_vertices.buffer_count);
		match_assert(THIS_FILE, 591, dynamic_triangles.d3d_index_buffer);

		buffer = &dynamic_vertices.buffers[dynamic_vertex_buffer_index];
		match_assert(THIS_FILE, 595, buffer->type>=0 && buffer->type<NUMBER_OF_RASTERIZER_VERTEX_TYPES);

		d3d_vertex_buffer = rasterizer_dynamic_vertices_get_buffer(&dynamic_vertices.groups[buffer->type]);
		match_assert(THIS_FILE, 600, d3d_vertex_buffer);

		IDirect3DVertexBuffer8_Unlock(d3d_vertex_buffer);
	}
	else
	{
		error(_error_silent, "### WARNING tried to unlock dynamic vertices with index=NONE");
	}
}
