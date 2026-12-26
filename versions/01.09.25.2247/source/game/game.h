#ifndef __GAME_H__
#define __GAME_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

enum
{
	MAXIMUM_PLAYER_NAME_LENGTH = 12,
	MAXIMUM_NUMBER_OF_LOCAL_PLAYERS = 4,
	MAXIMUM_PLAYERS_PER_GAME = 16,
	MULTIPLAYER_MAXIMUM_PLAYERS = 16
};

enum
{
	_game_difficulty_level_easy = 0,
	_game_difficulty_level_normal,
	_game_difficulty_level_hard,
	_game_difficulty_level_impossible,
	NUMBER_OF_GAME_DIFFICULTY_LEVELS
};

/* ---------- types */

struct game_options
{
	unsigned long flags;
	short code_version;
	short difficulty;
	unsigned long random_seed;
	char map_name[256];
};

/* ---------- prototypes */

void game_initialize(void);
void game_dispose(void);
void game_precache_new_map(char const *map_name, boolean precache);
boolean game_map_loading_in_progress(real *progress);
boolean game_load(struct game_options const *options);
void game_unload(void);
void game_initialize_for_new_map(void);
void game_dispose_from_old_map(void);
void game_frame(real dt);
void remove_quitting_players_from_game(void);
void game_tick(void);
void game_options_new(struct game_options *options);
boolean game_options_verify(struct game_options const *options);
void game_initial_pulse(void);
void game_set_players_are_double_speed(boolean players_are_double_speed);
boolean game_players_are_double_speed(void);
void game_difficulty_level_set(short difficulty);
short game_difficulty_level_get(void);
short game_difficulty_level_get_ignore_easy(void);
void game_set_game_variant(struct game_variant const *variant);
void game_set_game_variant_from_name(char const *name);
void game_set_game_engine_index(long game_engine_index);
boolean game_all_quiet(void);
boolean game_safe_to_save(void);
boolean game_safe_to_speak(void);
boolean game_is_cooperative(void);

#endif
