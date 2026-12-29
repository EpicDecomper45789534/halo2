/*
COLLISION_USAGE.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "interface/interface.h"
#include "math/color_math.h"
#include "physics/collision_usage.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_text.h"
#include "text/draw_string.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\physics\\collision_usage.c"

/* ---------- types */

struct collision_usage
{
	short index;
	long count;
};

struct collision_function_usage
{
	struct collision_usage total;
	struct collision_usage users[NUMBER_OF_COLLISION_USER_TYPES];
};

/* ---------- prototypes */

/* ---------- globals */

char *global_collision_function_names[NUMBER_OF_COLLISION_FUNCTION_TYPES] =
{
	"vector-structure",
	"vector-objects",
	"features-in-sphere",
	"model-vector",
	"bsp-vector",
	"bsp-sphere"
};

char *global_collision_user_names[NUMBER_OF_COLLISION_USER_TYPES] =
{
	"unknown",
	"ai-look",
	"ai-los",
	"ai-comms",
	"aiming",
	"bipeds",
	"decals",
	"area-dmg",
	"items",
	"observer",
	"pt-phys",
	"project",
	"str.light",
	"sounds",
	"vehicles"
};

boolean collision_log_usage_enable;
boolean collision_log_detailed_usage_enable;
short global_current_collision_user;

struct collision_function_usage collision_usage_buffer[NUMBER_OF_COLLISION_FUNCTION_TYPES];

/* ---------- public code */

static int __cdecl collision_log_compare_users(
	void const *element0,
	void const *element1)
{
	struct collision_usage const *usage0 = (struct collision_usage const *)element0;
	struct collision_usage const *usage1 = (struct collision_usage const *)element1;

	return usage0->count > usage1->count ? -1 : usage0->count < usage1->count;
}

void collision_log_initialize(
	void)
{
	csmemset(collision_usage_buffer, 0, sizeof(collision_usage_buffer));

	return;
}

void collision_log_reset(
	void)
{
	short function_index;

	for (function_index = 0; function_index < NUMBER_OF_COLLISION_FUNCTION_TYPES; function_index++)
	{
		short user_index;

		collision_usage_buffer[function_index].total.index = function_index;
		collision_usage_buffer[function_index].total.count = 0;

		for (user_index = 0; user_index < NUMBER_OF_COLLISION_USER_TYPES; user_index++)
		{
			collision_usage_buffer[function_index].users[user_index].index = user_index;
			collision_usage_buffer[function_index].users[user_index].count = 0;
		}
	}

	return;
}

void collision_log_render(
	void)
{
	short y = rasterizer_globals.frame_bounds.y1 - 30;
	short function_index;

	for (function_index = 0; function_index < NUMBER_OF_COLLISION_FUNCTION_TYPES; function_index++)
	{
		if (collision_usage_buffer[function_index].total.count > 0 &&
			(collision_log_detailed_usage_enable || function_index <= _collision_function_features_in_sphere))
		{
			struct collision_usage users[NUMBER_OF_COLLISION_USER_TYPES];
			char text[2048];
			short line_index;

			csmemcpy(users, collision_usage_buffer[function_index].users, sizeof(users));
			qsort(users, NUMBER_OF_COLLISION_USER_TYPES, sizeof(struct collision_usage), collision_log_compare_users);

			sprintf(text, "%s:", global_collision_function_names[function_index]);

			for (line_index = 0; line_index < 6; line_index++)
			{
				long count = users[line_index].count;
				short user_index = users[line_index].index;

				if (count > 0)
				{
					char line[256];

					match_assert(THIS_FILE, 167, (user_index >= 0) && (user_index < NUMBER_OF_COLLISION_USER_TYPES));

					_snprintf(line, sizeof(line), "|t%s %d", global_collision_user_names[user_index], count);
					csstrcat(text, line);
				}
			}

			{
				rectangle2d bounds;
				point2d cursor;
				short tab_stops[] = { 120, 205, 290, 375, 460, 545 };

				bounds.x0 = 0;
				bounds.y0 = y;
				bounds.x1 = SHRT_MAX;
				bounds.y1 = SHRT_MAX;

				interface_set_bitmap_text_draw_mode(_interface_font_terminal, _text_style_plain, 0, 0, 5, 0);
				draw_string_set_color(global_real_argb_white);
				draw_string_set_tab_stops(tab_stops, NUMBEROF(tab_stops));
				rasterizer_draw_string(&bounds, NULL, &cursor, 0, text);
				draw_string_set_tab_stops(NULL, 0);

				y += bounds.y0 - cursor.y;
			}
		}
	}

	return;
}

void collision_log_usage(
	short collision_user,
	short collision_function)
{
	match_assert(THIS_FILE, 202, (collision_user >= 0) && (collision_user < NUMBER_OF_COLLISION_USER_TYPES));
	match_assert(THIS_FILE, 203, (collision_function >= 0) && (collision_function < NUMBER_OF_COLLISION_FUNCTION_TYPES));

	collision_usage_buffer[collision_function].total.count++;
	collision_usage_buffer[collision_function].users[collision_user].count++;

	return;
}
