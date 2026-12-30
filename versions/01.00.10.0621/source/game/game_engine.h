#ifndef __GAME_ENGINE_H__
#define __GAME_ENGINE_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math_types.h"
#include "saved_games/game_variant.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"

/* ---------- constants */

enum
{
	MAXIMUM_NETGAME_GOALS = 32
};

enum get_score_type
{
	_get_score_individual = 0,
	_get_score_team
};

/* The messages of a game engine begin after these. */
enum
{
	game_engine_message_show_score = 0x16,
	game_engine_message_count = 0x1e
};

enum
{
	_game_engine_spawn_point_obeys_teams_bit = 0,
	_game_engine_show_kills_with_score_bit = 1
};

enum
{
	_game_engine_none = 0,
	_game_engine_ctf,
	_game_engine_slayer,
	_game_engine_oddball,
	_game_engine_king,
	_game_engine_race,
	_game_engine_terminator,
	_game_engine_stub
};

/* ---------- types */

struct game_statistics;
struct scenario_player;
struct weapon_datum;

struct netgame_goal
{
	real_point3d position;
	boolean in_use;
	long player_index;
	short team_index;
	long ignore_player_index;
	short nav_index;
};

struct game_engine_place
{
	short flags;
	short place;
};

struct statistic_buffer
{
	long player_index;
	long score;
	long custom;
	long kills;
	long deaths;
	long assists;
	long place;
};

struct game_engine
{
	char const *name;
	long type;
	void (*dispose)(void);
	boolean (*initialize_for_new_map)(void);
	void (*dispose_from_old_map)(void);
	void (*player_added)(long player_index);
	void (*game_ending)(void);
	void (*game_starting)(void);
	void (*statistics_append)(struct game_statistics *destination, struct game_statistics *source);
	void (*handle_client_message)(long client_index, void *message, short size);
	void (*handle_server_message)(void *message, short size);
	void (*pregame_post_rasterize)(void);
	void (*post_rasterize)(void);
	void (*player_update)(long player_index);
	void (*weapon_update)(long weapon_index, struct weapon_datum *weapon);
	boolean (*weapon_pickup)(long weapon_index, long player_index);
	void (*weapon_drop)(long weapon_index);
	void (*update)(void);
	long (*get_score)(long index, enum get_score_type type);
	unsigned short *(*get_score_string)(long player_index, unsigned short *buffer);
	unsigned short *(*get_score_header_string)(unsigned short *buffer);
	unsigned short *(*get_team_score_string)(long team_index, unsigned short *buffer);
	boolean (*allow_pick_up)(long player_index, long object_index);
	void (*player_damaged_player)(long causing_player_index, long damaged_player_index, boolean melee);
	void (*player_killed_player)(long causing_player_index, long causing_object_index, long dead_player_index, boolean friendly_fire);
	boolean (*display_score)(long player_index, long local_player_index, long target_player_index, unsigned short *buffer, long buffer_size);
	real (*starting_location_rating)(long player_index, struct scenario_player *location);
	void (*prespawn_player_update)(long player_index);
	boolean (*postspawn_player_update)(long player_index);
	long (*player_get_team_index)(long player_index);
	boolean (*goal_matches_player)(long goal_index, long player_index);
	boolean (*test_flag)(long flag);
	boolean (*test_trait)(long player_index, long trait);
	long (*did_player_win)(long player_index);
};

/* ---------- prototypes */

