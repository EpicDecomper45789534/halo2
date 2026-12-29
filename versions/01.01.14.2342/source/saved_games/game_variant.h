#ifndef __GAME_VARIANT_H__
#define __GAME_VARIANT_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	MAXIMUM_GAME_VARIANT_DESCRIPTION_LENGTH = 12
};

enum
{
	_allow_motion_tracker_bit = 0,
	_allow_friendly_navpoints_bit,
	_infinite_grenades_bit,
	_no_shields_bit,
	_always_invisible_bit,
	_generic_starting_equipment_bit
};

/* ---------- types */

struct universal_variant
{
	boolean teams;
	long flags;
	long goal_radar;
	boolean odd_man_out;
	long respawn_time_growth;
	long respawn_time;
	long suicide_penalty;
	long lives;
	real health;
	long score_to_win;
	long weapon_set;
	long vehicle_set;
};

struct ctf_variant
{
	boolean assault;
	boolean reset_on_capture;
	boolean flag_must_reset;
	boolean flag_at_home_to_score;
	long single_flag_time;
};

struct slayer_variant
{
	boolean no_death_bonus;
	boolean no_kill_penalty;
	boolean kill_in_order;
};

struct king_variant
{
	boolean moving_hill;
};

struct oddball_variant
{
	boolean random_start;
	boolean ball_spawn_delay;
	long speed_with_ball;
	long trait_with_ball;
	long trait_without_ball;
	long oddball_ball_type;
	long ball_spawn_count;
};

struct race_variant
{
	long race_type;
	long team_scoring;
};

union game_engine_variant
{
	struct ctf_variant ctf;
	struct slayer_variant slayer;
	struct king_variant king;
	struct oddball_variant oddball;
	struct race_variant race;
};

struct game_variant
{
	unsigned short human_readable_game_description[MAXIMUM_GAME_VARIANT_DESCRIPTION_LENGTH];
	long game_engine_index;
	struct universal_variant universal_variant;
	union game_engine_variant game_engine_variant;
	unsigned short flags;
};

#endif
