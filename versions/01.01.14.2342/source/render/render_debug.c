/*
RENDER_DEBUG.C

Immediate and cached drawing of debugging geometry and text. What is drawn with
immediate FALSE is kept until the next game tick and drawn every frame until then.
*/

/* ---------- headers */

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "math/real_math.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "structures/structures.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_detail_objects.h"
#include "physics/collisions.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_debug.h"
#include "physics/collision_usage.h"
#include "game/players.h"
#include "game/game_time.h"
#include "objects/objects.h"
#include "objects/damage.h"
#include "units/bipeds.h"
#include "units/vehicles.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/path_obstacle_avoidance.h"
#include "hs/hs_runtime.h"
#include "cache/xbox_texture_cache.h"
#include "cache/xbox_sound_cache.h"
#include "cutscene/recorded_animations.h"
#include "effects/decals.h"
#include "input/input.h"
#include "interface/interface.h"
#include "text/draw_string.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\render\\render_debug.c"

enum
{
	MAXIMUM_RENDER_DEBUG_CACHE_ENTRIES= 512,
	MAXIMUM_RENDER_DEBUG_CACHE_STRING_LENGTH= 1024,
	NUMBER_OF_CIRCLE_POINTS= 16,
	NUMBER_OF_HEMISPHERE_POINTS= NUMBER_OF_CIRCLE_POINTS/2 + 1,
	MAXIMUM_BSP3D_DEPTH= 128
};

enum
{
	_render_debug_circle,
	_render_debug_point,
	_render_debug_line,
	_render_debug_sphere,
	_render_debug_cylinder,
	_render_debug_pill,
	_render_debug_box,
	_render_debug_box_outline,
	_render_debug_string,
	_render_debug_string_at_point
};

/* ---------- macros */

#ifndef DEBUG
#undef render_debug_string
#undef render_debug_string_at_point
#undef render_debug_sphere
#undef render_debug_polygon
#undef render_debug_polygon_edges
#undef render_debug_line
#undef render_debug_point
#undef render_debug_box_outline
#undef render_debug_triangle
#endif

/* ---------- structures */

struct render_debug_cache_entry
{
	short type;
	union
	{
		struct
		{
			real_plane3d plane;
			short projection;
			boolean sign;
			real_point2d center;
			real radius;
			real_argb_color color;
			real offset;
		} circle;
		struct
		{
			real_point3d point;
			real radius;
			real_argb_color color;
		} sphere;
		struct
		{
			real_point3d p0;
			real_point3d p1;
			real_argb_color color;
		} line;
		struct
		{
			real_point3d base;
			real_vector3d height;
			real width;
			real_argb_color color;
		} cylinder;
		struct
		{
			real_rectangle3d bounds;
			real_argb_color color;
		} box;
		struct
		{
			char const *string;
			real_point3d point;
			real_argb_color color;
		} string;
	} u;
};

/* ---------- prototypes */

static char *render_debug_add_cache_string(char const *string);
static void build_circle_points(real_point2d *points, real radius);
static real build_height_matrix(real_vector3d const *height, real_matrix4x3 *matrix, real_point3d const *base);
static void build_pill_points(real_point3d const *base, real_vector3d const *height, real width,
	real_point3d *top, real_point3d *bottom,
	real_point3d *arc0, real_point3d *arc1, real_point3d *arc2, real_point3d *arc3);
static void render_debug_add_cache_entry(short type, ...);
static void render_debug_camera(void);
static void render_debug_player(void);
static void render_debug_structure(void);
static void render_debug_bsp(void);
static void render_debug_input(void);
static void render_debug_structure_decals(void);

/* ---------- globals */

boolean debug_permanent_decals;
boolean debug_input;
boolean debug_bsp;
boolean debug_structure;
boolean debug_player;
boolean debug_camera;

static char cache_strings[MAXIMUM_RENDER_DEBUG_CACHE_STRING_LENGTH];
static struct render_debug_cache_entry cache_entries[MAXIMUM_RENDER_DEBUG_CACHE_ENTRIES];
static short cache_time;
static short cache_entry_count;
static short cache_string_length;
static boolean cache_overflow;
static boolean cache_string_overflow;

/* ---------- public code */

void render_debug_triangle(
	boolean immediate,
	real_point3d const *point0,
	real_point3d const *point1,
	real_point3d const *point2,
	real_argb_color const *color)
{
	match_assert(THIS_FILE, 480, immediate);
	match_assert(THIS_FILE, 481, point0);
	match_assert(THIS_FILE, 482, point1);
	match_assert(THIS_FILE, 483, point2);
	match_assert(THIS_FILE, 484, color);

	rasterizer_debug_triangle(point0, point1, point2, color);
}

void render_debug_quadrilateral(
	boolean immediate,
	real_point3d const *point0,
	real_point3d const *point1,
	real_point3d const *point2,
	real_point3d const *point3,
	real_argb_color const *color)
{
	match_assert(THIS_FILE, 499, immediate);
	match_assert(THIS_FILE, 500, point0);
	match_assert(THIS_FILE, 501, point1);
	match_assert(THIS_FILE, 502, point2);
	match_assert(THIS_FILE, 503, point3);
	match_assert(THIS_FILE, 504, color);

	render_debug_triangle(immediate, point0, point1, point2, color);
	render_debug_triangle(immediate, point0, point2, point3, color);
}

