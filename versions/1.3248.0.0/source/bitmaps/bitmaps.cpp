#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmap_palettes.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/half_to_real.h"
#include "bitmaps/s3tc/s3tc.h"
#include "cache/cache_file_dynamic.h"
#include "cache/wdp.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_swizzle.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\bitmaps\\bitmaps.cpp"

/* Pixels of the floating point formats are scaled by this before they are clamped. */
#define FLOATING_POINT_PIXEL_SCALE 100.0f

/* bitmap_2d_new returns NULL (and loses the structure) when the pixels need more than this. The name is ours. */
#define k_maximum_bitmap_2d_pixel_data_size (100 * 1024 * 1024)

/* ---------- macros */

/* What is missing to the next multiple of the size of a compressed block. */
#define BITMAP_BLOCK_PADDING(size) \
	((k_compressed_block_dimension - ((size) & (k_compressed_block_dimension - 1))) & (k_compressed_block_dimension - 1))

/* ---------- prototypes */

static bool bitmap_format_type_valid_width(short format, short type, short width);
static bool bitmap_format_type_valid_height(short format, short type, short height);
bool bitmap_format_type_valid_depth(short format, short type, short depth);
unsigned long bitmap_get_pixel_internal(void const *base_address, long pixels_size, byte *mipmap_address, short x, short y, short mipmap_width, short mipmap_height, short format, word flags);

/* ---------- globals */

/* Not 0 at the lowest of the three render quality levels. The name is ours. */
extern long g_low_quality_bitmaps;

/* ---------- code */

char const *bitmap_type_get_string(short type)
{
	static char const *bitmap_type_string_table[k_bitmap_type_count + 1] =
	{
		"2D",
		"3D",
		"CUBE MAP",
		NULL
	};
	static char const *none_string = "<NONE>";
	char const *result = none_string;

	if (type != NONE)
	{
		match_assert(THIS_FILE, 92, type>=0 && type<k_bitmap_type_count);
		match_assert(THIS_FILE, 93, bitmap_type_string_table[k_bitmap_type_count]==NULL);

		result = bitmap_type_string_table[type];
	}

	return result;
}

char const *bitmap_format_get_string(short format);

short bitmap_format_get_bits_per_pixel(short format);

bool bitmap_format_is_compressed(short format)
{
	bool compressed = false;

	switch (format)
	{
	case _bitmap_format_dxt1:
	case _bitmap_format_dxt3:
	case _bitmap_format_dxt5:
		compressed = true;
		break;
	}

	return compressed;
}

bitmap_data *bitmap_2d_new(short width, short height, short mipmap_count_excluding_highest, short format, word flags);

bitmap_data *bitmap_3d_new(short width, short height, short depth, short mipmap_count_excluding_highest, short format, word flags);

bitmap_data *bitmap_cube_map_new(short width, short mipmap_count_excluding_highest, short format, word flags);

void bitmap_rebuild(bitmap_data *bitmap);

void bitmap_changed(bitmap_data *bitmap);

void bitmap_delete(bitmap_data *bitmap);

void *bitmap_2d_address(bitmap_data const *bitmap, short x, short y, short mipmap_index);

void *bitmap_3d_address(bitmap_data const *bitmap, short x, short y, short z, short mipmap_index);

void *bitmap_cube_map_address(bitmap_data const *bitmap, short x, short y, short face_index, short mipmap_index);

void *bitmap_mipmap_address(bitmap_data const *bitmap, short mipmap_index);

unsigned long bitmap_format_to_a8r8g8b8(short format, void const *mipmap_address, long pixel_index);

unsigned long bitmap_2d_get_pixel(bitmap_data const *bitmap, real_point2d const *point, real lod);

unsigned long bitmap_get_pixel_internal(void const *base_address, long pixels_size, byte *mipmap_address, short x, short y, short mipmap_width, short mipmap_height, short format, word flags);

void bitmap_cube_map_get_vector(bitmap_data const *bitmap, long face_index, long x, long y, real_vector3d *vector)
{
	real sample_x = (real)x / (real)bitmap->width + 0.5f;
	real sample_y = (real)y / (real)bitmap->height + 0.5f;

	sample_x = sample_x * 2.0f - 1.0f;
	sample_y = sample_y * 2.0f - 1.0f;

	switch (face_index)
	{
	case _cube_map_positive_x:
		vector->i = 1.0f;
		vector->k = -sample_x;
		vector->j = sample_y;
		break;
	case _cube_map_negative_x:
		vector->j = -1.0f;
		vector->i = sample_x;
		vector->k = sample_y;
		break;
	case _cube_map_positive_y:
		vector->i = -1.0f;
		vector->k = sample_x;
		vector->j = sample_y;
		break;
	case _cube_map_negative_y:
		vector->j = 1.0f;
		vector->i = sample_x;
		vector->k = -sample_y;
		break;
	case _cube_map_positive_z:
		vector->k = 1.0f;
		vector->i = sample_x;
		vector->j = sample_y;
		break;
	case _cube_map_negative_z:
		vector->k = -1.0f;
		vector->i = -sample_x;
		vector->j = sample_y;
		break;
	default:
		match_unreachable(THIS_FILE, 1114);
	}
}

