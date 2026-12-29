#ifndef __BITMAPS_H__
#define __BITMAPS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/integer_math.h"
#include "math/real_math_types.h"

/* ---------- constants */

enum
{
	BITMAP_SIGNATURE = 'bitm'
};

enum
{
	_bitmap_type_2d = 0,
	_bitmap_type_3d,
	_bitmap_type_cube_map,
	NUMBER_OF_BITMAP_TYPES
};

enum
{
	_bitmap_format_a8 = 0,
	_bitmap_format_y8,
	_bitmap_format_ay8,
	_bitmap_format_a8y8,
	_bitmap_format_unused1,
	_bitmap_format_unused2,
	_bitmap_format_r5g6b5,
	_bitmap_format_unused3,
	_bitmap_format_a1r5g5b5,
	_bitmap_format_a4r4g4b4,
	_bitmap_format_x8r8g8b8,
	_bitmap_format_a8r8g8b8,
	_bitmap_format_unused4,
	_bitmap_format_unused5,
	_bitmap_format_dxt1,
	_bitmap_format_dxt3,
	_bitmap_format_dxt5,
	_bitmap_format_p8_bump,
	NUMBER_OF_BITMAP_FORMATS
};

enum
{
	_bitmap_has_power_of_two_dimensions_bit = 0,
	_bitmap_compressed_bit,
	_bitmap_palettized_bit,
	_bitmap_swizzled_bit,
	_bitmap_linear_bit,
	_bitmap_format_v16u16_bit,
	_bitmap_free_on_delete_bit,
	_bitmap_cached_bit,
	k_bitmap_flag_count
};

enum
{
	_bitmap_usage_additive = 0,
	_bitmap_usage_multiplicative,
	_bitmap_usage_detail,
	_bitmap_usage_vector,
	NUMBER_OF_BITMAP_USAGES
};

enum
{
	_cube_map_positive_x = 0,
	_cube_map_negative_x,
	_cube_map_positive_y,
	_cube_map_negative_y,
	_cube_map_positive_z,
	_cube_map_negative_z,
	NUMBER_OF_CUBE_MAP_FACES,
	NUMBER_OF_FACES_PER_CUBE = NUMBER_OF_CUBE_MAP_FACES
};

/* ---------- globals */

extern unsigned long global_vector_palette[256];

/* ---------- types */

struct bitmap_data
{
	unsigned long signature;
	short width;
	short height;
	short depth;
	short type;
	short format;
	unsigned short flags;
	point2d registration_point;
	short mipmap_count;
	short mipmap_pad;
	long pixels_offset;
	long pixels_size;
	long tag_index;
	long cache_block_index;
	void *hardware_format;
	void *base_address;
};

/* ---------- prototypes */

char *bitmap_type_get_string(short type);
char *bitmap_format_get_string(short format);
short bitmap_format_get_bits_per_pixel(short format);
void bitmap_changed(struct bitmap_data *bitmap);
void bitmap_delete(struct bitmap_data *bitmap);
void *bitmap_2d_address(struct bitmap_data const *bitmap, short x, short y, short mipmap_index);
void *bitmap_3d_address(struct bitmap_data const *bitmap, short x, short y, short z, short mipmap_index);
void *bitmap_cube_map_address(struct bitmap_data const *bitmap, short x, short y, short face_index, short mipmap_index);
void *bitmap_mipmap_address(struct bitmap_data const *bitmap, short mipmap_index);
unsigned long bitmap_format_to_a8r8g8b8(short format, void const *mipmap_address, long pixel_index);
void bitmap_byte_swap_pixels(struct bitmap_data *bitmap);
unsigned char palette_find_closest_match(unsigned long const *palette, unsigned long pixel);
boolean bitmap_verify(struct bitmap_data const *bitmap, boolean import);
void bitmap_rebuild(struct bitmap_data *bitmap);
short bitmap_get_max_mipmap_count(struct bitmap_data const *bitmap);
short bitmap_mipmap_get_width(struct bitmap_data const *bitmap, short mipmap_index);
short bitmap_mipmap_get_height(struct bitmap_data const *bitmap, short mipmap_index);
short bitmap_mipmap_get_depth(struct bitmap_data const *bitmap, short mipmap_index);
long bitmap_mipmap_get_pixel_count(struct bitmap_data const *bitmap, short mipmap_index);
long bitmap_mipmap_get_pixel_data_size(struct bitmap_data const *bitmap, short mipmap_index);
long bitmap_mipmap_get_row_pitch(struct bitmap_data const *bitmap, short mipmap_index);
unsigned long bitmap_2d_get_pixel(struct bitmap_data const *bitmap, real_point2d const *point, real lod);
long bitmap_get_pixel_count(struct bitmap_data const *bitmap);
long bitmap_get_pixel_data_size(struct bitmap_data const *bitmap);
struct bitmap_data *bitmap_2d_new(short width, short height, short mipmap_count, short format);
struct bitmap_data *bitmap_3d_new(short width, short height, short depth, short mipmap_count, short format);
struct bitmap_data *bitmap_cube_map_new(short width, short mipmap_count, short format);
void bitmap_3d_slice_extract(struct bitmap_data const *source_bitmap, short source_mipmap_index, short source_slice_index, struct bitmap_data *slice_bitmap);
void bitmap_3d_slice_insert(struct bitmap_data const *slice_bitmap, struct bitmap_data *destination_bitmap, short destination_mipmap_index, short destination_slice_index);
void bitmap_cube_map_face_extract(struct bitmap_data const *source_bitmap, short source_mipmap_index, short source_face_index, struct bitmap_data *face_bitmap);
void bitmap_cube_map_face_insert(struct bitmap_data const *face_bitmap, struct bitmap_data *destination_bitmap, short destination_mipmap_index, short destination_face_index);

#endif
