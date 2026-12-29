/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "bitmaps/bitmaps.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_swizzle.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\rasterizer_swizzle.c"

/* ---------- prototypes */

static void compute_swizzle_masks(short width, short height, short depth);

/* ---------- globals */

static unsigned long ax;
static unsigned long ay;
static unsigned long az;

/* ---------- public code */

void bitmap_swizzle_vector2d(short dim_x, short dim_y, short x, short y, long *const result)
{
	static unsigned short const swizzle_table[64] =
	{
		0x0000, 0x0001, 0x0004, 0x0005, 0x0010, 0x0011, 0x0014, 0x0015,
		0x0040, 0x0041, 0x0044, 0x0045, 0x0050, 0x0051, 0x0054, 0x0055,
		0x0100, 0x0101, 0x0104, 0x0105, 0x0110, 0x0111, 0x0114, 0x0115,
		0x0140, 0x0141, 0x0144, 0x0145, 0x0150, 0x0151, 0x0154, 0x0155,
		0x0400, 0x0401, 0x0404, 0x0405, 0x0410, 0x0411, 0x0414, 0x0415,
		0x0440, 0x0441, 0x0444, 0x0445, 0x0450, 0x0451, 0x0454, 0x0455,
		0x0500, 0x0501, 0x0504, 0x0505, 0x0510, 0x0511, 0x0514, 0x0515,
		0x0540, 0x0541, 0x0544, 0x0545, 0x0550, 0x0551, 0x0554, 0x0555
	};
	short x_log = floor_log2(dim_x);
	short y_log = floor_log2(dim_y);
	short min_log = MIN(x_log, y_log);
	short mask = (1 << min_log) - 1;
	long result_x;
	long result_y;

	if (mask <= 63)
	{
		result_x = swizzle_table[x & mask];
		result_y = swizzle_table[y & mask] << 1;
	}
	else
	{
		long upper_mask = mask >> 6;

		match_assert(THIS_FILE, 86, upper_mask<=63);
		result_x = swizzle_table[x & 63] | (swizzle_table[(x >> 6) & upper_mask] << 12);
		result_y = (swizzle_table[y & 63] | (swizzle_table[(y >> 6) & upper_mask] << 12)) << 1;
	}

	if (x_log > min_log)
	{
		result_x |= (x >> min_log) << (min_log * 2);
	}
	else if (y_log > min_log)
	{
		result_y |= (y >> min_log) << (min_log * 2);
	}

	result[0] = result_x;
	result[1] = result_y;
}

void bitmap_swizzle_vector3d(short dim_x, short dim_y, short dim_z, short x, short y, short z, long *const result)
{
	long result_x = 0;
	long result_y = 0;
	long result_z = 0;
	short previous_bit;
	short current_bit = 0;
	short i = 1;

	do
	{
		previous_bit = current_bit;
		if (i < dim_x)
		{
			result_x |= (x & 1) << current_bit;
			x >>= 1;
			current_bit++;
		}

		if (i < dim_y)
		{
			result_y |= (y & 1) << current_bit;
			y >>= 1;
			current_bit++;
		}

		if (i < dim_z)
		{
			result_z |= (z & 1) << current_bit;
			z >>= 1;
			current_bit++;
		}
		i <<= 1;
	}
	while (previous_bit != current_bit);

	result[0] = result_x;
	result[1] = result_y;
	result[2] = result_z;
}

void rasterizer_xbox_bitmap_swizzle2d_byte(void *dst, void const *src, short width, short height)
{
	long offset = 0;
	unsigned long sx = 0;
	unsigned long sy = 0;
	short x;
	short y;

	match_assert(THIS_FILE, 147, dst);
	match_assert(THIS_FILE, 148, src);

	compute_swizzle_masks(width, height, 1);

	for (y = 0; y < height; y++)
	{
		for (x = 0; x < width; x++)
		{
			((byte *)dst)[sx | sy] = ((byte const *)src)[offset];
			offset++;
			sx = (sx - ax) & ax;
		}
		sy = (sy - ay) & ay;
	}
}

void rasterizer_xbox_bitmap_swizzle2d_word(void *dst, void const *src, short width, short height)
{
	long offset = 0;
	unsigned long sx = 0;
	unsigned long sy = 0;
	short x;
	short y;

	match_assert(THIS_FILE, 176, dst);
	match_assert(THIS_FILE, 177, src);

	compute_swizzle_masks(width, height, 1);

	for (y = 0; y < height; y++)
	{
		for (x = 0; x < width; x++)
		{
			((unsigned short *)dst)[sx | sy] = ((unsigned short const *)src)[offset];
			offset++;
			sx = (sx - ax) & ax;
		}
		sy = (sy - ay) & ay;
	}
}

