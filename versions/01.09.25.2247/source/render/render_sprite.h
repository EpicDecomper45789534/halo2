#ifndef __RENDER_SPRITE_H__
#define __RENDER_SPRITE_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math_types.h"

/* ---------- constants */

enum
{
	MAXIMUM_BUILD_SPRITE_GROUPS = 8
};

enum
{
	_build_sprites_screen_space_bit = 0,
	_build_sprites_first_person_bit
};

enum
{
	_build_sprite_mirror_horizontally_bit = 0,
	_build_sprite_mirror_vertically_bit,
	_build_sprite_fade_bit
};

/* ---------- forward declarations */

struct bitmap_data;
struct shader_effect;

/* ---------- types */

struct build_sprite_group
{
	long vertex_buffer_index;
	void *vertices;
	short sprite_count;
	struct bitmap_data *bitmap;
};

struct build_sprite_data
{
	long bitmap_group_index;
	short maximum_sprite_count;
	short screen_space;
	struct shader_effect *shader;
	short sprite_count;
	unsigned long flags;
	real_point3d centroid;
	short group_count;
	struct build_sprite_group groups[MAXIMUM_BUILD_SPRITE_GROUPS];
};

/* ---------- prototypes */

void build_sprite_prepare_for_window(void);
void build_sprites_begin(struct build_sprite_data *data, short maximum_sprite_count, long bitmap_group_index, struct shader_effect *shader, unsigned long flags);
void build_sprites_end(struct build_sprite_data *data);
void build_sprite(struct build_sprite_data *data, short sprite_orientation, short sequence_index, short frame_index,
	real_point3d const *position, real_vector3d const *direction, real rotation, real scale,
	real_argb_color const *color, real fade, unsigned long flags);
void build_sprite_rotational(struct build_sprite_data *data, unsigned long flags, short sequence_index, short frame_index,
	real_point3d const *position, real_vector3d const *direction, real rotation, real scale,
	real_argb_color const *color, real fade);

#endif
