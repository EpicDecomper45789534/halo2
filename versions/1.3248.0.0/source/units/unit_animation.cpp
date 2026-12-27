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

void aim_eye_matrix_at_world_point(real_point3d const *focus_point, real_matrix4x3 *eye_matrix, real_matrix4x3 *head_matrix);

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

bool unit_animation_set_seat_weapons_and_state(long unit_index, string_id new_seat, string_id new_weapon_class, string_id new_weapon_type, string_id new_state, real minimum_interpolation_time, long animation_flags, bool force_interpolation);

bool unit_animation_set_seat_and_state(long unit_index, string_id new_seat, string_id new_state, real minimum_interpolation_time, long animation_flags)
{
	return unit_animation_set_seat_weapons_and_state(unit_index, new_seat, _string_id_current, _string_id_current, new_state, minimum_interpolation_time, animation_flags, false);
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
