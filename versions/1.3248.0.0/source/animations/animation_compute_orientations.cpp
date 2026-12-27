#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include <wchar.h> /* only for the number of its declarations: it decides the registers in some functions */
#include "text/draw_string.h" /* only for the number of its declarations: it decides the registers in some functions */
#include "animations/animation_compute_orientations.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/codecs/animation_codecs.h"
#include "animations/codecs/compression_tools.h"
#include "cseries/profile.h"
#include "math/color_math.h" /* nothing here uses it, but halo2.exe has the number of declarations that it brings */
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"

#include <xmmintrin.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\animations\\animation_compute_orientations.cpp"

enum
{
	CACHE_LINE_SIZE = 32,
	MAXIMUM_PREFETCH_SIZE = 1024
};

/* ---------- prototypes */

void internal_compute_node_orientations(c_model_animation_graph const *graph, c_model_animation const *animation, c_animation_data const *animation_data, long total_nodes, real frame_time, real weight, s_animation_inheritence const *node_remap_data, c_static_flags<k_max_nodes_per_animation> const *destination_node_mask, real_orientation *orientation_list, bool subframe_accurate, bool dual_frame, real dual_frame_time, real dual_blend_rate);
void internal_compute_node_orientations_using_codec();
bool build_object_space_correction_data(c_model_animation_graph const *graph, c_model_animation const *animation, s_animation_inheritence const *node_remap_data, long destination_node_count, real_orientation *orientation_list);
__forceinline bool remap_node_node_orientation_index(long node_index, long *remapped_node_index);
template<long BLEND_METHOD>
void internal_setup_remapping_template_param();
template<long BLEND_METHOD, long REMAP_NODES, bool DESTINATION_MASK, bool DUAL_FRAME>
void compute_node_orientations_template();
template<long BLEND_METHOD>
__forceinline void blend_rotation_into_output_buffer(real_orientation *output, long node_index);
template<long BLEND_METHOD, bool SCALE_ROOT_TRANSLATION>
void blend_translation_into_output_buffer(real_orientation *output, long source_node_index, long node_index);
template<long BLEND_METHOD>
void blend_scale_into_output_buffer(real_orientation *output, long node_index);

/* ---------- globals */

static ORIENTATION_ALIGN real_orientation g_correction_orientations[k_max_nodes_per_animation];
static ORIENTATION_ALIGN real_orientation g_dual_orientation;
static ORIENTATION_ALIGN real_orientation g_orientation;

s_compute_node_orientation_settings g_settings;
s_compute_node_orientations_workspace g_workspace;

static c_static_flags<k_max_nodes_per_animation> g_node_mask; /* unused */
static c_static_flags<k_max_nodes_per_animation> g_correction_rotation_mask;
static c_static_flags<k_max_nodes_per_animation> g_correction_translation_mask;
static c_static_flags<k_max_nodes_per_animation> g_correction_scale_mask;
static c_static_flags<k_max_nodes_per_animation> g_combined_node_mask;

/* ---------- code */

__forceinline bool remap_node_node_orientation_index(long node_index, long *remapped_node_index);

c_static_flags<k_max_nodes_per_animation> const *combine_node_flag_masks(c_static_flags<k_max_nodes_per_animation> const *node_process_mask_0, c_static_flags<k_max_nodes_per_animation> const *node_process_mask_1);

template<long BLEND_METHOD>
__forceinline void blend_rotation_into_output_buffer(real_orientation *output, long node_index);

template<long BLEND_METHOD, bool SCALE_ROOT_TRANSLATION>
void blend_translation_into_output_buffer(real_orientation *output, long source_node_index, long node_index);

template<long BLEND_METHOD>
void blend_scale_into_output_buffer(real_orientation *output, long node_index);

template<long BLEND_METHOD, long REMAP_NODES, bool DESTINATION_MASK, bool DUAL_FRAME>
void compute_node_orientations_template();

template<long BLEND_METHOD, long REMAP_NODES, bool DESTINATION_MASK>
void internal_setup_subframe_accurate_template_param();

template<long BLEND_METHOD, long REMAP_NODES>
void internal_setup_destination_mask_template_param();

template<long BLEND_METHOD>
void internal_setup_remapping_template_param();

void internal_compute_node_orientations_using_codec();

void internal_compute_node_orientations(c_model_animation_graph const *graph, c_model_animation const *animation, c_animation_data const *animation_data, long total_nodes, real frame_time, real weight, s_animation_inheritence const *node_remap_data, c_static_flags<k_max_nodes_per_animation> const *destination_node_mask, real_orientation *orientation_list, bool subframe_accurate, bool dual_frame, real dual_frame_time, real dual_blend_rate);

void compute_node_orientations(c_model_animation_graph const *graph, c_animation_id animation_id, long total_nodes, real frame_time, real weight, s_animation_inheritence const *node_remap_data, c_static_flags<k_max_nodes_per_animation> const *destination_node_mask, real_orientation *orientation_list, bool subframe_accurate)
{
	match_assert(THIS_FILE, 1050, graph);
	match_assert(THIS_FILE, 1051, animation_id.valid());
	match_assert(THIS_FILE, 1052, orientation_list);

	c_model_animation const *animation = graph->get_animation(animation_id);
	c_animation_data animation_data;
	graph->get_animation_data(animation_id, &animation_data);

	byte const *address = animation_data.base_address();
	byte const *data_limit = address + MIN(animation_data.total_size(), MAXIMUM_PREFETCH_SIZE);
	while (address < data_limit)
	{
		sse_prefetch(address);
		address += CACHE_LINE_SIZE;
	}

	internal_compute_node_orientations(graph, animation, &animation_data, total_nodes, frame_time, weight, node_remap_data, destination_node_mask, orientation_list, subframe_accurate, false, 0.0f, 0.0f);
}

