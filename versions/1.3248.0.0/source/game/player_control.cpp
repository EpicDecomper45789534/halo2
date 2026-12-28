#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "game/aim_assist.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/new_hud.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_widget_text_entry.h"
#include "items/weapons.h"
#include "main/main.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/havok_component.h"
#include "saved_games/game_state.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "simulation/simulation.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_animation.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

#undef memset
#undef csmemset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\player_control.cpp"

/* input_blob.player_control_flags */
enum
{
	_player_control_rotate_weapons_bit = 0,
	_player_control_rotate_grenades_bit,
	_player_control_zoom_bit,
	_player_control_zoom_down_bit,
	_player_control_zoom_in_bit,
	_player_control_zoom_out_bit,
	_player_control_accept_bit,
	_player_control_cancel_bit,
	_player_control_lower_weapon_toggle_bit,
	NUMBER_OF_PLAYER_CONTROL_FLAGS
};

enum e_player_control_bit
{
	_player_control_camera_off_bit = 0,
	k_number_of_player_control_bits
};

enum
{
	k_temporary_zoom_ticks = 30
};

/* ---------- macros */

#define input_key_is_down(key_code) (input_key_frames_down(key_code) > 0)
#define DEGREES_TO_RADIANS(degrees) ((degrees) * (_pi / 180.0f))
#define MAXIMUM_PLAYER_PITCH DEGREES_TO_RADIANS(85.5f)
#define MOUSE_YAW_SCALE (_pi / 1000.0f)
#define MOUSE_PITCH_SCALE (_pi / 1000.0f)

/* ---------- types */

typedef c_flags_no_init<e_player_control_action_test_bit, unsigned long, k_number_of_player_control_action_test_bits> c_player_action_test_flags;

struct player_control
{
	long unit_index;
	unsigned long control_flags;
	unsigned long action_flags;
	unsigned __int64 inhibited_button_bit_vector;
	unsigned __int64 reset_button_when_released_bit_vector;
	real_euler_angles2d desired_angles;
	real_vector2d throttle;
	real primary_trigger;
	real secondary_trigger;
	s_unit_weapon_set desired_weapon_set;
	short desired_grenade_index;
	short desired_zoom_level;
	bool use_autolevel;
	char autolevel_ticks;
	real_vector3d last_local_physics_forward;
	long last_local_physics_object_index;
	s_aim_assist_targeting_result aim_assist_targeting;
	bool magnetism_active;
	s_player_action_context action_context;
	real look_yaw_acceleration_time;
	real look_pitch_acceleration_time;
	real pitch_minimum;
	real pitch_maximum;
	bool crouching;
	byte crouch_button_was_down;
	bool tracking_temporary_zoom;
	short saved_zoom_level;
	short tracking_temporary_zoom_ticks;
	bool rotate_weapons_in_progress;
	bool rotate_weapons_suppress;
	unsigned __int64 suppressed_controls;            /* until their button is released, after the unit held two weapons */
	bool weapon_is_lowered;
	bool lower_weapon_button_was_down;
	bool jump_suppress;                              /* until the button that was pressed in a cinematic is released */
};

struct s_player_control_globals
{
	bool initialized;
	c_player_action_test_flags action_test_flags;
	c_player_action_test_flags testing_for_action_flags;
	c_player_action_test_flags inhibit_button_flags;
	c_flags_no_init<e_player_control_bit, unsigned long, k_number_of_player_control_bits> control_flags;
	player_control players[k_number_of_users];
};

static_assert(sizeof(player_control) == 0xB8, "player_control");
static_assert(sizeof(s_player_control_globals) == 0x2F8, "s_player_control_globals");

struct input_blob
{
	real_vector2d throttle;
	real primary_trigger;
	real secondary_trigger;
	real_euler_angles2d facing_delta;
	unsigned __int64 unit_control_flags;
	unsigned long player_control_flags;
	unsigned long player_action_flags;
	long unknown28;
	real lookstick_pitch;
	s_aim_assist_targeting_result aim_assist_targeting;
};

struct s_player_control_game_engine
{
	virtual void slot_00(void);
	virtual void slot_08(void);
	virtual void slot_10(void);
	virtual void slot_18(void);
	virtual void slot_20(void);
	virtual void slot_28(void);
	virtual void slot_30(void);
	virtual void slot_38(void);
	virtual void show_roster(e_controller_index controller_index);
	virtual void slot_48(void);
	virtual void slot_50(void);
	virtual void slot_58(void);
	virtual void slot_60(void);
	virtual void slot_68(void);
	virtual void set_look_invert(e_controller_index controller_index, bool invert);
	virtual void slot_78(void);
	virtual void slot_80(void);
	virtual void slot_88(void);
	virtual void slot_90(void);
	virtual void slot_98(void);
	virtual void slot_a0(void);
	virtual void slot_a8(void);
	virtual void slot_b0(void);
	virtual void slot_b8(void);
	virtual void slot_c0(void);
	virtual void slot_c8(void);
	virtual void slot_d0(void);
	virtual void slot_d8(void);
	virtual void slot_e0(void);
	virtual void slot_e8(void);
	virtual void slot_f0(void);
	virtual void slot_f8(void);
	virtual void slot_100(void);
	virtual void slot_108(void);
	virtual void slot_110(void);
	virtual void slot_118(void);
	virtual void slot_120(void);
	virtual void slot_128(void);
	virtual void slot_130(void);
	virtual void slot_138(void);
	virtual void slot_140(void);
	virtual void slot_148(void);
	virtual void slot_150(void);
	virtual void slot_158(void);
	virtual void slot_160(void);
	virtual void slot_168(void);
	virtual void slot_170(void);
	virtual void slot_178(void);
	virtual void slot_180(void);
	virtual void slot_188(void);
	virtual void slot_190(void);
	virtual void slot_198(void);
	virtual void slot_1a0(void);
	virtual void slot_1a8(void);
	virtual void slot_1b0(void);
	virtual void slot_1b8(void);
	virtual void slot_1c0(void);
	virtual void slot_1c8(void);
	virtual void slot_1d0(void);
	virtual void slot_1d8(void);
	virtual void slot_1e0(void);
	virtual void slot_1e8(void);
	virtual void slot_1f0(void);
	virtual void slot_1f8(void);
	virtual void slot_200(void);
	virtual void slot_208(void);
	virtual void slot_210(void);
	virtual void slot_218(void);
	virtual void slot_220(void);
	virtual void slot_228(void);
	virtual void slot_230(void);
	virtual void slot_238(void);
	virtual void slot_240(void);
	virtual void slot_248(void);
	virtual void slot_250(void);
	virtual void slot_258(void);
	virtual void slot_260(void);
	virtual void slot_268(void);
	virtual void slot_270(void);
	virtual void slot_278(void);
	virtual void slot_280(void);
	virtual void slot_288(void);
	virtual void slot_290(void);
	virtual void slot_298(void);
	virtual void slot_2a0(void);
	virtual void slot_2a8(void);
	virtual void slot_2b0(void);
	virtual void slot_2b8(void);
	virtual void slot_2c0(void);
	virtual void slot_2c8(void);
	virtual void slot_2d0(void);
	virtual void slot_2d8(void);
	virtual void slot_2e0(void);
	virtual void slot_2e8(void);
	virtual void slot_2f0(void);
	virtual void slot_2f8(void);
	virtual void slot_300(void);
	virtual void slot_308(void);
	virtual void slot_310(void);
	virtual void slot_318(void);
	virtual void set_host_weapon_state(e_controller_index controller_index, long state);
};

