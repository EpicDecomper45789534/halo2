/* ---------- headers */

#include <xtl.h>

#include <stdio.h>

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "cseries/sort.h"
#include "game/players.h"
#include "interface/interface.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_frame_statistics.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_profile.h"
#include "text/draw_string.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\rasterizer_frame_statistics.c"

enum
{
	RASTERIZER_MAXIMUM_TRIANGLES_PER_TRIANGLE_BUFFER = 0x6000,
	TEMPORARY_BUFFER_SIZE = 0x24000,

	MAXIMUM_FRAME_TIMES = 60,
	PROFILE_LOG_FRAMES = 16,
	NUMBER_OF_PROFILE_ELEMENTS = 29,
	PROFILE_LOG_NAME_WIDTH = 32,
	NUMBER_OF_ALLOCATIONS = 16
};

/* rasterizer_debug_options.statistics_mode */
enum
{
	_statistics_mode_none = 0,
	_statistics_mode_general,
	_statistics_mode_geometry,
	_statistics_mode_profile,
	_statistics_mode_memory
};

/* ---------- types */

struct rasterizer_allocation
{
	char const *name;
	long size;
	long size_not_used;
};

/* ---------- prototypes */

boolean eat_my_shorts(unsigned short a, unsigned short b);

/* ---------- globals */

struct rasterizer_frame_statistics rasterizer_frame_statistics;

char const *profile_log_path = "d:\\r-prof.txt";

static word *rasterizer_frame_statistics_temp_buffer;
static real profile_log_times[NUMBER_OF_PROFILE_ELEMENTS][PROFILE_LOG_FRAMES];
static __int64 fps_accumulation_start_time;
static __int64 fps_accumulation_start_frame;
static FILE *profile_log_file;
static unsigned long frame_times[MAXIMUM_FRAME_TIMES];
static short number_of_frame_times;
static short profile_log_frame_index;
static real profile_log_total_time;
static long profile_log_total_pushbuffer;

/* ---------- public code */

boolean rasterizer_frame_statistics_initialize(
	void)
{
	boolean success = TRUE;

	rasterizer_frame_statistics_temp_buffer = match_malloc(THIS_FILE, 41, TEMPORARY_BUFFER_SIZE);

	if (!rasterizer_frame_statistics_temp_buffer)
	{
		error(_error_silent, "### ERROR out of memory");
		success = FALSE;
	}

	return success;
}

void rasterizer_frame_statistics_begin(
	void)
{
	csmemset(&rasterizer_frame_statistics, 0, sizeof(rasterizer_frame_statistics));
}

void rasterizer_frame_statistics_get_fps(
	struct rasterizer_frame_statistics *statistics)
{
	if (rasterizer_debug_options.statistics_mode != _statistics_mode_none && statistics)
	{
		unsigned long time = system_milliseconds();

		if (number_of_frame_times == 0)
		{
			frame_times[0] = time;
		}
		else
		{
			unsigned long minimum = time - frame_times[0];
			unsigned long maximum = time - frame_times[0];
			short i;

			for (i = number_of_frame_times - 1; i > 0; i--)
			{
				if (i > 1)
				{
					unsigned long delta = frame_times[i - 1] - frame_times[i];

					minimum = MIN(delta, minimum);
					maximum = MAX(delta, maximum);
				}

				frame_times[i] = frame_times[i - 1];
			}

			statistics->frames_per_second = 1000.0f / (real)MAX(time - frame_times[0], 1);
			statistics->frame_count = number_of_frame_times;
			statistics->average_frames_per_second = number_of_frame_times * 1000.0f / (real)MAX(time - frame_times[number_of_frame_times - 1], 1);
			statistics->maximum_frames_per_second = 1000.0f / (real)MAX(minimum, 1);
			statistics->minimum_frames_per_second = 1000.0f / (real)MAX(maximum, 1);
			frame_times[0] = time;
		}

		number_of_frame_times = MIN(number_of_frame_times + 1, MAXIMUM_FRAME_TIMES);
	}
	else
	{
		number_of_frame_times = 0;
	}
}

void rasterizer_fps_accumulate(
	void)
{
	rasterizer_debug_options.fps_accumulation = TRUE;
	fps_accumulation_start_time = (unsigned long)system_milliseconds();
	fps_accumulation_start_frame = rasterizer_globals.unknown_18;
}

