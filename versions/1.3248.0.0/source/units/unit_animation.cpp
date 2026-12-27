#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_channel.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/animation_id.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "cseries/profile.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/weapons.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/objects_profile.h"
#include "render/render_debug.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/emotion_animation.h"
#include "units/lipsync_animation.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_definitions.h"
#include "units/unit_scripting.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\units\\unit_animation.cpp"

#define k_minimum_blend_ratio 0.0001f
#define k_maximum_blend_ratio 0.9999f

/* ---------- macros */

/* The asserts of this file use it on c_flags. */
#undef TEST_FLAG
#define TEST_FLAG(flags, bit) ((flags).test(bit))

/* ---------- prototypes */

bool unit_animation_allows_playback_adjustment(long unit_index, e_animation_playback_flags playback_flag);
void aim_eye_matrix_at_world_point(real_point3d const *focus_point, real_matrix4x3 *eye_matrix, real_matrix4x3 *head_matrix);
void unit_animation_locate_constant_overlay(long unit_index);
void reset_interpolators(long unit_index);

/* ---------- globals */

string_id debug_unit_animation_forced_seat = _string_id_invalid;
bool enable_eye_tracking = true;
bool unit_animation_report_missing_animations = false;
bool enable_player_transitions = false;

static long const ping_damage_types[k_unit_ping_count] =
{
	NONE,
	_animation_damage_type_soft_ping,
	_animation_damage_type_hard_ping,
	_animation_damage_type_soft_kill,
	_animation_damage_type_soft_kill,
	NONE,
	NONE,
	_animation_damage_type_hard_kill
};

static string_id const ping_state_names[k_unit_ping_count] =
{
	_string_id_invalid,
	_string_id_invalid,
	_string_id_h_ping,
	_string_id_landing_dead,
	_string_id_landing_dead,
	_string_id_airborne_dead,
	_string_id_landing_dead,
	_string_id_landing_dead
};

static string_id const ping_seat_names[k_unit_ping_count] =
{
	_string_id_invalid,
	_string_id_invalid,
	_string_id_invalid,
	_string_id_combat,
	_string_id_combat,
	_string_id_combat,
	_string_id_combat,
	_string_id_combat
};

static s_matched_animation_state matched_movement_states[] =
{
	{ _string_id_move_front, _string_id_move_back },
	{ _string_id_move_back, _string_id_move_front },
	{ _string_id_move_left, _string_id_move_right },
	{ _string_id_move_right, _string_id_move_left }
};

static profile_section profile_section_unit_animation_update = { "unit_animation_update", NONE, true };

/* ---------- code */

string_id unit_animation_get_desired_seat(long unit_index, bool crouching, bool prevent_cache_delay)
{
	unit_datum *unit = unit_get(unit_index);
	string_id desired_seat = _string_id_current;

	switch (unit->unit.desired_animation_seat)
	{
	case _string_id_asleep:
		desired_seat = _string_id_asleep;
		break;
	case _string_id_patrol:
		desired_seat = crouching ? _string_id_crouch : _string_id_patrol;
		break;
	case _string_id_combat:
		desired_seat = crouching ? _string_id_crouch : _string_id_combat;
		break;
	case _string_id_flee:
		desired_seat = _string_id_flee;
		break;
	case _string_id_flaming:
		desired_seat = _string_id_flaming;
		break;
	case _string_id_stunned:
		desired_seat = _string_id_stunned;
		break;
	case _string_id_climb:
		desired_seat = _string_id_climb;
		break;
	case _string_id_berserk:
		desired_seat = _string_id_berserk;
		break;
	}

	return desired_seat;
}

void unit_animation_restore_graph(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	match_assert(THIS_FILE, 242, unit);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 244, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 246, unit)->object.animation_manager);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 248, unit_definition);
	long default_animation_graph_index = model_get_animation_graph_index(unit_definition->object.model.index);

	match_assert(THIS_FILE, 253, !TEST_FLAG(unit_animation->flags, _unit_animation_custom_bit));

	if (!animation_manager->compare_graph_indices(default_animation_graph_index))
	{
		animation_manager->reset_graph(default_animation_graph_index, unit_definition->object.model.index, true);
		animation_manager->reset_weapon();
		unit_animation_reset(unit_index);
	}
}