/* ---------- prototypes */

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);
char const *tag_name_strip_path(char const *path);
extern e_map_id const k_01a_tutorial_map_id;
void *shell_get_game_engine(void);
bool mcc_camera_get_field_of_view(long user_index, real *field_of_view);
real_point3d *object_get_center_of_mass_interpolated(long object_index, real_point3d *center_of_mass);
void player_control_build_action(long player_index, real world_seconds_elapsed, real game_seconds_elapsed, player_action *action, long game_ticks_elapsed);
void player_control_get_controller_input(long input_user_index, e_controller_index input_controller_index, real world_seconds_elapsed, real game_seconds_elapsed, gamepad_state const **out_input_state, input_blob *input);
bool input_host_is_using_gamepad(e_controller_index controller_index);
void hud_nav_points_check_no_navpoints_message(long player_index);
bool player_control_camera_control_is_active(void);
bool player_control_unit_in_seat(long user_index);
player_control *player_control_get(long user_index);
void player_control_modify_desired_angles(long user_index, real delta_yaw, real delta_pitch);
void player_control_action_test_input(game_input_state *input_state, input_blob *input);
real player0_get_looking_pitch(void);
real game_time_get_last_elapsed_ticks(void);
bool player_control_update_vehicle_state(long player_index, e_controller_index controller_index);
/* L"all", L"team", L"propose", L"vote", 0x83646d beside the text entry widget; the name is ours */
wchar_t const **text_entry_get_commands(void);

/* a variable in the game, a literal in the tools, as in text/draw_string.cpp; the name is ours */
static wchar_t const empty_string[] = L"";
#define EMPTY_STRING empty_string

/* ---------- globals */

bool force_player_crouching;
bool force_player_walking;
bool g_skip_cinematic_requested;

static s_player_control_globals *player_control_globals;

static profile_section player_control_update_section = { "player_control_update", NONE, true };

static real const k_looking_pitch_threshold = 15.0f * k_degrees_to_radians;
static long g_skip_cinematic_held[k_number_of_users];

/* ---------- code */

player_control *player_control_get(long user_index)
{
	match_assert(THIS_FILE, 245, user_index>=0 && user_index<k_number_of_users);

	return &player_control_globals->players[user_index];
}

void player_control_initialize(void)
{
	player_control_globals = (s_player_control_globals *)game_state_malloc("player control globals", NULL, sizeof(s_player_control_globals));

	match_malloc_assert(THIS_FILE, 268, player_control_globals);

	player_control_globals->initialized = false;
}

void player_control_initialize_for_new_map(void)
{
	player_control_globals->testing_for_action_flags.clear();
	player_control_globals->action_test_flags.clear();
	player_control_globals->inhibit_button_flags.clear();
	player_control_globals->control_flags.clear();

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (user_index != NONE)
		{
			player_control *player_control = player_control_get(user_index);

			if (player_control_globals->initialized && player_control->unit_index == NONE)
			{
				continue;
			}

			memset(player_control, 0, sizeof(*player_control));
			player_control->unit_index = NONE;
			player_control->desired_weapon_set.set_identifier = NONE;
			player_control->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
			player_control->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
			player_control->desired_grenade_index = NONE;
			player_control->desired_zoom_level = NONE;
			player_control->crouch_button_was_down = 0;
			player_control->tracking_temporary_zoom = false;
			player_control->crouching = false;
			player_control->use_autolevel = false;
			player_control->pitch_maximum = MAXIMUM_PLAYER_PITCH;
			player_control->pitch_minimum = -MAXIMUM_PLAYER_PITCH;
			player_control->inhibited_button_bit_vector = 0;
			player_control->reset_button_when_released_bit_vector = 0;
			aim_assist_targeting_clear(&player_control->aim_assist_targeting);
			player_action_context_clear(&player_control->action_context);
		}
	}

	player_control_globals->initialized = true;
}

bool player_control_camera_control_is_active(void)
{
	bool enabled = true;

	enabled = enabled && !player_control_globals->control_flags.test(_player_control_camera_off_bit);
	enabled = enabled && !game_time_get_paused();

	if (game_is_campaign() && !game_is_cooperative()
		&& game_options_get()->map_id == k_01a_tutorial_map_id
		&& game_time_get() < 60)
	{
		enabled = false;
	}

	return enabled;
}

bool scripted_player_control_set_camera_control(bool enabled)
{
	player_control_globals->control_flags.set(_player_control_camera_off_bit, !enabled);

	return enabled;
}

