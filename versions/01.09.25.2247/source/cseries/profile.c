/*
PROFILE.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "game/players.h"
#include "main/main.h"
#include "rasterizer/rasterizer.h"
#include "render/render.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define THIS_FILE "c:\\halo\\SOURCE\\cseries\\profile.c"

/* ---------- constants */

enum
{
	PROFILE_TIMER_FREQUENCY = 733333333,
	PROFILE_FRAME_MESSAGE_SIZE = 0x200,
	MINIMUM_PROFILE_DUMP_TICKS = 8,
	MAXIMUM_PROFILE_FRAMES_BEFORE_LOSS = 3
};

/* ---------- macros */

#define profile_read_timestamp_counter(time) \
	__asm push eax \
	__asm push edx \
	__asm rdtsc \
	__asm mov dword ptr time, eax \
	__asm mov dword ptr time+4, edx \
	__asm pop edx \
	__asm pop eax

#define profile_frame_print(buffer, size) buffer + csstrlen(buffer), size - csstrlen(buffer)

/* ---------- types */

struct profile_timesection
{
	__int64 start_time;
	__int64 end_time;
	real elapsed_msec;
	real self_msec;
};

struct profile_frame
{
	boolean dumped;
	long frame_index;
	__int64 vblank_index;
	short game_tick_count;
	short window_count;
	boolean window_is_player[MAXIMUM_WINDOWS];
	struct profile_timesection frame;
	struct profile_timesection game_ticks[MAXIMUM_GAME_TICKS_PER_FRAME];
	struct profile_timesection windows[MAXIMUM_WINDOWS];
	struct profile_timesection render;
	struct profile_timesection stall;
	struct profile_timesection texture;
	struct profile_timesection idle;
	real seconds_elapsed;
	short lapsed_frames;
	long lapsed_msec;
	boolean lost;
	char message[PROFILE_FRAME_MESSAGE_SIZE];
	real gpu_msec;
	unsigned long pushbuffer_size;
	long stall_count;
	short stall_type;
	real stall_msec;
};

struct profile_globals_type
{
	__int64 timer_frequency;
	short stack_depth;
	boolean stack_reset;
	long history_index;
	short section_count;
	struct profile_section *sections[MAXIMUM_PROFILE_SECTIONS];
	FILE *framedump_file;
	short sort_mode;
	long frames_since_lost;
	boolean framedump_written;
	short current_frame_history_count;
	short current_frame_history_index;
	struct profile_frame history[MAXIMUM_PROFILE_FRAMES];
	struct profile_frame current_frame;
};

/* ---------- prototypes */

static void profile_internal_step(void);
static void profile_timesection_inherit(struct profile_timesection *parent_timesection, struct profile_timesection const *child_timesection);
void find_profile_section(struct profile_section *section);
static void profile_describe_frame(struct profile_frame const *frame, char *buffer, short size);
static void profile_timesection_begin(struct profile_timesection *timesection, __int64 time);
static void profile_timesection_end(struct profile_timesection *timesection, __int64 time);
static void profile_timesection_begin_now(struct profile_timesection *timesection);
static void profile_timesection_end_now(struct profile_timesection *timesection);
static int __cdecl compare_profile_sections(void const *a, void const *b);
static void profile_dump_frame(struct profile_frame *frame);
static void profile_dump_frame_stop(void);
static boolean string_has_prefix(char const *string, char const *prefix);
static void profile_sections_activation(char const *name, boolean active);

/* ---------- globals */

char const *header_strings[NUMBER_OF_PROFILE_DUMP_FORMAT_MODES] =
{
	"section\t                                     total calls / time           av. calls / time      peak calls / time\r\n",
	"|t|rthis frame|taverage|tpeak|n"
};

char const *format_strings[NUMBER_OF_PROFILE_DUMP_FORMAT_MODES] =
{
	"%-50s%6ld / %7.3f            %5.2f / %7.3f            %ld / %7.3f\r\n",
	"|l%s|t|r% 3.2f/% 4ld|t% 3.2f/% 4ld|t% 3.2f/% 4ld|n"
};

boolean profile_timebase_ticks = FALSE;
boolean profile_global_enable = FALSE;
boolean profile_dump_frames = FALSE;
boolean profile_dump_lost_frames = FALSE;

static struct profile_globals_type profile_globals;

/* ---------- public code */

