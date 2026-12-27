#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_vertex_buffers.cpp"

/* ---------- public code */

bool rasterizer_vertex_buffer_valid_range(rasterizer_vertex_buffer const *vertex_buffer, long first_vertex_index, long vertex_count)
{
	bool success= true;
	long actual_offset;
	long default_offset;

	match_assert(THIS_FILE, 290, vertex_buffer->stride>0);
	match_assert(THIS_FILE, 291, vertex_buffer->actual_vertex_offset_bytes%vertex_buffer->stride == 0);
	actual_offset= vertex_buffer->actual_vertex_offset_bytes / vertex_buffer->stride;
	match_assert(THIS_FILE, 293, vertex_buffer->default_vertex_offset_bytes%vertex_buffer->stride == 0);
	default_offset= vertex_buffer->default_vertex_offset_bytes / vertex_buffer->stride;

	success= success && first_vertex_index + default_offset >= actual_offset;
	success= success && first_vertex_index + default_offset < actual_offset + default_offset + vertex_buffer->count;
	success= success && first_vertex_index + default_offset + vertex_count <= actual_offset + default_offset + vertex_buffer->count;

	return success;
}
