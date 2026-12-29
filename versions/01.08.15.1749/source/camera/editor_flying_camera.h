#ifndef __EDITOR_FLYING_CAMERA_H__
#define __EDITOR_FLYING_CAMERA_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- forward declarations */

struct camera_control;
struct flying_camera;
struct observer_command;

/* ---------- types */

enum
{
	_editor_camera_flying = 0,
	_editor_camera_orbiting,
	NUMBER_OF_EDITOR_CAMERA_MODES
};

struct editor_camera_focus_definition
{
	real_point3d position;
	real_euler_angles2d angles;
};

/* what the editor renders with */
struct editor_custom_render_data
{
	long unknown_00[4];
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;
};

/* ---------- globals */

extern struct editor_custom_render_data *editor_custom_render;

/* ---------- prototypes */

void editor_camera_new(struct flying_camera *camera, short local_player_index);
void editor_camera_get_focus(real_point3d *position, real_euler_angles2d *angles);
void editor_camera_set_focus(real_point3d const *position, real_euler_angles2d const *angles);
void editor_camera_set_position(real_point3d const *point, real_euler_angles2d const *angles);
void editor_camera_bump_speed(void);
long editor_camera_get_speed(void);
boolean editor_camera_use_roll(boolean new_use_roll);
long editor_camera_get_unit_focus(void);
void editor_camera_set_mode(short mode);
short editor_camera_get_mode(void);
boolean editor_camera_get_scripted(void);
real editor_camera_get_field_of_view(void);
void editor_camera_move_to_point(real_point3d const *point);
void editor_camera_set_position_and_roll(real_point3d const *point, real_euler_angles3d const *angles);
void editor_camera_set_unit_focus(long unit_index);
void editor_camera_update(void *camera_data, struct camera_control const *controls, struct observer_command *result);
void editor_camera_set_scripted(boolean scripted);

#endif