void profile_initialize(void)
{
	short section_index;

	profile_globals.timer_frequency = PROFILE_TIMER_FREQUENCY;

	for (section_index = 0; section_index < profile_globals.section_count; section_index++)
	{
		profile_globals.sections[section_index]->cookie = NONE;
	}

	profile_global_enable = TRUE;
	profile_globals.section_count = 0;
	profile_globals.stack_depth = 0;
	profile_globals.stack_reset = TRUE;
	profile_globals.history_index = 0;
	profile_globals.current_frame_history_count = 0;
	profile_globals.current_frame_history_index = 0;
	profile_globals.frames_since_lost = 999;
	profile_globals.framedump_file = NULL;
}

static void profile_internal_step(void)
{
	if (profile_global_enable)
	{
		short section_index;

		for (section_index = 0; section_index < profile_globals.section_count; section_index++)
		{
			struct profile_section *section = profile_globals.sections[section_index];

			if (section->active)
			{
				section->duration_total_time -= section->duration_time[profile_globals.history_index];
				section->duration_total_calls -= section->duration_calls[profile_globals.history_index];
				section->duration_time[profile_globals.history_index] = section->interval_time;
				section->duration_calls[profile_globals.history_index] = section->interval_calls;
				section->duration_total_time += section->interval_time;
				section->duration_total_calls += section->interval_calls;

				if (section->interval_time > section->peak_interval_time)
				{
					section->peak_interval_time = section->interval_time;
				}
				if (section->interval_calls > section->peak_interval_calls)
				{
					section->peak_interval_calls = section->interval_calls;
				}

				section->total_time += section->interval_time;
				section->total_calls += section->interval_calls;
				section->interval_time = 0;
				section->interval_calls = 0;
				section->interval_count++;
			}
		}
	}

	profile_globals.history_index = (profile_globals.history_index + 1) % k_profile_history_count;
	profile_globals.stack_reset = FALSE;
}

void profile_rasterizer_stats(real gpu_msec, __int64 pushbuffer_size)
{
	profile_globals.current_frame.gpu_msec = gpu_msec;
	profile_globals.current_frame.pushbuffer_size = (unsigned long)pushbuffer_size;
}

static void profile_timesection_inherit(struct profile_timesection *parent_timesection, struct profile_timesection const *child_timesection)
{
	match_assert(THIS_FILE, 434, parent_timesection->self_msec >= child_timesection->elapsed_msec);

	parent_timesection->self_msec -= child_timesection->elapsed_msec;
}

void profile_seconds_elapsed(real seconds_elapsed)
{
	profile_globals.current_frame.seconds_elapsed = seconds_elapsed;
}

void profile_lapsed_frames(short lapsed_frames, boolean synchronized, char const *message)
{
	profile_globals.current_frame.lapsed_frames = lapsed_frames;

	if (lapsed_frames <= 0 && synchronized)
	{
		profile_globals.current_frame.lost = FALSE;
	}
	else
	{
		profile_globals.current_frame.lost = TRUE;
	}

	if (message)
	{
		csstrcpy(profile_globals.current_frame.message, message);
	}
}

void profile_lapsed_msec(long lapsed_msec)
{
	profile_globals.current_frame.lapsed_msec = lapsed_msec;
	profile_globals.current_frame.lost = lapsed_msec > 0;
}

void find_profile_section(struct profile_section *section)
{
	match_assert(THIS_FILE, 559, section);
	match_assert(THIS_FILE, 560, section->active);

	if (section->cookie != NONE)
	{
		match_vassert(THIS_FILE, 566,
			section->cookie >= 0 && section->cookie < profile_globals.section_count && profile_globals.sections[section->cookie] == section,
			"don't call profile_enter_private(), call profile_enter()");
	}
	else
	{
		match_assert(THIS_FILE, 570, profile_globals.section_count<MAXIMUM_PROFILE_SECTIONS);

		section->cookie = profile_globals.section_count++;
		profile_globals.sections[section->cookie] = section;
		csmemset(section->duration_time, 0, sizeof(section->duration_time));
		csmemset(section->duration_calls, 0, sizeof(section->duration_calls));
		section->duration_total_calls = 0;
		section->duration_total_time = 0;
		section->stack_depth = NONE;
		section->interval_count = 0;
		section->interval_time = 0;
		section->interval_calls = 0;
		section->total_time = 0;
		section->total_calls = 0;
		section->peak_interval_time = 0;
		section->peak_interval_calls = 0;
	}
}

