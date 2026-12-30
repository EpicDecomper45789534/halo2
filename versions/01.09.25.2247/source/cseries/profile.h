#ifndef __PROFILE_H__
#define __PROFILE_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_profile_history_count = 120
};

enum
{
	MAXIMUM_PROFILE_SECTIONS = 256,
	MAXIMUM_PROFILE_FRAMES = 256,
	MAXIMUM_GAME_TICKS_PER_FRAME = 150,
	MAXIMUM_WINDOWS = 4
};

enum
{
	_profile_sort_name = 0,
	_profile_sort_average_time,
	_profile_sort_total_time,
	NUMBER_OF_PROFILE_SORT_MODES
};

enum
{
	_profile_dump_format_text = 0,
	_profile_dump_format_table,
	NUMBER_OF_PROFILE_DUMP_FORMAT_MODES
};

enum
{
	_profile_value_frame = 1,
	_profile_value_load,
	_profile_value_game0,
	_profile_value_game1,
	_profile_value_game2,
	_profile_value_game3,
	_profile_value_game4,
	_profile_value_game5,
	_profile_value_game6,
	_profile_value_game7,
	_profile_value_player0,
	_profile_value_player1,
	_profile_value_player2,
	_profile_value_player3,
	_profile_value_nonplayer,
	_profile_value_render0,
	_profile_value_render0_1,
	_profile_value_render0_2,
	_profile_value_render0_3,
	_profile_value_render0_3np,
	_profile_value_render,
	_profile_value_game_render,
	_profile_value_stall,
	_profile_value_texture,
	_profile_value_idle,
	_profile_value_dt,
	_profile_value_gpu,
	_profile_value_pushbuffer
};

/* ---------- macros */

#ifdef DEBUG

#define profile_enter(section) \
	if (profile_global_enable && section.active) \
	{ \
		profile_enter_private(&section); \
	}

#define profile_exit(section) \
	if (profile_global_enable && section.active) \
	{ \
		profile_exit_private(&section); \
	}

/* for a whole function: what is between the two is a scope with a section of its own */
#define profile_function_enter(name) \
	{ \
		static struct profile_section profile_section_##name = { #name, NONE, TRUE }; \
		profile_enter(profile_section_##name)

#define profile_function_exit(name) \
		profile_exit(profile_section_##name) \
	}

#else

#define profile_enter(section)
#define profile_exit(section)
#define profile_function_enter(name) {
#define profile_function_exit(name) }
#define profile_rasterizer_stats(gpu_msec, pushbuffer_size)

#endif

/* ---------- types */

struct profile_section
{
	char const *name;
	long cookie;
	boolean active;
	short stack_depth;
	__int64 start_time;
	long duration_total_calls;
	__int64 duration_total_time;
	long duration_calls[k_profile_history_count];
	__int64 duration_time[k_profile_history_count];
	long interval_count;
	long interval_calls;
	__int64 interval_time;
	long total_calls;
	__int64 total_time;
	long peak_interval_calls;
	__int64 peak_interval_time;
};

struct profile_frame_iterator
{
	short current_buffer_index;
	short next_buffer_index;
};

/* ---------- prototypes */

void profile_initialize(void);
#ifdef DEBUG
void profile_rasterizer_stats(real gpu_msec, __int64 pushbuffer_size);
#endif
void profile_seconds_elapsed(real seconds_elapsed);
void profile_lapsed_frames(short lapsed_frames, boolean synchronized, char const *message);
void profile_lapsed_msec(long lapsed_msec);
void profile_enter_private(struct profile_section *section);
void profile_exit_private(struct profile_section *section);
void profile_dump(char const *name, short sort_mode, short format_mode, short maximum_section_count, char *buffer);
void profile_dump_to_file(char const *name);
void profile_sections_activate(char const *name);
void profile_sections_deactivate(char const *name);
short profile_find_frame_value(char const *name, short *section_index_reference);
short profile_find_game_value(char const *name, short *section_index_reference);
real profile_frame_get_value(struct profile_frame_iterator *iterator, short value, short section_index);
void profile_frame_iterator_new(struct profile_frame_iterator *iterator);
boolean profile_frame_iterator_next(struct profile_frame_iterator *iterator, __int64 *vblank_index);
void profile_frame_get_messages(struct profile_frame_iterator *iterator, long *message_count, long maximum_message_count, char **messages, real *message_start_msec, real *message_end_msec);
long profile_frame_get_stalls(struct profile_frame_iterator *iterator, short *stall_type, real *stall_msec);
void profile_rasterizer_stalls(long stall_count, short stall_type, unsigned long stall_time, long unused, __int64 duration);
void profile_tick_start(void);
void profile_tick_end(void);
void profile_render_start(void);
void profile_render_end(void);
void profile_render_window_start(boolean player_window);
void profile_render_window_end(void);
void profile_texture_start(void);
void profile_texture_end(void);
void profile_frame_start(void);
void profile_frame_end(void);
void profile_idle_start(void);
void profile_idle_end(void);

/* ---------- globals */

extern boolean profile_timebase_ticks;
extern boolean profile_global_enable;
extern boolean profile_dump_frames;
extern boolean profile_dump_lost_frames;
extern boolean profile_display;
extern boolean profile_graph;

#endif
