/*
BITMAP_GROUP.C
*/

/* ---------- headers */

#include <stdio.h>
#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bitmaps/bitmap_group.h"
#include "cache/xbox_texture_cache.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\bitmaps\\bitmap_group.c"

/* ---------- prototypes */

static boolean postprocess_bitmap(void *element, boolean for_editing);
static void delete_bitmap(struct tag_block *block, long element_index);
static boolean postprocess_bitmap_group(long tag_index, boolean for_editing);

/* ---------- globals */

extern boolean find_all_fucked_up_shit;

TAG_REFERENCE_DEFINITION(global_bitmap_reference, BITMAP_GROUP_TAG);
TAG_REFERENCE_DEFINITION(global_bitmap_reference_optional, BITMAP_GROUP_TAG);

TAG_ENUM(bitmap_data_type_enum, NUMBER_OF_BITMAP_TYPES)
{
	"2D texture",
	"3D texture",
	"cube map"
};

TAG_ENUM(bitmap_data_format_enum, NUMBER_OF_BITMAP_FORMATS)
{
	"a8",
	"y8",
	"ay8",
	"a8y8",
	"unused1",
	"unused2",
	"r5g6b5",
	"unused3",
	"a1r5g5b5",
	"a4r4g4b4",
	"x8r8g8b8",
	"a8r8g8b8",
	"unused4",
	"unused5",
	"dxt1",
	"dxt3",
	"dxt5",
	"p8-bump"
};

TAG_FLAGS(bitmap_data_flags, 6)
{
	"power of two dimensions",
	"compressed",
	"palettized",
	"swizzled",
	"linear",
	"v16u16"
};