boolean eat_my_shorts(
	unsigned short a,
	unsigned short b)
{
	if (a > b)
	{
		return TRUE;
	}
	else if (a < b)
	{
		return FALSE;
	}

	return FALSE;
}

long rasterizer_frame_statistics_count_static_vertices(
	struct triangle_buffer const *triangle_buffer,
	struct vertex_buffer const *vertex_buffer)
{
	long vertex_count = 0;

	do
	{
		if (!triangle_buffer) break;
		if (!vertex_buffer) break;
		if (triangle_buffer->type == 1)
		{
			vertex_count = triangle_buffer->count + 2;
		}
		else if (triangle_buffer->type == 0)
		{
			vertex_count = vertex_buffer->count;
		}
	} while (0);

	return vertex_count;
}

long rasterizer_frame_statistics_count_dynamic_vertices(
	long dynamic_triangle_buffer_index,
	long first_triangle_index,
	long triangle_count)
{
	long vertex_count = 0;

	if (dynamic_triangle_buffer_index >= 0)
	{
		struct rasterizer_triangle *triangles = rasterizer_dynamic_triangles_lock(dynamic_triangle_buffer_index);

		if (triangles)
		{
			long index_count = triangle_count * 3;
			long i;
			word last_index = 0xFFFF;

			match_assert(THIS_FILE, 217, triangle_count<RASTERIZER_MAXIMUM_TRIANGLES_PER_TRIANGLE_BUFFER);
			match_assert(THIS_FILE, 218, rasterizer_frame_statistics_temp_buffer);

			csmemcpy(rasterizer_frame_statistics_temp_buffer, &triangles[first_triangle_index], triangle_count * sizeof(struct rasterizer_triangle));
			qsort_2byte(rasterizer_frame_statistics_temp_buffer, index_count, eat_my_shorts);

			for (i = 0; i < index_count; i++)
			{
				if (last_index != rasterizer_frame_statistics_temp_buffer[i])
				{
					last_index = rasterizer_frame_statistics_temp_buffer[i];
					vertex_count++;
				}
			}

			rasterizer_dynamic_triangles_unlock(dynamic_triangle_buffer_index);
		}
	}
	else
	{
		short type = (short)-dynamic_triangle_buffer_index;

		if (type == 3 || type == 4)
		{
			vertex_count = triangle_count / (type - 2);
		}
		else
		{
			vertex_count = type;
		}
	}

	return vertex_count;
}

