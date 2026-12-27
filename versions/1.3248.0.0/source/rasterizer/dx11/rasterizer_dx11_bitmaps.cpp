#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cseries/debug_memory.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_bitmaps.cpp"

void rasterizer_release_hardware_format(void *hardware_format);

void rasterizer_bitmap_free_pixels(bitmap_data *bitmap)
{
	if (TEST_BIT(bitmap->flags, _bitmap_explicit_pixel_data_size_bit))
	{
		match_assert(THIS_FILE, 1492, false);
	}
	else
	{
		match_free(THIS_FILE, 1346, bitmap->base_address);
	}
	bitmap->base_address = NULL;
}

void rasterizer_bitmap_delete(bitmap_data *bitmap)
{
	if (bitmap && bitmap->hardware_format)
	{
		rasterizer_release_hardware_format(bitmap->hardware_format);
		bitmap->hardware_format = NULL;
	}
}