void unit_animation_reset(long unit_index);

bool unit_animation_test_seat_and_state(long unit_index, string_id seat_name, string_id state_name)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 329, unit)->object.animation_manager);

	return animation_manager->find_goal(seat_name, _string_id_current, _string_id_current, state_name, 0);
}

bool unit_animation_set_seat_weapons_and_state(long unit_index, string_id new_seat, string_id new_weapon_class, string_id new_weapon_type, string_id new_state, real minimum_interpolation_time, long animation_flags, bool force_interpolation);

bool unit_animation_set_seat_and_state(long unit_index, string_id new_seat, string_id new_state, real minimum_interpolation_time, long animation_flags)
{
	return unit_animation_set_seat_weapons_and_state(unit_index, new_seat, _string_id_current, _string_id_current, new_state, minimum_interpolation_time, animation_flags, false);
}

real unit_animation_get_animation_time(long unit_index, real *animation_duration)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 548, unit)->object.animation_manager);

	if (animation_duration)
	{
		*animation_duration = animation_manager->get_state_animation_duration();
	}

	return animation_manager->get_state_animation_time();
}

real unit_animation_get_primary_key_time(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager const *animation_manager = (c_animation_manager const *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 612, unit)->object.animation_manager);
	c_animation_channel const *animation_channel = animation_manager->get_animation_channel();

	return animation_channel->get_primary_key_time();
}

real unit_animation_get_secondary_key_time(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager const *animation_manager = (c_animation_manager const *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 622, unit)->object.animation_manager);
	c_animation_channel const *animation_channel = animation_manager->get_animation_channel();

	return animation_channel->get_secondary_key_time();
}

string_id unit_animation_get_action_name(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 677, unit)->unit.animation_storage);
	c_animation_channel *animation_channel = &unit_animation->primary_impulse_channel;
	string_id current_action_name = _string_id_invalid;

	if (animation_channel->valid())
	{
		current_action_name = animation_channel->get_impulse_name();
	}

	return current_action_name;
}

bool unit_animation_build_root_matrix_by_seat_and_state(long unit_index, string_id seat_name, string_id state_name, bool use_default_weapon_class, long search_flags, real_matrix4x3 *matrix)
{
	unit_datum const *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 724, unit)->object.animation_manager);
	c_animation_id animation_id;
	bool success = false;

	match_assert(THIS_FILE, 728, matrix);

	animation_id = animation_manager->find_goal_animation_id(seat_name, use_default_weapon_class ? _string_id_default : _string_id_current, _string_id_default, state_name, search_flags);

	if (animation_id.valid())
	{
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		render_model_definition *render_model = model_get_render_model(unit_definition->object.model.index);

		animation_manager->animation_get_root_matrix(animation_id, 0.0f, render_model, matrix);
		success = true;
	}

	return success;
}

bool unit_animation_range_and_ticks_by_seat_and_state(long unit_index, string_id seat_name, string_id state_name, short *keyframe_tick_count, real *keyframe_range, short *end_tick_count, real *end_range)
{
	bool success = false;

	unit_datum const *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 765, unit)->object.animation_manager);
	c_animation_id animation_id;
	c_model_animation const *animation = NULL;

	match_assert(THIS_FILE, 769, keyframe_tick_count);
	match_assert(THIS_FILE, 770, keyframe_range);
	match_assert(THIS_FILE, 771, end_tick_count);
	match_assert(THIS_FILE, 772, end_range);

	animation_id = animation_manager->find_goal_animation_id(seat_name, _string_id_current, _string_id_current, state_name, FLAG(_allow_weapon_change_bit));

	if (animation_id.valid())
	{
		animation = animation_manager->get_animation(animation_id);
	}
	else
	{
		s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 783, unit)->unit.animation_storage);
		c_animation_channel animation_channel(unit_animation->primary_impulse_channel);

		if (animation_manager->setup_animation_channel_by_parallel_impulse(&animation_channel, _string_id_current, _string_id_current, state_name, k_animation_playback_default_flags) &&
			animation_channel.valid())
		{
			animation_id = animation_channel.get_animation_id();
			animation = animation_channel.get_animation();
		}
	}

	if (animation)
	{
		long key_frame_index = animation->get_primary_key_frame_index();
		long frame_count = animation->get_frame_count();

		animation_manager->get_graph()->get_xaxis_offsets(animation_id, keyframe_range, end_range);

		if (key_frame_index != NONE)
		{
			*keyframe_tick_count = (short)game_seconds_to_ticks_round((real)key_frame_index / k_animation_frames_per_second);
		}
		else
		{
			*keyframe_tick_count = NONE;
		}

		*end_tick_count = (short)game_seconds_to_ticks_round((real)frame_count / k_animation_frames_per_second);
		success = true;
	}

	return success;
}