void render_debug_polygon(
	real_point3d const *points,
	short count,
	real_argb_color const *color)
{
	short index;

	match_assert(THIS_FILE, 855, points);
	match_assert(THIS_FILE, 856, color);

	for (index= 1; index<count-1; index++)
	{
		render_debug_triangle(TRUE, points, &points[index], &points[index+1], color);
	}
}

static char *render_debug_add_cache_string(
	char const *string)
{
	char *result= NULL;
	short index;

	for (index= 0; index<cache_string_length; index++)
	{
		if (!csstrcmp(string, &cache_strings[index]))
		{
			result= &cache_strings[index];
			break;
		}
	}

	if (!result)
	{
		if (cache_string_length<MAXIMUM_RENDER_DEBUG_CACHE_STRING_LENGTH-1)
		{
			result= &cache_strings[cache_string_length];
			csstrncpy(result, string, MAXIMUM_RENDER_DEBUG_CACHE_STRING_LENGTH-1-cache_string_length);
			cache_strings[MAXIMUM_RENDER_DEBUG_CACHE_STRING_LENGTH-1]= 0;
			cache_string_length+= csstrlen(string)+1;
			cache_string_length= MIN(cache_string_length, MAXIMUM_RENDER_DEBUG_CACHE_STRING_LENGTH-1);
		}
		else if (!cache_string_overflow)
		{
			error(2, "render debug cache string overflow");
			cache_string_overflow= TRUE;
		}
	}

	return result;
}

static void build_circle_points(
	real_point2d *points,
	real radius)
{
	real sine= (real)sin(2.0f*_pi/NUMBER_OF_CIRCLE_POINTS);
	real cosine= (real)cos(2.0f*_pi/NUMBER_OF_CIRCLE_POINTS);
	short index;

	points[0].x= radius;
	points[0].y= 0.0f;
	for (index= 0; index+1<NUMBER_OF_CIRCLE_POINTS; index++)
	{
		rotate_vector2d((real_vector2d const *)&points[index], sine, cosine, (real_vector2d *)&points[index+1]);
	}
	points[NUMBER_OF_CIRCLE_POINTS]= points[0];
}

static real build_height_matrix(
	real_vector3d const *height,
	real_matrix4x3 *matrix,
	real_point3d const *base)
{
	real magnitude;

	matrix->scale= 1.0f;
	matrix->up= *height;
	perpendicular3d(&matrix->up, &matrix->left);
	magnitude= normalize3d(&matrix->up);
	normalize3d(&matrix->left);
	cross_product3d(&matrix->left, &matrix->up, &matrix->forward);
	matrix->position= *base;

	return magnitude;
}

static void build_pill_points(
	real_point3d const *base,
	real_vector3d const *height,
	real width,
	real_point3d *top,
	real_point3d *bottom,
	real_point3d *arc0,
	real_point3d *arc1,
	real_point3d *arc2,
	real_point3d *arc3)
{
	real_matrix4x3 matrix;
	real_point2d circle[NUMBER_OF_CIRCLE_POINTS+1];
	real magnitude;
	short index;

	magnitude= build_height_matrix(height, &matrix, base);
	build_circle_points(circle, width);

	if (top && bottom)
	{
		for (index= 0; index<NUMBER_OF_CIRCLE_POINTS+1; index++)
		{
			real_point2d const *p= &circle[index];

			set_real_point3d(&top[index], p->x, p->y, magnitude);
			set_real_point3d(&bottom[index], p->x, p->y, 0.0f);
			matrix4x3_transform_point(&matrix, &top[index], &top[index]);
			matrix4x3_transform_point(&matrix, &bottom[index], &bottom[index]);
		}
	}

	if (arc0 && arc1 && arc2 && arc3)
	{
		for (index= 0; index<NUMBER_OF_HEMISPHERE_POINTS; index++)
		{
			real_point2d const *p= &circle[index];
			real_point2d const *q= &circle[index+NUMBER_OF_CIRCLE_POINTS/2];

			set_real_point3d(&arc0[index], 0.0f, p->x, p->y+magnitude);
			set_real_point3d(&arc1[index], 0.0f, q->x, q->y);
			set_real_point3d(&arc2[index], p->x, 0.0f, p->y+magnitude);
			set_real_point3d(&arc3[index], q->x, 0.0f, q->y);
			matrix4x3_transform_point(&matrix, &arc0[index], &arc0[index]);
			matrix4x3_transform_point(&matrix, &arc1[index], &arc1[index]);
			matrix4x3_transform_point(&matrix, &arc2[index], &arc2[index]);
			matrix4x3_transform_point(&matrix, &arc3[index], &arc3[index]);
		}
	}
}

