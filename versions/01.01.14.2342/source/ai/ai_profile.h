#ifndef __AI_PROFILE_H__
#define __AI_PROFILE_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	AI_METER_HISTORY_TICKS = 60,

	_ai_meter_encounter = 1,
	_ai_meter_actor = 3,
	_ai_meter_actor_active = 4,
	_ai_meter_actor_unit = 6,
	_ai_meter_actor_unit_active = 7,

	_ai_meter_collision_vector = 21,
	_ai_meter_line_of_sight = 22,
	_ai_meter_line_of_fire = 23,
	_ai_meter_path_flood = 24,
	_ai_meter_path_find = 25,
	_ai_meter_action_change = 26,
	_ai_meter_firing_position_selection = 27,
	MAXIMUM_NUMBER_OF_AI_METERS = 28
};

/* ---------- types */

struct ai_meter
{
	short current_count;
	short last_count;
	real average_count;
	long average_total;
	short history_next_index;
	short history_max_index;
	short history_count[AI_METER_HISTORY_TICKS];
};

struct ai_profile_state
{
	boolean disable_ai;
	boolean move_actors_randomly;
	short render_spray;
	boolean show;
	boolean show_stats;
	boolean show_actors;
	boolean show_swarms;
	boolean show_paths;
	boolean show_line_of_sight;
	boolean show_prop_types;
	struct ai_meter meters[MAXIMUM_NUMBER_OF_AI_METERS];
};

/* ---------- globals */

extern struct ai_profile_state ai_profile;

/* ---------- prototypes */

#ifdef DEBUG
void ai_profile_initialize(void);
void ai_profile_dispose(void);
void ai_profile_initialize_for_new_map(void);
void ai_profile_dispose_from_old_map(void);
void ai_profile_update(void);
#else
__inline void ai_profile_initialize(void) {}
__inline void ai_profile_dispose(void) {}
__inline void ai_profile_initialize_for_new_map(void) {}
__inline void ai_profile_dispose_from_old_map(void) {}
__inline void ai_profile_update(void) {}
#endif
void ai_profile_display(char *string);
short ai_profile_change_render_spray(void);
void ai_profile_render(void);

#endif // __AI_PROFILE_H__
