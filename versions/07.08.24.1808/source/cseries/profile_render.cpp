/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_profile.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "cseries/profile_render.h"
#include "cseries/sort.h"
#include "effects/effects.h"
#include "effects/particle.h"
#include "interface/interface.h"
#include "interface/terminal.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/havok_profile.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "render/render_visibility.h"
#include "scenario/scenario.h"
#include "tag_files/files.h"
#include "text/draw_string.h"
#include "text/font_group.h"

#include <string.h>

/* ---------- constants */

enum
{
	k_profile_render_history = 900,
	k_profile_render_value_count = 64,
	k_profile_render_legend_count = 16
};

enum
{
	_profile_graph_pass_lines = 0,
	_profile_graph_pass_text,
	k_profile_graph_pass_count
};

static real const k_profile_graph_seconds = 10.0f;

/* ---------- macros */

#define THIS_FILE "..\\cseries\\profile_render.cpp"

/* ---------- types */

struct profile_value
{
	unsigned long identifier;
	char const *name;
	long display_type;
	real_argb_color color;
	real value_scale;
	unsigned long cumulative_identifier;
	long cumulative_index;
	long history_next_index;
	long history_count;
	real history_values[k_profile_render_history];
	long history_occurrences[k_profile_render_history];
	real history_value_total;
	long history_occurrence_total;
	real current_value;
	long current_occurrence;
	real average_value;
	real average_occurrence;
	real peak_value;
	long peak_occurrence;
	__int64 interval_cycles;
	__int64 perf_counters[2];
};

struct profile_legend
{
	char const *name;
	real_argb_color color;
	real value;
	real value_scale;
};

struct profile_sample
{
	long interval_index;
	real timestamp;
};

struct s_profile_render_globals
{
	bool submitting;
	char mode_name[256];
	long display_count;
	long legend_count;
	profile_legend legends[k_profile_render_legend_count];
	long value_count;
	long old_value_count;
	profile_value values[k_profile_render_value_count];
	long sample_next_index;
	long sample_count;
	profile_sample samples[k_profile_render_history];
};

/* ---------- prototypes */

static long profile_render_find_value(unsigned long identifier);
static long profile_render_find_existing_value(unsigned long identifier);
static void profile_render_build_cumulative_indices(long value_index);

/* ---------- globals */

bool profile_global_dont_render;
bool profile_graph = true;
real profile_graph_zoom = 1.0f;
real profile_graph_speed = 1.0f;
bool profile_list = true;
long profile_list_default_count = 20;

static s_profile_render_globals profile_render_globals;

/* ---------- public code */

void profile_render_reset(void)
{
	csmemset(&profile_render_globals, 0, sizeof(profile_render_globals));
}

void profile_render_submit_begin(char const *mode_name, long display_count, long interval_index, real timestamp)
{
	profile_sample *sample;

	match_assert(THIS_FILE, 171, !profile_render_globals.submitting);
	match_assert(THIS_FILE, 173, mode_name);

	csstrnzcpy(profile_render_globals.mode_name, mode_name, sizeof(profile_render_globals.mode_name));
	csstrnupr(profile_render_globals.mode_name, sizeof(profile_render_globals.mode_name));
	profile_render_globals.display_count = display_count == NONE ? profile_list_default_count : display_count;

	match_assert(THIS_FILE, 179, profile_render_globals.sample_next_index>=0 && profile_render_globals.sample_next_index<k_profile_render_history);
	sample = &profile_render_globals.samples[profile_render_globals.sample_next_index];
	profile_render_globals.sample_next_index = (profile_render_globals.sample_next_index + 1) % k_profile_render_history;
	profile_render_globals.sample_count = MIN(profile_render_globals.sample_count + 1, k_profile_render_history);

	csmemset(sample, 0, sizeof(*sample));
	sample->interval_index = interval_index;
	sample->timestamp = timestamp;

	profile_render_globals.legend_count = 0;
	profile_render_globals.old_value_count = profile_render_globals.value_count;
	profile_render_globals.value_count = 0;
	profile_render_globals.submitting = true;
}

