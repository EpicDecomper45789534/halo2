/* ---------- headers */

#include "cseries/cseries.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "cutscene/recorded_animations.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "hs/hs.h"
#include "hs/hs_compile.h"
#include "hs/hs_library_external.h"
#include "hs/hs_runtime.h"
#include "hs/hs_scenario_definitions.h"
#include "hs/object_lists.h"
#include "interface/interface.h"
#include "main/console.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_groups.h"
#include "units/unit_scripting_commands.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\hs\\hs.c"

#define HS_SYNTAX_DATA_SIZE (sizeof(struct data_array) + MAXIMUM_HS_SYNTAX_NODES_PER_SCENARIO * sizeof(struct hs_syntax_node))

enum
{
	_hs_fakery_none = 0,
	_hs_fakery_parenthesize,
	_hs_fakery_set,
	NUMBER_OF_HS_FAKERY_TYPES
};

/* ---------- macros */

#define HS_ARGUMENT(type, index) (*(type *)&arguments[(index)])

/* ---------- prototypes */

extern char const *global_game_difficulty_level_names[];
extern char const *global_game_team_names[];
extern char const *global_ai_default_state_names[];
extern char const *global_actor_type_names[];
extern char const *global_hud_anchor_names[];
extern short const hs_external_global_count;
extern struct hs_global_external *hs_external_globals[];

static boolean hs_rebuild_source_file(struct file_reference *file);

void numeric_countdown_timer_set(long, boolean);
short numeric_countdown_timer_get(short);
void numeric_countdown_timer_stop(void);
void numeric_countdown_timer_restart(void);
void breakable_surfaces_enable(boolean);
void object_set_ranged_attack_inhibited(long, boolean);
void object_set_melee_attack_inhibited(long, boolean);
void objects_dump_memory(void);
void object_scripting_set_collideable(long, boolean);
void objects_scripting_set_scale(long, real, short);
void objects_scripting_attach(long, char const *, long, char const *);
void objects_scripting_detach(long, long);
void garbage_collect_now(void);
void object_cannot_take_damage(long);
void object_can_take_damage(long);
void object_beautify(long, boolean);
void object_definition_predict(long);
void object_pvs_activate(long);
void object_pvs_set_object(long);
void object_pvs_set_camera_point(short);
void object_pvs_clear(void);
boolean lights_enable(boolean);
short scenery_get_animation_time(long);
void scenery_animation_start(long, long, char const *);
void scenery_animation_start_at_frame(long, long, char const *, short);
void render_effects(boolean);
void unit_open(long);
void unit_close(long);
void unit_stop_custom_animation(long);
boolean unit_is_playing_custom_animation(long);
void unit_scripting_set_emotion_animation(long, char const *);
boolean unit_solo_player_integrated_night_vision_is_active(void);
void device_set_never_appears_locked(long, boolean);
real device_get_power(long);
void device_set_power(long, real);
boolean device_set_desired_position(long, real);
real device_get_position(long);
void device_set_actual_position(long, real);
real device_group_get_value(short);
boolean device_group_set_desired_value(short, real);
void device_group_set_actual_value(short, real);
void device_one_sided_set(long, boolean);
void device_operates_automatically_set(long, boolean);
void device_group_change_only_once_more_set(long, boolean);
void breakable_surfaces_reset(void);
void cheat_all_powerups(void);
void cheat_all_weapons(void);
void cheat_all_vehicles(void);
void cheat_teleport_to_camera(void);
void cheat_active_camouflage(void);
void cheat_active_camouflage_local_player(short);
void cheats_load(void);
void ai_scripting_free(long);
void ai_scripting_free_units(long);
void ai_scripting_attach_unit(long, long);
void ai_scripting_attach_free(long, long);
void ai_scripting_detach_unit(long);
void ai_scripting_place(long);
void ai_scripting_kill(long);
void ai_scripting_kill_silent(long);
void ai_scripting_erase(long);
void ai_scripting_erase_all(void);
void ai_scripting_select(long);
void ai_scripting_deselect(void);
void ai_scripting_spawn_actor(long);
void ai_scripting_set_respawn(long, boolean);
void ai_scripting_set_deaf(long, boolean);
void ai_scripting_set_blind(long, boolean);
void ai_scripting_magically_see_encounter(long, long);
void ai_scripting_magically_see_players(long);
void ai_scripting_magically_see_unit(long, long);
void ai_scripting_timer_start(long);
void ai_scripting_timer_expire(long);
void ai_scripting_attack(long);
void ai_scripting_defend(long);
void ai_scripting_retreat(long);
void ai_scripting_maneuver(long);
void ai_scripting_maneuver_enable(long, boolean);
void ai_scripting_migrate(long, long);
void ai_scripting_migrate_and_speak(long, long, char const *);
void ai_scripting_migrate_by_unit(long, long);
void ai_scripting_allegiance(short, short);
void ai_scripting_allegiance_remove(short, short);
short ai_scripting_living_count(long);
real ai_scripting_living_fraction(long);
real ai_scripting_strength(long);
short ai_scripting_swarm_count(long);
short ai_scripting_nonswarm_count(long);
long object_list_from_ai_reference(long);
void ai_scripting_go_to_vehicle(long, long, char const *);
void ai_scripting_go_to_vehicle_override(long, long, char const *);
short ai_scripting_going_to_vehicle(long);
void ai_scripting_exit_vehicle(long);
void ai_scripting_braindead(long, boolean);
void ai_scripting_braindead_by_unit(long, boolean);
void ai_scripting_ignore(long, boolean);
void ai_scripting_prefer_target(long, boolean);
void ai_scripting_teleport_starting_location(long);
void ai_scripting_teleport_starting_location_if_unsupported(long);
void ai_scripting_renew(long);
void ai_scripting_try_to_fight_nothing(long);
void ai_scripting_try_to_fight(long, long);
void ai_scripting_try_to_fight_player(long);
void ai_scripting_command_list(long, short);
void ai_scripting_command_list_by_unit(long, short);
void ai_scripting_command_list_advance(long);
void ai_scripting_command_list_advance_by_unit(long);
short ai_scripting_command_list_status(long);
boolean ai_scripting_is_attacking(long);
void ai_scripting_force_active(long, boolean);
void ai_scripting_force_active_by_unit(long, boolean);
void ai_scripting_set_return_state(long, short);
void ai_scripting_set_current_state(long, short);
void ai_scripting_playfight(long, boolean);
short ai_scripting_status(long);
void ai_scripting_reconnect(void);
void ai_scripting_vehicle_encounter(long, long);
void ai_scripting_vehicle_enterable_distance(long, real);
void ai_scripting_vehicle_enterable_team(long, short);
void ai_scripting_vehicle_enterable_actor_type(long, short);
void ai_scripting_vehicle_enterable_actors(long, long);
void ai_scripting_vehicle_enterable_disable(long);
void ai_scripting_look_at_object(long, long);
void ai_scripting_stop_looking(long);
void ai_scripting_automatic_migration_target(long, boolean);
void ai_scripting_follow_target_disable(long);
void ai_scripting_follow_target_players(long);
void ai_scripting_follow_target_unit(long, long);
void ai_scripting_follow_target_ai(long, long);
void ai_scripting_follow_distance(long, real);
boolean ai_scripting_conversation(short);
void ai_scripting_conversation_stop(short);
void ai_scripting_conversation_advance(short);
short ai_scripting_conversation_line(short);
short ai_scripting_conversation_status(short);
void ai_scripting_link_activation(long, long);
void ai_scripting_berserk(long, boolean);
void ai_scripting_set_team(long, short);
void ai_scripting_allow_charge(long, boolean);
void ai_scripting_allow_dormant(long, boolean);
boolean ai_scripting_allegiance_broken(short, short);
void director_script_camera(boolean);
void scripted_camera_set_absolute(short, short);
void scripted_camera_set(short, short, long);
void scripted_camera_set_animation(long, char const *);
void scripted_camera_set_first_person(long);
void scripted_camera_set_dead(long);
short scripted_camera_time(void);
void director_load_camera(void);
void director_save_camera(void);
void main_reset_map(void);
void main_set_map_name(char const *);
void main_set_multiplayer_map_name(char const *);
void main_set_difficulty(short);
void main_crash(char const *);
void main_print_version(void);
void main_set_game_connection_to_film_playback(void);
void texture_cache_flush(void);
void sound_cache_flush(void);
void profile_graph_toggle(char const *);
void debug_pvs(boolean);
void ai_globals_ai_active(boolean);
void ai_globals_dialogue_triggers_enabled(boolean);
void ai_globals_grenades_enabled(boolean);
void ai_profile_change_render_spray(void);
void ai_debug_sound_point_set(void);
void ai_debug_vocalize(char const *, char const *);
void ai_debug_teleport_to(long);
void ai_debug_speak(char const *);
void ai_debug_speak_list(char const *);
void player_effect_screen_fade_in(real, real, real, short);
void player_effect_screen_fade_out(real, real, real, short);
void cinematic_start(void);
void cinematic_stop(void);
void cinematic_skip_start(void);
void cinematic_skip_stop(void);
void cinematic_show_letterbox(boolean);
void cinematic_set_title(short);
void cinematic_set_title_delayed(short, real);
void cinematic_suppress_bsp_object_creation(boolean);
void attract_mode_start(void);
void main_won_map(void);
void main_lost_map(void);
void main_save_map_safe(void);
void main_save_cancel(void);
void main_save_map_no_timeout(void);
void main_save_map_nonsafe(void);
boolean main_saving_map(void);
void main_revert_map(void);
boolean game_state_reverted(void);
void main_save_core(void);
void main_save_core_name(char const *);
void main_load_core(void);
void main_load_core_at_startup(void);
void main_load_core_name(char const *);
void main_load_core_name_at_startup(char const *);
void main_skip(short);
void scripted_sound_new(long, long, real);
long scripted_sound_time(long);
void scripted_sound_stop(long);
void scripted_foley_predict(long);
void scripted_looping_sound_start(long, long, real);
void scripted_looping_sound_stop(long);
void scripted_looping_sound_set_scale(long, real);
void scripted_looping_sound_set_alternate(long, boolean);
void debug_sound_classes_enable(char const *, boolean);
void debug_sound_classes_set_distances(char const *, real, real);
void debug_sound_classes_set_wet(char const *, real);
void sound_enable(boolean);
void sound_class_set_gain(char const *, real, short);
void player_add_equipment(long, short, boolean);
void debug_player_teleport(short, short);
boolean scripted_show_hud(boolean);
boolean scripted_show_hud_help_text(boolean);
void scripted_hud_set_flashing_state(boolean);
void scripted_hud_restart_flashing(void);
void hud_unit_activate_nav_point_with_flag(short, long, short, real);
void hud_unit_activate_nav_point_with_object(short, long, long, real);
void hud_activate_team_nav_point_with_flag(short, short, short, real);
void hud_activate_team_nav_point_with_object(short, short, long, real);
void hud_unit_deactivate_nav_point_with_flag(long, short);
void hud_unit_deactivate_nav_point_with_object(long, long);
void hud_deactivate_team_nav_point_with_flag(short, short);
void hud_deactivate_team_nav_point_with_object(short, long);
void terminal_clear(void);
void structure_lens_flares_place(void);
void scripted_player_effect_set_translation(real, real, real);
void scripted_player_effect_set_rotation(real, real, real);
void scripted_player_effect_set_rumble(real, real);
void scripted_player_effect_start(real, real);
void scripted_player_effect_stop(real);
void scripted_hud_show_health(boolean);
void scripted_hud_blink_health(boolean);
void scripted_hud_show_shield(boolean);
void scripted_hud_blink_shield(boolean);
void scripted_hud_show_motion_sensor(boolean);
void scripted_hud_blink_motion_sensor(boolean);
void scripted_hud_show_crosshair(boolean);
void scripted_hud_messages_clear(void);
void scripted_hud_set_state_message(short);
void scripted_hud_set_objective(short);
void scripted_hud_set_timer_time(short, short);
void scripted_hud_set_timer_warning_cutoff(short, short);
void scripted_hud_set_timer_position(short, short, short);
void scripted_hud_show_timer(boolean);
void scripted_hud_pause_timer(boolean);
short scripted_hud_get_timer_ticks(void);
void scripted_hud_time_code_show(boolean);
void scripted_hud_time_code_start(boolean);
void scripted_hud_time_code_reset(void);
void rasterizer_decals_flush(void);
void rasterizer_fps_accumulate(void);
void rasterizer_model_ambient_reflection_tint(real, real, real, real);
void rasterizer_lights_reset_for_new_map(void);
void rasterizer_script_screen_effect_set_value(short, real);
void rasterizer_screen_effect_start(boolean);
void rasterizer_screen_effect_set_convolution(short, short, real, real, real);
void rasterizer_screen_effect_set_filter(real, real, real, real, boolean, real);
void rasterizer_screen_effect_set_filter_desaturation_tint(real, real, real);
void rasterizer_screen_effect_set_video(short, real);
void rasterizer_screen_effect_stop(void);
void rasterizer_set_near_clip_distance(real);
void enumerate_memory_units_test(void);
void saved_game_files_delete_all_custom_profiles(void);
void player_ui_fast_setup_network_server(void);
void player_ui_activate_all_solo_levels(void);
void player0_look_invert_pitch(boolean);
boolean player0_look_pitch_is_inverted(void);
boolean player0_joystick_set_is_normal(void);
void ui_widget_debug_show_path(boolean);
void display_scenario_help(short);
void network_game_client_request_immediate_start(void);
void xbox_set_machine_name(char const *);
void ai_scripting_attach_units(long, long);
void ai_scripting_detach_units(long);
void ai_scripting_magically_see_units(long, long);

static void hs_recompile_evaluate(short function_index, long thread_index, boolean initialize);
static void random_range_evaluate(short function_index, long thread_index, boolean initialize);
static void real_random_range_evaluate(short function_index, long thread_index, boolean initialize);
static void hs_doc_evaluate(short function_index, long thread_index, boolean initialize);
static void hs_help_evaluate(short function_index, long thread_index, boolean initialize);

/* ---------- globals */

short const hs_object_type_masks[NUMBER_OF_HS_OBJECT_TYPES] = { 0xffff, 3, 2, 4, 0x380, 0x40 };

tag const hs_tag_reference_type_group_tags[NUMBER_OF_HS_TAG_REFERENCE_TYPES] =
{
	0x736e6421, /* 'snd!' */
	0x65666665, /* 'effe' */
	0x6a707421, /* 'jpt!' */
	0x6c736e64, /* 'lsnd' */
	0x616e7472, /* 'antr' */
	0x61637476, /* 'actv' */
	0x6a707421, /* 'jpt!' */
	0x6f626a65  /* 'obje' */
};

short const hs_type_sizes[NUMBER_OF_HS_NODE_TYPES] =
{
	0, 0, 0, 0, 0, 1, 4, 2, 4, 4, 4, 2, 2, 2, 2, 2, 2, 4, 2, 2, 2, 2, 2, 4, 4,
	4, 4, 4, 4, 4, 4, 4, 2, 2, 2, 2, 2, 4, 4, 4, 4, 4, 4, 2, 2, 2, 2, 2, 2
};

boolean const _hs_type_boolean_default = FALSE;
real const _hs_type_real_default = 0.0f;
short const _hs_type_short_integer_default = 0;
long const _hs_type_long_integer_default = 0;
char const *_hs_type_string_default = "";
short const _hs_type_script_default = NONE;
short const _hs_type_trigger_volume_default = NONE;
short const _hs_type_cutscene_flag_default = NONE;
short const _hs_type_cutscene_camera_point_default = NONE;
short const _hs_type_cutscene_title_default = NONE;
short const _hs_type_cutscene_recording_default = NONE;
short const _hs_type_device_group_default = NONE;
long const _hs_type_ai_default = NONE;
short const _hs_type_ai_command_list_default = NONE;
short const _hs_type_starting_profile_default = NONE;
short const _hs_type_conversation_default = NONE;
short const _hs_type_navpoint_default = NONE;
short const _hs_type_hud_message_default = NONE;
long const _hs_type_object_list_default = NONE;
long const _hs_type_sound_default = NONE;
long const _hs_type_looping_sound_default = NONE;
long const _hs_type_effect_default = NONE;
long const _hs_type_damage_default = NONE;
long const _hs_type_animation_graph_default = NONE;
long const _hs_type_actor_variant_default = NONE;
long const _hs_type_damage_effect_default = NONE;
long const _hs_type_object_definition_default = NONE;
short const _hs_type_enum_game_difficulty_default = NONE;
short const _hs_type_enum_team_default = NONE;
short const _hs_type_enum_ai_default_state_default = NONE;
short const _hs_type_enum_actor_type_default = NONE;
short const _hs_type_enum_hud_corner_default = NONE;
short const _hs_type_object_name_default = NONE;
long const _hs_type_object_default = NONE;
long const _hs_type_unit_default = NONE;
long const _hs_type_vehicle_default = NONE;
long const _hs_type_weapon_default = NONE;
long const _hs_type_device_default = NONE;
long const _hs_type_scenery_default = NONE;


static boolean hs_recompile_pending;
static boolean hs_syntax_data_allocated;
struct data_array *hs_syntax_data;
static short enumeration_count;
static short enumeration_maximum_count;
static char const **enumeration_results;
static char const *enumeration_substring;

static struct hs_function_definition const begin_definition =
{
	_hs_passthrough,
	"begin",
	hs_parse_begin,
	hs_evaluate_begin,
	"returns the last expression in a sequence after evaluating the sequence in order.",
	"<expression(s)>",
	0
};

static struct hs_function_definition const begin_random_definition =
{
	_hs_passthrough,
	"begin_random",
	hs_parse_begin,
	hs_evaluate_begin_random,
	"evaluates the sequence of expressions in random order and returns the last value evaluated.",
	"<expression(s)>",
	0
};

static struct hs_function_definition const if_definition =
{
	_hs_passthrough,
	"if",
	hs_parse_if,
	hs_evaluate_if,
	"returns one of two values based on the value of a condition.",
	"<boolean> <then> [<else>]",
	0
};

static struct hs_function_definition const cond_definition =
{
	_hs_passthrough,
	"cond",
	hs_parse_cond,
	NULL,
	"returns the value associated with the first true condition.",
	"(<boolean1> <result1>) [(<boolean2> <result2>) [...]]",
	0
};

static struct hs_function_definition const set_definition =
{
	_hs_passthrough,
	"set",
	hs_parse_set,
	hs_evaluate_set,
	"set the value of a global variable.",
	"<variable name> <expression>",
	0
};

static struct hs_function_definition const and_definition =
{
	_hs_type_boolean,
	"and",
	hs_parse_logical,
	hs_evaluate_logical,
	"returns true if all specified expressions are true.",
	"<boolean(s)>",
	0
};

static struct hs_function_definition const or_definition =
{
	_hs_type_boolean,
	"or",
	hs_parse_logical,
	hs_evaluate_logical,
	"returns true if any specified expressions are true.",
	"<boolean(s)>",
	0
};

static struct hs_function_definition const add_definition =
{
	_hs_type_real,
	"+",
	hs_parse_arithmetic,
	hs_evaluate_arithmetic,
	"returns the sum of all specified expressions.",
	"<number(s)>",
	0
};

static struct hs_function_definition const subtract_definition =
{
	_hs_type_real,
	"-",
	hs_parse_arithmetic,
	hs_evaluate_arithmetic,
	"returns the difference of two expressions.",
	"<number> <number>",
	0
};

static struct hs_function_definition const multiply_definition =
{
	_hs_type_real,
	"*",
	hs_parse_arithmetic,
	hs_evaluate_arithmetic,
	"returns the product of all specified expressions.",
	"<number(s)>",
	0
};

static struct hs_function_definition const divide_definition =
{
	_hs_type_real,
	"/",
	hs_parse_arithmetic,
	hs_evaluate_arithmetic,
	"returns the quotient of two expressions.",
	"<number> <number>",
	0
};

static struct hs_function_definition const min_definition =
{
	_hs_type_real,
	"min",
	hs_parse_arithmetic,
	hs_evaluate_arithmetic,
	"returns the minimum of all specified expressions.",
	"<number(s)>",
	0
};

static struct hs_function_definition const max_definition =
{
	_hs_type_real,
	"max",
	hs_parse_arithmetic,
	hs_evaluate_arithmetic,
	"returns the maximum of all specified expressions.",
	"<number(s)>",
	0
};

static struct hs_function_definition const equal_definition =
{
	_hs_type_boolean,
	"=",
	hs_parse_equality,
	hs_evaluate_equality,
	"returns true if two expressions are equal",
	"<expression> <expression>",
	0
};

static struct hs_function_definition const not_equal_definition =
{
	_hs_type_boolean,
	"!=",
	hs_parse_equality,
	hs_evaluate_equality,
	"returns true if two expressions are not equal",
	"<expression> <expression>",
	0
};

static struct hs_function_definition const gt_definition =
{
	_hs_type_boolean,
	">",
	hs_parse_inequality,
	hs_evaluate_inequality,
	"returns true if the first number is larger than the second.",
	"<number> <number>",
	0
};

static struct hs_function_definition const lt_definition =
{
	_hs_type_boolean,
	"<",
	hs_parse_inequality,
	hs_evaluate_inequality,
	"returns true if the first number is smaller than the second.",
	"<number> <number>",
	0
};

static struct hs_function_definition const gte_definition =
{
	_hs_type_boolean,
	">=",
	hs_parse_inequality,
	hs_evaluate_inequality,
	"returns true if the first number is larger than or equal to the second.",
	"<number> <number>",
	0
};

static struct hs_function_definition const lte_definition =
{
	_hs_type_boolean,
	"<=",
	hs_parse_inequality,
	hs_evaluate_inequality,
	"returns true if the first number is smaller than or equal to the second.",
	"<number> <number>",
	0
};

static struct hs_function_definition const sleep_definition =
{
	_hs_type_void,
	"sleep",
	hs_parse_sleep,
	hs_evaluate_sleep,
	"pauses execution of this script (or, optionally, another script) for the specified number of ticks.",
	"<short> [<script>]",
	0
};

static struct hs_function_definition const sleep_until_definition =
{
	_hs_type_void,
	"sleep_until",
	hs_parse_sleep_until,
	hs_evaluate_sleep_until,
	"pauses execution of this script until the specified condition is true, checking once per second unless a different number of ticks is specified.",
	"<boolean> [<short>]",
	0
};

static struct hs_function_definition const wake_definition =
{
	_hs_type_void,
	"wake",
	hs_parse_wake,
	hs_evaluate_wake,
	"wakes a sleeping script in the next update.",
	"<script name>",
	0
};

static struct hs_function_definition const inspect_definition =
{
	_hs_type_void,
	"inspect",
	hs_parse_inspect,
	hs_evaluate_inspect,
	"prints the value of an expression to the screen for debugging purposes.",
	"<expression>",
	0
};

static struct hs_function_definition const object_to_unit_definition =
{
	_hs_type_unit,
	"unit",
	hs_parse_object_cast_up,
	hs_evaluate_object_cast_up,
	"converts an object to a unit.",
	"<object>",
	0
};

static struct hs_function_definition const debug_communication_suppress_definition =
{
	_hs_type_void,
	"ai_debug_communication_suppress",
	hs_parse_debug_string,
	hs_evaluate_debug_string,
	"suppresses (or stops suppressing) a set of AI communication types.",
	"<string(s)>",
	0
};

static struct hs_function_definition const debug_communication_ignore_definition =
{
	_hs_type_void,
	"ai_debug_communication_ignore",
	hs_parse_debug_string,
	hs_evaluate_debug_string,
	"ignores (or stops ignoring) a set of AI communication types when printing out communications.",
	"<string(s)>",
	0
};

static struct hs_function_definition const debug_communication_focus_definition =
{
	_hs_type_void,
	"ai_debug_communication_focus",
	hs_parse_debug_string,
	hs_evaluate_debug_string,
	"focuses (or stops focusing) a set of unit vocalization types.",
	"<string(s)>",
	0
};

