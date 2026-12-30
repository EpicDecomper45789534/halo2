#ifndef __INTEGER_MATH_H__
#define __INTEGER_MATH_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_adjust_rectangle_center = 0,
	_adjust_rectangle_alert,
	adjust_rectangle_modes_count
};

/* ---------- types */

typedef union point2d
{
	short n[2];
	struct
	{
		short x;
		short y;
	};
} point2d;

typedef union rectangle2d
{
	short n[4];
	struct
	{
		short y0;
		short x0;
		short y1;
		short x1;
	};
} rectangle2d;

typedef union byte_rectangle3d
{
	unsigned char n[6];
	struct
	{
		unsigned char x0;
		unsigned char x1;
		unsigned char y0;
		unsigned char y1;
		unsigned char z0;
		unsigned char z1;
	};
} byte_rectangle3d;

typedef struct short_bounds
{
	short lower;
	short upper;
} short_bounds;

/* ---------- prototypes */

rectangle2d *set_rectangle2d(rectangle2d *rectangle, short x0, short y0, short x1, short y1);
point2d *set_point2d(point2d *point, short x, short y);
point2d *offset_point2d(point2d *point, short dx, short dy);
short rectangle2d_width(rectangle2d const *rectangle);
short rectangle2d_height(rectangle2d const *rectangle);
rectangle2d *scale_rectangle2d(rectangle2d const *bounds, rectangle2d const *source, rectangle2d *destination, short scale);
rectangle2d *inset_rectangle2d(rectangle2d *rectangle, short dx, short dy);
rectangle2d *offset_rectangle2d(rectangle2d *rectangle, short dx, short dy);
rectangle2d *adjust_rectangle2d(rectangle2d const *bounds, rectangle2d const *source, rectangle2d *destination, short mode);
boolean intersect_rectangles2d(rectangle2d const *r1, rectangle2d const *r2, rectangle2d *intersection);
rectangle2d *rectangle2d_hull_from_rectangles2d(rectangle2d const *r1, rectangle2d const *r2, rectangle2d *hull);
boolean point2d_in_rectangle2d(rectangle2d const *rectangle, point2d const *point);
boolean interior_rectangle2d(rectangle2d const *outer, rectangle2d const *inner);
boolean equal_rectangle2d(rectangle2d const *r1, rectangle2d const *r2);
boolean equal_point2d(point2d const *p1, point2d const *p2);
short floor_log2(unsigned long k);
short ceiling_log2(unsigned long k);
long floor_power2(unsigned short x);
long ceiling_power2(unsigned short x);
unsigned long integer_square_root(unsigned long k);
boolean bit_vector_and(short count, unsigned long const *v0, unsigned long const *v1, unsigned long *result);
void bit_vector_or(short count, unsigned long const *v0, unsigned long const *v1, unsigned long *result);
void bit_vector_not(short count, unsigned long const *vector, unsigned long *result);

/* ---------- globals */

extern short direction_delta_x[];
extern short direction_delta_y[];
extern short reversed_directions[];
extern point2d *global_integer_origin2d;

#endif
