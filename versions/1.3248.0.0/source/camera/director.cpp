#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/architect_directories.h"
#include "cache/cache_files.h"
#include "camera/camera_scripting.h"
#include "camera/dead_camera.h"
#include "camera/director.h"
#include "camera/editor_flying_camera.h"
#include "camera/first_person_camera.h"
#include "camera/flying_camera.h"
#include "camera/following_camera.h"
#include "camera/observer.h"
#include "camera/orbiting_camera.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "main/console.h"
#include "math/real_math.h"
#include "physics/collision_usage.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/unit_animation.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\camera\\director.cpp"

enum e_director_camera
{
	_camera_following = 0,
	_camera_orbiting,
	_camera_flying,
	_camera_editor,
	_camera_first_person,
	k_number_of_director_cameras
};

enum e_director_variable
{
	_variable_height = 0,
	_variable_roll,
	_variable_forward,
	_variable_right,
	k_number_of_director_variables
};

enum
{
	k_number_of_director_game_camera_modes = 3,
	k_number_of_director_script_camera_record_camera_modes = 4
};

static real const friction = 5.0f;
static real const acceleration_scale = 25.0f;

static short const director_game_camera_modes[k_number_of_director_game_camera_modes] =
{
	_camera_first_person,
	_camera_flying,
	_camera_following
};

static short const director_script_camera_record_camera_modes[k_number_of_director_script_camera_record_camera_modes] =
{
	_camera_first_person,
	_camera_flying,
	_camera_following,
	_camera_orbiting
};

#define k_camera_filename_format "%s_%s.txt"

/* ---------- types */

struct s_director_variable_definition
{
	e_camera_control_flags negative_bit;
	e_camera_control_flags positive_bit;
	e_camera_control_flags reset_bit;
	real scale;
	real initial_value;
	real minimum;
	real maximum;
	bool has_hyper_scale;
};

struct s_director_variable_instance
{
	real value;
	real velocity;
	real delta;
};

/* camera_data starts with the structure of the camera that camera_proc belongs to */
struct s_director
{
	bool initialized;
	short camera_mode_index;
	real camera_change_pause;
	long camera_rotate_msec;
	camera_update_proc camera_proc;
	byte camera_data[k_director_camera_data_size];
	long bored_time;
	bool bored;
	bool inhibited_facing;
	bool inhibited_input;
	short seat_state;
	s_observer_command command;
	bool debug_controls;
	real debug_input_scale;
	s_director_variable_instance debug_variables[k_number_of_director_variables];
};

struct s_director_globals
{
	real dtime;
	e_director_mode game_mode;
	bool initialize_camera;
	s_director directors[k_number_of_users];
};

/* ---------- prototypes */

s_director *director_get(long user_index);
void director_set_flying_camera_direct(real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real field_of_view);
void director_choose_camera_game(long user_index, bool initialize, bool key);
void director_set_camera(long user_index, camera_update_proc camera_proc, bool interpolate);

/* ---------- globals */

bool *director_camera_scripted = NULL;
static s_director_globals persisted_director_globals = { 0 };
static s_director_globals director_globals = { 0 };
static s_flying_camera debug_flying_camera = { 0 };
s_observer_result g_debug_camera_director_observer = { 0 };
bool debug_camera_director = false;
bool g_director_persist_camera = false;
bool director_camera_switch_fast = false;

static char const *director_camera_mode_names[k_number_of_director_cameras] =
{
	"following",
	"orbiting",
	"flying",
	"editor",
	"first person"
};

char const *k_camera_save_filename = "camera";
char const *k_xsync_camera_save_filename = "xsync_camera";

static s_director_variable_definition variables[k_number_of_director_variables] =
{
	{ _camera_control_down_bit, _camera_control_up_bit, (e_camera_control_flags)NONE, 0.15f, 0.0f, k_real_min, k_real_max, true },
	{ _camera_control_roll_left_bit, _camera_control_roll_right_bit, (e_camera_control_flags)NONE, 0.075f, 0.0f, k_real_min, k_real_max, false },
	{ _camera_control_reverse_bit, _camera_control_forward_bit, (e_camera_control_flags)NONE, 0.075f, 0.0f, k_real_min, k_real_max, true },
	{ _camera_control_right_bit, _camera_control_left_bit, (e_camera_control_flags)NONE, 0.075f, 0.0f, k_real_min, k_real_max, true }
};

/* ---------- code */

void director_reset_user_game_camera(long user_index)
{
	match_assert(THIS_FILE, 493, user_index != NONE);

	if (director_globals.game_mode == _director_mode_game)
	{
		s_director *director = director_get(user_index);

		director->seat_state = _not_in_seat;
		director_choose_camera_game(user_index, true, false);
	}
}

void director_debug_camera(bool enable)
{
	if (enable)
	{
		s_director *director = director_get(players_first_active_user());

		flying_camera_new_from_point_and_vector(&debug_flying_camera, &director->command.focus_position, &director->command.forward);

		s_camera_control controls = { 0 };
		s_observer_command debug_command;

		flying_camera_update(&debug_flying_camera, &controls, &debug_command);
		observer_build_result_from_point_and_vectors(&g_debug_camera_director_observer, &debug_command.focus_position, &debug_command.forward, &debug_command.up);
	}

	debug_camera_director = enable;
	g_debug_observer_render = enable;
}

s_observer_result const *director_get_debug_camera_observer(void)
{
	return debug_camera_director ? &g_debug_camera_director_observer : NULL;
}

void director_set_mode(e_director_mode mode)
{
	match_assert(THIS_FILE, 539, mode>=0 && mode<k_director_game_modes_count);

	if (director_globals.game_mode != mode)
	{
		director_globals.game_mode = mode;
		director_globals.initialize_camera = true;
	}
}

void director_synchronize_with_remote_camera(s_observer_result const *remote_camera)
{
	match_assert(THIS_FILE, 791, remote_camera);

	director_set_flying_camera_direct(&remote_camera->position, &remote_camera->forward, &remote_camera->up, remote_camera->horizontal_field_of_view);
}

void director_set_quick_death_camera(long unit_index)
{
	long user_index = user_index_from_unit_index(unit_index);

	if (user_index != NONE)
	{
		s_director *director = director_get(user_index);

		dead_camera_new_fast_switch((s_dead_camera *)director->camera_data, user_index);
		director_set_camera(user_index, dead_camera_update, true);
	}
}

bool director_in_scripted_camera(void)
{
	return *director_camera_scripted;
}

long director_get_deterministic_scripted_camera_cluster_index(void)
{
	return director_in_scripted_camera() ? scripted_camera_get_deterministic_cluster_index() : NONE;
}
