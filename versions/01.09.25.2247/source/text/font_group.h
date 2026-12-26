#ifndef __FONT_GROUP_H__
#define __FONT_GROUP_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define FONT_TAG 'font'

enum
{
	NUMBER_OF_FONT_STYLES = 4
};

/* ---------- types */

struct font_character_tables_entry
{
	struct tag_block table;
};

struct font_character
{
	unsigned short character;
	short character_width;
	short bitmap_width;
	short bitmap_height;
	short bitmap_origin_x;
	short bitmap_origin_y;
	short hardware_character_index;
	unsigned short pad;
	long pixels_offset;
};

struct font_header
{
	unsigned long flags;
	short ascending_height;
	short descending_height;
	short leading_height;
	short leading_width;
	long pad[9];
	struct tag_block character_tables;
	struct tag_reference style_fonts[NUMBER_OF_FONT_STYLES];
	struct tag_block characters;
	struct tag_data pixels;
};

/* ---------- prototypes */

struct font_character *font_get_character_by_ascii_code(struct font_header *font, unsigned short character_code);

#endif