void player_control_inhibit_buttons(long input_user_index, unsigned __int64 button_flags, bool uninhibit_when_released)
{
	player_control *player_control = player_control_get(input_user_index);

	player_control->inhibited_button_bit_vector |= button_flags;
	if (uninhibit_when_released)
	{
		player_control->reset_button_when_released_bit_vector |= button_flags;
	}
}

real evaluate_piecewise_linear_function(short count, real *const function, real x)
{
	real result;
	bool negative = x < 0.0f;
	real index = PIN((real)fabs(x) * (count - 1), 0.0f, count - 1.0f);
	short low_index = (short)PIN((short)index, 0, count - 1);
	short high_index = (short)MIN(low_index + 1, count - 1);

	match_assert(THIS_FILE, 368, function && low_index>=0 && low_index<=high_index && high_index<count);

	result = function[low_index] + (index - low_index) * (function[high_index] - function[low_index]);

	return negative ? -result : result;
}

real_euler_angles2d const *player_control_get_facing_angles(long output_user_index)
{
	player_control const *player_control = player_control_get(output_user_index);

	match_assert_valid_real_euler_angles2d(THIS_FILE, 2171, &player_control->desired_angles);

	return &player_control->desired_angles;
}

void player_control_get_aiming_vector(long output_user_index, real_vector3d *aiming_vector)
{
	long player_index = player_index_from_user_index(output_user_index);

	player_build_aiming_vector_from_facing(player_index, player_control_get_facing_angles(output_user_index), aiming_vector);
}

long player_control_get_aiming_unit_index(long output_user_index)
{
	player_control const *player_control = player_control_get(output_user_index);

	return unit_get_aiming_unit_index(player_control->unit_index);
}

real player_control_get_field_of_view(long output_user_index)
{
	player_control const *player_control = player_control_get(output_user_index);
	real field_of_view = observer_suggested_field_of_view();

	if (player_control->unit_index != NONE)
	{
		unit_datum const *unit = unit_get(player_control->unit_index);
		unit_definition const *unit_definition = unit_definition_get(unit->definition_index);
		match_assert(THIS_FILE, 2210, unit_definition);

		field_of_view = unit_definition->unit.camera_field_of_view;
		mcc_camera_get_field_of_view(0, &field_of_view);
		field_of_view = unit_get_field_of_view(player_control->unit_index, field_of_view, player_control->desired_zoom_level);
	}

	return field_of_view;
}

void player_control_get_unit_camera_info(long output_user_index, s_unit_camera_info *camera_info)
{
	match_assert(THIS_FILE, 2226, camera_info);

	camera_info->unit_camera = NULL;
	camera_info->unit_index = player_control_get(output_user_index)->unit_index;
	camera_info->seat_index = NONE;

	if (camera_info->unit_index != NONE)
	{
		unit_datum const *unit = unit_get(camera_info->unit_index);

		unit_get_camera_position(camera_info->unit_index, &camera_info->unit_origin);

		if (unit->unit.parent_seat_index != NONE)
		{
			unit_datum const *parent_unit = unit_get(unit->object.parent_object_index);
			unit_definition const *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
			match_assert(THIS_FILE, 2245, parent_unit_definition);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2247, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

			camera_info->unit_index = unit->object.parent_object_index;
			camera_info->unit_camera = &seat->camera;
			camera_info->seat_index = unit->unit.parent_seat_index;

			if (seat->flags.test(_unit_seat_third_person_camera_bit) && seat->flags.test(_unit_seat_driver_bit))
			{
				object_get_center_of_mass_interpolated(camera_info->unit_index, &camera_info->unit_origin);
			}
		}
		else
		{
			camera_info->unit_camera = &match_assert_return(THIS_FILE, 2266, unit_definition_get(unit->definition_index))->unit.camera;
		}
	}
}

void player_control_set_unit_index(long user_index, long unit_index)
{
	if (user_index != NONE)
	{
		player_control *player_control = player_control_get(user_index);

		if (player_control_globals->initialized && player_control->unit_index == unit_index)
		{
			return;
		}

		memset(player_control, 0, sizeof(*player_control));
		player_control->unit_index = unit_index;
		player_control->desired_weapon_set.set_identifier = NONE;
		player_control->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
		player_control->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
		player_control->desired_grenade_index = NONE;
		player_control->desired_zoom_level = NONE;
		player_control->pitch_maximum = MAXIMUM_PLAYER_PITCH;
		player_control->pitch_minimum = -MAXIMUM_PLAYER_PITCH;
		player_control->inhibited_button_bit_vector = 0;
		player_control->reset_button_when_released_bit_vector = 0;
		aim_assist_targeting_clear(&player_control->aim_assist_targeting);
		player_action_context_clear(&player_control->action_context);

		if (unit_index != NONE)
		{
			unit_datum const *unit = unit_get(unit_index);

			euler_angles2d_from_vector3d(&player_control->desired_angles, &unit->unit.desired_facing_vector);
			if (player_control->desired_angles.yaw < 0.0f)
			{
				player_control->desired_angles.yaw += 2.0f * _pi;
			}

			player_control->desired_weapon_set = unit->unit.desired_weapon_set;
			player_control->desired_grenade_index = unit->unit.desired_grenade_index;
			player_control->desired_zoom_level = unit->unit.desired_zoom_level;

			match_assert_valid_real_euler_angles2d(THIS_FILE, 2317, &player_control->desired_angles);
		}
	}
}

real player_control_get_target_autoaim_level(long output_user_index)
{
	real secondary = player_control_get(output_user_index)->aim_assist_targeting.secondary_autoaim_level;
	real primary = player_control_get(output_user_index)->aim_assist_targeting.primary_autoaim_level;

	return primary > secondary ? primary : secondary;
}

long player_control_get_target_object_index(long output_user_index)
{
	player_control const *player_control = player_control_get(output_user_index);
	long object_index = NONE;

	if (player_control->aim_assist_targeting.object_index != NONE)
	{
		object_datum const *object = object_try_and_get(player_control->aim_assist_targeting.object_index);

		if (object)
		{
			object_index = player_control->aim_assist_targeting.object_index;
		}
	}

	return object_index;
}