void rasterizer_xbox_bitmap_swizzle2d_long(void *dst, void const *src, short width, short height)
{
	long offset = 0;
	unsigned long sx = 0;
	unsigned long sy = 0;
	short x;
	short y;

	match_assert(THIS_FILE, 205, dst);
	match_assert(THIS_FILE, 206, src);

	compute_swizzle_masks(width, height, 1);

	for (y = 0; y < height; y++)
	{
		for (x = 0; x < width; x++)
		{
			((unsigned long *)dst)[sx | sy] = ((unsigned long const *)src)[offset];
			offset++;
			sx = (sx - ax) & ax;
		}
		sy = (sy - ay) & ay;
	}
}

void rasterizer_xbox_bitmap_swizzle3d_byte(void *dst, void const *src, short width, short height, short depth)
{
	long offset = 0;
	unsigned long sx = 0;
	unsigned long sy = 0;
	unsigned long sz = 0;
	short x;
	short y;
	short z;

	match_assert(THIS_FILE, 235, dst);
	match_assert(THIS_FILE, 236, src);

	compute_swizzle_masks(width, height, depth);

	for (z = 0; z < depth; z++)
	{
		for (y = 0; y < height; y++)
		{
			for (x = 0; x < width; x++)
			{
				((byte *)dst)[sx | sy | sz] = ((byte const *)src)[offset];
				offset++;
				sx = (sx - ax) & ax;
			}
			sy = (sy - ay) & ay;
		}
		sz = (sz - az) & az;
	}
}

void rasterizer_xbox_bitmap_swizzle3d_word(void *dst, void const *src, short width, short height, short depth)
{
	long offset = 0;
	unsigned long sx = 0;
	unsigned long sy = 0;
	unsigned long sz = 0;
	short x;
	short y;
	short z;

	match_assert(THIS_FILE, 270, dst);
	match_assert(THIS_FILE, 271, src);

	compute_swizzle_masks(width, height, depth);

	for (z = 0; z < depth; z++)
	{
		for (y = 0; y < height; y++)
		{
			for (x = 0; x < width; x++)
			{
				((unsigned short *)dst)[sx | sy | sz] = ((unsigned short const *)src)[offset];
				offset++;
				sx = (sx - ax) & ax;
			}
			sy = (sy - ay) & ay;
		}
		sz = (sz - az) & az;
	}
}

void rasterizer_xbox_bitmap_swizzle3d_long(void *dst, void const *src, short width, short height, short depth)
{
	long offset = 0;
	unsigned long sx = 0;
	unsigned long sy = 0;
	unsigned long sz = 0;
	short x;
	short y;
	short z;

	match_assert(THIS_FILE, 305, dst);
	match_assert(THIS_FILE, 306, src);

	compute_swizzle_masks(width, height, depth);

	for (z = 0; z < depth; z++)
	{
		for (y = 0; y < height; y++)
		{
			for (x = 0; x < width; x++)
			{
				((unsigned long *)dst)[sx | sy | sz] = ((unsigned long const *)src)[offset];
				offset++;
				sx = (sx - ax) & ax;
			}
			sy = (sy - ay) & ay;
		}
		sz = (sz - az) & az;
	}
}

