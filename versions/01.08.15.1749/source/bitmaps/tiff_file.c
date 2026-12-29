/*
TIFF_FILE.C
*/

/* ---------- headers */

#include <stdio.h>
#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/tiff_file.h"
#define USE_PROTOTYPES 1
#include "bitmaps/libtiff/tiffio.h"
#include "tag_files/files.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\bitmaps\\tiff_file.c"

enum
{
	MAXIMUM_TIFF_DIMENSION = 30000,
	TIFF_FULL_PATH_FLAGS = 0xD
};

/* ---------- public code */

boolean tiff_get_bounds(
	struct file_reference *file,
	long *width,
	long *height)
{
	boolean result = FALSE;
	char name[256];
	TIFF *tiff = TIFFOpen(file_reference_get_name(file, TIFF_FULL_PATH_FLAGS, name), "r");

	if (tiff)
	{
		TIFFGetField(tiff, TIFFTAG_IMAGEWIDTH, width);
		TIFFGetField(tiff, TIFFTAG_IMAGELENGTH, height);
		TIFFClose(tiff);
		result = TRUE;
	}

	return result;
}

char const *tiff_export(
	struct file_reference *file,
	struct bitmap_data *bitmap)
{
	char const *error = NULL;
	short export_format;
	short photometric;
	short samples_per_pixel;
	char name[256];
	TIFF *tiff;

	switch (bitmap->format)
	{
	case _bitmap_format_a8:
	case _bitmap_format_y8:
	case _bitmap_format_ay8:
		export_format = _bitmap_format_a8;
		photometric = PHOTOMETRIC_MINISBLACK;
		samples_per_pixel = 1;
		break;

	case _bitmap_format_r5g6b5:
	case _bitmap_format_a1r5g5b5:
	case _bitmap_format_a4r4g4b4:
	case _bitmap_format_x8r8g8b8:
	case _bitmap_format_a8r8g8b8:
		export_format = _bitmap_format_a8r8g8b8;
		photometric = PHOTOMETRIC_RGB;
		samples_per_pixel = 4;
		break;

	default:
		export_format = NONE;
		photometric = NONE;
		samples_per_pixel = NONE;
		error = "invalid bitmap encoding for tiff export.";
		break;
	}