long player_control_get_target_player_index(long output_user_index)
{
	player_control const *player_control = player_control_get(output_user_index);
	long player_index = NONE;

	if (player_control->aim_assist_targeting.target_player_index != NONE)
	{
		player_datum const *player = player_try_and_get(player_control->aim_assist_targeting.target_player_index);

		if (player && player->unit_index != NONE)
		{
			player_index = player_control->aim_assist_targeting.target_player_index;
		}
	}

	return player_index;
}

s_aim_assist_targeting_result const *player_control_get_targeting(long output_user_index)
{
	return &player_control_get(output_user_index)->aim_assist_targeting;
}

s_player_action_context const *player_control_get_action_context(long output_user_index)
{
	return &player_control_get(output_user_index)->action_context;
}

void player_control_set_external_action(long output_user_index, player_action const *action)
{
	player_control *player_control = player_control_get(output_user_index);

	match_assert(THIS_FILE, 2394, game_is_playback());
	match_assert(THIS_FILE, 2395, action);
	match_assert(THIS_FILE, 2396, player_action_valid(action));

	player_control->desired_angles = action->desired_facing_angles;
	player_control->action_flags = action->action_flags;
	player_control->control_flags = (unsigned long)action->control_flags;
	player_control->desired_weapon_set = action->desired_weapon_set;
	player_control->desired_grenade_index = action->desired_grenade_index;
	player_control->desired_zoom_level = action->desired_zoom_level;
	player_control->throttle = action->throttle;
	player_control->primary_trigger = action->primary_trigger;
	player_control->secondary_trigger = action->secondary_trigger;
	player_control->action_context = action->action_context;
	player_control->aim_assist_targeting = action->aim_assist_data;
}

void player_control_set_facing(long input_user_index, real_vector3d const *forward)
{
	player_control *player_control = player_control_get(input_user_index);

	euler_angles2d_from_vector3d(&player_control->desired_angles, forward);

	match_assert_valid_real(THIS_FILE, 2422, player_control->desired_angles.pitch);
	match_assert_valid_real(THIS_FILE, 2423, player_control->desired_angles.yaw);

	if (player_control->desired_angles.yaw < 0.0f)
	{
		player_control->desired_angles.yaw += 2.0f * _pi;
	}
}

void player_control_permanent_impulse(long input_user_index, real_euler_angles2d const *delta)
{
	match_assert(THIS_FILE, 2434, delta);

	player_control_modify_desired_angles(input_user_index, delta->yaw, delta->pitch);
}

void player_control_unzoom_all(void)
{
	for (long input_user_index = 0; input_user_index < k_number_of_users; input_user_index++)
	{
		player_control_unzoom(input_user_index);
	}
}

void player_control_unzoom(long input_user_index)
{
	if (input_user_index != NONE)
	{
		player_control *player_control = player_control_get(input_user_index);

		player_control->desired_zoom_level = NONE;
		player_control->tracking_temporary_zoom = false;
	}
}

short player_control_get_zoom_level(long output_user_index)
{
	short zoom_level = NONE;

	if (output_user_index != NONE)
	{
		player_control const *player_control = player_control_get(output_user_index);

		zoom_level = player_control->desired_zoom_level;
	}

	return zoom_level;
}

void player_control_handle_deleted_object(long deleted_object_index)
{
	for (long input_user_index = 0; input_user_index < k_number_of_users; input_user_index++)
	{
		player_control *player_control = player_control_get(input_user_index);

		if (player_control->aim_assist_targeting.object_index == deleted_object_index)
		{
			aim_assist_targeting_clear(&player_control->aim_assist_targeting);
		}
	}
}

void player_control_action_test_reset(void)
{
	player_control_globals->action_test_flags.clear();
	player_control_globals->testing_for_action_flags.clear();
}

bool player_control_action_test_accept(void)
{
	player_control_globals->testing_for_action_flags.set(_player_control_action_test_accept_bit, true);
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_accept_bit, true);
	return player_control_globals->action_test_flags.test(_player_control_action_test_accept_bit);
}

bool player_control_action_test_cancel(void)
{
	player_control_globals->testing_for_action_flags.set(_player_control_action_test_cancel_bit, true);
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_cancel_bit, true);
	return player_control_globals->action_test_flags.test(_player_control_action_test_cancel_bit);
}

bool player_control_action_test_action(void)
{
	player_control_globals->testing_for_action_flags.set(_player_control_action_test_action_bit, true);
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_action_bit, true);
	return player_control_globals->action_test_flags.test(_player_control_action_test_action_bit);
}

void player_control_action_test_look_up_begin(void)
{
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_look_positive_yaw_bit, true);
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_look_negative_yaw_bit, true);
	player_control_globals->action_test_flags.set(_player_control_action_test_look_up_training_bit, true);
}

void player_control_action_test_look_down_begin(void)
{
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_look_positive_yaw_bit, true);
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_look_negative_yaw_bit, true);
	player_control_globals->action_test_flags.set(_player_control_action_test_look_down_training_bit, true);
}

void player_control_action_test_look_pitch_end(void)
{
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_look_positive_yaw_bit, false);
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_look_negative_yaw_bit, false);
}

bool player_control_action_test_jump(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_jump_bit);
}

bool player_control_action_test_primary_trigger(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_primary_trigger_bit);
}

bool player_control_action_test_melee(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_melee_bit);
}

bool player_control_action_test_grenade_trigger(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_grenade_trigger_bit);
}

bool player_control_action_test_vision_trigger(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_vision_trigger_bit);
}

bool player_control_action_test_zoom(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_zoom_bit);
}

bool player_control_action_test_rotate_weapons(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_rotate_weapons_bit);
}

bool player_control_action_test_rotate_grenades(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_rotate_grenades_bit);
}

bool player_control_action_test_move_relative_all_directions(void)
{
	return player_control_globals->action_test_flags.test_range(_player_control_action_test_move_forward_bit, _player_control_action_test_move_left_bit);
}

