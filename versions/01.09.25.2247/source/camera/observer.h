#ifndef __OBSERVER_H__
#define __OBSERVER_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "scenario/scenario.h"

/* ---------- constants */

enum
{
	_observer_command_valid_bit = 0,
	_observer_command_force_under_media_bit,
	_observer_command_force_above_media_bit,
	_observer_command_force_time_bit,
	_observer_command_ignore_obstructions_bit,
	_observer_command_freeze_camera_bit,
	NUMBER_OF_OBSERVER_COMMAND_FLAGS
};

enum
{
	_observer_time_valid_bit = 0,
	_observer_time_force_bit,
	NUMBER_OF_OBSERVER_TIME_FLAGS
};

enum
{
	_observer_focus_position = 0,
	_observer_focus_offset,
	_observer_focus_distance,
	_observer_field_of_view,
	_observer_orientation,
	NUMBER_OF_OBSERVER_PARAMETERS,

	NUMBER_OF_OBSERVER_POSITIONS = 14,
	NUMBER_OF_OBSERVER_VELOCITIES = 11
};

/* ---------- macros */

#define MAXIMUM_WORLD_COORDINATE 5000.0f
#define MAXIMUM_OBSERVER_TIMER 3600.0f

#define valid_world_real(n) (valid_real(n) && (n) >= -MAXIMUM_WORLD_COORDINATE && (n) <= MAXIMUM_WORLD_COORDINATE)
#define valid_world_real_point3d(point) (valid_world_real((point)->x) && valid_world_real((point)->y) && valid_world_real((point)->z))
#define valid_focus_distance(distance) (valid_real(distance) && (distance) >= 0.0f && (distance) <= MAXIMUM_WORLD_COORDINATE)
#define valid_field_of_view(field_of_view) (valid_real(field_of_view) && (field_of_view) >= 0.001f && (field_of_view) <= 0.5f * _pi)
#define valid_timer(time) (valid_real(time) && (time) >= 0.0f && (time) <= MAXIMUM_OBSERVER_TIMER)

#define valid_observer_command(command) \
	((command) && (!TEST_FLAG((command)->flags, _observer_command_valid_bit) || \
	(valid_real_vector3d_axes2(&(command)->forward, &(command)->up) && \
	valid_world_real_point3d(&(command)->focus_position) && \
	valid_world_real_point3d((real_point3d *)&(command)->focus_offset) && \
	valid_real_vector3d(&(command)->focus_velocity) && \
	valid_focus_distance((command)->focus_distance) && \
	valid_field_of_view((command)->field_of_view) && \
	valid_timer((command)->timer))))

#define match_assert_valid_observer_command(file, line, command) \
	match_vassert(file, line, valid_observer_command(command), csprintf(temporary, \
		"Invalid camera command.\nF: (%f, %f, %f) U: (%f, %f, %f)\nP: (%f, %f, %f) O: (%f, %f, %f)\nD: %f V: (%f, %f, %f), FOV: %f, T: %f, FL: %ld", \
		(command)->forward.i, (command)->forward.j, (command)->forward.k, \
		(command)->up.i, (command)->up.j, (command)->up.k, \
		(command)->focus_position.x, (command)->focus_position.y, (command)->focus_position.z, \
		(command)->focus_offset.i, (command)->focus_offset.j, (command)->focus_offset.k, \
		(command)->focus_distance, \
		(command)->focus_velocity.i, (command)->focus_velocity.j, (command)->focus_velocity.k, \
		(command)->field_of_view, \
		(command)->timer, \
		(command)->flags))

/* ---------- types */

struct observer_command
{
	long flags;
	union
	{
		struct
		{
			real_point3d focus_position;
			real_vector3d focus_offset;
			real focus_distance;
			real field_of_view;
			real_vector3d forward;
			real_vector3d up;
		};
		real parameters[NUMBER_OF_OBSERVER_POSITIONS];
	};
	real_vector3d focus_velocity;
	real timer;
	union
	{
		struct
		{
			byte position_flags;
			byte focus_offset_flags;
			byte distance_flags;
			byte field_of_view_flags;
			byte orientation_flags;
		};
		byte parameter_flags[NUMBER_OF_OBSERVER_PARAMETERS];
	};
	union
	{
		struct
		{
			real position_timer;
			real focus_offset_timer;
			real distance_timer;
			real field_of_view_timer;
			real orientation_timer;
		};
		real parameter_timers[NUMBER_OF_OBSERVER_PARAMETERS];
	};
};

struct observer_result
{
	real_point3d position;
	struct location location;
	real_vector3d velocity;
	real_vector3d forward;
	real_vector3d up;
	real field_of_view;
};

/* ---------- prototypes */

void observer_initialize(void);
void observer_dispose(void);
void observer_initialize_for_new_map(void);
void observer_dispose_from_old_map(void);
void observer_update(real seconds_elapsed);
struct observer_result const *observer_get_camera(short local_player_index);
boolean observer_command_has_finished(short local_player_index);
void observer_reconnect_to_structure_bsp(void);
void observer_obsolete_position(short local_player_index);
void observer_up_from_forward(real_vector3d const *forward, real_vector3d *up);
void observer_set_camera(short local_player_index, struct observer_command *command);

#endif
