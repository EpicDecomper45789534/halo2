/*
OVERHEAD_MAP.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "game/game_time.h"
#include "interface/overhead_map.h"

/* ---------- types */

struct overhead_map_globals_definition
{
	boolean active;
	rectangle2d bounds;
	boolean delay_update;
	boolean unknown_B;
	rectangle2d current_bounds;
	real_point2d position;
	point2d screen_position;
	long last_update_time;
	long unknown_24;
	struct bitmap_data *bitmap;
};

/* ---------- globals */

static struct overhead_map_globals_definition overhead_map_globals;

/* ---------- public code */

void overhead_map_initialize(void)
{
}

void overhead_map_initialize_for_new_map(void)
{
}

void overhead_map_dispose_from_old_map(void)
{
	overhead_map_globals.active = FALSE;
}

void overhead_map_post_rasterize(long unused0, long unused1, real_point2d const *point, long unused3)
{
	if (overhead_map_globals.active)
	{
		short x;
		short y;
		rectangle2d bounds;

		overhead_map_globals.position = *point;
		x = ((short)point->x >> 1) - overhead_map_globals.bitmap->registration_point.x;
		y = ((short)point->y >> 1) - overhead_map_globals.bitmap->registration_point.y;
		overhead_map_globals.screen_position.y = y;
		overhead_map_globals.screen_position.x = x;
		bounds.y0 = overhead_map_globals.bounds.y0 + y;
		bounds.x1 = overhead_map_globals.bounds.x1 + x;
		bounds.y1 = overhead_map_globals.bounds.y1 + y;
		bounds.x0 = overhead_map_globals.bounds.x0 + x;

		if (!overhead_map_globals.delay_update || local_time_get() - overhead_map_globals.last_update_time > 7)
		{
			overhead_map_globals.current_bounds = bounds;
			overhead_map_globals.last_update_time = local_time_get();
			overhead_map_globals.unknown_B = FALSE;
		}
	}
}