void profile_enter_private(struct profile_section *section)
{
	__int64 time;

	find_profile_section(section);
	match_assert(THIS_FILE, 597, section->stack_depth==NONE);

	section->stack_depth = ++profile_globals.stack_depth;
	profile_read_timestamp_counter(time);
	section->start_time = time;
	section->interval_calls++;
}

void profile_exit_private(struct profile_section *section)
{
	if (!profile_globals.stack_reset)
	{
		__int64 time;

		find_profile_section(section);
		match_assert(THIS_FILE, 615, section->stack_depth==profile_globals.stack_depth);

		profile_globals.stack_depth--;
		profile_read_timestamp_counter(time);
		section->interval_time += time - section->start_time;
	}

	section->stack_depth = NONE;
}

static void profile_describe_frame(struct profile_frame const *frame, char *buffer, short size)
{
	short index;
	short game_count;
	short window_count;

	csstrcpy(buffer, "");
	_snprintf(profile_frame_print(buffer, size), "frame %5d vbl %5I64d tot%6.2f",
		frame->frame_index, frame->vblank_index, frame->frame.elapsed_msec);

	if (frame->lapsed_frames > 0)
	{
		if (global_frame_rate_throttle)
		{
			_snprintf(profile_frame_print(buffer, size), "(lost%3d)", frame->lapsed_frames);
		}
		else
		{
			_snprintf(profile_frame_print(buffer, size), "(free%3d)", frame->lapsed_frames);
		}
	}
	else if (frame->lapsed_msec > 0)
	{
		if (global_frame_rate_throttle)
		{
			_snprintf(profile_frame_print(buffer, size), "(l.%3dms)", frame->lapsed_msec);
		}
		else
		{
			_snprintf(profile_frame_print(buffer, size), "(f.%3dms)", frame->lapsed_msec);
		}
	}
	else
	{
		if (frame->lost)
		{
			_snprintf(profile_frame_print(buffer, size), "(slowed) ");
		}
		else
		{
			_snprintf(profile_frame_print(buffer, size), "(synced) ");
		}
	}

	if (frame->idle.self_msec > 0.0f)
	{
		_snprintf(profile_frame_print(buffer, size), "idle%6.2f ", frame->idle.self_msec);
	}
	else
	{
		_snprintf(profile_frame_print(buffer, size), "           ", frame->idle.self_msec);
	}

	game_count = MAX(frame->game_tick_count, MINIMUM_PROFILE_DUMP_TICKS);
	_snprintf(profile_frame_print(buffer, size), "game%2d ", frame->game_tick_count);
	_snprintf(profile_frame_print(buffer, size), " (");
	for (index = 0; index < game_count; index++)
	{
		if (index < frame->game_tick_count)
		{
			_snprintf(profile_frame_print(buffer, size), "%6.2f%s", frame->game_ticks[index].self_msec, index < game_count - 1 ? " " : "");
		}
		else
		{
			_snprintf(profile_frame_print(buffer, size), "      %s", index < game_count - 1 ? " " : "");
		}
	}
	_snprintf(profile_frame_print(buffer, size), ")");

	window_count = MAX(frame->window_count, local_player_count() + 1);
	_snprintf(profile_frame_print(buffer, size), " render%6.2f", frame->render.elapsed_msec);
	_snprintf(profile_frame_print(buffer, size), " (");
	for (index = 0; index < window_count; index++)
	{
		if (index < frame->window_count)
		{
			_snprintf(profile_frame_print(buffer, size), "%s%6.2f%s", frame->window_is_player[index] ? "p" : "n",
				frame->windows[index].self_msec, index < window_count - 1 ? " " : "");
		}
		else
		{
			_snprintf(profile_frame_print(buffer, size), "       %s", index < window_count - 1 ? " " : "");
		}
	}
	_snprintf(profile_frame_print(buffer, size), ")");

	if (frame->stall.self_msec > 0.0f)
	{
		_snprintf(profile_frame_print(buffer, size), "stall%6.2f ", frame->stall.self_msec);
	}
	else
	{
		_snprintf(profile_frame_print(buffer, size), "            ", frame->stall.self_msec);
	}
	if (frame->texture.self_msec > 0.0f)
	{
		_snprintf(profile_frame_print(buffer, size), "tex%6.2f ", frame->texture.self_msec);
	}
	else
	{
		_snprintf(profile_frame_print(buffer, size), "          ", frame->texture.self_msec);
	}
	_snprintf(profile_frame_print(buffer, size), "r-misc %6.2f ", frame->render.self_msec);
	_snprintf(profile_frame_print(buffer, size), "f-misc %6.2f ", frame->frame.self_msec);
	csstrncat(buffer + csstrlen(buffer), frame->message, size - csstrlen(buffer));
}

