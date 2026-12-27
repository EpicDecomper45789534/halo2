#include "mcc/vista.h"

/*
VEHICLES.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/sector.h"
#include "animations/animation_channel.h"
#include "animations/animation_definitions.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "effects/effects.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/objects.h"
#include "objects/objects_profile.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok_component.h"
#include "physics/havok_utilities.h"
#include "physics/havok_vehicle_physics.h"
#include "physics/havok_vehicle_physics_definitions.h"
#include "physics/physics_constants.h"
#include "physics/physics_variables.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/unit_scripting.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\units\\vehicles.cpp"

enum e_vehicle_function_variable
{
	_vehicle_function_variable_maximum_forward_speed = 0,
	_vehicle_function_variable_maximum_reverse_speed,
	_vehicle_function_variable_maximum_speed,
	_vehicle_function_variable_maximum_left_slide,
	_vehicle_function_variable_maximum_right_slide,
	_vehicle_function_variable_maximum_slide,
	_vehicle_function_variable_maximum_left_turn,
	_vehicle_function_variable_maximum_right_turn,
	_vehicle_function_variable_maximum_turn,
	k_vehicle_function_variable_count
};

enum
{
	MAXIMUM_THRUSTERS_PER_VEHICLE = 16
};

/* ---------- macros */

#define DEGREES_TO_RADIANS(degrees) ((degrees) * (_pi / 180.0f))

#define _degrees_to_radians 0.017453292f

/* ---------- types */

typedef void (*vehicle_animation_channel_callback)(long vehicle_index, render_model_definition const *render_model, c_animation_channel *animation_channel, real scalar_x, real scalar_y, real blend_weight, void *user_data);

struct node_preprocess_data
{
	long node_orientation_count;
	real_orientation *node_orientations;
	c_static_flags<k_max_nodes_per_animation> const *node_mask;
};

struct debug_output_data
{
	char *string;
	long string_size;
};

/* ---------- prototypes */

void vehicle_degrade_variable(real *variable, real degrade_rate, real minimum);
void vehicle_impulse_channel_node_preprocess_callback(long vehicle_index, render_model_definition const *render_model, c_animation_channel *animation_channel, real scalar_x, real scalar_y, real blend_weight, void *user_data);
void vehicle_process_animation_channels(long vehicle_index, vehicle_animation_channel_callback callback, void *user_data);
real compute_fractional_value_between_limits(real value, real maximum, real minimum);
void vehicle_impulse_channel_render_debug_callback(long vehicle_index, render_model_definition const *render_model, c_animation_channel *animation_channel, real scalar_x, real scalar_y, real blend_weight, void *user_data);
static real vehicle_trick_duration(long vehicle_index);
real vehicle_compute_vehicle_trick_t(long vehicle_index);
bool vehicle_compute_reference_and_trick_rotation(long vehicle_index, s_havok_vehicle_physics_instance const *instance, real_matrix3x3 *reference_rotation, real_matrix3x3 *trick_rotation);
bool is_vehicle_braking(long vehicle_index);
real vehicle_calculate_stopping_fraction(long vehicle_index);
real_vector3d *compute_acceleration(real_vector3d const *current_velocity, real_vector3d const *desired_velocity, real maximum_acceleration, real maximum_deceleration, real_vector3d *acceleration, real dt);

/* ---------- globals */

real k_TUNING_HACK_maximum_trick_frequency = 1.5f;
real k_TUNING_HACK_loop_trick_duration = 1.5f;
real k_TUNING_HACK_roll_trick_duration = 1.5f;
real k_TUNING_HACK_zero_gravity_speed = 1.5f;
real k_TUNING_HACK_full_gravity_speed = 0.5f;
real k_TUNING_HACK_strafe_boost_scale_factor = 7.5f;
real k_TUNING_HACK_finger_off_stick_deceleration_factor = 0.1f;
real k_TUNING_HACK_cruising_throttle = 0.4f;
real k_TUNING_HACK_dive_speed_scale = 0.4f;

bool vehicle_status_display;
static bool g_enable_ghost_effects;
s_status_line vehicle_status_meters[5];

static profile_section profile_section_vehicle_update = { "vehicle_update", NONE, true };

static profile_section profile_section_vehicle_find_pathfinding_location = { "vehicle_find_pathfinding_location", NONE, true };

static real turn_rate_scale_when_boosting = 2.5f;

/* ---------- code */

void vehicles_initialize(void)
{
	status_lines_initialize(vehicle_status_meters, &vehicle_status_display, NUMBEROF(vehicle_status_meters));
}

