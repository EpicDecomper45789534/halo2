/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "bitmaps/bitmaps_inlines.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_frame_statistics.h"
#include "rasterizer/xbox/rasterizer_xbox_draw_primitives.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\rasterizer_debug.c"

enum
{
	RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES = 8192,

	NUMBER_OF_VERTICES_PER_LINE = 2,
	NUMBER_OF_VERTICES_PER_TRIANGLE = 3
};

/* ---------- types */

struct debug_vertex
{
	real_point3d point;
	pixel32 color;
};

struct debug_primitive
{
	struct debug_vertex vertices[NUMBER_OF_VERTICES_PER_TRIANGLE];
	short vertex_count;
	real sort_distance;
	boolean opaque;
};

struct debug_data
{
	boolean initialized;
	struct debug_primitive *opaque_triangles;
	long opaque_triangle_count;
	struct debug_primitive *opaque_lines;
	long opaque_line_count;
	struct debug_primitive *non_opaque_primitives;
	long non_opaque_primitive_count;
	long primitive_count;
};

/* ---------- globals */

static struct debug_data debug_data;
static boolean debug_overflow_warning_issued;

/* ---------- public code */

long rasterizer_debug_new_primitive(long *primitive_count)
{
	long primitive_index = NONE;

	if (*primitive_count < RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES && debug_data.primitive_count < RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES)
	{
		primitive_index = (*primitive_count)++;
		debug_data.primitive_count++;

		if (rasterizer_debug_options.statistics_mode == 2)
		{
			rasterizer_frame_statistics.debug_primitive_count++;
		}
	}
	else
	{
		if (!debug_overflow_warning_issued)
		{
			error(_error_silent, "### WARNING debug geometry buffer overflow");
			debug_overflow_warning_issued = TRUE;
		}
	}

	return primitive_index;
}

boolean rasterizer_debug_initialize(void)
{
#ifdef DEBUG
	boolean success = TRUE;

	debug_data.opaque_triangles = match_malloc(THIS_FILE, 96, RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES * sizeof(struct debug_primitive));
	debug_data.opaque_lines = match_malloc(THIS_FILE, 97, RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES * sizeof(struct debug_primitive));
	debug_data.non_opaque_primitives = match_malloc(THIS_FILE, 98, RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES * sizeof(struct debug_primitive));

	if (debug_data.opaque_triangles && debug_data.opaque_lines && debug_data.non_opaque_primitives)
	{
		debug_data.initialized = TRUE;
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate debug buffers");
		success = FALSE;
		debug_data.initialized = FALSE;
	}

	return success;
#else
	return TRUE;
#endif
}

void rasterizer_debug_begin(void)
{
#ifdef DEBUG
	debug_data.opaque_triangle_count = 0;
	debug_data.opaque_line_count = 0;
	debug_data.non_opaque_primitive_count = 0;
	debug_data.primitive_count = 0;
#endif
}

void rasterizer_debug_end(void)
{
}

void rasterizer_debug_dispose(void)
{
#ifdef DEBUG
	if (debug_data.initialized)
	{
		match_assert(THIS_FILE, 137, debug_data.opaque_triangles);
		match_assert(THIS_FILE, 138, debug_data.opaque_lines);
		match_assert(THIS_FILE, 139, debug_data.non_opaque_primitives);

		match_free(THIS_FILE, 141, debug_data.opaque_triangles);
		match_free(THIS_FILE, 142, debug_data.opaque_lines);
		match_free(THIS_FILE, 143, debug_data.non_opaque_primitives);

		debug_data.initialized = FALSE;
	}
#endif
}

void rasterizer_debug_test(void)
{
}

static int __cdecl compare_debug_primitives(void const *a, void const *b)
{
	struct debug_primitive const *primitive_a = a;
	struct debug_primitive const *primitive_b = b;
	long result = 0;

	if (!primitive_a->opaque && !primitive_b->opaque)
	{
		if (primitive_a->sort_distance > primitive_b->sort_distance)
		{
			result = 1;
		}
		if (primitive_a->sort_distance < primitive_b->sort_distance)
		{
			result = -1;
		}
	}
	else
	{
		if (primitive_a->opaque)
		{
			result = -primitive_a->vertex_count;
		}
		if (primitive_b->opaque)
		{
			result += primitive_b->vertex_count;
		}
	}

	return result;
}