static void profile_timesection_begin(struct profile_timesection *timesection, __int64 time)
{
	timesection->start_time = time;
}

static void profile_timesection_end(struct profile_timesection *timesection, __int64 time)
{
	real msec;

	timesection->end_time = time;
	msec = (time - timesection->start_time) * 1000.0f / profile_globals.timer_frequency;
	timesection->elapsed_msec += msec;
	timesection->self_msec += msec;
}

static int __cdecl compare_profile_sections(void const *a, void const *b)
{
	struct profile_section *const *section0 = (struct profile_section *const *)a;
	struct profile_section *const *section1 = (struct profile_section *const *)b;
	int result;

	if ((*section0)->active && !(*section1)->active)
	{
		return -1;
	}
	if ((*section1)->active && !(*section0)->active)
	{
		return 1;
	}

	switch (profile_globals.sort_mode)
	{
	default:
		match_unreachable(THIS_FILE, 844);
		break;

	case _profile_sort_total_time:
		if ((*section0)->duration_total_time > (*section1)->duration_total_time)
		{
			result = -1;
		}
		else if ((*section0)->duration_total_time < (*section1)->duration_total_time)
		{
			result = 1;
		}
		else
		{
			result = 0;
		}
		break;

	case _profile_sort_average_time:
	{
		double average0 = !(*section0)->interval_count ? 0.0 : (double)(*section0)->total_time / (*section0)->interval_count;
		double average1 = !(*section1)->interval_count ? 0.0 : (double)(*section1)->total_time / (*section1)->interval_count;

		if (average0 > average1)
		{
			result = -1;
		}
		else if (average0 < average1)
		{
			result = 1;
		}
		else
		{
			result = 0;
		}
		break;
	}

	case _profile_sort_name:
		result = csstrcmp((*section0)->name, (*section1)->name);
		break;
	}

	return result;
}

void profile_dump(char const *name, short sort_mode, short format_mode, short maximum_section_count, char *buffer)
{
	struct profile_section *sections[MAXIMUM_PROFILE_SECTIONS];
	short section_index;
	short section_count = 0;

	match_assert(THIS_FILE, 879, sort_mode>=0 && sort_mode<NUMBER_OF_PROFILE_SORT_MODES);
	match_assert(THIS_FILE, 880, format_mode>=0 && format_mode<NUMBER_OF_PROFILE_DUMP_FORMAT_MODES);
	match_assert(THIS_FILE, 881, maximum_section_count>0);
	match_assert(THIS_FILE, 882, buffer);

	profile_globals.sort_mode = sort_mode;
	csmemcpy(sections, profile_globals.sections, profile_globals.section_count * sizeof(*sections));
	qsort(sections, profile_globals.section_count, sizeof(*sections), compare_profile_sections);

	if (profile_globals.section_count && sections[0]->active)
	{
		sprintf(buffer, header_strings[format_mode]);

		for (section_index = 0; section_index < profile_globals.section_count && section_count < maximum_section_count; section_index++)
		{
			struct profile_section *first_section = sections[section_index];
			long total_calls = 0;
			real time_fraction = 0.0f;
			real average_calls = 0.0f;
			real average_time_ms = 0.0f;
			long peak_calls = 0;
			real peak_time_ms = 0.0f;
			long interval_calls = 0;
			real interval_time_ms = 0.0f;

			if (first_section->active && (!name || strstr(first_section->name, name)))
			{
				do
				{
					struct profile_section *section = sections[section_index];

					total_calls += section->total_calls;
					time_fraction += (double)section->total_time / profile_globals.timer_frequency;
					average_calls += (real)section->total_calls / section->interval_count;
					average_time_ms += (!section->interval_count ? 0.0 : (double)section->total_time / section->interval_count) * 1000.0 / profile_globals.timer_frequency;
					peak_calls += section->peak_interval_calls;
					interval_calls += section->interval_calls;
					peak_time_ms += (double)section->peak_interval_time * 1000.0 / profile_globals.timer_frequency;
					interval_time_ms += (double)section->interval_time * 1000.0 / profile_globals.timer_frequency;
					section_index++;
				}
				while (section_index < profile_globals.section_count && !csstrcmp(sections[section_index]->name, first_section->name));

				switch (format_mode)
				{
				case _profile_dump_format_table:
					sprintf(buffer + csstrlen(buffer), format_strings[format_mode], first_section->name,
						interval_time_ms, interval_calls, average_time_ms, (long)(average_calls + 0.5f),
						peak_time_ms, peak_calls, time_fraction, total_calls);
					break;

				case _profile_dump_format_text:
					sprintf(buffer + csstrlen(buffer), format_strings[format_mode], first_section->name,
						total_calls, time_fraction, average_calls, average_time_ms, peak_calls, peak_time_ms);
					break;
				}

				section_index--;
				section_count++;
			}
		}
	}
}

