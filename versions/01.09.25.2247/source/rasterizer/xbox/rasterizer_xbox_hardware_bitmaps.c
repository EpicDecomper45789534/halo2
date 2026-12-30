/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bitmaps/bitmaps.h"
#include "cache/xbox_texture_cache.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_swizzle.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_hardware_bitmaps.c"

/* ---------- prototypes */

static void rasterizer_bitmap_2d_changed(struct bitmap_data *bitmap);
static void rasterizer_bitmap_3d_changed(struct bitmap_data *bitmap);
static void rasterizer_bitmap_cm_changed(struct bitmap_data *bitmap);

/* ---------- globals */

static D3DFORMAT const rasterizer_bitmap_format_table[NUMBER_OF_BITMAP_FORMATS] =
{
	D3DFMT_A8,
	D3DFMT_L8,
	D3DFMT_AL8,
	D3DFMT_A8L8,
	D3DFMT_UNKNOWN,
	D3DFMT_UNKNOWN,
	D3DFMT_R5G6B5,
	D3DFMT_UNKNOWN,
	D3DFMT_A1R5G5B5,
	D3DFMT_A4R4G4B4,
	D3DFMT_X8R8G8B8,
	D3DFMT_A8R8G8B8,
	D3DFMT_UNKNOWN,
	D3DFMT_UNKNOWN,
	D3DFMT_DXT1,
	D3DFMT_DXT2,
	D3DFMT_DXT4,
	D3DFMT_P8
};

static short const face_mapping_table[NUMBER_OF_CUBE_MAP_FACES] = { 0, 2, 1, 3, 4, 5 };

/* ---------- public code */

boolean rasterizer_bitmap_new(struct bitmap_data *bitmap)
{
	boolean success = TRUE;

	match_assert(THIS_FILE, 51, bitmap);
	match_assert(THIS_FILE, 52, TEST_FLAG(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit));

	bitmap->mipmap_count = rasterizer_xbox_bitmap_get_max_mipmap_count(bitmap);

	if (global_d3d_device)
	{
		switch (bitmap->type)
		{
		case _bitmap_type_2d:
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateTexture(global_d3d_device, bitmap->width, bitmap->height, bitmap->mipmap_count+1, 0, rasterizer_bitmap_format_table[bitmap->format], D3DPOOL_MANAGED, &(IDirect3DTexture8*)bitmap->hardware_format));
			break;
		case _bitmap_type_3d:
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateVolumeTexture(global_d3d_device, bitmap->width, bitmap->height, bitmap->depth, bitmap->mipmap_count+1, 0, rasterizer_bitmap_format_table[bitmap->format], D3DPOOL_MANAGED, &(IDirect3DVolumeTexture8*)bitmap->hardware_format));
			break;
		case _bitmap_type_cube_map:
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateCubeTexture(global_d3d_device, bitmap->width, bitmap->mipmap_count+1, 0, rasterizer_bitmap_format_table[bitmap->format], D3DPOOL_MANAGED, &(IDirect3DCubeTexture8*)bitmap->hardware_format));
			break;
		default:
			match_vassert(THIS_FILE, 91, FALSE, "### ERROR unsupported bitmap type");
			break;
		}

		if (!bitmap->hardware_format)
		{
			success = FALSE;
		}

		if (!success)
		{
			bitmap->hardware_format = NULL;
			error(_error_silent, "### ERROR failed to create bitmap hardware format");
		}
	}
	else
	{
		bitmap->hardware_format = NULL;
	}

	return success;
}

/* ---------- private code */