void profile_render_submit_value(unsigned long identifier, char const *name, long display_type, real_rgb_color const *color, unsigned long cumulative_identifier, real current_value, long current_occurrence, real value_scale)
{
	long value_index = profile_render_find_value(identifier);

	if (value_index != NONE)
	{
		profile_value *value = &profile_render_globals.values[value_index];

		match_assert(THIS_FILE, 219, value_index>=0 && value_index<profile_render_globals.value_count);
		match_assert(THIS_FILE, 220, value->identifier==identifier);
		match_assert(THIS_FILE, 221, value_scale>0.0f);

		value->name = name;
		value->display_type = display_type;
		value->color.rgb = *color;
		value->color.alpha = 1.0f;
		value->cumulative_identifier = cumulative_identifier;
		value->value_scale = value_scale;
		value->current_value = current_value;
		value->current_occurrence = current_occurrence;

		match_assert(THIS_FILE, 236, value->history_next_index>=0 && value->history_next_index<k_profile_render_history);

		if (value->history_count == k_profile_render_history)
		{
			value->history_value_total -= value->history_values[value->history_next_index];
			value->history_occurrence_total -= value->history_occurrences[value->history_next_index];

			value->history_value_total = MAX(value->history_value_total, 0.0f);
			value->history_occurrence_total = MAX(value->history_occurrence_total, 0);
		}
		else
		{
			match_assert(THIS_FILE, 249, value->history_count>=0 && value->history_count<k_profile_render_history);
			value->history_count++;
		}

		value->history_values[value->history_next_index] = current_value;
		value->history_occurrences[value->history_next_index] = current_occurrence;
		value->history_value_total += current_value;
		value->history_occurrence_total += current_occurrence;
		value->history_next_index = (value->history_next_index + 1) % k_profile_render_history;

		value->average_value = value->history_value_total / value->history_count;
		value->average_occurrence = (real)(value->history_occurrence_total / value->history_count);

		value->peak_value = MAX(value->peak_value, current_value);
		value->peak_occurrence = MAX(value->peak_occurrence, current_occurrence);

		value->perf_counters[0] = 0;
		value->perf_counters[1] = 0;
	}
}

void profile_render_submit_perf_counters(unsigned long identifier, __int64 cycles_elapsed, __int64 perf_counter0, __int64 perf_counter1)
{
	long value_index = profile_render_find_existing_value(identifier);

	if (value_index != NONE)
	{
		profile_value *value = &profile_render_globals.values[value_index];

		match_assert(THIS_FILE, 286, value_index>=0 && value_index<profile_render_globals.value_count);
		match_assert(THIS_FILE, 287, value->identifier==identifier);

		value->interval_cycles = cycles_elapsed;
		value->perf_counters[0] = perf_counter0;
		value->perf_counters[1] = perf_counter1;
	}
}

void profile_render_submit_legend(char const *name, real_rgb_color const *color, real value, real value_scale)
{
	profile_legend *legend = &profile_render_globals.legends[profile_render_globals.legend_count];

	match_assert(THIS_FILE, 306, name);
	match_assert(THIS_FILE, 307, color);

	match_assert(THIS_FILE, 309, profile_render_globals.legend_count<k_profile_render_legend_count);
	profile_render_globals.legend_count++;

	legend->name = name;
	legend->color.rgb = *color;
	legend->color.alpha = 1.0f;
	legend->value = value;
	legend->value_scale = value_scale;
}

void profile_render_submit_end(void)
{
	long value_index;

	match_assert(THIS_FILE, 324, profile_render_globals.submitting);

	profile_render_globals.old_value_count = 0;
	profile_render_globals.submitting = false;

	for (value_index = 0; value_index < profile_render_globals.value_count; value_index++)
	{
		profile_render_globals.values[value_index].cumulative_index = NONE;
	}

	for (value_index = 0; value_index < profile_render_globals.value_count; value_index++)
	{
		profile_render_build_cumulative_indices(value_index);
	}
}

bool compare_profile_render_globals_values(long value_index0, long value_index1, void const *compare_data)
{
	profile_value const *value0 = &profile_render_globals.values[value_index0];
	profile_value const *value1 = &profile_render_globals.values[value_index1];

	return value1->current_value > value0->current_value;
}

void profile_render_dump_current_frame_info(real frame_msec)
{
	char dump_name[256];
	s_file_reference dump_file;
	unsigned long error_code;

	profile_generate_dump_file_reference(&dump_file, ".txt");
	file_reference_get_fullpath(&dump_file, dump_name);

	if (file_create(&dump_file) && file_open(&dump_file, FLAG(_permission_write_bit), &error_code))
	{
		long index_list[k_profile_render_value_count];

		terminal_printf(global_real_argb_violet, "profile dumping %s", dump_name);

		file_printf(&dump_file, "map name: %s\r\nframe time: %.2f ms\r\n", scenario_get_name(), frame_msec);
		file_printf(&dump_file, "section\t                                              times / # occurrences\r\n");

		for (long index = 0; index < k_profile_render_value_count; index++)
		{
			index_list[index] = index;
		}

		qsort_4byte(index_list, profile_render_globals.value_count, compare_profile_render_globals_values, NULL);

		for (long index = 0; index < profile_render_globals.value_count; index++)
		{
			long value_index = index_list[index];
			profile_value const *value = &profile_render_globals.values[value_index];

			switch (value->display_type)
			{
			case _profile_display_type_time:
				if (value->current_occurrence != 0 || value->peak_occurrence != 0)
				{
					file_printf(&dump_file, "%-50s   %6.2f / %4ld\r\n", value->name, value->current_value, value->current_occurrence);
				}
				else
				{
					file_printf(&dump_file, "%-50s   %6.2f\r\n", value->name, value->current_value);
				}
				break;
			case _profile_display_type_count:
				file_printf(&dump_file, "%-50s   %6.2f\r\n", value->name, value->current_value);
				break;
			default:
				match_unreachable(THIS_FILE, 432);
				break;
			}
		}

		file_close(&dump_file);
	}

	main_save_core_name(dump_name);
}