static void render_debug_add_cache_entry(
	short type,
	...)
{
	va_list arguments;

	if (cache_time!=(short)game_time_get())
	{
		cache_time= (short)game_time_get();
		cache_entry_count= 0;
		cache_string_length= 0;
		cache_strings[0]= 0;
	}

	if (cache_entry_count<MAXIMUM_RENDER_DEBUG_CACHE_ENTRIES)
	{
		struct render_debug_cache_entry *entry= &cache_entries[cache_entry_count++];

		entry->type= type;
		va_start(arguments, type);
		switch (type)
		{
		case _render_debug_circle:
			entry->u.circle.plane= *va_arg(arguments, real_plane3d const *);
			entry->u.circle.projection= va_arg(arguments, short);
			entry->u.circle.sign= va_arg(arguments, boolean);
			entry->u.circle.center= *va_arg(arguments, real_point2d const *);
			entry->u.circle.radius= (real)va_arg(arguments, double);
			entry->u.circle.color= *va_arg(arguments, real_argb_color const *);
			entry->u.circle.offset= (real)va_arg(arguments, double);
			break;
		case _render_debug_point:
			entry->u.sphere.point= *va_arg(arguments, real_point3d const *);
			entry->u.sphere.radius= (real)va_arg(arguments, double);
			entry->u.sphere.color= *va_arg(arguments, real_argb_color const *);
			break;
		case _render_debug_line:
			entry->u.line.p0= *va_arg(arguments, real_point3d const *);
			entry->u.line.p1= *va_arg(arguments, real_point3d const *);
			entry->u.line.color= *va_arg(arguments, real_argb_color const *);
			break;
		case _render_debug_sphere:
			entry->u.sphere.point= *va_arg(arguments, real_point3d const *);
			entry->u.sphere.radius= (real)va_arg(arguments, double);
			entry->u.sphere.color= *va_arg(arguments, real_argb_color const *);
			break;
		case _render_debug_cylinder:
			entry->u.cylinder.base= *va_arg(arguments, real_point3d const *);
			entry->u.cylinder.height= *va_arg(arguments, real_vector3d const *);
			entry->u.cylinder.width= (real)va_arg(arguments, double);
			entry->u.cylinder.color= *va_arg(arguments, real_argb_color const *);
			break;
		case _render_debug_pill:
			entry->u.cylinder.base= *va_arg(arguments, real_point3d const *);
			entry->u.cylinder.height= *va_arg(arguments, real_vector3d const *);
			entry->u.cylinder.width= (real)va_arg(arguments, double);
			entry->u.cylinder.color= *va_arg(arguments, real_argb_color const *);
			break;
		case _render_debug_box:
		case _render_debug_box_outline:
			entry->u.box.bounds= *va_arg(arguments, real_rectangle3d const *);
			entry->u.box.color= *va_arg(arguments, real_argb_color const *);
			break;
		case _render_debug_string:
			{
				char *string= render_debug_add_cache_string(va_arg(arguments, char const *));

				if (string)
				{
					entry->u.string.string= string;
				}
				else
				{
					cache_entry_count--;
				}
			}
			break;
		case _render_debug_string_at_point:
			{
				char *string= render_debug_add_cache_string(va_arg(arguments, char const *));

				if (string)
				{
					entry->u.string.string= string;
					entry->u.string.point= *va_arg(arguments, real_point3d const *);
					entry->u.string.color= *va_arg(arguments, real_argb_color const *);
				}
				else
				{
					cache_entry_count--;
				}
			}
			break;
		}
		va_end(arguments);
	}
	else if (!cache_overflow)
	{
		error(2, "render debug cache overflow.");
		cache_overflow= TRUE;
	}
}

void render_debug_point(
	boolean immediate,
	real_point3d const *point,
	real size,
	real_argb_color const *color)
{
	match_assert(THIS_FILE, 327, point);
	match_assert(THIS_FILE, 328, color);

	if (immediate)
	{
		real_point3d points[6];
		real radius= size*0.5f;
		short index;

		set_real_point3d(&points[0], point->x-radius, point->y, point->z);
		set_real_point3d(&points[1], point->x+radius, point->y, point->z);
		set_real_point3d(&points[2], point->x, point->y-radius, point->z);
		set_real_point3d(&points[3], point->x, point->y+radius, point->z);
		set_real_point3d(&points[4], point->x, point->y, point->z-radius);
		set_real_point3d(&points[5], point->x, point->y, point->z+radius);
		for (index= 0; index<3; index++)
		{
			rasterizer_debug_line(&points[2*index], &points[2*index+1], color);
		}
	}
	else
	{
		render_debug_add_cache_entry(_render_debug_point, point, size, color);
	}
}

void render_debug_line(
	boolean immediate,
	real_point3d const *point0,
	real_point3d const *point1,
	real_argb_color const *color)
{
	match_assert(THIS_FILE, 363, point0);
	match_assert(THIS_FILE, 364, point1);
	match_assert(THIS_FILE, 365, color);

	if (immediate)
	{
		rasterizer_debug_line(point0, point1, color);
	}
	else
	{
		render_debug_add_cache_entry(_render_debug_line, point0, point1, color);
	}
}

void render_debug_vector(
	boolean immediate,
	real_point3d const *point,
	real_vector3d const *vector,
	real scale,
	real_argb_color const *color)
{
	real_point3d end;

	match_assert(THIS_FILE, 388, point);
	match_assert(THIS_FILE, 389, vector);
	match_assert(THIS_FILE, 390, color);

	point_from_line3d(point, vector, scale, &end);
	render_debug_line(immediate, point, &end, color);
}

void render_debug_tick(
	boolean immediate,
	real_point3d const *point,
	real_vector3d const *normal,
	real size,
	real_argb_color const *color)
{
	real_point3d point0, point1;

	point_from_line3d(point, normal, size, &point0);
	point_from_line3d(point, normal, -size, &point1);
	render_debug_line(immediate, &point0, &point1, color);
}