void profile_dump_to_file(char const *name)
{
	char buffer[0x2000];
	short sort_mode = name && csstrlen(name) ? _profile_sort_average_time : _profile_sort_name;
	FILE *file = fopen("d:\\profile.txt", "a+b");

	if (file)
	{
		profile_dump(name, sort_mode, _profile_dump_format_text, MAXIMUM_PROFILE_SECTIONS, buffer);
		fprintf(file, "%s\r\n", buffer);
	}
	fclose(file);
}

static void profile_dump_frame(struct profile_frame *frame)
{
	if (!profile_globals.framedump_file)
	{
		profile_globals.framedump_file = fopen("d:\\framedump.txt", "wb");
	}

	if (profile_globals.framedump_file && !frame->dumped)
	{
		char buffer[0x200];

		frame->dumped = TRUE;
		profile_describe_frame(frame, buffer, sizeof(buffer));
		fprintf(profile_globals.framedump_file, "%s\r\n", buffer);
		frame->dumped = TRUE;
	}
	profile_globals.framedump_written = TRUE;
}

static void profile_dump_frame_stop(void)
{
	if (profile_globals.framedump_written)
	{
		if (profile_globals.framedump_file)
		{
			fprintf(profile_globals.framedump_file, "\r\n");
			fflush(profile_globals.framedump_file);
		}
		profile_globals.framedump_written = FALSE;
	}
}

static boolean string_has_prefix(char const *string, char const *prefix)
{
	boolean result = TRUE;

	while (*prefix)
	{
		if (*prefix != *string)
		{
			result = FALSE;
			break;
		}
		prefix++;
		string++;
	}

	return result;
}

static void profile_sections_activation(char const *name, boolean active)
{
	boolean all = csstrcmp(name, "*") == 0;
	boolean prefix = *name == '_';
	short section_index;

	for (section_index = 0; section_index < profile_globals.section_count; section_index++)
	{
		struct profile_section *section = profile_globals.sections[section_index];

		if (all || (prefix && string_has_prefix(section->name, name + 1)) || (!prefix && strstr(section->name, name)))
		{
			section->active = active;
		}
	}
}

void profile_sections_activate(char const *name)
{
	profile_sections_activation(name, TRUE);
}

void profile_sections_deactivate(char const *name)
{
	profile_sections_activation(name, FALSE);
}

short profile_find_frame_value(char const *name, short *section_index_reference)
{
	short value = NONE;

	match_assert(THIS_FILE, 1094, name && section_index_reference);

	if (!_stricmp(name, "frame")) value = _profile_value_frame;
	else if (!_stricmp(name, "load")) value = _profile_value_load;
	else if (!_stricmp(name, "game0")) value = _profile_value_game0;
	else if (!_stricmp(name, "game1")) value = _profile_value_game1;
	else if (!_stricmp(name, "game2")) value = _profile_value_game2;
	else if (!_stricmp(name, "game3")) value = _profile_value_game3;
	else if (!_stricmp(name, "game4")) value = _profile_value_game4;
	else if (!_stricmp(name, "game5")) value = _profile_value_game5;
	else if (!_stricmp(name, "game6")) value = _profile_value_game6;
	else if (!_stricmp(name, "game7")) value = _profile_value_game7;
	else if (!_stricmp(name, "player0")) value = _profile_value_player0;
	else if (!_stricmp(name, "player1")) value = _profile_value_player1;
	else if (!_stricmp(name, "player2")) value = _profile_value_player2;
	else if (!_stricmp(name, "player3")) value = _profile_value_player3;
	else if (!_stricmp(name, "nonplayer")) value = _profile_value_nonplayer;
	else if (!_stricmp(name, "render")) value = _profile_value_render;
	else if (!_stricmp(name, "render0")) value = _profile_value_render0;
	else if (!_stricmp(name, "render0_1")) value = _profile_value_render0_1;
	else if (!_stricmp(name, "render0_2")) value = _profile_value_render0_2;
	else if (!_stricmp(name, "render0_3")) value = _profile_value_render0_3;
	else if (!_stricmp(name, "render0_3np")) value = _profile_value_render0_3np;
	else if (!_stricmp(name, "game_render")) value = _profile_value_game_render;
	else if (!_stricmp(name, "stall")) value = _profile_value_stall;
	else if (!_stricmp(name, "texture")) value = _profile_value_texture;
	else if (!_stricmp(name, "idle")) value = _profile_value_idle;
	else if (!_stricmp(name, "dt")) value = _profile_value_dt;
	else if (!_stricmp(name, "gpu")) value = _profile_value_gpu;
	else if (!_stricmp(name, "pushbuffer")) value = _profile_value_pushbuffer;

	*section_index_reference = NONE;

	return value;
}

