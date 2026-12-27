#include "mcc/vista.h"

/*
FIRST_PERSON_WEAPONS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_channel.h"
#include "animations/animation_constants.h"
#include "animations/animation_definitions.h"
#include "animations/animation_id.h"
#include "animations/animation_interpolation.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "cache/predicted_resources.h"
#include "camera/director.h"
#include "cseries/cseries_errors.h"
#include "cutscene/cinematics.h"
#include "effects/effects.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "interface/new_hud.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/units.h"

#undef memset
#undef memcpy

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\first_person_weapons.cpp"

enum e_first_person_weapons
{
	k_first_person_primary_weapon = 0,
	k_first_person_secondary_weapon,
	k_first_person_max_weapons
};

enum
{
	k_first_person_status_line_count = 12,
	k_first_person_predict_ticks = 30,
	k_first_person_automatic_firing_ticks = 4,
	k_needler_reload_start_ticks = 44
};

enum
{
	_weapon_visible_bit = 0,
	_weapon_node_table_valid_bit,
	_arm_node_table_valid_bit
};

enum
{
	_first_person_facing_valid_bit = 0,
	_first_person_node_orientations_valid_bit,
	_first_person_camera_matrix_ready_bit
};

/* The poses in the frames of the "overlays" animation. */
enum
{
	_first_person_overlay_move_forward = 0,
	_first_person_overlay_move_backward,
	_first_person_overlay_move_right,
	_first_person_overlay_move_left,
	_first_person_overlay_turn_left,
	_first_person_overlay_turn_right,
	_first_person_overlay_turn_up,
	_first_person_overlay_turn_down,
	_first_person_overlay_firing_push_back,
	k_first_person_overlays_frame_count
};

/* ---------- types */

struct first_person_weapon_data
{
	unsigned long flags;
	long weapon_index;
	c_animation_manager animation_manager;
	long unknownA4;
	c_animation_channel moving_channel;
	c_animation_channel jitter_channel;
	c_animation_id pitch_and_turn_id;
	c_animation_id overlays_id;
	c_animation_id ammunition_id;
	real firing_push_back;
	real firing_push_back_velocity;
	short ticks_idle;
	short ticks_until_pose;
	short ticks_until_predict;
	short ticks_until_automatic_firing_may_stop;
	long weapon_node_remapping_table_count;
	long hands_node_remapping_table_count;
	long weapon_node_remapping_table[MAXIMUM_NODES_PER_FIRST_PERSON_MODEL];
	long hands_node_remapping_table[MAXIMUM_NODES_PER_FIRST_PERSON_MODEL];
	short weapon_root_node_index;
	short opposite_hand_node_index;
	long node_orientations_count;
	long node_matrices_count;
	real_matrix4x3 node_matrices[MAXIMUM_NODES_PER_FIRST_PERSON_MODEL];
	long current_sound_index;
	short current_sound_state; /* too small for the string id of the state it is compared with */
};

struct first_person_weapon
{
	unsigned long flags;
	long unit_index;
	e_player_character_type player_character_type;
	first_person_weapon_data weapon[k_first_person_max_weapons];
	c_interpolator_control overlay_interpolator;
	real_vector2d position;
	real_vector2d position_velocity;
	real_vector2d turning;
	real_vector2d turning_velocity;
	real_euler_angles2d facing_angles;
	real_euler_angles2d facing_angles_delta;
	real_matrix4x3 estimated_root_matrix;
	long camera_control_node;
	real_matrix4x3 camera_control_offset_matrix;
};

struct s_weapon_orientations
{
	real_orientation node_orientations[MAXIMUM_NODES_PER_FIRST_PERSON_MODEL];
	real_orientation original_node_orientations[MAXIMUM_NODES_PER_FIRST_PERSON_MODEL];
};

struct s_first_person_orientations
{
	s_weapon_orientations weapon_orientations[k_first_person_max_weapons];
};