void render_debug_line_offset(
	boolean immediate,
	real_point3d const *point0,
	real_point3d const *point1,
	real_argb_color const *color,
	real offset)
{
	real_point3d offset0, offset1;

	point_from_line3d(point0, global_up3d, offset, &offset0);
	point_from_line3d(point1, global_up3d, offset, &offset1);
	render_debug_line(immediate, &offset0, &offset1, color);
}

void render_debug_matrix(
	boolean immediate,
	real_matrix4x3 const *matrix,
	real scale)
{
	render_debug_vector(immediate, &matrix->position, &matrix->forward, scale*matrix->scale, global_real_argb_red);
	render_debug_vector(immediate, &matrix->position, &matrix->left, scale*matrix->scale, global_real_argb_green);
	render_debug_vector(immediate, &matrix->position, &matrix->up, scale*matrix->scale, global_real_argb_blue);
}

void render_debug_sphere(
	boolean immediate,
	real_point3d const *center,
	real radius,
	real_argb_color const *color)
{
	match_assert(THIS_FILE, 518, center);
	match_assert(THIS_FILE, 519, color);

	if (immediate)
	{
		if (render_frustum_sphere_visible(&render.frustum, center, radius))
		{
			real_point2d circle[NUMBER_OF_CIRCLE_POINTS+1];
			short index;

			build_circle_points(circle, radius);
			for (index= 0; index<NUMBER_OF_CIRCLE_POINTS; index++)
			{
				real_point2d const *p0= &circle[index];
				real_point2d const *p1= &circle[index+1];
				real_point3d point0, point1;

				set_real_point3d(&point0, center->x+p0->x, center->y+p0->y, center->z);
				set_real_point3d(&point1, center->x+p1->x, center->y+p1->y, center->z);
				rasterizer_debug_line(&point0, &point1, color);
				set_real_point3d(&point0, center->x+p0->y, center->y, center->z+p0->x);
				set_real_point3d(&point1, center->x+p1->y, center->y, center->z+p1->x);
				rasterizer_debug_line(&point0, &point1, color);
				set_real_point3d(&point0, center->x, center->y+p0->x, center->z+p0->y);
				set_real_point3d(&point1, center->x, center->y+p1->x, center->z+p1->y);
				rasterizer_debug_line(&point0, &point1, color);
			}
		}
	}
	else
	{
		render_debug_add_cache_entry(_render_debug_sphere, center, radius, color);
	}
}

void render_debug_cylinder(
	boolean immediate,
	real_point3d const *base,
	real_vector3d const *height,
	real width,
	real_argb_color const *color)
{
	match_assert(THIS_FILE, 645, base);
	match_assert(THIS_FILE, 646, height);
	match_assert(THIS_FILE, 647, color);

	if (immediate)
	{
		real_point3d bottom[NUMBER_OF_CIRCLE_POINTS+1];
		real_point3d top[NUMBER_OF_CIRCLE_POINTS+1];
		short index;

		build_pill_points(base, height, width, top, bottom, NULL, NULL, NULL, NULL);
		for (index= 0; index<NUMBER_OF_CIRCLE_POINTS; index++)
		{
			rasterizer_debug_line(&bottom[index], &bottom[index+1], color);
			rasterizer_debug_line(&top[index], &top[index+1], color);
		}
		for (index= 0; index<4; index++)
		{
			rasterizer_debug_line(&bottom[4*index], &top[4*index], color);
		}
		for (index= 0; index<2; index++)
		{
			rasterizer_debug_line(&bottom[4*index], &bottom[4*index+NUMBER_OF_CIRCLE_POINTS/2], color);
			rasterizer_debug_line(&top[4*index], &top[4*index+NUMBER_OF_CIRCLE_POINTS/2], color);
		}
	}
	else
	{
		render_debug_add_cache_entry(_render_debug_cylinder, base, height, width, color);
	}
}

void render_debug_pill(
	boolean immediate,
	real_point3d const *base,
	real_vector3d const *height,
	real width,
	real_argb_color const *color)
{
	match_assert(THIS_FILE, 693, base);
	match_assert(THIS_FILE, 694, height);
	match_assert(THIS_FILE, 695, color);

	if (immediate)
	{
		real_point3d bottom[NUMBER_OF_CIRCLE_POINTS+1];
		real_point3d top[NUMBER_OF_CIRCLE_POINTS+1];
		real_point3d arc0[NUMBER_OF_HEMISPHERE_POINTS];
		real_point3d arc1[NUMBER_OF_HEMISPHERE_POINTS];
		real_point3d arc2[NUMBER_OF_HEMISPHERE_POINTS];
		real_point3d arc3[NUMBER_OF_HEMISPHERE_POINTS];
		short index;

		build_pill_points(base, height, width, top, bottom, arc0, arc1, arc2, arc3);
		for (index= 0; index<NUMBER_OF_CIRCLE_POINTS; index++)
		{
			rasterizer_debug_line(&top[index], &top[index+1], color);
			rasterizer_debug_line(&bottom[index], &bottom[index+1], color);
		}
		for (index= 0; index<4; index++)
		{
			rasterizer_debug_line(&top[4*index], &bottom[4*index], color);
		}
		for (index= 0; index<NUMBER_OF_HEMISPHERE_POINTS-1; index++)
		{
			rasterizer_debug_line(&arc0[index], &arc0[index+1], color);
			rasterizer_debug_line(&arc1[index], &arc1[index+1], color);
			rasterizer_debug_line(&arc2[index], &arc2[index+1], color);
			rasterizer_debug_line(&arc3[index], &arc3[index+1], color);
		}
	}
	else
	{
		render_debug_add_cache_entry(_render_debug_pill, base, height, width, color);
	}
}

