#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
#ifndef TAG_BUILD
#include <stdio.h> /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "architect/h2alang/h2alang.h"
#include "bitmaps/bitmap_drawing.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/s3tc/s3tc.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\bitmaps\\bitmap_utilities.cpp"

enum
{
	MAXIMUM_FILTER_SIZE = 10
};

/* How the slope of a height map is measured. */
enum
{
	_height_map_filter_central_difference = 3,
	_height_map_filter_sobel
};

/* Of the headers of Direct3D 9, which are not set up. */
enum
{

	k_d3dx_filter_none = 1
};

static D3DDEVTYPE const k_d3d_device_type_null_reference = (D3DDEVTYPE)4;

/* ---------- prototypes */

extern "C"
{
	HRESULT WINAPI D3DXCreateTexture(IDirect3DDevice9 *device, UINT width, UINT height, UINT mipmap_levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DTexture9 **texture);
	HRESULT WINAPI D3DXLoadSurfaceFromMemory(IDirect3DSurface9 *dest, PALETTEENTRY const *dest_palette, RECT const *dest_rect, void const *source, D3DFORMAT source_format, UINT source_pitch, PALETTEENTRY const *source_palette, RECT const *source_rect, DWORD filter, D3DCOLOR color_key);
}

static long bitmap_mipmap_get_compressed_row_pitch(bitmap_data const *bitmap, short mipmap_index);
bitmap_data *bitmap_2d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components);
bitmap_data *bitmap_3d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components);
static bitmap_data *bitmap_cm_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components);
static void bitmap_2d_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients);
static void bitmap_3d_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients);
static void bitmap_cm_smooth(bitmap_data *bitmap, short filter_size, short const *filter_coefficients);
void bitmap_2d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
static void bitmap_3d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
static void bitmap_cm_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
void bitmap_2d_alpha_bleed(bitmap_data *bitmap, short passes);
static void bitmap_3d_alpha_bleed(bitmap_data *bitmap, short passes);
static void bitmap_cm_alpha_bleed(bitmap_data *bitmap, short passes);
static void bitmap_2d_height_map(bitmap_data *bitmap, bool use_sharp_filter, bool clamp, real bump_height, long usage, bool swap_axes);
static void bitmap_3d_height_map(bitmap_data *bitmap, bool use_sharp_filter, bool clamp, real bump_height, long usage, bool swap_axes);
static void bitmap_cm_height_map(bitmap_data *bitmap, bool use_sharp_filter, bool clamp, real bump_height, long usage, bool swap_axes);
static void bitmap_2d_vector_map(bitmap_data *bitmap);
static void bitmap_3d_vector_map(bitmap_data *bitmap);
static void bitmap_cm_vector_map(bitmap_data *bitmap);
void bitmap_2d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);
void bitmap_3d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);
void bitmap_cm_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);
static void bitmap_2d_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);
void bitmap_3d_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);
void bitmap_cm_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);

/* ---------- globals */

static IDirect3D9 *g_hack_private_d3d = NULL;
static IDirect3DDevice9 *g_hack_private_device = NULL;

/* ---------- code */

void bitmap_fill(bitmap_data *bitmap, unsigned long fill_color)
{
	pixel32 *pixel = (pixel32 *)bitmap_2d_address(bitmap, 0, 0, 0);
	long pixel_count = bitmap_get_pixel_count(bitmap);

	while (pixel_count-- > 0)
	{
		*pixel = fill_color;
		pixel++;
	}
}

void bitmap_fill_level(bitmap_data *bitmap, short mipmap_index, unsigned long fill_color)
{
	pixel32 *pixel = (pixel32 *)bitmap_2d_address(bitmap, 0, 0, mipmap_index);
	long pixel_count = bitmap_mipmap_get_pixel_count(bitmap, mipmap_index);

	while (pixel_count-- > 0)
	{
		*pixel = fill_color;
		pixel++;
	}
}

void bitmap_fill_pixel16_level(bitmap_data *bitmap, short mipmap_index, word fill_color)
{
	word *pixel = (word *)bitmap_2d_address(bitmap, 0, 0, mipmap_index);
	long pixel_count = bitmap_mipmap_get_pixel_count(bitmap, mipmap_index);

	while (pixel_count-- > 0)
	{
		*pixel = fill_color;
		pixel++;
	}
}

