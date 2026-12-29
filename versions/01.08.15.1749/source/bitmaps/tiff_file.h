#ifndef __TIFF_FILE_H__
#define __TIFF_FILE_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/integer_math.h"

/* ---------- prototypes */

struct file_reference;
struct bitmap_data;

boolean tiff_get_bounds(struct file_reference *file, long *width, long *height);
char const *tiff_export(struct file_reference *file, struct bitmap_data *bitmap);
char const *tiff_import(struct file_reference *file, struct bitmap_data **bitmap_reference, rectangle2d const *bounds, short format);

#endif
