/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "interface/hud_definitions.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_draw_primitives.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry.h"
#include "text/draw_string.h"

#include <stdio.h>
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_transparent_geometry.c"

enum
{
	RASTERIZER_TRANSPARENT_GEOMETRY_TEXCOORD_STREAM_SIZE = 0x2000,
	RASTERIZER_VISIBILITY_TEST_OVERDRAW_INDEX = 0xfff
};

/* ---------- macros */

#define RASTERIZER_STATIC_BUFFER_USAGE D3DUSAGE_WRITEONLY
#define RASTERIZER_STATIC_BUFFER_POOL D3DPOOL_MANAGED

/* ---------- globals */

static long rasterizer_transparent_geometry_group_count;
static IDirect3DVertexBuffer8 *rasterizer_xbox_transparent_geometry_texcoord_stream;
static boolean rasterizer_transparent_geometry_groups_drawn;
static unsigned long rasterizer_transparent_geometry_overdraw_pixels;

/* ---------- public code */

void rasterizer_transparent_geometry_group_draw__internal(
	struct transparent_geometry_group const *group,
	boolean has_lightmap)
{
	match_assert(THIS_FILE, 109, group);

	if (group->triangle_buffer)
	{
		match_assert(THIS_FILE, 113, !has_lightmap);

		if (group->vertex_buffers)
		{
			rasterizer_draw_static_triangles_static_vertices(group->triangle_buffer, group->first_triangle_index, group->triangle_count, group->vertex_buffers);
		}
		else
		{
			rasterizer_draw_static_triangles_dynamic_vertices(group->triangle_buffer, group->first_triangle_index, group->triangle_count, group->dynamic_vertex_buffer_index);
		}
	}
	else if (group->vertex_buffers)
	{
		if (has_lightmap)
		{
			rasterizer_draw_dynamic_triangles_static_vertices2(group->dynamic_triangle_buffer_index, group->first_triangle_index, group->triangle_count, group->vertex_buffers, group->vertex_buffers + 1);
		}
		else
		{
			rasterizer_draw_dynamic_triangles_static_vertices(group->dynamic_triangle_buffer_index, group->first_triangle_index, group->triangle_count, group->vertex_buffers);
		}
	}
	else
	{
		match_assert(THIS_FILE, 156, !has_lightmap);

		if (group->dynamic_triangle_buffer_index >= 0)
		{
			rasterizer_draw_dynamic_triangles_dynamic_vertices(group->dynamic_triangle_buffer_index, group->first_triangle_index, group->triangle_count, group->dynamic_vertex_buffer_index);
		}
		else
		{
			short vertices_per_primitive = -group->dynamic_triangle_buffer_index;
			short primitive_count;

			if (vertices_per_primitive!=3 && vertices_per_primitive!=4)
			{
				primitive_count = 1;
				match_assert(THIS_FILE, 180, group->triangle_count==vertices_per_primitive-2);
			}
			else
			{
				primitive_count = group->triangle_count / (vertices_per_primitive - 2);
			}

			rasterizer_draw_dynamic_vertices(0, primitive_count, group->dynamic_vertex_buffer_index, vertices_per_primitive);
		}
	}

	return;
}