bool player_control_action_test_look_relative_all_directions(void)
{
	return player_control_globals->action_test_flags.test_range(_player_control_action_test_look_positive_pitch_bit, _player_control_action_test_look_negative_yaw_bit);
}

bool player_control_action_test_look_relative_left(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_look_positive_yaw_bit);
}

bool player_control_action_test_look_relative_right(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_look_negative_yaw_bit);
}

bool player_control_action_test_look_relative_up(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_look_positive_pitch_bit);
}

bool player_control_action_test_look_relative_down(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_look_negative_pitch_bit);
}

bool player_control_action_test_start(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_start_bit);
}

bool player_control_action_test_back(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_back_bit);
}

bool player_control_action_test_lookstick_forward(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_lookstick_forward_bit);
}

bool player_control_action_test_lookstick_backward(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_lookstick_backward_bit);
}

void player0_controller_set_look_invert(bool invert)
{
	long first_user_index = players_first_active_user();

	if (first_user_index != NONE)
	{
		e_controller_index controller_index = player_get(player_index_from_user_index(first_user_index))->controller_index;

		if (controller_index != NONE)
		{
			s_player_profile profile;
			long profile_index;

			user_interface_controller_get_player_profile(controller_index, &profile, &profile_index);
			profile.controller_settings.flags.set(_controller_settings_flag_invert_look, invert);
			profile.controller_settings.flags.set(_controller_settings_flag_mouse_invert_look, invert);
			user_interface_controller_update_player_profile(controller_index, &profile, profile_index);

			if (shell_get_game_engine())
			{
				static_cast<s_player_control_game_engine *>(shell_get_game_engine())->set_look_invert(controller_index, invert);
			}

			main_user_interface_save_files();
		}
	}
}

bool player0_controller_get_look_invert(void)
{
	bool inverted = false;
	long first_user_index = players_first_active_user();

	if (first_user_index != NONE)
	{
		e_controller_index controller_index = player_get(player_index_from_user_index(first_user_index))->controller_index;

		if (controller_index != NONE)
		{
			gamepad_input_preferences preferences;

			input_abstraction_get_controller_preferences(controller_index, &preferences);
			inverted = preferences.active_input == _input_type_mouse_and_keyboard ? preferences.mouse_invert_look : preferences.invert_look;
		}
	}

	return inverted;
}

bool player_control_update_vehicle_state(long player_index, e_controller_index controller_index)
{
	player_datum *player = player_get(player_index);

	if (player->unit_index == NONE)
	{
		return false;
	}

	unit_datum const *unit = unit_get(player->unit_index);
	if (unit->unit.parent_seat_index == NONE)
	{
		return false;
	}

	if (object_header_get(unit->object.parent_object_index)->type != _object_type_vehicle)
	{
		return false;
	}

	object_datum const *parent_object = (object_datum const *)object_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);
	vehicle_definition const *vehicle_definition = vehicle_definition_get(parent_object->definition_index);
	long seat_index = unit->unit.parent_seat_index;
	match_assert(THIS_FILE, 3090, vehicle_definition);
	unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, seat_index, unit_seat);

	long state;
	if (seat->flags.test(_unit_seat_driver_bit))
	{
		switch (vehicle_definition->vehicle.type)
		{
		case _vehicle_type_human_tank:
			state = 9;
			break;
		case _vehicle_type_human_jeep:
			state = 8;
			break;
		case _vehicle_type_alien_scout:
		{
			char const *tag_name = tag_name_strip_path(tag_get_name(parent_object->definition_index));
			if (strcmp_debug(tag_name, "ghost") == 0)
			{
				state = 19;
			}
			else if (strcmp_debug(tag_name, "spectre") == 0)
			{
				state = 20;
			}
			else
			{
				state = 21;
			}
			break;
		}
		case _vehicle_type_alien_fighter:
			state = 22;
			break;
		case _vehicle_type_turret:
			state = 5;
			break;
		default:
			return false;
		}
	}
	else if (seat->flags.test(_unit_seat_gunner_bit))
	{
		if (seat->flags.test(_unit_seat_slave_first_person_camera_bit))
		{
			state = 5;
		}
		else
		{
			state = 23;
		}
	}
	else if (seat->flags.test(_unit_seat_allows_weapons_bit))
	{
		state = 6;
	}
	else
	{
		return false;
	}

	s_player_control_game_engine *engine = static_cast<s_player_control_game_engine *>(shell_get_game_engine());
	if (engine)
	{
		engine->set_host_weapon_state(controller_index, state);
	}

	return true;
}

void player_control_update_host_weapon_state(void)
{
	s_player_control_game_engine *engine = static_cast<s_player_control_game_engine *>(shell_get_game_engine());
	if (!engine)
	{
		return;
	}

	long first_user_index = players_first_active_user();
	if (first_user_index == NONE)
	{
		return;
	}

	long player_index = player_index_from_user_index(first_user_index);
	player_datum *player = player_get(player_index);
	e_controller_index controller_index = player->controller_index;

	if (!player_input_enabled())
	{
		engine->set_host_weapon_state(controller_index, 0);
	}
	else if (!player_control_update_vehicle_state(player_index, controller_index))
	{
		if (player->unit_index != NONE)
		{
			unit_datum const *unit = unit_get(player->unit_index);
			long state;
			if (unit_inventory_get_weapon(player->unit_index, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]) != NONE
				&& unit_inventory_get_weapon(player->unit_index, unit_get(player->unit_index)->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary]) != NONE)
			{
				state = 2;
			}
			else
			{
				state = 1;
			}

			engine->set_host_weapon_state(controller_index, state);
		}
	}
}

void player0_reset_text_chat_destination(void)
{
	player_datum *player = player_get(player_index_from_user_index(0));

	if (player && player->text_chat_destination == 2)
	{
		player->text_chat_destination = 0;
	}
}

bool player_control_unit_in_seat(long user_index)
{
	unit_datum const *unit = unit_try_and_get(player_control_get(user_index)->unit_index);

	if (!unit)
	{
		return false;
	}

	return unit->unit.parent_seat_index != NONE;
}