	if (!error)
	{
		tiff = TIFFOpen(file_reference_get_name(file, TIFF_FULL_PATH_FLAGS, name), "w");
	if (tiff)
	{
		long row_size = (short)(bitmap_format_get_bits_per_pixel(export_format) * bitmap->width / 8);
		byte *buffer = (byte *)match_malloc(THIS_FILE, 105, row_size);

		if (buffer)
		{
			short y;

			TIFFSetField(tiff, TIFFTAG_IMAGEWIDTH, bitmap->width);
			TIFFSetField(tiff, TIFFTAG_IMAGELENGTH, bitmap->height);
			TIFFSetField(tiff, TIFFTAG_COMPRESSION, COMPRESSION_LZW);
			TIFFSetField(tiff, TIFFTAG_PHOTOMETRIC, photometric);
			TIFFSetField(tiff, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG);
			TIFFSetField(tiff, TIFFTAG_SAMPLESPERPIXEL, samples_per_pixel);
			TIFFSetField(tiff, TIFFTAG_BITSPERSAMPLE, 8);
			TIFFSetField(tiff, TIFFTAG_ORIENTATION, ORIENTATION_TOPLEFT);

			for (y = 0; y < bitmap->height; y++)
			{
				void const *pixels = bitmap_2d_address(bitmap, 0, y, 0);
				short x;

				switch (bitmap->format)
				{
				case _bitmap_format_a1r5g5b5:
					for (x = 0; x < bitmap->width; x++)
					{
						unsigned short color = ((unsigned short const *)pixels)[x];

						buffer[x * 4 + 3] = 0xff;
						buffer[x * 4 + 2] = (byte)PIXEL16_1555_BLUE(color);
						buffer[x * 4 + 1] = (byte)PIXEL16_1555_GREEN(color);
						buffer[x * 4 + 0] = (byte)PIXEL16_1555_RED(color);
					}
					break;

				case _bitmap_format_r5g6b5:
					for (x = 0; x < bitmap->width; x++)
					{
						unsigned short color = ((unsigned short const *)pixels)[x];

						buffer[x * 4 + 3] = 0xff;
						buffer[x * 4 + 2] = (byte)PIXEL16_565_BLUE(color);
						buffer[x * 4 + 1] = (byte)PIXEL16_565_GREEN(color);
						buffer[x * 4 + 0] = (byte)PIXEL16_565_RED(color);
					}
					break;

				case _bitmap_format_a4r4g4b4:
					for (x = 0; x < bitmap->width; x++)
					{
						unsigned short color = ((unsigned short const *)pixels)[x];

						buffer[x * 4 + 3] = (byte)PIXEL16_4444_ALPHA(color);
						buffer[x * 4 + 2] = (byte)PIXEL16_4444_BLUE(color);
						buffer[x * 4 + 1] = (byte)PIXEL16_4444_GREEN(color);
						buffer[x * 4 + 0] = (byte)PIXEL16_4444_RED(color);
					}
					break;

				case _bitmap_format_x8r8g8b8:
					for (x = 0; x < bitmap->width; x++)
					{
						unsigned long color = ((unsigned long const *)pixels)[x];

						buffer[x * 4 + 3] = 0xff;
						buffer[x * 4 + 2] = (byte)PIXEL32_BLUE(color);
						buffer[x * 4 + 1] = (byte)PIXEL32_GREEN(color);
						buffer[x * 4 + 0] = (byte)PIXEL32_RED(color);
					}
					break;

				case _bitmap_format_a8r8g8b8:
					for (x = 0; x < bitmap->width; x++)
					{
						unsigned long color = ((unsigned long const *)pixels)[x];

						buffer[x * 4 + 3] = (byte)PIXEL32_ALPHA(color);
						buffer[x * 4 + 2] = (byte)PIXEL32_BLUE(color);
						buffer[x * 4 + 1] = (byte)PIXEL32_GREEN(color);
						buffer[x * 4 + 0] = (byte)PIXEL32_RED(color);
					}
					break;

				default:
					csmemcpy(buffer, pixels, row_size);
					break;
				}

				if (TIFFWriteScanline(tiff, buffer, y, 0) < 0)
				{
					error = "failed to write scanline";
					break;
				}
			}

			match_free(THIS_FILE, 229, buffer);
		}
		else
		{
			error = "out of memory";
		}

		TIFFClose(tiff);
	}
	else
	{
		error = "failed to open tiff";
	}
	}

	return error;
}

