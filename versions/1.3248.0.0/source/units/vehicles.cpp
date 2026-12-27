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
#ifndef TAG_BUILD
#ifndef TAG_BUILD
#include "cache/cache_files.h"
#endif
#endif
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

void vehicle_impulse_channel_node_preprocess_callback(long vehicle_index, render_model_definition const *render_model, c_animation_channel *animation_channel, real scalar_x, real scalar_y, real blend_weight, void *user_data);
void vehicle_process_animation_channels(long vehicle_index, vehicle_animation_channel_callback callback, void *user_data);
real compute_fractional_value_between_limits(real value, real maximum, real minimum);
void vehicle_impulse_channel_render_debug_callback(long vehicle_index, render_model_definition const *render_model, c_animation_channel *animation_channel, real scalar_x, real scalar_y, real blend_weight, void *user_data);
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

bool vehicle_is_stopped(long vehicle_index)
{
	real stopping_fraction = vehicle_calculate_stopping_fraction(vehicle_index);

	return stopping_fraction == 1.0f;
}
