#ifndef __GAME_STATISTICS_H__
#define __GAME_STATISTICS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

union multiplayer_statistics
{
	struct
	{
		short flag_grabs;
		short flag_returns;
		short flag_scores;
	} ctf;
	struct
	{
		short score;
	} slayer;
	struct
	{
		short time_on_hill;
	} king;
	struct
	{
		short score;
		short time_with_ball;
		short ball_kills;
	} oddball;
	struct
	{
		short last_time;
		short lap_count;
		short best_time;
	} race;
};

struct game_statistics
{
	short sort_key;
	short games_played;
	short games_won;
	short kills_in_a_row;
	short multiple_kills;
	short last_kill_time;
	short kills[4];
	short assists[4];
	short friendly_fire_kills;
	short deaths;
	short suicides;
	long shots_fired;
	long shots_hit;
	long seconds_online;
	short killed_teammate_since_last_death;
	short custom_data_size;
	union multiplayer_statistics multiplayer_statistics;
};

/* ---------- prototypes */

void game_statistics_start(void);
void game_statistics_stop(short winning_team_index);
void game_statistics_record_damage(long object_index, real damage, long owner_player_index, long owner_object_index, short owner_team_index);
void game_statistics_record_kill(long object_index, long owner_player_index, long owner_object_index, short owner_team_index);

#endif