char const *tiff_import(
	struct file_reference *file,
	struct bitmap_data **bitmap_reference,
	rectangle2d const *bounds,
	short format)
{
	char const *error = NULL;
	char name[256];
	TIFF *tiff;

	if (file_exists(file))
	{
		tiff = TIFFOpen(file_reference_get_name(file, TIFF_FULL_PATH_FLAGS, name), "r");
		if (tiff)
		{
			long scanline_size = TIFFScanlineSize(tiff);
			unsigned short bits_per_sample;
			unsigned short orientation;
			unsigned short samples_per_pixel;
			unsigned short planar_configuration;
			unsigned short photometric;
			unsigned long image_width;
			unsigned long image_height;
			rectangle2d rectangle;

			TIFFGetFieldDefaulted(tiff, TIFFTAG_BITSPERSAMPLE, &bits_per_sample);
			TIFFGetFieldDefaulted(tiff, TIFFTAG_ORIENTATION, &orientation);
			TIFFGetFieldDefaulted(tiff, TIFFTAG_SAMPLESPERPIXEL, &samples_per_pixel);
			TIFFGetField(tiff, TIFFTAG_PLANARCONFIG, &planar_configuration);
			TIFFGetField(tiff, TIFFTAG_PHOTOMETRIC, &photometric);
			TIFFGetField(tiff, TIFFTAG_IMAGEWIDTH, &image_width);
			TIFFGetField(tiff, TIFFTAG_IMAGELENGTH, &image_height);

			if (bounds)
			{
				rectangle = *bounds;
			}
			else
			{
				rectangle.y0 = 0;
				rectangle.x0 = 0;
				rectangle.x1 = (short)image_width;
				rectangle.y1 = (short)image_height;
			}

			if (orientation == ORIENTATION_TOPLEFT)
			{
				if (bits_per_sample == 8 &&
					(samples_per_pixel == 4 || samples_per_pixel == 3 || samples_per_pixel == 2 || samples_per_pixel == 1))
				{
					if (format == NONE || format == _bitmap_format_a8r8g8b8)
					{
						if (planar_configuration == PLANARCONFIG_CONTIG)
						{
							short width = rectangle2d_width(&rectangle);
							short height = rectangle2d_height(&rectangle);

							if (width >= 0 && width <= MAXIMUM_TIFF_DIMENSION && height >= 0 && height <= MAXIMUM_TIFF_DIMENSION)
							{
								struct bitmap_data *bitmap = bitmap_2d_new(width, height, 0, _bitmap_format_a8r8g8b8);
								byte *buffer = (byte *)match_malloc(THIS_FILE, 317, scanline_size);

								if (bitmap && buffer)
								{
									short y;

									*bitmap_reference = bitmap;

									for (y = rectangle.y0; y < rectangle.y1; y++)
									{
										unsigned long *pixels;
										short x;

										if (TIFFReadScanline(tiff, buffer, PIN(y, 0, image_height - 1), 0) < 0)
										{
											error = "failed to read TIFF scan line";
											break;
										}

										switch (samples_per_pixel)
										{
										case 1:
											pixels = (unsigned long *)bitmap_2d_address(bitmap, 0, (short)(y - rectangle.y0), 0);
											for (x = rectangle.x0; x < rectangle.x1; x++)
											{
												short source_x = (short)PIN(x, 0, image_width - 1);
												unsigned long value = buffer[source_x];

												pixels[x - rectangle.x0] = PIXEL32_FROM_ARGB(value, value, value, value);
											}
											break;

										case 2:
											pixels = (unsigned long *)bitmap_2d_address(bitmap, 0, (short)(y - rectangle.y0), 0);
											for (x = rectangle.x0; x < rectangle.x1; x++)
											{
												short source_x = (short)PIN(x, 0, image_width - 1);
												byte const *source = &buffer[source_x * 2];

												pixels[x - rectangle.x0] = PIXEL32_FROM_ARGB(source[1], source[0], source[0], source[0]);
											}
											break;

										case 3:
											pixels = (unsigned long *)bitmap_2d_address(bitmap, 0, (short)(y - rectangle.y0), 0);
											for (x = rectangle.x0; x < rectangle.x1; x++)
											{
												short source_x = (short)PIN(x, 0, image_width - 1);
												byte const *source = &buffer[source_x * 3];

												pixels[x - rectangle.x0] = PIXEL32_FROM_ARGB(0xff, source[0], source[1], source[2]);
											}
											break;

										case 4:
											pixels = (unsigned long *)bitmap_2d_address(bitmap, 0, (short)(y - rectangle.y0), 0);
											for (x = rectangle.x0; x < rectangle.x1; x++)
											{
												short source_x = (short)PIN(x, 0, image_width - 1);
												byte const *source = &buffer[source_x * 4];

												pixels[x - rectangle.x0] = PIXEL32_FROM_ARGB(source[3], source[0], source[1], source[2]);
											}
											break;

										default:
											match_halt(THIS_FILE, 404);
											break;
										}
									}
								}
								else
								{
									error = "out of memory";
								}

								if (error && bitmap)
								{
									bitmap_delete(bitmap);
								}
								if (buffer)
								{
									match_free(THIS_FILE, 420, buffer);
								}
							}
							else
							{
								error = "TIFF too large";
							}
						}
						else
						{
							error = "unsupported TIFF photometric, planar configuration";
						}
					}
					else
					{
						error = "unsupported format";
					}
				}
				else
				{
					static char error_message[512];

					_snprintf(error_message, sizeof(error_message), "unsupported bits per sample (%d) or sample count (%d)",
						bits_per_sample, samples_per_pixel);
					error = error_message;
				}
			}
			else
			{
				error = "unsupported TIFF orientation (must be top left)";
			}

			TIFFClose(tiff);
		}
		else
		{
			error = "not a TIFF file";
		}
	}
	else
	{
		error = "file does not exist";
	}

	return error;
}
