#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/animation_id.h"
#include "animations/animation_search_path_iterator.h"
#ifdef TAG_BUILD
#include "animations/animation_compute_orientations.h"
#include "animations/codecs/animation_codecs.h"
#include "animations/codecs/compression_tools.h"
#endif
#include "animations/codecs/quantized_data_types.h"
#ifdef TAG_BUILD
#include "architect/h2alang/h2alang.h"
#endif
#include "cache/animation_cache.h"
#include "cache/cache_files.h"
#ifdef TAG_BUILD
#include "geometry/geometry_block.h"
#endif
#include "cseries/cseries_errors.h"
#ifdef TAG_BUILD
#include "cseries/debug_memory.h"
#endif
#include "cseries/profile.h"
#ifdef TAG_BUILD
#include "math/integer_math.h"
#endif
#include "math/random_math.h"
#include "math/real_math.h"
#ifdef TAG_BUILD
#include "memory/array.h"
#include "memory/static_arrays.h"
#endif
#include "models/render_model_definitions.h"
#ifdef TAG_BUILD
#include "tag_files/files.h"
#endif
#include "tag_files/string_ids.h"
#ifdef TAG_BUILD
#include "tag_files/tag_field_scan.h"
#endif
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef TAG_BUILD
#include "toolbox/tag_helpers.h"
#endif

#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\animations\\animation_definitions.cpp"

#ifdef TAG_BUILD

enum
{
	k_current_animation_codec_pack = 6,
	k_animation_alignment = 16,
	k_animation_alignment_mask = k_animation_alignment - 1,
	k_maximum_shared_animation_block_size = 0x8000,
	k_max_error_string_length = 131072
};

#endif // TAG_BUILD

/* ---------- macros */

#define NODE_FLAGS_SIZE_IN_BYTES(node_count) (BIT_VECTOR_SIZE_IN_LONGS(node_count) * sizeof(unsigned long) * k_total_orientation_components)

/* ---------- types */

#ifdef TAG_BUILD

struct string_list
{
	long count;
	char const **strings;
};

struct animation_graph_node_v0
{
	c_old_string_id name;
	short next_sibling_node_index;
	short first_child_node_index;
	short parent_node_index;
	short pad;
	unsigned long flags;
	real_vector3d base_vector;
	real range;
	real z_pos;
};

struct s_effect_event_v0
{
	short effect_index;
	short frame_index;
	string_id marker_name;
};

struct s_object_space_node_data_v0
{
	short node_index;
	word component_flags;
	real_orientation orientation;
};

struct model_animation_v0
{
	string_id name;
	char animation_type;
	char frame_info_type;
	char blend_screen_index;
	byte node_count;
	short frame_count;
	short frame_size;
	unsigned long node_list_checksum;
	word pad;
	word playback_flags;
	byte internal_flags;
	byte production_flags;
	byte static_node_flags_data_size;
	byte animated_node_flags_data_size;
	real weight;
	short loop_frame_index;
	short maximum_random_start_frame_index;
	short next_animation_index;
	char desired_compression_setting;
	char current_compression_setting;
	long unused_a[3];
	long unused_b[3];
	long unused_c[3];
	short movement_data_size;
	short default_data_size;
	long uncompressed_data_size;
	long compressed_data_size;
	tag_data animation_tag_data;
	tag_block frame_events; /* s_frame_event */
	tag_block sound_events; /* s_sound_event */
	unsigned long production_checksum;
};

struct model_animation_v1
{
	string_id name;
	unsigned long node_list_checksum;
	unsigned long production_checksum;
	char animation_type;
	char frame_info_type;
	char blend_screen_index;
	byte node_count;
	short frame_count;
	byte internal_flags;
	byte production_flags;
	word playback_flags;
	char desired_compression_setting;
	char current_compression_setting;
	real weight;
	short loop_frame_index;
	short maximum_random_start_frame_index;
	short runtime_parent_animation_index;
	short next_animation_index;
	tag_data animation_tag_data;
	tag_block frame_events; /* s_frame_event */
	tag_block sound_events; /* s_sound_event */
	c_animation_data_sizes data_sizes;
	unsigned long import_checksum;
};