void bitmap_alpha_to_rgb(bitmap_data *bitmap)
{
	pixel32 *pixel = (pixel32 *)bitmap_2d_address(bitmap, 0, 0, 0);
	long pixel_count = bitmap_get_pixel_count(bitmap);

	while (pixel_count-- > 0)
	{
		pixel32 alpha = PIXEL32_ALPHA(*pixel);

		*pixel = PIXEL32_FROM_ARGB(alpha, alpha, alpha, alpha);
		pixel++;
	}
}

bitmap_data *bitmap_clone(bitmap_data const *source_bitmap)
{
	bitmap_data *cloned_bitmap = NULL;

	match_assert(THIS_FILE, 168, source_bitmap);
	match_assert(THIS_FILE, 169, source_bitmap->base_address);

	switch (source_bitmap->type)
	{
	case _bitmap_type_2d:
		cloned_bitmap = bitmap_2d_new(
			source_bitmap->width,
			source_bitmap->height,
			source_bitmap->mipmap_count,
			source_bitmap->format,
			0);
		break;
	case _bitmap_type_3d:
		cloned_bitmap = bitmap_3d_new(
			source_bitmap->width,
			source_bitmap->height,
			source_bitmap->depth,
			source_bitmap->mipmap_count,
			source_bitmap->format,
			0);
		break;
	case _bitmap_type_cube_map:
		cloned_bitmap = bitmap_cube_map_new(
			source_bitmap->width,
			source_bitmap->mipmap_count,
			source_bitmap->format,
			0);
		break;
	default:
		match_vassert(THIS_FILE, 199, false, "### ERROR unsupported bitmap type");
		match_unreachable(THIS_FILE, 200);
	}

	if (cloned_bitmap && cloned_bitmap->base_address)
	{
		void const *source_pixels = bitmap_mipmap_address(source_bitmap, 0);
		void *dest_pixels = bitmap_mipmap_address(cloned_bitmap, 0);
		long pixel_data_size = bitmap_get_pixel_data_size(source_bitmap);

		match_assert(THIS_FILE, 210, bitmap_get_pixel_data_size(cloned_bitmap)==pixel_data_size);

		memcpy(dest_pixels, source_pixels, pixel_data_size);
		cloned_bitmap->flags = source_bitmap->flags;
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	return cloned_bitmap;
}

bitmap_data *bitmap_clone_sub_mipmap_chain(bitmap_data const *source_bitmap, long starting_source_level, long dest_level_count)
{
	bitmap_data *cloned_bitmap = NULL;
	short width;
	short height;
	short depth;

	match_assert(THIS_FILE, 235, source_bitmap);
	match_assert(THIS_FILE, 236, source_bitmap->base_address);
	match_assert(THIS_FILE, 237, starting_source_level <= source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 238, (starting_source_level+dest_level_count) <= source_bitmap->mipmap_count);

	switch (source_bitmap->type)
	{
	case _bitmap_type_2d:
		width = bitmap_mipmap_get_width(source_bitmap, (short)starting_source_level);
		height = bitmap_mipmap_get_height(source_bitmap, (short)starting_source_level);
		cloned_bitmap = bitmap_2d_new(width, height, (short)dest_level_count, source_bitmap->format, 0);
		break;
	case _bitmap_type_3d:
		width = bitmap_mipmap_get_width(source_bitmap, (short)starting_source_level);
		height = bitmap_mipmap_get_height(source_bitmap, (short)starting_source_level);
		depth = bitmap_mipmap_get_depth(source_bitmap, (short)starting_source_level);
		cloned_bitmap = bitmap_3d_new(width, height, depth, (short)dest_level_count, source_bitmap->format, 0);
		break;
	case _bitmap_type_cube_map:
		width = bitmap_mipmap_get_width(source_bitmap, (short)starting_source_level);
		cloned_bitmap = bitmap_cube_map_new(width, (short)dest_level_count, source_bitmap->format, 0);
		break;
	default:
		match_vassert(THIS_FILE, 276, false, "### ERROR unsupported bitmap type");
		match_unreachable(THIS_FILE, 277);
	}

	if (cloned_bitmap && cloned_bitmap->base_address)
	{
		void const *source_pixels = bitmap_mipmap_address(source_bitmap, (short)starting_source_level);
		void *dest_pixels = bitmap_mipmap_address(cloned_bitmap, 0);
		long pixel_data_size = bitmap_get_pixel_data_size(cloned_bitmap);

		memcpy(dest_pixels, source_pixels, pixel_data_size);
		cloned_bitmap->flags = source_bitmap->flags;
		SET_BIT(cloned_bitmap->flags, _bitmap_free_on_delete_bit, true);
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	return cloned_bitmap;
}

bitmap_data *bitmap_extract_mipmap(bitmap_data const *source_bitmap, short mipmap_index)
{
	bitmap_data *cloned_bitmap = NULL;

	match_assert(THIS_FILE, 308, source_bitmap);
	match_assert(THIS_FILE, 309, source_bitmap->base_address);

	switch (source_bitmap->type)
	{
	case _bitmap_type_2d:
		cloned_bitmap = bitmap_2d_new(
			bitmap_mipmap_get_width(source_bitmap, mipmap_index),
			bitmap_mipmap_get_height(source_bitmap, mipmap_index),
			0,
			source_bitmap->format,
			0);
		break;
	case _bitmap_type_3d:
		cloned_bitmap = bitmap_3d_new(
			bitmap_mipmap_get_width(source_bitmap, mipmap_index),
			bitmap_mipmap_get_height(source_bitmap, mipmap_index),
			bitmap_mipmap_get_depth(source_bitmap, mipmap_index),
			0,
			source_bitmap->format,
			0);
		break;
	case _bitmap_type_cube_map:
		cloned_bitmap = bitmap_cube_map_new(
			bitmap_mipmap_get_width(source_bitmap, mipmap_index),
			0,
			source_bitmap->format,
			0);
		break;
	default:
		match_vassert(THIS_FILE, 339, false, "### ERROR unsupported bitmap type");
		match_unreachable(THIS_FILE, 340);
	}

	if (cloned_bitmap && cloned_bitmap->base_address)
	{
		void const *source_pixels = bitmap_mipmap_address(source_bitmap, mipmap_index);
		void *dest_pixels = bitmap_mipmap_address(cloned_bitmap, 0);
		long pixel_data_size = bitmap_mipmap_get_pixel_data_size(source_bitmap, mipmap_index);
		long cloned_pixel_data_size = bitmap_mipmap_get_pixel_data_size(cloned_bitmap, 0);

		match_assert(THIS_FILE, 351, cloned_pixel_data_size==pixel_data_size);

		memcpy(dest_pixels, source_pixels, pixel_data_size);
		cloned_bitmap->flags = source_bitmap->flags;
		cloned_bitmap->flags |= FLAG(_bitmap_free_on_delete_bit);
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	return cloned_bitmap;
}

void bitmap_add(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap)
{
	long y;
	long x;

	match_assert(THIS_FILE, 590, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 591, bitmap_verify(destination_bitmap, TRUE));
	match_assert(THIS_FILE, 592, source_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 593, destination_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 594, source_bitmap->width==destination_bitmap->width);
	match_assert(THIS_FILE, 595, source_bitmap->height==destination_bitmap->height);

	for (y = 0; y < source_bitmap->height; y++)
	{
		for (x = 0; x < source_bitmap->width; x++)
		{
			pixel32 source = *(pixel32 *)bitmap_2d_address(source_bitmap, x, y, 0);
			pixel32 destination = *(pixel32 *)bitmap_2d_address(destination_bitmap, x, y, 0);
			pixel32 result = PIXEL32_FROM_ARGB(
				PIN(PIXEL32_ALPHA(source) + PIXEL32_ALPHA(destination), 0, PIXEL32_COMPONENT_MASK),
				PIN(PIXEL32_RED(source) + PIXEL32_RED(destination), 0, PIXEL32_COMPONENT_MASK),
				PIN(PIXEL32_GREEN(source) + PIXEL32_GREEN(destination), 0, PIXEL32_COMPONENT_MASK),
				PIN(PIXEL32_BLUE(source) + PIXEL32_BLUE(destination), 0, PIXEL32_COMPONENT_MASK));

			*(pixel32 *)bitmap_2d_address(destination_bitmap, x, y, 0) = result;
		}
	}
}

void bitmap_convert_signed_components(bitmap_data *bitmap)
{
	pixel32 *pixels = (pixel32 *)bitmap_mipmap_address(bitmap, 0);
	long pixel_count = bitmap_get_pixel_count(bitmap);
	long pixel_index;

	match_assert(THIS_FILE, 628, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 629, bitmap->type==_bitmap_type_2d);

	for (pixel_index = 0; pixel_index < pixel_count; pixel_index++)
	{
		long a = PIXEL32_ALPHA(pixels[pixel_index]);
		long r = PIXEL32_RED(pixels[pixel_index]);
		long g = PIXEL32_GREEN(pixels[pixel_index]);
		long b = PIXEL32_BLUE(pixels[pixel_index]);

		r ^= (r & 0x80) ? 0x7f : 0;
		g ^= (g & 0x80) ? 0x7f : 0;
		b ^= (b & 0x80) ? 0x7f : 0;

		pixels[pixel_index] = PIXEL32_FROM_ARGB(a, r, g, b);
	}
}

bitmap_data *bitmap_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components)
{
	bitmap_data *result = NULL;

	match_assert(THIS_FILE, 660, bitmap_verify(source_bitmap, TRUE));

	if (scale <= 1)
	{
		result = bitmap_clone(source_bitmap);
	}
	else
	{
		switch (source_bitmap->type)
		{
		case _bitmap_type_2d:
			result = bitmap_2d_shrink(source_bitmap, scale, alpha_bias, gamma, ignore_zero_alpha, signed_components);
			break;
		case _bitmap_type_3d:
			result = bitmap_3d_shrink(source_bitmap, scale, alpha_bias, gamma, ignore_zero_alpha, signed_components);
			break;
		case _bitmap_type_cube_map:
			result = bitmap_cm_shrink(source_bitmap, scale, alpha_bias, gamma, ignore_zero_alpha, signed_components);
			break;
		default:
			match_vassert(THIS_FILE, 678, false, "### ERROR unupported bitmap type");
			break;
		}
	}

	return result;
}

bitmap_data *bitmap_2d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components);

bitmap_data *bitmap_3d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components);

