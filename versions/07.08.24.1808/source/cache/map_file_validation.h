#ifndef __MAP_FILE_VALIDATION_H__
#define __MAP_FILE_VALIDATION_H__
#pragma once

/* ---------- types */

/* a piece of a map file; the names of the type and the function are ours */
struct s_file_extent
{
	long offset;
	long size;
};

/* ---------- prototypes */

bool file_extent_contains(s_file_extent const *outer, s_file_extent const *inner);

#endif // __MAP_FILE_VALIDATION_H__
