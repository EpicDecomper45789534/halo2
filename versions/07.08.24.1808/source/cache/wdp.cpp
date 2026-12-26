/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/wdp.h"
#include "zlib/zlib.h"

#include <stdio.h>
#include <windows.h>

/* ---------- constants */

#define THIS_FILE "..\\cache\\wdp.cpp"

/* ---------- code */

long wdp_initialize(void)
{
	return S_OK;
}

void wdp_dispose(void)
{
}

long wdp_set_encoder_options(char color_compression_quality, char alpha_compression_quality, char overlap, char color_subsampling)
{
	return S_OK;
}

long wdp_compress_bitmap(bitmap_data *bitmap, long buffer_size, void *buffer, long *compressed_size)
{
	HRESULT hr = S_OK;
	long pixel_data_size;
	real percentage;

	*compressed_size = 0;

	pixel_data_size = bitmap_get_pixel_data_size(bitmap);
	if (pixel_data_size > buffer_size)
	{
		hr = E_FAIL;
		goto finished;
	}

	/* the errors of zlib are negative, too */
	hr = compress2((Bytef *)buffer, (uLongf *)&buffer_size, (Bytef const *)bitmap->base_address, pixel_data_size, Z_BEST_COMPRESSION);
	*compressed_size = buffer_size;

	percentage = buffer_size * 100.0f / pixel_data_size;
	printf(" %.2f%% %s %i %i \n", percentage, tag_get_name(bitmap->tag_index), buffer_size, pixel_data_size);

finished:
	match_assert(THIS_FILE, 61, SUCCEEDED(hr));

	return hr;
}

/* c_map_repository::decompress_thumbnail is the only caller; the names of the parameters are ours. */
long wdp_decompress_bitmap(bitmap_data *bitmap, bool allocate_pixels)
{
	return E_FAIL;
}