TAG_BLOCK(bitmap_data_block, 2048, sizeof(struct bitmap_data), postprocess_bitmap, NULL, delete_bitmap, NULL)
{
	{ _field_tag, "signature*" },
	{ _field_short_integer, "width*:pixels" },
	{ _field_short_integer, "height*:pixels" },
	{ _field_short_integer, "depth*:pixels#depth is 1 for 2D textures and cube maps" },
	{ _field_enum, "type*#determines bitmap 'geometry'", &bitmap_data_type_enum },
	{ _field_enum, "format*#determines how pixels are represented internally", &bitmap_data_format_enum },
	{ _field_word_flags, "flags*", &bitmap_data_flags },
	{ _field_point2d, "registration point*" },
	{ _field_short_integer, "mipmap count*" },
	FIELD_PAD(2),
	{ _field_long_integer, "pixels offset*" },
	FIELD_PAD(4),
	FIELD_PAD(4),
	FIELD_PAD(4),
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

TAG_BLOCK(bitmap_group_sprite_block, 64, sizeof(struct bitmap_group_sprite), NULL, NULL, NULL, NULL)
{
	{ _field_short_integer, "bitmap index*" },
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_real, "left*" },
	{ _field_real, "right*" },
	{ _field_real, "top*" },
	{ _field_real, "bottom*" },
	{ _field_real_point2d, "registration point*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(bitmap_group_sequence_block, 256, sizeof(struct bitmap_group_sequence), NULL, NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_short_integer, "first bitmap index*" },
	{ _field_short_integer, "bitmap count*" },
	FIELD_PAD(16),
	{ _field_block, "sprites*", &bitmap_group_sprite_block },
	FIELD_TERMINATOR
};

TAG_DATA_DEFINITION(color_plate_data, 1, 16 * MEG, NULL);
TAG_DATA_DEFINITION(bitmap_pixel_data, 1, 16 * MEG, NULL);

TAG_ENUM(bitmap_group_type_enum, NUMBER_OF_BITMAP_GROUP_TYPES)
{
	"2D textures",
	"3D textures",
	"cube maps",
	"sprites",
	"interface bitmaps"
};

TAG_ENUM(bitmap_group_usage_enum, NUMBER_OF_BITMAP_GROUP_USAGES)
{
	"alpha-blend",
	"default",
	"height map",
	"detail map",
	"light map",
	"vector map"
};

TAG_ENUM(bitmap_group_format_enum, NUMBER_OF_BITMAP_GROUP_FORMATS)
{
	"compressed with color-key transparency",
	"compressed with explicit alpha",
	"compressed with interpolated alpha",
	"16-bit color",
	"32-bit color",
	"monochrome"
};

TAG_FLAGS(bitmap_group_flags, k_bitmap_group_flag_count)
{
	"enable diffusion dithering",
	"disable height map compression",
	"uniform sprite sequences",
	"filthy sprite bug fix"
};

TAG_ENUM(bitmap_group_sprite_budget_enum, NUMBER_OF_BITMAP_GROUP_SPRITE_BUDGETS)
{
	"32x32",
	"64x64",
	"128x128",
	"256x256",
	"512x512"
};

TAG_ENUM(bitmap_group_sprite_usage_enum, NUMBER_OF_BITMAP_GROUP_SPRITE_USAGES)
{
	"blend/add/subtract/max",
	"multiply/min",
	"double multiply"
};

TAG_GROUP(bitmap, BITMAP_GROUP_TAG, 7, sizeof(struct bitmap_group), 8, NONE, postprocess_bitmap_group)
{
	FIELD_CUSTOM('bshw'),
	FIELD_EXPLANATION("type",
		"Type controls bitmap 'geometry'. All dimensions must be a power of two except for SPRITES and INTERFACE BITMAPS:\n"
		"\n"
		"* 2D TEXTURES: Ordinary, 2D textures will be generated.\n"
		"* 3D TEXTURES: Volume textures will be generated from each sequence of 2D texture 'slices'.\n"
		"* CUBE MAPS: Cube maps will be generated from each consecutive set of six 2D textures in each sequence, all faces of a cube map must be square and the same size.\n"
		"* SPRITES: Sprite texture pages will be generated.\n"
		"* INTERFACE BITMAPS: Similar to 2D TEXTURES, but without mipmaps and without the power of two restriction."),
	{ _field_enum, "type", &bitmap_group_type_enum },
	FIELD_EXPLANATION("format", "Format controls how pixels will be stored internally:\n"
		"\n"
		"* COMPRESSED WITH COLOR-KEY TRANSPARENCY: DXT1 compression, uses 4 bits per pixel. 4x4 blocks of pixels are reduced to 2 colors and interpolated, alpha channel uses color-key transparency instead of alpha from the plate (all zero-alpha pixels also have zero-color).\n"
		"* COMPRESSED WITH EXPLICIT ALPHA: DXT2/3 compression, uses 8 bits per pixel. Same as DXT1 without the color key transparency, alpha channel uses alpha from plate quantized down to 4 bits per pixel.\n"
		"* COMPRESSED WITH INTERPOLATED ALPHA: DXT4/5 compression, uses 8 bits per pixel. Same as DXT2/3, except alpha is smoother. Better for smooth alpha gradients, worse for noisy alpha.\n"
		"* 16-BIT COLOR: Uses 16 bits per pixel. Depending on the alpha channel, bitmaps are quantized to either r5g6b5 (no alpha), a1r5g5b5 (1-bit alpha), or a4r4g4b4 (>1-bit alpha).\n"
		"* 32-BIT COLOR: Uses 32 bits per pixel. Very high quality, can have alpha at no added cost. This format takes up the most memory, however. Bitmap formats are x8r8g8b8 and a8r8g8b.\n"
		"* MONOCHROME: Uses either 8 or 16 bits per pixel. Bitmap formats are a8 (alpha), y8 (intensity), ay8 (combined alpha-intensity) and a8y8 (separate alpha-intensity).\n"
		"\n"
		"Note: Height maps (a.k.a. bump maps) should use 32-bit color; this is internally converted to a palettized format which takes less memory."),
	{ _field_enum, "format", &bitmap_group_format_enum },
	FIELD_EXPLANATION("usage", "Usage controls how mipmaps are generated:\n"
		"\n"
		"* ALPHA BLEND: Pixels with zero alpha are ignored in mipmaps, to prevent bleeding the transparent color.\n"
		"* DEFAULT: Downsampling works normally, as in Photoshop.\n"
		"* HEIGHT MAP: The bitmap (normally grayscale) is a height map which gets converted to a bump map. Uses <bump height> below. Alpha is passed through unmodified.\n"
		"* DETAIL MAP: Mipmap color fades to gray, controlled by <detail fade factor> below. Alpha fades to white.\n"
		"* LIGHT MAP: Generates no mipmaps. Do not use!\n"
		"* VECTOR MAP: Used mostly for special effects; pixels are treated as XYZ vectors and normalized after downsampling. Alpha is passed through unmodified."),
	{ _field_enum, "usage", &bitmap_group_usage_enum },
	{ _field_word_flags, "flags", &bitmap_group_flags },
	FIELD_EXPLANATION("post-processing", "These properties control how mipmaps are post-processed."),
	{ _field_real_fraction, "detail fade factor:[0,1]#0 means fade to gray by last mipmap, 1 means fade to gray by first mipmap" },
	{ _field_real_fraction, "sharpen amount:[0,1]#sharpens mipmap after downsampling" },
	{ _field_real_fraction, "bump height:repeats#the apparent height of the bump map above the triangle it is textured onto, in texture repeats (i.e., 1.0 would be as high as the texture is wide)" },
	FIELD_EXPLANATION("sprite processing",
		"When creating a sprite group, specify the number and size of textures that the group is allowed to occupy. During importing, you'll receive feedback about how well the alloted space was used."),
	{ _field_enum, "sprite budget size", &bitmap_group_sprite_budget_enum },
	{ _field_short_integer, "sprite budget count" },
	FIELD_EXPLANATION("color plate", "The original TIFF file used to import the bitmap group."),
	{ _field_short_integer, "color plate width*:pixels" },
	{ _field_short_integer, "color plate height*:pixels" },
	{ _field_data, "compressed color plate data*", &color_plate_data },
	FIELD_EXPLANATION("processed pixel data", "Pixel data after being processed by the tool."),
	{ _field_data, "processed pixel data*", &bitmap_pixel_data },
	FIELD_EXPLANATION("miscellaneous", ""),
	{ _field_real, "blur filter size:[0,10] pixels#blurs the bitmap before generating mipmaps" },
	{ _field_real, "alpha bias:[-1,1]#affects alpha mipmap generation" },
	{ _field_short_integer, "mipmap count:levels#0 defaults to all levels" },
	FIELD_EXPLANATION("...more sprite processing", "Sprite usage controls the background color of sprite plates."),
	{ _field_enum, "sprite usage", &bitmap_group_sprite_usage_enum },
	{ _field_short_integer, "sprite spacing*" },
	FIELD_PAD(2),
	{ _field_block, "sequences*", &bitmap_group_sequence_block },
	{ _field_block, "bitmaps*", &bitmap_data_block },
	FIELD_TERMINATOR
};

/* ---------- public code */

struct bitmap_data *bitmap_group_try_and_get_bitmap(
	long bitmap_group_index,
	short bitmap_index)
{
	struct bitmap_group *group = bitmap_group_get(bitmap_group_index);
	struct bitmap_data *bitmap = NULL;

	if (group && VALID_INDEX(bitmap_index, group->bitmaps.count))
	{
		bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, struct bitmap_data);
	}

	return bitmap;
}

