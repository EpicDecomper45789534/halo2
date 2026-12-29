#ifndef __DIRECTOR_H__
#define __DIRECTOR_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

enum
{
	_director_perspective_first_person = 0,
	_director_perspective_third_person,
	_director_perspective_scripted,
	_director_perspective_neutral,
	NUMBER_OF_DIRECTOR_PERSPECTIVES
};

/* ---------- forward declarations */

struct observer_command;

/* ---------- types */

struct camera_control
{
	short local_player_index;
	boolean active;
	real seconds_elapsed;
	real_euler_angles3d facing_delta;
	real_vector3d position_delta;
	real wheel_delta;
};

typedef void (*camera_update_proc)(void *camera, struct camera_control const *controls, struct observer_command *command);

enum
{
	_director_mode_game = 0,
	_director_mode_netgame,
	_director_mode_editor,
	_director_mode_scripted,
	_director_mode_script_camera_record,
	NUMBER_OF_DIRECTOR_GAME_MODES
};

enum
{
	_not_in_seat = 0,
	_entering_seat,
	_seat_idle,
	_exiting_seat
};

enum
{
	DIRECTOR_CAMERA_DATA_SIZE = 64
};

/* ---------- prototypes */

void director_initialize(void);
void director_initialize_for_saved_game(void);
void director_initialize_for_new_map(void);
void director_dispose_from_old_map(void);
void director_dispose(void);
void director_update(real seconds_elapsed);
void director_save_camera(void);
void director_load_camera(void);
short director_get_perspective(short local_player_index);
void director_inhibit_facing(short local_player_index);
void director_inhibit_input(short local_player_index);
boolean director_inhibited_facing(short local_player_index);
boolean director_inhibited_input(short local_player_index);
short director_desired_perspective(long unit_index, short *seat_state);
void director_script_camera(boolean enabled);
void director_set_mode(short mode);
short director_camera_deterministic(long unit_index, real_point3d *position, real_vector3d *forward);

/* ---------- globals */

extern boolean *director_camera_scripted;
extern boolean director_camera_switch_fast;

#endif