short profile_find_game_value(char const *name, short *section_index_reference)
{
	match_assert(THIS_FILE, 1224, name && section_index_reference);

	*section_index_reference = NONE;

	return NONE;
}

static __forceinline real profile_frame_player_windows_msec(struct profile_frame const *frame, short maximum_player_count)
{
	real msec = 0.0f;
	short player_count = 0;
	short window_index;

	for (window_index = 0; window_index < frame->window_count && player_count < maximum_player_count; window_index++)
	{
		if (frame->window_is_player[window_index])
		{
			msec += frame->windows[window_index].elapsed_msec;
			player_count++;
		}
	}

	return msec;
}

real profile_frame_get_value(struct profile_frame_iterator *iterator, short value, short section_index)
{
	struct profile_frame const *frame = &profile_globals.history[iterator->current_buffer_index];
	real result = 0.0f;
	short index;

	match_assert(THIS_FILE, 1239, (iterator->current_buffer_index >= 0) && (iterator->current_buffer_index < profile_globals.current_frame_history_count));
	match_assert(THIS_FILE, 1240, iterator->current_buffer_index != profile_globals.current_frame_history_index);

	switch (value)
	{
	case _profile_value_frame:
		result = frame->frame.elapsed_msec;
		break;

	case _profile_value_load:
		result = frame->frame.elapsed_msec - frame->idle.elapsed_msec;
		break;

	case _profile_value_game0:
		if (frame->game_tick_count > 0)
		{
			result = frame->game_ticks[0].elapsed_msec;
		}
		break;

	case _profile_value_player0:
		if (frame->window_count > 0)
		{
			result = frame->windows[0].elapsed_msec;
		}
		break;

	case _profile_value_nonplayer:
		for (index = 0; index < frame->window_count; index++)
		{
			if (!frame->window_is_player[index])
			{
				result = frame->windows[index].elapsed_msec;
				break;
			}
		}
		break;

	case _profile_value_render:
		result = frame->render.elapsed_msec;
		break;

	case _profile_value_render0:
		result = profile_frame_player_windows_msec(frame, 1);
		break;

	case _profile_value_render0_1:
		result = profile_frame_player_windows_msec(frame, 2);
		break;

	case _profile_value_render0_2:
		result = profile_frame_player_windows_msec(frame, 3);
		break;

	case _profile_value_render0_3:
		result = profile_frame_player_windows_msec(frame, 4);
		break;

	case _profile_value_render0_3np:
	{
		short player_count = 0;

		result = 0.0f;
		for (index = 0; index < frame->window_count && player_count < 4; index++)
		{
			boolean player_window = frame->window_is_player[index];

			result += frame->windows[index].elapsed_msec;
			if (player_window)
			{
				player_count++;
			}
		}
		break;
	}

	case _profile_value_game_render:
		result = frame->render.elapsed_msec;
		for (index = 0; index < frame->game_tick_count; index++)
		{
			result += frame->game_ticks[index].elapsed_msec;
		}
		break;

	case _profile_value_stall:
		result = frame->stall.elapsed_msec;
		break;

	case _profile_value_texture:
		result = frame->texture.elapsed_msec;
		break;

	case _profile_value_idle:
		result = frame->idle.elapsed_msec;
		break;

	case _profile_value_dt:
		result = frame->seconds_elapsed * 1000.0f;
		break;

	case _profile_value_gpu:
		result = frame->gpu_msec;
		break;

	case _profile_value_pushbuffer:
		result = (real)(frame->pushbuffer_size / (768.0f * 1024.0f)) * (100.0f / 3.0f);
		break;
	}

	return result;
}