bool unit_animation_test_weapon(long unit_index, string_id seat_name, string_id weapon_class_name, string_id weapon_type_name)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 828, unit)->object.animation_manager);
	c_animation_id result_id = animation_manager->find_goal_animation_id(seat_name, weapon_class_name, weapon_type_name, _string_id_idle, FLAG(_allow_default_state_bit));

	return result_id.valid();
}

bool unit_animation_set_custom_animation(long unit_index, long animation_graph_index, string_id animation_name, bool looping, bool hold_on_last_frame)
{
	bool success = false;

	if (object_has_animation_manager(unit_index))
	{
		c_model_animation_graph const *graph = c_model_animation_graph::get(animation_graph_index);

		if (graph)
		{
			c_animation_id desired_animation = graph->find_animation(animation_name);

			if (desired_animation.valid())
			{
				unit_datum *unit = unit_get(unit_index);
				s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1148, unit)->unit.animation_storage);
				unit_definition *unit_definition = unit_definition_get(unit->definition_index);
				c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1132, unit)->object.animation_manager);

				unit_stop_custom_animation(unit_index, _string_id_current);

				if (animation_manager->compare_graph_indices(animation_graph_index) ||
					animation_manager->reset_graph(animation_graph_index, unit_definition->object.model.index, true))
				{
					c_animation_id animation_id = animation_manager->find_animation(animation_name);
					c_animation_channel *animation_channel;

					unit_animation_reset(unit_index);

					long playback_flags = FLAG(_animation_playback_autoplay_bit) | FLAG(_animation_playback_custom_animation_bit);

					if (looping)
					{
						playback_flags |= FLAG(_animation_playback_loop_bit);
					}
					else
					{
						playback_flags &= ~FLAG(_animation_playback_loop_bit);
					}

					c_model_animation const *new_animation = animation_manager->get_animation(animation_id);
					match_assert(THIS_FILE, 1175, new_animation);

					if (new_animation->get_animation_type() != _animation_base)
					{
						animation_channel = &unit_animation->primary_impulse_channel;
						animation_channel->reset();
						success = animation_manager->setup_animation_channel_by_index(animation_channel, animation_id, playback_flags);
					}
					else
					{
						success = animation_manager->set_custom_goal(animation_id, playback_flags);

						if (success)
						{
							unit_animation->flags.set(_unit_animation_reattach_after_custom_animation_bit, !hold_on_last_frame);
						}
					}

					unit_animation_locate_constant_overlay(unit_index);
				}
			}
		}
	}

	return success;
}

bool unit_animation_action_loops(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1666, unit)->unit.animation_storage);
	c_animation_channel *impulse_channel = &unit_animation->primary_impulse_channel;
	bool loops = false;

	switch (impulse_channel->get_impulse_name())
	{
	case _string_id_charged_1:
	case _string_id_charged_2:
	case _string_id_overheated:
	case _string_id_overheated_left:
		loops = true;
		break;
	}

	return loops;
}

__declspec(noinline) bool unit_animation_allows_playback_adjustment(long unit_index, e_animation_playback_flags playback_flag)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1926, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1927, unit)->object.animation_manager);
	bool permitted = true;
	c_model_animation const *active_animation = animation_manager->get_current_state_animation();

	if (active_animation && TEST_BIT(active_animation->playback_flags, playback_flag))
	{
		permitted = false;
	}

	c_model_animation const *primary_impulse_animation = unit_animation->primary_impulse_channel.get_animation();

	if (primary_impulse_animation && TEST_BIT(primary_impulse_animation->playback_flags, playback_flag))
	{
		permitted = false;
	}

	return permitted;
}

