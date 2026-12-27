#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_channel.h"
#include "animations/animation_compute_orientations.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/animation_interpolation.h"
#include "animations/animation_manager.h"
#include "cache/animation_cache.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "objects/damage.h"
#include "objects/objects.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\animations\\animation_manager.cpp"

enum
{
	k_ignore_event_flags = FLAG(_animation_playback_ignore_frame_events_bit)
		| FLAG(_animation_playback_ignore_sound_events_bit)
		| FLAG(_animation_playback_ignore_effect_events_bit)
};

#define ANALOG_SCALE_FULLY_OFF 0.0001f

/* the codecs of the game write orientations with SSE */
#ifdef _XBOX
#define ALIGNED_REAL_ORIENTATION __declspec(align(16)) real_orientation
#else
#define ALIGNED_REAL_ORIENTATION real_orientation
#endif
#define ANALOG_SCALE_FULLY_ON (1.0f - ANALOG_SCALE_FULLY_OFF)

/* ---------- globals */

static short damage_part_parents[NUMBER_OF_DAMAGE_PARTS] =
{
	_damage_part_head,
	_damage_part_gut,
	_damage_part_chest,
	_damage_part_chest,
	_damage_part_left_shoulder,
	_damage_part_gut,
	_damage_part_left_leg,
	_damage_part_chest,
	_damage_part_right_shoulder,
	_damage_part_gut,
	_damage_part_right_leg
};

static short const damage_direction_alternates[NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS] =
{
	_animation_damage_direction_left,
	_animation_damage_direction_back,
	_animation_damage_direction_front,
	_animation_damage_direction_right
};

bool enable_analog_movement = true;
bool enable_transition_animations = true;

static s_matched_animation_state matched_blending_states[4] =
{
	{ _string_id_move_front, _string_id_walk_front },
	{ _string_id_move_back, _string_id_walk_back },
	{ _string_id_move_left, _string_id_walk_left },
	{ _string_id_move_right, _string_id_walk_right }
};

/* ---------- code */

string_id find_matched_state(string_id state, s_matched_animation_state *list, long pairs)
{
	for (long i = 0; i < pairs; i++)
	{
		if (state == list[i].state_a)
		{
			return list[i].state_b;
		}
	}

	return _string_id_invalid;
}

c_animation_manager::c_animation_manager()
{
	initialize();
}

void c_animation_manager::initialize()
{
	for (long channel_index = 0; channel_index < NUMBER_OF_ANIMATION_MANAGER_CHANNELS; channel_index++)
	{
		m_animation_channel[channel_index].initialize();
	}

	m_flags = 0;
	m_internal_flags = 0;
	m_graph_tag_index = NONE;
	m_animation_node_interpolator.disable();
	m_analog_blend_interpolator.disable();
	m_goal_settings.mode = _string_id_invalid;
	m_goal_settings.state = _string_id_invalid;
	m_goal_settings.weapon_class = _string_id_invalid;
	m_goal_settings.weapon_type = _string_id_invalid;
	m_analog_scale = 0.0f;
}

c_animation_manager::c_animation_manager(c_animation_manager const &source) :
	m_analog_blend_interpolator(source.m_analog_blend_interpolator),
	m_animation_node_interpolator(source.m_animation_node_interpolator)
{
	m_graph_tag_index = source.m_graph_tag_index;
	m_flags = source.m_flags;
	m_internal_flags = source.m_internal_flags;
	m_goal_settings = source.m_goal_settings;
	m_goal_settings.weapon_class = source.m_goal_settings.weapon_class;
	m_goal_settings.weapon_type = source.m_goal_settings.weapon_type;
	m_analog_scale = source.m_analog_scale;

	for (long channel_index = 0; channel_index < NUMBER_OF_ANIMATION_MANAGER_CHANNELS; channel_index++)
	{
		m_animation_channel[channel_index] = source.m_animation_channel[channel_index];
	}
}

c_animation_manager &c_animation_manager::operator=(c_animation_manager const &source)
{
	m_flags = source.m_flags;
	m_animation_node_interpolator = source.m_animation_node_interpolator;
	m_analog_blend_interpolator = source.m_analog_blend_interpolator;
	m_goal_settings = source.m_goal_settings;
	m_graph_tag_index = source.m_graph_tag_index;
	m_goal_settings.weapon_class = source.m_goal_settings.weapon_class;
	m_goal_settings.weapon_type = source.m_goal_settings.weapon_type;
	m_analog_scale = source.m_analog_scale;
	m_internal_flags = source.m_internal_flags;

	for (long channel_index = 0; channel_index < NUMBER_OF_ANIMATION_MANAGER_CHANNELS; channel_index++)
	{
		m_animation_channel[channel_index] = source.m_animation_channel[channel_index];
	}

	return *this;
}

