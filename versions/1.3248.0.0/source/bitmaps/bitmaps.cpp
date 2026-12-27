#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmap_palettes.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/half_to_real.h"
#include "bitmaps/s3tc/s3tc.h"
#include "cache/cache_file_dynamic.h"
#include "cache/wdp.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_swizzle.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\bitmaps\\bitmaps.cpp"

/* Pixels of the floating point formats are scaled by this before they are clamped. */
#define FLOATING_POINT_PIXEL_SCALE 100.0f

/* bitmap_2d_new returns NULL (and loses the structure) when the pixels need more than this. The name is ours. */
#define k_maximum_bitmap_2d_pixel_data_size (100 * 1024 * 1024)

/* ---------- macros */

/* What is missing to the next multiple of the size of a compressed block. */
#define BITMAP_BLOCK_PADDING(size) \
	((k_compressed_block_dimension - ((size) & (k_compressed_block_dimension - 1))) & (k_compressed_block_dimension - 1))

/* ---------- prototypes */

bool bitmap_format_type_valid_depth(short format, short type, short depth);

/* ---------- globals */

/* Not 0 at the lowest of the three render quality levels. The name is ours. */
extern long g_low_quality_bitmaps;

/* ---------- code */

char const *bitmap_type_get_string(short type)
{
	static char const *bitmap_type_string_table[k_bitmap_type_count + 1] =
	{
		"2D",
		"3D",
		"CUBE MAP",
		NULL
	};
	static char const *none_string = "<NONE>";
	char const *result = none_string;

	if (type != NONE)
	{
		match_assert(THIS_FILE, 92, type>=0 && type<k_bitmap_type_count);
		match_assert(THIS_FILE, 93, bitmap_type_string_table[k_bitmap_type_count]==NULL);

		result = bitmap_type_string_table[type];
	}

	return result;
}

bool bitmap_format_type_valid_depth(short format, short type, short depth)
{
	return depth > 0 && depth <= k_maximum_bitmap_depth && (depth == 1 || type == _bitmap_type_3d);
}

char const *bitmap_cache_usage_get_string(e_bitmap_cache_usage usage)
{
	char const *result = "";
	char const *table[k_bitmap_cache_usage_count] =
	{
		"default",
		"environment",
		"environment_bump",
		"environment_lightmap",
		"scenery",
		"scenery_bump",
		"weapon",
		"weapon_bump",
		"vehicle",
		"vehicle_bump",
		"biped",
		"biped_bump",
		"object",
		"object_bump",
		"effect",
		"hud",
		"ui",
		"sky",
		"first_person",
		"rasterizer"
	};

	if (usage >= 0 && usage < k_bitmap_cache_usage_count)
	{
		result = table[usage];
	}

	return result;
}