void compute_node_orientations_from_blend_screen(c_model_animation_graph const *graph, c_animation_id animation_id, long total_nodes, real yaw, real pitch, animation_aiming_screen_bounds const *const blend_screen, real weight, s_animation_inheritence const *node_remap_data, c_static_flags<k_max_nodes_per_animation> const *destination_node_mask, real_orientation *orientation_list)
{
	match_assert(THIS_FILE, 1109, graph);
	match_assert(THIS_FILE, 1110, animation_id.valid());
	match_assert(THIS_FILE, 1111, orientation_list);

	c_model_animation const *animation = graph->get_animation(animation_id);
	c_animation_data animation_data;
	graph->get_animation_data(animation_id, &animation_data);

	long yaw_frame_count = blend_screen->positive_yaw_frame_count + blend_screen->negative_yaw_frame_count + 1;
	long pitch_frame_count = blend_screen->positive_pitch_frame_count + blend_screen->negative_pitch_frame_count + 1;

	real yaw_delta = yaw < 0.0f ? blend_screen->negative_yaw_delta : blend_screen->positive_yaw_delta;
	real real_yaw_index = yaw_delta < k_real_epsilon ? 0.0f : yaw / yaw_delta;
	real_yaw_index = PIN(real_yaw_index, -blend_screen->negative_yaw_frame_count, blend_screen->positive_yaw_frame_count);
	real_yaw_index += blend_screen->negative_yaw_frame_count;

	real pitch_delta = pitch < 0.0f ? blend_screen->negative_pitch_delta : blend_screen->positive_pitch_delta;
	real real_pitch_index = pitch_delta < k_real_epsilon ? 0.0f : pitch / pitch_delta;
	real_pitch_index = PIN(real_pitch_index, -blend_screen->negative_pitch_frame_count, blend_screen->positive_pitch_frame_count);
	real_pitch_index += blend_screen->negative_pitch_frame_count;

	match_assert(THIS_FILE, 1134, (real_yaw_index >= 0.0f) && (real_yaw_index <= yaw_frame_count-1));
	match_assert(THIS_FILE, 1135, (real_pitch_index >= 0.0f) && (real_pitch_index <= pitch_frame_count-1));

	real floor_pitch_index = floorf(real_pitch_index);
	real ceil_pitch_index = ceilf(real_pitch_index);
	floor_pitch_index = PIN(floor_pitch_index, 0.0f, (real)(pitch_frame_count - 1));
	ceil_pitch_index = PIN(ceil_pitch_index, 0.0f, (real)(pitch_frame_count - 1));

	real frame_time_a = yaw_frame_count * floor_pitch_index + real_yaw_index;
	real frame_time_b = yaw_frame_count * ceil_pitch_index + real_yaw_index;
	real frame_time_a_scale = ceil_pitch_index - real_pitch_index;
	real frame_time_b_scale = real_pitch_index - floor_pitch_index;

	if (frame_time_b_scale < _real_epsilon)
	{
		internal_compute_node_orientations(graph, animation, &animation_data, total_nodes, frame_time_a, weight, node_remap_data, destination_node_mask, orientation_list, true, false, 0.0f, 0.0f);
	}
	else if (frame_time_a_scale < _real_epsilon)
	{
		internal_compute_node_orientations(graph, animation, &animation_data, total_nodes, frame_time_b, weight, node_remap_data, destination_node_mask, orientation_list, true, false, 0.0f, 0.0f);
	}
	else
	{
		internal_compute_node_orientations(graph, animation, &animation_data, total_nodes, frame_time_a, weight, node_remap_data, destination_node_mask, orientation_list, true, true, frame_time_b, frame_time_b_scale);
	}
}

void compute_node_orientations_at_fractional_time(c_model_animation_graph const *graph, c_animation_id animation_id, long total_nodes, real fractional_time, real weight, s_animation_inheritence const *node_remap_data, c_static_flags<k_max_nodes_per_animation> const *destination_node_mask, real_orientation *orientation_list)
{
	match_assert(THIS_FILE, 1261, graph);
	match_assert(THIS_FILE, 1262, animation_id.valid());
	match_assert(THIS_FILE, 1263, orientation_list);

	c_model_animation const *animation = graph->get_animation(animation_id);
	c_animation_data animation_data;
	graph->get_animation_data(animation_id, &animation_data);
	real frame_time = animation->get_frame_time_from_fractional_time(fractional_time);

	internal_compute_node_orientations(graph, animation, &animation_data, total_nodes, frame_time, weight, node_remap_data, destination_node_mask, orientation_list, true, false, 0.0f, 0.0f);
}

void compute_base_node_orientations_from_buffer(c_model_animation const *animation, c_animation_data const *animation_data, s_animation_codec_header const *data_header, unsigned long frame_index, unsigned long total_orientations, real_orientation *orientation_list);

void compute_default_node_orientations_from_buffer(c_model_animation const *animation, c_animation_data const *animation_data, s_animation_codec_header const *data_header, unsigned long frame_index, unsigned long total_orientations, real_orientation *orientation_list);

bool build_object_space_correction_data(c_model_animation_graph const *graph, c_model_animation const *animation, s_animation_inheritence const *node_remap_data, long destination_node_count, real_orientation *orientation_list);