void render_debug_box(
	boolean immediate,
	real_rectangle3d const *bounds,
	real_argb_color const *color)
{
	match_assert(THIS_FILE, 776, bounds);
	match_assert(THIS_FILE, 777, color);

	if (immediate)
	{
		real_point3d points[8];

		set_real_point3d(&points[0], bounds->x0, bounds->y0, bounds->z0);
		set_real_point3d(&points[1], bounds->x1, bounds->y0, bounds->z0);
		set_real_point3d(&points[2], bounds->x0, bounds->y0, bounds->z1);
		set_real_point3d(&points[3], bounds->x1, bounds->y0, bounds->z1);
		set_real_point3d(&points[4], bounds->x0, bounds->y1, bounds->z1);
		set_real_point3d(&points[5], bounds->x1, bounds->y1, bounds->z1);
		set_real_point3d(&points[6], bounds->x0, bounds->y1, bounds->z0);
		set_real_point3d(&points[7], bounds->x1, bounds->y1, bounds->z0);

		render_debug_quadrilateral(TRUE, &points[0], &points[2], &points[4], &points[6], color);
		render_debug_quadrilateral(TRUE, &points[1], &points[3], &points[5], &points[7], color);
		render_debug_quadrilateral(TRUE, &points[0], &points[1], &points[3], &points[2], color);
		render_debug_quadrilateral(TRUE, &points[4], &points[5], &points[7], &points[6], color);
		render_debug_quadrilateral(TRUE, &points[0], &points[1], &points[7], &points[6], color);
		render_debug_quadrilateral(TRUE, &points[2], &points[3], &points[5], &points[4], color);
	}
	else
	{
		render_debug_add_cache_entry(_render_debug_box, bounds, color);
	}
}

void render_debug_polygon_edges(
	real_point3d const *points,
	short count,
	real_argb_color const *color)
{
	short index;

	match_assert(THIS_FILE, 873, points);
	match_assert(THIS_FILE, 874, color);

	if (count>2)
	{
		render_debug_line(TRUE, &points[count-1], points, color);
		for (index= 1; index<count; index++)
		{
			render_debug_line(TRUE, &points[index-1], &points[index], color);
		}
	}
}

void render_debug_string(
	boolean immediate,
	char const *string)
{
	match_assert(THIS_FILE, 893, string);

	if (immediate)
	{
		interface_set_bitmap_text_draw_mode(1, NONE, 0, 0, 5, 0);
		rasterizer_draw_string(NULL, NULL, NULL, 0, string);
	}
	else
	{
		render_debug_add_cache_entry(_render_debug_string, string);
	}
}

void render_debug_string_at_point(
	boolean immediate,
	real_point3d const *point,
	char const *string,
	real_argb_color const *color)
{
	match_assert(THIS_FILE, 914, point);
	match_assert(THIS_FILE, 915, string);
	match_assert(THIS_FILE, 916, color);

	if (immediate)
	{
		rectangle2d bounds;
		real_point2d screen_point;

		if (render_camera_world_to_screen(&render.camera, &render.frustum, point, &screen_point))
		{
			bounds.x0= (short)(screen_point.x-render.camera.viewport_bounds.x0);
			bounds.y0= (short)(screen_point.y-render.camera.viewport_bounds.y0);
			bounds.y1= bounds.x1= SHORT_MAX;
			interface_set_bitmap_text_draw_mode(1, NONE, 0, 0, 5, 0);
			draw_string_set_color(color);
			rasterizer_draw_string(&bounds, NULL, NULL, 0, string);
		}
	}
	else
	{
		render_debug_add_cache_entry(_render_debug_string_at_point, string, point, color);
	}
}

static void render_debug_camera(
	void)
{
	if (debug_camera)
	{
		char buffer[2048];
		struct location location;
		real_vector3d down;
		struct collision_result collision;

		scenario_location_from_point(&location, &render.camera.position);
		_snprintf(buffer, sizeof(buffer), "point(%01.2f,%01.2f,%01.2f) leaf(#%d [%d]) cluster(#%d [%d])",
			render.camera.position.x, render.camera.position.y, render.camera.position.z,
			location.leaf_index, render.leaf_index,
			location.cluster_index, render.cluster_index);

		scale_vector3d(global_down3d, 1000.0f, &down);
		if (collision_test_vector(0x21, &render.camera.position, &down, NONE, &collision))
		{
			_snprintf(buffer+csstrlen(buffer), sizeof(buffer)-csstrlen(buffer),
				"|nground_point(%01.2f,%01.2f,%01.2f) facing(%01.2f) surface(#%d)",
				collision.point.x, collision.point.y, collision.point.z,
				(real)atan2(render.camera.forward.j, render.camera.forward.i)*57.29578f,
				collision.surface_index);
		}

		{
			real_vector3d forward;
			real_point3d point;
			short material_index;
			short lightmap_index;
			long surface_index;
			real s, t;

			scale_vector3d(&render.camera.forward, 50.0f, &forward);
			if (structure_test_vector(&render.camera.position, &forward, &point,
				&lightmap_index, &material_index, &surface_index, &s, &t))
			{
				struct structure_material *material= TAG_BLOCK_GET_ELEMENT(
					&TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->lightmaps, lightmap_index, struct structure_lightmap)->materials,
					material_index, struct structure_material);

				_snprintf(buffer+csstrlen(buffer), sizeof(buffer)-csstrlen(buffer), "|n%s", material->shader.name);
			}
		}

		interface_set_bitmap_text_draw_mode(1, NONE, 0, 0, 5, 0);
		rasterizer_draw_string(NULL, NULL, NULL, 0, buffer);
	}
}