unsigned long bitmap_cube_map_get_pixel(bitmap_data const *bitmap, real_vector3d const *vector, real lod);

void bitmap_3d_slice_extract(bitmap_data const *source_bitmap, short source_mipmap_index, short source_slice_index, bitmap_data *slice_bitmap);

void bitmap_3d_slice_insert(bitmap_data const *slice_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, short destination_slice_index);

void bitmap_cube_map_face_extract(bitmap_data const *source_bitmap, short source_mipmap_index, short source_face_index, bitmap_data *face_bitmap);

void bitmap_cube_map_face_insert(bitmap_data const *face_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, short destination_face_index);

short bitmap_get_max_mipmap_count(bitmap_data const *bitmap);

long bitmap_get_pixel_count(bitmap_data const *bitmap)
{
	long pixel_count = 0;

	match_assert(THIS_FILE, 1391, bitmap_verify(bitmap, FALSE));

	for (short mipmap_index = 0; mipmap_index <= bitmap->mipmap_count; mipmap_index++)
	{
		pixel_count += bitmap_mipmap_get_pixel_count(bitmap, mipmap_index);
	}

	return pixel_count;
}

long bitmap_get_pixel_data_size(bitmap_data const *bitmap);

short bitmap_mipmap_get_width(bitmap_data const *bitmap, short mipmap_index)
{
	short physical_width;

	match_assert(THIS_FILE, 1444, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1445, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	physical_width = MAX(bitmap->width >> mipmap_index, 1);

	if (TEST_BIT(bitmap->flags, _bitmap_compressed_bit))
	{
		physical_width += BITMAP_BLOCK_PADDING(physical_width);
	}

	return physical_width;
}

short bitmap_mipmap_get_height(bitmap_data const *bitmap, short mipmap_index)
{
	short physical_height;

	match_assert(THIS_FILE, 1463, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1464, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	physical_height = MAX(bitmap->height >> mipmap_index, 1);

	if (TEST_BIT(bitmap->flags, _bitmap_compressed_bit))
	{
		physical_height += BITMAP_BLOCK_PADDING(physical_height);
	}

	return physical_height;
}

short bitmap_mipmap_get_depth(bitmap_data const *bitmap, short mipmap_index)
{
	match_assert(THIS_FILE, 1366, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1367, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	return MAX(bitmap->depth >> mipmap_index, 1);
}

long bitmap_mipmap_get_pixel_count(bitmap_data const *bitmap, short mipmap_index)
{
	long mipmap_pixel_count = 0;
	short width;
	short height;
	short depth;

	match_assert(THIS_FILE, 1492, bitmap_verify(bitmap, FALSE));
	match_assert(THIS_FILE, 1493, mipmap_index>=0 && mipmap_index<=bitmap->mipmap_count);

	width = bitmap_mipmap_get_width(bitmap, mipmap_index);
	height = bitmap_mipmap_get_height(bitmap, mipmap_index);
	depth = bitmap_mipmap_get_depth(bitmap, mipmap_index);
	mipmap_pixel_count = width * height * depth;

	if (bitmap->type == _bitmap_type_cube_map)
	{
		mipmap_pixel_count *= k_faces_per_cube_count;
	}

	return mipmap_pixel_count;
}

long bitmap_mipmap_get_pixel_data_size(bitmap_data const *bitmap, short mipmap_index);

long bitmap_mipmap_get_row_pitch(bitmap_data const *bitmap, short mipmap_index);

long bitmap_size_get_mipmap_pixel_size(short width, short height, short depth, short bitmap_format, short row_byte_alignment, short mipmap_index);

long bitmap_size_get_total_pixel_size(short width, short height, short depth, short bitmap_format, short row_byte_alignment, short mipmap_count);

void bitmap_byte_swap_pixels(bitmap_data *bitmap);

bool bitmap_verify(bitmap_data const *bitmap, bool import)
{
	bool success = true;

	match_assert(THIS_FILE, 1506, bitmap);

	if (bitmap->signature != k_bitmap_signature)
	{
		error(_error_silent, "### ERROR bitmap @%p invalid signature", bitmap);
		success = false;
	}

	if (!VALID_BITS(bitmap->flags, k_bitmap_flag_count))
	{
		error(_error_silent, "### ERROR bitmap @%p invalid flags", bitmap);
		success = false;
	}

	if (!(bitmap->type >= 0 && bitmap->type < k_bitmap_type_count))
	{
		error(_error_silent, "### ERROR bitmap @%p type %d out of range", bitmap, bitmap->type);
		success = false;
	}

	if (!bitmap_format_type_valid_width(bitmap->format, bitmap->type, bitmap->width))
	{
		error(_error_silent, "### ERROR bitmap @%p invalid width %d", bitmap, bitmap->width);
		success = false;
	}

	if (!bitmap_format_type_valid_height(bitmap->format, bitmap->type, bitmap->height))
	{
		error(_error_silent, "### ERROR bitmap @%p invalid height %d", bitmap, bitmap->height);
		success = false;
	}

	if (!bitmap_format_type_valid_depth(bitmap->format, bitmap->type, bitmap->depth))
	{
		error(_error_silent, "### ERROR bitmap @%p invalid height %d", bitmap, bitmap->depth);
		success = false;
	}

	if (bitmap->mipmap_count < 0
		|| bitmap->mipmap_count > floor_log2(MAX(bitmap->width, MAX(bitmap->height, bitmap->depth))))
	{
		error(_error_silent, "### ERROR bitmap @%p invalid mipmap count %d", bitmap, bitmap->mipmap_count);
		success = false;
	}

	if (TEST_BIT(bitmap->flags, _bitmap_linear_bit))
	{
		if (bitmap->mipmap_count != 0 && bitmap->mipmap_count != 1)
		{
			error(_error_silent, "### ERROR linear bitmap @%p (#%dx#%d) should not have mip levels", bitmap, bitmap->width, bitmap->height);
			success = false;
		}

		if (bitmap_format_is_compressed(bitmap->format))
		{
			error(_error_silent, "### ERROR linear bitmap @%p (#%dx#%d) should not be compressed", bitmap, bitmap->width, bitmap->height);
			success = false;
		}
	}

	if (success && import)
	{
		if (bitmap->format != _bitmap_format_a8r8g8b8)
		{
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) should be A8R8G8B8", bitmap, bitmap->width, bitmap->height);
			success = false;
		}

		if (!bitmap->base_address)
		{
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) has no pixels", bitmap, bitmap->width, bitmap->height);
			success = false;
		}

		if (bitmap->mipmap_count != 0)
		{
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) should have mipmap_count == 0", bitmap, bitmap->width, bitmap->height);
			success = false;
		}

		if (TEST_BIT(bitmap->flags, _bitmap_compressed_bit))
		{
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) should not have _bitmap_compressed_bit set", bitmap, bitmap->width, bitmap->height);
			success = false;
		}

		if (TEST_BIT(bitmap->flags, _bitmap_palettized_bit))
		{
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) should not have _bitmap_palettized_bit set", bitmap, bitmap->width, bitmap->height);
			success = false;
		}

		if (TEST_BIT(bitmap->flags, _bitmap_swizzled_bit))
		{
			error(_error_silent, "### ERROR import bitmap @%p (#%dx#%d) should not have _bitmap_swizzled_bit set", bitmap, bitmap->width, bitmap->height);
			success = false;
		}
	}

	return success;
}