static void hs_not_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = hs_not(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const hs_not_definition =
{
	_hs_type_boolean,
	"not",
	hs_macro_function_parse,
	hs_not_evaluate,
	"returns the opposite of the expression.",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void hs_print_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_print(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_print_definition =
{
	_hs_type_void,
	"print",
	hs_macro_function_parse,
	hs_print_evaluate,
	"prints a string to the console.",
	NULL,
	1,
	{ _hs_type_string }
};

static void hs_players_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(long *)&result = hs_players();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const hs_players_definition =
{
	_hs_type_object_list,
	"players",
	hs_macro_function_parse,
	hs_players_evaluate,
	"returns a list of the players",
	NULL,
	0
};

static void hs_teleport_players_not_in_trigger_volume_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_teleport_players_not_in_trigger_volume(HS_ARGUMENT(short, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_teleport_players_not_in_trigger_volume_definition =
{
	_hs_type_void,
	"volume_teleport_players_not_inside",
	hs_macro_function_parse,
	hs_teleport_players_not_in_trigger_volume_evaluate,
	"moves all players outside a specified trigger volume to a specified flag.",
	NULL,
	2,
	{ _hs_type_trigger_volume, _hs_type_cutscene_flag }
};

static void scenario_trigger_volume_test_object_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = scenario_trigger_volume_test_object(HS_ARGUMENT(short, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const scenario_trigger_volume_test_object_definition =
{
	_hs_type_boolean,
	"volume_test_object",
	hs_macro_function_parse,
	scenario_trigger_volume_test_object_evaluate,
	"returns true if the specified object is within the specified volume.",
	NULL,
	2,
	{ _hs_type_trigger_volume, _hs_type_object }
};

static void hs_trigger_volume_test_objects_any_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = hs_trigger_volume_test_objects_any(HS_ARGUMENT(short, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const hs_trigger_volume_test_objects_any_definition =
{
	_hs_type_boolean,
	"volume_test_objects",
	hs_macro_function_parse,
	hs_trigger_volume_test_objects_any_evaluate,
	"returns true if any of the specified objects are within the specified volume.",
	NULL,
	2,
	{ _hs_type_trigger_volume, _hs_type_object_list }
};

static void hs_trigger_volume_test_objects_all_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = hs_trigger_volume_test_objects_all(HS_ARGUMENT(short, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const hs_trigger_volume_test_objects_all_definition =
{
	_hs_type_boolean,
	"volume_test_objects_all",
	hs_macro_function_parse,
	hs_trigger_volume_test_objects_all_evaluate,
	"returns true if any of the specified objects are within the specified volume.",
	NULL,
	2,
	{ _hs_type_trigger_volume, _hs_type_object_list }
};

static void hs_object_create_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_object_create(HS_ARGUMENT(short, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_object_create_definition =
{
	_hs_type_void,
	"object_create",
	hs_macro_function_parse,
	hs_object_create_evaluate,
	"creates an object from the scenario.",
	NULL,
	1,
	{ _hs_type_object_name }
};

static void hs_object_destroy_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_object_destroy(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_object_destroy_definition =
{
	_hs_type_void,
	"object_destroy",
	hs_macro_function_parse,
	hs_object_destroy_evaluate,
	"destroys an object.",
	NULL,
	1,
	{ _hs_type_object }
};

static void hs_object_create_anew_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_object_create_anew(HS_ARGUMENT(short, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_object_create_anew_definition =
{
	_hs_type_void,
	"object_create_anew",
	hs_macro_function_parse,
	hs_object_create_anew_evaluate,
	"creates an object, destroying it first if it already exists.",
	NULL,
	1,
	{ _hs_type_object_name }
};

static void hs_object_create_containing_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_object_create_containing(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_object_create_containing_definition =
{
	_hs_type_void,
	"object_create_containing",
	hs_macro_function_parse,
	hs_object_create_containing_evaluate,
	"creates all objects from the scenario whose names contain the given substring.",
	NULL,
	1,
	{ _hs_type_string }
};

static void hs_object_create_anew_containing_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_object_create_anew_containing(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_object_create_anew_containing_definition =
{
	_hs_type_void,
	"object_create_anew_containing",
	hs_macro_function_parse,
	hs_object_create_anew_containing_evaluate,
	"creates anew all objects from the scenario whose names contain the given substring.",
	NULL,
	1,
	{ _hs_type_string }
};

static void hs_object_destroy_containing_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_object_destroy_containing(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_object_destroy_containing_definition =
{
	_hs_type_void,
	"object_destroy_containing",
	hs_macro_function_parse,
	hs_object_destroy_containing_evaluate,
	"destroys all objects from the scenario whose names contain the given substring.",
	NULL,
	1,
	{ _hs_type_string }
};

static void hs_object_destroy_all_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	hs_object_destroy_all();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const hs_object_destroy_all_definition =
{
	_hs_type_void,
	"object_destroy_all",
	hs_macro_function_parse,
	hs_object_destroy_all_evaluate,
	"destroys all non player objects.",
	NULL,
	0
};

static void hs_object_teleport_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_object_teleport(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_object_teleport_definition =
{
	_hs_type_void,
	"object_teleport",
	hs_macro_function_parse,
	hs_object_teleport_evaluate,
	"moves the specified object to the specified flag.",
	NULL,
	2,
	{ _hs_type_object, _hs_type_cutscene_flag }
};

static void hs_object_set_facing_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_object_set_facing(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_object_set_facing_definition =
{
	_hs_type_void,
	"object_set_facing",
	hs_macro_function_parse,
	hs_object_set_facing_evaluate,
	"turns the specified object in the direction of the specified flag.",
	NULL,
	2,
	{ _hs_type_object, _hs_type_cutscene_flag }
};

static void hs_object_set_shield_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_object_set_shield(HS_ARGUMENT(long, 0), HS_ARGUMENT(real, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_object_set_shield_definition =
{
	_hs_type_void,
	"object_set_shield",
	hs_macro_function_parse,
	hs_object_set_shield_evaluate,
	"sets the shield vitality of the specified object (between 0 and 1).",
	NULL,
	2,
	{ _hs_type_object, _hs_type_real }
};

static void hs_object_set_permutation_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_object_set_permutation(HS_ARGUMENT(long, 0), HS_ARGUMENT(char const *, 1), HS_ARGUMENT(char const *, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_object_set_permutation_definition =
{
	_hs_type_void,
	"object_set_permutation",
	hs_macro_function_parse,
	hs_object_set_permutation_evaluate,
	"sets the desired region (use \"\" for all regions) to the permutation with the given name, e.g. (object_set_permutation flood \"right arm\" ~damaged)",
	NULL,
	3,
	{ _hs_type_object, _hs_type_string, _hs_type_string }
};

static void hs_object_list_get_element_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(long *)&result = hs_object_list_get_element(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const hs_object_list_get_element_definition =
{
	_hs_type_object,
	"list_get",
	hs_macro_function_parse,
	hs_object_list_get_element_evaluate,
	"returns an item in an object list.",
	NULL,
	2,
	{ _hs_type_object_list, _hs_type_short_integer }
};

static void object_list_count_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(short *)&result = object_list_count(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const object_list_count_definition =
{
	_hs_type_short_integer,
	"list_count",
	hs_macro_function_parse,
	object_list_count_evaluate,
	"returns the number of objects in a list",
	NULL,
	1,
	{ _hs_type_object_list }
};

static void hs_effect_new_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_effect_new(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_effect_new_definition =
{
	_hs_type_void,
	"effect_new",
	hs_macro_function_parse,
	hs_effect_new_evaluate,
	"starts the specified effect at the specified flag.",
	NULL,
	2,
	{ _hs_type_effect, _hs_type_cutscene_flag }
};

static void hs_effect_new_from_object_marker_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_effect_new_from_object_marker(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1), HS_ARGUMENT(char const *, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_effect_new_from_object_marker_definition =
{
	_hs_type_void,
	"effect_new_on_object_marker",
	hs_macro_function_parse,
	hs_effect_new_from_object_marker_evaluate,
	"starts the specified effect on the specified object at the specified marker.",
	NULL,
	3,
	{ _hs_type_effect, _hs_type_object, _hs_type_string }
};

static void hs_damage_new_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_damage_new(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_damage_new_definition =
{
	_hs_type_void,
	"damage_new",
	hs_macro_function_parse,
	hs_damage_new_evaluate,
	"causes the specified damage at the specified flag.",
	NULL,
	2,
	{ _hs_type_damage, _hs_type_cutscene_flag }
};

static void hs_damage_object_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_damage_object(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_damage_object_definition =
{
	_hs_type_void,
	"damage_object",
	hs_macro_function_parse,
	hs_damage_object_evaluate,
	"causes the specified damage at the specified object.",
	NULL,
	2,
	{ _hs_type_damage, _hs_type_object }
};

static void hs_objects_can_see_object_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = hs_objects_can_see_object(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1), HS_ARGUMENT(real, 2));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const hs_objects_can_see_object_definition =
{
	_hs_type_boolean,
	"objects_can_see_object",
	hs_macro_function_parse,
	hs_objects_can_see_object_evaluate,
	"returns true if any of the specified units are looking within the specified number of degrees of the object.",
	NULL,
	3,
	{ _hs_type_object_list, _hs_type_object, _hs_type_real }
};

static void hs_objects_can_see_flag_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = hs_objects_can_see_flag(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1), HS_ARGUMENT(real, 2));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const hs_objects_can_see_flag_definition =
{
	_hs_type_boolean,
	"objects_can_see_flag",
	hs_macro_function_parse,
	hs_objects_can_see_flag_evaluate,
	"returns true if any of the specified units are looking within the specified number of degrees of the flag.",
	NULL,
	3,
	{ _hs_type_object_list, _hs_type_cutscene_flag, _hs_type_real }
};

static void hs_objects_delete_by_definition_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_objects_delete_by_definition(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_objects_delete_by_definition_definition =
{
	_hs_type_void,
	"objects_delete_by_definition",
	hs_macro_function_parse,
	hs_objects_delete_by_definition_evaluate,
	"deletes all objects of type <definition>",
	NULL,
	1,
	{ _hs_type_object_definition }
};

static void hs_sound_set_gain_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_sound_set_gain(HS_ARGUMENT(char const *, 0), HS_ARGUMENT(real, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_sound_set_gain_definition =
{
	_hs_type_void,
	"sound_set_gain",
	hs_macro_function_parse,
	hs_sound_set_gain_evaluate,
	"absolutely do not use this",
	NULL,
	2,
	{ _hs_type_string, _hs_type_real }
};

static void hs_sound_get_gain_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(real *)&result = hs_sound_get_gain(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const hs_sound_get_gain_definition =
{
	_hs_type_real,
	"sound_get_gain",
	hs_macro_function_parse,
	hs_sound_get_gain_evaluate,
	"absolutely do not use this either",
	NULL,
	1,
	{ _hs_type_string }
};

static struct hs_function_definition const hs_recompile_definition =
{
	_hs_type_void,
	"script_recompile",
	hs_macro_function_parse,
	hs_recompile_evaluate,
	"recompiles scripts.",
	NULL,
	0
};

static struct hs_function_definition const hs_doc_definition =
{
	_hs_type_void,
	"script_doc",
	hs_macro_function_parse,
	hs_doc_evaluate,
	"saves a file called hs_doc.txt with parameters for all script commands.",
	NULL,
	0
};

static struct hs_function_definition const hs_help_definition =
{
	_hs_type_void,
	"help",
	hs_macro_function_parse,
	hs_help_evaluate,
	"prints a description of the named function.",
	NULL,
	1,
	{ _hs_type_string }
};

static struct hs_function_definition const random_range_definition =
{
	_hs_type_short_integer,
	"random_range",
	hs_macro_function_parse,
	random_range_evaluate,
	"returns a random value in the range [lower bound, upper bound)",
	NULL,
	2,
	{ _hs_type_short_integer, _hs_type_short_integer }
};

static struct hs_function_definition const real_random_range_definition =
{
	_hs_type_real,
	"real_random_range",
	hs_macro_function_parse,
	real_random_range_evaluate,
	"returns a random value in the range [lower bound, upper bound)",
	NULL,
	2,
	{ _hs_type_real, _hs_type_real }
};

static void numeric_countdown_timer_set_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		numeric_countdown_timer_set(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const numeric_countdown_timer_set_definition =
{
	_hs_type_void,
	"numeric_countdown_timer_set",
	hs_macro_function_parse,
	numeric_countdown_timer_set_evaluate,
	"<milliseconds>, <auto_start>",
	NULL,
	2,
	{ _hs_type_long_integer, _hs_type_boolean }
};

static void numeric_countdown_timer_get_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(short *)&result = numeric_countdown_timer_get(HS_ARGUMENT(short, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const numeric_countdown_timer_get_definition =
{
	_hs_type_short_integer,
	"numeric_countdown_timer_get",
	hs_macro_function_parse,
	numeric_countdown_timer_get_evaluate,
	"<digit_index>",
	NULL,
	1,
	{ _hs_type_short_integer }
};

static void numeric_countdown_timer_stop_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	numeric_countdown_timer_stop();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const numeric_countdown_timer_stop_definition =
{
	_hs_type_void,
	"numeric_countdown_timer_stop",
	hs_macro_function_parse,
	numeric_countdown_timer_stop_evaluate,
	"",
	NULL,
	0
};

static void numeric_countdown_timer_restart_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	numeric_countdown_timer_restart();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const numeric_countdown_timer_restart_definition =
{
	_hs_type_void,
	"numeric_countdown_timer_restart",
	hs_macro_function_parse,
	numeric_countdown_timer_restart_evaluate,
	"",
	NULL,
	0
};

static void breakable_surfaces_enable_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		breakable_surfaces_enable(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const breakable_surfaces_enable_definition =
{
	_hs_type_void,
	"breakable_surfaces_enable",
	hs_macro_function_parse,
	breakable_surfaces_enable_evaluate,
	"enables or disables breakability of all breakable surfaces on level",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void recorded_animation_play_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = recorded_animation_play(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const recorded_animation_play_definition =
{
	_hs_type_boolean,
	"recording_play",
	hs_macro_function_parse,
	recorded_animation_play_evaluate,
	"make the specified unit run the specified cutscene recording.",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_cutscene_recording }
};

static void recorded_animation_play_and_delete_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = recorded_animation_play_and_delete(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const recorded_animation_play_and_delete_definition =
{
	_hs_type_boolean,
	"recording_play_and_delete",
	hs_macro_function_parse,
	recorded_animation_play_and_delete_evaluate,
	"make the specified unit run the specified cutscene recording, deletes the unit when the animation finishes.",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_cutscene_recording }
};

static void recorded_animation_play_and_hover_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = recorded_animation_play_and_hover(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const recorded_animation_play_and_hover_definition =
{
	_hs_type_boolean,
	"recording_play_and_hover",
	hs_macro_function_parse,
	recorded_animation_play_and_hover_evaluate,
	"make the specified vehicle run the specified cutscene recording, hovers the vehicle when the animation finishes.",
	NULL,
	2,
	{ _hs_type_vehicle, _hs_type_cutscene_recording }
};

static void recorded_animation_kill_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		recorded_animation_kill(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const recorded_animation_kill_definition =
{
	_hs_type_void,
	"recording_kill",
	hs_macro_function_parse,
	recorded_animation_kill_evaluate,
	"kill the specified unit's cutscene recording.",
	NULL,
	1,
	{ _hs_type_unit }
};

static void recorded_animation_get_time_left_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(short *)&result = recorded_animation_get_time_left(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const recorded_animation_get_time_left_definition =
{
	_hs_type_short_integer,
	"recording_time",
	hs_macro_function_parse,
	recorded_animation_get_time_left_evaluate,
	"return the time remaining in the specified unit's cutscene recording.",
	NULL,
	1,
	{ _hs_type_unit }
};

static void object_set_ranged_attack_inhibited_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		object_set_ranged_attack_inhibited(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const object_set_ranged_attack_inhibited_definition =
{
	_hs_type_void,
	"object_set_ranged_attack_inhibited",
	hs_macro_function_parse,
	object_set_ranged_attack_inhibited_evaluate,
	"FALSE prevents object from using ranged attack",
	NULL,
	2,
	{ _hs_type_object, _hs_type_boolean }
};

static void object_set_melee_attack_inhibited_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		object_set_melee_attack_inhibited(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const object_set_melee_attack_inhibited_definition =
{
	_hs_type_void,
	"object_set_melee_attack_inhibited",
	hs_macro_function_parse,
	object_set_melee_attack_inhibited_evaluate,
	"FALSE prevents object from using melee attack",
	NULL,
	2,
	{ _hs_type_object, _hs_type_boolean }
};

static void objects_dump_memory_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	objects_dump_memory();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const objects_dump_memory_definition =
{
	_hs_type_void,
	"objects_dump_memory",
	hs_macro_function_parse,
	objects_dump_memory_evaluate,
	"debugs object memory usage",
	NULL,
	0
};

static void object_scripting_set_collideable_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		object_scripting_set_collideable(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const object_scripting_set_collideable_definition =
{
	_hs_type_void,
	"object_set_collideable",
	hs_macro_function_parse,
	object_scripting_set_collideable_evaluate,
	"FALSE prevents any object from colliding with the given object",
	NULL,
	2,
	{ _hs_type_object, _hs_type_boolean }
};

static void objects_scripting_set_scale_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		objects_scripting_set_scale(HS_ARGUMENT(long, 0), HS_ARGUMENT(real, 1), HS_ARGUMENT(short, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const objects_scripting_set_scale_definition =
{
	_hs_type_void,
	"object_set_scale",
	hs_macro_function_parse,
	objects_scripting_set_scale_evaluate,
	"sets the scale for a given object and interpolates over the given number of frames to achieve that scale",
	NULL,
	3,
	{ _hs_type_object, _hs_type_real, _hs_type_short_integer }
};

static void objects_scripting_attach_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		objects_scripting_attach(HS_ARGUMENT(long, 0), HS_ARGUMENT(char const *, 1), HS_ARGUMENT(long, 2), HS_ARGUMENT(char const *, 3));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const objects_scripting_attach_definition =
{
	_hs_type_void,
	"objects_attach",
	hs_macro_function_parse,
	objects_scripting_attach_evaluate,
	"attaches the second object to the first; both strings can be empty",
	NULL,
	4,
	{ _hs_type_object, _hs_type_string, _hs_type_object, _hs_type_string }
};

static void objects_scripting_detach_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		objects_scripting_detach(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const objects_scripting_detach_definition =
{
	_hs_type_void,
	"objects_detach",
	hs_macro_function_parse,
	objects_scripting_detach_evaluate,
	"detaches from the given parent object the given child object",
	NULL,
	2,
	{ _hs_type_object, _hs_type_object }
};

static void garbage_collect_now_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	garbage_collect_now();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const garbage_collect_now_definition =
{
	_hs_type_void,
	"garbage_collect_now",
	hs_macro_function_parse,
	garbage_collect_now_evaluate,
	"causes all garbage objects except those visible to a player to be collected immediately",
	NULL,
	0
};

static void object_cannot_take_damage_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		object_cannot_take_damage(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const object_cannot_take_damage_definition =
{
	_hs_type_void,
	"object_cannot_take_damage",
	hs_macro_function_parse,
	object_cannot_take_damage_evaluate,
	"prevents an object from taking damage",
	NULL,
	1,
	{ _hs_type_object_list }
};

static void object_can_take_damage_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		object_can_take_damage(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const object_can_take_damage_definition =
{
	_hs_type_void,
	"object_can_take_damage",
	hs_macro_function_parse,
	object_can_take_damage_evaluate,
	"allows an object to take damage again",
	NULL,
	1,
	{ _hs_type_object_list }
};

static void object_beautify_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		object_beautify(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const object_beautify_definition =
{
	_hs_type_void,
	"object_beautify",
	hs_macro_function_parse,
	object_beautify_evaluate,
	"makes an object pretty for the remainder of the levels' cutscenes.",
	NULL,
	2,
	{ _hs_type_object, _hs_type_boolean }
};

static void hs_objects_predict_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_objects_predict(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hs_objects_predict_definition =
{
	_hs_type_void,
	"objects_predict",
	hs_macro_function_parse,
	hs_objects_predict_evaluate,
	"loads textures necessary to draw a objects that are about to come on-screen.",
	NULL,
	1,
	{ _hs_type_object_list }
};

static void object_definition_predict_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		object_definition_predict(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const object_definition_predict_definition =
{
	_hs_type_void,
	"object_type_predict",
	hs_macro_function_parse,
	object_definition_predict_evaluate,
	"loads textures necessary to draw an object that's about to come on-screen.",
	NULL,
	1,
	{ _hs_type_object_definition }
};

static void object_pvs_set_object_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		object_pvs_set_object(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const object_pvs_set_object_definition =
{
	_hs_type_void,
	"object_pvs_set_object",
	hs_macro_function_parse,
	object_pvs_set_object_evaluate,
	"sets the specified object as the special place that activates everything it sees.",
	NULL,
	1,
	{ _hs_type_object }
};

static void object_pvs_set_camera_point_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		object_pvs_set_camera_point(HS_ARGUMENT(short, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const object_pvs_set_camera_point_definition =
{
	_hs_type_void,
	"object_pvs_set_camera",
	hs_macro_function_parse,
	object_pvs_set_camera_point_evaluate,
	"sets the specified cutscene camera point as the special place that activates everything it sees.",
	NULL,
	1,
	{ _hs_type_cutscene_camera_point }
};

static void object_pvs_clear_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	object_pvs_clear();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const object_pvs_clear_definition =
{
	_hs_type_void,
	"object_pvs_clear",
	hs_macro_function_parse,
	object_pvs_clear_evaluate,
	"removes the special place that activates everything it sees.",
	NULL,
	0
};

static void object_pvs_activate_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		object_pvs_activate(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const object_pvs_activate_definition =
{
	_hs_type_void,
	"object_pvs_activate",
	hs_macro_function_parse,
	object_pvs_activate_evaluate,
	"just another (old) name for object_pvs_set_object.",
	NULL,
	1,
	{ _hs_type_object }
};

static void lights_enable_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = lights_enable(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const lights_enable_definition =
{
	_hs_type_boolean,
	"render_lights",
	hs_macro_function_parse,
	lights_enable_evaluate,
	"enables/disables dynamic lights",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void scenery_get_animation_time_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(short *)&result = scenery_get_animation_time(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const scenery_get_animation_time_definition =
{
	_hs_type_short_integer,
	"scenery_get_animation_time",
	hs_macro_function_parse,
	scenery_get_animation_time_evaluate,
	"returns the number of ticks remaining in a custom animation (or zero, if the animation is over).",
	NULL,
	1,
	{ _hs_type_scenery }
};

static void scenery_animation_start_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scenery_animation_start(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1), HS_ARGUMENT(char const *, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scenery_animation_start_definition =
{
	_hs_type_void,
	"scenery_animation_start",
	hs_macro_function_parse,
	scenery_animation_start_evaluate,
	"starts a custom animation playing on a piece of scenery",
	NULL,
	3,
	{ _hs_type_scenery, _hs_type_animation_graph, _hs_type_string }
};

static void scenery_animation_start_at_frame_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scenery_animation_start_at_frame(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1), HS_ARGUMENT(char const *, 2), HS_ARGUMENT(short, 3));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scenery_animation_start_at_frame_definition =
{
	_hs_type_void,
	"scenery_animation_start_at_frame",
	hs_macro_function_parse,
	scenery_animation_start_at_frame_evaluate,
	"starts a custom animation playing on a piece of scenery at a specific frame",
	NULL,
	4,
	{ _hs_type_scenery, _hs_type_animation_graph, _hs_type_string, _hs_type_short_integer }
};

static void render_effects_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		render_effects(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const render_effects_definition =
{
	_hs_type_void,
	"render_effects",
	hs_macro_function_parse,
	render_effects_evaluate,
	"",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void unit_scripting_can_blink_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_scripting_can_blink(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_scripting_can_blink_definition =
{
	_hs_type_void,
	"unit_can_blink",
	hs_macro_function_parse,
	unit_scripting_can_blink_evaluate,
	"allows a unit to blink or not (units never blink when they are dead)",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_boolean }
};

static void unit_open_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_open(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_open_definition =
{
	_hs_type_void,
	"unit_open",
	hs_macro_function_parse,
	unit_open_evaluate,
	"opens the hatches on the given unit",
	NULL,
	1,
	{ _hs_type_unit }
};

static void unit_close_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_close(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_close_definition =
{
	_hs_type_void,
	"unit_close",
	hs_macro_function_parse,
	unit_close_evaluate,
	"closes the hatches on a given unit",
	NULL,
	1,
	{ _hs_type_unit }
};

static void unit_kill_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_kill(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_kill_definition =
{
	_hs_type_void,
	"unit_kill",
	hs_macro_function_parse,
	unit_kill_evaluate,
	"kills a given unit, no saving throw",
	NULL,
	1,
	{ _hs_type_unit }
};

static void unit_kill_silent_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_kill_silent(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_kill_silent_definition =
{
	_hs_type_void,
	"unit_kill_silent",
	hs_macro_function_parse,
	unit_kill_silent_evaluate,
	"kills a given unit silently (doesn't make them play their normal death animation or sound)",
	NULL,
	1,
	{ _hs_type_unit }
};

static void unit_get_custom_animation_time_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(short *)&result = unit_get_custom_animation_time(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const unit_get_custom_animation_time_definition =
{
	_hs_type_short_integer,
	"unit_get_custom_animation_time",
	hs_macro_function_parse,
	unit_get_custom_animation_time_evaluate,
	"returns the number of ticks remaining in a unit's custom animation (or zero, if the animation is over).",
	NULL,
	1,
	{ _hs_type_unit }
};

static void unit_stop_custom_animation_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_stop_custom_animation(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_stop_custom_animation_definition =
{
	_hs_type_void,
	"unit_stop_custom_animation",
	hs_macro_function_parse,
	unit_stop_custom_animation_evaluate,
	"stops the custom animation running on the given unit.",
	NULL,
	1,
	{ _hs_type_unit }
};

static void unit_start_user_animation_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = unit_start_user_animation(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1), HS_ARGUMENT(char const *, 2), HS_ARGUMENT(boolean, 3));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const unit_start_user_animation_definition =
{
	_hs_type_boolean,
	"custom_animation",
	hs_macro_function_parse,
	unit_start_user_animation_evaluate,
	"starts a custom animation playing on a unit (interpolates into animation if last parameter is TRUE)",
	NULL,
	4,
	{ _hs_type_unit, _hs_type_animation_graph, _hs_type_string, _hs_type_boolean }
};

static void unit_scripting_start_user_animation_list_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = unit_scripting_start_user_animation_list(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1), HS_ARGUMENT(char const *, 2), HS_ARGUMENT(boolean, 3));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const unit_scripting_start_user_animation_list_definition =
{
	_hs_type_boolean,
	"custom_animation_list",
	hs_macro_function_parse,
	unit_scripting_start_user_animation_list_evaluate,
	"starts a custom animation playing on a unit list (interpolates into animation if last parameter is TRUE)",
	NULL,
	4,
	{ _hs_type_object_list, _hs_type_animation_graph, _hs_type_string, _hs_type_boolean }
};

static void unit_custom_animation_at_frame_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = unit_custom_animation_at_frame(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1), HS_ARGUMENT(char const *, 2), HS_ARGUMENT(boolean, 3), HS_ARGUMENT(short, 4));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const unit_custom_animation_at_frame_definition =
{
	_hs_type_boolean,
	"unit_custom_animation_at_frame",
	hs_macro_function_parse,
	unit_custom_animation_at_frame_evaluate,
	"starts a custom animation playing on a unit at a specific frame index(interpolates into animation if next to last parameter is TRUE)",
	NULL,
	5,
	{ _hs_type_unit, _hs_type_animation_graph, _hs_type_string, _hs_type_boolean, _hs_type_short_integer }
};

static void unit_is_playing_custom_animation_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = unit_is_playing_custom_animation(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const unit_is_playing_custom_animation_definition =
{
	_hs_type_boolean,
	"unit_is_playing_custom_animation",
	hs_macro_function_parse,
	unit_is_playing_custom_animation_evaluate,
	"returns TRUE if the given unit is still playing a custom animation",
	NULL,
	1,
	{ _hs_type_unit }
};

static void unit_aim_without_turning_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_aim_without_turning(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_aim_without_turning_definition =
{
	_hs_type_void,
	"unit_aim_without_turning",
	hs_macro_function_parse,
	unit_aim_without_turning_evaluate,
	"allows a unit to aim in place without turning",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_boolean }
};

static void unit_set_emotion_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_set_emotion(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_set_emotion_definition =
{
	_hs_type_void,
	"unit_set_emotion",
	hs_macro_function_parse,
	unit_set_emotion_evaluate,
	"sets a unit's facial expression (-1 is none, other values depend on unit)",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_short_integer }
};

static void unit_set_enterable_by_player_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_set_enterable_by_player(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_set_enterable_by_player_definition =
{
	_hs_type_void,
	"unit_set_enterable_by_player",
	hs_macro_function_parse,
	unit_set_enterable_by_player_evaluate,
	"can be used to prevent the player from entering a vehicle",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_boolean }
};

static void unit_scripting_enter_vehicle_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_scripting_enter_vehicle(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1), HS_ARGUMENT(char const *, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_scripting_enter_vehicle_definition =
{
	_hs_type_void,
	"unit_enter_vehicle",
	hs_macro_function_parse,
	unit_scripting_enter_vehicle_evaluate,
	"puts the specified unit in the specified vehicle (in the named seat)",
	NULL,
	3,
	{ _hs_type_unit, _hs_type_vehicle, _hs_type_string }
};

static void unit_scripting_vehicle_test_seat_list_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = unit_scripting_vehicle_test_seat_list(HS_ARGUMENT(long, 0), HS_ARGUMENT(char const *, 1), HS_ARGUMENT(long, 2));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const unit_scripting_vehicle_test_seat_list_definition =
{
	_hs_type_boolean,
	"vehicle_test_seat_list",
	hs_macro_function_parse,
	unit_scripting_vehicle_test_seat_list_evaluate,
	"tests whether the named seat has an object in the object list",
	NULL,
	3,
	{ _hs_type_vehicle, _hs_type_string, _hs_type_object_list }
};

static void unit_scripting_vehicle_test_seat_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = unit_scripting_vehicle_test_seat(HS_ARGUMENT(long, 0), HS_ARGUMENT(char const *, 1), HS_ARGUMENT(long, 2));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const unit_scripting_vehicle_test_seat_definition =
{
	_hs_type_boolean,
	"vehicle_test_seat",
	hs_macro_function_parse,
	unit_scripting_vehicle_test_seat_evaluate,
	"tests whether the named seat has a specified unit in it",
	NULL,
	3,
	{ _hs_type_vehicle, _hs_type_string, _hs_type_unit }
};

static void unit_scripting_set_emotion_animation_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_scripting_set_emotion_animation(HS_ARGUMENT(long, 0), HS_ARGUMENT(char const *, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_scripting_set_emotion_animation_definition =
{
	_hs_type_void,
	"unit_set_emotion_animation",
	hs_macro_function_parse,
	unit_scripting_set_emotion_animation_evaluate,
	"sets the emotion animation to be used for the given unit",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_string }
};

static void unit_scripting_exit_vehicle_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_scripting_exit_vehicle(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_scripting_exit_vehicle_definition =
{
	_hs_type_void,
	"unit_exit_vehicle",
	hs_macro_function_parse,
	unit_scripting_exit_vehicle_evaluate,
	"makes a unit exit its vehicle",
	NULL,
	1,
	{ _hs_type_unit }
};

static void unit_scripting_set_maximum_vitality_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_scripting_set_maximum_vitality(HS_ARGUMENT(long, 0), HS_ARGUMENT(real, 1), HS_ARGUMENT(real, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_scripting_set_maximum_vitality_definition =
{
	_hs_type_void,
	"unit_set_maximum_vitality",
	hs_macro_function_parse,
	unit_scripting_set_maximum_vitality_evaluate,
	"sets a unit's maximum body and shield vitality",
	NULL,
	3,
	{ _hs_type_unit, _hs_type_real, _hs_type_real }
};

static void units_scripting_set_maximum_vitality_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		units_scripting_set_maximum_vitality(HS_ARGUMENT(long, 0), HS_ARGUMENT(real, 1), HS_ARGUMENT(real, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const units_scripting_set_maximum_vitality_definition =
{
	_hs_type_void,
	"units_set_maximum_vitality",
	hs_macro_function_parse,
	units_scripting_set_maximum_vitality_evaluate,
	"sets a group of units' maximum body and shield vitality",
	NULL,
	3,
	{ _hs_type_object_list, _hs_type_real, _hs_type_real }
};

static void unit_scripting_set_current_vitality_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_scripting_set_current_vitality(HS_ARGUMENT(long, 0), HS_ARGUMENT(real, 1), HS_ARGUMENT(real, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_scripting_set_current_vitality_definition =
{
	_hs_type_void,
	"unit_set_current_vitality",
	hs_macro_function_parse,
	unit_scripting_set_current_vitality_evaluate,
	"sets a unit's current body and shield vitality",
	NULL,
	3,
	{ _hs_type_unit, _hs_type_real, _hs_type_real }
};

static void units_scripting_set_current_vitality_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		units_scripting_set_current_vitality(HS_ARGUMENT(long, 0), HS_ARGUMENT(real, 1), HS_ARGUMENT(real, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const units_scripting_set_current_vitality_definition =
{
	_hs_type_void,
	"units_set_current_vitality",
	hs_macro_function_parse,
	units_scripting_set_current_vitality_evaluate,
	"sets a group of units' current body and shield vitality",
	NULL,
	3,
	{ _hs_type_object_list, _hs_type_real, _hs_type_real }
};

static void vehicle_scripting_load_magic_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(short *)&result = vehicle_scripting_load_magic(HS_ARGUMENT(long, 0), HS_ARGUMENT(char const *, 1), HS_ARGUMENT(long, 2));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const vehicle_scripting_load_magic_definition =
{
	_hs_type_short_integer,
	"vehicle_load_magic",
	hs_macro_function_parse,
	vehicle_scripting_load_magic_evaluate,
	"makes a list of units (named or by encounter) magically get into a vehicle, in the substring-specified seats (e.g. CD-passenger... empty string matches all seats)",
	NULL,
	3,
	{ _hs_type_unit, _hs_type_string, _hs_type_object_list }
};

static void vehicle_scripting_unload_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(short *)&result = vehicle_scripting_unload(HS_ARGUMENT(long, 0), HS_ARGUMENT(char const *, 1));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const vehicle_scripting_unload_definition =
{
	_hs_type_short_integer,
	"vehicle_unload",
	hs_macro_function_parse,
	vehicle_scripting_unload_evaluate,
	"makes units get out of a vehicle from the substring-specified seats (e.g. CD-passenger... empty string matches all seats)",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_string }
};

static void scripting_set_magic_base_seat_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripting_set_magic_base_seat(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripting_set_magic_base_seat_definition =
{
	_hs_type_void,
	"magic_seat_name",
	hs_macro_function_parse,
	scripting_set_magic_base_seat_evaluate,
	"all units controlled by the player will assume the given seat name (valid values are 'asleep', 'alert', 'stand', 'crouch' and 'flee')",
	NULL,
	1,
	{ _hs_type_string }
};

static void unit_scripting_set_seat_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_scripting_set_seat(HS_ARGUMENT(long, 0), HS_ARGUMENT(char const *, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_scripting_set_seat_definition =
{
	_hs_type_void,
	"unit_set_seat",
	hs_macro_function_parse,
	unit_scripting_set_seat_evaluate,
	"this unit will assume the named seat",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_string }
};

static void scripting_magic_melee_attack_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	scripting_magic_melee_attack();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const scripting_magic_melee_attack_definition =
{
	_hs_type_void,
	"magic_melee_attack",
	hs_macro_function_parse,
	scripting_magic_melee_attack_evaluate,
	"causes player's unit to start a melee attack",
	NULL,
	0
};

static void unit_scripting_unit_riders_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(long *)&result = unit_scripting_unit_riders(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const unit_scripting_unit_riders_definition =
{
	_hs_type_object_list,
	"vehicle_riders",
	hs_macro_function_parse,
	unit_scripting_unit_riders_evaluate,
	"returns a list of all riders in a vehicle",
	NULL,
	1,
	{ _hs_type_unit }
};

static void unit_scripting_unit_driver_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(long *)&result = unit_scripting_unit_driver(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const unit_scripting_unit_driver_definition =
{
	_hs_type_unit,
	"vehicle_driver",
	hs_macro_function_parse,
	unit_scripting_unit_driver_evaluate,
	"returns the driver of a vehicle",
	NULL,
	1,
	{ _hs_type_unit }
};

static void unit_scripting_unit_gunner_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(long *)&result = unit_scripting_unit_gunner(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const unit_scripting_unit_gunner_definition =
{
	_hs_type_unit,
	"vehicle_gunner",
	hs_macro_function_parse,
	unit_scripting_unit_gunner_evaluate,
	"returns the gunner of a vehicle",
	NULL,
	1,
	{ _hs_type_unit }
};

static void unit_scripting_get_health_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(real *)&result = unit_scripting_get_health(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const unit_scripting_get_health_definition =
{
	_hs_type_real,
	"unit_get_health",
	hs_macro_function_parse,
	unit_scripting_get_health_evaluate,
	"returns the health [0,1] of the unit, returns -1 if the unit does not exists",
	NULL,
	1,
	{ _hs_type_unit }
};

static void unit_scripting_get_shield_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(real *)&result = unit_scripting_get_shield(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const unit_scripting_get_shield_definition =
{
	_hs_type_real,
	"unit_get_shield",
	hs_macro_function_parse,
	unit_scripting_get_shield_evaluate,
	"returns the shield [0,1] of the unit, returns -1 if the unit does not exists",
	NULL,
	1,
	{ _hs_type_unit }
};

static void unit_scripting_get_grenade_count_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(short *)&result = unit_scripting_get_grenade_count(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const unit_scripting_get_grenade_count_definition =
{
	_hs_type_short_integer,
	"unit_get_total_grenade_count",
	hs_macro_function_parse,
	unit_scripting_get_grenade_count_evaluate,
	"returns the total number of grenades for the given unit, 0 if it does not exist",
	NULL,
	1,
	{ _hs_type_unit }
};

static void unit_scripting_has_weapon_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = unit_scripting_has_weapon(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const unit_scripting_has_weapon_definition =
{
	_hs_type_boolean,
	"unit_has_weapon",
	hs_macro_function_parse,
	unit_scripting_has_weapon_evaluate,
	"returns TRUE if the <unit> has <object> as a weapon, FALSE otherwise",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_object_definition }
};

static void unit_scripting_has_weapon_readied_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = unit_scripting_has_weapon_readied(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const unit_scripting_has_weapon_readied_definition =
{
	_hs_type_boolean,
	"unit_has_weapon_readied",
	hs_macro_function_parse,
	unit_scripting_has_weapon_readied_evaluate,
	"returns TRUE if the <unit> has <object> as the primary weapon, FALSE otherwise",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_object_definition }
};

static void unit_scripting_doesnt_drop_items_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_scripting_doesnt_drop_items(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_scripting_doesnt_drop_items_definition =
{
	_hs_type_void,
	"unit_doesnt_drop_items",
	hs_macro_function_parse,
	unit_scripting_doesnt_drop_items_evaluate,
	"prevents any of the given units from dropping weapons or grenades when they die",
	NULL,
	1,
	{ _hs_type_object_list }
};

static void unit_scripting_impervious_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_scripting_impervious(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_scripting_impervious_definition =
{
	_hs_type_void,
	"unit_impervious",
	hs_macro_function_parse,
	unit_scripting_impervious_evaluate,
	"prevents any of the given units from being knocked around or playing ping animations",
	NULL,
	2,
	{ _hs_type_object_list, _hs_type_boolean }
};

static void unit_scripting_suspended_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_scripting_suspended(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_scripting_suspended_definition =
{
	_hs_type_void,
	"unit_suspended",
	hs_macro_function_parse,
	unit_scripting_suspended_evaluate,
	"stops gravity from working on the given unit",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_boolean }
};

static void unit_solo_player_integrated_night_vision_is_active_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = unit_solo_player_integrated_night_vision_is_active();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const unit_solo_player_integrated_night_vision_is_active_definition =
{
	_hs_type_boolean,
	"unit_solo_player_integrated_night_vision_is_active",
	hs_macro_function_parse,
	unit_solo_player_integrated_night_vision_is_active_evaluate,
	"returns whether the night-vision mode could be activated via the flashlight button",
	NULL,
	0
};

static void units_set_desired_flashlight_state_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		units_set_desired_flashlight_state(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const units_set_desired_flashlight_state_definition =
{
	_hs_type_void,
	"units_set_desired_flashlight_state",
	hs_macro_function_parse,
	units_set_desired_flashlight_state_evaluate,
	"sets the units' desired flashlight state",
	NULL,
	2,
	{ _hs_type_object_list, _hs_type_boolean }
};

static void unit_set_desired_flashlight_state_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		unit_set_desired_flashlight_state(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const unit_set_desired_flashlight_state_definition =
{
	_hs_type_void,
	"unit_set_desired_flashlight_state",
	hs_macro_function_parse,
	unit_set_desired_flashlight_state_evaluate,
	"sets the unit's desired flashlight state",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_boolean }
};

static void unit_get_current_flashlight_state_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = unit_get_current_flashlight_state(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const unit_get_current_flashlight_state_definition =
{
	_hs_type_boolean,
	"unit_get_current_flashlight_state",
	hs_macro_function_parse,
	unit_get_current_flashlight_state_evaluate,
	"gets the unit's current flashlight state",
	NULL,
	1,
	{ _hs_type_unit }
};

static void device_set_never_appears_locked_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		device_set_never_appears_locked(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const device_set_never_appears_locked_definition =
{
	_hs_type_void,
	"device_set_never_appears_locked",
	hs_macro_function_parse,
	device_set_never_appears_locked_evaluate,
	"changes a machine's never_appears_locked flag, but only if paul is a bastard",
	NULL,
	2,
	{ _hs_type_device, _hs_type_boolean }
};

static void device_set_power_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		device_set_power(HS_ARGUMENT(long, 0), HS_ARGUMENT(real, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const device_set_power_definition =
{
	_hs_type_void,
	"device_set_power",
	hs_macro_function_parse,
	device_set_power_evaluate,
	"immediately sets the power of a named device to the given value",
	NULL,
	2,
	{ _hs_type_device, _hs_type_real }
};

static void device_get_power_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(real *)&result = device_get_power(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const device_get_power_definition =
{
	_hs_type_real,
	"device_get_power",
	hs_macro_function_parse,
	device_get_power_evaluate,
	"gets the current power of a named device",
	NULL,
	1,
	{ _hs_type_device }
};

static void device_set_desired_position_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = device_set_desired_position(HS_ARGUMENT(long, 0), HS_ARGUMENT(real, 1));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const device_set_desired_position_definition =
{
	_hs_type_boolean,
	"device_set_position",
	hs_macro_function_parse,
	device_set_desired_position_evaluate,
	"set the desired position of the given device (used for devices without explicit device groups)",
	NULL,
	2,
	{ _hs_type_device, _hs_type_real }
};

static void device_get_position_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(real *)&result = device_get_position(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const device_get_position_definition =
{
	_hs_type_real,
	"device_get_position",
	hs_macro_function_parse,
	device_get_position_evaluate,
	"gets the current position of the given device (used for devices without explicit device groups)",
	NULL,
	1,
	{ _hs_type_device }
};

static void device_set_actual_position_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		device_set_actual_position(HS_ARGUMENT(long, 0), HS_ARGUMENT(real, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const device_set_actual_position_definition =
{
	_hs_type_void,
	"device_set_position_immediate",
	hs_macro_function_parse,
	device_set_actual_position_evaluate,
	"instantaneously changes the position of the given device (used for devices without explicit device groups",
	NULL,
	2,
	{ _hs_type_device, _hs_type_real }
};

static void device_group_get_value_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(real *)&result = device_group_get_value(HS_ARGUMENT(short, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const device_group_get_value_definition =
{
	_hs_type_real,
	"device_group_get",
	hs_macro_function_parse,
	device_group_get_value_evaluate,
	"returns the desired value of the specified device group.",
	NULL,
	1,
	{ _hs_type_device_group }
};

static void device_group_set_desired_value_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = device_group_set_desired_value(HS_ARGUMENT(short, 0), HS_ARGUMENT(real, 1));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const device_group_set_desired_value_definition =
{
	_hs_type_boolean,
	"device_group_set",
	hs_macro_function_parse,
	device_group_set_desired_value_evaluate,
	"changes the desired value of the specified device group.",
	NULL,
	2,
	{ _hs_type_device_group, _hs_type_real }
};

static void device_group_set_actual_value_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		device_group_set_actual_value(HS_ARGUMENT(short, 0), HS_ARGUMENT(real, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const device_group_set_actual_value_definition =
{
	_hs_type_void,
	"device_group_set_immediate",
	hs_macro_function_parse,
	device_group_set_actual_value_evaluate,
	"instantaneously changes the value of the specified device group.",
	NULL,
	2,
	{ _hs_type_device_group, _hs_type_real }
};

static void device_one_sided_set_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		device_one_sided_set(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const device_one_sided_set_definition =
{
	_hs_type_void,
	"device_one_sided_set",
	hs_macro_function_parse,
	device_one_sided_set_evaluate,
	"TRUE makes the given device one-sided (only able to be opened from one direction), FALSE makes it two-sided",
	NULL,
	2,
	{ _hs_type_device, _hs_type_boolean }
};

static void device_operates_automatically_set_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		device_operates_automatically_set(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const device_operates_automatically_set_definition =
{
	_hs_type_void,
	"device_operates_automatically_set",
	hs_macro_function_parse,
	device_operates_automatically_set_evaluate,
	"TRUE makes the given device open automatically when any biped is nearby, FALSE makes it not",
	NULL,
	2,
	{ _hs_type_device, _hs_type_boolean }
};

static void device_group_change_only_once_more_set_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		device_group_change_only_once_more_set(HS_ARGUMENT(short, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const device_group_change_only_once_more_set_definition =
{
	_hs_type_void,
	"device_group_change_only_once_more_set",
	hs_macro_function_parse,
	device_group_change_only_once_more_set_evaluate,
	"TRUE allows a device to change states only once",
	NULL,
	2,
	{ _hs_type_device_group, _hs_type_boolean }
};

static void breakable_surfaces_reset_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	breakable_surfaces_reset();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const breakable_surfaces_reset_definition =
{
	_hs_type_void,
	"breakable_surfaces_reset",
	hs_macro_function_parse,
	breakable_surfaces_reset_evaluate,
	"restores all breakable surfaces",
	NULL,
	0
};

static void cheat_all_powerups_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	cheat_all_powerups();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const cheat_all_powerups_definition =
{
	_hs_type_void,
	"cheat_all_powerups",
	hs_macro_function_parse,
	cheat_all_powerups_evaluate,
	"drops all powerups near player",
	NULL,
	0
};

static void cheat_all_weapons_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	cheat_all_weapons();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const cheat_all_weapons_definition =
{
	_hs_type_void,
	"cheat_all_weapons",
	hs_macro_function_parse,
	cheat_all_weapons_evaluate,
	"drops all weapons near player",
	NULL,
	0
};

static void cheat_all_vehicles_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	cheat_all_vehicles();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const cheat_all_vehicles_definition =
{
	_hs_type_void,
	"cheat_all_vehicles",
	hs_macro_function_parse,
	cheat_all_vehicles_evaluate,
	"drops all vehicles on player",
	NULL,
	0
};

static void cheat_teleport_to_camera_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	cheat_teleport_to_camera();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const cheat_teleport_to_camera_definition =
{
	_hs_type_void,
	"cheat_teleport_to_camera",
	hs_macro_function_parse,
	cheat_teleport_to_camera_evaluate,
	"teleports player to camera location",
	NULL,
	0
};

static void cheat_active_camouflage_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	cheat_active_camouflage();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const cheat_active_camouflage_definition =
{
	_hs_type_void,
	"cheat_active_camouflage",
	hs_macro_function_parse,
	cheat_active_camouflage_evaluate,
	"gives the player active camouflage",
	NULL,
	0
};

static void cheat_active_camouflage_local_player_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		cheat_active_camouflage_local_player(HS_ARGUMENT(short, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const cheat_active_camouflage_local_player_definition =
{
	_hs_type_void,
	"cheat_active_camouflage_local_player",
	hs_macro_function_parse,
	cheat_active_camouflage_local_player_evaluate,
	"gives the player active camouflage",
	NULL,
	1,
	{ _hs_type_short_integer }
};

static void cheats_load_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	cheats_load();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const cheats_load_definition =
{
	_hs_type_void,
	"cheats_load",
	hs_macro_function_parse,
	cheats_load_evaluate,
	"reloads the cheats.txt file",
	NULL,
	0
};

static void ai_globals_ai_active_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_globals_ai_active(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_globals_ai_active_definition =
{
	_hs_type_void,
	"ai",
	hs_macro_function_parse,
	ai_globals_ai_active_evaluate,
	"turns all AI on or off.",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void ai_globals_dialogue_triggers_enabled_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_globals_dialogue_triggers_enabled(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_globals_dialogue_triggers_enabled_definition =
{
	_hs_type_void,
	"ai_dialogue_triggers",
	hs_macro_function_parse,
	ai_globals_dialogue_triggers_enabled_evaluate,
	"turns impromptu dialogue on or off.",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void ai_globals_grenades_enabled_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_globals_grenades_enabled(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_globals_grenades_enabled_definition =
{
	_hs_type_void,
	"ai_grenades",
	hs_macro_function_parse,
	ai_globals_grenades_enabled_evaluate,
	"turns grenade inventory on or off.",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void ai_scripting_free_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_free(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_free_definition =
{
	_hs_type_void,
	"ai_free",
	hs_macro_function_parse,
	ai_scripting_free_evaluate,
	"removes a group of actors from their encounter and sets them free",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_free_units_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_free_units(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_free_units_definition =
{
	_hs_type_void,
	"ai_free_units",
	hs_macro_function_parse,
	ai_scripting_free_units_evaluate,
	"removes a set of units from their encounter (if any) and sets them free",
	NULL,
	1,
	{ _hs_type_object_list }
};

static void ai_scripting_attach_unit_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_attach_unit(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_attach_unit_definition =
{
	_hs_type_void,
	"ai_attach",
	hs_macro_function_parse,
	ai_scripting_attach_unit_evaluate,
	"attaches the specified unit to the specified encounter.",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_ai }
};

static void ai_scripting_attach_units_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_attach_units(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_attach_units_definition =
{
	_hs_type_void,
	"ai_attach_units",
	hs_macro_function_parse,
	ai_scripting_attach_units_evaluate,
	"attaches the specified list of units to the specified encounter.",
	NULL,
	2,
	{ _hs_type_object_list, _hs_type_ai }
};

static void ai_scripting_attach_free_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_attach_free(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_attach_free_definition =
{
	_hs_type_void,
	"ai_attach_free",
	hs_macro_function_parse,
	ai_scripting_attach_free_evaluate,
	"attaches a unit to a newly created free actor of the specified type",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_actor_variant }
};

static void ai_scripting_detach_unit_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_detach_unit(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_detach_unit_definition =
{
	_hs_type_void,
	"ai_detach",
	hs_macro_function_parse,
	ai_scripting_detach_unit_evaluate,
	"detaches the specified unit from all AI.",
	NULL,
	1,
	{ _hs_type_unit }
};

static void ai_scripting_detach_units_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_detach_units(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_detach_units_definition =
{
	_hs_type_void,
	"ai_detach_units",
	hs_macro_function_parse,
	ai_scripting_detach_units_evaluate,
	"detaches the specified list of units from all AI.",
	NULL,
	1,
	{ _hs_type_object_list }
};

static void ai_scripting_place_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_place(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_place_definition =
{
	_hs_type_void,
	"ai_place",
	hs_macro_function_parse,
	ai_scripting_place_evaluate,
	"places the specified encounter on the map.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_kill_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_kill(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_kill_definition =
{
	_hs_type_void,
	"ai_kill",
	hs_macro_function_parse,
	ai_scripting_kill_evaluate,
	"instantly kills the specified encounter and/or squad.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_kill_silent_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_kill_silent(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_kill_silent_definition =
{
	_hs_type_void,
	"ai_kill_silent",
	hs_macro_function_parse,
	ai_scripting_kill_silent_evaluate,
	"instantly and silently (no animation or sound played) kills the specified encounter and/or squad.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_erase_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_erase(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_erase_definition =
{
	_hs_type_void,
	"ai_erase",
	hs_macro_function_parse,
	ai_scripting_erase_evaluate,
	"erases the specified encounter and/or squad.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_erase_all_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	ai_scripting_erase_all();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const ai_scripting_erase_all_definition =
{
	_hs_type_void,
	"ai_erase_all",
	hs_macro_function_parse,
	ai_scripting_erase_all_evaluate,
	"erases all AI.",
	NULL,
	0
};

static void ai_scripting_select_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_select(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_select_definition =
{
	_hs_type_void,
	"ai_select",
	hs_macro_function_parse,
	ai_scripting_select_evaluate,
	"selects the specified encounter.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_deselect_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	ai_scripting_deselect();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const ai_scripting_deselect_definition =
{
	_hs_type_void,
	"ai_deselect",
	hs_macro_function_parse,
	ai_scripting_deselect_evaluate,
	"clears the selected encounter.",
	NULL,
	0
};

static void ai_scripting_spawn_actor_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_spawn_actor(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_spawn_actor_definition =
{
	_hs_type_void,
	"ai_spawn_actor",
	hs_macro_function_parse,
	ai_scripting_spawn_actor_evaluate,
	"spawns a single actor in the specified encounter and/or squad.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_set_respawn_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_set_respawn(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_set_respawn_definition =
{
	_hs_type_void,
	"ai_set_respawn",
	hs_macro_function_parse,
	ai_scripting_set_respawn_evaluate,
	"enables or disables respawning in the specified encounter.",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_boolean }
};

static void ai_scripting_set_deaf_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_set_deaf(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_set_deaf_definition =
{
	_hs_type_void,
	"ai_set_deaf",
	hs_macro_function_parse,
	ai_scripting_set_deaf_evaluate,
	"enables or disables hearing for actors in the specified encounter.",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_boolean }
};

static void ai_scripting_set_blind_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_set_blind(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_set_blind_definition =
{
	_hs_type_void,
	"ai_set_blind",
	hs_macro_function_parse,
	ai_scripting_set_blind_evaluate,
	"enables or disables sight for actors in the specified encounter.",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_boolean }
};

static void ai_scripting_magically_see_encounter_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_magically_see_encounter(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_magically_see_encounter_definition =
{
	_hs_type_void,
	"ai_magically_see_encounter",
	hs_macro_function_parse,
	ai_scripting_magically_see_encounter_evaluate,
	"makes one encounter magically aware of another.",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_ai }
};

static void ai_scripting_magically_see_players_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_magically_see_players(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_magically_see_players_definition =
{
	_hs_type_void,
	"ai_magically_see_players",
	hs_macro_function_parse,
	ai_scripting_magically_see_players_evaluate,
	"makes an encounter magically aware of nearby players.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_magically_see_unit_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_magically_see_unit(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_magically_see_unit_definition =
{
	_hs_type_void,
	"ai_magically_see_unit",
	hs_macro_function_parse,
	ai_scripting_magically_see_unit_evaluate,
	"makes an encounter magically aware of the specified unit.",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_unit }
};

static void ai_scripting_magically_see_units_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_magically_see_units(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_magically_see_units_definition =
{
	_hs_type_void,
	"ai_magically_see_units",
	hs_macro_function_parse,
	ai_scripting_magically_see_units_evaluate,
	"makes an encounter magically aware of the specified set of units.",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_object_list }
};

static void ai_scripting_timer_start_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_timer_start(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_timer_start_definition =
{
	_hs_type_void,
	"ai_timer_start",
	hs_macro_function_parse,
	ai_scripting_timer_start_evaluate,
	"makes a squad's delay timer start counting.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_timer_expire_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_timer_expire(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_timer_expire_definition =
{
	_hs_type_void,
	"ai_timer_expire",
	hs_macro_function_parse,
	ai_scripting_timer_expire_evaluate,
	"makes a squad's delay timer expire and releases them to enter combat.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_attack_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_attack(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_attack_definition =
{
	_hs_type_void,
	"ai_attack",
	hs_macro_function_parse,
	ai_scripting_attack_evaluate,
	"makes the specified platoon(s) go into the attacking state.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_defend_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_defend(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_defend_definition =
{
	_hs_type_void,
	"ai_defend",
	hs_macro_function_parse,
	ai_scripting_defend_evaluate,
	"makes the specified platoon(s) go into the defending state.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_retreat_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_retreat(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_retreat_definition =
{
	_hs_type_void,
	"ai_retreat",
	hs_macro_function_parse,
	ai_scripting_retreat_evaluate,
	"makes all squads in the specified platoon(s) maneuver to their designated maneuver squads.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_maneuver_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_maneuver(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_maneuver_definition =
{
	_hs_type_void,
	"ai_maneuver",
	hs_macro_function_parse,
	ai_scripting_maneuver_evaluate,
	"makes all squads in the specified platoon(s) maneuver to their designated maneuver squads.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_maneuver_enable_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_maneuver_enable(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_maneuver_enable_definition =
{
	_hs_type_void,
	"ai_maneuver_enable",
	hs_macro_function_parse,
	ai_scripting_maneuver_enable_evaluate,
	"enables or disables the maneuver/retreat rule for an encounter or platoon. the rule will still trigger, but none of the actors will be given the order to change squads.",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_boolean }
};

static void ai_scripting_migrate_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_migrate(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_migrate_definition =
{
	_hs_type_void,
	"ai_migrate",
	hs_macro_function_parse,
	ai_scripting_migrate_evaluate,
	"makes all or part of an encounter move to another encounter.",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_ai }
};

static void ai_scripting_migrate_and_speak_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_migrate_and_speak(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1), HS_ARGUMENT(char const *, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_migrate_and_speak_definition =
{
	_hs_type_void,
	"ai_migrate_and_speak",
	hs_macro_function_parse,
	ai_scripting_migrate_and_speak_evaluate,
	"makes all or part of an encounter move to another encounter, and say their 'advance' or 'retreat' speech lines.",
	NULL,
	3,
	{ _hs_type_ai, _hs_type_ai, _hs_type_string }
};

static void ai_scripting_migrate_by_unit_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_migrate_by_unit(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_migrate_by_unit_definition =
{
	_hs_type_void,
	"ai_migrate_by_unit",
	hs_macro_function_parse,
	ai_scripting_migrate_by_unit_evaluate,
	"makes a named vehicle or group of units move to another encounter.",
	NULL,
	2,
	{ _hs_type_object_list, _hs_type_ai }
};

static void ai_scripting_allegiance_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_allegiance(HS_ARGUMENT(short, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_allegiance_definition =
{
	_hs_type_void,
	"ai_allegiance",
	hs_macro_function_parse,
	ai_scripting_allegiance_evaluate,
	"creates an allegiance between two teams.",
	NULL,
	2,
	{ _hs_type_enum_team, _hs_type_enum_team }
};

static void ai_scripting_allegiance_remove_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_allegiance_remove(HS_ARGUMENT(short, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_allegiance_remove_definition =
{
	_hs_type_void,
	"ai_allegiance_remove",
	hs_macro_function_parse,
	ai_scripting_allegiance_remove_evaluate,
	"destroys an allegiance between two teams.",
	NULL,
	2,
	{ _hs_type_enum_team, _hs_type_enum_team }
};

static void ai_scripting_go_to_vehicle_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_go_to_vehicle(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1), HS_ARGUMENT(char const *, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_go_to_vehicle_definition =
{
	_hs_type_void,
	"ai_go_to_vehicle",
	hs_macro_function_parse,
	ai_scripting_go_to_vehicle_evaluate,
	"tells a group of actors to get into a vehicle, in the substring-specified seats (e.g. passenger for pelican)... does not interrupt any actors who are already going to vehicles",
	NULL,
	3,
	{ _hs_type_ai, _hs_type_unit, _hs_type_string }
};

static void ai_scripting_go_to_vehicle_override_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_go_to_vehicle_override(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1), HS_ARGUMENT(char const *, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_go_to_vehicle_override_definition =
{
	_hs_type_void,
	"ai_go_to_vehicle_override",
	hs_macro_function_parse,
	ai_scripting_go_to_vehicle_override_evaluate,
	"tells a group of actors to get into a vehicle, in the substring-specified seats (e.g. passenger for pelican)... NB: any actors who are already going to vehicles will stop and go to this one instead!",
	NULL,
	3,
	{ _hs_type_ai, _hs_type_unit, _hs_type_string }
};

static void ai_scripting_exit_vehicle_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_exit_vehicle(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_exit_vehicle_definition =
{
	_hs_type_void,
	"ai_exit_vehicle",
	hs_macro_function_parse,
	ai_scripting_exit_vehicle_evaluate,
	"tells a group of actors to get out of any vehicles that they are in",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_braindead_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_braindead(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_braindead_definition =
{
	_hs_type_void,
	"ai_braindead",
	hs_macro_function_parse,
	ai_scripting_braindead_evaluate,
	"makes a group of actors braindead, or restores them to life (in their initial state)",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_boolean }
};

static void ai_scripting_braindead_by_unit_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_braindead_by_unit(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_braindead_by_unit_definition =
{
	_hs_type_void,
	"ai_braindead_by_unit",
	hs_macro_function_parse,
	ai_scripting_braindead_by_unit_evaluate,
	"makes a list of objects braindead, or restores them to life. if you pass in a vehicle index, it makes all actors in that vehicle braindead (including any built-in guns)",
	NULL,
	2,
	{ _hs_type_object_list, _hs_type_boolean }
};

static void ai_scripting_ignore_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_ignore(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_ignore_definition =
{
	_hs_type_void,
	"ai_disregard",
	hs_macro_function_parse,
	ai_scripting_ignore_evaluate,
	"if TRUE, forces all actors to completely disregard the specified units, otherwise lets them acknowledge the units again",
	NULL,
	2,
	{ _hs_type_object_list, _hs_type_boolean }
};

static void ai_scripting_prefer_target_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_prefer_target(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_prefer_target_definition =
{
	_hs_type_void,
	"ai_prefer_target",
	hs_macro_function_parse,
	ai_scripting_prefer_target_evaluate,
	"if TRUE, *ALL* enemies will prefer to attack the specified units. if FALSE, removes the preference.",
	NULL,
	2,
	{ _hs_type_object_list, _hs_type_boolean }
};

static void ai_scripting_teleport_starting_location_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_teleport_starting_location(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_teleport_starting_location_definition =
{
	_hs_type_void,
	"ai_teleport_to_starting_location",
	hs_macro_function_parse,
	ai_scripting_teleport_starting_location_evaluate,
	"teleports a group of actors to the starting locations of their current squad(s)",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_teleport_starting_location_if_unsupported_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_teleport_starting_location_if_unsupported(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_teleport_starting_location_if_unsupported_definition =
{
	_hs_type_void,
	"ai_teleport_to_starting_location_if_unsupported",
	hs_macro_function_parse,
	ai_scripting_teleport_starting_location_if_unsupported_evaluate,
	"teleports a group of actors to the starting locations of their current squad(s), only if they are not supported by solid ground (i.e. if they are falling after switching BSPs)",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_renew_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_renew(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_renew_definition =
{
	_hs_type_void,
	"ai_renew",
	hs_macro_function_parse,
	ai_scripting_renew_evaluate,
	"refreshes the health and grenade count of a group of actors, so they are as good as new",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_try_to_fight_nothing_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_try_to_fight_nothing(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_try_to_fight_nothing_definition =
{
	_hs_type_void,
	"ai_try_to_fight_nothing",
	hs_macro_function_parse,
	ai_scripting_try_to_fight_nothing_evaluate,
	"removes the preferential target setting from a group of actors",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_try_to_fight_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_try_to_fight(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_try_to_fight_definition =
{
	_hs_type_void,
	"ai_try_to_fight",
	hs_macro_function_parse,
	ai_scripting_try_to_fight_evaluate,
	"causes a group of actors to preferentially target another group of actors",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_ai }
};

static void ai_scripting_try_to_fight_player_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_try_to_fight_player(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_try_to_fight_player_definition =
{
	_hs_type_void,
	"ai_try_to_fight_player",
	hs_macro_function_parse,
	ai_scripting_try_to_fight_player_evaluate,
	"causes a group of actors to preferentially target the player",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_command_list_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_command_list(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_command_list_definition =
{
	_hs_type_void,
	"ai_command_list",
	hs_macro_function_parse,
	ai_scripting_command_list_evaluate,
	"tells a group of actors to begin executing the specified command list",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_ai_command_list }
};

static void ai_scripting_command_list_by_unit_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_command_list_by_unit(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_command_list_by_unit_definition =
{
	_hs_type_void,
	"ai_command_list_by_unit",
	hs_macro_function_parse,
	ai_scripting_command_list_by_unit_evaluate,
	"tells a named unit to begin executing the specified command list",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_ai_command_list }
};

static void ai_scripting_command_list_advance_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_command_list_advance(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_command_list_advance_definition =
{
	_hs_type_void,
	"ai_command_list_advance",
	hs_macro_function_parse,
	ai_scripting_command_list_advance_evaluate,
	"tells a group of actors that are running a command list that they may advance further along the list (if they are waiting for a stimulus)",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_command_list_advance_by_unit_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_command_list_advance_by_unit(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_command_list_advance_by_unit_definition =
{
	_hs_type_void,
	"ai_command_list_advance_by_unit",
	hs_macro_function_parse,
	ai_scripting_command_list_advance_by_unit_evaluate,
	"just like ai_command_list_advance but operates upon a unit instead",
	NULL,
	1,
	{ _hs_type_unit }
};

static void ai_scripting_force_active_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_force_active(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_force_active_definition =
{
	_hs_type_void,
	"ai_force_active",
	hs_macro_function_parse,
	ai_scripting_force_active_evaluate,
	"forces an encounter to remain active (i.e. not freeze in place) even if there are no players nearby",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_boolean }
};

static void ai_scripting_force_active_by_unit_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_force_active_by_unit(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_force_active_by_unit_definition =
{
	_hs_type_void,
	"ai_force_active_by_unit",
	hs_macro_function_parse,
	ai_scripting_force_active_by_unit_evaluate,
	"forces a named actor that is NOT in an encounter to remain active (i.e. not freeze in place) even if there are no players nearby",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_boolean }
};

static void ai_scripting_set_return_state_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_set_return_state(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_set_return_state_definition =
{
	_hs_type_void,
	"ai_set_return_state",
	hs_macro_function_parse,
	ai_scripting_set_return_state_evaluate,
	"sets the state that a group of actors will return to when they have nothing to do",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_enum_ai_default_state }
};

static void ai_scripting_set_current_state_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_set_current_state(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_set_current_state_definition =
{
	_hs_type_void,
	"ai_set_current_state",
	hs_macro_function_parse,
	ai_scripting_set_current_state_evaluate,
	"sets the current state of a group of actors. WARNING: may have unpredictable results on actors that are in combat",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_enum_ai_default_state }
};

static void ai_scripting_playfight_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_playfight(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_playfight_definition =
{
	_hs_type_void,
	"ai_playfight",
	hs_macro_function_parse,
	ai_scripting_playfight_evaluate,
	"sets an encounter to be playfighting or not",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_boolean }
};

static void ai_scripting_reconnect_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	ai_scripting_reconnect();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const ai_scripting_reconnect_definition =
{
	_hs_type_void,
	"ai_reconnect",
	hs_macro_function_parse,
	ai_scripting_reconnect_evaluate,
	"reconnects all AI information to the current structure bsp (use this after you create encounters or command lists in sapien, or place new firing points or command list points)",
	NULL,
	0
};

static void ai_scripting_vehicle_encounter_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_vehicle_encounter(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_vehicle_encounter_definition =
{
	_hs_type_void,
	"ai_vehicle_encounter",
	hs_macro_function_parse,
	ai_scripting_vehicle_encounter_evaluate,
	"sets a vehicle to 'belong' to a particular encounter/squad. any actors who get into the vehicle will be placed in this squad. NB: vehicles potentially drivable by multiple teams need their own encounter!",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_ai }
};

static void ai_scripting_vehicle_enterable_distance_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_vehicle_enterable_distance(HS_ARGUMENT(long, 0), HS_ARGUMENT(real, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_vehicle_enterable_distance_definition =
{
	_hs_type_void,
	"ai_vehicle_enterable_distance",
	hs_macro_function_parse,
	ai_scripting_vehicle_enterable_distance_evaluate,
	"sets a vehicle as being impulsively enterable for actors within a certain distance",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_real }
};

static void ai_scripting_vehicle_enterable_team_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_vehicle_enterable_team(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_vehicle_enterable_team_definition =
{
	_hs_type_void,
	"ai_vehicle_enterable_team",
	hs_macro_function_parse,
	ai_scripting_vehicle_enterable_team_evaluate,
	"sets a vehicle as being impulsively enterable for actors on a certain team",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_enum_team }
};

static void ai_scripting_vehicle_enterable_actor_type_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_vehicle_enterable_actor_type(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_vehicle_enterable_actor_type_definition =
{
	_hs_type_void,
	"ai_vehicle_enterable_actor_type",
	hs_macro_function_parse,
	ai_scripting_vehicle_enterable_actor_type_evaluate,
	"sets a vehicle as being impulsively enterable for actors of a certain type (grunt, elite, marine etc)",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_enum_actor_type }
};

static void ai_scripting_vehicle_enterable_actors_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_vehicle_enterable_actors(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_vehicle_enterable_actors_definition =
{
	_hs_type_void,
	"ai_vehicle_enterable_actors",
	hs_macro_function_parse,
	ai_scripting_vehicle_enterable_actors_evaluate,
	"sets a vehicle as being impulsively enterable for a certain encounter/squad of actors",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_ai }
};

static void ai_scripting_vehicle_enterable_disable_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_vehicle_enterable_disable(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_vehicle_enterable_disable_definition =
{
	_hs_type_void,
	"ai_vehicle_enterable_disable",
	hs_macro_function_parse,
	ai_scripting_vehicle_enterable_disable_evaluate,
	"disables actors from impulsively getting into a vehicle (this is the default state for newly placed vehicles)",
	NULL,
	1,
	{ _hs_type_unit }
};

static void ai_scripting_look_at_object_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_look_at_object(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_look_at_object_definition =
{
	_hs_type_void,
	"ai_look_at_object",
	hs_macro_function_parse,
	ai_scripting_look_at_object_evaluate,
	"tells an actor to look at an object until further notice",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_object }
};

static void ai_scripting_stop_looking_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_stop_looking(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_stop_looking_definition =
{
	_hs_type_void,
	"ai_stop_looking",
	hs_macro_function_parse,
	ai_scripting_stop_looking_evaluate,
	"tells an actor to stop looking at whatever it's looking at",
	NULL,
	1,
	{ _hs_type_unit }
};

static void ai_scripting_automatic_migration_target_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_automatic_migration_target(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_automatic_migration_target_definition =
{
	_hs_type_void,
	"ai_automatic_migration_target",
	hs_macro_function_parse,
	ai_scripting_automatic_migration_target_evaluate,
	"enables or disables a squad as being an automatic migration target",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_boolean }
};

static void ai_scripting_follow_target_disable_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_follow_target_disable(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_follow_target_disable_definition =
{
	_hs_type_void,
	"ai_follow_target_disable",
	hs_macro_function_parse,
	ai_scripting_follow_target_disable_evaluate,
	"turns off following for an encounter",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_follow_target_players_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_follow_target_players(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_follow_target_players_definition =
{
	_hs_type_void,
	"ai_follow_target_players",
	hs_macro_function_parse,
	ai_scripting_follow_target_players_evaluate,
	"sets the follow target for an encounter to be the closest player",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_follow_target_unit_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_follow_target_unit(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_follow_target_unit_definition =
{
	_hs_type_void,
	"ai_follow_target_unit",
	hs_macro_function_parse,
	ai_scripting_follow_target_unit_evaluate,
	"sets the follow target for an encounter to be a specific unit",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_unit }
};

static void ai_scripting_follow_target_ai_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_follow_target_ai(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_follow_target_ai_definition =
{
	_hs_type_void,
	"ai_follow_target_ai",
	hs_macro_function_parse,
	ai_scripting_follow_target_ai_evaluate,
	"sets the follow target for an encounter to be a group of AI (encounter, squad or platoon)",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_ai }
};

static void ai_scripting_follow_distance_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_follow_distance(HS_ARGUMENT(long, 0), HS_ARGUMENT(real, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_follow_distance_definition =
{
	_hs_type_void,
	"ai_follow_distance",
	hs_macro_function_parse,
	ai_scripting_follow_distance_evaluate,
	"sets the distance threshold which will cause squads to migrate when following someone",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_real }
};

static void ai_scripting_conversation_stop_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_conversation_stop(HS_ARGUMENT(short, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_conversation_stop_definition =
{
	_hs_type_void,
	"ai_conversation_stop",
	hs_macro_function_parse,
	ai_scripting_conversation_stop_evaluate,
	"stops a conversation from playing or trying to play",
	NULL,
	1,
	{ _hs_type_conversation }
};

static void ai_scripting_conversation_advance_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_conversation_advance(HS_ARGUMENT(short, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_conversation_advance_definition =
{
	_hs_type_void,
	"ai_conversation_advance",
	hs_macro_function_parse,
	ai_scripting_conversation_advance_evaluate,
	"tells a conversation that it may advance",
	NULL,
	1,
	{ _hs_type_conversation }
};

static void ai_scripting_link_activation_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_link_activation(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_link_activation_definition =
{
	_hs_type_void,
	"ai_link_activation",
	hs_macro_function_parse,
	ai_scripting_link_activation_evaluate,
	"links the first encounter so that it will be made active whenever it detects that the second encounter is active",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_ai }
};

static void ai_scripting_berserk_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_berserk(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_berserk_definition =
{
	_hs_type_void,
	"ai_berserk",
	hs_macro_function_parse,
	ai_scripting_berserk_evaluate,
	"forces a group of actors to start or stop berserking",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_boolean }
};

static void ai_scripting_set_team_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_set_team(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_set_team_definition =
{
	_hs_type_void,
	"ai_set_team",
	hs_macro_function_parse,
	ai_scripting_set_team_evaluate,
	"makes an encounter change to a new team",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_enum_team }
};

static void ai_scripting_allow_charge_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_allow_charge(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_allow_charge_definition =
{
	_hs_type_void,
	"ai_allow_charge",
	hs_macro_function_parse,
	ai_scripting_allow_charge_evaluate,
	"either enables or disables charging behavior for a group of actors",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_boolean }
};

static void ai_scripting_allow_dormant_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_scripting_allow_dormant(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ai_scripting_allow_dormant_definition =
{
	_hs_type_void,
	"ai_allow_dormant",
	hs_macro_function_parse,
	ai_scripting_allow_dormant_evaluate,
	"either enables or disables automatic dormancy for a group of actors",
	NULL,
	2,
	{ _hs_type_ai, _hs_type_boolean }
};

static void ai_scripting_is_attacking_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = ai_scripting_is_attacking(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const ai_scripting_is_attacking_definition =
{
	_hs_type_boolean,
	"ai_is_attacking",
	hs_macro_function_parse,
	ai_scripting_is_attacking_evaluate,
	"returns whether a platoon is in the attacking mode (or if an encounter is specified, returns whether any platoon in that encounter is attacking)",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_command_list_status_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(short *)&result = ai_scripting_command_list_status(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const ai_scripting_command_list_status_definition =
{
	_hs_type_short_integer,
	"ai_command_list_status",
	hs_macro_function_parse,
	ai_scripting_command_list_status_evaluate,
	"gets the status of a number of units running command lists: 0 = none, 1 = finished command list, 2 = waiting for stimulus, 3 = running command list",
	NULL,
	1,
	{ _hs_type_object_list }
};

static void ai_scripting_going_to_vehicle_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(short *)&result = ai_scripting_going_to_vehicle(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const ai_scripting_going_to_vehicle_definition =
{
	_hs_type_short_integer,
	"ai_going_to_vehicle",
	hs_macro_function_parse,
	ai_scripting_going_to_vehicle_evaluate,
	"return the number of actors that are still trying to get into the specified vehicle",
	NULL,
	1,
	{ _hs_type_unit }
};

static void ai_scripting_living_count_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(short *)&result = ai_scripting_living_count(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const ai_scripting_living_count_definition =
{
	_hs_type_short_integer,
	"ai_living_count",
	hs_macro_function_parse,
	ai_scripting_living_count_evaluate,
	"return the number of living actors in the specified encounter and/or squad.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_living_fraction_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(real *)&result = ai_scripting_living_fraction(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const ai_scripting_living_fraction_definition =
{
	_hs_type_real,
	"ai_living_fraction",
	hs_macro_function_parse,
	ai_scripting_living_fraction_evaluate,
	"return the fraction [0-1] of living actors in the specified encounter and/or squad.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_strength_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(real *)&result = ai_scripting_strength(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const ai_scripting_strength_definition =
{
	_hs_type_real,
	"ai_strength",
	hs_macro_function_parse,
	ai_scripting_strength_evaluate,
	"return the current strength (average body vitality from 0-1) of the specified encounter and/or squad.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_swarm_count_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(short *)&result = ai_scripting_swarm_count(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const ai_scripting_swarm_count_definition =
{
	_hs_type_short_integer,
	"ai_swarm_count",
	hs_macro_function_parse,
	ai_scripting_swarm_count_evaluate,
	"return the number of swarm actors in the specified encounter and/or squad.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_nonswarm_count_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(short *)&result = ai_scripting_nonswarm_count(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const ai_scripting_nonswarm_count_definition =
{
	_hs_type_short_integer,
	"ai_nonswarm_count",
	hs_macro_function_parse,
	ai_scripting_nonswarm_count_evaluate,
	"return the number of non-swarm actors in the specified encounter and/or squad.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void object_list_from_ai_reference_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(long *)&result = object_list_from_ai_reference(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const object_list_from_ai_reference_definition =
{
	_hs_type_object_list,
	"ai_actors",
	hs_macro_function_parse,
	object_list_from_ai_reference_evaluate,
	"converts an ai reference to an object list.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_status_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(short *)&result = ai_scripting_status(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const ai_scripting_status_definition =
{
	_hs_type_short_integer,
	"ai_status",
	hs_macro_function_parse,
	ai_scripting_status_evaluate,
	"returns the most severe combat status of a group of actors (0=inactive, 1=noncombat, 2=guarding, 3=search/suspicious, 4=definite enemy(heard or magic awareness), 5=visible enemy, 6=engaging in combat.",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_scripting_conversation_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = ai_scripting_conversation(HS_ARGUMENT(short, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const ai_scripting_conversation_definition =
{
	_hs_type_boolean,
	"ai_conversation",
	hs_macro_function_parse,
	ai_scripting_conversation_evaluate,
	"tries to add an entry to the list of conversations waiting to play. returns FALSE if the required units could not be found to play the conversation, or if the player is too far away and the 'delay' flag is not set.",
	NULL,
	1,
	{ _hs_type_conversation }
};

static void ai_scripting_conversation_line_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(short *)&result = ai_scripting_conversation_line(HS_ARGUMENT(short, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const ai_scripting_conversation_line_definition =
{
	_hs_type_short_integer,
	"ai_conversation_line",
	hs_macro_function_parse,
	ai_scripting_conversation_line_evaluate,
	"returns which line the conversation is currently playing, or 999 if the conversation is not currently playing",
	NULL,
	1,
	{ _hs_type_conversation }
};

static void ai_scripting_conversation_status_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(short *)&result = ai_scripting_conversation_status(HS_ARGUMENT(short, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const ai_scripting_conversation_status_definition =
{
	_hs_type_short_integer,
	"ai_conversation_status",
	hs_macro_function_parse,
	ai_scripting_conversation_status_evaluate,
	"returns the status of a conversation (0=none, 1=trying to begin, 2=waiting for guys to get in position, 3=playing, 4=waiting to advance, 5=could not begin, 6=finished successfully, 7=aborted midway",
	NULL,
	1,
	{ _hs_type_conversation }
};

static void ai_scripting_allegiance_broken_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = ai_scripting_allegiance_broken(HS_ARGUMENT(short, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const ai_scripting_allegiance_broken_definition =
{
	_hs_type_boolean,
	"ai_allegiance_broken",
	hs_macro_function_parse,
	ai_scripting_allegiance_broken_evaluate,
	"returns whether two teams have an allegiance that is currently broken by traitorous behavior",
	NULL,
	2,
	{ _hs_type_enum_team, _hs_type_enum_team }
};

static void director_script_camera_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		director_script_camera(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const director_script_camera_definition =
{
	_hs_type_void,
	"camera_control",
	hs_macro_function_parse,
	director_script_camera_evaluate,
	"toggles script control of the camera.",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void scripted_camera_set_absolute_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_camera_set_absolute(HS_ARGUMENT(short, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_camera_set_absolute_definition =
{
	_hs_type_void,
	"camera_set",
	hs_macro_function_parse,
	scripted_camera_set_absolute_evaluate,
	"moves the camera to the specified camera point over the specified number of ticks.",
	NULL,
	2,
	{ _hs_type_cutscene_camera_point, _hs_type_short_integer }
};

static void scripted_camera_set_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_camera_set(HS_ARGUMENT(short, 0), HS_ARGUMENT(short, 1), HS_ARGUMENT(long, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_camera_set_definition =
{
	_hs_type_void,
	"camera_set_relative",
	hs_macro_function_parse,
	scripted_camera_set_evaluate,
	"moves the camera to the specified camera point over the specified number of ticks (position is relative to the specified object).",
	NULL,
	3,
	{ _hs_type_cutscene_camera_point, _hs_type_short_integer, _hs_type_object }
};

static void scripted_camera_set_animation_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_camera_set_animation(HS_ARGUMENT(long, 0), HS_ARGUMENT(char const *, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_camera_set_animation_definition =
{
	_hs_type_void,
	"camera_set_animation",
	hs_macro_function_parse,
	scripted_camera_set_animation_evaluate,
	"begins a prerecorded camera animation.",
	NULL,
	2,
	{ _hs_type_animation_graph, _hs_type_string }
};

static void scripted_camera_set_first_person_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_camera_set_first_person(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_camera_set_first_person_definition =
{
	_hs_type_void,
	"camera_set_first_person",
	hs_macro_function_parse,
	scripted_camera_set_first_person_evaluate,
	"makes the scripted camera follow a unit.",
	NULL,
	1,
	{ _hs_type_unit }
};

static void scripted_camera_set_dead_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_camera_set_dead(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_camera_set_dead_definition =
{
	_hs_type_void,
	"camera_set_dead",
	hs_macro_function_parse,
	scripted_camera_set_dead_evaluate,
	"makes the scripted camera zoom out around a unit as if it were dead.",
	NULL,
	1,
	{ _hs_type_unit }
};

static void scripted_camera_time_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(short *)&result = scripted_camera_time();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const scripted_camera_time_definition =
{
	_hs_type_short_integer,
	"camera_time",
	hs_macro_function_parse,
	scripted_camera_time_evaluate,
	"returns the number of ticks remaining in the current camera interpolation.",
	NULL,
	0
};

static void director_save_camera_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	director_save_camera();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const director_save_camera_definition =
{
	_hs_type_void,
	"debug_camera_save",
	hs_macro_function_parse,
	director_save_camera_evaluate,
	"saves the camera position and facing.",
	NULL,
	0
};

static void director_load_camera_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	director_load_camera();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const director_load_camera_definition =
{
	_hs_type_void,
	"debug_camera_load",
	hs_macro_function_parse,
	director_load_camera_evaluate,
	"loads the saved camera position and facing.",
	NULL,
	0
};

static void game_time_set_speed_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		game_time_set_speed(HS_ARGUMENT(real, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const game_time_set_speed_definition =
{
	_hs_type_void,
	"game_speed",
	hs_macro_function_parse,
	game_time_set_speed_evaluate,
	"changes the game speed.",
	NULL,
	1,
	{ _hs_type_real }
};

static void game_set_game_variant_from_name_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		game_set_game_variant_from_name(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const game_set_game_variant_from_name_definition =
{
	_hs_type_void,
	"game_variant",
	hs_macro_function_parse,
	game_set_game_variant_from_name_evaluate,
	"set the game engine",
	NULL,
	1,
	{ _hs_type_string }
};

static void game_time_get_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(long *)&result = game_time_get();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const game_time_get_definition =
{
	_hs_type_long_integer,
	"game_time",
	hs_macro_function_parse,
	game_time_get_evaluate,
	"gets ticks elapsed since the start of the game.",
	NULL,
	0
};

static void game_difficulty_level_get_ignore_easy_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(short *)&result = game_difficulty_level_get_ignore_easy();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const game_difficulty_level_get_ignore_easy_definition =
{
	_hs_type_enum_game_difficulty,
	"game_difficulty_get",
	hs_macro_function_parse,
	game_difficulty_level_get_ignore_easy_evaluate,
	"returns the current difficulty setting, but lies to you and will never return easy, instead returning normal",
	NULL,
	0
};

static void game_difficulty_level_get_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(short *)&result = game_difficulty_level_get();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const game_difficulty_level_get_definition =
{
	_hs_type_enum_game_difficulty,
	"game_difficulty_get_real",
	hs_macro_function_parse,
	game_difficulty_level_get_evaluate,
	"returns the actual current difficulty setting without lying",
	NULL,
	0
};

static void players_unzoom_all_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	players_unzoom_all();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const players_unzoom_all_definition =
{
	_hs_type_void,
	"players_unzoom_all",
	hs_macro_function_parse,
	players_unzoom_all_evaluate,
	"resets zoom levels on all players",
	NULL,
	0
};

static void player_input_enable_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		player_input_enable(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const player_input_enable_definition =
{
	_hs_type_void,
	"player_enable_input",
	hs_macro_function_parse,
	player_input_enable_evaluate,
	"toggle player input. the player can still free-look, but nothing else.",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void scripted_player_control_set_camera_control_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = scripted_player_control_set_camera_control(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const scripted_player_control_set_camera_control_definition =
{
	_hs_type_boolean,
	"player_camera_control",
	hs_macro_function_parse,
	scripted_player_control_set_camera_control_evaluate,
	"enables/disables camera control globally",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void player_control_action_test_reset_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	player_control_action_test_reset();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const player_control_action_test_reset_definition =
{
	_hs_type_void,
	"player_action_test_reset",
	hs_macro_function_parse,
	player_control_action_test_reset_evaluate,
	"resets the player action test state so that all tests will return false.",
	NULL,
	0
};

static void player_control_action_test_jump_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = player_control_action_test_jump();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const player_control_action_test_jump_definition =
{
	_hs_type_boolean,
	"player_action_test_jump",
	hs_macro_function_parse,
	player_control_action_test_jump_evaluate,
	"returns true if any player has jumped since the last call to (player_action_test_reset).",
	NULL,
	0
};

static void player_control_action_test_primary_trigger_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = player_control_action_test_primary_trigger();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const player_control_action_test_primary_trigger_definition =
{
	_hs_type_boolean,
	"player_action_test_primary_trigger",
	hs_macro_function_parse,
	player_control_action_test_primary_trigger_evaluate,
	"returns true if any player has used primary trigger since the last call to (player_action_test_reset).",
	NULL,
	0
};

static void player_control_action_test_grenade_trigger_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = player_control_action_test_grenade_trigger();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const player_control_action_test_grenade_trigger_definition =
{
	_hs_type_boolean,
	"player_action_test_grenade_trigger",
	hs_macro_function_parse,
	player_control_action_test_grenade_trigger_evaluate,
	"returns true if any player has used grenade trigger since the last call to (player_action_test_reset).",
	NULL,
	0
};

static void player_control_action_test_zoom_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = player_control_action_test_zoom();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const player_control_action_test_zoom_definition =
{
	_hs_type_boolean,
	"player_action_test_zoom",
	hs_macro_function_parse,
	player_control_action_test_zoom_evaluate,
	"returns true if any player has hit the zoom button since the last call to (player_action_test_reset).",
	NULL,
	0
};

static void player_control_action_test_action_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = player_control_action_test_action();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const player_control_action_test_action_definition =
{
	_hs_type_boolean,
	"player_action_test_action",
	hs_macro_function_parse,
	player_control_action_test_action_evaluate,
	"returns true if any player has hit the action key since the last call to (player_action_test_reset).",
	NULL,
	0
};

static void player_control_action_test_accept_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = player_control_action_test_accept();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const player_control_action_test_accept_definition =
{
	_hs_type_boolean,
	"player_action_test_accept",
	hs_macro_function_parse,
	player_control_action_test_accept_evaluate,
	"returns true if any player has hit accept since the last call to (player_action_test_reset).",
	NULL,
	0
};

static void player_control_action_test_back_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = player_control_action_test_back();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const player_control_action_test_back_definition =
{
	_hs_type_boolean,
	"player_action_test_back",
	hs_macro_function_parse,
	player_control_action_test_back_evaluate,
	"returns true if any player has hit the back key since the last call to (player_action_test_reset).",
	NULL,
	0
};

static void player_control_action_test_look_relative_up_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = player_control_action_test_look_relative_up();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const player_control_action_test_look_relative_up_definition =
{
	_hs_type_boolean,
	"player_action_test_look_relative_up",
	hs_macro_function_parse,
	player_control_action_test_look_relative_up_evaluate,
	"returns true if any player has looked up since the last call to (player_action_test_reset).",
	NULL,
	0
};

static void player_control_action_test_look_relative_down_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = player_control_action_test_look_relative_down();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const player_control_action_test_look_relative_down_definition =
{
	_hs_type_boolean,
	"player_action_test_look_relative_down",
	hs_macro_function_parse,
	player_control_action_test_look_relative_down_evaluate,
	"returns true if any player has looked down since the last call to (player_action_test_reset).",
	NULL,
	0
};

static void player_control_action_test_look_relative_left_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = player_control_action_test_look_relative_left();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const player_control_action_test_look_relative_left_definition =
{
	_hs_type_boolean,
	"player_action_test_look_relative_left",
	hs_macro_function_parse,
	player_control_action_test_look_relative_left_evaluate,
	"returns true if any player has looked left since the last call to (player_action_test_reset).",
	NULL,
	0
};

static void player_control_action_test_look_relative_right_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = player_control_action_test_look_relative_right();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const player_control_action_test_look_relative_right_definition =
{
	_hs_type_boolean,
	"player_action_test_look_relative_right",
	hs_macro_function_parse,
	player_control_action_test_look_relative_right_evaluate,
	"returns true if any player has looked right since the last call to (player_action_test_reset).",
	NULL,
	0
};

static void player_control_action_test_look_relative_all_directions_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = player_control_action_test_look_relative_all_directions();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const player_control_action_test_look_relative_all_directions_definition =
{
	_hs_type_boolean,
	"player_action_test_look_relative_all_directions",
	hs_macro_function_parse,
	player_control_action_test_look_relative_all_directions_evaluate,
	"returns true if any player has looked up, down, left, and right since the last call to (player_action_test_reset).",
	NULL,
	0
};

static void player_control_action_test_move_relative_all_directions_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = player_control_action_test_move_relative_all_directions();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const player_control_action_test_move_relative_all_directions_definition =
{
	_hs_type_boolean,
	"player_action_test_move_relative_all_directions",
	hs_macro_function_parse,
	player_control_action_test_move_relative_all_directions_evaluate,
	"returns true if any player has moved forward, backward, left, and right since the last call to (player_action_test_reset).",
	NULL,
	0
};

static void player_add_equipment_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		player_add_equipment(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1), HS_ARGUMENT(boolean, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const player_add_equipment_definition =
{
	_hs_type_void,
	"player_add_equipment",
	hs_macro_function_parse,
	player_add_equipment_evaluate,
	"adds/resets the player's health, shield, and inventory (weapons and grenades) to the named profile. resets if third parameter is true, adds if false.",
	NULL,
	3,
	{ _hs_type_unit, _hs_type_starting_profile, _hs_type_boolean }
};

static void debug_player_teleport_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		debug_player_teleport(HS_ARGUMENT(short, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const debug_player_teleport_definition =
{
	_hs_type_void,
	"debug_teleport_player",
	hs_macro_function_parse,
	debug_player_teleport_evaluate,
	"",
	NULL,
	2,
	{ _hs_type_short_integer, _hs_type_short_integer }
};

static void main_reset_map_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	main_reset_map();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const main_reset_map_definition =
{
	_hs_type_void,
	"map_reset",
	hs_macro_function_parse,
	main_reset_map_evaluate,
	"starts the map from the beginning.",
	NULL,
	0
};

static void main_set_map_name_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		main_set_map_name(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const main_set_map_name_definition =
{
	_hs_type_void,
	"map_name",
	hs_macro_function_parse,
	main_set_map_name_evaluate,
	"changes the name of the solo player map.",
	NULL,
	1,
	{ _hs_type_string }
};

static void main_set_multiplayer_map_name_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		main_set_multiplayer_map_name(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const main_set_multiplayer_map_name_definition =
{
	_hs_type_void,
	"multiplayer_map_name",
	hs_macro_function_parse,
	main_set_multiplayer_map_name_evaluate,
	"changes the name of the multiplayer map",
	NULL,
	1,
	{ _hs_type_string }
};

static void main_set_difficulty_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		main_set_difficulty(HS_ARGUMENT(short, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const main_set_difficulty_definition =
{
	_hs_type_void,
	"game_difficulty_set",
	hs_macro_function_parse,
	main_set_difficulty_evaluate,
	"changes the difficulty setting for the next map to be loaded.",
	NULL,
	1,
	{ _hs_type_enum_game_difficulty }
};

static void main_crash_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		main_crash(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const main_crash_definition =
{
	_hs_type_void,
	"crash",
	hs_macro_function_parse,
	main_crash_evaluate,
	"crashes (for debugging).",
	NULL,
	1,
	{ _hs_type_string }
};

static void scenario_switch_structure_bsp_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scenario_switch_structure_bsp(HS_ARGUMENT(short, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scenario_switch_structure_bsp_definition =
{
	_hs_type_void,
	"switch_bsp",
	hs_macro_function_parse,
	scenario_switch_structure_bsp_evaluate,
	"takes off your condom and changes to a different structure bsp",
	NULL,
	1,
	{ _hs_type_short_integer }
};

static void global_structure_bsp_index_get_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(short *)&result = global_structure_bsp_index_get();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const global_structure_bsp_index_get_definition =
{
	_hs_type_short_integer,
	"structure_bsp_index",
	hs_macro_function_parse,
	global_structure_bsp_index_get_evaluate,
	"returns the current structure bsp index",
	NULL,
	0
};

static void main_print_version_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	main_print_version();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const main_print_version_definition =
{
	_hs_type_void,
	"version",
	hs_macro_function_parse,
	main_print_version_evaluate,
	"prints the build version.",
	NULL,
	0
};

static void main_set_game_connection_to_film_playback_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	main_set_game_connection_to_film_playback();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const main_set_game_connection_to_film_playback_definition =
{
	_hs_type_void,
	"playback",
	hs_macro_function_parse,
	main_set_game_connection_to_film_playback_evaluate,
	"starts game in film playback mode",
	NULL,
	0
};

static void texture_cache_flush_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	texture_cache_flush();
	hs_return(thread_index, 0);
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const texture_cache_flush_definition =
{
	_hs_type_void,
	"texture_cache_flush",
	hs_macro_function_parse,
	texture_cache_flush_evaluate,
	"don't make me kick your ass",
	NULL,
	0
};

static void sound_cache_flush_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	sound_cache_flush();
	hs_return(thread_index, 0);
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const sound_cache_flush_definition =
{
	_hs_type_void,
	"sound_cache_flush",
	hs_macro_function_parse,
	sound_cache_flush_evaluate,
	"i'm a rebel!",
	NULL,
	0
};

static void debug_dump_memory_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	debug_dump_memory();
	hs_return(thread_index, 0);
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const debug_dump_memory_definition =
{
	_hs_type_void,
	"debug_memory",
	hs_macro_function_parse,
	debug_dump_memory_evaluate,
	"dumps memory leaks.",
	NULL,
	0
};

static void debug_dump_memory_by_file_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	debug_dump_memory_by_file();
	hs_return(thread_index, 0);
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const debug_dump_memory_by_file_definition =
{
	_hs_type_void,
	"debug_memory_by_file",
	hs_macro_function_parse,
	debug_dump_memory_by_file_evaluate,
	"dumps memory leaks by source file.",
	NULL,
	0
};

static void debug_dump_memory_for_file_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		debug_dump_memory_for_file(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const debug_dump_memory_for_file_definition =
{
	_hs_type_void,
	"debug_memory_for_file",
	hs_macro_function_parse,
	debug_dump_memory_for_file_evaluate,
	"dumps memory leaks from the specified source file.",
	NULL,
	1,
	{ _hs_type_string }
};

static void tag_groups_dump_memory_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const tag_groups_dump_memory_definition =
{
	_hs_type_void,
	"debug_tags",
	hs_macro_function_parse,
	tag_groups_dump_memory_evaluate,
	"writes all memory being used by tag files into tag_dump.txt",
	NULL,
	0
};

static void profile_initialize_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	profile_initialize();
	hs_return(thread_index, 0);
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const profile_initialize_definition =
{
	_hs_type_void,
	"profile_reset",
	hs_macro_function_parse,
	profile_initialize_evaluate,
	"resets profiling data.",
	NULL,
	0
};

static void profile_dump_to_file_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		profile_dump_to_file(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const profile_dump_to_file_definition =
{
	_hs_type_void,
	"profile_dump",
	hs_macro_function_parse,
	profile_dump_to_file_evaluate,
	"dumps profile based on a substring.",
	NULL,
	1,
	{ _hs_type_string }
};

static void profile_sections_activate_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		profile_sections_activate(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const profile_sections_activate_definition =
{
	_hs_type_void,
	"profile_activate",
	hs_macro_function_parse,
	profile_sections_activate_evaluate,
	"activates profile sections based on a substring.",
	NULL,
	1,
	{ _hs_type_string }
};

static void profile_sections_deactivate_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		profile_sections_deactivate(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const profile_sections_deactivate_definition =
{
	_hs_type_void,
	"profile_deactivate",
	hs_macro_function_parse,
	profile_sections_deactivate_evaluate,
	"deactivates profile sections based on a substring.",
	NULL,
	1,
	{ _hs_type_string }
};

static void profile_graph_toggle_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		profile_graph_toggle(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const profile_graph_toggle_definition =
{
	_hs_type_void,
	"profile_graph_toggle",
	hs_macro_function_parse,
	profile_graph_toggle_evaluate,
	"enables or disables profile graph display of a particular value.",
	NULL,
	1,
	{ _hs_type_string }
};

static void debug_pvs_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		debug_pvs(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const debug_pvs_definition =
{
	_hs_type_void,
	"debug_pvs",
	hs_macro_function_parse,
	debug_pvs_evaluate,
	"displays the current pvs.",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void radiosity_hack_start_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const radiosity_hack_start_definition =
{
	_hs_type_void,
	"radiosity_start",
	hs_macro_function_parse,
	radiosity_hack_start_evaluate,
	"starts radiosity computation.",
	NULL,
	0
};

static void radiosity_hack_save_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const radiosity_hack_save_definition =
{
	_hs_type_void,
	"radiosity_save",
	hs_macro_function_parse,
	radiosity_hack_save_evaluate,
	"saves radiosity solution.",
	NULL,
	0
};

static void radiosity_hack_find_point_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const radiosity_hack_find_point_definition =
{
	_hs_type_void,
	"radiosity_debug_point",
	hs_macro_function_parse,
	radiosity_hack_find_point_evaluate,
	"tests sun occlusion at a point.",
	NULL,
	0
};

static void ai_profile_change_render_spray_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	ai_profile_change_render_spray();
	hs_return(thread_index, 0);
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const ai_profile_change_render_spray_definition =
{
	_hs_type_void,
	"ai_lines",
	hs_macro_function_parse,
	ai_profile_change_render_spray_evaluate,
	"cycles through AI line-spray modes",
	NULL,
	0
};

static void ai_debug_sound_point_set_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	ai_debug_sound_point_set();
	hs_return(thread_index, 0);
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const ai_debug_sound_point_set_definition =
{
	_hs_type_void,
	"ai_debug_sound_point_set",
	hs_macro_function_parse,
	ai_debug_sound_point_set_evaluate,
	"drops the AI debugging sound point at the camera location",
	NULL,
	0
};

static void ai_debug_vocalize_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_debug_vocalize(HS_ARGUMENT(char const *, 0), HS_ARGUMENT(char const *, 1));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const ai_debug_vocalize_definition =
{
	_hs_type_void,
	"ai_debug_vocalize",
	hs_macro_function_parse,
	ai_debug_vocalize_evaluate,
	"makes the selected AI vocalize",
	NULL,
	2,
	{ _hs_type_string, _hs_type_string }
};

static void ai_debug_teleport_to_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_debug_teleport_to(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const ai_debug_teleport_to_definition =
{
	_hs_type_void,
	"ai_debug_teleport_to",
	hs_macro_function_parse,
	ai_debug_teleport_to_evaluate,
	"teleports all players to the specified encounter",
	NULL,
	1,
	{ _hs_type_ai }
};

static void ai_debug_speak_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_debug_speak(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const ai_debug_speak_definition =
{
	_hs_type_void,
	"ai_debug_speak",
	hs_macro_function_parse,
	ai_debug_speak_evaluate,
	"makes the currently selected AI speak a vocalization (e.g. ai_speak \"pain minor\")",
	NULL,
	1,
	{ _hs_type_string }
};

static void ai_debug_speak_list_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ai_debug_speak_list(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const ai_debug_speak_list_definition =
{
	_hs_type_void,
	"ai_debug_speak_list",
	hs_macro_function_parse,
	ai_debug_speak_list_evaluate,
	"makes the currently selected AI speak a list of vocalizations (e.g. ai_speak_list \"involuntary\")",
	NULL,
	1,
	{ _hs_type_string }
};

static void player_effect_screen_fade_in_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		player_effect_screen_fade_in(HS_ARGUMENT(real, 0), HS_ARGUMENT(real, 1), HS_ARGUMENT(real, 2), HS_ARGUMENT(short, 3));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const player_effect_screen_fade_in_definition =
{
	_hs_type_void,
	"fade_in",
	hs_macro_function_parse,
	player_effect_screen_fade_in_evaluate,
	"does a screen fade in from a particular color",
	NULL,
	4,
	{ _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_short_integer }
};

static void player_effect_screen_fade_out_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		player_effect_screen_fade_out(HS_ARGUMENT(real, 0), HS_ARGUMENT(real, 1), HS_ARGUMENT(real, 2), HS_ARGUMENT(short, 3));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const player_effect_screen_fade_out_definition =
{
	_hs_type_void,
	"fade_out",
	hs_macro_function_parse,
	player_effect_screen_fade_out_evaluate,
	"does a screen fade out to a particular color",
	NULL,
	4,
	{ _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_short_integer }
};

static void cinematic_start_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	cinematic_start();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const cinematic_start_definition =
{
	_hs_type_void,
	"cinematic_start",
	hs_macro_function_parse,
	cinematic_start_evaluate,
	"initializes game to start a cinematic (interruptive) cutscene",
	NULL,
	0
};

static void cinematic_stop_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	cinematic_stop();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const cinematic_stop_definition =
{
	_hs_type_void,
	"cinematic_stop",
	hs_macro_function_parse,
	cinematic_stop_evaluate,
	"initializes the game to end a cinematic (interruptive) cutscene",
	NULL,
	0
};

static void cinematic_skip_start_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	cinematic_skip_start();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const cinematic_skip_start_definition =
{
	_hs_type_void,
	"cinematic_skip_start_internal",
	hs_macro_function_parse,
	cinematic_skip_start_evaluate,
	"",
	NULL,
	0
};

static void cinematic_skip_stop_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	cinematic_skip_stop();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const cinematic_skip_stop_definition =
{
	_hs_type_void,
	"cinematic_skip_stop_internal",
	hs_macro_function_parse,
	cinematic_skip_stop_evaluate,
	"",
	NULL,
	0
};

static void cinematic_show_letterbox_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		cinematic_show_letterbox(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const cinematic_show_letterbox_definition =
{
	_hs_type_void,
	"cinematic_show_letterbox",
	hs_macro_function_parse,
	cinematic_show_letterbox_evaluate,
	"sets or removes the letterbox bars",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void cinematic_set_title_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		cinematic_set_title(HS_ARGUMENT(short, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const cinematic_set_title_definition =
{
	_hs_type_void,
	"cinematic_set_title",
	hs_macro_function_parse,
	cinematic_set_title_evaluate,
	"activates the chapter title",
	NULL,
	1,
	{ _hs_type_cutscene_title }
};

static void cinematic_set_title_delayed_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		cinematic_set_title_delayed(HS_ARGUMENT(short, 0), HS_ARGUMENT(real, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const cinematic_set_title_delayed_definition =
{
	_hs_type_void,
	"cinematic_set_title_delayed",
	hs_macro_function_parse,
	cinematic_set_title_delayed_evaluate,
	"activates the chapter title, delayed by <real> seconds",
	NULL,
	2,
	{ _hs_type_cutscene_title, _hs_type_real }
};

static void cinematic_suppress_bsp_object_creation_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		cinematic_suppress_bsp_object_creation(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const cinematic_suppress_bsp_object_creation_definition =
{
	_hs_type_void,
	"cinematic_suppress_bsp_object_creation",
	hs_macro_function_parse,
	cinematic_suppress_bsp_object_creation_evaluate,
	"suppresses or enables the automatic creation of objects during cutscenes due to a bsp switch",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void attract_mode_start_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	attract_mode_start();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const attract_mode_start_definition =
{
	_hs_type_void,
	"attract_mode_start",
	hs_macro_function_parse,
	attract_mode_start_evaluate,
	"",
	NULL,
	0
};

static void main_won_map_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	main_won_map();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const main_won_map_definition =
{
	_hs_type_void,
	"game_won",
	hs_macro_function_parse,
	main_won_map_evaluate,
	"causes the player to successfully finish the current level and move to the next",
	NULL,
	0
};

static void main_lost_map_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	main_lost_map();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const main_lost_map_definition =
{
	_hs_type_void,
	"game_lost",
	hs_macro_function_parse,
	main_lost_map_evaluate,
	"causes the player to revert to his previous saved game",
	NULL,
	0
};

static void game_safe_to_save_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = game_safe_to_save();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const game_safe_to_save_definition =
{
	_hs_type_boolean,
	"game_safe_to_save",
	hs_macro_function_parse,
	game_safe_to_save_evaluate,
	"returns FALSE if it would be a bad idea to save the player's game right now",
	NULL,
	0
};

static void game_all_quiet_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = game_all_quiet();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const game_all_quiet_definition =
{
	_hs_type_boolean,
	"game_all_quiet",
	hs_macro_function_parse,
	game_all_quiet_evaluate,
	"returns FALSE if there are bad guys around, projectiles in the air, etc.",
	NULL,
	0
};

static void game_safe_to_speak_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = game_safe_to_speak();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const game_safe_to_speak_definition =
{
	_hs_type_boolean,
	"game_safe_to_speak",
	hs_macro_function_parse,
	game_safe_to_speak_evaluate,
	"returns FALSE if it would be a bad idea to save the player's game right now",
	NULL,
	0
};

static void game_is_cooperative_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = game_is_cooperative();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const game_is_cooperative_definition =
{
	_hs_type_boolean,
	"game_is_cooperative",
	hs_macro_function_parse,
	game_is_cooperative_evaluate,
	"returns TRUE if the game is cooperative",
	NULL,
	0
};

static void main_save_map_safe_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	main_save_map_safe();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const main_save_map_safe_definition =
{
	_hs_type_void,
	"game_save",
	hs_macro_function_parse,
	main_save_map_safe_evaluate,
	"checks to see if it is safe to save game, then saves (gives up after 8 seconds)",
	NULL,
	0
};

static void main_save_cancel_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	main_save_cancel();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const main_save_cancel_definition =
{
	_hs_type_void,
	"game_save_cancel",
	hs_macro_function_parse,
	main_save_cancel_evaluate,
	"cancels any pending game_save, timeout or not",
	NULL,
	0
};

static void main_save_map_no_timeout_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	main_save_map_no_timeout();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const main_save_map_no_timeout_definition =
{
	_hs_type_void,
	"game_save_no_timeout",
	hs_macro_function_parse,
	main_save_map_no_timeout_evaluate,
	"checks to see if it is safe to save game, then saves (this version never gives up)",
	NULL,
	0
};

static void main_save_map_nonsafe_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	main_save_map_nonsafe();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const main_save_map_nonsafe_definition =
{
	_hs_type_void,
	"game_save_totally_unsafe",
	hs_macro_function_parse,
	main_save_map_nonsafe_evaluate,
	"disregards player's current situation",
	NULL,
	0
};

static void main_saving_map_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = main_saving_map();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const main_saving_map_definition =
{
	_hs_type_boolean,
	"game_saving",
	hs_macro_function_parse,
	main_saving_map_evaluate,
	"checks to see if the game is trying to save the map.",
	NULL,
	0
};

static void main_revert_map_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	main_revert_map();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const main_revert_map_definition =
{
	_hs_type_void,
	"game_revert",
	hs_macro_function_parse,
	main_revert_map_evaluate,
	"reverts to last saved game, if any (for testing, the first bastard that does this to me gets it in the head)",
	NULL,
	0
};

static void main_load_core_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	main_load_core();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const main_load_core_definition =
{
	_hs_type_void,
	"core_load",
	hs_macro_function_parse,
	main_load_core_evaluate,
	"loads debug game state from core\\core.bin",
	NULL,
	0
};

static void main_load_core_at_startup_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	main_load_core_at_startup();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const main_load_core_at_startup_definition =
{
	_hs_type_void,
	"core_load_at_startup",
	hs_macro_function_parse,
	main_load_core_at_startup_evaluate,
	"loads debug game state from core\\core.bin as soon as the map is initialized",
	NULL,
	0
};

static void main_load_core_name_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		main_load_core_name(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const main_load_core_name_definition =
{
	_hs_type_void,
	"core_load_name",
	hs_macro_function_parse,
	main_load_core_name_evaluate,
	"loads debug game state from core\\<path>",
	NULL,
	1,
	{ _hs_type_string }
};

static void main_load_core_name_at_startup_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		main_load_core_name_at_startup(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const main_load_core_name_at_startup_definition =
{
	_hs_type_void,
	"core_load_name_at_startup",
	hs_macro_function_parse,
	main_load_core_name_at_startup_evaluate,
	"loads debug game state from core\\<path> as soon as the map is initialized",
	NULL,
	1,
	{ _hs_type_string }
};

static void main_save_core_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	main_save_core();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const main_save_core_definition =
{
	_hs_type_void,
	"core_save",
	hs_macro_function_parse,
	main_save_core_evaluate,
	"saves debug game state to core\\core.bin",
	NULL,
	0
};

static void main_save_core_name_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		main_save_core_name(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const main_save_core_name_definition =
{
	_hs_type_void,
	"core_save_name",
	hs_macro_function_parse,
	main_save_core_name_evaluate,
	"saves debug game state to core\\<path>",
	NULL,
	1,
	{ _hs_type_string }
};

static void main_skip_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		main_skip(HS_ARGUMENT(short, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const main_skip_definition =
{
	_hs_type_void,
	"game_skip_ticks",
	hs_macro_function_parse,
	main_skip_evaluate,
	"skips <short> amount of game ticks. ONLY USE IN CUTSCENES!!!",
	NULL,
	1,
	{ _hs_type_short_integer }
};

static void game_state_reverted_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = game_state_reverted();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const game_state_reverted_definition =
{
	_hs_type_boolean,
	"game_reverted",
	hs_macro_function_parse,
	game_state_reverted_evaluate,
	"don't use this for anything, you black-hearted bastards.",
	NULL,
	0
};

static void scripted_sound_new_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_sound_new(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1), HS_ARGUMENT(real, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_sound_new_definition =
{
	_hs_type_void,
	"sound_impulse_start",
	hs_macro_function_parse,
	scripted_sound_new_evaluate,
	"plays an impulse sound from the specified source object (or \"none\"), with the specified scale.",
	NULL,
	3,
	{ _hs_type_sound, _hs_type_object, _hs_type_real }
};

static void scripted_sound_time_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(long *)&result = scripted_sound_time(HS_ARGUMENT(long, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const scripted_sound_time_definition =
{
	_hs_type_long_integer,
	"sound_impulse_time",
	hs_macro_function_parse,
	scripted_sound_time_evaluate,
	"returns the time remaining for the specified impulse sound.",
	NULL,
	1,
	{ _hs_type_sound }
};

static void scripted_sound_stop_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_sound_stop(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_sound_stop_definition =
{
	_hs_type_void,
	"sound_impulse_stop",
	hs_macro_function_parse,
	scripted_sound_stop_evaluate,
	"stops the specified impulse sound.",
	NULL,
	1,
	{ _hs_type_sound }
};

static void scripted_foley_predict_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_foley_predict(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_foley_predict_definition =
{
	_hs_type_void,
	"sound_looping_predict",
	hs_macro_function_parse,
	scripted_foley_predict_evaluate,
	"your mom.",
	NULL,
	1,
	{ _hs_type_looping_sound }
};

static void scripted_looping_sound_start_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_looping_sound_start(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1), HS_ARGUMENT(real, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_looping_sound_start_definition =
{
	_hs_type_void,
	"sound_looping_start",
	hs_macro_function_parse,
	scripted_looping_sound_start_evaluate,
	"plays a looping sound from the specified source object (or \"none\"), with the specified scale.",
	NULL,
	3,
	{ _hs_type_looping_sound, _hs_type_object, _hs_type_real }
};

static void scripted_looping_sound_stop_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_looping_sound_stop(HS_ARGUMENT(long, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_looping_sound_stop_definition =
{
	_hs_type_void,
	"sound_looping_stop",
	hs_macro_function_parse,
	scripted_looping_sound_stop_evaluate,
	"stops the specified looping sound.",
	NULL,
	1,
	{ _hs_type_looping_sound }
};

static void scripted_looping_sound_set_scale_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_looping_sound_set_scale(HS_ARGUMENT(long, 0), HS_ARGUMENT(real, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_looping_sound_set_scale_definition =
{
	_hs_type_void,
	"sound_looping_set_scale",
	hs_macro_function_parse,
	scripted_looping_sound_set_scale_evaluate,
	"changes the scale of the sound (which should affect the volume) within the range 0 to 1.",
	NULL,
	2,
	{ _hs_type_looping_sound, _hs_type_real }
};

static void scripted_looping_sound_set_alternate_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_looping_sound_set_alternate(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_looping_sound_set_alternate_definition =
{
	_hs_type_void,
	"sound_looping_set_alternate",
	hs_macro_function_parse,
	scripted_looping_sound_set_alternate_evaluate,
	"enables or disables the alternate loop/alternate end for a looping sound.",
	NULL,
	2,
	{ _hs_type_looping_sound, _hs_type_boolean }
};

static void debug_sound_classes_enable_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		debug_sound_classes_enable(HS_ARGUMENT(char const *, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const debug_sound_classes_enable_definition =
{
	_hs_type_void,
	"debug_sounds_enable",
	hs_macro_function_parse,
	debug_sound_classes_enable_evaluate,
	"enables or disabled all sound classes matching the substring.",
	NULL,
	2,
	{ _hs_type_string, _hs_type_boolean }
};

static void debug_sound_classes_set_distances_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		debug_sound_classes_set_distances(HS_ARGUMENT(char const *, 0), HS_ARGUMENT(real, 1), HS_ARGUMENT(real, 2));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const debug_sound_classes_set_distances_definition =
{
	_hs_type_void,
	"debug_sounds_distances",
	hs_macro_function_parse,
	debug_sound_classes_set_distances_evaluate,
	"changes the minimum and maximum distances for all sound classes matching the substring.",
	NULL,
	3,
	{ _hs_type_string, _hs_type_real, _hs_type_real }
};

static void debug_sound_classes_set_wet_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		debug_sound_classes_set_wet(HS_ARGUMENT(char const *, 0), HS_ARGUMENT(real, 1));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const debug_sound_classes_set_wet_definition =
{
	_hs_type_void,
	"debug_sounds_wet",
	hs_macro_function_parse,
	debug_sound_classes_set_wet_evaluate,
	"changes the reverb level for all sound classes matching the substring.",
	NULL,
	2,
	{ _hs_type_string, _hs_type_real }
};

static void sound_class_set_gain_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		sound_class_set_gain(HS_ARGUMENT(char const *, 0), HS_ARGUMENT(real, 1), HS_ARGUMENT(short, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const sound_class_set_gain_definition =
{
	_hs_type_void,
	"sound_class_set_gain",
	hs_macro_function_parse,
	sound_class_set_gain_evaluate,
	"changes the gain on the specified sound class(es) to the specified game over the specified number of ticks.",
	NULL,
	3,
	{ _hs_type_string, _hs_type_real, _hs_type_short_integer }
};

static void sound_enable_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		sound_enable(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const sound_enable_definition =
{
	_hs_type_void,
	"sound_enable",
	hs_macro_function_parse,
	sound_enable_evaluate,
	"enables or disables all sound.",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void vehicle_hover_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		vehicle_hover(HS_ARGUMENT(long, 0), HS_ARGUMENT(boolean, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const vehicle_hover_definition =
{
	_hs_type_void,
	"vehicle_hover",
	hs_macro_function_parse,
	vehicle_hover_evaluate,
	"stops the vehicle from running real physics and runs fake hovering physics instead.",
	NULL,
	2,
	{ _hs_type_vehicle, _hs_type_boolean }
};

static void scripted_show_hud_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = scripted_show_hud(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const scripted_show_hud_definition =
{
	_hs_type_boolean,
	"show_hud",
	hs_macro_function_parse,
	scripted_show_hud_evaluate,
	"shows or hides the hud",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void scripted_show_hud_help_text_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(boolean *)&result = scripted_show_hud_help_text(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, result);
	}

	return;
}

static struct hs_function_definition const scripted_show_hud_help_text_definition =
{
	_hs_type_boolean,
	"show_hud_help_text",
	hs_macro_function_parse,
	scripted_show_hud_help_text_evaluate,
	"shows or hides the hud help text",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void scripted_hud_set_flashing_state_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_hud_set_flashing_state(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_hud_set_flashing_state_definition =
{
	_hs_type_void,
	"enable_hud_help_flash",
	hs_macro_function_parse,
	scripted_hud_set_flashing_state_evaluate,
	"starts/stops the help text flashing",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void scripted_hud_restart_flashing_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	scripted_hud_restart_flashing();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const scripted_hud_restart_flashing_definition =
{
	_hs_type_void,
	"hud_help_flash_restart",
	hs_macro_function_parse,
	scripted_hud_restart_flashing_evaluate,
	"resets the timer for the help text flashing",
	NULL,
	0
};

static void hud_unit_activate_nav_point_with_flag_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hud_unit_activate_nav_point_with_flag(HS_ARGUMENT(short, 0), HS_ARGUMENT(long, 1), HS_ARGUMENT(short, 2), HS_ARGUMENT(real, 3));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hud_unit_activate_nav_point_with_flag_definition =
{
	_hs_type_void,
	"activate_nav_point_flag",
	hs_macro_function_parse,
	hud_unit_activate_nav_point_with_flag_evaluate,
	"activates a nav point type <string> attached to (local) player <unit> anchored to a flag with a vertical offset <real>. If the player is not local to the machine, this will fail",
	NULL,
	4,
	{ _hs_type_navpoint, _hs_type_unit, _hs_type_cutscene_flag, _hs_type_real }
};

static void hud_unit_activate_nav_point_with_object_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hud_unit_activate_nav_point_with_object(HS_ARGUMENT(short, 0), HS_ARGUMENT(long, 1), HS_ARGUMENT(long, 2), HS_ARGUMENT(real, 3));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hud_unit_activate_nav_point_with_object_definition =
{
	_hs_type_void,
	"activate_nav_point_object",
	hs_macro_function_parse,
	hud_unit_activate_nav_point_with_object_evaluate,
	"activates a nav point type <string> attached to (local) player <unit> anchored to an object with a vertical offset <real>. If the player is not local to the machine, this will fail",
	NULL,
	4,
	{ _hs_type_navpoint, _hs_type_unit, _hs_type_object, _hs_type_real }
};

static void hud_activate_team_nav_point_with_flag_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hud_activate_team_nav_point_with_flag(HS_ARGUMENT(short, 0), HS_ARGUMENT(short, 1), HS_ARGUMENT(short, 2), HS_ARGUMENT(real, 3));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hud_activate_team_nav_point_with_flag_definition =
{
	_hs_type_void,
	"activate_team_nav_point_flag",
	hs_macro_function_parse,
	hud_activate_team_nav_point_with_flag_evaluate,
	"activates a nav point type <string> attached to a team anchored to a flag with a vertical offset <real>. If the player is not local to the machine, this will fail",
	NULL,
	4,
	{ _hs_type_navpoint, _hs_type_enum_team, _hs_type_cutscene_flag, _hs_type_real }
};

static void hud_activate_team_nav_point_with_object_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hud_activate_team_nav_point_with_object(HS_ARGUMENT(short, 0), HS_ARGUMENT(short, 1), HS_ARGUMENT(long, 2), HS_ARGUMENT(real, 3));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hud_activate_team_nav_point_with_object_definition =
{
	_hs_type_void,
	"activate_team_nav_point_object",
	hs_macro_function_parse,
	hud_activate_team_nav_point_with_object_evaluate,
	"activates a nav point type <string> attached to a team anchored to an object with a vertical offset <real>. If the player is not local to the machine, this will fail",
	NULL,
	4,
	{ _hs_type_navpoint, _hs_type_enum_team, _hs_type_object, _hs_type_real }
};

static void hud_unit_deactivate_nav_point_with_flag_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hud_unit_deactivate_nav_point_with_flag(HS_ARGUMENT(long, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hud_unit_deactivate_nav_point_with_flag_definition =
{
	_hs_type_void,
	"deactivate_nav_point_flag",
	hs_macro_function_parse,
	hud_unit_deactivate_nav_point_with_flag_evaluate,
	"deactivates a nav point type attached to a player <unit> anchored to a flag",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_cutscene_flag }
};

static void hud_unit_deactivate_nav_point_with_object_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hud_unit_deactivate_nav_point_with_object(HS_ARGUMENT(long, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hud_unit_deactivate_nav_point_with_object_definition =
{
	_hs_type_void,
	"deactivate_nav_point_object",
	hs_macro_function_parse,
	hud_unit_deactivate_nav_point_with_object_evaluate,
	"deactivates a nav point type attached to a player <unit> anchored to an object",
	NULL,
	2,
	{ _hs_type_unit, _hs_type_object }
};

static void hud_deactivate_team_nav_point_with_flag_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hud_deactivate_team_nav_point_with_flag(HS_ARGUMENT(short, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hud_deactivate_team_nav_point_with_flag_definition =
{
	_hs_type_void,
	"deactivate_team_nav_point_flag",
	hs_macro_function_parse,
	hud_deactivate_team_nav_point_with_flag_evaluate,
	"deactivates a nav point type attached to a team anchored to a flag",
	NULL,
	2,
	{ _hs_type_enum_team, _hs_type_cutscene_flag }
};

static void hud_deactivate_team_nav_point_with_object_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hud_deactivate_team_nav_point_with_object(HS_ARGUMENT(short, 0), HS_ARGUMENT(long, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const hud_deactivate_team_nav_point_with_object_definition =
{
	_hs_type_void,
	"deactivate_team_nav_point_object",
	hs_macro_function_parse,
	hud_deactivate_team_nav_point_with_object_evaluate,
	"deactivates a nav point type attached to a team anchored to an object",
	NULL,
	2,
	{ _hs_type_enum_team, _hs_type_object }
};

static void terminal_clear_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	terminal_clear();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const terminal_clear_definition =
{
	_hs_type_void,
	"cls",
	hs_macro_function_parse,
	terminal_clear_evaluate,
	"clears console text from the screen",
	NULL,
	0
};

static void errors_overflow_suppression_enable_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		errors_overflow_suppression_enable(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const errors_overflow_suppression_enable_definition =
{
	_hs_type_void,
	"error_overflow_suppression",
	hs_macro_function_parse,
	errors_overflow_suppression_enable_evaluate,
	"enables or disables the suppression of error spamming",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void structure_lens_flares_place_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	structure_lens_flares_place();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const structure_lens_flares_place_definition =
{
	_hs_type_void,
	"structure_lens_flares_place",
	hs_macro_function_parse,
	structure_lens_flares_place_evaluate,
	"places lens flares in the structure bsp",
	NULL,
	0
};

static void scripted_player_effect_set_translation_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_player_effect_set_translation(HS_ARGUMENT(real, 0), HS_ARGUMENT(real, 1), HS_ARGUMENT(real, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_player_effect_set_translation_definition =
{
	_hs_type_void,
	"player_effect_set_max_translation",
	hs_macro_function_parse,
	scripted_player_effect_set_translation_evaluate,
	"<x> <y> <z>",
	NULL,
	3,
	{ _hs_type_real, _hs_type_real, _hs_type_real }
};

static void scripted_player_effect_set_rotation_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_player_effect_set_rotation(HS_ARGUMENT(real, 0), HS_ARGUMENT(real, 1), HS_ARGUMENT(real, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_player_effect_set_rotation_definition =
{
	_hs_type_void,
	"player_effect_set_max_rotation",
	hs_macro_function_parse,
	scripted_player_effect_set_rotation_evaluate,
	"<yaw> <pitch> <roll>",
	NULL,
	3,
	{ _hs_type_real, _hs_type_real, _hs_type_real }
};

static void scripted_player_effect_set_rumble_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_player_effect_set_rumble(HS_ARGUMENT(real, 0), HS_ARGUMENT(real, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_player_effect_set_rumble_definition =
{
	_hs_type_void,
	"player_effect_set_max_rumble",
	hs_macro_function_parse,
	scripted_player_effect_set_rumble_evaluate,
	"<left> <right>",
	NULL,
	2,
	{ _hs_type_real, _hs_type_real }
};

static void scripted_player_effect_start_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_player_effect_start(HS_ARGUMENT(real, 0), HS_ARGUMENT(real, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_player_effect_start_definition =
{
	_hs_type_void,
	"player_effect_start",
	hs_macro_function_parse,
	scripted_player_effect_start_evaluate,
	"<max_intensity> <attack time>",
	NULL,
	2,
	{ _hs_type_real, _hs_type_real }
};

static void scripted_player_effect_stop_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_player_effect_stop(HS_ARGUMENT(real, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_player_effect_stop_definition =
{
	_hs_type_void,
	"player_effect_stop",
	hs_macro_function_parse,
	scripted_player_effect_stop_evaluate,
	"<decay>",
	NULL,
	1,
	{ _hs_type_real }
};

static void scripted_hud_show_health_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_hud_show_health(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_hud_show_health_definition =
{
	_hs_type_void,
	"hud_show_health",
	hs_macro_function_parse,
	scripted_hud_show_health_evaluate,
	"hides/shows the health panel",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void scripted_hud_blink_health_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_hud_blink_health(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_hud_blink_health_definition =
{
	_hs_type_void,
	"hud_blink_health",
	hs_macro_function_parse,
	scripted_hud_blink_health_evaluate,
	"starts/stops manual blinking of the health panel",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void scripted_hud_show_shield_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_hud_show_shield(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_hud_show_shield_definition =
{
	_hs_type_void,
	"hud_show_shield",
	hs_macro_function_parse,
	scripted_hud_show_shield_evaluate,
	"hides/shows the shield panel",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void scripted_hud_blink_shield_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_hud_blink_shield(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_hud_blink_shield_definition =
{
	_hs_type_void,
	"hud_blink_shield",
	hs_macro_function_parse,
	scripted_hud_blink_shield_evaluate,
	"starts/stops manual blinking of the shield panel",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void scripted_hud_show_motion_sensor_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_hud_show_motion_sensor(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_hud_show_motion_sensor_definition =
{
	_hs_type_void,
	"hud_show_motion_sensor",
	hs_macro_function_parse,
	scripted_hud_show_motion_sensor_evaluate,
	"hides/shows the motion sensor panel",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void scripted_hud_blink_motion_sensor_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_hud_blink_motion_sensor(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_hud_blink_motion_sensor_definition =
{
	_hs_type_void,
	"hud_blink_motion_sensor",
	hs_macro_function_parse,
	scripted_hud_blink_motion_sensor_evaluate,
	"starts/stops manual blinking of the motion sensor panel",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void scripted_hud_show_crosshair_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_hud_show_crosshair(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_hud_show_crosshair_definition =
{
	_hs_type_void,
	"hud_show_crosshair",
	hs_macro_function_parse,
	scripted_hud_show_crosshair_evaluate,
	"hides/shows the weapon crosshair",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void scripted_hud_messages_clear_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	scripted_hud_messages_clear();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const scripted_hud_messages_clear_definition =
{
	_hs_type_void,
	"hud_clear_messages",
	hs_macro_function_parse,
	scripted_hud_messages_clear_evaluate,
	"clears all non-state messages on the hud",
	NULL,
	0
};

static void scripted_hud_set_state_message_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_hud_set_state_message(HS_ARGUMENT(short, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_hud_set_state_message_definition =
{
	_hs_type_void,
	"hud_set_help_text",
	hs_macro_function_parse,
	scripted_hud_set_state_message_evaluate,
	"displays <message> as the help text",
	NULL,
	1,
	{ _hs_type_hud_message }
};

static void scripted_hud_set_objective_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_hud_set_objective(HS_ARGUMENT(short, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_hud_set_objective_definition =
{
	_hs_type_void,
	"hud_set_objective_text",
	hs_macro_function_parse,
	scripted_hud_set_objective_evaluate,
	"sets <message> as the current objective",
	NULL,
	1,
	{ _hs_type_hud_message }
};

static void scripted_hud_set_timer_time_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_hud_set_timer_time(HS_ARGUMENT(short, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_hud_set_timer_time_definition =
{
	_hs_type_void,
	"hud_set_timer_time",
	hs_macro_function_parse,
	scripted_hud_set_timer_time_evaluate,
	"sets the time for the timer to <short> minutes and <short> seconds, and starts and displays timer",
	NULL,
	2,
	{ _hs_type_short_integer, _hs_type_short_integer }
};

static void scripted_hud_set_timer_warning_cutoff_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_hud_set_timer_warning_cutoff(HS_ARGUMENT(short, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_hud_set_timer_warning_cutoff_definition =
{
	_hs_type_void,
	"hud_set_timer_warning_time",
	hs_macro_function_parse,
	scripted_hud_set_timer_warning_cutoff_evaluate,
	"sets the warning time for the timer to <short> minutes and <short> seconds",
	NULL,
	2,
	{ _hs_type_short_integer, _hs_type_short_integer }
};

static void scripted_hud_set_timer_position_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_hud_set_timer_position(HS_ARGUMENT(short, 0), HS_ARGUMENT(short, 1), HS_ARGUMENT(short, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_hud_set_timer_position_definition =
{
	_hs_type_void,
	"hud_set_timer_position",
	hs_macro_function_parse,
	scripted_hud_set_timer_position_evaluate,
	"sets the timer upper left position to (x, y)=>(<short>, <short>)",
	NULL,
	3,
	{ _hs_type_short_integer, _hs_type_short_integer, _hs_type_enum_hud_corner }
};

static void scripted_hud_show_timer_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_hud_show_timer(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_hud_show_timer_definition =
{
	_hs_type_void,
	"show_hud_timer",
	hs_macro_function_parse,
	scripted_hud_show_timer_evaluate,
	"displays the hud timer",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void scripted_hud_pause_timer_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_hud_pause_timer(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const scripted_hud_pause_timer_definition =
{
	_hs_type_void,
	"pause_hud_timer",
	hs_macro_function_parse,
	scripted_hud_pause_timer_evaluate,
	"pauses or unpauses the hud timer",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void scripted_hud_get_timer_ticks_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(short *)&result = scripted_hud_get_timer_ticks();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const scripted_hud_get_timer_ticks_definition =
{
	_hs_type_short_integer,
	"hud_get_timer_ticks",
	hs_macro_function_parse,
	scripted_hud_get_timer_ticks_evaluate,
	"returns the ticks left on the hud timer",
	NULL,
	0
};

static void scripted_hud_time_code_show_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_hud_time_code_show(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const scripted_hud_time_code_show_definition =
{
	_hs_type_void,
	"time_code_show",
	hs_macro_function_parse,
	scripted_hud_time_code_show_evaluate,
	"shows the time code timer",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void scripted_hud_time_code_start_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		scripted_hud_time_code_start(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const scripted_hud_time_code_start_definition =
{
	_hs_type_void,
	"time_code_start",
	hs_macro_function_parse,
	scripted_hud_time_code_start_evaluate,
	"starts/stops the time code timer",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void scripted_hud_time_code_reset_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	scripted_hud_time_code_reset();
	hs_return(thread_index, 0);
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const scripted_hud_time_code_reset_definition =
{
	_hs_type_void,
	"time_code_reset",
	hs_macro_function_parse,
	scripted_hud_time_code_reset_evaluate,
	"resets the time code timer",
	NULL,
	0
};

static void rasterizer_decals_flush_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	rasterizer_decals_flush();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const rasterizer_decals_flush_definition =
{
	_hs_type_void,
	"rasterizer_decals_flush",
	hs_macro_function_parse,
	rasterizer_decals_flush_evaluate,
	"flush all decals",
	NULL,
	0
};

static void rasterizer_fps_accumulate_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	rasterizer_fps_accumulate();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const rasterizer_fps_accumulate_definition =
{
	_hs_type_void,
	"rasterizer_fps_accumulate",
	hs_macro_function_parse,
	rasterizer_fps_accumulate_evaluate,
	"average fps",
	NULL,
	0
};

static void rasterizer_model_ambient_reflection_tint_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		rasterizer_model_ambient_reflection_tint(HS_ARGUMENT(real, 0), HS_ARGUMENT(real, 1), HS_ARGUMENT(real, 2), HS_ARGUMENT(real, 3));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const rasterizer_model_ambient_reflection_tint_definition =
{
	_hs_type_void,
	"rasterizer_model_ambient_reflection_tint",
	hs_macro_function_parse,
	rasterizer_model_ambient_reflection_tint_evaluate,
	"",
	NULL,
	4,
	{ _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real }
};

static void rasterizer_lights_reset_for_new_map_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	rasterizer_lights_reset_for_new_map();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const rasterizer_lights_reset_for_new_map_definition =
{
	_hs_type_void,
	"rasterizer_lights_reset_for_new_map",
	hs_macro_function_parse,
	rasterizer_lights_reset_for_new_map_evaluate,
	"",
	NULL,
	0
};

static void rasterizer_script_screen_effect_set_value_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		rasterizer_script_screen_effect_set_value(HS_ARGUMENT(short, 0), HS_ARGUMENT(real, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const rasterizer_script_screen_effect_set_value_definition =
{
	_hs_type_void,
	"script_screen_effect_set_value",
	hs_macro_function_parse,
	rasterizer_script_screen_effect_set_value_evaluate,
	"sets a screen effect script value",
	NULL,
	2,
	{ _hs_type_short_integer, _hs_type_real }
};

static void rasterizer_screen_effect_start_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		rasterizer_screen_effect_start(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const rasterizer_screen_effect_start_definition =
{
	_hs_type_void,
	"cinematic_screen_effect_start",
	hs_macro_function_parse,
	rasterizer_screen_effect_start_evaluate,
	"starts screen effect; pass TRUE to clear",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void rasterizer_screen_effect_set_convolution_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		rasterizer_screen_effect_set_convolution(HS_ARGUMENT(short, 0), HS_ARGUMENT(short, 1), HS_ARGUMENT(real, 2), HS_ARGUMENT(real, 3), HS_ARGUMENT(real, 4));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const rasterizer_screen_effect_set_convolution_definition =
{
	_hs_type_void,
	"cinematic_screen_effect_set_convolution",
	hs_macro_function_parse,
	rasterizer_screen_effect_set_convolution_evaluate,
	"sets the convolution effect",
	NULL,
	5,
	{ _hs_type_short_integer, _hs_type_short_integer, _hs_type_real, _hs_type_real, _hs_type_real }
};

static void rasterizer_screen_effect_set_filter_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		rasterizer_screen_effect_set_filter(HS_ARGUMENT(real, 0), HS_ARGUMENT(real, 1), HS_ARGUMENT(real, 2), HS_ARGUMENT(real, 3), HS_ARGUMENT(boolean, 4), HS_ARGUMENT(real, 5));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const rasterizer_screen_effect_set_filter_definition =
{
	_hs_type_void,
	"cinematic_screen_effect_set_filter",
	hs_macro_function_parse,
	rasterizer_screen_effect_set_filter_evaluate,
	"sets the filter effect",
	NULL,
	6,
	{ _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_real, _hs_type_boolean, _hs_type_real }
};

static void rasterizer_screen_effect_set_filter_desaturation_tint_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		rasterizer_screen_effect_set_filter_desaturation_tint(HS_ARGUMENT(real, 0), HS_ARGUMENT(real, 1), HS_ARGUMENT(real, 2));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const rasterizer_screen_effect_set_filter_desaturation_tint_definition =
{
	_hs_type_void,
	"cinematic_screen_effect_set_filter_desaturation_tint",
	hs_macro_function_parse,
	rasterizer_screen_effect_set_filter_desaturation_tint_evaluate,
	"sets the desaturation filter tint color",
	NULL,
	3,
	{ _hs_type_real, _hs_type_real, _hs_type_real }
};

static void rasterizer_screen_effect_set_video_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		rasterizer_screen_effect_set_video(HS_ARGUMENT(short, 0), HS_ARGUMENT(real, 1));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const rasterizer_screen_effect_set_video_definition =
{
	_hs_type_void,
	"cinematic_screen_effect_set_video",
	hs_macro_function_parse,
	rasterizer_screen_effect_set_video_evaluate,
	"sets the video effect: <noise intensity[0,1]>, <overbright: 0=none, 1=2x, 2=4x>",
	NULL,
	2,
	{ _hs_type_short_integer, _hs_type_real }
};

static void rasterizer_screen_effect_stop_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	rasterizer_screen_effect_stop();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const rasterizer_screen_effect_stop_definition =
{
	_hs_type_void,
	"cinematic_screen_effect_stop",
	hs_macro_function_parse,
	rasterizer_screen_effect_stop_evaluate,
	"returns control of the screen effects to the rest of the game",
	NULL,
	0
};

static void rasterizer_set_near_clip_distance_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		rasterizer_set_near_clip_distance(HS_ARGUMENT(real, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const rasterizer_set_near_clip_distance_definition =
{
	_hs_type_void,
	"cinematic_set_near_clip_distance",
	hs_macro_function_parse,
	rasterizer_set_near_clip_distance_evaluate,
	"",
	NULL,
	1,
	{ _hs_type_real }
};

static void enumerate_memory_units_test_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	enumerate_memory_units_test();
	hs_return(thread_index, 0);
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const enumerate_memory_units_test_definition =
{
	_hs_type_void,
	"enumerate_memory_units",
	hs_macro_function_parse,
	enumerate_memory_units_test_evaluate,
	"enumerate memory units",
	NULL,
	0
};

static void saved_game_files_delete_all_custom_profiles_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
#ifdef DEBUG
	saved_game_files_delete_all_custom_profiles();
	hs_return(thread_index, 0);
#else
	hs_return(thread_index, 0);
#endif

	return;
}

static struct hs_function_definition const saved_game_files_delete_all_custom_profiles_definition =
{
	_hs_type_void,
	"delete_save_game_files",
	hs_macro_function_parse,
	saved_game_files_delete_all_custom_profiles_evaluate,
	"delete all custom profile files",
	NULL,
	0
};

static void player_ui_fast_setup_network_server_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	player_ui_fast_setup_network_server();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const player_ui_fast_setup_network_server_definition =
{
	_hs_type_void,
	"fast_setup_network_server",
	hs_macro_function_parse,
	player_ui_fast_setup_network_server_evaluate,
	"for zach's multiplayer testing",
	NULL,
	0
};

static void player_ui_activate_all_solo_levels_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	player_ui_activate_all_solo_levels();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const player_ui_activate_all_solo_levels_definition =
{
	_hs_type_void,
	"profile_unlock_solo_levels",
	hs_macro_function_parse,
	player_ui_activate_all_solo_levels_evaluate,
	"unlocks all the solo player levels for player 1's profile",
	NULL,
	0
};

static void player0_look_invert_pitch_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		player0_look_invert_pitch(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const player0_look_invert_pitch_definition =
{
	_hs_type_void,
	"player0_look_invert_pitch",
	hs_macro_function_parse,
	player0_look_invert_pitch_evaluate,
	"invert player0's look",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void player0_look_pitch_is_inverted_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = player0_look_pitch_is_inverted();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const player0_look_pitch_is_inverted_definition =
{
	_hs_type_boolean,
	"player0_look_pitch_is_inverted",
	hs_macro_function_parse,
	player0_look_pitch_is_inverted_evaluate,
	"returns TRUE if player0's look pitch is inverted",
	NULL,
	0
};

static void player0_joystick_set_is_normal_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;

	*(boolean *)&result = player0_joystick_set_is_normal();
	hs_return(thread_index, result);

	return;
}

static struct hs_function_definition const player0_joystick_set_is_normal_definition =
{
	_hs_type_boolean,
	"player0_joystick_set_is_normal",
	hs_macro_function_parse,
	player0_joystick_set_is_normal_evaluate,
	"returns TRUE if player0 is using the normal joystick set",
	NULL,
	0
};

static void ui_widget_debug_show_path_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		ui_widget_debug_show_path(HS_ARGUMENT(boolean, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const ui_widget_debug_show_path_definition =
{
	_hs_type_void,
	"ui_widget_show_path",
	hs_macro_function_parse,
	ui_widget_debug_show_path_evaluate,
	"blah blah",
	NULL,
	1,
	{ _hs_type_boolean }
};

static void display_scenario_help_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		display_scenario_help(HS_ARGUMENT(short, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const display_scenario_help_definition =
{
	_hs_type_void,
	"display_scenario_help",
	hs_macro_function_parse,
	display_scenario_help_evaluate,
	"display in-game help dialog",
	NULL,
	1,
	{ _hs_type_short_integer }
};

static void network_game_client_request_immediate_start_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	network_game_client_request_immediate_start();
	hs_return(thread_index, 0);

	return;
}

static struct hs_function_definition const network_game_client_request_immediate_start_definition =
{
	_hs_type_void,
	"network_game_start_now",
	hs_macro_function_parse,
	network_game_client_request_immediate_start_evaluate,
	"another one for zach",
	NULL,
	0
};

static void xbox_set_machine_name_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		xbox_set_machine_name(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}

	return;
}

static struct hs_function_definition const xbox_set_machine_name_definition =
{
	_hs_type_void,
	"xbox_set_machine_name",
	hs_macro_function_parse,
	xbox_set_machine_name_evaluate,
	"YAHSFFZ",
	NULL,
	1,
	{ _hs_type_string }
};

struct hs_function_definition const *hs_function_table[] =
{
	&begin_definition,
	&begin_random_definition,
	&if_definition,
	&cond_definition,
	&set_definition,
	&and_definition,
	&or_definition,
	&add_definition,
	&subtract_definition,
	&multiply_definition,
	&divide_definition,
	&min_definition,
	&max_definition,
	&equal_definition,
	&not_equal_definition,
	&gt_definition,
	&lt_definition,
	&gte_definition,
	&lte_definition,
	&sleep_definition,
	&sleep_until_definition,
	&wake_definition,
	&inspect_definition,
	&object_to_unit_definition,
	&debug_communication_suppress_definition,
	&debug_communication_ignore_definition,
	&debug_communication_focus_definition,
	&hs_not_definition,
	&hs_print_definition,
	&hs_players_definition,
	&hs_teleport_players_not_in_trigger_volume_definition,
	&scenario_trigger_volume_test_object_definition,
	&hs_trigger_volume_test_objects_any_definition,
	&hs_trigger_volume_test_objects_all_definition,
	&hs_object_teleport_definition,
	&hs_object_set_facing_definition,
	&hs_object_set_shield_definition,
	&hs_object_set_permutation_definition,
	&hs_object_create_definition,
	&hs_object_destroy_definition,
	&hs_object_create_anew_definition,
	&hs_object_create_containing_definition,
	&hs_object_create_anew_containing_definition,
	&hs_object_destroy_containing_definition,
	&hs_object_destroy_all_definition,
	&hs_object_list_get_element_definition,
	&object_list_count_definition,
	&hs_effect_new_definition,
	&hs_effect_new_from_object_marker_definition,
	&hs_damage_new_definition,
	&hs_damage_object_definition,
	&hs_objects_can_see_object_definition,
	&hs_objects_can_see_flag_definition,
	&hs_objects_delete_by_definition_definition,
	&hs_sound_set_gain_definition,
	&hs_sound_get_gain_definition,
	&hs_recompile_definition,
	&hs_doc_definition,
	&hs_help_definition,
	&random_range_definition,
	&real_random_range_definition,
	&numeric_countdown_timer_set_definition,
	&numeric_countdown_timer_get_definition,
	&numeric_countdown_timer_stop_definition,
	&numeric_countdown_timer_restart_definition,
	&breakable_surfaces_enable_definition,
	&recorded_animation_play_definition,
	&recorded_animation_play_and_delete_definition,
	&recorded_animation_play_and_hover_definition,
	&recorded_animation_kill_definition,
	&recorded_animation_get_time_left_definition,
	&object_set_ranged_attack_inhibited_definition,
	&object_set_melee_attack_inhibited_definition,
	&objects_dump_memory_definition,
	&object_scripting_set_collideable_definition,
	&objects_scripting_set_scale_definition,
	&objects_scripting_attach_definition,
	&objects_scripting_detach_definition,
	&garbage_collect_now_definition,
	&object_cannot_take_damage_definition,
	&object_can_take_damage_definition,
	&object_beautify_definition,
	&hs_objects_predict_definition,
	&object_definition_predict_definition,
	&object_pvs_activate_definition,
	&object_pvs_set_object_definition,
	&object_pvs_set_camera_point_definition,
	&object_pvs_clear_definition,
	&lights_enable_definition,
	&scenery_get_animation_time_definition,
	&scenery_animation_start_definition,
	&scenery_animation_start_at_frame_definition,
	&render_effects_definition,
	&unit_scripting_can_blink_definition,
	&unit_open_definition,
	&unit_close_definition,
	&unit_kill_definition,
	&unit_kill_silent_definition,
	&unit_get_custom_animation_time_definition,
	&unit_stop_custom_animation_definition,
	&unit_custom_animation_at_frame_definition,
	&unit_start_user_animation_definition,
	&unit_scripting_start_user_animation_list_definition,
	&unit_is_playing_custom_animation_definition,
	&unit_aim_without_turning_definition,
	&unit_set_emotion_definition,
	&unit_set_enterable_by_player_definition,
	&unit_scripting_enter_vehicle_definition,
	&unit_scripting_vehicle_test_seat_list_definition,
	&unit_scripting_vehicle_test_seat_definition,
	&unit_scripting_set_emotion_animation_definition,
	&unit_scripting_exit_vehicle_definition,
	&unit_scripting_set_maximum_vitality_definition,
	&units_scripting_set_maximum_vitality_definition,
	&unit_scripting_set_current_vitality_definition,
	&units_scripting_set_current_vitality_definition,
	&vehicle_scripting_load_magic_definition,
	&vehicle_scripting_unload_definition,
	&scripting_set_magic_base_seat_definition,
	&unit_scripting_set_seat_definition,
	&scripting_magic_melee_attack_definition,
	&unit_scripting_unit_riders_definition,
	&unit_scripting_unit_driver_definition,
	&unit_scripting_unit_gunner_definition,
	&unit_scripting_get_health_definition,
	&unit_scripting_get_shield_definition,
	&unit_scripting_get_grenade_count_definition,
	&unit_scripting_has_weapon_definition,
	&unit_scripting_has_weapon_readied_definition,
	&unit_scripting_doesnt_drop_items_definition,
	&unit_scripting_impervious_definition,
	&unit_scripting_suspended_definition,
	&unit_solo_player_integrated_night_vision_is_active_definition,
	&units_set_desired_flashlight_state_definition,
	&unit_set_desired_flashlight_state_definition,
	&unit_get_current_flashlight_state_definition,
	&device_set_never_appears_locked_definition,
	&device_get_power_definition,
	&device_set_power_definition,
	&device_set_desired_position_definition,
	&device_get_position_definition,
	&device_set_actual_position_definition,
	&device_group_get_value_definition,
	&device_group_set_desired_value_definition,
	&device_group_set_actual_value_definition,
	&device_one_sided_set_definition,
	&device_operates_automatically_set_definition,
	&device_group_change_only_once_more_set_definition,
	&breakable_surfaces_reset_definition,
	&cheat_all_powerups_definition,
	&cheat_all_weapons_definition,
	&cheat_all_vehicles_definition,
	&cheat_teleport_to_camera_definition,
	&cheat_active_camouflage_definition,
	&cheat_active_camouflage_local_player_definition,
	&cheats_load_definition,
	&ai_scripting_free_definition,
	&ai_scripting_free_units_definition,
	&ai_scripting_attach_unit_definition,
	&ai_scripting_attach_free_definition,
	&ai_scripting_detach_unit_definition,
	&ai_scripting_place_definition,
	&ai_scripting_kill_definition,
	&ai_scripting_kill_silent_definition,
	&ai_scripting_erase_definition,
	&ai_scripting_erase_all_definition,
	&ai_scripting_select_definition,
	&ai_scripting_deselect_definition,
	&ai_scripting_spawn_actor_definition,
	&ai_scripting_set_respawn_definition,
	&ai_scripting_set_deaf_definition,
	&ai_scripting_set_blind_definition,
	&ai_scripting_magically_see_encounter_definition,
	&ai_scripting_magically_see_players_definition,
	&ai_scripting_magically_see_unit_definition,
	&ai_scripting_timer_start_definition,
	&ai_scripting_timer_expire_definition,
	&ai_scripting_attack_definition,
	&ai_scripting_defend_definition,
	&ai_scripting_retreat_definition,
	&ai_scripting_maneuver_definition,
	&ai_scripting_maneuver_enable_definition,
	&ai_scripting_migrate_definition,
	&ai_scripting_migrate_and_speak_definition,
	&ai_scripting_migrate_by_unit_definition,
	&ai_scripting_allegiance_definition,
	&ai_scripting_allegiance_remove_definition,
	&ai_scripting_living_count_definition,
	&ai_scripting_living_fraction_definition,
	&ai_scripting_strength_definition,
	&ai_scripting_swarm_count_definition,
	&ai_scripting_nonswarm_count_definition,
	&object_list_from_ai_reference_definition,
	&ai_scripting_go_to_vehicle_definition,
	&ai_scripting_go_to_vehicle_override_definition,
	&ai_scripting_going_to_vehicle_definition,
	&ai_scripting_exit_vehicle_definition,
	&ai_scripting_braindead_definition,
	&ai_scripting_braindead_by_unit_definition,
	&ai_scripting_ignore_definition,
	&ai_scripting_prefer_target_definition,
	&ai_scripting_teleport_starting_location_definition,
	&ai_scripting_teleport_starting_location_if_unsupported_definition,
	&ai_scripting_renew_definition,
	&ai_scripting_try_to_fight_nothing_definition,
	&ai_scripting_try_to_fight_definition,
	&ai_scripting_try_to_fight_player_definition,
	&ai_scripting_command_list_definition,
	&ai_scripting_command_list_by_unit_definition,
	&ai_scripting_command_list_advance_definition,
	&ai_scripting_command_list_advance_by_unit_definition,
	&ai_scripting_command_list_status_definition,
	&ai_scripting_is_attacking_definition,
	&ai_scripting_force_active_definition,
	&ai_scripting_force_active_by_unit_definition,
	&ai_scripting_set_return_state_definition,
	&ai_scripting_set_current_state_definition,
	&ai_scripting_playfight_definition,
	&ai_scripting_status_definition,
	&ai_scripting_reconnect_definition,
	&ai_scripting_vehicle_encounter_definition,
	&ai_scripting_vehicle_enterable_distance_definition,
	&ai_scripting_vehicle_enterable_team_definition,
	&ai_scripting_vehicle_enterable_actor_type_definition,
	&ai_scripting_vehicle_enterable_actors_definition,
	&ai_scripting_vehicle_enterable_disable_definition,
	&ai_scripting_look_at_object_definition,
	&ai_scripting_stop_looking_definition,
	&ai_scripting_automatic_migration_target_definition,
	&ai_scripting_follow_target_disable_definition,
	&ai_scripting_follow_target_players_definition,
	&ai_scripting_follow_target_unit_definition,
	&ai_scripting_follow_target_ai_definition,
	&ai_scripting_follow_distance_definition,
	&ai_scripting_conversation_definition,
	&ai_scripting_conversation_stop_definition,
	&ai_scripting_conversation_advance_definition,
	&ai_scripting_conversation_line_definition,
	&ai_scripting_conversation_status_definition,
	&ai_scripting_link_activation_definition,
	&ai_scripting_berserk_definition,
	&ai_scripting_set_team_definition,
	&ai_scripting_allow_charge_definition,
	&ai_scripting_allow_dormant_definition,
	&ai_scripting_allegiance_broken_definition,
	&director_script_camera_definition,
	&scripted_camera_set_absolute_definition,
	&scripted_camera_set_definition,
	&scripted_camera_set_animation_definition,
	&scripted_camera_set_first_person_definition,
	&scripted_camera_set_dead_definition,
	&scripted_camera_time_definition,
	&director_load_camera_definition,
	&director_save_camera_definition,
	&game_time_set_speed_definition,
	&game_time_get_definition,
	&game_set_game_variant_from_name_definition,
	&game_difficulty_level_get_ignore_easy_definition,
	&game_difficulty_level_get_definition,
	&main_reset_map_definition,
	&main_set_map_name_definition,
	&main_set_multiplayer_map_name_definition,
	&main_set_difficulty_definition,
	&main_crash_definition,
	&scenario_switch_structure_bsp_definition,
	&global_structure_bsp_index_get_definition,
	&main_print_version_definition,
	&main_set_game_connection_to_film_playback_definition,
	&texture_cache_flush_definition,
	&sound_cache_flush_definition,
	&debug_dump_memory_definition,
	&debug_dump_memory_by_file_definition,
	&debug_dump_memory_for_file_definition,
	&tag_groups_dump_memory_definition,
	&profile_initialize_definition,
	&profile_dump_to_file_definition,
	&profile_sections_activate_definition,
	&profile_sections_deactivate_definition,
	&profile_graph_toggle_definition,
	&debug_pvs_definition,
	&radiosity_hack_start_definition,
	&radiosity_hack_save_definition,
	&radiosity_hack_find_point_definition,
	&ai_globals_ai_active_definition,
	&ai_globals_dialogue_triggers_enabled_definition,
	&ai_globals_grenades_enabled_definition,
	&ai_profile_change_render_spray_definition,
	&ai_debug_sound_point_set_definition,
	&ai_debug_vocalize_definition,
	&ai_debug_teleport_to_definition,
	&ai_debug_speak_definition,
	&ai_debug_speak_list_definition,
	&player_effect_screen_fade_in_definition,
	&player_effect_screen_fade_out_definition,
	&cinematic_start_definition,
	&cinematic_stop_definition,
	&cinematic_skip_start_definition,
	&cinematic_skip_stop_definition,
	&cinematic_show_letterbox_definition,
	&cinematic_set_title_definition,
	&cinematic_set_title_delayed_definition,
	&cinematic_suppress_bsp_object_creation_definition,
	&attract_mode_start_definition,
	&main_won_map_definition,
	&main_lost_map_definition,
	&game_safe_to_save_definition,
	&game_all_quiet_definition,
	&game_safe_to_speak_definition,
	&game_is_cooperative_definition,
	&main_save_map_safe_definition,
	&main_save_cancel_definition,
	&main_save_map_no_timeout_definition,
	&main_save_map_nonsafe_definition,
	&main_saving_map_definition,
	&main_revert_map_definition,
	&game_state_reverted_definition,
	&main_save_core_definition,
	&main_save_core_name_definition,
	&main_load_core_definition,
	&main_load_core_at_startup_definition,
	&main_load_core_name_definition,
	&main_load_core_name_at_startup_definition,
	&main_skip_definition,
	&scripted_sound_new_definition,
	&scripted_sound_time_definition,
	&scripted_sound_stop_definition,
	&scripted_foley_predict_definition,
	&scripted_looping_sound_start_definition,
	&scripted_looping_sound_stop_definition,
	&scripted_looping_sound_set_scale_definition,
	&scripted_looping_sound_set_alternate_definition,
	&debug_sound_classes_enable_definition,
	&debug_sound_classes_set_distances_definition,
	&debug_sound_classes_set_wet_definition,
	&sound_enable_definition,
	&sound_class_set_gain_definition,
	&vehicle_hover_definition,
	&players_unzoom_all_definition,
	&player_input_enable_definition,
	&scripted_player_control_set_camera_control_definition,
	&player_control_action_test_reset_definition,
	&player_control_action_test_jump_definition,
	&player_control_action_test_primary_trigger_definition,
	&player_control_action_test_grenade_trigger_definition,
	&player_control_action_test_zoom_definition,
	&player_control_action_test_action_definition,
	&player_control_action_test_accept_definition,
	&player_control_action_test_back_definition,
	&player_control_action_test_look_relative_up_definition,
	&player_control_action_test_look_relative_down_definition,
	&player_control_action_test_look_relative_left_definition,
	&player_control_action_test_look_relative_right_definition,
	&player_control_action_test_look_relative_all_directions_definition,
	&player_control_action_test_move_relative_all_directions_definition,
	&player_add_equipment_definition,
	&debug_player_teleport_definition,
	&scripted_show_hud_definition,
	&scripted_show_hud_help_text_definition,
	&scripted_hud_set_flashing_state_definition,
	&scripted_hud_restart_flashing_definition,
	&hud_unit_activate_nav_point_with_flag_definition,
	&hud_unit_activate_nav_point_with_object_definition,
	&hud_activate_team_nav_point_with_flag_definition,
	&hud_activate_team_nav_point_with_object_definition,
	&hud_unit_deactivate_nav_point_with_flag_definition,
	&hud_unit_deactivate_nav_point_with_object_definition,
	&hud_deactivate_team_nav_point_with_flag_definition,
	&hud_deactivate_team_nav_point_with_object_definition,
	&terminal_clear_definition,
	&errors_overflow_suppression_enable_definition,
	&structure_lens_flares_place_definition,
	&scripted_player_effect_set_translation_definition,
	&scripted_player_effect_set_rotation_definition,
	&scripted_player_effect_set_rumble_definition,
	&scripted_player_effect_start_definition,
	&scripted_player_effect_stop_definition,
	&scripted_hud_show_health_definition,
	&scripted_hud_blink_health_definition,
	&scripted_hud_show_shield_definition,
	&scripted_hud_blink_shield_definition,
	&scripted_hud_show_motion_sensor_definition,
	&scripted_hud_blink_motion_sensor_definition,
	&scripted_hud_show_crosshair_definition,
	&scripted_hud_messages_clear_definition,
	&scripted_hud_set_state_message_definition,
	&scripted_hud_set_objective_definition,
	&scripted_hud_set_timer_time_definition,
	&scripted_hud_set_timer_warning_cutoff_definition,
	&scripted_hud_set_timer_position_definition,
	&scripted_hud_show_timer_definition,
	&scripted_hud_pause_timer_definition,
	&scripted_hud_get_timer_ticks_definition,
	&scripted_hud_time_code_show_definition,
	&scripted_hud_time_code_start_definition,
	&scripted_hud_time_code_reset_definition,
	&rasterizer_decals_flush_definition,
	&rasterizer_fps_accumulate_definition,
	&rasterizer_model_ambient_reflection_tint_definition,
	&rasterizer_lights_reset_for_new_map_definition,
	&rasterizer_script_screen_effect_set_value_definition,
	&rasterizer_screen_effect_start_definition,
	&rasterizer_screen_effect_set_convolution_definition,
	&rasterizer_screen_effect_set_filter_definition,
	&rasterizer_screen_effect_set_filter_desaturation_tint_definition,
	&rasterizer_screen_effect_set_video_definition,
	&rasterizer_screen_effect_stop_definition,
	&rasterizer_set_near_clip_distance_definition,
	&enumerate_memory_units_test_definition,
	&saved_game_files_delete_all_custom_profiles_definition,
	&player_ui_fast_setup_network_server_definition,
	&player_ui_activate_all_solo_levels_definition,
	&player0_look_invert_pitch_definition,
	&player0_look_pitch_is_inverted_definition,
	&player0_joystick_set_is_normal_definition,
	&ui_widget_debug_show_path_definition,
	&display_scenario_help_definition,
	&network_game_client_request_immediate_start_definition,
	&xbox_set_machine_name_definition
};

long const hs_function_table_count = NUMBEROF(hs_function_table);

struct hs_enum_definition const hs_enum_table[NUMBER_OF_HS_ENUM_TYPES] =
{
	{ NUMBER_OF_GAME_DIFFICULTY_LEVELS, global_game_difficulty_level_names },
	{ 10, global_game_team_names },
	{ 12, global_ai_default_state_names },
	{ 16, global_actor_type_names },
	{ 5, global_hud_anchor_names }
};

/* ---------- public code */

boolean hs_scenario_merge(
	struct scenario *destination,
	struct scenario const *source)
{
	boolean success = TRUE;
	short source_index;

	for (source_index = 0; source_index < source->hs_source_files.count; source_index++)
	{
		struct hs_source_file *source_file = TAG_BLOCK_GET_ELEMENT(&source->hs_source_files, source_index, struct hs_source_file);
		short index;

		for (index = 0; index < destination->hs_source_files.count; index++)
		{
			if (!stricmp(source_file->name, TAG_BLOCK_GET_ELEMENT(&destination->hs_source_files, index, struct hs_source_file)->name))
			{
				break;
			}
		}

		if (index == destination->hs_source_files.count)
		{
			short new_index = (short)tag_block_add_element(&destination->hs_source_files);

			if (new_index != NONE)
			{
				struct hs_source_file *new_source_file = TAG_BLOCK_GET_ELEMENT(&destination->hs_source_files, new_index, struct hs_source_file);

				csstrcpy(new_source_file->name, source_file->name);
				if (tag_data_resize(&new_source_file->source, source_file->source.size))
				{
					csmemcpy(new_source_file->source.address, source_file->source.address, source_file->source.size);
				}
				else
				{
					success = FALSE;
				}
			}
			else
			{
				success = FALSE;
			}
		}
	}

	tag_block_resize(&destination->hs_scripts, 0);

	return success;
}

static void hs_allocate(
	void)
{
	struct scenario *scenario = global_scenario_index != NONE ? global_scenario_get() : NULL;

	if (!scenario || scenario->hs_syntax_data.size != HS_SYNTAX_DATA_SIZE)
	{
		hs_syntax_data = data_new("script node", MAXIMUM_HS_SYNTAX_NODES_PER_SCENARIO, sizeof(struct hs_syntax_node));
		if (hs_syntax_data)
		{
			data_make_valid(hs_syntax_data);
			if (scenario)
			{
				match_free(THIS_FILE, 336, scenario->hs_syntax_data.address);
				scenario->hs_syntax_data.address = hs_syntax_data;
				scenario->hs_syntax_data.size = HS_SYNTAX_DATA_SIZE;
				tag_data_resize(&scenario->hs_string_constants, HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES);
				tag_block_resize(&scenario->hs_scripts, 0);
			}
			else
			{
				hs_syntax_data_allocated = TRUE;
			}
		}
		else
		{
			error(_error_immediate, "couldn't allocate script syntax data");
		}
	}

	return;
}

void hs_dispose(
	void)
{
	hs_runtime_dispose_from_old_map();
	object_lists_dispose();

	return;
}

void hs_recompile(
	void)
{
	hs_recompile_pending = TRUE;

	return;
}

void hs_update(
	void)
{
	profile_function_enter(hs_update);

	hs_runtime_update();

	profile_function_exit(hs_update);

	return;
}

void hs_node_gc(
	void)
{
	long index;

	for (index = data_next_index(hs_syntax_data, NONE); index != NONE; index = data_next_index(hs_syntax_data, index))
	{
		struct hs_syntax_node *node = DATUM_GET(hs_syntax_data, index, struct hs_syntax_node);

		if (!TEST_FLAG(node->flags, _hs_syntax_node_permanent_bit))
		{
			datum_delete(hs_syntax_data, index);
		}
	}

	return;
}

#ifdef DEBUG

struct hs_function_definition const *hs_function_get(
	short function_index)
{
	match_assert(THIS_FILE, 522, function_index>=0 && function_index<hs_function_table_count);

	return hs_function_table[function_index];
}

#endif

short hs_find_script_by_name(
	char const *name)
{
	if (global_scenario_index != NONE)
	{
		struct scenario *scenario = global_scenario_get();
		short script_index;

		for (script_index = 0; script_index < scenario->hs_scripts.count; script_index++)
		{
			if (!csstrcmp(name, TAG_BLOCK_GET_ELEMENT(&scenario->hs_scripts, script_index, struct hs_script)->name))
			{
				return script_index;
			}
		}
	}

	return NONE;
}

short hs_find_tag_reference_by_index(
	long tag_index)
{
	if (global_scenario_index != NONE)
	{
		struct scenario *scenario = global_scenario_get();
		short reference_index;

		for (reference_index = 0; reference_index < scenario->hs_references.count; reference_index++)
		{
			if (TAG_BLOCK_GET_ELEMENT(&scenario->hs_references, reference_index, struct hs_tag_reference)->reference.index == tag_index)
			{
				return reference_index;
			}
		}
	}

	return NONE;
}

#ifdef DEBUG

struct hs_global_external *hs_global_external_get(
	short global_index)
{
	match_assert(THIS_FILE, 576, global_index>=0 && global_index<hs_external_global_count);

	return hs_external_globals[global_index];
}

#endif

short hs_global_get_type(
	short designator)
{
	if (designator & FLAG(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT))
	{
		return hs_global_external_get(HS_GLOBAL_INDEX(designator))->type;
	}

	return TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_globals, HS_GLOBAL_INDEX(designator), struct hs_global_internal)->type;
}

char const *hs_global_get_name(
	short designator)
{
	if (designator & FLAG(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT))
	{
		return hs_global_external_get(HS_GLOBAL_INDEX(designator))->name;
	}

	return TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_globals, HS_GLOBAL_INDEX(designator), struct hs_global_internal)->name;
}

short hs_find_global_by_name(
	char const *name)
{
	short global_index;

	for (global_index = 0; global_index < hs_external_global_count; global_index++)
	{
		if (!stricmp(name, hs_global_external_get(global_index)->name))
		{
			return global_index | FLAG(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT);
		}
	}

	if (global_scenario_index != NONE)
	{
		struct scenario *scenario = global_scenario_get();

		for (global_index = 0; global_index < scenario->hs_globals.count; global_index++)
		{
			if (!stricmp(name, TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_globals, global_index, struct hs_global_internal)->name))
			{
				return global_index & ~FLAG(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT);
			}
		}
	}

	return NONE;
}

short hs_find_function_by_name(
	char const *name)
{
	short function_index;

	for (function_index = 0; function_index < hs_function_table_count; function_index++)
	{
		if (!stricmp(hs_function_table[function_index]->name, name))
		{
			return function_index;
		}
	}

	return NONE;
}

static int __cdecl alphabetize(
	void const *a,
	void const *b)
{
	return stricmp(*(char const **)a, *(char const **)b);
}

static void hs_tokens_enumerate_add_string(
	char const *string)
{
	match_assert(THIS_FILE, 666, enumeration_results);

	if (enumeration_count < enumeration_maximum_count
		&& !_strnicmp(string, enumeration_substring, csstrlen(enumeration_substring)))
	{
		enumeration_results[enumeration_count++] = string;
	}

	return;
}

static void hs_enumerate_from_string_list(
	char const **strings,
	short first_index,
	short count)
{
	short index;

	for (index = first_index; index < count; index++)
	{
		hs_tokens_enumerate_add_string(strings[index]);
	}

	return;
}

static void hs_enumerate_block_data(
	struct tag_block *block,
	short name_offset,
	long element_size)
{
	short index;

	for (index = 0; index < block->count; index++)
	{
		char const *element = tag_block_get_element_with_size(block, index, element_size);

		hs_tokens_enumerate_add_string(&element[name_offset]);
	}

	return;
}

static void hs_enumerate_scenario_data(
	short block_offset,
	short name_offset,
	long element_size)
{
	if (global_scenario_index != NONE)
	{
		struct tag_block *block = (struct tag_block *)((char *)global_scenario_get() + block_offset);

		hs_enumerate_block_data(block, name_offset, element_size);
	}

	return;
}

static void hs_enumerate_special_form_names(
	void)
{
	hs_tokens_enumerate_add_string("script");
	hs_tokens_enumerate_add_string("global");

	return;
}

static void hs_enumerate_script_type_names(
	void)
{
	hs_enumerate_from_string_list((char const **)hs_script_type_names, 0, NUMBER_OF_HS_SCRIPT_TYPES);

	return;
}

static void hs_enumerate_type_names(
	void)
{
	hs_enumerate_from_string_list((char const **)hs_type_names, FIRST_HS_TYPE, NUMBER_OF_HS_NODE_TYPES);

	return;
}

static void hs_enumerate_function_names(
	void)
{
	short function_index;

	for (function_index = 0; function_index < hs_function_table_count; function_index++)
	{
		hs_tokens_enumerate_add_string(hs_function_get(function_index)->name);
	}

	return;
}

static void hs_enumerate_script_names(
	void)
{
	hs_enumerate_scenario_data(offsetof(struct scenario, hs_scripts), offsetof(struct hs_script, name), sizeof(struct hs_script));

	return;
}

static void hs_enumerate_variable_names(
	void)
{
	short global_index;

	for (global_index = 0; global_index < hs_external_global_count; global_index++)
	{
		hs_tokens_enumerate_add_string(hs_global_external_get(global_index)->name);
	}

	hs_enumerate_scenario_data(offsetof(struct scenario, hs_globals), offsetof(struct hs_global_internal, name), sizeof(struct hs_global_internal));

	return;
}

static void hs_enumerate_ai_names(
	void)
{
	hs_enumerate_scenario_data(offsetof(struct scenario, ai_encounters), 0, 0xb0);

	return;
}

static void hs_enumerate_ai_command_list_names(
	void)
{
	hs_enumerate_scenario_data(offsetof(struct scenario, ai_command_lists), 0, 0x60);

	return;
}

static void hs_enumerate_starting_profile_names(
	void)
{
	hs_enumerate_scenario_data(offsetof(struct scenario, starting_profiles), offsetof(struct scenario_starting_profile, name), sizeof(struct scenario_starting_profile));

	return;
}

static void hs_enumerate_conversation_names(
	void)
{
	hs_enumerate_scenario_data(offsetof(struct scenario, ai_conversations), 0, 0x74);

	return;
}

static void hs_enumerate_object_names(
	void)
{
	hs_enumerate_scenario_data(offsetof(struct scenario, object_names), offsetof(struct scenario_object_name, name), sizeof(struct scenario_object_name));

	return;
}

static void hs_enumerate_trigger_volume_names(
	void)
{
	hs_enumerate_scenario_data(offsetof(struct scenario, trigger_volumes), offsetof(struct scenario_trigger_volume, name), sizeof(struct scenario_trigger_volume));

	return;
}

static void hs_enumerate_cutscene_flag_names(
	void)
{
	hs_enumerate_scenario_data(offsetof(struct scenario, cutscene_flags), offsetof(struct scenario_cutscene_flag, name), sizeof(struct scenario_cutscene_flag));

	return;
}

static void hs_enumerate_cutscene_camera_point_names(
	void)
{
	hs_enumerate_scenario_data(offsetof(struct scenario, cutscene_camera_points), offsetof(struct scenario_cutscene_camera_point, name), sizeof(struct scenario_cutscene_camera_point));

	return;
}

static void hs_enumerate_cutscene_title_names(
	void)
{
	hs_enumerate_scenario_data(offsetof(struct scenario, cutscene_chapter_titles), offsetof(struct scenario_cutscene_title, name), sizeof(struct scenario_cutscene_title));

	return;
}

static void hs_enumerate_cutscene_recording_names(
	void)
{
	hs_enumerate_scenario_data(offsetof(struct scenario, recorded_animations), 0, 0x40);

	return;
}

static void hs_enumerate_navpoints(
	void)
{
	if (interface_get_tag_index(_interface_hud_globals) != NONE)
	{
		char *hud_globals = tag_get(0x68756467 /* 'hudg' */, interface_get_tag_index(_interface_hud_globals));

		hs_enumerate_block_data((struct tag_block *)(hud_globals + 0x160), 0, 0x68);
	}

	return;
}

static void hs_enumerate_hud_messages(
	void)
{
	if (global_scenario_get()->hud_messages.index != NONE)
	{
		char *hud_messages = tag_get(0x686d7420 /* 'hmt ' */, global_scenario_get()->hud_messages.index);

		hs_enumerate_block_data((struct tag_block *)(hud_messages + 0x20), 0, 0x40);
	}

	return;
}

short hs_tokens_enumerate(
	char const *substring,
	long type_flags,
	char const **results,
	short maximum_count)
{
	static void (*hs_token_enumerators[NUMBER_OF_HS_TOKEN_TYPES])(void) =
	{
		hs_enumerate_special_form_names,
		hs_enumerate_script_type_names,
		hs_enumerate_type_names,
		hs_enumerate_function_names,
		hs_enumerate_script_names,
		hs_enumerate_variable_names,
		hs_enumerate_ai_names,
		hs_enumerate_ai_command_list_names,
		hs_enumerate_starting_profile_names,
		hs_enumerate_conversation_names,
		hs_enumerate_object_names,
		hs_enumerate_trigger_volume_names,
		hs_enumerate_cutscene_flag_names,
		hs_enumerate_cutscene_camera_point_names,
		hs_enumerate_cutscene_title_names,
		hs_enumerate_cutscene_recording_names,
		hs_enumerate_navpoints,
		hs_enumerate_hud_messages
	};
	short type_index;

	match_assert(THIS_FILE, 920, !enumeration_results);

	enumeration_count = 0;
	enumeration_maximum_count = maximum_count;
	enumeration_results = results;
	enumeration_substring = substring;
	if (!substring)
	{
		enumeration_substring = "";
	}

	for (type_index = 0; type_index < NUMBER_OF_HS_TOKEN_TYPES; type_index++)
	{
		match_assert(THIS_FILE, 929, hs_token_enumerators[type_index]);

		if (type_flags & FLAG(type_index))
		{
			hs_token_enumerators[type_index]();
		}
	}

	qsort((void *)results, enumeration_count, sizeof(char const *), alphabetize);
	enumeration_results = NULL;

	return enumeration_count;
}

static boolean hs_rebuild_source_file(
	struct file_reference *file)
{
	struct scenario *scenario = global_scenario_get();
	boolean success = FALSE;

	if (file_exists(file))
	{
		short index = (short)tag_block_add_element(&scenario->hs_source_files);

		if (index != NONE)
		{
			struct hs_source_file *source_file = TAG_BLOCK_GET_ELEMENT(&scenario->hs_source_files, index, struct hs_source_file);
			unsigned long size;
			void *buffer = file_read_into_memory(file, &size);

			if (buffer)
			{
				if (tag_data_resize(&source_file->source, size))
				{
					char name[256];

					file_reference_get_name(file, 4, name);
					csstrncpy(source_file->name, name, 31);
					source_file->name[31] = 0;
					csmemcpy(tag_data_get_pointer(&source_file->source, 0, size), buffer, size);

					success = TRUE;
				}
				else
				{
					error(_error_silent, "maximum source file size exceeded.");
				}
			}
			else
			{
				error(_error_silent, "couldn't read source file into memory.");
			}
		}
		else
		{
			error(_error_silent, "maximum source files per scenario exceeded.");
		}
	}

	return success;
}

static int __cdecl alphabetize_file_references(
	void const *a,
	void const *b)
{
	char name_a[256];
	char name_b[256];

	file_reference_get_name(a, 4, name_a);
	file_reference_get_name(b, 4, name_b);

	return stricmp(name_a, name_b);
}

static boolean hs_rebuild_source(
	void)
{
	boolean success = TRUE;
	char directory_name[256];
	struct file_reference global_file;
	struct file_reference directory;
	struct file_reference files[MAXIMUM_HS_SOURCE_FILES_PER_SCENARIO];
	short file_count;
	short file_index;

	tag_block_resize(&global_scenario_get()->hs_source_files, 0);

	sprintf(directory_name, "data\\%s", tag_get_name(global_scenario_index));
	sprintf(strrchr(directory_name, '\\') + 1, "scripts");

	file_reference_create_from_path(&global_file, "data\\global_scripts.hsc", FALSE);
	if (file_exists(&global_file))
	{
		success = hs_rebuild_source_file(&global_file);
	}

	file_reference_create_from_path(&directory, directory_name, TRUE);
	file_count = (short)find_files(0, &directory, MAXIMUM_HS_SOURCE_FILES_PER_SCENARIO, files);
	qsort(files, file_count, sizeof(struct file_reference), alphabetize_file_references);

	for (file_index = 0; file_index < file_count; file_index++)
	{
		char extension[256];

		file_reference_get_name(&files[file_index], 8, extension);
		if (!csstrcmp(extension, "hsc"))
		{
			if (!hs_rebuild_source_file(&files[file_index]))
			{
				success = FALSE;
			}
		}
	}

	return success;
}

static void hs_compile_source_error(
	char const *file_name,
	char const *source,
	char const *error_message,
	char *error_source)
{
	char *newline = NULL;

	if (error_source)
	{
		newline = strchr(error_source, '\n');
		if (newline)
		{
			*newline = 0;
		}
	}

	if (file_name && newline)
	{
		short line = 1;

		for (; newline > source; newline--)
		{
			if (*newline == '\n')
			{
				line++;
			}
		}

		error(_error_silent, "[%s line %d] %s: %s", file_name, line, error_message, error_source);
	}
	else
	{
		error(_error_silent, "%s: %s", error_message, error_source);
	}

	return;
}

static boolean hs_compile_source(
	void)
{
	struct scenario *scenario = global_scenario_get();
	boolean success = TRUE;
	short source_file_index;
	char const *error_message;
	char const *error_source;

	hs_compile_initialize(TRUE);

	for (source_file_index = 0; source_file_index < scenario->hs_source_files.count; source_file_index++)
	{
		struct hs_source_file *source_file = TAG_BLOCK_GET_ELEMENT(&scenario->hs_source_files, source_file_index, struct hs_source_file);

		hs_compile(source_file->source.size,
			tag_data_get_pointer(&source_file->source, 0, source_file->source.size),
			&error_message, &error_source);
		if (error_message)
		{
			char const *source = tag_data_get_pointer(&source_file->source, 0, source_file->source.size);

			hs_compile_source_error(source_file->name, source, error_message, (char *)error_source);
			success = FALSE;
		}
	}

	if (success)
	{
		console_printf(FALSE, "scripts successfully compiled.");
	}

	hs_compile_dispose();

	return success;
}

static void hs_get_function_parameters_string(
	short function_index,
	char *string)
{
	struct hs_function_definition const *function = hs_function_get(function_index);

	sprintf(string, "(%s", function->name);
	if (function->parameters)
	{
		sprintf(string + csstrlen(string), " %s", function->parameters);
	}
	else
	{
		short parameter_index;

		for (parameter_index = 0; parameter_index < function->formal_parameter_count; parameter_index++)
		{
			csstrcat(string, " <");
			csstrcat(string, hs_type_names[function->formal_parameters[parameter_index]]);
			csstrcat(string, ">");
		}
	}
	csstrcat(string, ")");

	return;
}

static void hs_get_function_documentation_string(
	short function_index,
	char *string)
{
	csstrcpy(string, hs_function_get(function_index)->documentation);

	return;
}

boolean hs_evaluate_by_name(
	char const *script_name)
{
	short script_index = hs_find_script_by_name(script_name);

	if (script_index != NONE)
	{
		hs_runtime_evaluate(TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, script_index, struct hs_script)->root_expression_index);

		return TRUE;
	}

	return FALSE;
}

static void hs_recompile_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	hs_recompile();
	hs_return(thread_index, 0);

	return;
}

static void random_range_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(short *)&result = random_range(HS_ARGUMENT(short, 0), HS_ARGUMENT(short, 1));
		hs_return(thread_index, result);
	}

	return;
}

static void real_random_range_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long result = 0;
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		*(real *)&result = real_random_range(HS_ARGUMENT(real, 0), HS_ARGUMENT(real, 1));
		hs_return(thread_index, result);
	}

	return;
}

boolean hs_scenario_postprocess(
	boolean hack)
{
	boolean success = TRUE;
	struct scenario *scenario = global_scenario_get();
	struct data_array *previous_syntax_data = hs_syntax_data;
	char const *error_message;
	char const *error_source;
	boolean recompile;

	hs_allocate();

	recompile = !scenario->hs_scripts.count && scenario->hs_source_files.count > 0;

	hs_syntax_data = scenario->hs_syntax_data.address;
	hs_syntax_data->data = hs_syntax_data + 1;

	if (!recompile && hs_compile_postprocess(&error_message, &error_source))
	{
		if (scenario->hs_string_constants.size < HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES)
		{
			success = tag_data_resize(&scenario->hs_string_constants, scenario->hs_string_constants.size + HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES);
		}
	}
	else
	{
		if (recompile)
		{
			error(_error_immediate, "recompiling scripts after scenarios were merged.");
		}
		else if (!error_message)
		{
			error(_error_immediate, "an unspecified error occurred loading scripts");
		}
		else if (!error_source)
		{
			error(_error_immediate, "%s", error_message);
		}
		else
		{
			error(_error_immediate, "%s: %s", error_source, error_message);
		}

		if (hs_compile_source() && hs_compile_postprocess(&error_message, &error_source))
		{
			success = TRUE;
		}
		else
		{
			data_delete_all(hs_syntax_data);
			if (!tag_block_resize(&scenario->hs_globals, 0)
				|| !tag_block_resize(&scenario->hs_scripts, 0)
				|| !tag_data_resize(&global_scenario_get()->hs_string_constants, HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES))
			{
				error(_error_immediate, "couldn't reset scripts.");
			}
			success = FALSE;
		}
	}

	if (hack)
	{
		hs_syntax_data = previous_syntax_data;
	}

	return success;
}

void hs_initialize_for_new_map(
	void)
{
	struct scenario *scenario = global_scenario_index != NONE ? global_scenario_get() : NULL;

	hs_allocate();

	if (scenario && scenario->hs_syntax_data.size)
	{
		hs_scenario_postprocess(FALSE);
	}

	object_lists_initialize_for_new_map();
	hs_runtime_initialize_for_new_map();

	return;
}

void hs_dispose_from_old_map(
	void)
{
	if (hs_syntax_data)
	{
		hs_node_gc();

		if (hs_syntax_data_allocated)
		{
			data_make_invalid(hs_syntax_data);
			data_dispose(hs_syntax_data);
			hs_syntax_data_allocated = FALSE;
		}

		hs_syntax_data = NULL;
	}

	hs_runtime_dispose_from_old_map();
	object_lists_dispose_from_old_map();

	return;
}

void hs_help(
	char const *function_name)
{
	short function_index = hs_find_function_by_name(function_name);

	if (function_index != NONE)
	{
		char string[2048];

		hs_get_function_parameters_string(function_index, string);
		console_printf(FALSE, string);
		hs_get_function_documentation_string(function_index, string);
		console_printf(FALSE, string);
	}

	return;
}

void hs_doc(
	void)
{
	FILE *file = fopen("hs_doc.txt", "w");
	short function_index;
	char string[2048];

	for (function_index = 0; function_index < hs_function_table_count; function_index++)
	{
		struct hs_function_definition const *function = hs_function_get(function_index);

		hs_get_function_parameters_string(function_index, string);
		fprintf(file, "%s\r\n", string);
		hs_get_function_documentation_string(function_index, string);
		fprintf(file, "%s\r\n\r\n", string);
	}

	fclose(file);

	return;
}

void hs_hack(
	void)
{
	if (hs_rebuild_source())
	{
		hs_compile_source();
		hs_dispose_from_old_map();
		hs_initialize_for_new_map();
	}

	return;
}

static void hs_doc_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	hs_doc();
	hs_return(thread_index, 0);

	return;
}

static void hs_help_evaluate(
	short function_index,
	long thread_index,
	boolean initialize)
{
	long *arguments = hs_macro_function_evaluate(function_index, thread_index, initialize);

	if (arguments)
	{
		hs_help(HS_ARGUMENT(char const *, 0));
		hs_return(thread_index, 0);
	}

	return;
}

void hs_initialize(
	void)
{
	match_vassert(THIS_FILE, 245, hs_type_names[NUMBER_OF_HS_NODE_TYPES - 1], "you can't add an hs type without defining its name.");

	object_lists_initialize();
	hs_runtime_initialize();
	hs_initialize_for_new_map();

	return;
}

boolean hs_compile_and_evaluate(
	char const *expression)
{
	boolean success = FALSE;
	char buffer[HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES];
	char *cursor;

	csstrncpy(buffer, expression, sizeof(buffer));
	buffer[sizeof(buffer) - 1] = 0;
	if (strchr(buffer, ';'))
	{
		buffer[0] = 0;
	}

	for (cursor = buffer; *cursor; cursor++)
	{
		if (!isspace(*cursor))
		{
			short fakery = _hs_fakery_none;
			char faked_expression[HS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES];
			char const *error_message;
			char const *error_source;
			long expression_index;

			hs_compile_initialize(FALSE);

			if (buffer[0] != '(')
			{
				char *space = strchr(buffer, ' ');

				if (space)
				{
					*space = 0;
				}

				if (hs_find_global_by_name(buffer) != NONE)
				{
					if (space)
					{
						fakery = _hs_fakery_set;
					}
				}
				else
				{
					fakery = _hs_fakery_parenthesize;
				}

				if (space)
				{
					*space = ' ';
				}
			}

			switch (fakery)
			{
			case _hs_fakery_none:
				break;
			case _hs_fakery_parenthesize:
				sprintf(faked_expression, "(%s)", buffer);
				expression = faked_expression;
				break;
			case _hs_fakery_set:
				sprintf(faked_expression, "(set %s)", buffer);
				expression = faked_expression;
				break;
			default:
				match_halt(THIS_FILE, 1287);
			}

			expression_index = hs_compile_expression(csstrlen(expression), expression, &error_message, &error_source);
			if (expression_index != NONE)
			{
				success = TRUE;
				hs_runtime_evaluate(expression_index);
			}
			else if (error_message)
			{
				hs_compile_source_error(NULL, NULL, error_message, (char *)error_source);
			}

			hs_compile_dispose();
			break;
		}
	}

	if (hs_recompile_pending)
	{
		hs_hack();
		hs_recompile_pending = FALSE;
	}

	return success;
}