void rasterizer_xbox_bitmap_swizzle(struct bitmap_data *bitmap)
{
	short mipmap_index;

	match_assert(THIS_FILE, 334, bitmap);
	match_assert(THIS_FILE, 335, bitmap->base_address);

	if (!TEST_FLAG(bitmap->flags, _bitmap_compressed_bit) && !TEST_FLAG(bitmap->flags, _bitmap_linear_bit))
	{
		match_assert(THIS_FILE, 345, TEST_FLAG(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit));

		for (mipmap_index = 0; mipmap_index <= bitmap->mipmap_count; mipmap_index++)
		{
			long size = bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index);
			void *source_pixels = bitmap_mipmap_address(bitmap, mipmap_index);
			void *temporary_buffer = match_malloc(THIS_FILE, 351, size);
			short width = bitmap_mipmap_get_width(bitmap, mipmap_index);
			short height = bitmap_mipmap_get_height(bitmap, mipmap_index);
			short depth = bitmap_mipmap_get_depth(bitmap, mipmap_index);

			if (temporary_buffer)
			{
				short bytes_per_pixel = bitmap_format_get_bits_per_pixel(bitmap->format) / 8;

				compute_swizzle_masks(width, height, depth);
				switch (bitmap->type)
				{
				case _bitmap_type_2d:
					switch (bytes_per_pixel)
					{
					case 1:
						rasterizer_xbox_bitmap_swizzle2d_byte(temporary_buffer, source_pixels, width, height);
						break;
					case 2:
						rasterizer_xbox_bitmap_swizzle2d_word(temporary_buffer, source_pixels, width, height);
						break;
					case 4:
						rasterizer_xbox_bitmap_swizzle2d_long(temporary_buffer, source_pixels, width, height);
						break;
					default:
						match_vassert(THIS_FILE, 379, FALSE, "### ERROR unsupported bitmap format (bytes per pixel)");
						break;
					}
					break;
				case _bitmap_type_3d:
					switch (bytes_per_pixel)
					{
					case 1:
						rasterizer_xbox_bitmap_swizzle3d_byte(temporary_buffer, source_pixels, width, height, depth);
						break;
					case 2:
						rasterizer_xbox_bitmap_swizzle3d_word(temporary_buffer, source_pixels, width, height, depth);
						break;
					case 4:
						rasterizer_xbox_bitmap_swizzle3d_long(temporary_buffer, source_pixels, width, height, depth);
						break;
					default:
						match_vassert(THIS_FILE, 399, FALSE, "### ERROR unsupported bitmap format (bytes per pixel)");
						break;
					}
					break;
				case _bitmap_type_cube_map:
				{
					char *face_source = source_pixels;
					char *face_buffer = temporary_buffer;
					short face_index;

					for (face_index = 0; face_index < NUMBER_OF_CUBE_MAP_FACES; face_index++)
					{
						switch (bytes_per_pixel)
						{
						case 1:
							rasterizer_xbox_bitmap_swizzle2d_byte(face_buffer, face_source, width, height);
							break;
						case 2:
							rasterizer_xbox_bitmap_swizzle2d_word(face_buffer, face_source, width, height);
							break;
						case 4:
							rasterizer_xbox_bitmap_swizzle2d_long(face_buffer, face_source, width, height);
							break;
						default:
							match_vassert(THIS_FILE, 425, FALSE, "### ERROR unsupported bitmap format (bytes per pixel)");
							break;
						}
						face_buffer += size / NUMBER_OF_CUBE_MAP_FACES;
						face_source += size / NUMBER_OF_CUBE_MAP_FACES;
					}
					break;
				}
				default:
					match_vassert(THIS_FILE, 436, FALSE, "### ERROR unsupported bitmap type");
					break;
				}

				csmemcpy(source_pixels, temporary_buffer, size);
				match_free(THIS_FILE, 440, temporary_buffer);
				SET_FLAG(bitmap->flags, _bitmap_swizzled_bit, TRUE);
			}
			else
			{
				error(_error_silent, "### ERROR failed to allocate temporary buffer for swizzling");
			}
		}
	}
}

short rasterizer_xbox_bitmap_get_max_mipmap_count(struct bitmap_data const *bitmap)
{
	short max_mipmap_count = 0;

	match_assert(THIS_FILE, 459, bitmap_verify(bitmap, FALSE));

	if (TEST_FLAG(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit) && !TEST_FLAG(bitmap->flags, _bitmap_linear_bit))
	{
		if (TEST_FLAG(bitmap->flags, _bitmap_compressed_bit))
		{
			max_mipmap_count = MIN(bitmap->mipmap_count, floor_log2(MAX(bitmap->width / 4, MAX(bitmap->height / 4, bitmap->depth))));
		}
		else
		{
			max_mipmap_count = MIN(bitmap->mipmap_count, floor_log2(MAX(bitmap->width, MAX(bitmap->height, bitmap->depth))));
		}
	}

	return max_mipmap_count;
}

long rasterizer_xbox_bitmap_get_pixel_data_size(struct bitmap_data const *bitmap)
{
	long size = 0;
	short max_mipmap_count = rasterizer_xbox_bitmap_get_max_mipmap_count(bitmap);
	short mipmap_index;

	for (mipmap_index = 0; mipmap_index <= max_mipmap_count; mipmap_index++)
	{
		long mipmap_size = bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index);

		if (TEST_FLAG(bitmap->flags, _bitmap_linear_bit))
		{
			long row_pitch;
			long row_padding;

			match_assert(THIS_FILE, 506, mipmap_index==0);
			match_assert(THIS_FILE, 507, !TEST_FLAG(bitmap->flags, _bitmap_compressed_bit));

			row_pitch = bitmap_mipmap_get_row_pitch(bitmap, mipmap_index);
			row_padding = (D3DTEXTURE_PITCH_ALIGNMENT - row_pitch) & (D3DTEXTURE_PITCH_ALIGNMENT - 1);
			mipmap_size += bitmap_mipmap_get_height(bitmap, mipmap_index) * row_padding;
		}

		if (bitmap->type == _bitmap_type_cube_map)
		{
			mipmap_size /= NUMBER_OF_CUBE_MAP_FACES;
		}

		size += mipmap_size;
	}

	size += (D3DTEXTURE_ALIGNMENT - size) & (D3DTEXTURE_ALIGNMENT - 1);
	if (bitmap->type == _bitmap_type_cube_map)
	{
		size *= NUMBER_OF_CUBE_MAP_FACES;
	}

	return size;
}

