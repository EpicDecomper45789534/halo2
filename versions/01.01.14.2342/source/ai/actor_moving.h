#ifndef __ACTOR_MOVING_H__
#define __ACTOR_MOVING_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "ai/path.h"

/* ---------- constants */

/* actor_destination_orders.destination_type */
enum
{
	_destination_none = 0,
	_destination_halt,
	_destination_raw_location,
	_destination_firing_position,
	_destination_move_position,
	_destination_prop,
	NUMBER_OF_DESTINATION_TYPES
};

enum
{
	_actor_evade_left = 0,
	_actor_evade_right,
	_actor_evade_forward,
	_actor_evade_back,
	_actor_evade_random_side,
	NUMBER_OF_ACTOR_EVADE_DIRECTIONS
};

/* ---------- types */

struct actor_destination_orders
{
	short destination_type;
	boolean keep_moving;
	boolean pad;
	union
	{
		struct
		{
			real_point3d point;
			long surface_index;
		} raw;
		short firing_position_index;
		short move_position_index;
		struct
		{
			long prop_index;
			real accept_radius;
		} prop;
	};
	long ignore_target_object_index;
};

struct actor_animation_orders
{
	short impulse;
	real_vector2d alignment_vector;
};

struct actor_move_orders
{
	struct actor_destination_orders destination;
	struct actor_animation_orders animation;
	boolean dive_into_cover;
	boolean emerge_from_cover;
	boolean stationary_crouch;
	boolean moving_crouch;
	boolean panicked;
	boolean flaming;
	boolean move_face_exactly;
	short override_movement_type;
	short override_movement_facing;
	boolean override_movement_direction;
	real_vector3d override_movement_direction_vector;
	boolean jump;
	boolean jump_leap;
	boolean jump_targeted;
	real_vector2d jump_alignment_vector;
	real jump_target_horizontal_vel;
	real jump_target_vertical_vel;
};

struct actor_path_control_data
{
	struct actor_destination_orders destination_orders;
	boolean at_destination;
	struct path_destination destination;
	real destination_distance;
	real destination_original_distance;
	boolean refreshed_this_tick;
	struct path_result path;
};

/* ---------- forward declarations */


struct path_collision_result;
struct path_input;
struct path_state;
struct vector_avoidance_data;

/* ---------- prototypes */

void actor_move_keep_moving_past_destination(long param0);
boolean actor_move_animation_busy(long actor_index);
void actor_path_clear(long actor_index);
boolean actor_path_has_path(long actor_index);
boolean actor_path_at_destination(long actor_index);
short actor_path_get_destination_firing_position_index(long actor_index);
void actor_path_input_new(long actor_index, struct path_input *input);
boolean actor_test_destination(long actor_index);
void actor_get_stopping_distances(long actor_index, real *current_stopping_distance_reference, real *maximum_stopping_distance_reference);
boolean actor_move_animation_impulse(long animation_impulse, short animation_alignment, real_vector2d const *param2);
boolean actor_move_force_stop(long actor_index);
boolean actor_move_try_evasion_vector(long actor_index, real_vector2d *evasion_vector, real evade_distance, real maximum_ledge_height, boolean *evasion_is_ledge_reference, struct path_collision_result *result);
boolean actor_move_try_evasion_direction(long actor_index, real_vector2d *alignment_vector, real evade_distance, short *evade_direction_reference, real maximum_ledge_height, boolean *evasion_is_ledge_reference, struct path_collision_result *result);
boolean actor_aim_jump(long actor_index, long unit_index, boolean leap, real jump_magnitude, real_vector3d *jump_velocity);
void actor_move_transform_avoidance_vector(struct vector_avoidance_data *data, real_vector3d const *in_vector, real_vector3d *out_vector);
void actor_move_get_avoidance_direction(struct vector_avoidance_data *data, real direction, real_vector3d *out_vector);
void actor_move_initialize(void);
boolean actor_path_3d_available(long actor_index, real_point3d const *destination_point, real *avoidance_distance_reference);
boolean actor_path_refresh(long actor_index, boolean new_destination, struct path_state *cached_path_state);
void actor_destination_update(long actor_index);
boolean actor_move_to_point(long actor_index, real_point3d *surface_index, long success, long ignore_target_object_index);
boolean actor_move_to_move_position(long move_position_index, short param1);
boolean actor_move_to_firing_position(long firing_position_index, short cached_path_state, struct path_state *param2);
boolean actor_move_to_prop(long actor_index, long accept_radius, real success);
void actor_move_update(long actor_index);
boolean actor_move_halt(long actor_index);
boolean actor_move_halt_at_firing_position(long actor_index);

#endif // __ACTOR_MOVING_H__
