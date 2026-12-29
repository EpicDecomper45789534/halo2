#ifndef __TEXTURE_PAGE_H__
#define __TEXTURE_PAGE_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct data_array;

struct texture_page_texture
{
	short identifier;
	boolean permanent;
	short x0;
	short y0;
	short width;
	short height;
};

struct texture_page
{
	boolean contains_unsorted_textures;
	unsigned long flags;
	short width;
	short height;
	short spacing;
	long data_pixels_used;
	long padded_pixels_used;
	struct data_array *textures;
};

/* ---------- prototypes */

struct texture_page *texture_page_new(unsigned long flags, short page_width, short page_height, short spacing);
void texture_page_delete(struct texture_page *texture_page);
void texture_page_textures_begin(struct texture_page *texture_page);
long texture_page_texture_new(struct texture_page *texture_page, short width, short height, boolean immediate);
void texture_page_texture_delete(struct texture_page *texture_page, long texture_index);
void texture_page_textures_cancel(struct texture_page *texture_page);
boolean texture_page_textures_end(struct texture_page *texture_page);
struct texture_page_texture *texture_page_texture_get(struct texture_page *texture_page, long texture_index);
boolean texture_page_resize(struct texture_page *texture_page, short width, short height);
real texture_page_fraction_used(struct texture_page const *texture_page, boolean padded);

#endif