void unit_animation_preprocess_root_node_matrix(long unit_index, real_matrix4x3 *node_matrix)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3007, unit)->unit.animation_storage);

	match_assert(THIS_FILE, 3009, node_matrix);

	if (unit_animation->animation_relative_object_index != NONE)
	{
		object_datum *relative_object = object_try_and_get(unit_animation->animation_relative_object_index);

		if (relative_object)
		{
			real_matrix4x3 *relative_node_matrix = object_get_node_matrix(unit_animation->animation_relative_object_index, 0);

			matrix4x3_multiply(relative_node_matrix, node_matrix, node_matrix);
		}
	}
}

void unit_enable_eye_tracking(long unit_index, bool setting)
{
	unit_datum *unit = unit_get(unit_index);

	if (setting)
	{
		if (unit->unit.left_eye_node == NONE || unit->unit.right_eye_node == NONE)
		{
			error(_error_category_objects, _error_silent, "unit '%s' has no eye nodes and cannot enable tracking", tag_get_name(unit->definition_index));
			setting = false;
		}
	}

	unit->unit.flags.set(_unit_enable_eye_tracking_bit, setting);
}

void aim_eye_matrix_at_world_point(real_point3d const *focus_point, real_matrix4x3 *eye_matrix, real_matrix4x3 *head_matrix)
{
	match_assert(THIS_FILE, 3031, focus_point);
	match_assert(THIS_FILE, 3032, eye_matrix);

	real_vector3d eye_space_vector;
	real_matrix4x3 normalized_eye_matrix;
	real_matrix4x3 eye_rotation;
	static real k_yaw_angle_bounds = 30.0f * k_degrees_to_radians;
	static real k_pitch_angle_bounds = 15.0f * k_degrees_to_radians;

	match_assert(THIS_FILE, 3046, focus_point);
	match_assert(THIS_FILE, 3047, eye_matrix);
	match_assert(THIS_FILE, 3048, head_matrix);

	real eye_scale = eye_matrix->scale;
	real_euler_angles2d euler_angles;
	matrix4x3_from_point_and_vectors(&normalized_eye_matrix, &eye_matrix->position, &head_matrix->forward, &head_matrix->up);
	matrix4x3_inverse_transform_point(&normalized_eye_matrix, focus_point, (real_point3d *)&eye_space_vector);
	approximate_normalize3d(&eye_space_vector);
	euler_angles2d_from_vector3d(&euler_angles, &eye_space_vector);
	euler_angles.yaw = PIN(euler_angles.yaw, -k_yaw_angle_bounds, k_yaw_angle_bounds);
	euler_angles.pitch = PIN(euler_angles.pitch, -k_pitch_angle_bounds, k_pitch_angle_bounds);
	matrix4x3_rotation_from_angles(&eye_rotation, euler_angles.yaw, euler_angles.pitch, 0.0f);
	matrix4x3_multiply(&normalized_eye_matrix, &eye_rotation, eye_matrix);
	eye_matrix->scale = eye_scale;
}

void append_animation_name(char const *prefix, char const *suffix, char *debug_string, int string_size, c_model_animation_graph const *graph, c_animation_id animation_id)
{
	if (animation_id.valid())
	{
		c_model_animation const *animation = graph->get_animation(animation_id);

		csnzappendf(debug_string, string_size, "%s= %s %s", prefix, animation->get_name(), suffix);
	}
	else
	{
		csnzappendf(debug_string, string_size, "%s= <none> %s", prefix, suffix);
	}
}