static_assert(sizeof(first_person_weapon_data) == 0x1028);
static_assert(sizeof(first_person_weapon) == 0x20fc);
static_assert(__builtin_offsetof(first_person_weapon_data, moving_channel) == 0xa8);
static_assert(__builtin_offsetof(first_person_weapon_data, current_sound_index) == 0x1020);

/* ---------- prototypes */

first_person_weapon *first_person_weapon_get(long user_index);
static first_person_weapon_data *first_person_weapon_get_weapon_data(first_person_weapon *first_person_weapon, long weapon_slot);
long first_person_weapon_get_weapon_slot(long user_index, long weapon_index);
string_id first_person_weapon_state_from_message(short message_type);

void first_person_weapon_switch_weapons(long user_index, long weapon_slot);
void first_person_weapon_set_visibility(long user_index, long weapon_slot, bool visible);
void first_person_weapons_reset(void);
bool halo_frame_interpolator_get_position(long user_index, long position_index, real_matrix4x3 *out_matrix);

/* ---------- globals */

bool debug_first_person_weapons = false;
bool debug_first_person_models = false;
bool debug_first_person_hide_base = false;
bool debug_first_person_hide_movement = false;
bool debug_first_person_hide_jitter = false;
bool debug_first_person_hide_overlay = false;
bool debug_first_person_hide_pitch_turn = false;
bool debug_first_person_hide_ammo = false;
static first_person_weapon *first_person_weapons;
static s_first_person_orientations *first_person_weapon_orientations;
s_status_line g_first_person_weapon_status[k_first_person_status_line_count];

/* ---------- code */

// The render marker lookup calls this helper separately.
__declspec(noinline) long first_person_weapon_get_user_index(long weapon_index);

bool first_person_weapon_is_visible(long user_index, long weapon_index)
{
	bool visible = false;

	if (user_index != NONE)
	{
		long weapon_slot = first_person_weapon_get_weapon_slot(user_index, weapon_index);
		if (weapon_slot != NONE)
		{
			struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
			first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);
			visible = TEST_BIT(weapon_data->flags, _weapon_visible_bit);
		}
	}

	return visible;
}

bool first_person_weapon_validate_weapon_index(long user_index, long weapon_index)
{
	bool valid = false;

	if (user_index != NONE)
	{
		long weapon_slot = first_person_weapon_get_weapon_slot(user_index, weapon_index);
		if (weapon_slot != NONE)
		{
			valid = true;
		}
	}

	return valid;
}

short first_person_weapon_get_markers_by_string_id_render(
	long weapon_index,
	string_id name,
	object_marker *markers,
	short maximum_marker_count)
{
	long user_index = first_person_weapon_get_user_index(weapon_index);
	if (render.user_index == user_index)
	{
		return first_person_weapon_get_markers_by_string_id(weapon_index, name, markers, maximum_marker_count);
	}
	return 0;
}

short first_person_weapon_get_markers_by_string_id(
	long weapon_index,
	string_id name,
	object_marker *markers,
	short maximum_marker_count);

bool first_person_weapon_adjust_light(
	long object_index,
	string_id marker_name,
	real_point3d *position,
	real_vector3d *forward,
	real_vector3d *up)
{
	long parent_object_index = object_get_ultimate_parent(object_index);
	long user_index = user_index_from_unit_index(parent_object_index);
	bool adjusted = false;

	if (user_index != NONE)
	{
		struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
		long weapon_slot = first_person_weapon_get_weapon_slot(user_index, object_index);
		if (weapon_slot == NONE)
		{
			weapon_slot = k_first_person_primary_weapon;
		}
		/* an original bug: weapon_slot is not used, so the light of the secondary weapon sits on the primary weapon */
		first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, k_first_person_primary_weapon);

		if (TEST_BIT(weapon_data->flags, _weapon_visible_bit))
		{
			object_marker marker;
			if (first_person_weapon_get_markers_by_string_id(weapon_data->weapon_index, marker_name, &marker, 1) != 0)
			{
				*position = marker.matrix.position;
				*forward = marker.matrix.forward;
				*up = marker.matrix.up;
				adjusted = true;
			}
		}
	}

	return adjusted;
}