struct bitmap_data *bitmap_group_get_bitmap_from_sequence(
	long bitmap_group_index,
	short sequence_index,
	short frame_index)
{
	struct bitmap_data *bitmap = NULL;

	if (bitmap_group_index != NONE)
	{
		struct bitmap_group *group;

		match_assert(THIS_FILE, 678, sequence_index>=0 && frame_index>=0);

		group = bitmap_group_get(bitmap_group_index);
		if (group)
		{
			short bitmap_index = NONE;

			if (group->sequences.count > 0)
			{
				struct bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&group->sequences, sequence_index % group->sequences.count, struct bitmap_group_sequence);

				if (sequence->bitmap_count > 0)
				{
					bitmap_index = sequence->first_bitmap_index + frame_index % sequence->bitmap_count;
				}
				else if (sequence->sprites.count != 0)
				{
					struct bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, frame_index, struct bitmap_group_sprite);

					bitmap_index = sprite->bitmap_index;
				}
			}

			if (bitmap_index == NONE)
			{
				bitmap_index = frame_index;
			}

			if (VALID_INDEX(bitmap_index, group->bitmaps.count))
			{
				bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, struct bitmap_data);
			}
		}
	}

	return bitmap;
}

short bitmap_group_add_bitmap(
	struct bitmap_group *group,
	short width,
	short height,
	short depth,
	short type,
	short format,
	short mipmap_count)
{
	struct bitmap_data fake_bitmap;
	long pixels_offset = 0;
	short new_bitmap_index = NONE;
	boolean success = TRUE;

	match_assert(THIS_FILE, 731, group);

	fake_bitmap.signature = BITMAP_SIGNATURE;
	fake_bitmap.width = width;
	fake_bitmap.height = height;
	fake_bitmap.depth = depth;
	fake_bitmap.type = type;
	fake_bitmap.format = format;
	fake_bitmap.flags = 0;
	fake_bitmap.registration_point.y = 0;
	fake_bitmap.registration_point.x = 0;
	fake_bitmap.mipmap_count = mipmap_count;
	fake_bitmap.pixels_offset = 0;
	fake_bitmap.hardware_format = NULL;
	fake_bitmap.base_address = NULL;

	if (group->type == _bitmap_group_type_interface_bitmaps)
	{
		SET_FLAG(fake_bitmap.flags, _bitmap_linear_bit, TRUE);
	}
	else if ((width & (width - 1)) || (height & (height - 1)) || (depth & (depth - 1)))
	{
		fprintf(stdout, "skipping bitmap with non-power-of-two dimensions (#%dx#%d#%d)\r\n", width, height, depth);
		fflush(stdout);
		success = FALSE;
	}
	else if (group->type == _bitmap_group_type_cube_maps)
	{
		if (width == height)
		{
			SET_FLAG(fake_bitmap.flags, _bitmap_has_power_of_two_dimensions_bit, TRUE);
		}
		else
		{
			fprintf(stdout, "skipping cube map with non-square faces (#%dx#%d)\r\n", width, height);
			fflush(stdout);
			success = FALSE;
		}
	}
	else
	{
		SET_FLAG(fake_bitmap.flags, _bitmap_has_power_of_two_dimensions_bit, TRUE);
	}

	if (success)
	{
		if (format >= _bitmap_format_dxt1 && format <= _bitmap_format_dxt5)
		{
			SET_FLAG(fake_bitmap.flags, _bitmap_compressed_bit, TRUE);
		}

		if (format == _bitmap_format_p8_bump)
		{
			SET_FLAG(fake_bitmap.flags, _bitmap_palettized_bit, TRUE);
		}

		if (group->type != _bitmap_group_type_cube_maps || width == height)
		{
			if (TEST_FLAG(fake_bitmap.flags, _bitmap_has_power_of_two_dimensions_bit) || group->type == _bitmap_group_type_interface_bitmaps)
			{
				long bitmap_count = group->bitmaps.count;
				long pixel_data_size = bitmap_get_pixel_data_size(&fake_bitmap);

				if (tag_block_resize(&group->bitmaps, group->bitmaps.count + 1)
					&& tag_data_resize(&group->pixel_data, group->pixel_data.size + pixel_data_size))
				{
					struct bitmap_data *previous_bitmap = NULL;
					struct bitmap_data *new_bitmap;
					short bitmap_index;

					for (bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
					{
						struct bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, struct bitmap_data);

						if (bitmap->base_address)
						{
							match_assert(THIS_FILE, 845, !bitmap->hardware_format);
							bitmap->base_address = bitmap->pixels_offset + (byte *)group->pixel_data.address;
							match_assert(THIS_FILE, 850, (byte*)bitmap->base_address>=(byte*)group->pixel_data.address);
							match_assert(THIS_FILE, 852, (byte*)bitmap->base_address + bitmap_get_pixel_data_size(bitmap) <= (byte*)group->pixel_data.address + group->pixel_data.size);

							if (previous_bitmap)
							{
								long space_between = bitmap->pixels_offset - previous_bitmap->pixels_offset - bitmap_get_pixel_data_size(previous_bitmap);

								match_assert(THIS_FILE, 859, space_between>=0);

								if (space_between)
								{
									error(_error_silent, "### WARNING bitmap group pixel data isn't tight");
								}
							}

							previous_bitmap = bitmap;
							pixels_offset = bitmap->pixels_offset + bitmap_get_pixel_data_size(bitmap);
						}
					}

					new_bitmap_index = bitmap_count;

					new_bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, new_bitmap_index, struct bitmap_data);
					match_assert(THIS_FILE, 881, new_bitmap);

					csmemcpy(new_bitmap, &fake_bitmap, sizeof(struct bitmap_data));
					new_bitmap->pixels_offset = pixels_offset;
					new_bitmap->base_address = (byte *)group->pixel_data.address + pixels_offset;
					csmemset(new_bitmap->base_address, 0, pixel_data_size);
				}
				else
				{
					error(_error_silent, "### ERROR failed to add bitmap to group (tag resize failed)");
					tag_block_resize(&group->bitmaps, bitmap_count);
				}
			}
			else
			{
				fprintf(stdout, "skipping bitmap with non power-of-two dimensions (#%dx#%d)\r\n", width, height);
				fflush(stdout);
			}
		}
		else
		{
			fprintf(stdout, "skipping cube map with non-square faces (#%dx#%d)\r\n", width, height);
			fflush(stdout);
		}
	}

	return new_bitmap_index;
}