e_add_resource_result bitmap_write_to_cache(bitmap_data *bitmap, void *context, void *scratch_space, long scratch_space_size, e_add_resource_result (*write_function)(void *context, void const *data, long size, long *offset));

bool bitmap_write_pixels_to_buffer(bitmap_data *bitmap, long mipmap_index, long buffer_size, void *buffer, long *pixels_size);

static bool bitmap_format_type_valid_width(short format, short type, short width)
{
	return width > 0 && width <= k_maximum_bitmap_width;
}

static bool bitmap_format_type_valid_height(short format, short type, short height)
{
	return height > 0 && height <= k_maximum_bitmap_height;
}

bool bitmap_format_type_valid_depth(short format, short type, short depth)
{
	return depth > 0 && depth <= k_maximum_bitmap_depth && (depth == 1 || type == _bitmap_type_3d);
}

char const *bitmap_cache_usage_get_string(e_bitmap_cache_usage usage)
{
	char const *result = "";
	char const *table[k_bitmap_cache_usage_count] =
	{
		"default",
		"environment",
		"environment_bump",
		"environment_lightmap",
		"scenery",
		"scenery_bump",
		"weapon",
		"weapon_bump",
		"vehicle",
		"vehicle_bump",
		"biped",
		"biped_bump",
		"object",
		"object_bump",
		"effect",
		"hud",
		"ui",
		"sky",
		"first_person",
		"rasterizer"
	};

	if (usage >= 0 && usage < k_bitmap_cache_usage_count)
	{
		result = table[usage];
	}

	return result;
}
