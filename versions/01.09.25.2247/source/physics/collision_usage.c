/*
COLLISION_USAGE.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/errors.h"
#include "editor/editor_stubs.h"
#include "game/game_time.h"
#include "interface/interface.h"
#include "math/color_math.h"
#include "physics/collision_usage.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_text.h"
#include "text/draw_string.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\physics\\collision_usage.c"

enum
{
	NUMBER_OF_BASIC_COLLISION_FUNCTION_TYPES = 3
};

/* ---------- types */

struct collision_usage
{
	long count;
	__int64 time;
};

struct collision_function_usage
{
	struct collision_usage total;
	struct collision_usage users[NUMBER_OF_COLLISION_USER_TYPES];
};

struct collision_usage_period
{
	boolean valid;
	struct collision_function_usage functions[NUMBER_OF_COLLISION_FUNCTION_TYPES];
};

struct collision_usage_line
{
	short user_index;
	struct collision_usage total;
	struct collision_usage periods[NUMBER_OF_COLLISION_TIME_PERIODS];
};

/* ---------- prototypes */

static void collision_log_set_period(short time_period, boolean clear);
static void collision_log_format_usage(char *buffer, struct collision_usage const *usage);
static short collision_log_get_current_user(short collision_function);

/* ---------- globals */

char *global_collision_function_names[NUMBER_OF_COLLISION_FUNCTION_TYPES] =
{
	"vector-structure",
	"vector-objects",
	"features-in-sphere",
	"model-vector",
	"object-bsp-vector",
	"structure-bsp-vector",
	"object-bsp-sphere",
	"structure-bsp-sphere"
};

char *global_collision_user_names[NUMBER_OF_COLLISION_USER_TYPES] =
{
	"????",
	"ai-look",
	"ai-los",
	"ai-comm",
	"ai-fire",
	"ai-melee",
	"aim",
	"biped",
	"melee",
	"decal",
	"areadmg",
	"item",
	"obsrv",
	"pt-phys",
	"proj",
	"light",
	"sound",
	"veh",
	"limp",
	"object",
	"ui",
	"debug"
};

boolean global_collision_log_enable = TRUE;
static short collision_usage_current_period = NONE;

boolean collision_log_render_enable = FALSE;
boolean collision_log_detailed = FALSE;
boolean collision_log_extended = FALSE;
boolean collision_log_totals_only = FALSE;
boolean collision_log_time = FALSE;

short global_current_collision_user_depth = 0;
short global_current_collision_users[MAXIMUM_COLLISION_USER_STACK_DEPTH];

struct collision_usage_period collision_usage_buffer[NUMBER_OF_COLLISION_TIME_PERIODS];
struct collision_usage_period collision_usage_current;

/* ---------- public code */

static int __cdecl collision_log_compare_users(
	void const *element0,
	void const *element1)
{
	struct collision_usage_line const *line0 = (struct collision_usage_line const *)element0;
	struct collision_usage_line const *line1 = (struct collision_usage_line const *)element1;

	return line0->total.count > line1->total.count ? -1 : line0->total.count < line1->total.count;
}

void collision_log_initialize(
	void)
{
	csmemset(collision_usage_buffer, 0, sizeof(collision_usage_buffer));
	collision_log_begin_user(THIS_FILE, 150, _collision_user_unknown);

	return;
}

void collision_log_enable(
	boolean enable)
{
	global_collision_log_enable = enable;

	return;
}

static void collision_log_set_period(
	short time_period,
	boolean clear)
{
	match_assert(THIS_FILE, 167, collision_usage_current_period == NONE);
	match_assert(THIS_FILE, 168, (time_period >= 0) && (time_period < NUMBER_OF_COLLISION_TIME_PERIODS));

	csmemset(&collision_usage_current, 0, sizeof(collision_usage_current));
	collision_usage_current_period = time_period;

	return;
}

void collision_log_begin_period(
	short time_period)
{
	collision_log_set_period(time_period, TRUE);

	return;
}

void collision_log_continue_period(
	short time_period)
{
	collision_log_set_period(time_period, FALSE);

	return;
}

