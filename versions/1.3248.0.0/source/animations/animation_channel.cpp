#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_channel.h"
#include "animations/animation_compute_orientations.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/animation_manager.h"
#include "animations/codecs/animation_codecs.h"
#include "cseries/profile.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\animations\\animation_channel.cpp"

enum
{
	k_animation_start_delay_ticks = 2
};

/* ---------- globals */

unsigned long const k_animation_playback_default_flags =
	FLAG(_animation_playback_autoplay_bit) |
	FLAG(_animation_playback_loop_bit) |
	FLAG(_animation_playback_allow_random_start_bit) |
	FLAG(_animation_playback_allow_random_speed_bit) |
	FLAG(_animation_playback_allow_random_variation_bit) |
	FLAG(_animation_playback_random_variation_on_loop_bit);

unsigned long const k_animation_blend_screen_default_flags = 0;

unsigned long const k_animation_transition_default_flags =
	FLAG(_animation_playback_autoplay_bit) |
	FLAG(_animation_playback_allow_random_start_bit) |
	FLAG(_animation_playback_allow_random_variation_bit);

/* ---------- public code */

c_animation_channel::c_animation_channel()
{
	initialize();
}

void c_animation_channel::initialize()
{
	m_graph_index = NONE;
	m_animation_id.clear();
	m_frame_time = 0.0f;
	m_start_delay = 0;
	m_state_flags = 0;
	m_playback_flags = 0;
	m_playback_speed = 1.0f;
	m_event_flags = 0;
	m_future_event_flags = 0;
	m_impulse_name = _string_id_invalid;
	m_graph_location = NONE;
	m_subindex_a = NONE;
	m_subindex_b = NONE;
}

c_animation_channel::c_animation_channel(c_animation_channel const &channel) :
	m_graph_index(channel.m_graph_index),
	m_animation_id(channel.m_animation_id),
	m_impulse_name(channel.m_impulse_name),
	m_subindex_a(channel.m_subindex_a),
	m_subindex_b(channel.m_subindex_b),
	m_graph_location(channel.m_graph_location),
	m_start_delay(channel.m_start_delay),
	m_state_flags(channel.m_state_flags),
	m_playback_flags(channel.m_playback_flags),
	m_event_flags(channel.m_event_flags),
	m_future_event_flags(channel.m_future_event_flags),
	m_playback_speed(channel.m_playback_speed),
	m_frame_time(channel.m_frame_time)
{
}

c_animation_channel &c_animation_channel::operator=(c_animation_channel const &channel)
{
	m_impulse_name = channel.m_impulse_name;
	m_subindex_a = channel.m_subindex_a;
	m_subindex_b = channel.m_subindex_b;
	m_graph_location = channel.m_graph_location;
	m_graph_index = channel.m_graph_index;
	m_animation_id = channel.m_animation_id;
	m_frame_time = channel.m_frame_time;
	m_start_delay = channel.m_start_delay;
	m_state_flags = channel.m_state_flags;
	m_playback_flags = channel.m_playback_flags;
	m_playback_speed = channel.m_playback_speed;
	m_event_flags = channel.m_event_flags;
	m_future_event_flags = channel.m_future_event_flags;

	return *this;
}

c_animation_channel::~c_animation_channel()
{
	release_animation();
}

long c_animation_channel::get_total_graph_nodes() const
{
	long total_nodes = 0;
	c_model_animation_graph const *graph = get_graph();

	if (graph)
	{
		total_nodes = graph->get_node_count();
	}

	return total_nodes;
}

void c_animation_channel::release_animation()
{
	m_graph_index = NONE;
	m_animation_id.clear();
	m_impulse_name = _string_id_invalid;
	m_start_delay = 0;
}

void c_animation_channel::set_animation_time(real animation_time)
{
	set_frame_time(animation_time * k_animation_frames_per_second);
}

void c_animation_channel::pause_playback(bool pause_setting)
{
	if (autoplay_enabled())
	{
		SET_BIT(m_state_flags, _animation_state_paused_bit, pause_setting);
	}
}

animation_aiming_screen_bounds const *c_animation_channel::get_aiming_screen_bounds() const
{
	animation_aiming_screen_bounds const *result = NULL;

	if (m_animation_id.valid())
	{
		c_model_animation_graph const *graph = get_graph();
		result = graph->get_blend_screen_bounds(m_animation_id);
	}

	return result;
}

c_model_animation_graph const *c_animation_channel::get_graph() const
{
	c_model_animation_graph const *graph = c_model_animation_graph::get(m_graph_index);

	return graph;
}

c_model_animation_graph const *c_animation_channel::get_subgraph() const
{
	c_model_animation_graph const *graph = get_graph();
	short subgraph_index = m_animation_id.subgraph();

	if (subgraph_index != NONE)
	{
		graph = graph->get_inherited_graph(subgraph_index);
	}

	return graph;
}

void c_animation_channel::apply_node_orientations(render_model_definition const *model, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientations_count, real_orientation *out_node_orientations, void (*profile_callback)(long, c_model_animation_graph const *, c_animation_id, unsigned long const *, real), long profile_user_data)
{
	apply_weighted_node_orientations(model, 1.0f, node_mask, node_orientations_count, out_node_orientations, profile_callback, profile_user_data);
}