void profile_frame_iterator_new(struct profile_frame_iterator *iterator)
{
	match_assert(THIS_FILE, 1419, iterator);

	iterator->current_buffer_index = NONE;
	iterator->next_buffer_index = (profile_globals.current_frame_history_index + MAXIMUM_PROFILE_FRAMES - 1) % MAXIMUM_PROFILE_FRAMES;
}

boolean profile_frame_iterator_next(struct profile_frame_iterator *iterator, __int64 *vblank_index)
{
	boolean result = FALSE;

	iterator->current_buffer_index = iterator->next_buffer_index;

	if (iterator->current_buffer_index != NONE && iterator->current_buffer_index < profile_globals.current_frame_history_count)
	{
		result = TRUE;

		if (vblank_index)
		{
			*vblank_index = profile_globals.history[iterator->current_buffer_index].vblank_index;
		}

		iterator->next_buffer_index = (iterator->current_buffer_index + MAXIMUM_PROFILE_FRAMES - 1) % MAXIMUM_PROFILE_FRAMES;
		if (iterator->next_buffer_index == profile_globals.current_frame_history_index)
		{
			iterator->next_buffer_index = NONE;
		}
	}

	return result;
}

void profile_frame_get_messages(struct profile_frame_iterator *iterator, long *message_count, long maximum_message_count, char **messages, real *message_start_msec, real *message_end_msec)
{
	match_assert(THIS_FILE, 1463, iterator);
	match_assert(THIS_FILE, 1464, (iterator->current_buffer_index >= 0) && (iterator->current_buffer_index < profile_globals.current_frame_history_count));
	match_assert(THIS_FILE, 1465, iterator->current_buffer_index != profile_globals.current_frame_history_index);
}

long profile_frame_get_stalls(struct profile_frame_iterator *iterator, short *stall_type, real *stall_msec)
{
	struct profile_frame const *frame = &profile_globals.history[iterator->current_buffer_index];

	match_assert(THIS_FILE, 1480, (iterator->current_buffer_index >= 0) && (iterator->current_buffer_index < profile_globals.current_frame_history_count));
	match_assert(THIS_FILE, 1481, iterator->current_buffer_index != profile_globals.current_frame_history_index);

	*stall_type = frame->stall_type;
	*stall_msec = frame->stall_msec;

	return frame->stall_count;
}

void profile_rasterizer_stalls(long stall_count, short stall_type, unsigned long stall_time, long unused, __int64 duration)
{
	profile_timesection_begin(&profile_globals.current_frame.stall, 0);
	profile_timesection_end(&profile_globals.current_frame.stall, duration);

	profile_globals.current_frame.stall_count = stall_count;
	profile_globals.current_frame.stall_type = stall_type;
	profile_globals.current_frame.stall_msec = stall_time * 1000.0f / profile_globals.timer_frequency;
}

static void profile_timesection_begin_now(struct profile_timesection *timesection)
{
	__int64 time;

	profile_read_timestamp_counter(time);
	profile_timesection_begin(timesection, time);
}

static void profile_timesection_end_now(struct profile_timesection *timesection)
{
	__int64 time;

	profile_read_timestamp_counter(time);
	profile_timesection_end(timesection, time);
}

void profile_tick_start(void)
{
	if (profile_timebase_ticks)
	{
		profile_internal_step();
	}

	if (profile_globals.current_frame.game_tick_count < MAXIMUM_GAME_TICKS_PER_FRAME)
	{
		profile_globals.current_frame.game_tick_count++;
	}

	match_assert(THIS_FILE, 311, (profile_globals.current_frame.game_tick_count > 0) && (profile_globals.current_frame.game_tick_count <= MAXIMUM_GAME_TICKS_PER_FRAME));

	profile_timesection_begin_now(&profile_globals.current_frame.game_ticks[profile_globals.current_frame.game_tick_count - 1]);
}

void profile_tick_end(void)
{
	match_assert(THIS_FILE, 320, (profile_globals.current_frame.game_tick_count > 0) && (profile_globals.current_frame.game_tick_count <= MAXIMUM_GAME_TICKS_PER_FRAME));

	profile_timesection_end_now(&profile_globals.current_frame.game_ticks[profile_globals.current_frame.game_tick_count - 1]);
}

void profile_render_start(void)
{
	profile_globals.current_frame.window_count = 0;
	profile_timesection_begin_now(&profile_globals.current_frame.render);
}

void profile_render_end(void)
{
	profile_timesection_end_now(&profile_globals.current_frame.render);
}

