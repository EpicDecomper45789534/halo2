/*
TRIANGLE_STRIPS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "render/triangle_strips.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\render\\triangle_strips.c"

enum
{
	_valid_strip_iterator_signature = 's'
};

/* ---------- public code */

void triangle_strip_iterator_new(
	struct triangle_strip_iterator *iterator,
	short *triangle_strip_vertex_indices,
	short strip_count)
{
	match_assert(THIS_FILE, 22, iterator);
	match_assert(THIS_FILE, 23, triangle_strip_vertex_indices);

	iterator->strip_count = strip_count;
	iterator->vertex_count = 0;
	iterator->vertex_indices = triangle_strip_vertex_indices;
	iterator->signature = _valid_strip_iterator_signature;

	return;
}

boolean triangle_strip_iterator_get_triangle(
	struct triangle_strip_iterator *iterator,
	short *vertices)
{
	boolean result = TRUE;

	match_assert(THIS_FILE, 39, iterator);
	match_assert(THIS_FILE, 40, vertices);
	match_assert(THIS_FILE, 41, iterator->signature==_valid_strip_iterator_signature);

	if (iterator->vertex_count)
	{
		if (iterator->odd)
		{
			vertices[0] = iterator->vertex_indices[-1];
			vertices[1] = iterator->vertex_indices[-2];
		}
		else
		{
			vertices[0] = iterator->vertex_indices[-2];
			vertices[1] = iterator->vertex_indices[-1];
		}
		vertices[2] = iterator->vertex_indices[0];
		iterator->vertex_indices++;
		iterator->odd = !iterator->odd;
		iterator->vertex_count--;
	}
	else if (iterator->strip_count)
	{
		iterator->vertex_count = *iterator->vertex_indices++ - 3;
		match_assert(THIS_FILE, 65, iterator->vertex_count>=0);
		iterator->odd = TRUE;
		vertices[0] = *iterator->vertex_indices++;
		vertices[1] = *iterator->vertex_indices++;
		vertices[2] = *iterator->vertex_indices++;
		iterator->strip_count--;
	}
	else
	{
		result = FALSE;
	}

	return result;
}