struct model_animation_v2
{
	string_id name;
	unsigned long node_list_checksum;
	unsigned long production_checksum;
	unsigned long import_checksum;
	char animation_type;
	char frame_info_type;
	char blend_screen_index;
	byte node_count;
	short frame_count;
	byte internal_flags;
	byte production_flags;
	word playback_flags;
	char desired_compression_setting;
	char current_compression_setting;
	real weight;
	short loop_frame_index;
	short maximum_random_start_frame_index;
	short runtime_parent_animation_index;
	short next_animation_index;
	tag_data animation_tag_data;
	c_animation_data_sizes data_sizes;
	tag_block frame_events; /* s_frame_event */
	tag_block sound_events; /* s_sound_event */
	tag_block effect_events; /* s_effect_event */
	tag_block object_space_nodes; /* s_object_space_node_data_v0 */
};

struct model_animation_v3
{
	string_id name;
	unsigned long node_list_checksum;
	unsigned long production_checksum;
	unsigned long import_checksum;
	char animation_type;
	char frame_info_type;
	char blend_screen_index;
	byte node_count;
	short frame_count;
	byte internal_flags;
	byte production_flags;
	word playback_flags;
	char desired_compression_setting;
	char current_compression_setting;
	real weight;
	long parent_graph_index;
	short parent_graph_block_index;
	word parent_graph_block_offset;
	short parent_graph_starting_index;
	short private_loop_frame_index;
	short runtime_parent_animation_index;
	short next_animation_index;
	tag_data animation_tag_data;
	c_animation_data_sizes data_sizes;
	tag_block frame_events; /* s_frame_event */
	tag_block sound_events; /* s_sound_event */
	tag_block effect_events; /* s_effect_event */
	tag_block object_space_nodes; /* s_object_space_node_data */
};

struct model_animation_v4
{
	string_id name;
	unsigned long node_list_checksum;
	unsigned long production_checksum;
	unsigned long import_checksum;
	char animation_type;
	char frame_info_type;
	char blend_screen_index;
	byte node_count;
	short frame_count;
	byte internal_flags;
	byte production_flags;
	word playback_flags;
	char desired_compression_setting;
	char current_compression_setting;
	real weight;
	long parent_graph_index;
	long parent_graph_block_index;
	long parent_graph_block_offset;
	short parent_graph_starting_index;
	short private_loop_frame_index;
	short runtime_parent_animation_index;
	short next_animation_index;
	tag_data animation_tag_data;
	c_animation_data_sizes data_sizes;
	tag_block frame_events; /* s_frame_event */
	tag_block sound_events; /* s_sound_event */
	tag_block effect_events; /* s_effect_event */
	tag_block object_space_nodes; /* s_object_space_node_data */
};

class c_animation_graph_resources_v0
{
public:
	tag_reference parent_tag_reference;
	tag_block node_list; /* animation_graph_node */
	long pad;
	tag_block sound_references; /* animation_graph_sound_reference */
	tag_block blend_screens; /* s_animation_blend_screen */
	tag_block animations; /* c_model_animation */
	word flags;
	short compression_codec_version;
	long unused[8];
};

class c_animation_graph_resources_v1
{
public:
	tag_reference parent_tag_reference;
	byte inheritance_flags;
	byte flags;
	short compression_codec_version;
	tag_block node_list; /* animation_graph_node */
	tag_block sound_references; /* animation_graph_sound_reference */
	tag_block blend_screens; /* s_animation_blend_screen */
	tag_block animations; /* c_model_animation */
};

#endif // TAG_BUILD

/* ---------- prototypes */

#ifdef TAG_BUILD
static long align_animation_data_offset(long offset);
#endif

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

#ifdef TAG_BUILD

static char const *variation_suffix = ":var";
static char const *reversed_variation_suffix = "rav:";

extern bool g_cache_file_build_in_progress;
extern tag_reference_definition global_effect_reference;
extern tag_reference_definition global_sound_reference;