void rasterizer_transparent_geometry_groups_end(
	void)
{
#ifdef DEBUG
	boolean success = TRUE;

	if (rasterizer_debug_options.unknown_88 && rasterizer_debug_options.transparent_pixel_counter_enabled)
	{
		UINT result = 0xFFFFFFFF;
		ULONGLONG timestamp;
		HRESULT hr;
		DWORD index = RASTERIZER_VISIBILITY_TEST_OVERDRAW_INDEX;

		if (global_window_parameters.window_index==0)
		{
			rasterizer_transparent_geometry_overdraw_pixels = 0;
		}

		RASTERIZER_XBOX_CALL(IDirect3DDevice8_EndVisibilityTest(global_d3d_device, index));

		do
		{
			hr = IDirect3DDevice8_GetVisibilityTestResult(global_d3d_device, index, &result, &timestamp);
		}
		while (hr==D3DERR_TESTINCOMPLETE);

#ifdef DEBUG
		success = success && SUCCEEDED(hr);
		if (!success)
		{
			rasterizer_error(hr, "hr");
		}
#endif

		rasterizer_transparent_geometry_overdraw_pixels += result;

		if (global_window_parameters.window_index==(short)main_get_window_count() - 1)
		{
			long font_index = hud_globals->messaging.single_player_font.index;

			if (font_index!=NONE)
			{
				char string[256];
				rectangle2d bounds = global_window_parameters.camera.window_bounds;

				sprintf(string, "%.02f", (real)rasterizer_transparent_geometry_overdraw_pixels / ((short)(global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0) * (short)(global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0)));

				bounds.x0 = bounds.x1 - 160;
				bounds.y0 = bounds.y1 - 50;
				bounds.x1 -= 50;

				draw_string_set_format(NONE, 1, 0);
				draw_string_set_color(global_real_argb_yellow);
				draw_string_set_font(font_index);
				rasterizer_set_stencil_mode(0);
				rasterizer_draw_string(&bounds, NULL, NULL, 0, string);
			}
		}
	}

	if (!success)
	{
		error(2, "### ERROR rasterizer_transparent_geometry_groups_begin failed");
	}
#endif

	return;
}

boolean rasterizer_transparent_geometry_initialize_aux_buffer(
	void)
{
	boolean success = TRUE;
	byte *vertices = NULL;

	RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateVertexBuffer(global_d3d_device, RASTERIZER_TRANSPARENT_GEOMETRY_TEXCOORD_STREAM_SIZE*(2*sizeof(byte)), RASTERIZER_STATIC_BUFFER_USAGE, 0, RASTERIZER_STATIC_BUFFER_POOL, &rasterizer_xbox_transparent_geometry_texcoord_stream));

	rasterizer_globals.current_lock_operation = 2;
	RASTERIZER_XBOX_CALL(IDirect3DVertexBuffer8_Lock(rasterizer_xbox_transparent_geometry_texcoord_stream, 0, RASTERIZER_TRANSPARENT_GEOMETRY_TEXCOORD_STREAM_SIZE*(2*sizeof(byte)), (unsigned char**)&vertices, 0));
	rasterizer_globals.current_lock_operation = 0;

	if (success && vertices)
	{
		char texcoords[8];
		short quad_index;

		texcoords[0] = 0;
		texcoords[1] = 0;
		texcoords[2] = 0;
		texcoords[3] = -1;
		texcoords[4] = -1;
		texcoords[5] = -1;
		texcoords[6] = -1;
		texcoords[7] = 0;

		for (quad_index = 0; quad_index<RASTERIZER_TRANSPARENT_GEOMETRY_TEXCOORD_STREAM_SIZE/8; quad_index++)
		{
			csmemcpy(vertices, texcoords, sizeof(texcoords));
			vertices += sizeof(texcoords);
		}
	}
	else
	{
		success = FALSE;
		error(2, "### ERROR failed to allocate texcoord stream");
	}

	return success;
}

void rasterizer_transparent_geometry_dispose_aux_buffer(
	void)
{
	if (rasterizer_xbox_transparent_geometry_texcoord_stream)
	{
		IDirect3DVertexBuffer8_Release(rasterizer_xbox_transparent_geometry_texcoord_stream);
		rasterizer_xbox_transparent_geometry_texcoord_stream = NULL;
	}

	return;
}

void rasterizer_transparent_geometry_groups_begin(
	void)
{
	rasterizer_transparent_geometry_group_count = 0;
	rasterizer_transparent_geometry_groups_drawn = FALSE;

#ifdef DEBUG
	if (rasterizer_debug_options.unknown_88 && rasterizer_debug_options.transparent_pixel_counter_enabled &&
		global_window_parameters.window_index!=NONE)
	{
		IDirect3DDevice8_BeginVisibilityTest(global_d3d_device);
	}
#endif

	return;
}