void player_control_check_scoreboard_button(e_controller_index controller_index, bool *pressed)
{
	game_input_state input_state;

	input_abstraction_get_input_state(controller_index, &input_state);
	if (input_state.button_frames[_button_show_scoreboard] == 1)
	{
		*pressed = true;
	}
}

void player_control_check_player_buttons(long player_index, bool *accept_pressed, bool *cancel_pressed, bool *interaction_pressed)
{
	player_datum const *player = player_try_and_get(player_index);

	if (player)
	{
		game_input_state input_state;

		input_abstraction_get_input_state(player->controller_index, &input_state);
		if (input_state.button_frames[_button_cancel] == 1)
		{
			*cancel_pressed = true;
		}

		if (input_state.button_frames[_button_accept] == 1)
		{
			*accept_pressed = true;
		}

		if (input_state.button_frames[_button_touch_device] == 1)
		{
			*interaction_pressed = true;
		}

		if (player_control_get(player->user_index)->action_context.interaction.type != _player_interaction_none)
		{
			*interaction_pressed = false;
		}
	}
}

void player_control_check_controller_buttons(e_controller_index controller_index, bool *accept_pressed, bool *cancel_pressed, bool *back_pressed, bool *interaction_pressed)
{
	game_input_state input_state;

	input_abstraction_get_input_state(controller_index, &input_state);
	if (input_state.button_frames[_button_cancel] == 1)
	{
		*cancel_pressed = true;
	}

	if (input_state.button_frames[_button_accept] == 1)
	{
		*accept_pressed = true;
	}

	if (input_state.button_frames[_button_back] == 1)
	{
		*back_pressed = true;
	}

	if (input_state.button_frames[_button_touch_device] == 1)
	{
		*interaction_pressed = true;
	}
}

bool player0_looking_up(void)
{
	return player0_get_looking_pitch() >= k_looking_pitch_threshold;
}

bool player0_looking_down(void)
{
	return -player0_get_looking_pitch() >= k_looking_pitch_threshold;
}

real player0_get_looking_pitch(void)
{
	real pitch = 0.0f;
	long first_user_index = players_first_active_user();

	if (first_user_index != NONE)
	{
		long unit_index = player_get_unit_index_from_user_index(first_user_index);

		if (unit_index != NONE)
		{
			real_vector3d looking_vector;
			real_euler_angles2d angles;

			unit_get_looking_vector(unit_index, &looking_vector);
			euler_angles2d_from_vector3d(&angles, &looking_vector);
			pitch = angles.pitch;
		}
	}

	return pitch;
}

void player_control_handle_weapon_added(long input_user_index, short weapon_inventory_index)
{
	player_control_suppress_rotate_weapons(input_user_index);
}

void player_control_handle_weapon_put_away(long input_user_index, short weapon_set_index)
{
	player_control_suppress_rotate_weapons(input_user_index);
}

void player_control_suppress_rotate_weapons(long input_user_index)
{
	player_control *player_control = player_control_get(input_user_index);

	if (player_control->rotate_weapons_in_progress)
	{
		player_control->rotate_weapons_suppress = true;
	}

	player_control->desired_weapon_set.set_identifier = NONE;
}

void player_control_dispose(void)
{
}

void player_control_dispose_from_old_map(void)
{
}