void rasterizer_debug_draw(void)
{
#ifdef DEBUG
	boolean success = TRUE;

	if (debug_data.initialized && debug_data.primitive_count > 0 && rasterizer_debug_options.draw_debug_geometry)
	{
		long primitive_index;

		match_assert(THIS_FILE, 320, debug_data.opaque_triangles);
		match_assert(THIS_FILE, 321, debug_data.opaque_lines);
		match_assert(THIS_FILE, 322, debug_data.non_opaque_primitives);
		match_assert(THIS_FILE, 323, debug_data.opaque_triangle_count <=RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES);
		match_assert(THIS_FILE, 324, debug_data.opaque_line_count <=RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES);
		match_assert(THIS_FILE, 325, debug_data.non_opaque_primitive_count<=RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES);
		match_assert(THIS_FILE, 326, debug_data.primitive_count <=RASTERIZER_MAXIMUM_DEBUG_PRIMITIVES);

		qsort(debug_data.non_opaque_primitives, debug_data.non_opaque_primitive_count, sizeof(struct debug_primitive), compare_debug_primitives);

		rasterizer_globals.current_lock_operation = 13;

		if (debug_data.opaque_triangle_count > 0)
		{
			long dynamic_vertex_buffer_index = rasterizer_dynamic_vertices_new(_rasterizer_vertex_type_debug, debug_data.opaque_triangle_count * NUMBER_OF_VERTICES_PER_TRIANGLE);

			if (dynamic_vertex_buffer_index != NONE)
			{
				struct debug_vertex *vertices = rasterizer_dynamic_vertices_lock(dynamic_vertex_buffer_index);

				if (vertices)
				{
					long vertex_index = 0;
					long triangle_count = debug_data.opaque_triangle_count;

					for (primitive_index = 0; primitive_index < triangle_count; primitive_index++)
					{
						struct debug_primitive *primitive = &debug_data.opaque_triangles[primitive_index];

						csmemcpy(&vertices[vertex_index], primitive->vertices, primitive->vertex_count * sizeof(struct debug_vertex));
						vertex_index += primitive->vertex_count;
					}

					rasterizer_dynamic_vertices_unlock(dynamic_vertex_buffer_index);
					rasterizer_debug_drawing_begin(TRUE, 0);
					rasterizer_draw_dynamic_vertices(0, triangle_count, dynamic_vertex_buffer_index, NUMBER_OF_VERTICES_PER_TRIANGLE);
					rasterizer_debug_drawing_end();
				}
				else
				{
					error(_error_silent, "### ERROR failed to lock dynamic vertex buffers for debug primitives");
					success = FALSE;
				}

				rasterizer_dynamic_vertices_delete(dynamic_vertex_buffer_index);
			}
			else
			{
				success = FALSE;
			}
		}

		if (success && debug_data.opaque_line_count > 0)
		{
			long dynamic_vertex_buffer_index = rasterizer_dynamic_vertices_new(_rasterizer_vertex_type_debug, debug_data.opaque_line_count * NUMBER_OF_VERTICES_PER_LINE);

			if (dynamic_vertex_buffer_index != NONE)
			{
				struct debug_vertex *vertices = rasterizer_dynamic_vertices_lock(dynamic_vertex_buffer_index);

				if (vertices)
				{
					long vertex_index = 0;
					long line_count = debug_data.opaque_line_count;

					for (primitive_index = 0; primitive_index < line_count; primitive_index++)
					{
						struct debug_primitive *primitive = &debug_data.opaque_lines[primitive_index];

						csmemcpy(&vertices[vertex_index], primitive->vertices, primitive->vertex_count * sizeof(struct debug_vertex));
						vertex_index += primitive->vertex_count;
					}

					rasterizer_dynamic_vertices_unlock(dynamic_vertex_buffer_index);
					rasterizer_debug_drawing_begin(TRUE, 16);
					rasterizer_draw_dynamic_vertices(0, line_count, dynamic_vertex_buffer_index, NUMBER_OF_VERTICES_PER_LINE);
					rasterizer_debug_drawing_end();
				}
				else
				{
					error(_error_silent, "### ERROR failed to lock dynamic vertex buffers for debug primitives");
					success = FALSE;
				}

				rasterizer_dynamic_vertices_delete(dynamic_vertex_buffer_index);
			}
			else
			{
				success = FALSE;
			}
		}

		for (primitive_index = 0; success && primitive_index < debug_data.non_opaque_primitive_count; primitive_index++)
		{
			struct debug_primitive *primitive = &debug_data.non_opaque_primitives[primitive_index];
			long dynamic_vertex_buffer_index = rasterizer_dynamic_vertices_new(_rasterizer_vertex_type_debug, primitive->vertex_count);

			if (dynamic_vertex_buffer_index != NONE)
			{
				struct debug_vertex *vertices = rasterizer_dynamic_vertices_lock(dynamic_vertex_buffer_index);

				if (vertices)
				{
					csmemcpy(vertices, primitive->vertices, primitive->vertex_count * sizeof(struct debug_vertex));
					rasterizer_dynamic_vertices_unlock(dynamic_vertex_buffer_index);
					rasterizer_debug_drawing_begin(FALSE, 0);
					rasterizer_draw_dynamic_vertices(0, 1, dynamic_vertex_buffer_index, primitive->vertex_count);
					rasterizer_debug_drawing_end();
				}
				else
				{
					error(_error_silent, "### ERROR failed to lock dynamic vertex buffers for debug primitives");
					success = FALSE;
				}

				rasterizer_dynamic_vertices_delete(dynamic_vertex_buffer_index);
			}
			else
			{
				success = FALSE;
			}
		}

		rasterizer_globals.current_lock_operation = 0;
	}
#endif
}