static bitmap_data *bitmap_cm_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components)
{
	bitmap_data *destination_bitmap = NULL;

	match_assert(THIS_FILE, 1037, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 1038, source_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1039, scale>1);

	destination_bitmap = bitmap_cube_map_new(source_bitmap->width / MIN(scale, source_bitmap->width), 0, _bitmap_format_a8r8g8b8, 0);

	if (destination_bitmap && destination_bitmap->base_address)
	{
		bitmap_data *face_bitmap = NULL;

		face_bitmap = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, _bitmap_format_a8r8g8b8, 0);

		if (face_bitmap && face_bitmap->base_address)
		{
			for (short face_index = 0; face_index < k_faces_per_cube_count; face_index++)
			{
				bitmap_data *shrunk_bitmap = NULL;

				bitmap_cube_map_face_extract(source_bitmap, 0, face_index, face_bitmap);
				shrunk_bitmap = bitmap_2d_shrink(face_bitmap, scale, alpha_bias, gamma, ignore_zero_alpha, signed_components);

				if (shrunk_bitmap && shrunk_bitmap->base_address)
				{
					bitmap_cube_map_face_insert(shrunk_bitmap, destination_bitmap, 0, face_index);
				}

				bitmap_delete(shrunk_bitmap);
			}
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_silent, c_string_resource(2382).c_str());
#else
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
		}

		bitmap_delete(face_bitmap);
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	return destination_bitmap;
}