c_animation_manager::~c_animation_manager()
{
}

bool c_animation_manager::validate_graph(long graph_index, long model_index)
{
	bool result = false;

	if (graph_index != NONE && model_index != NONE)
	{
		c_model_animation_graph const *graph = c_model_animation_graph::get(graph_index);
		s_model_definition const *model = (s_model_definition const *)tag_get(MODEL_DEFINITION_TAG, model_index);

		result = graph->get_node_count() == model->runtime_nodes.count;
	}

	return result;
}

bool c_animation_manager::validate_weapon(string_id weapon_class_name, string_id weapon_type_name) const
{
	return find_goal(_string_id_current, weapon_class_name, weapon_type_name, _string_id_current, FLAG(_allow_default_state_bit));
}

void c_animation_manager::animation_get_root_matrix(c_animation_id animation_id, real animation_time, render_model_definition const *model, real_matrix4x3 *matrix) const
{
	ALIGNED_REAL_ORIENTATION frame_orientation = *global_identity_orientation;

	animation_get_root_orientation(animation_id, animation_time, model, &frame_orientation);
	matrix4x3_from_point_and_quaternion(matrix, &frame_orientation.translation, &frame_orientation.rotation);
}

void c_animation_manager::animation_get_root_velocity(c_animation_id animation_id, real animation_time, real playback_speed, render_model_definition const *model, real_vector3d *velocity) const
{
	real const seconds_per_frame = 1.0f / k_animation_frames_per_second;

	match_assert(THIS_FILE, 1286, animation_time>=0.0f);

	animation_time = MAX(animation_time, seconds_per_frame);

	ALIGNED_REAL_ORIENTATION frame_orientation_a = *global_identity_orientation;
	ALIGNED_REAL_ORIENTATION frame_orientation_b = *global_identity_orientation;

	animation_get_root_orientation(animation_id, animation_time - seconds_per_frame, model, &frame_orientation_a);
	animation_get_root_orientation(animation_id, animation_time, model, &frame_orientation_b);
	vector_from_points3d(&frame_orientation_a.translation, &frame_orientation_b.translation, velocity);
	scale_vector3d(velocity, k_animation_frames_per_second * playback_speed, velocity);
}

real c_animation_manager::get_state_animation_time() const
{
	real animation_time = 0.0f;

	if (m_animation_channel[k_state_channel].valid())
	{
		animation_time = m_animation_channel[k_state_channel].get_animation_time();
	}

	return animation_time;
}

real c_animation_manager::get_state_animation_duration() const
{
	real duration = 0.0f;

	if (m_animation_channel[k_state_channel].valid())
	{
		duration = m_animation_channel[k_state_channel].get_animation_duration();
	}

	return duration;
}

void c_animation_manager::set_state_animation_time(real animation_time)
{
	if (m_animation_channel[k_state_channel].valid())
	{
		m_animation_channel[k_state_channel].set_animation_time(animation_time);
	}
}

c_animation_id c_animation_manager::locate_blend_animation(string_id dest_mode_name, string_id dest_weapon_class, string_id dest_weapon_type, string_id dest_state_name, string_id *blend_state_name)
{
	match_assert(THIS_FILE, 1700, blend_state_name);

	c_animation_id result;
	string_id blend_mode_to_find = find_matched_state(dest_state_name, matched_blending_states, NUMBEROF(matched_blending_states));

	*blend_state_name = _string_id_invalid;

	if (enable_analog_movement && blend_mode_to_find != NONE)
	{
		s_animation_settings filtered_settings;
		s_animation_settings actual_settings;
		c_animation_id blend_animation_id;

		if (internal_validate_goal_state(dest_mode_name, dest_weapon_class, dest_weapon_type, blend_mode_to_find, 0, &filtered_settings, &actual_settings, &result))
		{
			*blend_state_name = blend_mode_to_find;
		}
		else
		{
			result.clear();
		}
	}

	return result;
}