void rasterizer_debug_line_shaded(real_point3d const *p0, real_point3d const *p1, real_argb_color const *color0, real_argb_color const *color1)
{
#ifdef DEBUG
	if (debug_data.initialized && rasterizer_debug_options.draw_debug_geometry)
	{
		match_assert(THIS_FILE, 171, p0 && p1 && color0 && color1);
		match_assert(THIS_FILE, 172, debug_data.opaque_triangles);
		match_assert(THIS_FILE, 173, debug_data.opaque_lines);
		match_assert(THIS_FILE, 174, debug_data.non_opaque_primitives);

		if (color0->alpha > 0.0f || color1->alpha > 0.0f)
		{
			boolean opaque = color0->alpha == 1.0f && color1->alpha == 1.0f;
			long primitive_index = rasterizer_debug_new_primitive(opaque ? &debug_data.opaque_line_count : &debug_data.non_opaque_primitive_count);

			if (primitive_index != NONE)
			{
				struct debug_primitive *primitive = opaque ? &debug_data.opaque_lines[primitive_index] : &debug_data.non_opaque_primitives[primitive_index];
				real_vector3d v0;
				real_vector3d v1;

				vector_from_points3d(p0, &global_window_parameters.camera.position, &v0);
				vector_from_points3d(p1, &global_window_parameters.camera.position, &v1);

				primitive->vertex_count = NUMBER_OF_VERTICES_PER_LINE;
				primitive->vertices[0].point = *p0;
				primitive->vertices[1].point = *p1;
				primitive->vertices[0].color = real_argb_color_to_pixel32(color0);
				primitive->vertices[1].color = real_argb_color_to_pixel32(color1);

				primitive->sort_distance = MIN(dot_product3d(&global_window_parameters.camera.forward, &v0), dot_product3d(&global_window_parameters.camera.forward, &v1));
				primitive->opaque = opaque;
			}
		}
	}
#endif
}

void rasterizer_debug_triangle_shaded(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_argb_color const *color0, real_argb_color const *color1, real_argb_color const *color2)
{
#ifdef DEBUG
	if (debug_data.initialized && rasterizer_debug_options.draw_debug_geometry)
	{
		match_assert(THIS_FILE, 229, p0 && p1 && p2 && color0 && color1 && color2);
		match_assert(THIS_FILE, 230, debug_data.opaque_triangles);
		match_assert(THIS_FILE, 231, debug_data.opaque_lines);
		match_assert(THIS_FILE, 232, debug_data.non_opaque_primitives);

		if (color0->alpha > 0.0f || color1->alpha > 0.0f || color2->alpha > 0.0f)
		{
			boolean opaque = color0->alpha == 1.0f && color1->alpha == 1.0f && color2->alpha == 1.0f;
			long primitive_index = rasterizer_debug_new_primitive(opaque ? &debug_data.opaque_triangle_count : &debug_data.non_opaque_primitive_count);

			if (primitive_index != NONE)
			{
				struct debug_primitive *primitive = opaque ? &debug_data.opaque_triangles[primitive_index] : &debug_data.non_opaque_primitives[primitive_index];
				real_vector3d v0;
				real_vector3d v1;
				real_vector3d v2;

				vector_from_points3d(p0, &global_window_parameters.camera.position, &v0);
				vector_from_points3d(p1, &global_window_parameters.camera.position, &v1);
				vector_from_points3d(p2, &global_window_parameters.camera.position, &v2);

				primitive->vertex_count = NUMBER_OF_VERTICES_PER_TRIANGLE;
				primitive->vertices[0].point = *p0;
				primitive->vertices[1].point = *p1;
				primitive->vertices[2].point = *p2;
				primitive->vertices[0].color = real_argb_color_to_pixel32(color0);
				primitive->vertices[1].color = real_argb_color_to_pixel32(color1);
				primitive->vertices[2].color = real_argb_color_to_pixel32(color2);

				primitive->sort_distance = MIN(dot_product3d(&global_window_parameters.camera.forward, &v0), MIN(dot_product3d(&global_window_parameters.camera.forward, &v1), dot_product3d(&global_window_parameters.camera.forward, &v2)));
				primitive->opaque = opaque;
			}
		}
	}
#endif
}

void rasterizer_debug_line(real_point3d const *p0, real_point3d const *p1, real_argb_color const *color)
{
#ifdef DEBUG
	rasterizer_debug_line_shaded(p0, p1, color, color);
#endif
}

void rasterizer_debug_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_argb_color const *color)
{
#ifdef DEBUG
	rasterizer_debug_triangle_shaded(p0, p1, p2, color, color, color);
#endif
}