/* empty in the tools of 2007: what 2004 drew here (summary, graph and list of the profile values) is gone */
void profile_render(void)
{
}

/* ---------- private code */

static long profile_render_find_value(unsigned long identifier)
{
	long found_value_index = NONE;
	long test_value_index;

	match_assert(THIS_FILE, 827, profile_render_globals.submitting);

	if (profile_render_globals.value_count < k_profile_render_value_count)
	{
		long new_value_index = profile_render_globals.value_count;
		profile_value *new_value = &profile_render_globals.values[new_value_index];
		long old_value_index = NONE;

		for (test_value_index = 0; test_value_index < profile_render_globals.old_value_count; test_value_index++)
		{
			if (identifier == profile_render_globals.values[profile_render_globals.value_count + test_value_index].identifier)
			{
				old_value_index = test_value_index;
				break;
			}
		}

		if (old_value_index == 0)
		{
			profile_render_globals.old_value_count--;
		}
		else if (old_value_index != NONE)
		{
			profile_value temp_value = profile_render_globals.values[profile_render_globals.value_count + old_value_index];

			memmove_guarded(new_value + 1, new_value, old_value_index * sizeof(profile_value), profile_render_globals.values, sizeof(profile_render_globals.values));
			*new_value = temp_value;

			profile_render_globals.old_value_count--;
		}
		else
		{
			if (profile_render_globals.old_value_count > 0)
			{
				long room_for_old_values = k_profile_render_value_count - (profile_render_globals.value_count + 1);
				long values_to_move = MIN(profile_render_globals.old_value_count, room_for_old_values);

				if (values_to_move > 0)
				{
					memmove_guarded(new_value + 1, new_value, values_to_move * sizeof(profile_value), profile_render_globals.values, sizeof(profile_render_globals.values));
					profile_render_globals.old_value_count = values_to_move;
				}
			}

			csmemset(new_value, 0, sizeof(*new_value));
			new_value->identifier = identifier;
		}

		found_value_index = new_value_index;
		profile_render_globals.value_count++;
	}

	return found_value_index;
}

static long profile_render_find_existing_value(unsigned long identifier)
{
	long found_value_index = NONE;
	long test_value_index;

	match_assert(THIS_FILE, 908, profile_render_globals.submitting);

	for (test_value_index = 0; test_value_index < profile_render_globals.value_count; test_value_index++)
	{
		if (identifier == profile_render_globals.values[test_value_index].identifier)
		{
			found_value_index = test_value_index;
			break;
		}
	}

	return found_value_index;
}

static void profile_render_build_cumulative_indices(long value_index)
{
	profile_value *value = &profile_render_globals.values[value_index];

	match_assert(THIS_FILE, 927, value_index>=0 && value_index<profile_render_globals.value_count);

	if (value->cumulative_identifier != NONE && value->cumulative_index == NONE)
	{
		long cumulative_index = NONE;
		long test_value_index;

		for (test_value_index = 0; test_value_index < profile_render_globals.value_count; test_value_index++)
		{
			if (profile_render_globals.values[test_value_index].identifier == value->cumulative_identifier)
			{
				cumulative_index = test_value_index;
				break;
			}
		}

		if (cumulative_index != NONE)
		{
#ifdef DEBUG
			long loop_index;
#endif

			value->cumulative_index = cumulative_index;

#ifdef DEBUG
			/* the values must not add up in a circle */
			loop_index = cumulative_index;
			while (loop_index != NONE)
			{
				match_assert(THIS_FILE, 956, loop_index>=0 && loop_index<profile_render_globals.value_count);
				match_assert(THIS_FILE, 957, loop_index!=value_index);
				loop_index = profile_render_globals.values[loop_index].cumulative_index;
			}
#endif
		}
		else
		{
			match_vwarn(THIS_FILE, 966, false, NULL);
		}
	}
}