void vehicle_place(long vehicle_index, s_scenario_vehicle *scenario_vehicle)
{
	unit_place(vehicle_index, &scenario_vehicle->unit);
	object_set_scenario_permutation(vehicle_index, &scenario_vehicle->permutation);

	if (TEST_BIT(scenario_vehicle->unit.flags, _scenario_unit_closed_bit))
	{
		if (unit_animation_set_seat_and_state(vehicle_index, _string_id_default, _string_id_closing, 0.0f, 0))
		{
			vehicle_datum *vehicle = vehicle_get(vehicle_index);
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(vehicle_index, vehicle, &match_assert_return(THIS_FILE, 196, vehicle)->object.animation_manager);

			animation_manager->go_to_end_of_state_animation();
		}
		else
		{
			unit_animation_set_seat_and_state(vehicle_index, _string_id_default, _string_id_idle, 0.0f, 0);
		}

		object_compute_node_matrices(vehicle_index);
	}
}

void vehicle_degrade_variable(real *variable, real degrade_rate, real minimum)
{
	match_assert(THIS_FILE, 755, variable!=NULL);

	if (ABS(*variable) < minimum)
	{
		*variable = 0.0f;
	}
	else
	{
		*variable *= degrade_rate;
	}
}

void vehicle_preprocess_node_orientations(long vehicle_index, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientation_count, real_orientation *node_orientations)
{
	node_preprocess_data preprocess_data;

	preprocess_data.node_orientation_count = node_orientation_count;
	preprocess_data.node_orientations = node_orientations;
	preprocess_data.node_mask = node_mask;
	vehicle_process_animation_channels(vehicle_index, vehicle_impulse_channel_node_preprocess_callback, &preprocess_data);
}

void vehicle_impulse_channel_node_preprocess_callback(long vehicle_index, render_model_definition const *render_model, c_animation_channel *animation_channel, real scalar_x, real scalar_y, real blend_weight, void *user_data)
{
	node_preprocess_data *preprocess_data = (node_preprocess_data *)user_data;

	if (animation_channel->aiming_screen_attached())
	{
		animation_channel->apply_weighted_blend_screen_node_orientations(scalar_x, scalar_y, blend_weight, preprocess_data->node_mask, preprocess_data->node_orientation_count, preprocess_data->node_orientations, object_profile_record_animation_timing, vehicle_index);
	}
	else
	{
		animation_channel->apply_weighted_node_orientations_at_fractional_time(render_model, scalar_x, blend_weight, preprocess_data->node_mask, preprocess_data->node_orientation_count, preprocess_data->node_orientations, object_profile_record_animation_timing, vehicle_index);
	}
}

void vehicle_process_animation_channels(long vehicle_index, void (*callback)(long, render_model_definition const *, c_animation_channel *, real, real, real, void *), void *user_data);

real compute_fractional_value_between_limits(real value, real maximum, real minimum)
{
	real fraction = 0.5f;

	if (value > 0.0f)
	{
		if (maximum > 0.0f)
		{
			fraction = (0.5f * value / maximum) + 0.5f;
		}
	}
	else if (minimum > 0.0f)
	{
		fraction = (0.5f * value / minimum) + 0.5f;
	}

	return PIN(fraction, 0.0f, 1.0f);
}

void vehicle_render_debug_animation_channels(long vehicle_index, char *string, long string_size)
{
	debug_output_data output_data;

	output_data.string = string;
	output_data.string_size = string_size;
	vehicle_process_animation_channels(vehicle_index, vehicle_impulse_channel_render_debug_callback, &output_data);
}

void vehicle_impulse_channel_render_debug_callback(long vehicle_index, render_model_definition const *render_model, c_animation_channel *animation_channel, real scalar_x, real scalar_y, real blend_weight, void *user_data)
{
	debug_output_data *output = (debug_output_data *)user_data;
	string_id impulse_name = animation_channel->get_impulse_name();

	if (animation_channel->aiming_screen_attached())
	{
		csnzappendf(output->string, output->string_size, "%s (y:%.02f, p:%.02f) \r\n", string_id_get_string_const(impulse_name), scalar_x, scalar_y);
	}
	else
	{
		csnzappendf(output->string, output->string_size, "%s (t:%.02f) \r\n", string_id_get_string_const(impulse_name), scalar_x);
	}
}

