#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_compression_stats.h"
#include "animations/animation_compute_orientations.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/codecs/animation_codecs.h"
#include "animations/codecs/fullframe_codec_template.h"
#include "animations/codecs/keyframe_codec_template.h"
#include "animations/codecs/uncompressed_animated_data_codec.h"
#include "animations/codecs/uncompressed_static_data_codec.h"
#include "math/integer_math.h"
#include "memory/array.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\animations\\codecs\\animation_codecs.cpp"

/* ---------- types */

typedef c_fullframe_codec_template<c_quantized_quaternion_8byte, c_raw_data_wrapper<real_point3d>, c_raw_data_wrapper<real> > c_quantized_rotation_codec;
typedef c_fullframe_codec_template<c_raw_data_wrapper<real_quaternion>, c_raw_data_wrapper<real_point3d>, c_raw_data_wrapper<real> > c_blend_screen_codec;
typedef c_keyframe_codec_template<byte, c_quantized_quaternion_8byte, c_raw_data_wrapper<real_point3d>, c_raw_data_wrapper<real> > c_byte_keyframe_codec;
typedef c_keyframe_codec_template<word, c_quantized_quaternion_8byte, c_raw_data_wrapper<real_point3d>, c_raw_data_wrapper<real> > c_word_keyframe_codec;

/* ---------- prototypes */

inline bool unsupported_animation_compressor(byte codec_index, c_model_animation_graph const *graph, c_model_animation *animation, animation_codec_buffer *compressed_data);

/* ---------- globals */

/* indexed by e_animation_codec_types */
c_codec_description g_codec_descriptions[k_total_animation_codecs] =
{
	c_codec_description("_no_compression_codec", k_full_frame_codec, k_keyframe_time_unused,
		NULL, NULL, NULL,
		NULL, NULL, NULL,
		unsupported_animation_compressor),
	c_codec_description("_uncompressed_static_data_codec", k_single_frame_codec, k_keyframe_time_unused,
		c_uncompressed_static_data_codec::fast_decompress_rotation, c_uncompressed_static_data_codec::fast_decompress_translation, c_uncompressed_static_data_codec::fast_decompress_scale,
		c_uncompressed_static_data_codec::decompress_rotation, c_uncompressed_static_data_codec::decompress_translation, c_uncompressed_static_data_codec::decompress_scale,
		unsupported_animation_compressor),
	c_codec_description("_uncompressed_animated_data_codec", k_full_frame_codec, k_keyframe_time_unused,
		c_uncompressed_animated_data_codec::fast_decompress_rotation, c_uncompressed_animated_data_codec::fast_decompress_translation, c_uncompressed_animated_data_codec::fast_decompress_scale,
		c_uncompressed_animated_data_codec::decompress_rotation, c_uncompressed_animated_data_codec::decompress_translation, c_uncompressed_animated_data_codec::decompress_scale,
		unsupported_animation_compressor),
	c_codec_description("_8byte_quantized_rotation_only_codec", k_full_frame_codec, k_keyframe_time_unused,
		c_quantized_rotation_codec::fast_decompress_rotation, c_quantized_rotation_codec::fast_decompress_translation, c_quantized_rotation_codec::fast_decompress_scale,
		c_quantized_rotation_codec::decompress_rotation, c_quantized_rotation_codec::decompress_translation, c_quantized_rotation_codec::decompress_scale,
		c_quantized_rotation_codec::compress_animation),
	c_codec_description("byte_keyframe_lightly_quantized", k_large_key_frame_codec, k_keyframe_time_byte,
		c_byte_keyframe_codec::fast_decompress_rotation, c_byte_keyframe_codec::fast_decompress_translation, c_byte_keyframe_codec::fast_decompress_scale,
		c_byte_keyframe_codec::decompress_rotation, c_byte_keyframe_codec::decompress_translation, c_byte_keyframe_codec::decompress_scale,
		c_byte_keyframe_codec::forward_keyfinder_compress_animation),
	c_codec_description("word_keyframe_lightly_quantized", k_large_key_frame_codec, k_keyframe_time_word,
		c_word_keyframe_codec::fast_decompress_rotation, c_word_keyframe_codec::fast_decompress_translation, c_word_keyframe_codec::fast_decompress_scale,
		c_word_keyframe_codec::decompress_rotation, c_word_keyframe_codec::decompress_translation, c_word_keyframe_codec::decompress_scale,
		c_word_keyframe_codec::forward_keyfinder_compress_animation),
	c_codec_description("reverse_byte_keyframe_lightly_quantized", k_large_key_frame_codec, k_keyframe_time_byte,
		c_byte_keyframe_codec::fast_decompress_rotation, c_byte_keyframe_codec::fast_decompress_translation, c_byte_keyframe_codec::fast_decompress_scale,
		c_byte_keyframe_codec::decompress_rotation, c_byte_keyframe_codec::decompress_translation, c_byte_keyframe_codec::decompress_scale,
		c_byte_keyframe_codec::reverse_keyfinder_compress_animation),
	c_codec_description("reverse_word_keyframe_lightly_quantized", k_large_key_frame_codec, k_keyframe_time_word,
		c_word_keyframe_codec::fast_decompress_rotation, c_word_keyframe_codec::fast_decompress_translation, c_word_keyframe_codec::fast_decompress_scale,
		c_word_keyframe_codec::decompress_rotation, c_word_keyframe_codec::decompress_translation, c_word_keyframe_codec::decompress_scale,
		c_word_keyframe_codec::reverse_keyfinder_compress_animation),
	c_codec_description("_blend_screen_codec", k_full_frame_codec, k_keyframe_time_unused,
		c_blend_screen_codec::fast_decompress_rotation, c_blend_screen_codec::fast_decompress_translation, c_blend_screen_codec::fast_decompress_scale,
		c_blend_screen_codec::decompress_rotation, c_blend_screen_codec::decompress_translation, c_blend_screen_codec::decompress_scale,
		c_blend_screen_codec::compress_animation)
};