static first_person_weapon_data *first_person_weapon_get_weapon_data(struct first_person_weapon *first_person_weapon, long weapon_slot)
{
	match_assert(THIS_FILE, 1339, weapon_slot>=0 && weapon_slot<k_first_person_max_weapons);
	return &first_person_weapon->weapon[weapon_slot];
}

void first_person_weapon_detach_unit(long user_index)
{
	first_person_weapon_new_unit(user_index, NONE, _player_character_type_none);
}

// The detach and reset paths call this separately.
__declspec(noinline) void first_person_weapon_new_unit(long user_index, long unit_index, e_player_character_type character_type);

c_model_animation const *weapon_get_deterministic_first_person_animation(long weapon_index, string_id animation_name, long *out_sound_definition_index);

short weapon_get_deterministic_first_person_animation_duration_ticks(long weapon_index, string_id animation_name, short mode)
{
	short result_ticks = 0;
	c_model_animation const *animation = weapon_get_deterministic_first_person_animation(weapon_index, animation_name, NULL);

	if (animation != NULL)
	{
		long animation_frame_count = animation->get_frame_count();
		long interruptable_frame_index = animation->find_first_key_of_type(_animation_frame_event_allow_interruption_bit);
		long duration_frames = 0;

		switch (mode)
		{
		case _first_person_animation_time_interruptable:
			if (interruptable_frame_index != NONE)
			{
				duration_frames = MIN(animation_frame_count, interruptable_frame_index);
			}
			else
			{
				duration_frames = animation_frame_count;
			}
			break;

		case _first_person_animation_time_end:
			duration_frames = animation_frame_count;
			break;

		case _first_person_animation_time_key:
			duration_frames = animation->get_primary_key_frame_index();
			break;

		case _first_person_animation_time_key_or_end:
			duration_frames = animation->get_primary_key_frame_index();
			if (duration_frames <= 0)
			{
				duration_frames = animation_frame_count;
			}
			break;

		default:
			match_unreachable(THIS_FILE, 3121);
			break;
		}

		if (duration_frames == NONE)
		{
			match_assert(THIS_FILE, 3126, mode==_first_person_animation_time_key);
			result_ticks = NONE;
		}
		else if (duration_frames > 0)
		{
			result_ticks = (short)game_seconds_to_ticks_round((real)duration_frames / k_animation_frames_per_second);
			result_ticks = MAX(result_ticks, 1);
		}
	}

	return result_ticks;
}