void vehicle_hover(long vehicle_index, bool hover_flag)
{
	if (vehicle_index != NONE)
	{
		vehicle_datum *vehicle = vehicle_get(vehicle_index);
		bool old_hover_flag = vehicle->vehicle.flags.test(_vehicle_hovering_bit);

		vehicle->vehicle.flags.set(_vehicle_hovering_bit, hover_flag);
		if (old_hover_flag != hover_flag && vehicle->object.havok_component_index != NONE)
		{
			c_havok_component *havok_component = havok_component_get(vehicle->object.havok_component_index);
			bool was_connected_to_world = havok_component->is_connected_to_world();

			if (was_connected_to_world)
			{
				havok_component->disconnect_from_havok_world();
			}
			havok_component->clear_rigid_bodies();
			havok_component_construct_rigid_bodies(vehicle->object.havok_component_index);
			if (was_connected_to_world)
			{
				havok_component->connect_to_havok_world();
			}
		}
	}
}

bool vehicle_is_running_trick(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	bool tricking = false;

	if (vehicle->vehicle.trick_type != _vehicle_trick_type_none)
	{
		real time = game_ticks_to_seconds((real)vehicle->vehicle.trick_ticks);
		real duration = vehicle_trick_duration(vehicle_index);

		tricking = time < duration;
	}

	return tricking;
}

static real vehicle_trick_duration(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	real duration = 0.0f;

	switch (vehicle->vehicle.trick_type)
	{
	case _vehicle_trick_type_back_loop:
		duration = k_TUNING_HACK_loop_trick_duration;
		break;
	case _vehicle_trick_type_left_barrel_roll:
	case _vehicle_trick_type_right_barrel_roll:
		duration = k_TUNING_HACK_roll_trick_duration;
		break;
	default:
		duration = 0.0f;
		break;
	}

	return duration;
}

bool vehicle_start_trick(long vehicle_index, e_vehicle_trick_type vehicle_trick_type)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);

	match_assert(THIS_FILE, 3291, IN_RANGE(vehicle_trick_type, 0, k_vehicle_trick_type_count-1));

	vehicle->vehicle.trick_type = vehicle_trick_type;
	vehicle->vehicle.trick_ticks = 0;
	simulation_request_vehicle_trick(vehicle_index, vehicle_trick_type);

	return true;
}

real_vector3d *compute_acceleration(real_vector3d const *current_velocity, real_vector3d const *desired_velocity, real maximum_acceleration, real maximum_deceleration, real_vector3d *acceleration, real dt)
{
	real dot;

	subtract_vectors3d(desired_velocity, current_velocity, acceleration);
	scale_vector3d(acceleration, 1.0f / dt, acceleration);

	dot = dot_product3d(acceleration, desired_velocity);
	if (dot > _real_epsilon)
	{
		real t = dot * dot / magnitude_squared3d(acceleration) / magnitude_squared3d(desired_velocity);

		maximum_acceleration = (maximum_acceleration - maximum_deceleration) * t + maximum_deceleration;
	}
	else
	{
		maximum_acceleration = maximum_deceleration;
	}

	limit3d(acceleration, maximum_acceleration);

	return acceleration;
}

real vehicle_compute_vehicle_trick_t(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	real trick_time = game_ticks_to_seconds((real)vehicle->vehicle.trick_ticks);
	real trick_duration = vehicle_trick_duration(vehicle_index);
	real t = 0.0f;

	if (trick_time < trick_duration)
	{
		match_assert(THIS_FILE, 3131, trick_duration>_valid_real_epsilon);

		if (vehicle->vehicle.trick_type == _vehicle_trick_type_left_barrel_roll || vehicle->vehicle.trick_type == _vehicle_trick_type_right_barrel_roll)
		{
			t = trick_time / trick_duration;
			t = SQR(1.0f - t);
			t = 1.0f - t;
		}
		else
		{
			t = trick_time / trick_duration;
			t = SQR(t);
		}
	}

	return t;
}