boolean game_engine_running(void);
boolean game_engine_should_spawn_player(long player_index);
void game_engine_prespawn_player_update(long player_index);
void game_engine_postspawn_player_update(long player_index);
boolean game_engine_force_autopickup(long unit_index, long weapon_index);
real_rgb_color game_engine_player_get_change_color(long player_index);
real game_engine_get_starting_location_rating(long player_index, struct scenario_player *starting_location);
void game_engine_weapon_fired(long player_index);
boolean game_engine_infinite_grenades(long player_index);
boolean game_engine_hud_draw_messages(long player_index);
boolean game_engine_has_shield(long player_index);
boolean game_engine_hud_draw_motion_sensor(long player_index);
void game_engine_render_nav_points(short local_player_index);
real_point3d game_engine_get_goal_position(short goal_index);
boolean game_engine_get_state_message(long player_index, unsigned short *buffer, long buffer_length);
boolean game_engine_display_team_indicators(void);
boolean game_engine_force_single_screen(void);
void game_engine_initialize(struct game_variant const *variant);
void game_engine_dispose(void);
void game_engine_initialize_for_new_map(void);
void game_engine_dispose_from_old_map(void);
struct game_variant *game_engine_get_variant(void);
boolean game_engine_has_teams(void);
boolean game_engine_can_score(void);
real game_engine_get_damage_multiplier(long causing_player_index, long damaged_player_index);
void game_engine_end_game(void);
boolean game_engine_player_is_out_of_lives(long player_index);
boolean game_engine_allow_pause(void);
long game_engine_did_player_win_default(long player_index);
long get_ball_definition_index(void);
long find_netgame_flags(real_point3d const *position, real minimum_distance, real maximum_distance, short type, short team_index, long maximum_count, long *flag_indices);
void game_engine_state_message(long player_index, long message, long message_data);
void ticks_to_unicode_time_string(long ticks, long buffer_size, unsigned short *buffer);
long find_netgame_flag(real_point3d const *position, real minimum_distance, real maximum_distance, short type, short team_index);
long get_flag_definition_index(void);
void game_engine_flag_reset(long weapon_index, real_point3d const *position);
boolean game_engine_player_has_flag(long player_index);
void game_engine_player_depower_active_camo(long player_index);
boolean game_engine_man_out(long player_index);
struct game_engine_place game_engine_get_place(long player_index, enum get_score_type type);
unsigned short *get_place_name(struct game_engine_place place);
void game_show_score_team(long team_index, long message);
void game_show_score_you_ally_enemy(long player_index, long you_message, long ally_message, long enemy_message, long message_data);
void game_show_score_extended(long player_index, long message, long message_data);
void game_show_score(long player_index, long message);
void game_engine_set_goal_position(short goal_index, real_point3d const *position, real vertical_offset, char const *descriptor, long player_index, short team_index, long ignore_player_index);
void game_engine_clear_goal_position(short goal_index);
void game_engine_player_killed(long killing_player_index, long killing_object_index, long dead_player_index, boolean friendly_fire);
void game_engine_variant_cleanup(struct game_variant *variant);
struct game_variant game_engine_get_variant_by_name(char const *name);

boolean game_engine_allow_pick_up(long unit_index, long weapon_index);

boolean game_engine_picking_up(long unit_index, long weapon_index);
struct game_variant build_game_variant_slayer(void);
struct game_variant build_game_variant_slayer_pro(void);
struct game_variant build_game_variant_elimination(void);
struct game_variant build_game_variant_phantoms(void);
struct game_variant build_game_variant_endurance(void);
struct game_variant build_game_variant_rockets(void);
struct game_variant build_game_variant_snipers(void);
struct game_variant build_game_variant_oddball(void);
struct game_variant build_game_variant_reverse_tag(void);
struct game_variant build_game_variant_accumulation(void);
struct game_variant build_game_variant_juggernaut(void);
struct game_variant build_game_variant_stalker(void);
struct game_variant build_game_variant_king(void);
struct game_variant build_game_variant_king_pro(void);
struct game_variant build_game_variant_crazy_king(void);
struct game_variant build_game_variant_race(void);
struct game_variant build_game_variant_rally(void);
struct game_variant build_game_variant_ctf(void);
struct game_variant build_game_variant_invasion(void);
struct game_variant build_game_variant_iron_ctf(void);
struct game_variant build_game_variant_ctf_pro(void);
struct game_variant build_game_variant_team_race(void);
struct game_variant build_game_variant_team_rally(void);
struct game_variant build_game_variant_team_oddball(void);
struct game_variant build_game_variant_team_king(void);
struct game_variant build_game_variant_team_slayer(void);
void game_engine_override_map_name(char const *map_name);
void game_engine_playlist_initialize(void);
void game_engine_playlist_begin(void);
void game_engine_playlist_next(char *map_name, struct game_variant *variant, long playlist_type);

/* ---------- globals */

extern struct game_engine *game_engine;

long game_engine_remap_object_definition(long definition_index);
void game_engine_post_rasterize_objects(void);
void game_engine_post_rasterize(void);
boolean game_engine_draw_object_in_motion_sensor(long object_index);
boolean game_engine_get_goal_in_use(short goal_index);
short game_engine_player_get_custom_motion_sensor_positions(long player_index, real_point2d *positions, char *goal_indices, short maximum_count);
void game_engine_nonplayer_post_rasterize(void);
void game_engine_game_starting(void);
void game_engine_player_added(long player_index);
void game_engine_update(void);
void game_engine_switch_to_postgame(void);
boolean game_engine_get_current_stage(struct game_variant *variant, char *map_name);

boolean game_engine_allow_dynamic_lighting(void);

/* ---------- inline code */

boolean match_game_type(long game_engine_type, long count, short const *game_type);

__forceinline unsigned short *game_engine_get_multiplayer_text(long string_index)
{
	long tag_index = tag_loaded(UNICODE_STRING_LIST_TAG, "ui\\multiplayer_game_text");

	return tag_index != NONE ? unicode_string_list_get_string(tag_index, (short)string_index) : L"";
}

#endif
