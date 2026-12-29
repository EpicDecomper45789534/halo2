#ifndef __PLAYERS_H__
#define __PLAYERS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_statistics.h"
#include "math/real_math_types.h"
#include "memory/data.h"
#include "networking/network_server_manager.h"

/* ---------- constants */

enum
{
	_player_powerup_active_camouflage = 0,
	_player_powerup_over_shield,
	NUMBER_OF_PLAYER_POWERUPS
};

/* player_datum.action_result */
enum
{
	_player_action_result_none = 0,
	_player_action_result_pickup_powerup,
	_player_action_result_pickup_weapon,
	_player_action_result_exit_vehicle,
	_player_action_result_4,
	_player_action_result_swap_for_powerup,
	_player_action_result_swap_for_weapon,
	_player_action_result_add_weapon_to_inventory,
	_player_action_result_enter_vehicle,
	_player_action_result_evict_from_vehicle,
	_player_action_result_touch_device,
	_player_action_result_flip_vehicle
};

/* players_get_respawn_failure */
enum
{
	_player_respawn_failure_none = 0,
	_player_respawn_failure_combat,
	_player_respawn_failure_enemies,
	_player_respawn_failure_moving,
	_player_respawn_failure_vehicle
};

/* ---------- types */

struct multiplayer_player_info
{
	real speed_multiplier;
	long teleporter_index;
	long state_message;
	long state_message_data;
	long player_display_index;
	long player_display_count;
	long time_of_death;
	long special;
};

struct player_datum
{
	short identifier;
	short local_player_index;
	unsigned short name[MAXIMUM_PLAYER_NAME_LENGTH];
	long squad_index;
	long team_index;
	long action_object_index;
	short action_result;
	short action_seat_index;
	long respawn_timer;
	long respawn_penalty;
	long unit_index;
	long dead_unit_index;
	short cluster_index;
	boolean swapped_weapons;
	long aim_assist_unit_index;
	long aim_assist_timestamp;
	struct network_player network_player_data;
	short powerup_durations[NUMBER_OF_PLAYER_POWERUPS];
	struct multiplayer_player_info multiplayer;
	struct game_statistics statistics;
	long telefrag_timeout;
	long quit_out_of_game_time;
	boolean is_blocking_teleporter;
	boolean quit_out_of_game;
};

struct players_global_data
{
	long local_player_network_identifier;
	long local_player_indices[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	long local_player_failed_teleport_unit_indices[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	short local_player_count;
	short players_are_double_speed_duration;
	boolean all_dead;
	boolean input_inhibited;
	short bsp_switch_trigger_index;
	short respawn_failure_reason;
	boolean force_respawn;
	signed char local_player_triggered_switch : 4;
	unsigned char bsp_check_recursive_switch_ticks : 4;
	unsigned long combined_pvs[16];
	unsigned long combined_pvs_local[16];
};

/* ---------- macros */

#define player_get(index) (DATUM_GET(player_data, index, struct player_datum))

struct scenario_player;

/* ---------- prototypes */

void players_initialize(void);
void players_initialize_for_new_map(void);
void players_dispose_from_old_map(void);
void players_dispose(void);
long *machine_get_player_list(long machine_index);
boolean local_player_exists(long local_player_index);
long find_unused_local_player_index(void);
long player_new(long machine_index, long player_index, short local_player_index, struct network_player const *network_player_data);
void player_delete(long player_index);
short players_get_respawn_failure(void);
long local_player_get_player_index(short local_player_index);
void local_player_set_player_index(short local_player_index, long player_index);
short local_player_count(void);
short local_player_get_next(short local_player_index);
long player_index_from_unit_index(long unit_index);
boolean player_teleport(long player_index, long source_unit_index, real_point3d const *position);
void player_died(long player_index);
void player_handle_powerup_minor(long player_index, short powerup, short ticks);
boolean players_are_all_dead(void);
void players_set_local_player_unit(short local_player_index, long unit_index);
unsigned long *players_get_combined_pvs_local(void);
unsigned long *players_get_combined_pvs(void);
void player_input_enable(boolean enable);
boolean player_input_enabled(void);
boolean any_player_is_in_the_air(void);
boolean any_player_is_dead(void);
void player_control_fix_for_loaded_game_state(void);
short player_get_starting_location_count(void);
struct scenario_player *player_get_starting_location(short starting_location_index);
void players_handle_deleted_object(long object_index);
void players_update_before_game(void);
void players_update_after_game(void);
void players_debug_render(void);
boolean unit_should_autopick_weapon(long unit_index, long weapon_index);
void players_reconnect_to_structure_bsp(void);
void player_aiming_vector_from_facing(long player_index, real_vector3d *forward, real_euler_angles2d const *facing);

/* ---------- globals */

extern struct data_array *player_data;
extern struct data_array *team_data;
extern struct players_global_data *players_globals;

#endif