void bitmap_sharpen(bitmap_data *bitmap, real sharpen_amount)
{
	static short positive_table[PIXEL32_MAXIMUM_COMPONENT];
	static short negative_table[PIXEL32_MAXIMUM_COMPONENT];

	match_assert(THIS_FILE, 1501, bitmap_verify(bitmap, TRUE));

	if (sharpen_amount > 0.0f)
	{
		short percent = PIN((short)(100.0f*sharpen_amount), 0, 100);
		short normalizer = FLOOR(100 - percent, 1);
		short i;

		for (i = 0; i < PIXEL32_MAXIMUM_COMPONENT; i++)
		{
			positive_table[i] = (100*i)/normalizer;
			negative_table[i] = (percent*i/8)/normalizer;
		}

		switch (bitmap->type)
		{
		case _bitmap_type_2d:
			bitmap_2d_sharpen(bitmap, sharpen_amount, positive_table, negative_table);
			break;
		case _bitmap_type_3d:
			bitmap_3d_sharpen(bitmap, sharpen_amount, positive_table, negative_table);
			break;
		case _bitmap_type_cube_map:
			bitmap_cm_sharpen(bitmap, sharpen_amount, positive_table, negative_table);
			break;
		default:
			match_vassert(THIS_FILE, 1531, false, "### ERROR unsupported bitmap type");
		}
	}
}

