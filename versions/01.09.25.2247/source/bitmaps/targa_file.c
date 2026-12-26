/*
TARGA_FILE.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/targa_file.h"
#include "tag_files/files.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\bitmaps\\targa_file.c"

enum
{
	_targa_image_type_true_color = 2
};

/* ---------- types */

struct targa_header
{
	byte id_length;
	byte colormap_type;
	byte image_type;
	byte colormap_specification[5];
	unsigned short x_origin;
	unsigned short y_origin;
	unsigned short image_width;
	unsigned short image_height;
	byte pixel_depth;
	byte image_descriptor;
};

/* ---------- public code */

char const *targa_export(
	struct file_reference *file,
	struct bitmap_data *bitmap)
{
	char const *error = NULL;

	match_assert(THIS_FILE, 36, file);
	match_assert(THIS_FILE, 37, bitmap);
	match_assert(THIS_FILE, 38, bitmap->type==_bitmap_type_2d);
	match_assert(THIS_FILE, 39, bitmap->format==_bitmap_format_x8r8g8b8);

	if (file_create(file) && file_open(file, 2))
	{
		struct targa_header header;

		csmemset(&header, 0, sizeof(header));
		header.id_length = 0;
		header.colormap_type = 0;
		header.image_type = _targa_image_type_true_color;
		header.x_origin = 0;
		header.y_origin = 0;
		header.image_width = bitmap->width;
		header.image_height = bitmap->height;
		header.pixel_depth = 32;
		header.image_descriptor = 0x28;

		if (file_write(file, sizeof(header), &header))
		{
			long row_size = bitmap->width * sizeof(unsigned long);
			long y;

			for (y = 0; y < bitmap->height; y++)
			{
				void const *pixels = bitmap_2d_address(bitmap, 0, (short)y, 0);

				match_assert(THIS_FILE, 67, pixels);

				if (!file_write(file, row_size, pixels))
				{
					error = "couldn't write row";
					break;
				}
			}
		}
		else
		{
			error = "couldn't write header";
		}

		file_close(file);
	}
	else
	{
		error = "couldn't open file";
	}

	return error;
}