void rasterizer_frame_statistics_draw(
	void)
{
	if (rasterizer_debug_options.statistics_mode != _statistics_mode_none)
	{
		short tab_stops[6] = { 100, 200, 300, 400, 500, 600 };
		short tab_stop_count = 6;
		point2d cursor = { 0, 0 };
		rectangle2d bounds;
		real_argb_color highlight_color = { 1.0f, 0.66f, 1.0f, 0.66f };
		real_argb_color header_color = { 1.0f, 1.0f, 1.0f, 1.0f };
		real_argb_color default_color = { 1.0f, 1.0f, 1.0f, 1.0f };
		short text_flags = -4;
		short line_spacing = -1;
		short x0 = rasterizer_globals.frame_bounds.x0;
		long environment_vertices =
			rasterizer_frame_statistics.unknown_24 + rasterizer_frame_statistics.unknown_34 + rasterizer_frame_statistics.unknown_40 +
			rasterizer_frame_statistics.unknown_60 + rasterizer_frame_statistics.unknown_6C + rasterizer_frame_statistics.unknown_78 +
			rasterizer_frame_statistics.unknown_84 + rasterizer_frame_statistics.unknown_90 + rasterizer_frame_statistics.unknown_9C +
			rasterizer_frame_statistics.unknown_AC;
		long environment_triangles =
			rasterizer_frame_statistics.unknown_28 + rasterizer_frame_statistics.unknown_38 + rasterizer_frame_statistics.unknown_44 +
			rasterizer_frame_statistics.unknown_64 + rasterizer_frame_statistics.unknown_70 + rasterizer_frame_statistics.unknown_7C +
			rasterizer_frame_statistics.unknown_88 + rasterizer_frame_statistics.unknown_94 + rasterizer_frame_statistics.unknown_A0 +
			rasterizer_frame_statistics.unknown_B0;
		long environment_primitives =
			rasterizer_frame_statistics.unknown_2C + rasterizer_frame_statistics.unknown_3C + rasterizer_frame_statistics.unknown_48 +
			rasterizer_frame_statistics.unknown_68 + rasterizer_frame_statistics.unknown_74 + rasterizer_frame_statistics.unknown_80 +
			rasterizer_frame_statistics.unknown_8C + rasterizer_frame_statistics.unknown_98 + rasterizer_frame_statistics.unknown_A8 +
			rasterizer_frame_statistics.unknown_B4;
		long model_vertices = rasterizer_frame_statistics.unknown_D8 + rasterizer_frame_statistics.unknown_E4;
		long model_triangles = rasterizer_frame_statistics.unknown_DC + rasterizer_frame_statistics.unknown_E8;
		long model_primitives = rasterizer_frame_statistics.unknown_E0 + rasterizer_frame_statistics.unknown_F0;
		long total_vertices = environment_vertices + model_vertices + rasterizer_frame_statistics.unknown_F8;
		long total_triangles = environment_triangles + model_triangles + rasterizer_frame_statistics.unknown_FC;
		long total_primitives = environment_primitives + model_primitives + rasterizer_frame_statistics.unknown_100;
		char buffer[0x3000];
		short i;

		for (i = 0; i < tab_stop_count; i++)
		{
			tab_stops[i] += x0;
		}

		bounds = rasterizer_globals.frame_bounds;
		offset_rectangle2d(&bounds, 0, 32);
		interface_set_bitmap_text_draw_mode(1, NONE, 0, 0, 5, 0);

		sprintf(buffer, "|n|tframerate|taverage (of %d)|tmin|tmax", rasterizer_frame_statistics.frame_count);
		tab_stops[0] = x0;
		draw_string_set_tab_stops(tab_stops, tab_stop_count);
		draw_string_set_color(&header_color);
		rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
		bounds.y0 = cursor.y + line_spacing;

		if (rasterizer_debug_options.fps_accumulation)
		{
			__int64 frames = rasterizer_globals.unknown_18 - fps_accumulation_start_frame;
			__int64 time = (unsigned long)system_milliseconds() - fps_accumulation_start_time;

			sprintf(buffer, "|t%.0f|t%.0f/%.0f|t%.0f|t%.0f|n",
				rasterizer_frame_statistics.frames_per_second,
				rasterizer_frame_statistics.average_frames_per_second,
				(real)frames * 1000.0f / (real)time,
				rasterizer_frame_statistics.minimum_frames_per_second,
				rasterizer_frame_statistics.maximum_frames_per_second);
		}
		else
		{
			sprintf(buffer, "|t%.0f|t%.0f|t%.0f|t%.0f|n",
				rasterizer_frame_statistics.frames_per_second,
				rasterizer_frame_statistics.average_frames_per_second,
				rasterizer_frame_statistics.minimum_frames_per_second,
				rasterizer_frame_statistics.maximum_frames_per_second);
		}

		tab_stops[0] = x0;
		draw_string_set_tab_stops(tab_stops, tab_stop_count);
		draw_string_set_color(&highlight_color);
		rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
		bounds.y0 = cursor.y + line_spacing;

		if (rasterizer_debug_options.statistics_mode == _statistics_mode_general)
		{
			tab_stops[0] = x0;
			draw_string_set_tab_stops(tab_stops, tab_stop_count);
			draw_string_set_color(&highlight_color);

			sprintf(buffer, "|tfogged|t%d|n|tnormal|t%d|n|tfast|t%d|n|tscenery|t%d|n",
				rasterizer_frame_statistics.unknown_14[0],
				rasterizer_frame_statistics.unknown_14[1],
				rasterizer_frame_statistics.unknown_14[2],
				rasterizer_frame_statistics.unknown_14[3]);
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;

			sprintf(buffer, "|tskinning|t%d|n|tlighting|t%d|n|tvertex shaders|t%d|n",
				rasterizer_frame_statistics.unknown_160,
				rasterizer_frame_statistics.unknown_164,
				rasterizer_frame_statistics.unknown_168);
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;

			sprintf(buffer, "|tlocal_player_count|t%d|n|tmain_get_window_count|t%d|n",
				local_player_count(),
				main_get_window_count());
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;
		}
		else if (rasterizer_debug_options.statistics_mode == _statistics_mode_geometry)
		{
			sprintf(buffer, "|t|tvertices|ttriangles|tprimitives");
			tab_stops[0] = x0;
			draw_string_set_tab_stops(tab_stops, tab_stop_count);
			draw_string_set_color(&header_color);
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;

			sprintf(buffer, "|ttotal|t%d|t%d|t%d|n", total_vertices, total_triangles, total_primitives);
			tab_stops[0] = x0;
			draw_string_set_tab_stops(tab_stops, tab_stop_count);
			draw_string_set_color(&highlight_color);
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;

			sprintf(buffer, "|tenvironment|t%d|t%d|t%d", environment_vertices, environment_triangles, environment_primitives);
			tab_stops[0] = x0 + 25;
			draw_string_set_tab_stops(tab_stops, tab_stop_count);
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;

			sprintf(buffer, "|tlightmaps|t%d|t%d|t%d|n|tshadows (%d)|t%d|t%d|t%d|n|tlights|t%d|t%d|t%d|n|ttextures|t%d|t%d|t%d|n|tlights specular|t%d|t%d|t%d|n|tlightmaps specular|t%d|t%d|t%d|n|tlightmaps ref.mask|t%d|t%d|t%d|n|treflections|t%d|t%d|t%d|n|ttransparent|t%d|t%d/%d|t%d|n|tfog|t%d|t%d|t%d|n",
				rasterizer_frame_statistics.unknown_24, rasterizer_frame_statistics.unknown_28, rasterizer_frame_statistics.unknown_2C,
				rasterizer_frame_statistics.unknown_30, rasterizer_frame_statistics.unknown_34, rasterizer_frame_statistics.unknown_38,
				rasterizer_frame_statistics.unknown_3C, rasterizer_frame_statistics.unknown_40, rasterizer_frame_statistics.unknown_44,
				rasterizer_frame_statistics.unknown_48, rasterizer_frame_statistics.unknown_60, rasterizer_frame_statistics.unknown_64,
				rasterizer_frame_statistics.unknown_68, rasterizer_frame_statistics.unknown_6C, rasterizer_frame_statistics.unknown_70,
				rasterizer_frame_statistics.unknown_74, rasterizer_frame_statistics.unknown_78, rasterizer_frame_statistics.unknown_7C,
				rasterizer_frame_statistics.unknown_80, rasterizer_frame_statistics.unknown_84, rasterizer_frame_statistics.unknown_88,
				rasterizer_frame_statistics.unknown_8C, rasterizer_frame_statistics.unknown_90, rasterizer_frame_statistics.unknown_94,
				rasterizer_frame_statistics.unknown_98, rasterizer_frame_statistics.unknown_9C, rasterizer_frame_statistics.unknown_A0,
				rasterizer_frame_statistics.unknown_A4, rasterizer_frame_statistics.unknown_A8, rasterizer_frame_statistics.unknown_AC,
				rasterizer_frame_statistics.unknown_B0, rasterizer_frame_statistics.unknown_B4);
			tab_stops[0] = x0 + 50;
			draw_string_set_tab_stops(tab_stops, tab_stop_count);
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;

			sprintf(buffer, "|tmodel shadows (%d)|t%d|t%d|t%d",
				rasterizer_frame_statistics.unknown_F4, rasterizer_frame_statistics.unknown_F8,
				rasterizer_frame_statistics.unknown_FC, rasterizer_frame_statistics.unknown_100);
			tab_stops[0] = x0 + 25;
			draw_string_set_tab_stops(tab_stops, tab_stop_count);
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;

			sprintf(buffer, "|tmodels (%d)|t%d|t%d|t%d",
				rasterizer_frame_statistics.unknown_D4, model_vertices, model_triangles, model_primitives);
			tab_stops[0] = x0 + 25;
			draw_string_set_tab_stops(tab_stops, tab_stop_count);
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;

			sprintf(buffer, "|tsolid|t%d|t%d|t%d|n|ttransparent|t%d|t%d/%d|t%d|n",
				rasterizer_frame_statistics.unknown_D8, rasterizer_frame_statistics.unknown_DC,
				rasterizer_frame_statistics.unknown_E0, rasterizer_frame_statistics.unknown_E4,
				rasterizer_frame_statistics.unknown_E8, rasterizer_frame_statistics.unknown_EC,
				rasterizer_frame_statistics.unknown_F0);
			tab_stops[0] = x0 + 50;
			draw_string_set_tab_stops(tab_stops, tab_stop_count);
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;

			sprintf(buffer, "|tdecals|t%d|t%d|t%d|n",
				rasterizer_frame_statistics.unknown_4C, rasterizer_frame_statistics.unknown_50,
				rasterizer_frame_statistics.unknown_54);
			tab_stops[0] = x0;
			draw_string_set_tab_stops(tab_stops, tab_stop_count);
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;

			sprintf(buffer, "|tdynamic geometry|t%d/%d|t%d/%d|n",
				rasterizer_frame_statistics.dynamic_vertex_count, rasterizer_frame_statistics.dynamic_vertex_buffer_count,
				rasterizer_frame_statistics.dynamic_triangle_count, rasterizer_frame_statistics.dynamic_triangle_buffer_count);
			tab_stops[0] = x0;
			draw_string_set_tab_stops(tab_stops, tab_stop_count);
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;

			sprintf(buffer, "|t%d dynamic lights|n|t%d lens flares|n",
				rasterizer_frame_statistics.light_count, rasterizer_frame_statistics.lens_flare_count);
			tab_stops[0] = x0;
			draw_string_set_tab_stops(tab_stops, tab_stop_count);
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;
		}
		else if (rasterizer_debug_options.statistics_mode == _statistics_mode_profile)
		{
			short element_index;

			tab_stops[0] = x0;
			tab_stops[1] = x0 + 200;
			tab_stops[2] = x0 + 300;
			tab_stops[3] = 600;
			sprintf(buffer, "|tGPU profile|ttime (msecs)|tdata (bytes)");
			draw_string_set_tab_stops(tab_stops, 4);
			draw_string_set_color(&header_color);
			cursor.y -= 30;
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;
			draw_string_set_color(&highlight_color);

			for (element_index = 0; element_index < NUMBER_OF_PROFILE_ELEMENTS; element_index++)
			{
				real time = rasterizer_profile_query(element_index);

				if (time >= 0.0f)
				{
					sprintf(buffer, "|t%s|t%.2f|t%d", rasterizer_profile_get_string(element_index),
						time * 1000.0f, rasterizer_profile_query_pushbuffer(element_index));
				}
				else
				{
					sprintf(buffer, "|t%s|t----|t0", rasterizer_profile_get_string(element_index));
				}

				rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
				bounds.y0 = cursor.y + line_spacing;
			}

			sprintf(buffer, "|ttotal|t%.2f|t%d|n",
				rasterizer_profile_query(NUMBER_OF_PROFILE_ELEMENTS) * 1000.0f,
				rasterizer_profile_query_pushbuffer(NUMBER_OF_PROFILE_ELEMENTS));
			draw_string_set_color(global_real_argb_yellow);
			bounds.y0 += 4;
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;
		}
		else if (rasterizer_debug_options.statistics_mode == _statistics_mode_memory)
		{
			long total_size = 0;
			long total_used_size = 0;
			struct rasterizer_allocation allocations[NUMBER_OF_ALLOCATIONS] =
			{
				{ "memory pool", 0x18000, 0 },
				{ "dynamic vertices (unlit)", 0x30000, 0 },
				{ "dynamic vertices (lit*)", 0x48, 0x4B000 },
				{ "dynamic vertices (screen)", 0x50000, 0 },
				{ "dynamic vertices (model)", 0x10000, 0 },
				{ "dynamic vertices (detail objects)", 0x20000, 0 },
				{ "dynamic triangles", 0x30000, 0 },
				{ "transparent geometry groups", 0xF000, 0 },
				{ "bump map palette", 0x400, 0 },
				{ "mirror buffers (includes z-buffer*)", 0x96000, 0x4B000 },
				{ "shadow buffers", 0x10000, 0 },
				{ "sun glow buffers*", 0x8000, 0x8000 },
				{ "water buffers", 0x10000, 0 },
				{ "motion sensor buffers*", 0x14000, 0x14000 },
				{ "debug geometry*", 0x1B0000, 0x1B0000 },
				{ "vertex shaders|t~35k last i checked", 0x8C00, 0x3000 }
			};
			MEMORYSTATUS memory_status;
			long allocation_index;

			tab_stops[0] = x0;
			tab_stops[1] = x0 + 300;
			tab_stops[2] = 600;
			sprintf(buffer, "|tallocation|tmemory usage (bytes)");
			draw_string_set_tab_stops(tab_stops, 3);
			draw_string_set_color(&header_color);
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;
			draw_string_set_color(&highlight_color);

			for (allocation_index = 0; allocation_index < NUMBER_OF_ALLOCATIONS; allocation_index++)
			{
				sprintf(buffer, "|t%s|t%d", allocations[allocation_index].name, allocations[allocation_index].size);
				rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
				bounds.y0 = cursor.y + line_spacing;
				total_size += allocations[allocation_index].size;
				total_used_size += allocations[allocation_index].size - allocations[allocation_index].size_not_used;
			}

			sprintf(buffer, "|n|ttotal|t%d (%d)", total_size, total_used_size);
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;

			GlobalMemoryStatus(&memory_status);
			draw_string_set_color(&header_color);
			sprintf(buffer, "|n|tsystem total|t%dKb", memory_status.dwTotalPhys >> 10);
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;
			sprintf(buffer, "|tsystem available|t%dKb", memory_status.dwAvailPhys >> 10);
			rasterizer_draw_string(&bounds, NULL, &cursor, text_flags, buffer);
			bounds.y0 = cursor.y + line_spacing;
			draw_string_set_color(&highlight_color);
		}

		draw_string_set_tab_stops(NULL, 0);
		draw_string_set_color(&default_color);
	}

	if (rasterizer_debug_options.profile_log_enabled)
	{
		if (!profile_log_file)
		{
			profile_log_file = fopen(profile_log_path, "w");

			if (!profile_log_file)
			{
				error(_error_silent, "### ERROR failed to open rasterizer profile log (%s)", profile_log_path);
				rasterizer_debug_options.profile_log_enabled = FALSE;
			}

			profile_log_total_time = 0.0f;
			profile_log_total_pushbuffer = 0;
		}

		if (profile_log_file)
		{
			short element_index;

			for (element_index = 0; element_index < NUMBER_OF_PROFILE_ELEMENTS; element_index++)
			{
				profile_log_times[element_index][profile_log_frame_index] = rasterizer_profile_query(element_index) * 1000.0f;
			}

			profile_log_total_time += rasterizer_profile_query(NUMBER_OF_PROFILE_ELEMENTS) * 1000.0f;
			profile_log_total_pushbuffer += rasterizer_profile_query_pushbuffer(NUMBER_OF_PROFILE_ELEMENTS);

			if (++profile_log_frame_index == PROFILE_LOG_FRAMES)
			{
				fprintf(profile_log_file, "\n");

				for (element_index = 0; element_index < NUMBER_OF_PROFILE_ELEMENTS; element_index++)
				{
					short column;
					short frame_index;

					fprintf(profile_log_file, "%s", rasterizer_profile_get_string(element_index));

					for (column = (short)csstrlen(rasterizer_profile_get_string(element_index)); column < PROFILE_LOG_NAME_WIDTH; column++)
					{
						fprintf(profile_log_file, ".");
					}

					for (frame_index = 0; frame_index < PROFILE_LOG_FRAMES; frame_index++)
					{
						if (profile_log_times[element_index][frame_index] >= 0.0f)
						{
							fprintf(profile_log_file, "%6.2f", profile_log_times[element_index][frame_index]);
						}
						else
						{
							fprintf(profile_log_file, "  ----");
						}
					}

					fprintf(profile_log_file, "\n");
				}

				fprintf(profile_log_file, "average total frame time= %.2f msecs\n", profile_log_total_time * (1.0f / PROFILE_LOG_FRAMES));
				fprintf(profile_log_file, "average total pushbuffer= %d bytes\n", (profile_log_total_pushbuffer + PROFILE_LOG_FRAMES / 2) / PROFILE_LOG_FRAMES);
				fflush(profile_log_file);

				profile_log_frame_index = 0;
				profile_log_total_time = 0.0f;
				profile_log_total_pushbuffer = 0;
			}
		}
	}
	else if (profile_log_file)
	{
		fclose(profile_log_file);
		profile_log_file = NULL;
	}
}

void rasterizer_frame_statistics_end(
	void)
{
}

void rasterizer_frame_statistics_dispose(
	void)
{
	if (rasterizer_frame_statistics_temp_buffer)
	{
		match_free(THIS_FILE, 837, rasterizer_frame_statistics_temp_buffer);
	}
}