void collision_log_end_period(
	void)
{
	match_assert(THIS_FILE, 198, (collision_usage_current_period >= 0) && (collision_usage_current_period < NUMBER_OF_COLLISION_TIME_PERIODS));

	collision_usage_current.valid = TRUE;
	collision_usage_buffer[collision_usage_current_period] = collision_usage_current;
	collision_usage_current_period = NONE;

	return;
}

static void collision_log_format_usage(
	char *buffer,
	struct collision_usage const *usage)
{
	if (collision_log_time)
	{
		__int64 frequency;

		QueryPerformanceFrequency((LARGE_INTEGER *)&frequency);
		sprintf(buffer, "%d/%.2f", usage->count, usage->time * 1000.0f / frequency);
	}
	else
	{
		sprintf(buffer, "%d", usage->count);
	}

	return;
}

void collision_log_render(
	void)
{
	if (collision_log_render_enable)
	{
		short function_index;
		short y = rasterizer_globals.frame_bounds.y1 - 30;

		for (function_index = 0; function_index < NUMBER_OF_COLLISION_FUNCTION_TYPES; function_index++)
		{
			boolean used = FALSE;

			if (function_index < NUMBER_OF_BASIC_COLLISION_FUNCTION_TYPES || collision_log_extended)
			{
				short time_period;

				for (time_period = 0; time_period < NUMBER_OF_COLLISION_TIME_PERIODS; time_period++)
				{
					if (collision_usage_buffer[time_period].valid && collision_usage_buffer[time_period].functions[function_index].total.count > 0)
					{
						used = TRUE;
					}
				}
			}

			if (used)
			{
				char text[2048];
				struct collision_usage_line lines[NUMBER_OF_COLLISION_USER_TYPES];
				struct collision_usage_line total;
				rectangle2d bounds;
				point2d cursor;
				short user_index;
				short time_period;
				short length;
				short line_index;

				csmemset(&total, 0, sizeof(total));
				csmemset(lines, 0, sizeof(lines));

				for (user_index = 0; user_index < NUMBER_OF_COLLISION_USER_TYPES; user_index++)
				{
					lines[user_index].user_index = user_index;
					if (user_index != _collision_user_debugging || collision_log_extended)
					{
						for (time_period = 0; time_period < NUMBER_OF_COLLISION_TIME_PERIODS; time_period++)
						{
							if (collision_usage_buffer[time_period].valid)
							{
								lines[user_index].periods[time_period] = collision_usage_buffer[time_period].functions[function_index].users[user_index];
								total.periods[time_period].count += collision_usage_buffer[time_period].functions[function_index].users[user_index].count;
								total.periods[time_period].time += collision_usage_buffer[time_period].functions[function_index].users[user_index].time;
							}
							lines[user_index].total.count += lines[user_index].periods[time_period].count;
								lines[user_index].total.time += lines[user_index].periods[time_period].time;
								total.total.count += lines[user_index].periods[time_period].count;
								total.total.time += lines[user_index].periods[time_period].time;
						}
					}
				}

				qsort(lines, NUMBER_OF_COLLISION_USER_TYPES, sizeof(struct collision_usage_line), collision_log_compare_users);

				sprintf(text, "%s:", global_collision_function_names[function_index]);

				if (collision_log_totals_only)
				{
					char line[512];

					csstrcpy(line, " ");
					if (collision_log_detailed)
					{
						for (time_period = 0; time_period < NUMBER_OF_COLLISION_TIME_PERIODS; time_period++)
						{
							char usage_text[256];

							length = (short)csstrlen(line);
							collision_log_format_usage(usage_text, &total.periods[time_period]);
							_snprintf(line + length, sizeof(line) - length, "%c%s", time_period == 0 ? ' ' : '/', usage_text);
						}
					}
					else
					{
						char usage_text[256];

						length = (short)csstrlen(line);
						collision_log_format_usage(usage_text, &total.total);
						_snprintf(line + length, sizeof(line) - length, " %s", usage_text);
					}
					csstrcat(text, line);
				}
				else
				{
					for (line_index = 0; line_index < 6; line_index++)
					{
						struct collision_usage_line const *user_line = &lines[line_index];
						short user_index = user_line->user_index;

						match_assert(THIS_FILE, 342, (user_index >= 0) && (user_index < NUMBER_OF_COLLISION_USER_TYPES));

						if (user_line->total.count > 0)
						{
							char line[512];

							_snprintf(line, sizeof(line), " %s", global_collision_user_names[user_index]);
							if (collision_log_detailed)
							{
								for (time_period = 0; time_period < NUMBER_OF_COLLISION_TIME_PERIODS; time_period++)
								{
									char usage_text[256];

									length = (short)csstrlen(line);
									collision_log_format_usage(usage_text, &user_line->periods[time_period]);
									_snprintf(line + length, sizeof(line) - length, "%c%s", time_period == 0 ? ' ' : '/', usage_text);
								}
							}
							else
							{
								char usage_text[256];

								length = (short)csstrlen(line);
								collision_log_format_usage(usage_text, &user_line->total);
								_snprintf(line + length, sizeof(line) - length, " %s", usage_text);
							}
							csstrcat(text, line);
						}
					}
				}

				bounds.x0 = rasterizer_globals.frame_bounds.x0;
				bounds.y0 = y;
				bounds.x1 = SHRT_MAX;
				bounds.y1 = SHRT_MAX;

				interface_set_bitmap_text_draw_mode(_interface_font_terminal, _text_style_plain, 0, 0, 5, 0);
				draw_string_set_color(global_real_argb_white);
				draw_string_set_tab_stops(NULL, 0);
				rasterizer_draw_string(&bounds, NULL, &cursor, 0, text);

				y += bounds.y0 - cursor.y;
			}
		}
	}

	return;
}