static void render_debug_player(
	void)
{
	if (debug_player
		&& render.local_player_index!=NONE
		&& local_player_get_player_index(render.local_player_index)!=NONE)
	{
		struct player_datum *player= (struct player_datum *)datum_get(player_data,
			local_player_get_player_index(render.local_player_index));

		if (player->unit_index!=NONE)
		{
			struct biped_datum *biped= (struct biped_datum *)object_try_and_get_and_verify_type(player->unit_index, _object_mask_biped);

			if (biped && biped->biped.elevator_object_index!=NONE)
			{
				render_debug_string(TRUE, "riding an elevator");
			}
			if (biped->object.parent_object_index!=NONE && biped->unit.parent_seat_index!=NONE)
			{
				struct vehicle_datum *vehicle= (struct vehicle_datum *)object_try_and_get_and_verify_type(
					biped->object.parent_object_index, _object_mask_vehicle);
				char buffer[1025];

				sprintf(buffer, "speed %5f|nslide %5f|nturn  %5f%s",
					vehicle->vehicle.speed, vehicle->vehicle.slide, vehicle->vehicle.turn,
					vehicle->vehicle.stuck_mass_point_flags ? "|nstuck!" : "");
				render_debug_string(TRUE, buffer);
			}
		}
	}
}

static void render_debug_structure(
	void)
{
	if (debug_structure)
	{
		struct collision_bsp *bsp= global_collision_bsp_get();
		long edge_index;

		for (edge_index= 0; edge_index<bsp->edges.count; edge_index++)
		{
			struct collision_edge *edge= TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, struct collision_edge);
			struct collision_vertex *vertex0= TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[0], struct collision_vertex);
			struct collision_vertex *vertex1= TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[1], struct collision_vertex);

			render_debug_line(TRUE, &vertex0->point, &vertex1->point, global_real_argb_green);
		}
	}
}

static void render_debug_bsp(
	void)
{
	if (debug_bsp)
	{
		short plane_count= 0;
		long node_index= 0;
		struct bsp3d *bsp= global_bsp3d_get();
		char buffer[2048];
		long planes[MAXIMUM_BSP3D_DEPTH];
		char *cursor= buffer;

		cursor+= sprintf(cursor, " node plane|n");
		while (!(node_index&LONG_MIN))
		{
			struct bsp3d_node *node= TAG_BLOCK_GET_ELEMENT(&bsp->nodes, node_index, struct bsp3d_node);
			real_plane3d *plane= TAG_BLOCK_GET_ELEMENT(&bsp->planes, node->plane_index, real_plane3d);
			boolean front= plane3d_distance_to_point(plane, &render.camera.position)>=0.0f;

			match_assert(THIS_FILE, 1618, plane_count<MAXIMUM_BSP3D_DEPTH);
			planes[plane_count++]= node->plane_index;
			cursor+= sprintf(cursor, "%5d %5d %c|n", node_index, node->plane_index, front ? '+' : '-');
			node_index= node->child_indices[front];
		}

		if (node_index!=NONE)
		{
			sprintf(cursor, " leaf %5d", node_index&LONG_MAX);
		}
		else
		{
			sprintf(cursor, "solid");
		}

		interface_set_bitmap_text_draw_mode(1, NONE, 0, 0, 5, 0);
		rasterizer_draw_string(NULL, NULL, NULL, 0, buffer);

		if (input_key_is_down(0x3e))
		{
			FILE *file= fopen("d:\\debug_bsp.txt", "w");

			if (file)
			{
				short index;

				fprintf(file, "%d\n", plane_count);
				for (index= 0; index<plane_count; index++)
				{
					fprintf(file, "%d\n", planes[index]);
				}
				fclose(file);
			}
		}
	}
}

static void render_debug_input(
	void)
{
	if (debug_input)
	{
		char buffer[512];
		short tab_stops[3];

		tab_stops[0]= 200;
		tab_stops[1]= 400;
		tab_stops[2]= 550;
		draw_string_set_tab_stops(tab_stops, 3);
		input_get_raw_data_string(buffer, sizeof(buffer)-1);
		interface_set_bitmap_text_draw_mode(1, NONE, 0, 0, 5, 0);
		rasterizer_draw_string(NULL, NULL, NULL, 0, buffer);
	}
}

