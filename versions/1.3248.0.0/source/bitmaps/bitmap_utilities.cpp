#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include <stdio.h> /* only for the number of its declarations: it decides the registers in some functions */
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

bitmap_data *bitmap_2d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components);
bitmap_data *bitmap_3d_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components);
bitmap_data *bitmap_cm_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components);
void bitmap_2d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
static void bitmap_3d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
static void bitmap_cm_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
void bitmap_2d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);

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

bitmap_data *bitmap_clone(bitmap_data const *source_bitmap);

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

static void bitmap_3d_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table)
{
	match_assert(THIS_FILE, 1630, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1631, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1706, positive_table);
	match_assert(THIS_FILE, 1707, negative_table);

	error(_error_silent, "### WARNING tried to sharpen a 3d bitmap");
}

static void bitmap_cm_sharpen(bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table)
{
	match_assert(THIS_FILE, 1646, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1647, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1726, positive_table);
	match_assert(THIS_FILE, 1727, negative_table);

	error(_error_silent, "### WARNING tried to sharpen a cube map");
}

void bitmap_2d_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);

/* The name is ours. */
