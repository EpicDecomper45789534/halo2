#ifndef __TRIANGLE_STRIPS_H__
#define __TRIANGLE_STRIPS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct triangle_strip_iterator
{
	short strip_count;
	short vertex_count;
	short *vertex_indices;
	boolean odd;
	char signature;
};

/* ---------- prototypes */

void triangle_strip_iterator_new(struct triangle_strip_iterator *iterator, short *triangle_strip_vertex_indices, short strip_count);
boolean triangle_strip_iterator_get_triangle(struct triangle_strip_iterator *iterator, short *vertices);

#endif