static short collision_log_get_current_user(
	short collision_function)
{
	short user;

	match_assert(THIS_FILE, 403, global_current_collision_user_depth > 0);
	user = global_current_collision_users[global_current_collision_user_depth - 1];
	match_assert(THIS_FILE, 406, (user >= 0) && (user < NUMBER_OF_COLLISION_USER_TYPES));
	match_assert(THIS_FILE, 407, (collision_function >= 0) && (collision_function < NUMBER_OF_COLLISION_FUNCTION_TYPES));

	if (!game_in_progress() || game_in_editor() || !global_collision_log_enable)
	{
		user = NONE;
	}
	else if (collision_usage_current_period == NONE)
	{
		user = NONE;
	}
	else
	{
		match_assert(THIS_FILE, 424, (collision_usage_current_period >= 0) && (collision_usage_current_period < NUMBER_OF_COLLISION_TIME_PERIODS));
	}

	return user;
}

void collision_log_start_time(
	__int64 *start_time)
{
	QueryPerformanceCounter((LARGE_INTEGER *)start_time);

	return;
}

void collision_log_end_time(
	short collision_function,
	__int64 start_time)
{
	__int64 end_time;
	short user;

	QueryPerformanceCounter((LARGE_INTEGER *)&end_time);

	user = collision_log_get_current_user(collision_function);
	if (user != NONE)
	{
		__int64 elapsed_time = end_time - start_time;

		collision_usage_current.functions[collision_function].total.time += elapsed_time;
		collision_usage_current.functions[collision_function].users[user].time += elapsed_time;
	}

	return;
}

void collision_log_usage(
	short collision_function)
{
	short user = collision_log_get_current_user(collision_function);

	if (user != NONE)
	{
		collision_usage_current.functions[collision_function].total.count++;
		collision_usage_current.functions[collision_function].users[user].count++;
	}

	return;
}

void collision_log_display(
	char *buffer)
{
	if (collision_usage_buffer[_collision_period_game_tick].valid)
	{
		struct collision_function_usage const *functions = collision_usage_buffer[_collision_period_game_tick].functions;

		sprintf(buffer + csstrlen(buffer), "sphere % 3df % 3db, str-vec % 3d/% 3d, obj-vec % 3d/% 3d|n",
			functions[_collision_function_features_in_sphere].total.count,
			functions[_collision_function_object_bsp_sphere].total.count + functions[_collision_function_structure_bsp_sphere].total.count,
			functions[_collision_function_vector_structure].total.count,
			functions[_collision_function_structure_bsp_vector].total.count,
			functions[_collision_function_vector_objects].total.count,
			functions[_collision_function_object_bsp_vector].total.count);
	}

	return;
}