bool vehicle_compute_reference_and_trick_rotation(long vehicle_index, s_havok_vehicle_physics_instance const *instance, real_matrix3x3 *reference_rotation, real_matrix3x3 *trick_rotation)
{
	match_assert(THIS_FILE, 3212, instance!=NULL);
	match_assert(THIS_FILE, 3213, reference_rotation!=NULL);
	match_assert(THIS_FILE, 3214, trick_rotation!=NULL);

	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	real trick_fraction = vehicle_compute_vehicle_trick_t(vehicle_index);
	bool const is_executing_trick = trick_fraction > 0.0f;
	real_vector3d up_forward_component;
	real up_dot_forward;

	reference_rotation->forward = vehicle->unit.desired_facing_vector;
	reference_rotation->up = *global_up3d;
	up_dot_forward = dot_product3d(&reference_rotation->forward, &reference_rotation->up);
	scale_vector3d(&reference_rotation->forward, up_dot_forward, &up_forward_component);
	subtract_vectors3d(&reference_rotation->up, &up_forward_component, &reference_rotation->up);
	if (normalize3d(&reference_rotation->up) == 0.0f)
	{
		reference_rotation->up = *global_forward3d;
	}
	cross_product3d(&reference_rotation->up, &reference_rotation->forward, &reference_rotation->left);

	if (is_executing_trick)
	{
		*trick_rotation = *reference_rotation;

		switch (vehicle->vehicle.trick_type)
		{
		case _vehicle_trick_type_back_loop:
		{
			real pitch = trick_fraction * (2.0f * _pi);

			pitch_vectors(&trick_rotation->forward, &trick_rotation->up, sine(pitch), cosine(pitch));
			break;
		}
		case _vehicle_trick_type_left_barrel_roll:
		{
			real roll = -trick_fraction * (2.0f * _pi - _pi / 16.0f) + _pi / 16.0f;

			yaw_vectors(&trick_rotation->up, &trick_rotation->forward, (sine(roll)), (cosine(roll)));
			break;
		}
		case _vehicle_trick_type_right_barrel_roll:
		{
			real roll = trick_fraction * (2.0f * _pi - _pi / 16.0f) - _pi / 16.0f;

			yaw_vectors(&trick_rotation->up, &trick_rotation->forward, (sine(roll)), (cosine(roll)));
			break;
		}
		default:
			match_unreachable(THIS_FILE, 3271);
		}

		cross_product3d(&trick_rotation->up, &trick_rotation->forward, &trick_rotation->left);
	}
	else
	{
		*trick_rotation = instance->world_matrix.matrix3x3;
	}

	return is_executing_trick;
}

bool vehicle_ai_reserve_seat(long vehicle_index, long seat_index, bool reserve)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	bool result = false;

	match_assert(THIS_FILE, 3606, MAXIMUM_SEATS_PER_UNIT_DEFINITION<=LONG_BITS);

	if (seat_index >= 0 && seat_index < MAXIMUM_SEATS_PER_UNIT_DEFINITION)
	{
		SET_BIT(vehicle->vehicle.reserved_seats, seat_index, reserve);
		result = true;
	}

	return result;
}

bool is_vehicle_braking(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);

	return vehicle->vehicle.braking_ticks != 0 &&
		(game_ticks_to_seconds((real)vehicle->vehicle.braking_ticks) < 0.5f || TEST_BIT_64(vehicle->unit.control_flags, _unit_control_vehicle_brake_bit));
}

bool vehicle_is_stopped(long vehicle_index)
{
	real stopping_fraction = vehicle_calculate_stopping_fraction(vehicle_index);

	return stopping_fraction == 1.0f;
}

__declspec(noinline) real vehicle_calculate_stopping_fraction(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	long start_stop_time = game_seconds_to_ticks_round(0.45f);
	real stopping_force_fraction = 0.0f;

	if (vehicle->vehicle.stopped_ticks > start_stop_time &&
		(vehicle->unit.motion_control_unit_index == NONE || magnitude_squared3d(&vehicle->object.translational_velocity) < 1.75f * 1.75f))
	{
		stopping_force_fraction = ((real)vehicle->vehicle.stopped_ticks * game_tick_length() - 0.45f) / 0.8f;
	}
	stopping_force_fraction = PIN(stopping_force_fraction, 0.0f, 1.0f);

	return stopping_force_fraction;
}

long vehicle_count_bipeds_killed(long vehicle_index)
{
	long bipeds_killed = 0;

	if (vehicle_index != NONE)
	{
		vehicle_datum *vehicle = vehicle_get(vehicle_index);

		bipeds_killed = vehicle->vehicle.bipeds_killed;
	}

	return bipeds_killed;
}

void vehicle_engine_hack(long vehicle_index, bool enable, real throttle)
{
	vehicle_datum *vehicle = vehicle_try_and_get(vehicle_index);

	if (vehicle)
	{
		if (!unit_is_playing_custom_animation(vehicle_index))
		{
			error(_error_silent, "oops, you should only call vehicle_engine_hack while a custom animation is being played");
		}

		if (enable != vehicle->vehicle.flags.test(_vehicle_engine_hack_bit))
		{
			if (enable)
			{
				vehicle->vehicle.hack_speed = vehicle->vehicle.speed;
			}
			else
			{
				vehicle->vehicle.speed = vehicle->vehicle.hack_speed;
			}

			vehicle->vehicle.flags.set(_vehicle_engine_hack_bit, enable);
		}

		vehicle->vehicle.hack_throttle = throttle;
	}
}