/* ---------- private code */

static boolean postprocess_bitmap(
	void *element,
	boolean for_editing)
{
	return TRUE;
}

static void delete_bitmap(
	struct tag_block *block,
	long element_index)
{
	bitmap_delete(TAG_BLOCK_GET_ELEMENT(block, element_index, struct bitmap_data));
}

static boolean postprocess_bitmap_group(
	long tag_index,
	boolean for_editing)
{
	struct bitmap_group *group = bitmap_group_get(tag_index);
	boolean success = TRUE;
	short bitmap_index;
	short sequence_index;

	for (bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
	{
		struct bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, struct bitmap_data);

		if (group->type == _bitmap_group_type_interface_bitmaps)
		{
			SET_FLAG(bitmap->flags, _bitmap_linear_bit, TRUE);
		}

		if (bitmap_verify(bitmap, FALSE))
		{
			texture_cache_bitmap_new(tag_index, bitmap);
		}
		else
		{
			success = FALSE;
		}
	}

	for (sequence_index = 0; sequence_index < group->sequences.count; sequence_index++)
	{
		struct bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&group->sequences, sequence_index, struct bitmap_group_sequence);
		struct bitmap_group_sequence *next_sequence = sequence_index < group->sequences.count - 1 ?
			TAG_BLOCK_GET_ELEMENT(&group->sequences, sequence_index + 1, struct bitmap_group_sequence) : NULL;

		if (group->type == _bitmap_group_type_sprites && (sequence->first_bitmap_index || sequence->bitmap_count))
		{
			TAG_BLOCK_GET_ELEMENT(&group->sequences, sequence_index, struct bitmap_group_sequence)->first_bitmap_index = 0;
			TAG_BLOCK_GET_ELEMENT(&group->sequences, sequence_index, struct bitmap_group_sequence)->bitmap_count = 0;
		}
	}

	if (group->sequences.count > 0)
	{
		struct bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&group->sequences, group->sequences.count - 1, struct bitmap_group_sequence);

		if (!sequence->bitmap_count && !sequence->sprites.count)
		{
			if (!tag_block_resize(&group->sequences, group->sequences.count - 1))
			{
				error(_error_immediate, "### FATAL_ERROR failed to fix bitmap group '%s'", tag_get_name(tag_index));
				success = FALSE;
			}
		}
	}

	if (find_all_fucked_up_shit)
	{
		for (bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
		{
			struct bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, struct bitmap_data);

			if (bitmap->format == _bitmap_format_a8y8)
			{
				error(_error_silent, "!!MUST BE FIXED: bitmap #%d of group '%s' has a8y8 format", bitmap_index, tag_get_name(tag_index));
			}

			if (TEST_FLAG(bitmap->flags, _bitmap_linear_bit)
				&& !(bitmap->width & (bitmap->width - 1))
				&& !(bitmap->height & (bitmap->height - 1)))
			{
				error(_error_silent, "!!MUST BE FIXED: bitmap #%d of group '%s' is linear and power-of-two", bitmap_index, tag_get_name(tag_index));
			}
		}

		if (group->bitmaps.count < 1)
		{
			error(_error_silent, "!!MUST BE FIXED: ", "bitmap group '%s' has %d bitmaps", tag_get_name(tag_index), group->bitmaps.count);
		}

		if (group->sequences.count < 1)
		{
			error(_error_silent, "!!MUST BE FIXED: ", "bitmap group '%s' has %d sequences", tag_get_name(tag_index), group->sequences.count);
		}

		for (sequence_index = 0; sequence_index < group->sequences.count; sequence_index++)
		{
			struct bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&group->sequences, sequence_index, struct bitmap_group_sequence);
			struct bitmap_group_sequence *next_sequence = sequence_index < group->sequences.count - 1 ?
				TAG_BLOCK_GET_ELEMENT(&group->sequences, sequence_index + 1, struct bitmap_group_sequence) : NULL;

			if (group->type == _bitmap_group_type_sprites)
			{
				if (sequence->first_bitmap_index || sequence->bitmap_count)
				{
					error(_error_silent, "!!MUST BE FIXED: bitmap group '%s' (type=%d) sequence #%d doesn't know it's a sprite sequence",
						tag_get_name(tag_index), group->type, sequence_index);
				}
			}
			else
			{
				if (sequence->first_bitmap_index < 0
					|| sequence->first_bitmap_index >= group->bitmaps.count
					|| sequence->bitmap_count < 1
					|| sequence->first_bitmap_index + sequence->bitmap_count > group->bitmaps.count
					|| (sequence_index == 0 && sequence->first_bitmap_index != 0)
					|| (next_sequence && next_sequence->first_bitmap_index != sequence->first_bitmap_index + sequence->bitmap_count))
				{
					error(_error_silent, "!!MUST BE FIXED: bitmap group '%s' sequence #%d references bitmaps [#%d..#%d]",
						tag_get_name(tag_index), sequence_index, sequence->first_bitmap_index, sequence->first_bitmap_index + sequence->bitmap_count);
				}
			}

			if (group->type == _bitmap_group_type_sprites)
			{
				if (sequence->sprites.count < 1)
				{
					error(_error_silent, "!!MUST BE FIXED: bitmap group '%s' sequence #%d has %d sprites",
						tag_get_name(tag_index), sequence_index, sequence->sprites.count);
				}
				else
				{
					short sprite_index;

					for (sprite_index = 0; sprite_index < sequence->sprites.count; sprite_index++)
					{
						struct bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, sprite_index, struct bitmap_group_sprite);

						if (sprite->bitmap_index < 0 || sprite->bitmap_index >= group->bitmaps.count)
						{
							error(_error_silent, "!!MUST BE FIXED: bitmap group '%s' sequence #%d sprite #%d references bitmap #%d",
								tag_get_name(tag_index), sequence_index, sprite_index, sprite->bitmap_index);
						}
					}
				}
			}
			else if (sequence->sprites.count > 0)
			{
				error(_error_silent, "!!MUST BE FIXED: bitmap group '%s' (type=%d) sequence #%d has %d sprites",
					tag_get_name(tag_index), group->type, sequence_index, sequence->sprites.count);
			}
		}
	}

	return success;
}