__declspec(noinline) string_id first_person_weapon_state_from_message(short message_type)
{
	string_id new_state = _string_id_invalid;

	switch (message_type)
	{
	case _unit_message_weapon_idle:
		new_state = _string_id_idle;
		break;
	case _unit_message_weapon_primary_fire:
		new_state = _string_id_fire_1;
		break;
	case _unit_message_weapon_secondary_fire:
		new_state = _string_id_fire_2;
		break;
	case _unit_message_weapon_primary_misfire:
		new_state = _string_id_misfire_1;
		break;
	case _unit_message_weapon_secondary_misfire:
		new_state = _string_id_misfire_2;
		break;
	case _unit_message_weapon_light_on:
		new_state = _string_id_light_on;
		break;
	case _unit_message_weapon_light_off:
		new_state = _string_id_light_off;
		break;
	case _unit_message_weapon_reload_while_empty:
		new_state = _string_id_reload_empty;
		break;
	case _unit_message_weapon_reload_while_full:
		new_state = _string_id_reload_full;
		break;
	case _unit_message_weapon_charged:
		new_state = _string_id_overcharged;
		break;
	case _unit_message_weapon_overheating:
		new_state = _string_id_overheating;
		break;
	case _unit_message_weapon_overheated_exit:
		new_state = _string_id_o_h_exit;
		break;
	case _unit_message_weapon_reload_continuous_enter:
		new_state = _string_id_reload_enter;
		break;
	case _unit_message_weapon_reload_continuous_while_empty:
		new_state = _string_id_reload_continue_empty;
		break;
	case _unit_message_weapon_reload_continuous_while_full:
		new_state = _string_id_reload_continue_full;
		break;
	case _unit_message_weapon_reload_continuous_exit:
		new_state = _string_id_reload_exit;
		break;
	case _unit_message_melee:
		new_state = _string_id_melee;
		break;
	case _unit_message_put_away_primary:
		new_state = _string_id_put_away;
		break;
	case _unit_message_put_away_secondary:
		new_state = _string_id_put_away;
		break;
	case _unit_message_ready_primary:
		new_state = _string_id_ready;
		break;
	case _unit_message_ready_secondary:
		new_state = _string_id_ready;
		break;
	case _unit_message_ready_primary_overheated:
		new_state = _string_id_ready_overheated;
		break;
	case _unit_message_ready_secondary_overheated:
		new_state = _string_id_ready_overheated;
		break;
	case _unit_message_throw_grenade:
		new_state = _string_id_throw_grenade;
		break;
	case _unit_message_throw_grenade_overheated:
		new_state = _string_id_throw_overheated;
		break;
	case _unit_message_melee_1sthit:
		new_state = _string_id_melee_1sthit;
		break;
	case _unit_message_melee_1sthit2idle:
		new_state = _string_id_melee_1sthit2idle;
		break;
	case _unit_message_melee_2ndhit:
		new_state = _string_id_melee_2ndhit;
		break;
	case _unit_message_melee_2ndhit2idle:
		new_state = _string_id_melee_2ndhit2idle;
		break;
	case _unit_message_melee_3rdhit:
		new_state = _string_id_melee_3rdhit;
		break;
	case _unit_message_melee_strike_1:
		new_state = _string_id_melee_strike_1;
		break;
	case _unit_message_melee_strike_2:
		new_state = _string_id_melee_strike_2;
		break;
	case _unit_message_melee_strike_3:
		new_state = _string_id_melee_strike_3;
		break;
	case _unit_message_melee_strike_4:
		new_state = _string_id_melee_strike_4;
		break;
	case _unit_message_melee_dash:
		new_state = _string_id_melee_dash;
		break;
	case _unit_message_melee_lunge:
		new_state = _string_id_melee_lunge;
		break;
	case _unit_message_melee_dash_airborne:
		new_state = _string_id_melee_dash_airborne;
		break;
	case _unit_message_melee_lunge_airborne:
		new_state = _string_id_melee_lunge_airborne;
		break;
	}

	return new_state;
}

string_id weapon_get_deterministic_first_person_animation_from_message(long weapon_index, short message_type)
{
	return first_person_weapon_state_from_message(message_type);
}

void first_person_weapons_initialize(void)
{
	first_person_weapons = (first_person_weapon *)game_state_malloc(
		"first person weapons",
		NULL,
		sizeof(first_person_weapon) * k_number_of_users);
	match_assert(THIS_FILE, 300, first_person_weapons);
	first_person_weapon_orientations = (s_first_person_orientations *)game_state_malloc_aligned(
		"first person weapon orientations",
		NULL,
		sizeof(s_first_person_orientations) * k_number_of_users,
		4);
	match_assert(THIS_FILE, 302, first_person_weapon_orientations);
	status_lines_initialize(
		g_first_person_weapon_status,
		&debug_first_person_weapons,
		k_first_person_status_line_count);
}