__declspec(noinline) void reset_interpolators(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3730, unit)->unit.animation_storage);

	unit_animation->weapon_ik_interpolator.disable();
	unit_animation->mode_ik_interpolator.disable();
	unit_animation->lower_weapon_interpolator.disable();
	unit_animation->look_screen_interpolator.disable();
	unit_animation->aim_screen_interpolator.disable();

	unit_animation->weapon_ik_interpolator.set_interpolation_type(k_light_ease_in_out_interpolation);
	unit_animation->mode_ik_interpolator.set_interpolation_type(k_light_ease_in_out_interpolation);
	unit_animation->lower_weapon_interpolator.set_interpolation_type(k_heavy_ease_in_out_interpolation);
	unit_animation->look_screen_interpolator.set_interpolation_type(k_light_ease_in_out_interpolation);
	unit_animation->aim_screen_interpolator.set_interpolation_type(k_light_ease_in_out_interpolation);
}

void unit_animation_raise_weapon(long unit_index, real interpolation_time)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3915, unit)->unit.animation_storage);

		unit_animation->lower_weapon_interpolator.set_status(false, interpolation_time);
	}
}

bool unit_animation_weapon_raised(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3938, unit)->unit.animation_storage);

	return !unit_animation->lower_weapon_interpolator.enabled()
		|| (unit_animation->lower_weapon_interpolator.interpolating_off() && unit_animation->lower_weapon_interpolator.finished());
}

void unit_animation_locate_auxilary_animations(long unit_index);
real unit_animation_compute_interpolation_time(bool changed_weapon, bool changed_seat, long old_state, long new_state, real minimum_interpolation_time);


bool unit_animation_test_seat_and_impulse(long unit_index, string_id seat_name, string_id impulse_name)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 340, unit)->object.animation_manager);

	if (seat_name == _string_id_current)
	{
		seat_name = animation_manager->get_mode_name();

		if (seat_name == _string_id_invalid)
		{
			seat_name = _string_id_combat;
		}
	}
	else if (seat_name == _string_id_default)
	{
		seat_name = _string_id_combat;
	}

	c_animation_id animation_id = animation_manager->get_graph()->find_overlay(seat_name, animation_manager->get_weapon_class_name(),
		animation_manager->get_weapon_type_name(), impulse_name, NULL, NULL, NULL);

	return animation_id.valid();
}

bool unit_animation_is_running_action_overlay(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 633, unit)->unit.animation_storage);
	c_animation_channel *animation_channel = &unit_animation->primary_impulse_channel;
	bool is_running_overlay = false;

	if (animation_channel->valid() && animation_channel->playing())
	{
		is_running_overlay = true;
	}
	else
	{
		animation_channel = &unit_animation->secondary_impulse_channel;

		if (animation_channel->valid() && animation_channel->playing())
		{
			is_running_overlay = true;
		}
	}

	return is_running_overlay;
}

bool unit_animation_is_running_damage_overlay(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 659, unit)->unit.animation_storage);
	c_animation_channel *animation_channel = &unit_animation->overlay_channel;
	bool is_running_overlay = false;

	if (animation_channel->valid() && animation_channel->playing() && unit_animation->flags.test(_unit_animation_playing_soft_ping_bit))
	{
		is_running_overlay = true;
	}

	return is_running_overlay;
}

bool unit_animation_set_animation_time(long unit_index, real animation_time, bool time_from_end)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 696, unit)->object.animation_manager);
	bool success = false;

	if (animation_manager->valid())
	{
		if (time_from_end)
		{
			animation_time = animation_manager->get_state_animation_duration() - animation_time;
		}

		animation_manager->set_state_animation_time(animation_time);
		success = true;
	}

	return success;
}