/* ---------- public code */

c_codec_description::c_codec_description(char const *_name, e_animation_codec_type _type, e_animation_codec_time_value _time_value, codec_component_decompressor _rotation_decompressor, codec_component_decompressor _translation_decompressor, codec_component_decompressor _scale_decompressor, codec_component_decompressor _rotation_subframe_decompressor, codec_component_decompressor _translation_subframe_decompressor, codec_component_decompressor _scale_subframe_decompressor, codec_animation_compressor _compressor)
{
	name = _name;
	type = _type;
	time_value = _time_value;
	decompression_set[_whole_frame_decompression].component[_orientation_component_rotation] = _rotation_decompressor;
	decompression_set[_whole_frame_decompression].component[_orientation_component_translation] = _translation_decompressor;
	decompression_set[_whole_frame_decompression].component[_orientation_component_scale] = _scale_decompressor;
	decompression_set[_subframe_decompression].component[_orientation_component_rotation] = _rotation_subframe_decompressor;
	decompression_set[_subframe_decompression].component[_orientation_component_translation] = _translation_subframe_decompressor;
	decompression_set[_subframe_decompression].component[_orientation_component_scale] = _scale_subframe_decompressor;
	compressor = _compressor;
}

#ifdef TAG_BUILD
/* tries every codec that the animation can have, and keeps the one that is the best for the setting */

#endif

#ifdef TAG_BUILD
/* the orientation of one node; what the animation does not move stays as it is without an animation */

/* gives an orientation, which is relative to a node's parent, the orientations of all parents */
#endif

c_codec_description const *get_codec_description(long type)
{
	match_assert(THIS_FILE, 768, type>=0 && type<k_total_animation_codecs);

	return &g_codec_descriptions[type];
}

/* ---------- private code */

#ifdef TAG_BUILD

/* the largest distance of a node's bounds from the place where they are without compression */
#endif