static char const *animation_damage_region_names[k_total_damage_regions] =
{
	"gut",
	"chest",
	"head",
	"l_arm",
	"l_hand",
	"l_leg",
	"l_foot",
	"r_arm",
	"r_hand",
	"r_leg",
	"r_foot"
};
static string_list animation_damage_region_list = { k_total_damage_regions, animation_damage_region_names };

static char const *animation_damage_direction_names[k_total_damage_directions] =
{
	"front",
	"left",
	"right",
	"back"
};
static string_list animation_damage_direction_list = { k_total_damage_directions, animation_damage_direction_names };

/* ---------- tag definitions */

extern tag_block_definition animation_graph_node_block;
extern tag_block_definition animation_pool_block;

static TAG_DATA_DEFINITION(animation_data_definition, 0, 0, k_max_animation_data_size, NULL, NULL);

static TAG_DATA_DEFINITION(aligned_animation_data_definition, 0, 4, k_max_animation_data_size, NULL, NULL);

TAG_REFERENCE_DEFINITION(global_animation_graph_reference, MODEL_ANIMATION_GRAPH_TAG);

/* the button beside an animation in guerilla: the game that is connected plays the animation */

void c_model_animation::clear()
{
	name = (string_id)NONE;
	animation_type = NONE;
	frame_info_type = NONE;
	blend_screen_index = NONE;
	frame_count = 0;
	node_list_checksum = 0;
	node_count = (byte)NONE;
	playback_flags = 0;
	internal_flags = 0;
	production_flags = 0;
	runtime_parent_animation_index = NONE;
	weight = 0.0f;
	next_animation_index = NONE;
	private_loop_frame_index = 0;
	desired_compression_setting = _animation_compression_best_score;
	current_compression_setting = _animation_compression_best_score;
	csmemset(&data_sizes, 0, sizeof(data_sizes));
	tag_data_resize(&animation_tag_data, 0);
	tag_block_resize(&frame_events, 0);
	tag_block_resize(&sound_events, 0);
	tag_block_resize(&effect_events, 0);
	tag_block_resize(&object_space_nodes, 0);
	import_checksum = 0;
}

#endif // TAG_BUILD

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

#ifdef TAG_BUILD

/* "name", "name:var1" and "name:var2" are variations of each other */

/* the weight of a variation becomes the upper end of its part of 0 to 1 */

/* The game searches the blocks of a cache file by the value of the string_id. In a tag they are sorted by name, with "any" in front. */

/* finds the nodes of the parent in this graph */

/* which class each weapon belongs to */

/* the animations of an element that comes from the parent are in the next graph of the inheritance list */

/* adds the elements whose names the destination does not have */

/* the name of the index in the block is element_index */
#define DELETE_ELEMENTS_NOT_USED_ON_PLAYER(element_index, block, type, animation_id) \
	{ \
		element_index = 0; \
		while (element_index < (block)->count) \
		{ \
			type const *element = TAG_BLOCK_GET_ELEMENT(block, element_index, type); \
			c_model_animation const *animation = get_animation(animation_id); \
			if (animation && TEST_BIT(animation->production_flags, _animation_do_not_inherit_for_player_graphs_bit)) \
			{ \
				tag_block_delete_element(block, element_index); \
			} \
			else \
			{ \
				element_index++; \
			} \
		} \
	}

/* sets or clears the mark of an animation and its variations; for for_each_animation_id() */

/* for for_each_animation_id(): the indices behind an animation that goes away */

/* also those that are equal to one before them */

/* The original never returns true: it combines with "and", and begins with false. */

#endif // TAG_BUILD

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

#ifdef TAG_BUILD

/* takes the values of each node together, turns them so that they do not jump, and writes them with the header of the codec */

/* The parts of the data had another order before codec pack 5, and the codecs of the default data need 12 more bytes for their header. */

#endif // TAG_BUILD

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

/* the animations are no longer loaded from the disk while the game runs, only these functions are left of that */