bool unit_animation_set_weapon(long unit_index, string_id weapon_class_name, string_id weapon_type_name, bool primary_weapon)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 842, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 843, unit)->object.animation_manager);
	string_id previous_weapon_class = animation_manager->get_weapon_class_name();
	string_id previous_weapon_type = animation_manager->get_weapon_type_name();
	bool success = false;
	bool entering_dual_weapon_mode = !primary_weapon && weapon_type_name != _string_id_default;
	bool exiting_dual_weapon_mode = !primary_weapon && weapon_type_name == _string_id_default;

	if (unit->object.damage_flags.test(_object_dead_bit))
	{
		success = true;
	}
	else
	{
		string_id primary_weapon_name = weapon_type_name;

		if (entering_dual_weapon_mode)
		{
			weapon_class_name = _string_id_dual;
			primary_weapon_name = _string_id_current;
		}
		else if (exiting_dual_weapon_mode)
		{
			weapon_class_name = unit_animation->cached_primary_weapon_class;
			primary_weapon_name = _string_id_current;
		}

		success = animation_manager->set_goal(_string_id_current, weapon_class_name, primary_weapon_name, _string_id_current,
			FLAG(_allow_default_state_bit) | FLAG(_animation_not_required_bit) | FLAG(_transfer_relative_frame_position_bit), k_animation_playback_default_flags);

		if (success)
		{
			bool changed_weapon_class = previous_weapon_class != weapon_class_name && weapon_class_name != _string_id_current;
			bool changed_weapon_type = previous_weapon_type != primary_weapon_name && primary_weapon_name != _string_id_current;

			if (changed_weapon_class || changed_weapon_type)
			{
				string_id current_state = animation_manager->get_state_name();
				real interpolation_time = unit_animation_compute_interpolation_time(true, false, current_state, current_state, 0.0f);

				animation_manager->update_animation_channel_on_weapon_change(&unit_animation->primary_impulse_channel, _string_id_current, _string_id_current);
				animation_manager->update_animation_channel_on_weapon_change(&unit_animation->overlay_channel, _string_id_current, _string_id_current);

				if (interpolation_time > 0.0f && !animation_manager->interpolation_discouraged())
				{
					object_start_interpolation(unit_index, interpolation_time);
				}

				if (entering_dual_weapon_mode)
				{
					unit_animation->cached_primary_weapon_class = previous_weapon_class;
					unit_animation->cached_secondary_weapon_name = weapon_type_name;
					unit_animation->secondary_impulse_channel.reset();
					success = animation_manager->update_animation_channel_on_weapon_change(&unit_animation->secondary_impulse_channel, _string_id_dual, unit_animation->cached_secondary_weapon_name);
				}
				else if (exiting_dual_weapon_mode)
				{
					unit_animation->secondary_impulse_channel.reset();
					unit_animation->cached_secondary_weapon_name = _string_id_invalid;
					unit_animation->cached_primary_weapon_class = _string_id_invalid;
				}

				unit_animation_locate_auxilary_animations(unit_index);
			}
		}
	}

	return success;
}

bool unit_animation_eye_tracking_in_progress(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	match_assert(THIS_FILE, 3152, unit);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 3154, unit_definition);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3117, unit)->object.animation_manager);
	bool result = false;

	if (!unit_definition->unit.flags.test(_unit_simple_creature_bit)
		&& animation_manager->valid()
		&& enable_eye_tracking
		&& (TEST_BIT_64(unit->unit.control_flags, _unit_control_gaze_bit) || unit->unit.flags.test(_unit_enable_eye_tracking_bit))
		&& (unit->unit.left_eye_node != NONE || unit->unit.right_eye_node != NONE))
	{
		result = true;
	}

	return result;
}

void unit_animation_apply_eye_tracking(long unit_index, c_static_flags<255> const *adjustable_nodes, long total_matrices, real_matrix4x3 *node_matrices)
{
	match_assert(THIS_FILE, 3183, node_matrices);

	if (unit_animation_eye_tracking_in_progress(unit_index))
	{
		unit_datum *unit = unit_get(unit_index);
		real_point3d const *focus_point = NULL;

		if (TEST_BIT_64(unit->unit.control_flags, _unit_control_gaze_bit))
		{
			focus_point = &unit->unit.gaze_position;
		}
		else if (unit->unit.flags.test(_unit_enable_eye_tracking_bit))
		{
			long user_index = players_first_active_user();

			if (user_index != NONE)
			{
				s_observer_result const *observer = observer_get_camera(user_index);

				focus_point = &observer->position;
			}
		}

		if (focus_point)
		{
			object_marker marker;

			if (object_get_markers_by_string_id(unit_index, _string_id_head, &marker, 1) > 0)
			{
				match_assert_valid_real_point3d(THIS_FILE, 3211, focus_point);

				if (unit->unit.left_eye_node >= 0 && unit->unit.left_eye_node < total_matrices
					&& (!adjustable_nodes || adjustable_nodes->test(unit->unit.left_eye_node)))
				{
					aim_eye_matrix_at_world_point(focus_point, &node_matrices[unit->unit.left_eye_node], &marker.matrix);
				}

				if (unit->unit.right_eye_node >= 0 && unit->unit.right_eye_node < total_matrices
					&& (!adjustable_nodes || adjustable_nodes->test(unit->unit.right_eye_node)))
				{
					aim_eye_matrix_at_world_point(focus_point, &node_matrices[unit->unit.right_eye_node], &marker.matrix);
				}
			}
		}
	}
}

