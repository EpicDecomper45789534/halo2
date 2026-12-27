#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/animation_id.h"
#include "animations/animation_search_path_iterator.h"
#include "animations/codecs/quantized_data_types.h"
#include "cache/animation_cache.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\animations\\animation_definitions.cpp"

/* ---------- macros */

#define NODE_FLAGS_SIZE_IN_BYTES(node_count) (BIT_VECTOR_SIZE_IN_LONGS(node_count) * sizeof(unsigned long) * k_total_orientation_components)

/* ---------- globals */

string_id damage_type_string_id_list[NUMBER_OF_ANIMATION_DAMAGE_TYPES] =
{
	_string_id_s_ping,
	_string_id_h_ping,
	_string_id_s_kill,
	_string_id_h_kill
};

static profile_section profile_section_find_named_block_entry_with_size = { "find_named_block_entry_with_size", NONE, true };
static profile_section profile_section_get_local_animation_data = { "get_animation_data", NONE, true };
static profile_section profile_section_get_animation_data = { "get_animation_data", NONE, true };

/* ---------- code */

real c_model_animation::get_max_frame_time() const
{
	return frame_count - _real_epsilon;
}

real c_model_animation::get_frame_time_from_fractional_time(real fractional_time) const
{
	real time_limit = (frame_count - 1) + _real_epsilon;
	real frame_time = PIN(fractional_time * time_limit, 0.0f, time_limit);

	return frame_time;
}

bool c_model_animation::same_variation_family(c_model_animation const *animation) const
{
	return runtime_parent_animation_index != NONE && runtime_parent_animation_index == animation->runtime_parent_animation_index;
}

bool c_model_animation::member_of_variation_family() const
{
	return runtime_parent_animation_index != NONE || next_animation_index != NONE;
}

c_model_animation const *c_model_animation_graph::get_animation(c_animation_id animation_id) const
{
	c_model_animation const *result = NULL;

	if (animation_id.valid())
	{
		if (animation_id.subgraph() == NONE)
		{
			result = get_local_animation(animation_id.index());
		}
		else
		{
			c_model_animation_graph const *graph = get_inherited_graph(animation_id.subgraph());

			result = graph->get_local_animation(animation_id.index());
		}
	}

	return result;
}

c_model_animation const *c_model_animation_graph::get_animation_interface(c_animation_id animation_id) const
{
	return get_animation(animation_id);
}

/* The child node is mirrored and attached to the alternate parent. */

bool c_model_animation_graph::animation_is_part_of_a_variation_chain(c_animation_id animation_id) const
{
	bool result = false;

	if (animation_id.valid())
	{
		c_model_animation const *animation = get_animation(animation_id);

		result = animation->runtime_parent_animation_index != NONE || animation->next_animation_index != NONE;
	}

	return result;
}

c_animation_id c_model_animation_graph::find_top_of_variation_chain(c_animation_id animation_id) const
{
	c_animation_id result = animation_id;

	if (animation_is_part_of_a_variation_chain(animation_id))
	{
		c_model_animation const *animation = get_animation(animation_id);

		if (animation->runtime_parent_animation_index != NONE)
		{
			result.set_index(animation->runtime_parent_animation_index);
		}
	}

	return result;
}

void suspension_animation_iterator::clear()
{
	marker_name = _string_id_invalid;
	offset = 0.0f;
	extension_distance = 0.0f;
	compression_distance = 0.0f;
	suspension_index = NONE;
	animation_id.clear();
	subgraph = NONE;
	index = NONE;
}

void ik_point_iterator::clear()
{
	marker_name = _string_id_invalid;
	attach_to_marker_name = _string_id_invalid;
	index = NONE;
	pass = 0;
	mode_name = _string_id_invalid;
	weapon_class_name = _string_id_invalid;
}

byte const *c_model_animation_graph::get_animation_data_address(c_animation_id animation_id) const
{
	match_assert(THIS_FILE, 7519, animation_id.valid());

	c_model_animation_graph const *parent_graph = this;

	if (animation_id.subgraph() != NONE)
	{
		parent_graph = get_inherited_graph(animation_id.subgraph());
	}

	match_assert(THIS_FILE, 7526, parent_graph != NULL);

	return parent_graph->get_animation_data_address_from_local_animation(animation_id.index());
}

byte const *c_model_animation_graph::get_animation_data_address_from_local_animation(long local_index) const
{
	byte const *result = NULL;
	c_model_animation const *animation = get_local_animation(local_index);

	match_assert(THIS_FILE, 7537, animation);
	match_assert(THIS_FILE, 7558, animation->animation_tag_data.size != 0);

	result = (byte const *)tag_data_get_pointer(&animation->animation_tag_data, 0, 0);

	match_assert(THIS_FILE, 7562, result!=NULL);

	return result;
}

bool c_model_animation_graph::get_animation_starting_point(c_animation_id animation_id, real_orientation *orientation) const
{
	match_assert(THIS_FILE, 8074, orientation);
	match_assert(THIS_FILE, 8075, animation_id.valid());

	c_model_animation_graph const *graph;
	c_model_animation const *animation;
	real frame_time = 0.0f;

	get_graph_and_animation(animation_id, &graph, &animation);

	match_assert(THIS_FILE, 8081, graph);
	match_assert(THIS_FILE, 8082, animation);

	/* 2004 had the first orientations of all animations ready in the graph */
	compute_node_orientations(this, animation_id, 1, frame_time, 1.0f, get_node_remap_data_for_animation(NONE, animation_id), NULL, orientation, true);

	return true;
}

/* the animations are no longer loaded from the disk while the game runs, only these functions are left of that */
