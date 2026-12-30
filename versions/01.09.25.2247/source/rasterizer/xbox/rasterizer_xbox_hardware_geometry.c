/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_hardware_geometry.c"

#define RASTERIZER_STATIC_BUFFER_USAGE D3DUSAGE_WRITEONLY
#define RASTERIZER_STATIC_BUFFER_POOL D3DPOOL_MANAGED

/* ---------- public code */

boolean rasterizer_vertex_buffer_new(struct vertex_buffer *vertex_buffer, short type, long count, void const *vertices, long buffer_size)
{
	boolean success = TRUE;
	short vertex_size = rasterizer_geometry_get_vertex_size(type);
	IDirect3DVertexBuffer8 *d3d_vertex_buffer;
	byte *data;

	match_assert(THIS_FILE, 24, vertex_buffer);
	match_assert(THIS_FILE, 25, vertex_size*count==buffer_size || !vertices);

	if (!count)
	{
		success = FALSE;
	}

	if (!global_d3d_device)
	{
		success = FALSE;
	}

	if (success)
	{
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateVertexBuffer(global_d3d_device, buffer_size, RASTERIZER_STATIC_BUFFER_USAGE, 0, RASTERIZER_STATIC_BUFFER_POOL, &d3d_vertex_buffer));

		if (!d3d_vertex_buffer)
		{
			success = FALSE;
		}

		if (!success)
		{
			d3d_vertex_buffer = NULL;
		}
	}

	if (vertices)
	{
		if (success)
		{
			rasterizer_globals.current_lock_operation = 2;
			RASTERIZER_XBOX_CALL(IDirect3DVertexBuffer8_Lock(d3d_vertex_buffer, 0, buffer_size, &data, 0));
			rasterizer_globals.current_lock_operation = 0;

			if (!data)
			{
				success = FALSE;
			}

			if (!success)
			{
				data = NULL;
			}
		}

		if (success)
		{
			csmemcpy(data, vertices, buffer_size);
			RASTERIZER_XBOX_CALL(IDirect3DVertexBuffer8_Unlock(d3d_vertex_buffer));
			D3DVertexBuffer_MoveResourceMemory(d3d_vertex_buffer, D3DMEM_VIDEO);

			vertex_buffer->count = count;
			vertex_buffer->offset = 0;
			vertex_buffer->type = type;
			vertex_buffer->base_address = (void *)vertices;
			vertex_buffer->hardware_format = d3d_vertex_buffer;
		}
	}

	if (!success)
	{
		csmemset(vertex_buffer, 0, sizeof(struct vertex_buffer));
		error(_error_silent, "### ERROR failed to create vertex buffer hardware format");
	}

	return success;
}

void rasterizer_vertex_buffer_delete(struct vertex_buffer *vertex_buffer)
{
	if (vertex_buffer && vertex_buffer->hardware_format)
	{
		IDirect3DVertexBuffer8_Release((IDirect3DVertexBuffer8 *)vertex_buffer->hardware_format);
		vertex_buffer->hardware_format = NULL;
	}
}

boolean rasterizer_triangle_buffer_new(struct triangle_buffer *triangle_buffer, short type, long count, void const *triangles)
{
	boolean success = TRUE;
	long buffer_size = 0;
	IDirect3DIndexBuffer8 *d3d_index_buffer;
	byte *data;

	match_assert(THIS_FILE, 115, triangle_buffer);
	match_assert(THIS_FILE, 116, triangles);
	match_assert(THIS_FILE, 117, count>0);

	switch (type)
	{
	case 0:
		buffer_size = count * 6;
		break;
	case 1:
		buffer_size = count * 2 + 4;
		break;
	default:
		match_vassert(THIS_FILE, 128, FALSE, "### ERROR unsupported triangle buffer type");
		break;
	}

	if (!global_d3d_device)
	{
		success = FALSE;
	}

	if (success)
	{
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateIndexBuffer(global_d3d_device, buffer_size, RASTERIZER_STATIC_BUFFER_USAGE, D3DFMT_INDEX16, RASTERIZER_STATIC_BUFFER_POOL, &d3d_index_buffer));

		if (!d3d_index_buffer)
		{
			success = FALSE;
		}

		if (!success)
		{
			d3d_index_buffer = NULL;
		}
	}

	if (success)
	{
		RASTERIZER_XBOX_CALL(IDirect3DIndexBuffer8_Lock(d3d_index_buffer, 0, buffer_size, &data, 0));

		if (!data)
		{
			success = FALSE;
		}

		if (!success)
		{
			data = NULL;
		}
	}

	if (success)
	{
		csmemcpy(data, triangles, buffer_size);
		RASTERIZER_XBOX_CALL(IDirect3DIndexBuffer8_Unlock(d3d_index_buffer));

		triangle_buffer->type = type;
		triangle_buffer->count = count;
		triangle_buffer->base_address = (void *)triangles;
		triangle_buffer->hardware_format = d3d_index_buffer;
	}

	if (!success)
	{
		csmemset(triangle_buffer, 0, sizeof(struct triangle_buffer));
		error(_error_silent, "### ERROR failed to create triangle buffer hardware format");
	}

	return success;
}

void rasterizer_triangle_buffer_delete(struct triangle_buffer *triangle_buffer)
{
	if (triangle_buffer && triangle_buffer->hardware_format)
	{
		IDirect3DIndexBuffer8_Release((IDirect3DIndexBuffer8 *)triangle_buffer->hardware_format);
		triangle_buffer->hardware_format = NULL;
	}
}