void unit_animation_stop_parallel_impulses(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4146, unit)->unit.animation_storage);

	unit_animation->primary_impulse_channel.reset();
	unit_animation->secondary_impulse_channel.reset();
}

void unit_jump_to_end_of_current_state_animation(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4266, unit)->object.animation_manager);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4267, unit)->unit.animation_storage);

	animation_manager->go_to_end_of_state_animation();
	reset_interpolators(unit_index);
	unit_animation->primary_impulse_channel.reset();
	unit_animation->secondary_impulse_channel.reset();
	unit_animation->overlay_channel.reset();

	for (long i = 0; i < k_unit_auxilary_animation_count; i++)
	{
		unit_animation->auxilary_animation_ids[i].clear();
	}
}

e_unit_animation_key_frame_status unit_animation_get_primary_key_frame_status(long unit_index);


bool unit_animation_test_seat(long unit_index, string_id seat_name)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 318, unit)->object.animation_manager);

	return animation_manager->validate_mode(seat_name);
}

string_id unit_animation_get_state(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 503, unit)->object.animation_manager);
	string_id current_state = _string_id_invalid;

	if (animation_manager->valid())
	{
		current_state = animation_manager->get_state_name();
	}

	return current_state;
}

bool unit_animation_get_seat_and_state(long unit_index, string_id *current_seat, string_id *current_state)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 521, unit)->object.animation_manager);
	bool success = false;

	match_assert(THIS_FILE, 524, current_seat);
	match_assert(THIS_FILE, 525, current_state);

	if (animation_manager->valid())
	{
		*current_seat = animation_manager->get_mode_name();
		*current_state = animation_manager->get_state_name();
		success = true;
	}
	else
	{
		*current_seat = _string_id_invalid;
		*current_state = _string_id_invalid;
	}

	return success;
}

bool unit_animation_allows_weapon_ik(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1769, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 1770, unit)->object.animation_manager);
	bool weapon_ik = true;

	switch (unit_animation->primary_impulse_channel.get_impulse_name())
	{
	case _string_id_invalid:
	case _string_id_fire_1:
	case _string_id_fire_2:
	case _string_id_chamber_1:
	case _string_id_chamber_2:
	case _string_id_charged_1:
	case _string_id_charged_2:
		break;

	case _string_id_melee:
	case _string_id_leap_melee:
	case _string_id_melee_back:
	case _string_id_melee_dash:
	case _string_id_melee_lunge:
	case _string_id_melee_1sthit:
	case _string_id_melee_2ndhit:
	case _string_id_melee_3rdhit:
	case _string_id_melee_flurry:
	case _string_id_melee_tackle:
	case _string_id_melee_airborne:
	case _string_id_melee_strike_1:
	case _string_id_melee_strike_2:
	case _string_id_melee_strike_3:
	case _string_id_melee_strike_4:
	case _string_id_melee_off_hand:
	case _string_id_melee_1sthit2idle:
	case _string_id_melee_2ndhit2idle:
	case _string_id_melee_dash_airborne:
	case _string_id_melee_lunge_airborne:
		break;

	default:
		weapon_ik = false;
		break;
	}

	if (unit_is_in_entering_state(unit_index))
	{
		weapon_ik = false;
	}
	else
	{
		switch (animation_manager->get_state_name())
		{
		case _string_id_exit:
		case _string_id_h_ping:
		case _string_id_leap_start:
		case _string_id_flying_back:
		case _string_id_flying_left:
		case _string_id_landing_dead:
		case _string_id_flying_front:
		case _string_id_flying_right:
		case _string_id_leap_airborne:
		case _string_id_airborne_dead:
		case _string_id_resurrect_back:
		case _string_id_user_animation:
		case _string_id_resurrect_front:
		case _string_id_melee_continuous:
			weapon_ik = false;
			break;
		}
	}

	if (!unit_animation_allows_playback_adjustment(unit_index, _disable_weapon_ik_bit))
	{
		weapon_ik = false;
	}

	return weapon_ik;
}