void first_person_weapons_initialize_for_new_map(void)
{
	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		first_person_weapon *fp_weapon = first_person_weapon_get(user_index);
		memset(fp_weapon, 0, sizeof(first_person_weapon));
		fp_weapon->unit_index = NONE;
		fp_weapon->player_character_type = _player_character_type_none;
		fp_weapon->camera_control_node = NONE;
		fp_weapon->estimated_root_matrix = *global_identity4x3;

		for (long weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
		{
			first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(fp_weapon, weapon_slot);
			weapon_data->weapon_index = NONE;
			weapon_data->current_sound_index = NONE;
			weapon_data->current_sound_state = NONE;
			weapon_data->animation_manager.initialize();
			weapon_data->moving_channel.initialize();
			weapon_data->jitter_channel.initialize();
			weapon_data->overlays_id.clear();
			weapon_data->ammunition_id.clear();
			weapon_data->pitch_and_turn_id.clear();
		}

		fp_weapon->overlay_interpolator.disable();
		fp_weapon->overlay_interpolator.set_interpolation_type(k_light_ease_in_out_interpolation);
	}
}

void first_person_weapons_dispose_from_old_map(void)
{
	first_person_weapons_reset();
}

void first_person_weapons_reset(void)
{
	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		first_person_weapon_detach_unit(user_index);
	}
}

void first_person_weapons_reset_animations(void)
{
	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);

		for (long weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
		{
			first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);

			weapon_data->animation_manager.update_animation_channel_on_graph_change(
				&weapon_data->moving_channel,
				_string_id_current,
				_string_id_current);
			weapon_data->animation_manager.update_animation_channel_on_graph_change(
				&weapon_data->jitter_channel,
				_string_id_current,
				_string_id_current);
			weapon_data->overlays_id = weapon_data->animation_manager.find_parallel_impulse_animation_id(
				_string_id_current,
				_string_id_current,
				_string_id_overlays);
			weapon_data->ammunition_id = weapon_data->animation_manager.find_parallel_impulse_animation_id(
				_string_id_current,
				_string_id_current,
				_string_id_ammunition);
			weapon_data->pitch_and_turn_id = weapon_data->animation_manager.find_parallel_impulse_animation_id(
				_string_id_current,
				_string_id_current,
				_string_id_pitch_and_turn);

			first_person_weapon_switch_weapons(user_index, weapon_slot);
		}
	}
}

long first_person_weapon_get_user_index(long weapon_index)
{
	long user_index;
	long found_user_index = NONE;

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
		for (long weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
		{
			first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);
			if (weapon_index == weapon_data->weapon_index)
			{
				found_user_index = user_index;
				break;
			}
		}
	}

	return found_user_index;
}

real_matrix4x3 const *first_person_weapon_get_camera_relative_node_matrix(
	long user_index,
	long weapon_index,
	short node_index)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	long weapon_slot = first_person_weapon_get_weapon_slot(user_index, weapon_index);
	first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);
#ifdef DEBUG
	short node_count = weapon_data->animation_manager.get_node_count();
#endif

	match_assert(THIS_FILE, 1245, node_index>=0 && node_index<node_count);
	match_assert(THIS_FILE, 1248, node_index>=0 && node_index<MAXIMUM_NODES_PER_FIRST_PERSON_MODEL);
	return &weapon_data->node_matrices[node_index];
}

void first_person_weapon_get_worldspace_node_matrix(
	long user_index,
	long weapon_index,
	short node_index,
	real_matrix4x3 *node_matrix)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	long weapon_slot = first_person_weapon_get_weapon_slot(user_index, weapon_index);
	first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);
#ifdef DEBUG
	short node_count = weapon_data->animation_manager.get_node_count();
#endif

	match_assert(THIS_FILE, 1264, node_index>=0 && node_index<node_count);
	match_assert(THIS_FILE, 1267, node_index>=0 && node_index<MAXIMUM_NODES_PER_FIRST_PERSON_MODEL);
	match_assert(THIS_FILE, 1268, node_matrix);
	matrix4x3_multiply(&first_person_weapon->estimated_root_matrix, &weapon_data->node_matrices[node_index], node_matrix);
}