void profile_render_window_start(boolean player_window)
{
	if (profile_globals.current_frame.window_count < MAXIMUM_WINDOWS)
	{
		profile_globals.current_frame.window_count++;
		profile_globals.current_frame.window_is_player[profile_globals.current_frame.window_count - 1] = player_window;
	}

	match_assert(THIS_FILE, 353, (profile_globals.current_frame.window_count > 0) && (profile_globals.current_frame.window_count <= MAXIMUM_WINDOWS));

	profile_timesection_begin_now(&profile_globals.current_frame.windows[profile_globals.current_frame.window_count - 1]);
}

void profile_render_window_end(void)
{
	match_assert(THIS_FILE, 362, (profile_globals.current_frame.window_count > 0) && (profile_globals.current_frame.window_count <= MAXIMUM_WINDOWS));

	profile_timesection_end_now(&profile_globals.current_frame.windows[profile_globals.current_frame.window_count - 1]);
}

void profile_texture_start(void)
{
	profile_timesection_begin_now(&profile_globals.current_frame.texture);
}

void profile_texture_end(void)
{
	profile_timesection_end_now(&profile_globals.current_frame.texture);
}

void profile_frame_start(void)
{
	if (!profile_timebase_ticks)
	{
		profile_internal_step();
	}

	csmemset(&profile_globals.current_frame, 0, sizeof(profile_globals.current_frame));
	profile_globals.current_frame.frame_index = render.frame_index;
	profile_globals.current_frame.vblank_index = rasterizer_globals.frame_index;
	profile_globals.current_frame.game_tick_count = 0;
	profile_timesection_begin_now(&profile_globals.current_frame.frame);
}

void profile_frame_end(void)
{
	short index;

	profile_timesection_end_now(&profile_globals.current_frame.frame);

	match_assert(THIS_FILE, 448, (profile_globals.current_frame.game_tick_count >= 0) && (profile_globals.current_frame.game_tick_count <= MAXIMUM_GAME_TICKS_PER_FRAME));
	for (index = 0; index < profile_globals.current_frame.game_tick_count; index++)
	{
		profile_timesection_inherit(&profile_globals.current_frame.frame, &profile_globals.current_frame.game_ticks[index]);
	}

	match_assert(THIS_FILE, 454, (profile_globals.current_frame.window_count >= 0) && (profile_globals.current_frame.window_count <= MAXIMUM_WINDOWS));
	profile_timesection_inherit(&profile_globals.current_frame.frame, &profile_globals.current_frame.render);
	for (index = 0; index < profile_globals.current_frame.window_count; index++)
	{
		profile_timesection_inherit(&profile_globals.current_frame.render, &profile_globals.current_frame.windows[index]);
	}
	profile_timesection_inherit(&profile_globals.current_frame.frame, &profile_globals.current_frame.idle);

	profile_globals.history[profile_globals.current_frame_history_index] = profile_globals.current_frame;
	profile_globals.current_frame_history_count = MAX(profile_globals.current_frame_history_count, profile_globals.current_frame_history_index + 1);
	profile_globals.current_frame_history_index = (profile_globals.current_frame_history_index + 1) % MAXIMUM_PROFILE_FRAMES;

	if (profile_globals.current_frame.lost)
	{
		profile_globals.frames_since_lost = 0;
	}
	else
	{
		profile_globals.frames_since_lost++;
		if (profile_dump_lost_frames && !profile_dump_frames && profile_globals.frames_since_lost > MAXIMUM_PROFILE_FRAMES_BEFORE_LOSS)
		{
			profile_dump_frame_stop();
		}
	}

	if (profile_dump_frames || (profile_dump_lost_frames && profile_globals.frames_since_lost <= MAXIMUM_PROFILE_FRAMES_BEFORE_LOSS))
	{
		index = (profile_globals.current_frame_history_index + MAXIMUM_PROFILE_FRAMES - 3) % MAXIMUM_PROFILE_FRAMES;
		do
		{
			if (index < profile_globals.current_frame_history_count)
			{
				profile_dump_frame(&profile_globals.history[index]);
			}
			index = (index + 1) % MAXIMUM_PROFILE_FRAMES;
		}
		while (index != profile_globals.current_frame_history_index);
	}
}

void profile_idle_start(void)
{
	profile_timesection_begin_now(&profile_globals.current_frame.idle);
}

void profile_idle_end(void)
{
	profile_timesection_end_now(&profile_globals.current_frame.idle);
}