static void render_debug_structure_decals(
	void)
{
	if (debug_permanent_decals)
	{
		struct structure_bsp *bsp= global_structure_bsp_get();
		long decal_index;

		for (decal_index= 0; decal_index<bsp->runtime_decals.count; decal_index++)
		{
			struct structure_runtime_decal *decal= TAG_BLOCK_GET_ELEMENT(&bsp->runtime_decals, decal_index, struct structure_runtime_decal);
			long definition_index= TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->decal_palette,
				decal->palette_index, struct tag_reference)->index;
			struct decal_definition *definition= (struct decal_definition *)tag_get('deca', definition_index);
			long leaf_index= scenario_leaf_index_from_point(&decal->position);
			struct structure_cluster *cluster= TAG_BLOCK_GET_ELEMENT(&bsp->clusters,
				leaf_index==NONE ? NONE :
					TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->leaves,
						scenario_leaf_index_from_point(&decal->position)&LONG_MAX, struct structure_leaf)->cluster_index,
				struct structure_cluster);
			real_euler_angles2d angles;
			real_vector3d vector;
			struct collision_result collision;

			angles.yaw= decal->yaw*(_pi/127.0f);
			angles.pitch= decal->pitch*(_pi/254.0f);
			vector3d_from_euler_angles2d(&vector, &angles);
			if (collision_test_vector(0x61, &decal->position, &vector, NONE, &collision))
			{
				if (cluster->first_runtime_decal_index!=NONE
					&& decal_index-cluster->first_runtime_decal_index<cluster->runtime_decal_count)
				{
					render_debug_sphere(TRUE, &collision.point, 0.1f, global_real_argb_yellow);
				}
				else
				{
					render_debug_sphere(TRUE, &collision.point, 0.1f, global_real_argb_orange);
				}
			}
			else
			{
				render_debug_sphere(TRUE, &decal->position, 0.1f, global_real_argb_red);
			}
			render_debug_string_at_point(FALSE, &decal->position,
				tag_name_strip_path(tag_get_name(definition_index)), global_real_argb_green);
		}
	}
}

void render_debug_point2d(
	boolean immediate,
	real_plane3d const *plane,
	short projection,
	boolean sign,
	real_point2d const *point,
	real size,
	real_argb_color const *color,
	real offset)
{
	real_point3d point3d;

	match_assert(THIS_FILE, 219, plane);
	match_assert(THIS_FILE, 220, point);
	match_assert(THIS_FILE, 221, color);

	project_point2d(point, plane, projection, sign, &point3d);
	point3d.n[projection]+= sign ? offset : -offset;
	render_debug_point(immediate, &point3d, size, color);
}

void render_debug_line2d(
	boolean immediate,
	real_plane3d const *plane,
	short projection,
	boolean sign,
	real_point2d const *p0,
	real_point2d const *p1,
	real_argb_color const *color,
	real offset)
{
	real_point3d point3d0, point3d1;

	match_assert(THIS_FILE, 242, plane);
	match_assert(THIS_FILE, 243, p0);
	match_assert(THIS_FILE, 244, p1);
	match_assert(THIS_FILE, 245, color);

	project_point2d(p0, plane, projection, sign, &point3d0);
	project_point2d(p1, plane, projection, sign, &point3d1);
	point3d0.n[projection]+= sign ? offset : -offset;
	point3d1.n[projection]+= sign ? offset : -offset;
	render_debug_line(immediate, &point3d0, &point3d1, color);
}

void render_debug_vector2d(
	boolean immediate,
	real_plane3d const *plane,
	short projection,
	boolean sign,
	real_point2d const *point,
	real_vector2d const *vector,
	real scale,
	real_argb_color const *color,
	real offset)
{
	real_point2d end;

	match_assert(THIS_FILE, 269, plane);
	match_assert(THIS_FILE, 270, point);
	match_assert(THIS_FILE, 271, vector);
	match_assert(THIS_FILE, 272, color);

	end.x= point->x+vector->i*scale;
	end.y= point->y+vector->j*scale;
	render_debug_line2d(immediate, plane, projection, sign, point, &end, color, offset);
}

void render_debug_circle(
	boolean immediate,
	real_plane3d const *plane,
	short projection,
	boolean sign,
	real_point2d const *center,
	real radius,
	real_argb_color const *color,
	real offset)
{
	match_assert(THIS_FILE, 290, plane);
	match_assert(THIS_FILE, 291, center);
	match_assert(THIS_FILE, 292, color);

	if (immediate)
	{
		real_point2d circle[NUMBER_OF_CIRCLE_POINTS+1];
		short index;

		build_circle_points(circle, radius);
		for (index= 0; index<NUMBER_OF_CIRCLE_POINTS; index++)
		{
			real_point2d const *p0= &circle[index];
			real_point2d const *p1= &circle[index+1];
			real_point2d point0, point1;

			set_real_point2d(&point0, center->x+p0->x, center->y+p0->y);
			set_real_point2d(&point1, center->x+p1->x, center->y+p1->y);
			render_debug_line2d(TRUE, plane, projection, sign, &point0, &point1, color, offset);
		}
	}
	else
	{
		render_debug_add_cache_entry(_render_debug_circle, plane, projection, sign, center, radius, color);
	}
}

void render_debug_vectors(
	boolean immediate,
	real_point3d const *point,
	real_vector3d const *forward,
	real_vector3d const *up,
	real scale)
{
	real_matrix4x3 matrix;

	matrix4x3_from_point_and_vectors(&matrix, point, forward, up);
	render_debug_matrix(immediate, &matrix, scale);
}

void render_debug_quaternion(
	boolean immediate,
	real_point3d const *point,
	real_quaternion const *quaternion,
	real scale)
{
	real_matrix4x3 matrix;

	matrix4x3_from_point_and_quaternion(&matrix, point, quaternion);
	render_debug_matrix(immediate, &matrix, scale);
}