static void rasterizer_bitmap_2d_changed(struct bitmap_data *bitmap)
{
	boolean success = TRUE;

	match_assert(THIS_FILE, 141, bitmap);

	if (global_d3d_device && bitmap->base_address && bitmap->hardware_format)
	{
		short mipmap_index;

		for (mipmap_index = 0; success && mipmap_index <= bitmap->mipmap_count; mipmap_index++)
		{
			D3DLOCKED_RECT d3d_locked_rect;

			RASTERIZER_XBOX_CALL(IDirect3DTexture8_LockRect((IDirect3DTexture8*)bitmap->hardware_format, mipmap_index, &d3d_locked_rect, NULL, D3DLOCK_NOOVERWRITE));

			if (success && d3d_locked_rect.pBits)
			{
				void *address = bitmap_mipmap_address(bitmap, mipmap_index);
				void *bits = d3d_locked_rect.pBits;
				short width = bitmap_mipmap_get_width(bitmap, mipmap_index);
				short height = bitmap_mipmap_get_height(bitmap, mipmap_index);

				if (TEST_FLAG(bitmap->flags, _bitmap_compressed_bit))
				{
					csmemcpy(bits, address, bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index));
				}
				else
				{
					switch (bitmap_format_get_bits_per_pixel(bitmap->format) / 8)
					{
					case 1:
						rasterizer_xbox_bitmap_swizzle2d_byte(bits, address, width, height);
						break;
					case 2:
						rasterizer_xbox_bitmap_swizzle2d_word(bits, address, width, height);
						break;
					case 4:
						rasterizer_xbox_bitmap_swizzle2d_long(bits, address, width, height);
						break;
					default:
						match_vassert(THIS_FILE, 177, FALSE, "### ERROR uncompressed bitmap format does not have 1,2 or 4 bytes per pixel");
						break;
					}
				}

				RASTERIZER_XBOX_CALL(IDirect3DTexture8_UnlockRect((IDirect3DTexture8 *)bitmap->hardware_format, mipmap_index));
			}
			else
			{
				error(_error_silent, "### ERROR failed to lock surface");
				success = FALSE;
			}
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR failed to change bitmap hardware format");
	}
}

static void rasterizer_bitmap_3d_changed(struct bitmap_data *bitmap)
{
	boolean success = TRUE;

	match_assert(THIS_FILE, 203, bitmap);

	if (global_d3d_device && bitmap->base_address && bitmap->hardware_format)
	{
		short mipmap_index;

		for (mipmap_index = 0; success && mipmap_index <= bitmap->mipmap_count; mipmap_index++)
		{
			D3DLOCKED_BOX d3d_locked_box;

			RASTERIZER_XBOX_CALL(IDirect3DVolumeTexture8_LockBox((IDirect3DVolumeTexture8*)bitmap->hardware_format, mipmap_index, &d3d_locked_box, NULL, D3DLOCK_NOOVERWRITE));

			if (success && d3d_locked_box.pBits)
			{
				char *address = bitmap_mipmap_address(bitmap, mipmap_index);
				char *bits = d3d_locked_box.pBits;
				short width = bitmap_mipmap_get_width(bitmap, mipmap_index);
				short height = bitmap_mipmap_get_height(bitmap, mipmap_index);
				short depth = bitmap_mipmap_get_depth(bitmap, mipmap_index);

				if (TEST_FLAG(bitmap->flags, _bitmap_compressed_bit))
				{
					short slice_index;

					for (slice_index = 0; slice_index < depth; slice_index++)
					{
						long size = bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index) / depth;

						csmemcpy(bits, address, size);
						address += size;
						bits += d3d_locked_box.SlicePitch;
					}
				}
				else
				{
					switch (bitmap_format_get_bits_per_pixel(bitmap->format) / 8)
					{
					case 1:
						rasterizer_xbox_bitmap_swizzle3d_byte(bits, address, width, height, depth);
						break;
					case 2:
						rasterizer_xbox_bitmap_swizzle3d_word(bits, address, width, height, depth);
						break;
					case 4:
						rasterizer_xbox_bitmap_swizzle3d_long(bits, address, width, height, depth);
						break;
					default:
						match_vassert(THIS_FILE, 249, FALSE, "### ERROR uncompressed bitmap format does not have 1,2 or 4 bytes per pixel");
						break;
					}
				}

				RASTERIZER_XBOX_CALL(IDirect3DVolumeTexture8_UnlockBox((IDirect3DVolumeTexture8 *)bitmap->hardware_format, mipmap_index));
			}
			else
			{
				error(_error_silent, "### ERROR failed to lock surface");
				success = FALSE;
			}
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR failed to change bitmap hardware format");
	}
}