void first_person_weapon_apply_camera_effect(long user_index, real_matrix4x3 *camera_offset_matrix)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	if (first_person_weapon->camera_control_node != NONE && TEST_BIT(first_person_weapon->flags, _first_person_camera_matrix_ready_bit))
	{
		real_matrix4x3 interpolated;
		real_matrix4x3 const *offset = &first_person_weapon->camera_control_offset_matrix;
		if (halo_frame_interpolator_get_position(user_index, 1, &interpolated))
		{
			offset = &interpolated;
		}
		matrix4x3_multiply(camera_offset_matrix, offset, camera_offset_matrix);
	}
}

void first_person_weapons_handle_deleted_object(long object_index)
{
	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
		for (long weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
		{
			if (first_person_weapon->weapon[weapon_slot].weapon_index == object_index)
			{
				first_person_weapon_switch_weapons(user_index, weapon_slot);
			}
		}

		match_assert(THIS_FILE, 1320, first_person_weapon->unit_index!=object_index);
	}
}

first_person_weapon *first_person_weapon_get(long user_index)
{
	match_assert(THIS_FILE, 1331, user_index>=0 && user_index<k_number_of_users);
	return &first_person_weapons[user_index];
}

long first_person_weapon_get_weapon_slot(long user_index, long weapon_index)
{
	long found_weapon_slot = NONE;

	if (user_index != NONE)
	{
		struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
		for (long weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
		{
			first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);
			if (weapon_data->weapon_index == weapon_index)
			{
				found_weapon_slot = weapon_slot;
				break;
			}
		}
	}

	return found_weapon_slot;
}

void first_person_weapon_new_unit(long user_index, long unit_index, e_player_character_type character_type)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	if (first_person_weapon->unit_index != unit_index)
	{
		long weapon_slot;

		for (weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
		{
			first_person_weapon_set_visibility(user_index, weapon_slot, false);
		}

		SET_BIT(first_person_weapon->flags, _first_person_facing_valid_bit, false);
		first_person_weapon->unit_index = unit_index;
		first_person_weapon->player_character_type = character_type;

		for (weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
		{
			first_person_weapon_switch_weapons(user_index, weapon_slot);
		}
	}
}

void first_person_weapon_set_visibility(long user_index, long weapon_slot, bool visible)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);

	if (visible != TEST_BIT(weapon_data->flags, _weapon_visible_bit))
	{
		if (visible)
		{
			match_assert(THIS_FILE, 2843, weapon_data->weapon_index!=NONE);
		}
		SET_BIT(weapon_data->flags, _weapon_visible_bit, visible);
	}
}

void first_person_weapon_set_weapon(long user_index, long weapon_slot, long weapon_index)
{
	first_person_weapon *fp_weapon = first_person_weapon_get(user_index);
	first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(fp_weapon, weapon_slot);

	if (weapon_index != weapon_data->weapon_index)
	{
		if (weapon_data->weapon_index != NONE)
		{
			effects_notify_first_person(user_index, weapon_data->weapon_index, false);
		}
		weapon_data->weapon_index = weapon_index;
		if (weapon_data->weapon_index != NONE)
		{
			effects_notify_first_person(user_index, weapon_data->weapon_index, true);
		}
	}
}

void first_person_weapon_predict(long user_index, long weapon_slot)
{
	first_person_weapon *fp_weapon = first_person_weapon_get(user_index);
	first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(fp_weapon, weapon_slot);

	if (weapon_data->weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_data->weapon_index);
		weapon_definition *definition = weapon_definition_get(weapon->definition_index);
		predicted_resources_precache_all(&definition->weapon.predicted_resources);
	}
	weapon_data->ticks_until_predict = k_first_person_predict_ticks;
}
