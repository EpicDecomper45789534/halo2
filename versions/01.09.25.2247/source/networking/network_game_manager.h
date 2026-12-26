#ifndef __NETWORK_GAME_MANAGER_H__
#define __NETWORK_GAME_MANAGER_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

#define MAXIMUM_NETWORK_MACHINE_COUNT 4
#define MAXIMUM_NETWORK_PLAYER_COUNT 16

/* ---------- types */

struct network_player
{
	unsigned short name[12];
	short primary_color_index;
	short icon_index;
	char machine_index;
	char controller_index;
	char team_index;
	char player_list_index;
};

struct network_machine
{
	unsigned short name[32];
	char machine_index;
	byte unknown_41[3];
};

struct network_game_map
{
	long version;
	char name[128];
};

struct network_game_data
{
	unsigned short name[16];
	struct network_game_map map;
	struct game_variant variant;
	byte unknown_10c;
	char minimum_player_count;
	char maximum_player_count;
	char maximum_team_count;
	short difficulty;
	short machine_count;
	struct network_machine machines[MAXIMUM_NETWORK_MACHINE_COUNT];
	short player_count;
	struct network_player players[MAXIMUM_NETWORK_PLAYER_COUNT];
	long random_seed;
	long number_of_games_played;
	boolean game_objects_created;
	byte unknown_431[3];
};

/* ---------- inline code */

static __inline boolean network_machine_is_valid(
	struct network_machine const *machine)
{
	return machine && machine->machine_index >= 0 && machine->machine_index < MAXIMUM_NETWORK_MACHINE_COUNT;
}

/* ---------- prototypes */

void network_game_invalidate_player(struct network_player *player);
boolean network_game_add_machine(struct network_game_data *game, struct network_machine const *machine);
boolean network_game_update_machine(struct network_game_data *game, struct network_machine const *machine);
void xbox_set_machine_name(char const *name);
void network_game_generate_local_machine_name(unsigned short *name);
void network_game_end_and_load_ui(struct network_game_data *game);
void network_game_reset_for_next_round(struct network_game_data *game, boolean load_ui);
void network_game_assign_players_to_team(void);
boolean network_player_is_valid(struct network_player const *player);
void network_game_invalidate_machine(struct network_game_data *game, word machine_index);
boolean network_game_add_player(struct network_game_data *game, struct network_player *player);
boolean network_game_spawn_player(struct network_player *player);
boolean network_game_player_is_valid(struct network_player const *player, struct network_game_data const *game);
void network_game_invalidate(struct network_game_data *game);
boolean network_game_update_player(struct network_game_data *game, struct network_player const *player);
boolean network_game_remove_player(struct network_game_data *game, struct network_player const *player);
boolean network_game_create_game_objects(struct network_game_data *game);
boolean network_game_remove_machine(struct network_game_data *game, struct network_machine const *machine);

#endif
