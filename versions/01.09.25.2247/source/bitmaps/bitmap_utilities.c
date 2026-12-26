/*
BITMAP_UTILITIES.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "math/real_math.h"
#include "bitmaps/s3tc/s3tc.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\bitmaps\\bitmap_utilities.c"

enum
{
	MAXIMUM_FILTER_SIZE = 10
};

enum
{
	k_compressed_block_dimension = 4,
	k_compressed_block_pixel_count = k_compressed_block_dimension * k_compressed_block_dimension
};

/* ---------- macros */

#define FAST_FLOOR(x) ((real)(long)(x) > (x) ? (long)(x) - 1 : (long)(x))

/* ---------- prototypes */

static struct bitmap_data *bitmap_2d_shrink(struct bitmap_data const *source_bitmap, short scale, short alpha_bias, boolean ignore_zero_alpha);
static struct bitmap_data *bitmap_3d_shrink(struct bitmap_data const *source_bitmap, short scale, short alpha_bias, boolean ignore_zero_alpha);
static struct bitmap_data *bitmap_cm_shrink(struct bitmap_data const *source_bitmap, short scale, short alpha_bias, boolean ignore_zero_alpha);
static void bitmap_2d_smooth(struct bitmap_data *bitmap, short filter_size, short const *filter_coefficients);
static void bitmap_3d_smooth(struct bitmap_data *bitmap, short filter_size, short const *filter_coefficients);
static void bitmap_cm_smooth(struct bitmap_data *bitmap, short filter_size, short const *filter_coefficients);
static void bitmap_2d_sharpen(struct bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
static void bitmap_3d_sharpen(struct bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
static void bitmap_cm_sharpen(struct bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table);
static void bitmap_2d_alpha_bleed(struct bitmap_data *bitmap, short passes);
static void bitmap_3d_alpha_bleed(struct bitmap_data *bitmap, short passes);
static void bitmap_cm_alpha_bleed(struct bitmap_data *bitmap, short passes);
static void bitmap_2d_height_map(struct bitmap_data *bitmap, real bump_height);
static void bitmap_3d_height_map(struct bitmap_data *bitmap, real bump_height);
static void bitmap_cm_height_map(struct bitmap_data *bitmap, real bump_height);
static void bitmap_2d_vector_map(struct bitmap_data *bitmap);
static void bitmap_3d_vector_map(struct bitmap_data *bitmap);
static void bitmap_cm_vector_map(struct bitmap_data *bitmap);
static void bitmap_2d_compress_to_mipmap(struct bitmap_data const *source_bitmap, struct bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);
static void bitmap_3d_compress_to_mipmap(struct bitmap_data const *source_bitmap, struct bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);
static void bitmap_cm_compress_to_mipmap(struct bitmap_data const *source_bitmap, struct bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);
static void bitmap_2d_uncompress_from_mipmap(struct bitmap_data const *source_bitmap, struct bitmap_data *destination_bitmap, short source_mipmap_index);
static void bitmap_3d_uncompress_from_mipmap(struct bitmap_data const *source_bitmap, struct bitmap_data *destination_bitmap, short source_mipmap_index);
static void bitmap_cm_uncompress_from_mipmap(struct bitmap_data const *source_bitmap, struct bitmap_data *destination_bitmap, short source_mipmap_index);

/* ---------- globals */

static real const one_over_unsigned_short_maximum = 1.0f / 65535.0f;

/* ---------- public code */

void bitmap_fill(
	struct bitmap_data *bitmap,
	pixel32 color)
{
	pixel32 *pixels = (pixel32 *)bitmap_2d_address(bitmap, 0, 0, 0);
	long pixel_count = bitmap_get_pixel_count(bitmap);
	long pixel_index;

	for (pixel_index = 0; pixel_index < pixel_count; pixel_index++)
	{
		pixels[pixel_index] = color;
	}

	return;
}

void bitmap_alpha_to_rgb(
	struct bitmap_data *bitmap)
{
	pixel32 *pixel = (pixel32 *)bitmap_2d_address(bitmap, 0, 0, 0);
	long pixel_count = bitmap_get_pixel_count(bitmap);

	while (pixel_count-- > 0)
	{
		unsigned long alpha = PIXEL32_ALPHA(*pixel);

		*pixel = PIXEL32_FROM_ARGB(alpha, alpha, alpha, alpha);
		pixel++;
	}

	return;
}

struct bitmap_data *bitmap_clone(struct bitmap_data const *source_bitmap)
{
	struct bitmap_data *cloned_bitmap = NULL;

	match_assert(THIS_FILE, 103, source_bitmap);
	match_assert(THIS_FILE, 104, source_bitmap->base_address);

	switch (source_bitmap->type)
	{
	case _bitmap_type_2d:
		cloned_bitmap = bitmap_2d_new(
			source_bitmap->width,
			source_bitmap->height,
			source_bitmap->mipmap_count,
			source_bitmap->format);
		break;
	case _bitmap_type_3d:
		cloned_bitmap = bitmap_3d_new(
			source_bitmap->width,
			source_bitmap->height,
			source_bitmap->depth,
			source_bitmap->mipmap_count,
			source_bitmap->format);
		break;
	case _bitmap_type_cube_map:
		cloned_bitmap = bitmap_cube_map_new(
			source_bitmap->width,
			source_bitmap->mipmap_count,
			source_bitmap->format);
		break;
	default:
		match_vassert(THIS_FILE, 131, FALSE, "### ERROR unsupported bitmap type");
			}

	if (cloned_bitmap && cloned_bitmap->base_address)
	{
		void const *source_pixels = bitmap_mipmap_address(source_bitmap, 0);
		void *dest_pixels = bitmap_mipmap_address(cloned_bitmap, 0);
		long pixel_data_size = bitmap_get_pixel_data_size(source_bitmap);

		match_assert(THIS_FILE, 141, bitmap_get_pixel_data_size(cloned_bitmap)==pixel_data_size);

		csmemcpy(dest_pixels, source_pixels, pixel_data_size);
		cloned_bitmap->flags = source_bitmap->flags;
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	return cloned_bitmap;
}

struct bitmap_data *bitmap_shrink(struct bitmap_data const *source_bitmap, short scale, short alpha_bias, boolean ignore_zero_alpha)
{
	struct bitmap_data *result = NULL;

	match_assert(THIS_FILE, 225, bitmap_verify(source_bitmap, TRUE));

	if (scale <= 1)
	{
		result = bitmap_clone(source_bitmap);
	}
	else
	{
		switch (source_bitmap->type)
		{
		case _bitmap_type_2d:
			result = bitmap_2d_shrink(source_bitmap, scale, alpha_bias, ignore_zero_alpha);
			break;
		case _bitmap_type_3d:
			result = bitmap_3d_shrink(source_bitmap, scale, alpha_bias, ignore_zero_alpha);
			break;
		case _bitmap_type_cube_map:
			result = bitmap_cm_shrink(source_bitmap, scale, alpha_bias, ignore_zero_alpha);
			break;
		default:
			match_vassert(THIS_FILE, 243, FALSE, "### ERROR unupported bitmap type");
			break;
		}
	}

	return result;
}

static struct bitmap_data *bitmap_2d_shrink(struct bitmap_data const *source_bitmap, short scale, short alpha_bias, boolean ignore_zero_alpha)
{
	struct bitmap_data *destination_bitmap = NULL;
	short scale_x;
	short scale_y;
	short destination_x;
	short destination_y;

	match_assert(THIS_FILE, 261, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 262, source_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 263, scale>1);

	scale_x = MIN(scale, source_bitmap->width);
	scale_y = MIN(scale, source_bitmap->height);
	destination_x = source_bitmap->width / scale_x;
	destination_y = source_bitmap->height / scale_y;

	destination_bitmap = bitmap_2d_new(destination_x, destination_y, 0, _bitmap_format_a8r8g8b8);

	if (destination_bitmap && destination_bitmap->base_address)
	{
		short shrunk_x;
		short shrunk_y;

		for (shrunk_y = 0; shrunk_y < destination_y; shrunk_y++)
		{
			for (shrunk_x = 0; shrunk_x < destination_x; shrunk_x++)
			{
				long alpha = 0;
				long red = 0;
				long green = 0;
				long blue = 0;
				long used_pixel_count = 0;
				short dy;
				pixel32 *destination_address = (pixel32 *)bitmap_2d_address(destination_bitmap, shrunk_x, shrunk_y, 0);

				for (dy = 0; dy < scale_y; dy++)
				{
					short dx;

					for (dx = 0; dx < scale_x; dx++)
					{
						pixel32 pixel = *(pixel32 *)bitmap_2d_address(source_bitmap, shrunk_x * scale_x + dx, shrunk_y * scale_y + dy, 0);

						if (PIXEL32_ALPHA(pixel) || !ignore_zero_alpha)
						{
							alpha += PIXEL32_ALPHA(pixel);
							red += PIXEL32_RED(pixel);
							green += PIXEL32_GREEN(pixel);
							blue += PIXEL32_BLUE(pixel);
							used_pixel_count++;
						}
					}
				}

				if (used_pixel_count)
				{
					*destination_address = PIXEL32_FROM_ARGB(
						PIN((alpha + used_pixel_count / 2) / used_pixel_count + alpha_bias, 0, PIXEL32_COMPONENT_MASK),
						(red + used_pixel_count / 2) / used_pixel_count,
						(green + used_pixel_count / 2) / used_pixel_count,
						(blue + used_pixel_count / 2) / used_pixel_count);
				}
				else
				{
					*destination_address = 0;
				}
			}
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	return destination_bitmap;
}

static struct bitmap_data *bitmap_3d_shrink(struct bitmap_data const *source_bitmap, short scale, short alpha_bias, boolean ignore_zero_alpha)
{
	struct bitmap_data *destination_bitmap = NULL;
	short scale_x;
	short scale_y;
	short scale_z;
	short destination_x;
	short destination_y;
	short destination_z;

	match_assert(THIS_FILE, 349, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 350, source_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 351, scale>1);

	scale_x = MIN(scale, source_bitmap->width);
	scale_y = MIN(scale, source_bitmap->height);
	scale_z = MIN(scale, source_bitmap->depth);
	destination_x = source_bitmap->width / scale_x;
	destination_y = source_bitmap->height / scale_y;
	destination_z = source_bitmap->depth / scale_z;

	destination_bitmap = bitmap_3d_new(destination_x, destination_y, destination_z, 0, _bitmap_format_a8r8g8b8);

	if (destination_bitmap && destination_bitmap->base_address)
	{
		short shrunk_x;
		short shrunk_y;
		short shrunk_z;

		for (shrunk_z = 0; shrunk_z < destination_z; shrunk_z++)
		{
			for (shrunk_y = 0; shrunk_y < destination_y; shrunk_y++)
			{
				for (shrunk_x = 0; shrunk_x < destination_x; shrunk_x++)
				{
					short local_z;
					long alpha = 0;
					long red = 0;
					long green = 0;
					long blue = 0;
					long used_pixel_count = 0;
					pixel32 *destination_address = (pixel32 *)bitmap_3d_address(destination_bitmap, shrunk_x, shrunk_y, shrunk_z, 0);

					for (local_z = 0; local_z < scale_z; local_z++)
					{
						short local_y;

						for (local_y = 0; local_y < scale_y; local_y++)
						{
							short local_x;

							for (local_x = 0; local_x < scale_x; local_x++)
							{
								pixel32 pixel = *(pixel32 *)bitmap_3d_address(
									source_bitmap,
									shrunk_x * scale_x + local_x,
									shrunk_y * scale_y + local_y,
									shrunk_z * scale_z + local_z,
									0);

								if (PIXEL32_ALPHA(pixel) || !ignore_zero_alpha)
								{
									alpha += PIXEL32_ALPHA(pixel);
									red += PIXEL32_RED(pixel);
									green += PIXEL32_GREEN(pixel);
									blue += PIXEL32_BLUE(pixel);
									used_pixel_count++;
								}
							}
						}
					}

					if (used_pixel_count)
					{
						*destination_address = PIXEL32_FROM_ARGB(
							PIN((alpha + used_pixel_count / 2) / used_pixel_count + alpha_bias, 0, PIXEL32_COMPONENT_MASK),
							(red + used_pixel_count / 2) / used_pixel_count,
							(green + used_pixel_count / 2) / used_pixel_count,
							(blue + used_pixel_count / 2) / used_pixel_count);
					}
					else
					{
						*destination_address = 0;
					}
				}
			}
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	return destination_bitmap;
}

static struct bitmap_data *bitmap_cm_shrink(struct bitmap_data const *source_bitmap, short scale, short alpha_bias, boolean ignore_zero_alpha)
{
	struct bitmap_data *destination_bitmap = NULL;

	match_assert(THIS_FILE, 443, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 444, source_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 445, scale>1);

	destination_bitmap = bitmap_cube_map_new(source_bitmap->width / MIN(scale, source_bitmap->width), 0, _bitmap_format_a8r8g8b8);

	if (destination_bitmap && destination_bitmap->base_address)
	{
		struct bitmap_data *face_bitmap = NULL;

		face_bitmap = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, _bitmap_format_a8r8g8b8);

		if (face_bitmap && face_bitmap->base_address)
		{
			short face_index;

			for (face_index = 0; face_index < NUMBER_OF_FACES_PER_CUBE; face_index++)
			{
				struct bitmap_data *shrunk_bitmap = NULL;

				bitmap_cube_map_face_extract(source_bitmap, 0, face_index, face_bitmap);
				shrunk_bitmap = bitmap_2d_shrink(face_bitmap, scale, alpha_bias, ignore_zero_alpha);

				if (shrunk_bitmap && shrunk_bitmap->base_address)
				{
					bitmap_cube_map_face_insert(shrunk_bitmap, destination_bitmap, 0, face_index);
				}

				bitmap_delete(shrunk_bitmap);
			}
		}
		else
		{
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
		}

		bitmap_delete(face_bitmap);
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	return destination_bitmap;
}

void bitmap_fade(struct bitmap_data *bitmap, unsigned long fade_color, real fade_amount)
{
	match_assert(THIS_FILE, 501, bitmap_verify(bitmap, TRUE));

	if (fade_amount > 0.0f)
	{
		long fade = (long)floor(PIN(fade_amount, 0.0f, 1.0f)*256.0f + 0.5f);
		long inverse_fade = 256 - fade;
		long fade_alpha = PIXEL32_ALPHA(fade_color)*fade;
		long fade_red = PIXEL32_RED(fade_color)*fade;
		long fade_green = PIXEL32_GREEN(fade_color)*fade;
		long fade_blue = PIXEL32_BLUE(fade_color)*fade;
		pixel32 *base_address = (pixel32 *)bitmap_mipmap_address(bitmap, 0);
		long pixel_count = bitmap_get_pixel_count(bitmap);
		long pixel_index;

		for (pixel_index = 0; pixel_index < pixel_count; pixel_index++)
		{
			pixel32 pixel = base_address[pixel_index];

			pixel = PIXEL32_FROM_ARGB(
				(PIXEL32_ALPHA(pixel)*inverse_fade + fade_alpha + PIXEL32_ONE_HALF)>>8,
				(PIXEL32_RED(pixel)*inverse_fade + fade_red + PIXEL32_ONE_HALF)>>8,
				(PIXEL32_GREEN(pixel)*inverse_fade + fade_green + PIXEL32_ONE_HALF)>>8,
				(PIXEL32_BLUE(pixel)*inverse_fade + fade_blue + PIXEL32_ONE_HALF)>>8);
			base_address[pixel_index] = pixel;
		}
	}
}

void bitmap_smooth(struct bitmap_data *bitmap, real filter_size)
{
	/* an original bug: a filter has 2*size + 1 coefficients, so from a size of 5 on this is too short and is read past its end */
	static short filter_coefficients[MAXIMUM_FILTER_SIZE];
	short integer_filter_size = (short)floor(filter_size);

	match_assert(THIS_FILE, 542, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 543, filter_size<=(float)MAXIMUM_FILTER_SIZE);

	if (integer_filter_size > 0.0f)
	{
		short i;

		csmemset(filter_coefficients, 0, sizeof(filter_coefficients));

		for (i = 2*integer_filter_size; i >= 0; i--)
		{
			short j;

			for (j = MAXIMUM_FILTER_SIZE - 1; j > 0; j--)
			{
				filter_coefficients[j] += filter_coefficients[j - 1];
			}

			filter_coefficients[0] = 1;
		}

		switch (bitmap->type)
		{
		case _bitmap_type_2d:
			bitmap_2d_smooth(bitmap, integer_filter_size, filter_coefficients);
			break;
		case _bitmap_type_3d:
			bitmap_3d_smooth(bitmap, integer_filter_size, filter_coefficients);
			break;
		case _bitmap_type_cube_map:
			bitmap_cm_smooth(bitmap, integer_filter_size, filter_coefficients);
			break;
		default:
			match_vassert(THIS_FILE, 580, FALSE, "### ERROR unsupported bitmap type");
		}
	}
}

static void bitmap_2d_smooth(struct bitmap_data *bitmap, short filter_size, short const *filter_coefficients)
{
	match_assert(THIS_FILE, 592, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 593, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 594, filter_coefficients);

	if (bitmap->width >= filter_size && bitmap->height >= filter_size)
	{
		long bitmap_data_size = bitmap_get_pixel_data_size(bitmap);
		pixel32 *pixels = (pixel32 *)bitmap_mipmap_address(bitmap, 0);
		pixel32 *buffer = (pixel32 *)match_malloc(THIS_FILE, 605, bitmap_data_size);

		if (buffer)
		{
			short pixel_x;
			short pixel_y;

			for (pixel_y = 0; pixel_y < bitmap->height; pixel_y++)
			{
				for (pixel_x = 0; pixel_x < bitmap->width; pixel_x++)
				{
					short i;
					long alpha = 0;
					long red = 0;
					long green = 0;
					long blue = 0;

					for (i = -filter_size; i <= filter_size; i++)
					{
						short x = (pixel_x + i + bitmap->width)%bitmap->width;
						pixel32 pixel = pixels[x + pixel_y*bitmap->width];
						long coefficient = filter_coefficients[i + filter_size];

						alpha += coefficient*PIXEL32_ALPHA(pixel);
						red += coefficient*PIXEL32_RED(pixel);
						green += coefficient*PIXEL32_GREEN(pixel);
						blue += coefficient*PIXEL32_BLUE(pixel);
					}

					buffer[pixel_x + pixel_y*bitmap->width] = PIXEL32_FROM_ARGB(
						ROUNDED_SHIFT_RIGHT(alpha, 2*filter_size),
						ROUNDED_SHIFT_RIGHT(red, 2*filter_size),
						ROUNDED_SHIFT_RIGHT(green, 2*filter_size),
						ROUNDED_SHIFT_RIGHT(blue, 2*filter_size));
				}
			}

			{
				pixel32 *swap = pixels;

				pixels = buffer;
				buffer = swap;
			}

			for (pixel_y = 0; pixel_y < bitmap->height; pixel_y++)
			{
				for (pixel_x = 0; pixel_x < bitmap->width; pixel_x++)
				{
					short i;
					long alpha = 0;
					long red = 0;
					long green = 0;
					long blue = 0;

					for (i = -filter_size; i <= filter_size; i++)
					{
						short y = (pixel_y + i + bitmap->height)%bitmap->height;
						pixel32 pixel = pixels[pixel_x + y*bitmap->width];
						long coefficient = filter_coefficients[i + filter_size];

						alpha += coefficient*PIXEL32_ALPHA(pixel);
						red += coefficient*PIXEL32_RED(pixel);
						green += coefficient*PIXEL32_GREEN(pixel);
						blue += coefficient*PIXEL32_BLUE(pixel);
					}

					buffer[pixel_x + pixel_y*bitmap->width] = PIXEL32_FROM_ARGB(
						ROUNDED_SHIFT_RIGHT(alpha, 2*filter_size),
						ROUNDED_SHIFT_RIGHT(red, 2*filter_size),
						ROUNDED_SHIFT_RIGHT(green, 2*filter_size),
						ROUNDED_SHIFT_RIGHT(blue, 2*filter_size));
				}
			}

			match_free(THIS_FILE, 677, pixels);
		}
		else
		{
			error(_error_silent, "### ERROR failed to allocate temporary buffer");
		}
	}
	else
	{
		fprintf(stdout, "### WARNING tried to smooth a bitmap with a filter which is too large", "\r\n");
		fflush(stdout);
	}
}

static void bitmap_3d_smooth(struct bitmap_data *bitmap, short filter_size, short const *filter_coefficients)
{
	match_assert(THIS_FILE, 698, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 699, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 700, filter_coefficients);

	if (bitmap->width >= filter_size && bitmap->height >= filter_size && bitmap->depth >= filter_size)
	{
		long bitmap_data_size = bitmap_get_pixel_data_size(bitmap);
		pixel32 *pixels = (pixel32 *)bitmap_mipmap_address(bitmap, 0);
		pixel32 *buffer = (pixel32 *)match_malloc(THIS_FILE, 711, bitmap_data_size);

		if (buffer)
		{
			short voxel_z;
			short voxel_y;
			short voxel_x;

			for (voxel_z = 0; voxel_z < bitmap->depth; voxel_z++)
			{
				for (voxel_y = 0; voxel_y < bitmap->height; voxel_y++)
				{
					for (voxel_x = 0; voxel_x < bitmap->width; voxel_x++)
					{
						short i;
						long alpha = 0;
						long red = 0;
						long green = 0;
						long blue = 0;

						for (i = -filter_size; i <= filter_size; i++)
						{
							short x = (voxel_x + i + bitmap->width)%bitmap->width;
							pixel32 pixel = pixels[x + bitmap->width*(voxel_y + bitmap->height*voxel_z)];
							long coefficient = filter_coefficients[i + filter_size];

							alpha += coefficient*PIXEL32_ALPHA(pixel);
							red += coefficient*PIXEL32_RED(pixel);
							green += coefficient*PIXEL32_GREEN(pixel);
							blue += coefficient*PIXEL32_BLUE(pixel);
						}

						buffer[voxel_x + bitmap->width*(voxel_y + bitmap->height*voxel_z)] = PIXEL32_FROM_ARGB(
							ROUNDED_SHIFT_RIGHT(alpha, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(red, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(green, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(blue, 2*filter_size));
					}
				}
			}

			{
				pixel32 *swap = pixels;

				pixels = buffer;
				buffer = swap;
			}

			for (voxel_z = 0; voxel_z < bitmap->depth; voxel_z++)
			{
				for (voxel_y = 0; voxel_y < bitmap->height; voxel_y++)
				{
					for (voxel_x = 0; voxel_x < bitmap->width; voxel_x++)
					{
						short i;
						long alpha = 0;
						long red = 0;
						long green = 0;
						long blue = 0;

						for (i = -filter_size; i <= filter_size; i++)
						{
							short y = (voxel_y + i + bitmap->height)%bitmap->height;
							pixel32 pixel = pixels[voxel_x + bitmap->width*(y + bitmap->height*voxel_z)];
							long coefficient = filter_coefficients[i + filter_size];

							alpha += coefficient*PIXEL32_ALPHA(pixel);
							red += coefficient*PIXEL32_RED(pixel);
							green += coefficient*PIXEL32_GREEN(pixel);
							blue += coefficient*PIXEL32_BLUE(pixel);
						}

						buffer[voxel_x + bitmap->width*(voxel_y + bitmap->height*voxel_z)] = PIXEL32_FROM_ARGB(
							ROUNDED_SHIFT_RIGHT(alpha, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(red, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(green, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(blue, 2*filter_size));
					}
				}
			}

			{
				pixel32 *swap = pixels;

				pixels = buffer;
				buffer = swap;
			}

			for (voxel_z = 0; voxel_z < bitmap->depth; voxel_z++)
			{
				for (voxel_y = 0; voxel_y < bitmap->height; voxel_y++)
				{
					for (voxel_x = 0; voxel_x < bitmap->width; voxel_x++)
					{
						short i;
						long alpha = 0;
						long red = 0;
						long green = 0;
						long blue = 0;

						for (i = -filter_size; i <= filter_size; i++)
						{
							short z = (voxel_z + i + bitmap->depth)%bitmap->depth;
							pixel32 pixel = pixels[voxel_x + bitmap->width*(voxel_y + bitmap->height*z)];
							long coefficient = filter_coefficients[i + filter_size];

							alpha += coefficient*PIXEL32_ALPHA(pixel);
							red += coefficient*PIXEL32_RED(pixel);
							green += coefficient*PIXEL32_GREEN(pixel);
							blue += coefficient*PIXEL32_BLUE(pixel);
						}

						buffer[voxel_x + bitmap->width*(voxel_y + bitmap->height*voxel_z)] = PIXEL32_FROM_ARGB(
							ROUNDED_SHIFT_RIGHT(alpha, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(red, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(green, 2*filter_size),
							ROUNDED_SHIFT_RIGHT(blue, 2*filter_size));
					}
				}
			}

			csmemcpy(pixels, buffer, bitmap_data_size);
			match_free(THIS_FILE, 830, buffer);
		}
		else
		{
			error(_error_silent, "### ERROR failed to allocate temporary buffer");
		}
	}
	else
	{
		fprintf(stdout, "### WARNING tried to smooth a bitmap with a filter which is too large", "\r\n");
		fflush(stdout);
	}
}

static void bitmap_cm_smooth(struct bitmap_data *bitmap, short filter_size, short const *filter_coefficients)
{
	match_assert(THIS_FILE, 851, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 852, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 853, filter_coefficients);

	fprintf(stdout, "### WARNING tried to smooth a cube map", "\r\n");
	fflush(stdout);
}

void bitmap_sharpen(struct bitmap_data *bitmap, real sharpen_amount)
{
	static short positive_table[PIXEL32_MAXIMUM_COMPONENT];
	static short negative_table[PIXEL32_MAXIMUM_COMPONENT];

	match_assert(THIS_FILE, 865, bitmap_verify(bitmap, TRUE));

	if (sharpen_amount > 0.0f)
	{
		short i;
		short percent = PIN((short)(100.0f*sharpen_amount), 0, 100);
		short normalizer = FLOOR(100 - percent, 1);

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
			match_vassert(THIS_FILE, 895, FALSE, "### ERROR unsupported bitmap type");
		}
	}
}

static void bitmap_2d_sharpen(struct bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table)
{
	match_assert(THIS_FILE, 908, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 909, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 910, positive_table);
	match_assert(THIS_FILE, 911, negative_table);

	if (bitmap->width >= 3 && bitmap->height >= 3)
	{
		long bitmap_data_size = bitmap_get_pixel_data_size(bitmap);
		pixel32 *buffer = (pixel32 *)match_malloc(THIS_FILE, 920, bitmap_data_size);

		if (buffer)
		{
			short y;

			for (y = 0; y < bitmap->height; y++)
			{
				short previous_y_index = (y > 0) ? y - 1 : bitmap->height - 1;
				short next_y_index = (y < bitmap->height - 1) ? y + 1 : 0;
				unsigned char const *previous_row = (unsigned char const *)bitmap_2d_address(bitmap, 0, previous_y_index, 0);
				unsigned char const *center_row = (unsigned char const *)bitmap_2d_address(bitmap, 0, y, 0);
				unsigned char const *next_row = (unsigned char const *)bitmap_2d_address(bitmap, 0, next_y_index, 0);
				unsigned char *dest_row = (unsigned char *)(buffer + y*bitmap->width);
				short stop_index;
				short i;

				for (i = 0, stop_index = 4; i < stop_index; i++)
				{
					short wrapped_i = i + sizeof(pixel32)*bitmap->width;

					dest_row[i] = (unsigned char)PIN(-negative_table[previous_row[wrapped_i - 4]]
						- negative_table[previous_row[i]]
						- negative_table[previous_row[i + 4]]
						- negative_table[center_row[wrapped_i - 4]]
						+ positive_table[center_row[i]]
						- negative_table[center_row[i + 4]]
						- negative_table[next_row[wrapped_i - 4]]
						- negative_table[next_row[i]]
						- negative_table[next_row[i + 4]], 0, PIXEL32_COMPONENT_MASK);
				}

				for (stop_index += 4*bitmap->width - 8; i < stop_index; i++)
				{
					dest_row[i] = (unsigned char)PIN(-negative_table[previous_row[i - 4]]
						- negative_table[previous_row[i]]
						- negative_table[previous_row[i + 4]]
						- negative_table[center_row[i - 4]]
						+ positive_table[center_row[i]]
						- negative_table[center_row[i + 4]]
						- negative_table[next_row[i - 4]]
						- negative_table[next_row[i]]
						- negative_table[next_row[i + 4]], 0, PIXEL32_COMPONENT_MASK);
				}

				for (stop_index += sizeof(pixel32); i < stop_index; i++)
				{
					short wrapped_i = i - sizeof(pixel32)*bitmap->width;

					dest_row[i] = (unsigned char)PIN(-negative_table[previous_row[i - 4]]
						- negative_table[previous_row[i]]
						- negative_table[previous_row[wrapped_i + 4]]
						- negative_table[center_row[i - 4]]
						+ positive_table[center_row[i]]
						- negative_table[center_row[wrapped_i + 4]]
						- negative_table[next_row[i - 4]]
						- negative_table[next_row[i]]
						- negative_table[next_row[wrapped_i + 4]], 0, PIXEL32_COMPONENT_MASK);
				}
			}

			csmemcpy(bitmap_mipmap_address(bitmap, 0), buffer, bitmap_data_size);
			match_free(THIS_FILE, 977, buffer);
		}
		else
		{
			error(_error_silent, "### ERROR failed to allocate temporary buffer");
		}
	}
}

static void bitmap_3d_sharpen(struct bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table)
{
	match_assert(THIS_FILE, 994, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 995, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 996, positive_table);
	match_assert(THIS_FILE, 997, negative_table);

	fprintf(stdout, "### WARNING tried to sharpen a 3d bitmap", "\r\n");
	fflush(stdout);
}

static void bitmap_cm_sharpen(struct bitmap_data *bitmap, real sharpen_amount, short const *positive_table, short const *negative_table)
{
	match_assert(THIS_FILE, 1011, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1012, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1013, positive_table);
	match_assert(THIS_FILE, 1014, negative_table);

	fprintf(stdout, "### WARNING tried to sharpen a cube map", "\r\n");
	fflush(stdout);
}

void bitmap_alpha_bleed(struct bitmap_data *bitmap, short passes)
{
	match_assert(THIS_FILE, 1026, bitmap_verify(bitmap, TRUE));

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
			match_vassert(THIS_FILE, 1040, FALSE, "### ERROR unsupported bitmap type");
		}
	}
}

static void bitmap_2d_alpha_bleed(struct bitmap_data *bitmap, short passes)
{
	long bitmap_data_size;
	pixel32 *buffer;

	match_assert(THIS_FILE, 1053, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1054, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1055, passes>0);

	bitmap_data_size = bitmap_get_pixel_data_size(bitmap);
	buffer = (pixel32 *)match_malloc(THIS_FILE, 1058, bitmap_data_size);

	if (buffer)
	{
		short pass;

		for (pass = 0; pass < passes; pass++)
		{
			short y;

			for (y = 0; y < bitmap->height; y++)
			{
				short x;
				pixel32 const *source = (pixel32 const *)bitmap_2d_address(bitmap, 0, y, 0);
				pixel32 *destination = buffer + y*bitmap->width;

				for (x = 0; x < bitmap->width; x++)
				{
					pixel32 pixel = source[x];

					if (!PIXEL32_ALPHA(pixel))
					{
						short dy;
						boolean found = FALSE;

						for (dy = -1; !found && dy <= 1; dy++)
						{
							short dx;

							for (dx = -1; !found && dx <= 1; dx++)
							{
								short neighbor_x = x + dx;
								short neighbor_y = y + dy;

								if (neighbor_x >= 0 && neighbor_y >= 0 && neighbor_x < bitmap->width && neighbor_y < bitmap->height)
								{
									pixel32 neighbor = *(pixel32 *)bitmap_2d_address(bitmap, neighbor_x, neighbor_y, 0);

									if (neighbor)
									{
										pixel = PIXEL32_RGB_BITS(neighbor);
										found = TRUE;
									}
								}
							}
						}
					}

					destination[x] = pixel;
				}
			}

			csmemcpy(bitmap_mipmap_address(bitmap, 0), buffer, bitmap_data_size);
		}

		match_free(THIS_FILE, 1122, buffer);
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary buffer");
	}
}

static void bitmap_3d_alpha_bleed(struct bitmap_data *bitmap, short passes)
{
	struct bitmap_data *slice_bitmap = NULL;

	match_assert(THIS_FILE, 1138, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1139, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1140, passes>0);

	slice_bitmap = bitmap_2d_new(bitmap->width, bitmap->height, 0, bitmap->format);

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
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	bitmap_delete(slice_bitmap);
}

static void bitmap_cm_alpha_bleed(struct bitmap_data *bitmap, short passes)
{
	match_assert(THIS_FILE, 1185, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1186, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1187, passes>0);

	fprintf(stdout, "### WARNING tried to alpha-bleed a cube map (skipping)");
	fflush(stdout);
}

void bitmap_height_map(struct bitmap_data *bitmap, real bump_height)
{
	match_assert(THIS_FILE, 1199, bitmap_verify(bitmap, TRUE));

	if (bump_height > 0.0f)
	{
		switch (bitmap->type)
		{
		case _bitmap_type_2d:
			bitmap_2d_height_map(bitmap, bump_height);
			break;
		case _bitmap_type_3d:
			bitmap_3d_height_map(bitmap, bump_height);
			break;
		case _bitmap_type_cube_map:
			bitmap_cm_height_map(bitmap, bump_height);
			break;
		default:
			match_vassert(THIS_FILE, 1213, FALSE, "### ERROR unsupported bitmap type");
		}
	}
	else
	{
		fprintf(stdout, "### WARNING importing special-effect bump map with zero-height\r\n");
	fflush(stdout);
	}
}

static void bitmap_2d_height_map(struct bitmap_data *bitmap, real bump_height)
{
	long pixel_data_size;
	pixel32 *buffer;

	match_assert(THIS_FILE, 1231, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1232, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1233, bump_height>0.0f);

	pixel_data_size = bitmap_get_pixel_data_size(bitmap);
	buffer = (pixel32 *)match_malloc(THIS_FILE, 1236, pixel_data_size);

	if (buffer)
	{
		real scale = bitmap->height * bump_height / 255.0f;
		short y;

		for (y = 0; y < bitmap->height; y++)
		{
			short x;

			for (x = 0; x < bitmap->width; x++)
			{
				pixel32 pixel = *(pixel32 *)bitmap_2d_address(bitmap, x, y, 0);
				pixel32 left_pixel = *(pixel32 *)bitmap_2d_address(bitmap, (short)(x == 0 ? bitmap->width - 1 : x - 1), y, 0);
				pixel32 right_pixel = *(pixel32 *)bitmap_2d_address(bitmap, (short)(x == bitmap->width - 1 ? 0 : x + 1), y, 0);
				pixel32 up_pixel = *(pixel32 *)bitmap_2d_address(bitmap, x, (short)(y == 0 ? bitmap->height - 1 : y - 1), 0);
				short down_y = (short)(y == bitmap->height - 1 ? 0 : y + 1);
				real height = PIXEL32_RED(pixel) * scale;
				real left_height = PIXEL32_RED(left_pixel) * scale;
				real right_height = PIXEL32_RED(right_pixel) * scale;
				real up_height = PIXEL32_RED(up_pixel) * scale;
				real down_height = PIXEL32_RED(*(pixel32 *)bitmap_2d_address(bitmap, x, down_y, 0)) * scale;
				real_vector3d u;
				real_vector3d v;
				real_vector3d normal;

				if (height > left_height && height > right_height)
				{
					set_real_vector3d(&u, 1.0f, 0.0f, 0.0f);
				}
				else if (left_height > right_height)
				{
					set_real_vector3d(&u, -1.0f, 0.0f, left_height - height);
				}
				else
				{
					set_real_vector3d(&u, 1.0f, 0.0f, right_height - height);
				}

				if (height > up_height && height > down_height)
				{
					set_real_vector3d(&v, 0.0f, 1.0f, 0.0f);
				}
				else if (up_height > down_height)
				{
					set_real_vector3d(&v, 0.0f, -1.0f, up_height - height);
				}
				else
				{
					set_real_vector3d(&v, 0.0f, 1.0f, down_height - height);
				}

				cross_product3d(&u, &v, &normal);
				if (normal.k < 0.0f)
				{
					negate_vector3d(&normal, &normal);
				}
				normalize3d(&normal);

				buffer[x + y * bitmap->width] = PIXEL32_FROM_ARGB(
					PIXEL32_ALPHA(pixel),
					fast_ftol((normal.i + 1.0f) * 127.5f),
					fast_ftol((normal.j + 1.0f) * 127.5f),
					fast_ftol((normal.k + 1.0f) * 127.5f));
			}
		}

		csmemcpy(bitmap_mipmap_address(bitmap, 0), buffer, pixel_data_size);
		match_free(THIS_FILE, 1309, buffer);
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary buffer");
	}
}

static void bitmap_3d_height_map(struct bitmap_data *bitmap, real bump_height)
{
	struct bitmap_data *slice_bitmap = NULL;

	match_assert(THIS_FILE, 1325, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1326, bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1327, bump_height>0.0f);

	slice_bitmap = bitmap_2d_new(bitmap->width, bitmap->height, 0, bitmap->format);

	if (slice_bitmap && slice_bitmap->base_address)
	{
		short slice_index;

		for (slice_index = 0; slice_index < bitmap->depth; slice_index++)
		{
			bitmap_3d_slice_extract(bitmap, 0, slice_index, slice_bitmap);
			bitmap_2d_height_map(slice_bitmap, bump_height);
			bitmap_3d_slice_insert(slice_bitmap, bitmap, 0, slice_index);
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	bitmap_delete(slice_bitmap);
}

static void bitmap_cm_height_map(struct bitmap_data *bitmap, real bump_height)
{
	match_assert(THIS_FILE, 1372, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1373, bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1374, bump_height>0.0f);

	fprintf(stdout, "### WARNING tried to use a cube map as a height map\r\n");
	fflush(stdout);
}

void bitmap_vector_map(struct bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 1385, bitmap_verify(bitmap, TRUE));

	switch (bitmap->type)
	{
	case _bitmap_type_2d:
		bitmap_2d_vector_map(bitmap);
		break;
	case _bitmap_type_3d:
		bitmap_3d_vector_map(bitmap);
		break;
	case _bitmap_type_cube_map:
		bitmap_cm_vector_map(bitmap);
		break;
	default:
		match_vassert(THIS_FILE, 1399, FALSE, "### ERROR unsupported bitmap type");
	}
}

static void bitmap_2d_vector_map(struct bitmap_data *bitmap)
{
	long pixel_data_size;
	pixel32 *buffer;

	match_assert(THIS_FILE, 1411, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1412, bitmap->type==_bitmap_type_2d);

	pixel_data_size = bitmap_get_pixel_data_size(bitmap);
	buffer = (pixel32 *)match_malloc(THIS_FILE, 1415, pixel_data_size);

	if (buffer)
	{
		short y;

		for (y = 0; y < bitmap->height; y++)
		{
			short x;

			for (x = 0; x < bitmap->width; x++)
			{
				pixel32 pixel = *(pixel32 *)bitmap_2d_address(bitmap, x, y, 0);
				real_vector3d normal;

				set_real_vector3d(
					&normal,
					PIXEL32_RED(pixel) / 127.5f - 1.0f,
					PIXEL32_GREEN(pixel) / 127.5f - 1.0f,
					PIXEL32_BLUE(pixel) / 127.5f - 1.0f);
				normalize3d(&normal);

				buffer[x + y * bitmap->width] = PIXEL32_FROM_ARGB(
					PIXEL32_ALPHA(pixel),
					fast_ftol((1.0f + normal.i) * 127.5f + 0.5f),
					fast_ftol((1.0f + normal.j) * 127.5f + 0.5f),
					fast_ftol((1.0f + normal.k) * 127.5f + 0.5f));
			}
		}

		csmemcpy(bitmap_mipmap_address(bitmap, 0), buffer, pixel_data_size);
		match_free(THIS_FILE, 1448, buffer);
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary buffer");
	}
}

static void bitmap_3d_vector_map(struct bitmap_data *bitmap)
{
	struct bitmap_data *slice_bitmap = NULL;

	match_assert(THIS_FILE, 1463, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1464, bitmap->type==_bitmap_type_3d);

	slice_bitmap = bitmap_2d_new(bitmap->width, bitmap->height, 0, bitmap->format);

	if (slice_bitmap && slice_bitmap->base_address)
	{
		short slice_index;

		for (slice_index = 0; slice_index < bitmap->depth; slice_index++)
		{
			bitmap_3d_slice_extract(bitmap, 0, slice_index, slice_bitmap);
			bitmap_2d_vector_map(slice_bitmap);
			bitmap_3d_slice_insert(slice_bitmap, bitmap, 0, slice_index);
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	bitmap_delete(slice_bitmap);
}

static void bitmap_cm_vector_map(struct bitmap_data *bitmap)
{
	struct bitmap_data *face_bitmap = NULL;

	match_assert(THIS_FILE, 1509, bitmap_verify(bitmap, TRUE));
	match_assert(THIS_FILE, 1510, bitmap->type==_bitmap_type_cube_map);

	face_bitmap = bitmap_2d_new(bitmap->width, bitmap->height, 0, bitmap->format);

	if (face_bitmap && face_bitmap->base_address)
	{
		short face_index;

		for (face_index = 0; face_index < NUMBER_OF_FACES_PER_CUBE; face_index++)
		{
			bitmap_cube_map_face_extract(bitmap, 0, face_index, face_bitmap);
			bitmap_2d_vector_map(face_bitmap);
			bitmap_cube_map_face_insert(face_bitmap, bitmap, 0, face_index);
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	bitmap_delete(face_bitmap);
}

void bitmap_compress_to_mipmap(struct bitmap_data const *source_bitmap, struct bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color)
{
	match_assert(THIS_FILE, 1561, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 1563, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 1564, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1565, MAX(1, destination_bitmap->width >>destination_mipmap_index)==source_bitmap->width);
	match_assert(THIS_FILE, 1566, MAX(1, destination_bitmap->height>>destination_mipmap_index)==source_bitmap->height);
	match_assert(THIS_FILE, 1567, MAX(1, destination_bitmap->depth >>destination_mipmap_index)==source_bitmap->depth);
	match_assert(THIS_FILE, 1568, TEST_FLAG(destination_bitmap->flags, _bitmap_compressed_bit));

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
		match_vassert(THIS_FILE, 1584, FALSE, "### ERROR unsupported bitmap type");
	}

	return;
}

static void bitmap_2d_compress_to_mipmap(struct bitmap_data const *source_bitmap, struct bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color)
{
	match_assert(THIS_FILE, 1596, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 1597, source_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1599, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 1600, destination_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1601, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1602, MAX(1, destination_bitmap->width >>destination_mipmap_index)==source_bitmap->width);
	match_assert(THIS_FILE, 1603, MAX(1, destination_bitmap->height>>destination_mipmap_index)==source_bitmap->height);
	match_assert(THIS_FILE, 1604, MAX(1, destination_bitmap->depth >>destination_mipmap_index)==source_bitmap->depth);
	match_assert(THIS_FILE, 1605, TEST_FLAG(destination_bitmap->flags, _bitmap_compressed_bit));

#ifdef _XBOX
	match_halt(THIS_FILE, 1695);
#else
	long compressed_format;
	long block_size;

	switch (destination_bitmap->format)
	{
	case _bitmap_format_dxt1:
		compressed_format = _xbox_d3dfmt_dxt1;
		block_size = sizeof(S3TCBlockRGB);
		break;
	case _bitmap_format_dxt3:
		compressed_format = _xbox_d3dfmt_dxt3;
		block_size = sizeof(S3TCBlockAlpha4);
		break;
	case _bitmap_format_dxt5:
		compressed_format = _xbox_d3dfmt_dxt5;
		block_size = sizeof(S3TCBlockAlpha3);
		break;
	default:
		match_vassert(THIS_FILE, 2146, FALSE, "### ERROR unsupported compressed bitmap format");
	}

	long height = MAX(1, destination_bitmap->height >> destination_mipmap_index);
	long width = MAX(1, destination_bitmap->width >> destination_mipmap_index);

	XGCompressRect(
		bitmap_mipmap_address(destination_bitmap, destination_mipmap_index),
		compressed_format,
		bitmap_mipmap_get_width(destination_bitmap, destination_mipmap_index) * block_size / k_compressed_block_dimension,
		width,
		height,
		bitmap_mipmap_address(source_bitmap, 0),
		_xbox_d3dfmt_lin_a8r8g8b8,
		bitmap_mipmap_get_row_pitch(source_bitmap, 0),
		0.0f,
		0);
#endif

	return;
}

static void bitmap_3d_compress_to_mipmap(struct bitmap_data const *source_bitmap, struct bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color)
{
	struct bitmap_data *slice_uncompressed = NULL;
	struct bitmap_data *slice_compressed = NULL;

	match_assert(THIS_FILE, 1711, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 1712, source_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1714, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 1715, destination_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1716, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1717, MAX(1, destination_bitmap->width >>destination_mipmap_index)==source_bitmap->width);
	match_assert(THIS_FILE, 1718, MAX(1, destination_bitmap->height>>destination_mipmap_index)==source_bitmap->height);
	match_assert(THIS_FILE, 1719, MAX(1, destination_bitmap->depth >>destination_mipmap_index)==source_bitmap->depth);
	match_assert(THIS_FILE, 1720, TEST_FLAG(destination_bitmap->flags, _bitmap_compressed_bit));

	slice_uncompressed = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, source_bitmap->format);
	slice_compressed = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, destination_bitmap->format);

	if (slice_uncompressed && slice_uncompressed->base_address)
	{
		if (slice_compressed && slice_compressed->base_address)
		{
			short slice_index;

			for (slice_index = 0; slice_index < source_bitmap->depth; slice_index++)
			{
				bitmap_3d_slice_extract(source_bitmap, 0, slice_index, slice_uncompressed);
				bitmap_2d_compress_to_mipmap(slice_uncompressed, slice_compressed, 0, transparent_color);
				bitmap_3d_slice_insert(slice_compressed, destination_bitmap, destination_mipmap_index, slice_index);
			}
		}
		else
		{
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	bitmap_delete(slice_uncompressed);
	bitmap_delete(slice_compressed);

	return;
}

static void bitmap_cm_compress_to_mipmap(struct bitmap_data const *source_bitmap, struct bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color)
{
	struct bitmap_data *face_uncompressed = NULL;
	struct bitmap_data *face_compressed = NULL;

	match_assert(THIS_FILE, 1786, bitmap_verify(source_bitmap, TRUE));
	match_assert(THIS_FILE, 1787, source_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1789, bitmap_verify(destination_bitmap, FALSE));
	match_assert(THIS_FILE, 1790, destination_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 1791, destination_mipmap_index>=0 && destination_mipmap_index<=destination_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1792, MAX(1, destination_bitmap->width >>destination_mipmap_index)==source_bitmap->width);
	match_assert(THIS_FILE, 1793, MAX(1, destination_bitmap->height>>destination_mipmap_index)==source_bitmap->height);
	match_assert(THIS_FILE, 1794, MAX(1, destination_bitmap->depth >>destination_mipmap_index)==source_bitmap->depth);
	match_assert(THIS_FILE, 1795, TEST_FLAG(destination_bitmap->flags, _bitmap_compressed_bit));

	face_uncompressed = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, source_bitmap->format);
	face_compressed = bitmap_2d_new(source_bitmap->width, source_bitmap->height, 0, destination_bitmap->format);

	if (face_uncompressed && face_uncompressed->base_address)
	{
		if (face_compressed && face_compressed->base_address)
		{
			short face_index;

			for (face_index = 0; face_index < NUMBER_OF_FACES_PER_CUBE; face_index++)
			{
				bitmap_cube_map_face_extract(source_bitmap, 0, face_index, face_uncompressed);
				bitmap_2d_compress_to_mipmap(face_uncompressed, face_compressed, 0, transparent_color);
				bitmap_cube_map_face_insert(face_compressed, destination_bitmap, destination_mipmap_index, face_index);
			}
		}
		else
		{
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	bitmap_delete(face_uncompressed);
	bitmap_delete(face_compressed);

	return;
}

void bitmap_uncompress_from_mipmap(struct bitmap_data const *source_bitmap, struct bitmap_data *destination_bitmap, short source_mipmap_index)
{
	match_assert(THIS_FILE, 1862, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 1863, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1864, MAX(1, source_bitmap->width >>source_mipmap_index)==destination_bitmap->width);
	match_assert(THIS_FILE, 1865, MAX(1, source_bitmap->height>>source_mipmap_index)==destination_bitmap->height);
	match_assert(THIS_FILE, 1866, MAX(1, source_bitmap->depth >>source_mipmap_index)==destination_bitmap->depth);
	match_assert(THIS_FILE, 1867, TEST_FLAG(source_bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 1869, bitmap_verify(destination_bitmap, TRUE));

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
		match_vassert(THIS_FILE, 1883, FALSE, "### ERROR unsupported bitmap type");
	}

	return;
}

static void bitmap_2d_uncompress_from_mipmap(struct bitmap_data const *source_bitmap, struct bitmap_data *destination_bitmap, short source_mipmap_index)
{
	unsigned char *source;
	short h;
	short y;

	match_assert(THIS_FILE, 1894, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 1895, source_bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 1896, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1897, MAX(1, source_bitmap->width >>source_mipmap_index)==destination_bitmap->width);
	match_assert(THIS_FILE, 1898, MAX(1, source_bitmap->height>>source_mipmap_index)==destination_bitmap->height);
	match_assert(THIS_FILE, 1899, MAX(1, source_bitmap->depth >>source_mipmap_index)==destination_bitmap->depth);
	match_assert(THIS_FILE, 1900, TEST_FLAG(source_bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 1902, bitmap_verify(destination_bitmap, TRUE));
	match_assert(THIS_FILE, 1903, destination_bitmap->type==_bitmap_type_2d);

	source = (unsigned char *)bitmap_mipmap_address(source_bitmap, source_mipmap_index);
	h = bitmap_mipmap_get_height(source_bitmap, source_mipmap_index);

	for (y = 0; y < h; y += k_compressed_block_dimension)
	{
		short x;
		short w = bitmap_mipmap_get_width(source_bitmap, source_mipmap_index);

		for (x = 0; x < w; x += k_compressed_block_dimension)
		{
			S3TC_COLOR dst_block[k_compressed_block_pixel_count];
			short dx;
			short dy;
			short color_index = 0;

			switch (source_bitmap->format)
			{
			case _bitmap_format_dxt1:
				DecodeBlockRGB((S3TCBlockRGB *)source, dst_block);
				source += sizeof(S3TCBlockRGB);
				break;
			case _bitmap_format_dxt3:
				DecodeBlockAlpha4((S3TCBlockAlpha4 *)source, dst_block);
				source += sizeof(S3TCBlockAlpha4);
				break;
			case _bitmap_format_dxt5:
				DecodeBlockAlpha3((S3TCBlockAlpha3 *)source, dst_block);
				source += sizeof(S3TCBlockAlpha3);
				break;
			default:
				match_vassert(THIS_FILE, 1932, FALSE, "### ERROR unsupported bitmap format");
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

static void bitmap_3d_uncompress_from_mipmap(struct bitmap_data const *source_bitmap, struct bitmap_data *destination_bitmap, short source_mipmap_index)
{
	struct bitmap_data *slice_compressed = NULL;
	struct bitmap_data *slice_uncompressed = NULL;

	match_assert(THIS_FILE, 1968, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 1969, source_bitmap->type==_bitmap_type_3d);
	match_assert(THIS_FILE, 1970, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 1971, MAX(1, source_bitmap->width >>source_mipmap_index)==destination_bitmap->width);
	match_assert(THIS_FILE, 1972, MAX(1, source_bitmap->height>>source_mipmap_index)==destination_bitmap->height);
	match_assert(THIS_FILE, 1973, MAX(1, source_bitmap->depth >>source_mipmap_index)==destination_bitmap->depth);
	match_assert(THIS_FILE, 1974, TEST_FLAG(source_bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 1976, bitmap_verify(destination_bitmap, TRUE));
	match_assert(THIS_FILE, 1977, destination_bitmap->type==_bitmap_type_3d);

	slice_compressed = bitmap_2d_new(destination_bitmap->width, destination_bitmap->height, 0, source_bitmap->format);
	slice_uncompressed = bitmap_2d_new(destination_bitmap->width, destination_bitmap->height, 0, destination_bitmap->format);

	if (slice_compressed && slice_compressed->base_address)
	{
		if (slice_uncompressed && slice_uncompressed->base_address)
		{
			short slice_index;

			for (slice_index = 0; slice_index < source_bitmap->depth; slice_index++)
			{
				bitmap_3d_slice_extract(source_bitmap, source_mipmap_index, slice_index, slice_compressed);
				bitmap_2d_uncompress_from_mipmap(slice_compressed, slice_uncompressed, 0);
				bitmap_3d_slice_insert(slice_uncompressed, destination_bitmap, 0, slice_index);
			}
		}
		else
		{
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	bitmap_delete(slice_compressed);
	bitmap_delete(slice_uncompressed);

	return;
}

static void bitmap_cm_uncompress_from_mipmap(struct bitmap_data const *source_bitmap, struct bitmap_data *destination_bitmap, short source_mipmap_index)
{
	struct bitmap_data *face_compressed = NULL;
	struct bitmap_data *face_uncompressed = NULL;

	match_assert(THIS_FILE, 2041, bitmap_verify(source_bitmap, FALSE));
	match_assert(THIS_FILE, 2042, source_bitmap->type==_bitmap_type_cube_map);
	match_assert(THIS_FILE, 2043, source_mipmap_index>=0 && source_mipmap_index<=source_bitmap->mipmap_count);
	match_assert(THIS_FILE, 2044, MAX(1, source_bitmap->width >>source_mipmap_index)==destination_bitmap->width);
	match_assert(THIS_FILE, 2045, MAX(1, source_bitmap->height>>source_mipmap_index)==destination_bitmap->height);
	match_assert(THIS_FILE, 2046, MAX(1, source_bitmap->depth >>source_mipmap_index)==destination_bitmap->depth);
	match_assert(THIS_FILE, 2047, TEST_FLAG(source_bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 2049, bitmap_verify(destination_bitmap, TRUE));
	match_assert(THIS_FILE, 2050, destination_bitmap->type==_bitmap_type_cube_map);

	face_compressed = bitmap_2d_new(destination_bitmap->width, destination_bitmap->height, 0, source_bitmap->format);
	face_uncompressed = bitmap_2d_new(destination_bitmap->width, destination_bitmap->height, 0, destination_bitmap->format);

	if (face_compressed && face_compressed->base_address)
	{
		if (face_uncompressed && face_uncompressed->base_address)
		{
			short face_index;

			for (face_index = 0; face_index < NUMBER_OF_FACES_PER_CUBE; face_index++)
			{
				bitmap_cube_map_face_extract(source_bitmap, source_mipmap_index, face_index, face_compressed);
				bitmap_2d_uncompress_from_mipmap(face_compressed, face_uncompressed, 0);
				bitmap_cube_map_face_insert(face_uncompressed, destination_bitmap, 0, face_index);
			}
		}
		else
		{
			error(_error_silent, "### ERROR failed to allocate temporary bitmap");
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to allocate temporary bitmap");
	}

	bitmap_delete(face_compressed);
	bitmap_delete(face_uncompressed);

	return;
}

real real_rgb_color_brightness(
	real_rgb_color const *color)
{
	return color->red * 0.299f + color->green * 0.587f + color->blue * 0.114f;
}

hsv_color *rgb_color_to_hsv_color(
	rgb_color const *rgb,
	hsv_color *hsv)
{
	real red = rgb->red * (1.0f / 65535.0f);
	real green = rgb->green * (1.0f / 65535.0f);
	real blue = rgb->blue * (1.0f / 65535.0f);
	real maximum = MAX(red, MAX(green, blue));
	real delta = maximum - MIN(red, MIN(green, blue));
	real hue;
	real saturation;

	match_assert(THIS_FILE, 2130, hsv);
	match_assert(THIS_FILE, 2131, rgb!=(rgb_color *)hsv);

	saturation = maximum == 0.0f ? 0.0f : delta / maximum;

	if (saturation == 0.0f)
	{
		hue = 0.0f;
	}
	else
	{
		if (red == maximum)
		{
			hue = (green - blue) / delta;
		}
		else if (green == maximum)
		{
			hue = (blue - red) / delta + 2.0f;
		}
		else
		{
			hue = (red - green) / delta + 4.0f;
		}

		hue *= 1.0f / 6.0f;
		if (hue < 0.0f)
		{
			hue += 1.0f;
		}
	}

	hsv->hue = (unsigned short)(hue * 65536.0f);
	hsv->saturation = (unsigned short)(saturation * 65535.0f);
	hsv->value = (unsigned short)(maximum * 65535.0f);

	return hsv;
}

rgb_color *hsv_color_to_rgb_color(
	hsv_color const *hsv,
	rgb_color *rgb)
{
	real hue = 6.0f * (hsv->hue * (1.0f / 65536.0f));
	real saturation = hsv->saturation * (1.0f / 65535.0f);
	real value = hsv->value * (1.0f / 65535.0f);
	real red;
	real green;
	real blue;

	match_assert(THIS_FILE, 2182, rgb);
	match_assert(THIS_FILE, 2184, rgb!=(rgb_color *)hsv);

	if (saturation == 0.0f)
	{
		red = green = blue = value;
	}
	else
	{
		long sextant = FAST_FLOOR(hue);
		real fraction;
		real p;
		real q;
		real t;

		fraction = hue - sextant;
		p = (1.0f - saturation) * value;
		q = (1.0f - saturation * fraction) * value;
		t = (1.0f - (1.0f - fraction) * saturation) * value;

		switch (sextant)
		{
		case 0: red = value; green = t; blue = p; break;
		case 1: red = q; green = value; blue = p; break;
		case 2: red = p; green = value; blue = t; break;
		case 3: red = p; green = q; blue = value; break;
		case 4: red = t; green = p; blue = value; break;
		case 5: red = value; green = p; blue = q; break;
		}
	}

	rgb->red = (unsigned short)(red * 65535.0f);
	rgb->green = (unsigned short)(green * 65535.0f);
	rgb->blue = (unsigned short)(blue * 65535.0f);

	return rgb;
}

real_hsv_color *real_rgb_color_to_real_hsv_color(
	real_rgb_color const *rgb,
	real_hsv_color *hsv)
{
	real maximum = MAX(rgb->red, MAX(rgb->green, rgb->blue));
	real delta = maximum - MIN(rgb->red, MIN(rgb->green, rgb->blue));

	match_assert(THIS_FILE, 2226, hsv);
	match_assert(THIS_FILE, 2227, rgb!=(real_rgb_color *)hsv);

	hsv->value = maximum;
	hsv->saturation = maximum == 0.0f ? 0.0f : delta / maximum;

	if (hsv->saturation == 0.0f)
	{
		hsv->hue = 0.0f;
	}
	else
	{
		if (rgb->red == maximum)
		{
			hsv->hue = (rgb->green - rgb->blue) / delta;
		}
		else if (rgb->green == maximum)
		{
			hsv->hue = (rgb->blue - rgb->red) / delta + 2.0f;
		}
		else
		{
			hsv->hue = (rgb->red - rgb->green) / delta + 4.0f;
		}

		hsv->hue *= 1.0f / 6.0f;
		if (hsv->hue < 0.0f)
		{
			hsv->hue += 1.0f;
		}
	}

	return hsv;
}

real_rgb_color *real_hsv_color_to_real_rgb_color(
	real_hsv_color const *hsv,
	real_rgb_color *rgb)
{
	real hue = hsv->hue * 6.0f;

	match_assert(THIS_FILE, 2271, rgb);
	match_assert(THIS_FILE, 2273, rgb!=(real_rgb_color *)hsv);

	if (hsv->saturation == 0.0f)
	{
		rgb->red = rgb->green = rgb->blue = hsv->value;
	}
	else
	{
		long sextant = FAST_FLOOR(hue);
		real fraction;
		real p;
		real q;
		real t;

		fraction = hue - sextant;
		p = (1.0f - hsv->saturation) * hsv->value;
		q = (1.0f - fraction * hsv->saturation) * hsv->value;
		t = (1.0f - (1.0f - fraction) * hsv->saturation) * hsv->value;

		switch (sextant)
		{
		case 0: rgb->red = hsv->value; rgb->green = t; rgb->blue = p; break;
		case 1: rgb->red = q; rgb->green = hsv->value; rgb->blue = p; break;
		case 2: rgb->red = p; rgb->green = hsv->value; rgb->blue = t; break;
		case 3: rgb->red = p; rgb->green = q; rgb->blue = hsv->value; break;
		case 4: rgb->red = t; rgb->green = p; rgb->blue = hsv->value; break;
		case 5: rgb->red = hsv->value; rgb->green = p; rgb->blue = q; break;
		}
	}

	return rgb;
}

real_argb_color *argb_color_to_real_argb_color(
	argb_color const *color,
	real_argb_color *real_color)
{
	real_color->alpha = color->alpha * one_over_unsigned_short_maximum;
	real_color->red = color->red * one_over_unsigned_short_maximum;
	real_color->green = color->green * one_over_unsigned_short_maximum;
	real_color->blue = color->blue * one_over_unsigned_short_maximum;

	return real_color;
}

real_rgb_color *rgb_color_to_real_rgb_color(
	rgb_color const *color,
	real_rgb_color *real_color)
{
	real_color->red = color->red * one_over_unsigned_short_maximum;
	real_color->green = color->green * one_over_unsigned_short_maximum;
	real_color->blue = color->blue * one_over_unsigned_short_maximum;

	return real_color;
}

real_argb_color *pixel32_to_real_argb_color(
	pixel32 pixel,
	real_argb_color *color)
{
	color->alpha = PIXEL32_ALPHA(pixel) * (1.0f / 255.0f);
	color->red = PIXEL32_RED(pixel) * (1.0f / 255.0f);
	color->green = PIXEL32_GREEN(pixel) * (1.0f / 255.0f);
	color->blue = PIXEL32_BLUE(pixel) * (1.0f / 255.0f);

	return color;
}

real_rgb_color *pixel32_to_real_rgb_color(
	pixel32 pixel,
	real_rgb_color *color)
{
	color->red = PIXEL32_RED(pixel) * (1.0f / 255.0f);
	color->green = PIXEL32_GREEN(pixel) * (1.0f / 255.0f);
	color->blue = PIXEL32_BLUE(pixel) * (1.0f / 255.0f);

	return color;
}

real_rgb_color *rgb_colors_interpolate(
	real_rgb_color *rgb_result,
	unsigned long flags,
	real_rgb_color const *rgb_lower_bound,
	real_rgb_color const *rgb_upper_bound,
	real fraction)
{
	real inverse_fraction = 1.0f - fraction;

	match_assert_valid_real_rgb_color(THIS_FILE, 2361, rgb_lower_bound);
	match_assert_valid_real_rgb_color(THIS_FILE, 2362, rgb_upper_bound);

	if (TEST_FLAG(flags, _color_interpolate_in_hsv_space_bit))
	{
		real_hsv_color lower;
		real_hsv_color upper;
		real_hsv_color result;

		real_rgb_color_to_real_hsv_color(rgb_lower_bound, &lower);
		real_rgb_color_to_real_hsv_color(rgb_upper_bound, &upper);

		if ((fabs(lower.hue - upper.hue) > 0.5) != TEST_FLAG(flags, _color_interpolate_along_longer_hue_path_bit))
		{
			if (lower.hue < upper.hue)
			{
				lower.hue += 1.0f;
			}
			else
			{
				upper.hue += 1.0f;
			}
		}

		result.hue = inverse_fraction * lower.hue + fraction * upper.hue;
		if (result.hue > 1.0f)
		{
			result.hue -= 1.0f;
		}
		result.saturation = inverse_fraction * lower.saturation + fraction * upper.saturation;
		result.value = inverse_fraction * lower.value + fraction * upper.value;

		real_hsv_color_to_real_rgb_color(&result, rgb_result);
	}
	else
	{
		rgb_result->red = inverse_fraction * rgb_lower_bound->red + fraction * rgb_upper_bound->red;
		rgb_result->green = inverse_fraction * rgb_lower_bound->green + fraction * rgb_upper_bound->green;
		rgb_result->blue = inverse_fraction * rgb_lower_bound->blue + fraction * rgb_upper_bound->blue;
	}

	match_assert_valid_real_rgb_color(THIS_FILE, 2397, rgb_result);

	return rgb_result;
}

real_rgb_color *rgb_colors_interpolate_and_scale(
	real_rgb_color *rgb_result,
	unsigned long flags,
	real_argb_color const *lower_bound,
	real_argb_color const *upper_bound,
	real_rgb_color const *rgb_scale,
	real fraction)
{
	rgb_colors_interpolate(rgb_result, flags, &lower_bound->rgb, &upper_bound->rgb, fraction);

	if (rgb_scale)
	{
		match_assert_valid_real_rgb_color(THIS_FILE, 2414, rgb_scale);

		if (!(lower_bound->alpha > 0.0001f) && !(upper_bound->alpha > 0.0001f))
		{
			rgb_result->red *= rgb_scale->red;
			rgb_result->green *= rgb_scale->green;
			rgb_result->blue *= rgb_scale->blue;
		}
		else
		{
			real alpha = (1.0f - fraction) * lower_bound->alpha + fraction * upper_bound->alpha;
			real inverse_alpha = 1.0f - alpha;

			rgb_result->red = alpha * rgb_result->red + inverse_alpha * rgb_scale->red;
			rgb_result->green = alpha * rgb_result->green + inverse_alpha * rgb_scale->green;
			rgb_result->blue = alpha * rgb_result->blue + inverse_alpha * rgb_scale->blue;
		}
	}

	match_assert_valid_real_rgb_color(THIS_FILE, 2434, rgb_result);

	return rgb_result;
}