void player_control_modify_desired_angles(long user_index, real delta_yaw, real delta_pitch)
{
	player_control *player_control = player_control_get(user_index);
	s_game_globals_player_control *constants = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, s_game_globals_player_control);
	s_unit_camera_info camera_info;
	real pitch_minimum = -MAXIMUM_PLAYER_PITCH;
	real pitch_maximum = MAXIMUM_PLAYER_PITCH;
	real limit_interpolation_rate = 1.0f / 512.0f;

	match_assert_valid_real_euler_angles2d(THIS_FILE, 2491, &player_control->desired_angles);

	player_control_get_unit_camera_info(user_index, &camera_info);
	player_control->desired_angles.yaw += delta_yaw;

	if (camera_info.seat_index != NONE)
	{
		unit_datum const *unit = unit_get(camera_info.unit_index);
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		unit_seat const *seat_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2503, unit_definition)->unit.seats, camera_info.seat_index, unit_seat);

		if (seat_definition->yaw_minimum != 0.0f || seat_definition->yaw_maximum != 0.0f)
		{
			s_unit_animation const *unit_animation = (s_unit_animation const *)object_header_block_get(camera_info.unit_index, &unit->unit.animation_storage);

			if (unit_animation && seat_definition->flags.test(_unit_seat_gunner_bit))
			{
				/* the seat turns with the vehicle: what the gunner can reach is known in its space */
				real_matrix4x3 unit_matrix;
				real_vector3d aiming_vector;
				real_vector3d desired_vector;
				real_vector3d local_aiming_vector;
				real_vector3d local_desired_vector;
				real_euler_angles2d aiming_angles;
				real_euler_angles2d desired_aiming_angles;

				unit_matrix.scale = 1.0f;
				object_get_orientation(camera_info.unit_index, &unit_matrix.forward, &unit_matrix.up);
				cross_product3d(&unit_matrix.up, &unit_matrix.forward, &unit_matrix.left);
				unit_matrix.position = *global_origin3d;
				aiming_vector = unit->unit.aiming_vector;
				vector3d_from_euler_angles2d(&desired_vector, &player_control->desired_angles);
				matrix4x3_inverse_transform_normal(&unit_matrix, &aiming_vector, &local_aiming_vector);
				matrix4x3_inverse_transform_normal(&unit_matrix, &desired_vector, &local_desired_vector);
				euler_angles2d_from_vector3d(&aiming_angles, &local_aiming_vector);
				euler_angles2d_from_vector3d(&desired_aiming_angles, &local_desired_vector);

				bool clipped = false;

				if (unit_animation->aiming_screen_bounds.x1 - unit_animation->aiming_screen_bounds.x0 - 2.0f * _pi > -_real_epsilon)
				{
					if (desired_aiming_angles.yaw < unit_animation->aiming_screen_bounds.x0)
					{
						desired_aiming_angles.yaw += 2.0f * _pi;
						match_assert(THIS_FILE, 2548, desired_aiming_angles.yaw <= unit_animation->aiming_screen_bounds.x1);
					}
					else if (desired_aiming_angles.yaw > unit_animation->aiming_screen_bounds.x1)
					{
						desired_aiming_angles.yaw -= 2.0f * _pi;
						match_assert(THIS_FILE, 2553, desired_aiming_angles.yaw >= unit_animation->aiming_screen_bounds.x0);
					}
				}
				else
				{
					if (desired_aiming_angles.yaw < unit_animation->aiming_screen_bounds.x0)
					{
						desired_aiming_angles.yaw = unit_animation->aiming_screen_bounds.x0;
						clipped = true;
					}
					else if (desired_aiming_angles.yaw > unit_animation->aiming_screen_bounds.x1)
					{
						desired_aiming_angles.yaw = unit_animation->aiming_screen_bounds.x1;
						clipped = true;
					}
				}

				if (clipped)
				{
					real_vector3d clipped_vector;
					real_vector3d world_vector;
					real_euler_angles2d world_angles;

					vector3d_from_euler_angles2d(&clipped_vector, &desired_aiming_angles);
					matrix4x3_transform_normal(&unit_matrix, &clipped_vector, &world_vector);
					normalize3d(&world_vector);
					euler_angles2d_from_vector3d(&world_angles, &world_vector);
					player_control->desired_angles.yaw = world_angles.yaw;
				}
			}
			else
			{
				real minimum;
				real maximum;
				real minimum_error;
				real maximum_error;
				real range;
				real_euler_angles2d seat_facing;
				object_marker seat_marker;

				object_get_markers_by_string_id(camera_info.unit_index, seat_definition->marker_name, &seat_marker, 1);
				euler_angles2d_from_vector3d(&seat_facing, &seat_marker.matrix.forward);
				minimum = seat_definition->yaw_minimum + seat_facing.yaw;
				maximum = seat_definition->yaw_maximum + seat_facing.yaw;
				range = signed_angular_difference(minimum, maximum);
				maximum_error = signed_angular_difference(player_control->desired_angles.yaw, maximum);
				minimum_error = signed_angular_difference(minimum, player_control->desired_angles.yaw);

				if (range < 0.0f)
				{
					range += 2.0f * _pi;
				}

				if ((maximum_error >= 0.0f && maximum_error < range) || (minimum_error >= 0.0f && minimum_error < range))
				{
				}
				else if ((real)fabs(minimum_error) < (real)fabs(maximum_error))
				{
					player_control->desired_angles.yaw = minimum;
				}
				else
				{
					player_control->desired_angles.yaw = maximum;
				}
			}
		}
	}

	while (player_control->desired_angles.yaw < 0.0f)
	{
		player_control->desired_angles.yaw += 2.0f * _pi;
	}

	while (player_control->desired_angles.yaw > 2.0f * _pi)
	{
		player_control->desired_angles.yaw -= 2.0f * _pi;
	}

	if (camera_info.unit_camera)
	{
		unit_datum const *unit = unit_get(camera_info.unit_index);
		real autolevel = camera_info.unit_camera->pitch_autolevel;

		if (camera_info.unit_camera->pitch_maximum != 0.0f || camera_info.unit_camera->pitch_minimum != 0.0f)
		{
			pitch_minimum = camera_info.unit_camera->pitch_minimum;
			pitch_maximum = camera_info.unit_camera->pitch_maximum;

			if (camera_info.seat_index != NONE && unit->object.up.k > 0.2f)
			{
				real_euler_angles2d facing_angle;
				real_vector3d facing;
				real tilt;

				facing_angle.yaw = player_control->desired_angles.yaw;
				facing_angle.pitch = 0.0f;
				vector3d_from_euler_angles2d(&facing, &facing_angle);
				tilt = _pi / 2.0f - angle_between_vectors3d(&facing, &unit->object.up);
				pitch_minimum -= tilt;
				pitch_maximum -= tilt;
				autolevel -= tilt;
			}

			pitch_minimum = PIN(pitch_minimum, -MAXIMUM_PLAYER_PITCH, MAXIMUM_PLAYER_PITCH);
			pitch_maximum = PIN(pitch_maximum, -MAXIMUM_PLAYER_PITCH, MAXIMUM_PLAYER_PITCH);
		}

		long player_index = player_index_from_user_index(user_index);
		e_controller_index controller_index = (e_controller_index)NONE;

		if (player_index != NONE)
		{
			controller_index = player_get(player_index)->controller_index;
		}

		if (!input_host_is_using_gamepad(controller_index))
		{
			autolevel = 0.0f;
		}

		if (autolevel != 0.0f || player_control->use_autolevel)
		{
			real const one_over_quarter_circle = 2.0f / _pi;
			real pitch_error = (real)fabs(player_control->desired_angles.pitch - autolevel) * one_over_quarter_circle;
			real velocity_per_tick = game_tick_length() * magnitude3d(&unit->object.translational_velocity);
			real velocity = game_time_get_last_elapsed_ticks() * velocity_per_tick;

			match_assert_valid_real(THIS_FILE, 2676, player_control->desired_angles.pitch);

			if (autolevel != 0.0f)
			{
				real const autolevel_factor = 0.08f;

				interpolate_scalar(&player_control->desired_angles.pitch, autolevel, pitch_error * autolevel_factor * velocity);
			}
			else
			{
				interpolate_scalar(&player_control->desired_angles.pitch, autolevel, pitch_error * constants->look_autolevel_scale * velocity);
			}

			match_assert_valid_real(THIS_FILE, 2687, player_control->desired_angles.pitch);
		}
	}

	interpolate_scalar(&player_control->pitch_minimum, pitch_minimum, 2.0f * _pi * limit_interpolation_rate);
	interpolate_scalar(&player_control->pitch_maximum, pitch_maximum, 2.0f * _pi * limit_interpolation_rate);
	player_control->desired_angles.pitch += delta_pitch;
	player_control->desired_angles.pitch = PIN(player_control->desired_angles.pitch, player_control->pitch_minimum, player_control->pitch_maximum);

	match_assert_valid_real_euler_angles2d(THIS_FILE, 2697, &player_control->desired_angles);
}