boolean rasterizer_xbox_bitmap_rebuild_hardware_format(struct bitmap_data *bitmap)
{
	static short const face_mapping_inverse_table[NUMBER_OF_CUBE_MAP_FACES] = { 0, 2, 1, 3, 4, 5 };
	long size = rasterizer_xbox_bitmap_get_pixel_data_size(bitmap);
	long offset = 0;
	short face_count = bitmap->type == _bitmap_type_cube_map ? NUMBER_OF_CUBE_MAP_FACES : 1;
	char *buffer;
	boolean success = TRUE;
	short face_index;

	match_assert(THIS_FILE, 549, bitmap->base_address);

	buffer = match_malloc(THIS_FILE, 552, size);
	if (buffer)
	{
		rasterizer_xbox_bitmap_swizzle(bitmap);

		for (face_index = 0; face_index < face_count; face_index++)
		{
			short max_mipmap_count = rasterizer_xbox_bitmap_get_max_mipmap_count(bitmap);
			short mipmap_index;

			for (mipmap_index = 0; mipmap_index <= max_mipmap_count; mipmap_index++)
			{
				char *mipmap_address = bitmap_mipmap_address(bitmap, mipmap_index);
				long mipmap_size = bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index);
				short adjusted_face_index = face_mapping_inverse_table[face_index];

				if (bitmap->type == _bitmap_type_cube_map)
				{
					mipmap_size /= NUMBER_OF_CUBE_MAP_FACES;
				}

				if (TEST_FLAG(bitmap->flags, _bitmap_linear_bit))
				{
					long row_pitch;
					long row_padding;
					short row;

					match_assert(THIS_FILE, 588, face_index==0 && adjusted_face_index==0);
					match_assert(THIS_FILE, 589, mipmap_index==0);
					match_assert(THIS_FILE, 590, !TEST_FLAG(bitmap->flags, _bitmap_compressed_bit));

					row_pitch = bitmap_mipmap_get_row_pitch(bitmap, mipmap_index);
					row_padding = (D3DTEXTURE_PITCH_ALIGNMENT - row_pitch) & (D3DTEXTURE_PITCH_ALIGNMENT - 1);
					for (row = 0; row < bitmap->height; row++)
					{
						csmemcpy(buffer + offset, mipmap_address, row_pitch);
						offset += row_pitch;
						csmemset(buffer + offset, 0, row_padding);
						mipmap_address += row_pitch;
						offset += row_padding;
					}
				}
				else
				{
					csmemcpy(buffer + offset, mipmap_address + adjusted_face_index * mipmap_size, mipmap_size);
					offset += mipmap_size;
				}
			}

			{
				long padding = (D3DTEXTURE_ALIGNMENT - offset) & (D3DTEXTURE_ALIGNMENT - 1);

				csmemset(buffer + offset, 0, padding);
				offset += padding;
			}
		}

		match_assert(THIS_FILE, 625, offset==size);

		csmemcpy(bitmap->base_address, buffer, size);
		match_free(THIS_FILE, 629, buffer);
	}
	else
	{
		error(_error_silent, "### ERROR rasterizer_xbox_bitmap_rebuild_hardware_format failed (out of memory)");
		success = FALSE;
	}

	return success;
}

/* ---------- private code */

static void compute_swizzle_masks(short width, short height, short depth)
{
	unsigned long i = 1;
	unsigned long j = 1;
	unsigned long k;

	ax = ay = az = 0;
	do
	{
		k = 0;
		if (i < (unsigned long)width)
		{
			ax |= j;
			j <<= 1;
			k = j;
		}

		if (i < (unsigned long)height)
		{
			ay |= j;
			j <<= 1;
			k = j;
		}

		if (i < (unsigned long)depth)
		{
			az |= j;
			j <<= 1;
			k = j;
		}
		i <<= 1;
	}
	while (k);
}