void bitmap_2d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);

static void bitmap_3d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table)
{
	match_assert(THIS_FILE, 1630, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1631, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1706, positive_table);
	match_assert(THIS_FILE, 1707, negative_table);

#ifdef TAG_BUILD
	error(_error_silent, c_string_resource(2387).c_str());
#else
	error(_error_silent, "### WARNING tried to sharpen a 3d bitmap");
#endif
}

static void bitmap_cm_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table)
{
	match_assert(THIS_FILE, 1646, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1647, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1726, positive_table);
	match_assert(THIS_FILE, 1727, negative_table);

#ifdef TAG_BUILD
	error(_error_silent, c_string_resource(2388).c_str());
#else
	error(_error_silent, "### WARNING tried to sharpen a cube map");
#endif
}

void bitmap_alpha_bleed(bitmap_data *bitmap, short passes)
{
	match_assert(THIS_FILE, 1660, bitmap_verify(bitmap, TRUE));

	if (passes > 0)
	{
		switch (bitmap->type)
		{
		case _bitmap_type_2d:
			bitmap_2d_alpha_bleed(bitmap, passes);
			break;
		case _bitmap_type_3d:
			bitmap_3d_alpha_bleed(bitmap, passes);
			break;
		case _bitmap_type_cube_map:
			bitmap_cm_alpha_bleed(bitmap, passes);
			break;
		default:
			match_vassert(THIS_FILE, 1674, false, "### ERROR unsupported bitmap type");
		}
	}
}

void bitmap_2d_alpha_bleed(bitmap_data *bitmap, short passes);

static void bitmap_3d_alpha_bleed(bitmap_data *bitmap, short passes)
{
	bitmap_data *slice_bitmap = NULL;

	match_assert(THIS_FILE, 1772, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1773, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1860, passes>0);

	slice_bitmap = bitmap_2d_new(bitmap->width, bitmap->height, 0, bitmap->format, 0);

	if (slice_bitmap && slice_bitmap->base_address)
	{
		short slice_index;

		for (slice_index = 0; slice_index < bitmap->depth; slice_index++)
		{
			bitmap_3d_slice_extract(bitmap, 0, slice_index, slice_bitmap);
			bitmap_2d_alpha_bleed(slice_bitmap, passes);
			bitmap_3d_slice_insert(slice_bitmap, bitmap, 0, slice_index);
		}
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(2382).c_str());
#else
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
#endif
	}

	bitmap_delete(slice_bitmap);
}

static void bitmap_cm_alpha_bleed(bitmap_data *bitmap, short passes)
{
	match_assert(THIS_FILE, 1820, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1821, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1912, passes>0);

#ifdef TAG_BUILD
	error(_error_silent, c_string_resource(2389).c_str());
#else
	error(_error_silent, "### WARNING tried to alpha-bleed a cube map (skipping)");
#endif
}

void bitmap_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color)
{
	match_assert(THIS_FILE, 2435, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 2437, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 2438, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2439, MAX(1, destination_bitmap->width >>destination_mipmap_index)==source_bitmap->width);
	match_assert(THIS_FILE, 2440, MAX(1, destination_bitmap->height>>destination_mipmap_index)==source_bitmap->height);
	match_assert(THIS_FILE, 2441, MAX(1, destination_bitmap->depth >>destination_mipmap_index)==source_bitmap->depth);
	match_assert(THIS_FILE, 2442, TEST_BIT(destination_bitmap->flags, _bitmap_compressed_bit));

	switch (source_bitmap->type)
	{
	case _bitmap_type_2d:
		bitmap_2d_compress_to_mipmap(source_bitmap, destination_bitmap, destination_mipmap_index, transparent_color);
		break;
	case _bitmap_type_3d:
		bitmap_3d_compress_to_mipmap(source_bitmap, destination_bitmap, destination_mipmap_index, transparent_color);
		break;
	case _bitmap_type_cube_map:
		bitmap_cm_compress_to_mipmap(source_bitmap, destination_bitmap, destination_mipmap_index, transparent_color);
		break;
	default:
		match_vassert(THIS_FILE, 2458, false, "### ERROR unsupported bitmap type");
	}

	return;
}

void bitmap_2d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);

/* The name is ours. */