void player_control_action_test_input(game_input_state *input_state, input_blob *input)
{
	if (TEST_BIT(input->player_action_flags, _player_action_primary_initiate_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_action_bit, true);
	}

	if (TEST_BIT_64(input->unit_control_flags, _unit_control_jump_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_jump_bit, true);
	}

	if (TEST_BIT_64(input->unit_control_flags, _unit_control_throw_grenade_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_grenade_trigger_bit, true);
	}

	if (TEST_BIT_64(input->unit_control_flags, _unit_control_vision_mode_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_vision_trigger_bit, true);
	}

	if (TEST_BIT_64(input->unit_control_flags, _unit_control_melee_attack_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_melee_bit, true);
	}

	if (TEST_BIT(input->player_control_flags, _player_control_accept_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_accept_bit, true);
	}

	if (TEST_BIT(input->player_control_flags, _player_control_cancel_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_cancel_bit, true);
	}

	if (TEST_BIT(input->player_control_flags, _player_control_zoom_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_zoom_bit, true);
	}

	if (TEST_BIT(input->player_control_flags, _player_control_zoom_in_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_zoom_bit, true);
	}

	if (TEST_BIT(input->player_control_flags, _player_control_rotate_weapons_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_rotate_weapons_bit, true);
	}

	if (TEST_BIT(input->player_control_flags, _player_control_rotate_grenades_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_rotate_grenades_bit, true);
	}

	if (input->primary_trigger > 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_primary_trigger_bit, true);
	}

	if (input_state->button_frames[_button_start] > 0)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_start_bit, true);
	}

	if (input_state->button_frames[_button_back] > 0)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_back_bit, true);
	}

	if (input->facing_delta.pitch > 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_look_positive_pitch_bit, true);
	}
	else if (input->facing_delta.pitch < 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_look_negative_pitch_bit, true);
	}

	if (input->facing_delta.yaw > 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_look_positive_yaw_bit, true);
	}
	else if (input->facing_delta.yaw < 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_look_negative_yaw_bit, true);
	}

	if (input->throttle.i > 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_move_forward_bit, true);
	}
	else if (input->throttle.i < 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_move_backward_bit, true);
	}

	if (input->throttle.j > 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_move_right_bit, true);
	}
	else if (input->throttle.j < 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_move_left_bit, true);
	}

	if (input->lookstick_pitch > 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_lookstick_forward_bit, true);
	}
	else if (input->lookstick_pitch < 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_lookstick_backward_bit, true);
	}

	if (player_control_globals->testing_for_action_flags.test(_player_control_action_test_action_bit))
	{
		SET_BIT(input->player_action_flags, _player_action_primary_initiate_bit, false);
		SET_BIT(input->player_action_flags, _player_action_primary_held_bit, false);
		SET_BIT(input->player_action_flags, _player_action_primary_release_bit, true);
	}
	else if (player_control_globals->inhibit_button_flags.test(_player_control_action_test_action_bit))
	{
		player_control_globals->inhibit_button_flags.set(_player_control_action_test_action_bit, TEST_BIT(input->player_action_flags, _player_action_primary_initiate_bit));
		SET_BIT(input->player_action_flags, _player_action_primary_initiate_bit, false);
		SET_BIT(input->player_action_flags, _player_action_primary_held_bit, false);
		SET_BIT(input->player_action_flags, _player_action_primary_release_bit, true);
	}

	if (player_control_globals->testing_for_action_flags.test(_player_control_action_test_accept_bit))
	{
		SET_BIT(input->player_control_flags, _player_control_accept_bit, false);
	}
	else if (player_control_globals->inhibit_button_flags.test(_player_control_action_test_accept_bit))
	{
		player_control_globals->inhibit_button_flags.set(_player_control_action_test_accept_bit, TEST_BIT(input->player_control_flags, _player_control_accept_bit));
		SET_BIT(input->player_control_flags, _player_control_accept_bit, false);
	}

	if (player_control_globals->testing_for_action_flags.test(_player_control_action_test_cancel_bit))
	{
		SET_BIT(input->player_control_flags, _player_control_cancel_bit, false);
	}
	else if (player_control_globals->inhibit_button_flags.test(_player_control_action_test_cancel_bit))
	{
		player_control_globals->inhibit_button_flags.set(_player_control_action_test_cancel_bit, TEST_BIT(input->player_control_flags, _player_control_cancel_bit));
		SET_BIT(input->player_control_flags, _player_control_cancel_bit, false);
	}

	if (player_control_globals->action_test_flags.test(_player_control_action_test_look_up_training_bit))
	{
		input->facing_delta.pitch = (real)fabs(input->facing_delta.pitch);
	}
	else if (player_control_globals->action_test_flags.test(_player_control_action_test_look_down_training_bit))
	{
		input->facing_delta.pitch = -(real)fabs(input->facing_delta.pitch);
	}

	if (player_control_globals->inhibit_button_flags.test(_player_control_action_test_look_positive_yaw_bit))
	{
		input->facing_delta.yaw = MIN(input->facing_delta.yaw, 0.0f);
	}

	if (player_control_globals->inhibit_button_flags.test(_player_control_action_test_look_negative_yaw_bit))
	{
		input->facing_delta.yaw = MAX(input->facing_delta.yaw, 0.0f);
	}

	if (player_control_globals->inhibit_button_flags.test(_player_control_action_test_look_positive_pitch_bit))
	{
		input->facing_delta.pitch = MIN(input->facing_delta.pitch, 0.0f);
	}

	if (player_control_globals->inhibit_button_flags.test(_player_control_action_test_look_negative_pitch_bit))
	{
		input->facing_delta.pitch = MAX(input->facing_delta.pitch, 0.0f);
	}
}
