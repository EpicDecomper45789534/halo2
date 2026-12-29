/*
PROGRESS_BAR.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "interface/progress_bar.h"
#include "interface/ui_widget.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\progress_bar.c"

enum
{
	PROGRESS_BAR_BITMAP_SIZE = 4,
	PROGRESS_BAR_Y0 = 380,
	PROGRESS_BAR_Y1 = 412,
	PROGRESS_BAR_COLOR = 0x0fff0000
};

/* ---------- prototypes */

static void progress_bar_render(real progress);

/* ---------- globals */

struct bitmap_data *progress_bitmap;

/* ---------- public code */

void progress_bar_initialize(void)
{
	progress_bitmap = bitmap_2d_new(PROGRESS_BAR_BITMAP_SIZE, PROGRESS_BAR_BITMAP_SIZE, 1, _bitmap_format_a8r8g8b8);

	if (progress_bitmap)
	{
		bitmap_fill(progress_bitmap, 0xffffffff);
		bitmap_rebuild(progress_bitmap);
	}
}

void progress_bar_dispose(void)
{
	if (progress_bitmap)
	{
		bitmap_delete(progress_bitmap);
		progress_bitmap = NULL;
	}
}

void progress_bar_display(real progress)
{
	match_assert(THIS_FILE, 53, (progress>=0.f) && (progress<=1.f));

	if (progress > 0.0f)
	{
		progress_bar_render(progress);
	}
}

/* ---------- private code */

static void progress_bar_render(real progress)
{
	if (progress_bitmap)
	{
		struct rasterizer_dynamic_screen_geometry_parameters parameters = { 0 };
		rectangle2d bounds;

		bounds.y0 = PROGRESS_BAR_Y0;
		bounds.x0 = 0;
		bounds.y1 = PROGRESS_BAR_Y1;
		bounds.x1 = (short)(rasterizer_globals.screen_bounds.x1 * progress);

		draw_bitmap_in_rect(progress_bitmap, &bounds, NULL, NULL, PROGRESS_BAR_COLOR, &parameters);
	}
}