void bitmap_3d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);

void bitmap_cm_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);

void bitmap_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index)
{
	match_assert(THIS_FILE, 2719, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 2720, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2721, MAX(1, source_bitmap->width >>source_mipmap_index)==destination_bitmap->width);
	match_assert(THIS_FILE, 2722, MAX(1, source_bitmap->height>>source_mipmap_index)==destination_bitmap->height);
	match_assert(THIS_FILE, 2723, MAX(1, source_bitmap->depth >>source_mipmap_index)==destination_bitmap->depth);
	match_assert(THIS_FILE, 2724, TEST_BIT(source_bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 2726, bitmap_verify(destination_bitmap, TRUE));

	switch (source_bitmap->type)
	{
	case _bitmap_type_2d:
		bitmap_2d_uncompress_from_mipmap(source_bitmap, destination_bitmap, source_mipmap_index);
		break;
	case _bitmap_type_3d:
		bitmap_3d_uncompress_from_mipmap(source_bitmap, destination_bitmap, source_mipmap_index);
		break;
	case _bitmap_type_cube_map:
		bitmap_cm_uncompress_from_mipmap(source_bitmap, destination_bitmap, source_mipmap_index);
		break;
	default:
		match_vassert(THIS_FILE, 2740, false, "### ERROR unsupported bitmap type");
	}

	return;
}

static void bitmap_2d_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index)
{
	byte *source;
	short y;
	short h;

	match_assert(THIS_FILE, 2751, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 2752, source_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 2753, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2754, MAX(1, source_bitmap->width >>source_mipmap_index)==destination_bitmap->width);
	match_assert(THIS_FILE, 2755, MAX(1, source_bitmap->height>>source_mipmap_index)==destination_bitmap->height);
#ifndef TAG_BUILD
	/* This local is optimized away, but it fixes the order of two register loads after the block. */
	long depth = source_bitmap->depth;
#endif
	match_assert(THIS_FILE, 2756, MAX(1, source_bitmap->depth >>source_mipmap_index)==destination_bitmap->depth);
	match_assert(THIS_FILE, 2757, TEST_BIT(source_bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 2759, bitmap_verify(destination_bitmap, TRUE));
	match_assert(THIS_FILE, 2760, destination_bitmap->type==_bitmap_type_2d);

	source = (byte *)bitmap_mipmap_address(source_bitmap, source_mipmap_index);
	h = bitmap_mipmap_get_height(source_bitmap, source_mipmap_index);

	for (y = 0; y < h; y += k_compressed_block_dimension)
	{
		short x;
		short w = bitmap_mipmap_get_width(source_bitmap, source_mipmap_index);

		for (x = 0; x < w; x += k_compressed_block_dimension)
		{
			HaloS3TC::S3TC_COLOR dst_block[k_compressed_block_pixel_count];
			short dy;
			short color_index = 0;
			short dx;

			switch (source_bitmap->format)
			{
			case _bitmap_format_dxt1:
				HaloS3TC::DecodeBlockRGB((HaloS3TC::S3TCBlockRGB *)source, dst_block);
				source += sizeof(HaloS3TC::S3TCBlockRGB);
				break;
			case _bitmap_format_dxt3:
				HaloS3TC::DecodeBlockAlpha4((HaloS3TC::S3TCBlockAlpha4 *)source, dst_block);
				source += sizeof(HaloS3TC::S3TCBlockAlpha4);
				break;
			case _bitmap_format_dxt5:
				HaloS3TC::DecodeBlockAlpha3((HaloS3TC::S3TCBlockAlpha3 *)source, dst_block);
				source += sizeof(HaloS3TC::S3TCBlockAlpha3);
				break;
			default:
				match_vassert(THIS_FILE, 2789, false, "### ERROR unsupported bitmap format");
			}

			for (dy = 0; dy < k_compressed_block_dimension; dy++)
			{
				for (dx = 0; dx < k_compressed_block_dimension; dx++)
				{
					if (dx + x < destination_bitmap->width && dy + y < destination_bitmap->height)
					{
						pixel32 *destination = (pixel32 *)bitmap_2d_address(destination_bitmap, x + dx, y + dy, 0);

						/* only right when no pixel of the block was left out before */
						*destination = *(pixel32 *)&dst_block[color_index++];
					}
				}
			}
		}
	}

	return;
}

void bitmap_3d_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);

void bitmap_cm_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);