void render_debug_box2d_outline(
	boolean immediate,
	real_rectangle2d const *bounds,
	real_argb_color const *color)
{
	match_assert(THIS_FILE, 745, bounds);
	match_assert(THIS_FILE, 746, color);

	if (immediate)
	{
		real_point3d points[4];

		set_real_point3d(&points[0], bounds->x0, bounds->y0, -1.0f);
		set_real_point3d(&points[1], bounds->x1, bounds->y0, -1.0f);
		set_real_point3d(&points[2], bounds->x1, bounds->y1, -1.0f);
		set_real_point3d(&points[3], bounds->x0, bounds->y1, -1.0f);
		matrix4x3_transform_point(&render.frustum.view_to_world, &points[0], &points[0]);
		matrix4x3_transform_point(&render.frustum.view_to_world, &points[1], &points[1]);
		matrix4x3_transform_point(&render.frustum.view_to_world, &points[2], &points[2]);
		matrix4x3_transform_point(&render.frustum.view_to_world, &points[3], &points[3]);
		render_debug_polygon_edges(points, 4, color);
	}
	else
	{
		match_vassert(THIS_FILE, 765, FALSE, "can't add box2d to debug cache");
	}
}

void render_debug_box_outline(
	boolean immediate,
	real_rectangle3d const *bounds,
	real_argb_color const *color)
{
	match_assert(THIS_FILE, 812, bounds);
	match_assert(THIS_FILE, 813, color);

	if (immediate)
	{
		real_point3d points[8];
		short index;

		set_real_point3d(&points[0], bounds->x0, bounds->y0, bounds->z0);
		set_real_point3d(&points[1], bounds->x1, bounds->y0, bounds->z0);
		set_real_point3d(&points[2], bounds->x1, bounds->y1, bounds->z0);
		set_real_point3d(&points[3], bounds->x0, bounds->y1, bounds->z0);
		set_real_point3d(&points[4], bounds->x0, bounds->y0, bounds->z1);
		set_real_point3d(&points[5], bounds->x1, bounds->y0, bounds->z1);
		set_real_point3d(&points[6], bounds->x1, bounds->y1, bounds->z1);
		set_real_point3d(&points[7], bounds->x0, bounds->y1, bounds->z1);

		render_debug_polygon_edges(&points[0], 4, color);
		render_debug_polygon_edges(&points[4], 4, color);
		for (index= 0; index<4; index++)
		{
			render_debug_line(TRUE, &points[index], &points[index+4], color);
		}
	}
	else
	{
		render_debug_add_cache_entry(_render_debug_box_outline, bounds, color);
	}
}

void render_debug(
	void)
{
	short index;

	ai_debug_render();
	ai_profile_render();
	render_debug_object_damage();
	render_debug_scripting();
	render_debug_trigger_volumes();
	texture_cache_debug_render();
	sound_cache_debug_render();
	render_debug_recording();
	render_debug_detail_objects();
	collision_debug_render();
	collision_log_render();
	render_debug_obstacle_path();
	render_debug_fog_planes();
	render_debug_decals();
	render_debug_camera();
	render_debug_player();
	render_debug_structure();
	render_debug_bsp();
	render_debug_input();
	render_debug_structure_decals();
	players_debug_render();

	for (index= 0; index<cache_entry_count; index++)
	{
		struct render_debug_cache_entry *entry= &cache_entries[index];

		switch (entry->type)
		{
		case _render_debug_circle:
			render_debug_circle(TRUE, &entry->u.circle.plane, entry->u.circle.projection, entry->u.circle.sign,
				&entry->u.circle.center, entry->u.circle.radius, &entry->u.circle.color, entry->u.circle.offset);
			break;
		case _render_debug_point:
			render_debug_point(TRUE, &entry->u.sphere.point, entry->u.sphere.radius, &entry->u.sphere.color);
			break;
		case _render_debug_line:
			render_debug_line(TRUE, &entry->u.line.p0, &entry->u.line.p1, &entry->u.line.color);
			break;
		case _render_debug_sphere:
			render_debug_sphere(TRUE, &entry->u.sphere.point, entry->u.sphere.radius, &entry->u.sphere.color);
			break;
		case _render_debug_cylinder:
			render_debug_cylinder(TRUE, &entry->u.cylinder.base, &entry->u.cylinder.height,
				entry->u.cylinder.width, &entry->u.cylinder.color);
			break;
		case _render_debug_pill:
			render_debug_pill(TRUE, &entry->u.cylinder.base, &entry->u.cylinder.height,
				entry->u.cylinder.width, &entry->u.cylinder.color);
			break;
		case _render_debug_box:
			render_debug_box(TRUE, &entry->u.box.bounds, &entry->u.box.color);
			break;
		case _render_debug_box_outline:
			render_debug_box_outline(TRUE, &entry->u.box.bounds, &entry->u.box.color);
			break;
		case _render_debug_string:
			render_debug_string(TRUE, entry->u.string.string);
			break;
		case _render_debug_string_at_point:
			render_debug_string_at_point(TRUE, &entry->u.string.point, entry->u.string.string, &entry->u.string.color);
			break;
		default:
			match_halt(THIS_FILE, 1269);
		}
	}

	if (cache_time!=(short)game_time_get()-1)
	{
		cache_time= (short)game_time_get();
		cache_entry_count= 0;
		cache_string_length= 0;
		cache_strings[0]= 0;
	}
}