static void rasterizer_bitmap_cm_changed(struct bitmap_data *bitmap)
{
	boolean success = TRUE;

	match_assert(THIS_FILE, 276, bitmap);

	if (global_d3d_device && bitmap->base_address && bitmap->hardware_format)
	{
		short mipmap_index;

		for (mipmap_index = 0; success && mipmap_index <= bitmap->mipmap_count; mipmap_index++)
		{
			short face_index;

			for (face_index = 0; success && face_index < NUMBER_OF_CUBE_MAP_FACES; face_index++)
			{
				D3DLOCKED_RECT d3d_locked_rect;

				RASTERIZER_XBOX_CALL(IDirect3DCubeTexture8_LockRect((IDirect3DCubeTexture8*)bitmap->hardware_format, face_mapping_table[face_index], mipmap_index, &d3d_locked_rect, NULL, D3DLOCK_NOOVERWRITE));

				if (success && d3d_locked_rect.pBits)
				{
					void *address = bitmap_cube_map_address(bitmap, 0, 0, face_index, mipmap_index);
					void *bits = d3d_locked_rect.pBits;
					short width = bitmap_mipmap_get_width(bitmap, mipmap_index);
					short height = bitmap_mipmap_get_height(bitmap, mipmap_index);

					if (TEST_FLAG(bitmap->flags, _bitmap_compressed_bit))
					{
						csmemcpy(bits, address, bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index) / NUMBER_OF_CUBE_MAP_FACES);
					}
					else
					{
						switch (bitmap_format_get_bits_per_pixel(bitmap->format) / 8)
						{
						case 1:
							rasterizer_xbox_bitmap_swizzle2d_byte(bits, address, width, height);
							break;
						case 2:
							rasterizer_xbox_bitmap_swizzle2d_word(bits, address, width, height);
							break;
						case 4:
							rasterizer_xbox_bitmap_swizzle2d_long(bits, address, width, height);
							break;
						default:
							match_vassert(THIS_FILE, 319, FALSE, "### ERROR uncompressed bitmap format does not have 1,2 or 4 bytes per pixel");
							break;
						}
					}

					RASTERIZER_XBOX_CALL(IDirect3DCubeTexture8_UnlockRect((IDirect3DCubeTexture8 *)bitmap->hardware_format, face_mapping_table[face_index], mipmap_index));
				}
				else
				{
					error(_error_silent, "### ERROR failed to lock surface");
					success = FALSE;
				}
			}
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR failed to change bitmap hardware format");
	}
}

/* ---------- public code */

void rasterizer_bitmap_delete(struct bitmap_data *bitmap)
{
	texture_cache_bitmap_delete(bitmap);

	if (bitmap && bitmap->hardware_format)
	{
		IDirect3DBaseTexture8_Release((IDirect3DBaseTexture8 *)bitmap->hardware_format);
		bitmap->hardware_format = NULL;
	}
}

void rasterizer_bitmap_changed(struct bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 112, bitmap);

	rasterizer_globals.current_lock_operation = 1;

	switch (bitmap->type)
	{
	case _bitmap_type_2d:
		rasterizer_bitmap_2d_changed(bitmap);
		break;
	case _bitmap_type_3d:
		rasterizer_bitmap_3d_changed(bitmap);
		break;
	case _bitmap_type_cube_map:
		rasterizer_bitmap_cm_changed(bitmap);
		break;
	default:
		match_vassert(THIS_FILE, 128, FALSE, "### ERROR unsupported bitmap type");
		break;
	}

	rasterizer_globals.current_lock_operation = 0;
}