bool unit_animation_start_action(long unit_index, string_id action_name, e_unit_weapon_config weapon_config, real interpolation_time, c_animation_channel const **animation_channel_reference)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3985, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 3986, unit)->object.animation_manager);
	c_animation_channel *animation_channel = weapon_config == k_unit_animation_secondary_weapon_only ? &unit_animation->secondary_impulse_channel : &unit_animation->primary_impulse_channel;
	bool result = false;
	string_id weapon_class = _string_id_current;
	string_id weapon_type = _string_id_current;

	if (weapon_config == k_unit_animation_dual_weapon_only || weapon_config == k_unit_animation_secondary_weapon_only)
	{
		weapon_class = _string_id_dual;
		weapon_type = unit_animation->cached_secondary_weapon_name;
	}
	else if (weapon_config == k_unit_animation_primary_weapon_only && animation_manager->get_weapon_class_name() == _string_id_dual)
	{
		weapon_class = unit_animation->cached_primary_weapon_class;
		weapon_type = _string_id_current;
	}

	bool old_animation_allows_interpolation = animation_channel->animation_allows_interpolation_out();

	if (animation_manager->setup_animation_channel_by_parallel_impulse(animation_channel, weapon_class, weapon_type, action_name, k_animation_playback_default_flags | FLAG(_animation_playback_delay_start_bit)))
	{
		if (interpolation_time > 0.0f && old_animation_allows_interpolation && animation_channel->animation_allows_interpolation_in())
		{
			object_start_interpolation(unit_index, interpolation_time);
		}

		if (animation_channel_reference)
		{
			*animation_channel_reference = animation_channel;
		}

		result = true;
	}

	if (!result)
	{
		string_id current_seat;
		string_id current_state;

		if (unit_animation_get_seat_and_state(unit_index, &current_seat, &current_state) && current_state == action_name)
		{
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4033, unit)->object.animation_manager);

			if (animation_channel_reference)
			{
				*animation_channel_reference = animation_manager->get_animation_channel();
			}

			result = true;
		}

		if (!result && unit_animation_set_seat_and_state(unit_index, _string_id_current, action_name, interpolation_time, 0))
		{
			if (animation_channel_reference)
			{
				c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4052, unit)->object.animation_manager);

				*animation_channel_reference = animation_manager->get_animation_channel();
			}

			result = true;
		}
	}

	return result;
}

bool unit_animation_is_running_action(long unit_index, string_id action_name)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4069, unit)->unit.animation_storage);
	bool result = false;

	if (unit_animation->primary_impulse_channel.get_impulse_name() == action_name)
	{
		result = true;
	}
	else if (unit_animation->secondary_impulse_channel.get_impulse_name() == action_name)
	{
		result = true;
	}
	else
	{
		string_id current_seat;
		string_id current_state;

		if (unit_animation_get_seat_and_state(unit_index, &current_seat, &current_state) && current_state == action_name)
		{
			result = true;
		}
	}

	return result;
}

bool unit_animation_allows_gunner_control(long unit_index)
{
	bool result = true;

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4340, unit)->object.animation_manager);
		string_id state_name = animation_manager->get_state_name();

		if (!animation_manager->state_channel_finished())
		{
			if (state_name == _string_id_opening && unit_animation_get_primary_key_frame_status(unit_index) != _unit_animation_key_frame_status_future)
			{
				result = false;
			}

			if (state_name == _string_id_closing && unit_animation_get_primary_key_frame_status(unit_index) != _unit_animation_key_frame_status_past)
			{
				result = false;
			}
		}
	}

	return result;
}
