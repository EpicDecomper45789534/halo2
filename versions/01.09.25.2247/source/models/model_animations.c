/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "tag_files/tag_groups.h"

#include <limits.h>
#include <math.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\models\\model_animations.c"

/* ---------- prototypes */

static short animation_keyframe_search(short const *keyframe_frame_indices, short keyframe_count, short target_frame_index);
static void animation_get_keyframe_rotation(struct animation const *animation, real real_frame_index, short adjusted_node_index, short node_index, real_quaternion *result);
static void animation_get_keyframe_translation(struct animation const *animation, real real_frame_index, short adjusted_node_index, short node_index, real_point3d *result);
static void animation_get_keyframe_scale(struct animation const *animation, real real_frame_index, short adjusted_node_index, short node_index, real *result);

/* ---------- globals */

boolean hs_model_animation_compression_enabled = TRUE;
long hs_model_animation_data_compressed_size = 0;
long hs_model_animation_data_uncompressed_size = 0;
long hs_model_animation_data_compression_savings_in_bytes = 0;
long hs_model_animation_data_compression_savings_in_bytes_at_import = 0;
real hs_model_animation_data_compression_savings_in_percent = 0.0f;
long hs_model_animation_bullshit[4] = { 0 };

/* ---------- private code */

static boolean animation_is_compressed(struct animation const *animation)
{
	match_assert(THIS_FILE, 38, animation);

	return TEST_FLAG(animation->flags, _animation_compressed_bit) && (hs_model_animation_compression_enabled || !animation->compressed_data_offset);
}

/* ---------- public code */

#ifdef DEBUG
short build_damage_animation_index(short damage_type, short damage_direction, short damage_part)
{
	match_assert(THIS_FILE, 55, damage_type>=0 && damage_type<NUMBER_OF_ANIMATION_DAMAGE_TYPES);
	match_assert(THIS_FILE, 56, damage_direction>=0 && damage_direction<NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS);
	match_assert(THIS_FILE, 57, damage_part>=0 && damage_part<NUMBER_OF_DAMAGE_PARTS);

	return (damage_type * NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS + damage_direction) * NUMBER_OF_DAMAGE_PARTS + damage_part;
}
#endif

void animation_get_x_offsets(struct animation const *animation, real *key_frame_offset_reference, real *last_frame_offset_reference)
{
	real offset = 0.0f;
	real key_frame_offset = 0.0f;
	void *frame_info = animation->frame_info.address;
	short frame_index;

	for (frame_index = 0; frame_index < animation->frame_count; frame_index++)
	{
		switch (animation->frame_info_type)
		{
		case _animation_frame_info_xy_translation:
			offset += ((struct animation_frame_info_xy_translation *)frame_info)->offset.i;
			frame_info = offset_pointer(frame_info, sizeof(struct animation_frame_info_xy_translation));
			break;
		case _animation_frame_info_xy_translation_yaw_rotation:
			offset += ((struct animation_frame_info_xy_translation_yaw_rotation *)frame_info)->offset.i;
			frame_info = offset_pointer(frame_info, sizeof(struct animation_frame_info_xy_translation_yaw_rotation));
			break;
		case _animation_frame_info_xyz_translation_yaw_rotation:
			offset += ((struct animation_frame_info_xyz_translation_yaw_rotation *)frame_info)->offset.i;
			frame_info = offset_pointer(frame_info, sizeof(struct animation_frame_info_xyz_translation_yaw_rotation));
			break;
		}

		if (frame_index == animation->private_key_frame_index)
		{
			key_frame_offset = offset;
		}
	}

	if (last_frame_offset_reference)
	{
		*last_frame_offset_reference = offset;
	}

	if (key_frame_offset_reference)
	{
		*key_frame_offset_reference = key_frame_offset;
	}
}

void animation_set_frame_size(struct animation *animation)
{
	short node_index;
	short frame_size = 0;

	match_assert(THIS_FILE, 123, animation);

	for (node_index = 0; node_index < animation->node_count; node_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(animation->nodes_with_rotation_flags, node_index))
		{
			frame_size += sizeof(struct compressed_quaternion_8byte);
		}

		if (BIT_VECTOR_TEST_FLAG(animation->nodes_with_translation_flags, node_index))
		{
			frame_size += sizeof(real_point3d);
		}

		if (BIT_VECTOR_TEST_FLAG(animation->nodes_with_scale_flags, node_index))
		{
			frame_size += sizeof(real);
		}
	}

	animation->frame_size = frame_size;
}

void quaternion_decompress_8byte(struct compressed_quaternion_8byte const *compressed, real_quaternion *decompressed)
{
	real scale = 1.0f / SHRT_MAX;

	decompressed->v.i = compressed->i * scale;
	decompressed->v.j = compressed->j * scale;
	decompressed->v.k = compressed->k * scale;
	decompressed->w = compressed->w * scale;
}

void quaternion_decompress_6byte(struct compressed_quaternion_6byte const *compressed, real_quaternion *decompressed)
{
	word iiij = compressed->iiij;
	word jjkk = compressed->jjkk;
	word kwww = compressed->kwww;
	real scale = 1.0f / SHRT_MAX;

	decompressed->v.i = (short)((iiij & 0xFFF0) | (iiij >> 12)) * scale;
	decompressed->v.j = (short)((iiij << 12) | ((jjkk >> 4) & 0x0FF0) | (iiij & 0xF)) * scale;
	decompressed->v.k = (short)((jjkk << 8) | ((word)(((kwww >> 4) & 0x0F00) | (jjkk & 0x00F0)) >> 4)) * scale;
	decompressed->w = (short)((kwww << 4) | ((kwww >> 8) & 0xF)) * scale;
}

void quaternion_decompress_6byte_renormalized(struct compressed_quaternion_6byte const *compressed, real_quaternion *decompressed)
{
	quaternion_decompress_6byte(compressed, decompressed);
	quaternion_normalize(decompressed);
}

void quaternion_compress_8byte(real_quaternion const *decompressed, struct compressed_quaternion_8byte *compressed)
{
	compressed->i = (short)(SHRT_MAX * decompressed->v.i);
	compressed->j = (short)(SHRT_MAX * decompressed->v.j);
	compressed->k = (short)(SHRT_MAX * decompressed->v.k);
	compressed->w = (short)(SHRT_MAX * decompressed->w);
}

void quaternion_compress_6byte(real_quaternion const *decompressed, struct compressed_quaternion_6byte *compressed)
{
	word j = (word)(short)(SHRT_MAX * decompressed->v.j);
	word k = (word)(short)(SHRT_MAX * decompressed->v.k);
	word w = (word)(short)(SHRT_MAX * decompressed->w);
	word i = (word)(short)(SHRT_MAX * decompressed->v.i);

	compressed->iiij = (i & 0xFFF0) | (j >> 12);
	compressed->jjkk = ((j & 0xFFF0) << 4) | (k >> 8);
	compressed->kwww = ((k & 0x00F0) << 8) | (w >> 4);
}

void animation_graph_node_matrices_from_orientations(long animation_graph_index, real_matrix4x3 *node_matrices, real_orientation const *node_orientations, real_point3d const *translation, real_vector3d const *forward, real_vector3d const *up)
{
	struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, animation_graph_index);
	real_matrix4x3 root_matrix;
	short node_queue[MAXIMUM_NODES_PER_MODEL];

	matrix4x3_from_point_and_vectors(&root_matrix, translation, forward, up);

	if (animation_graph->nodes.count > 0)
	{
		short read_index = 0;
		short write_index = 1;

		node_queue[0] = 0;

		while (read_index != write_index)
		{
			real_matrix4x3 local_matrix;
			short node_index = node_queue[read_index++];
			struct animation_graph_node *node = TAG_BLOCK_GET_ELEMENT(&animation_graph->nodes, node_index, struct animation_graph_node);
			real_matrix4x3 const *parent_matrix = node_index == 0 ? &root_matrix : &node_matrices[node->parent_node_index];

			matrix4x3_from_orientation(&local_matrix, &node_orientations[node_index]);
			matrix4x3_multiply(parent_matrix, &local_matrix, &node_matrices[node_index]);

			if (node->next_sibling_node_index != NONE)
			{
				match_assert(THIS_FILE, 1250, write_index<MAXIMUM_NODES_PER_MODEL);
				node_queue[write_index++] = node->next_sibling_node_index;
			}

			if (node->first_child_node_index != NONE)
			{
				match_assert(THIS_FILE, 1256, write_index<MAXIMUM_NODES_PER_MODEL);
				node_queue[write_index++] = node->first_child_node_index;
			}
		}
	}
}

void interpolate_node_orientations(short node_count, real_orientation *original_node_orientations, real_orientation *target_node_orientations, short frame_index, short frame_count)
{
	short node_index;
	real interpolation_factor = (real)(frame_index + 1) / frame_count;
	real one_minus_interpolation_factor = 1.0f - interpolation_factor;

	match_assert(THIS_FILE, 1277, frame_count>0);
	match_assert(THIS_FILE, 1278, frame_index<frame_count);

	for (node_index = 0; node_index < node_count; node_index++)
	{
		real_orientation *target = &target_node_orientations[node_index];
		real_orientation *original = &original_node_orientations[node_index];

		target->scale = one_minus_interpolation_factor * original->scale + interpolation_factor * target->scale;
		quaternions_interpolate_and_normalize(&original->rotation, &target->rotation, interpolation_factor, &target->rotation);
		target->translation.x = one_minus_interpolation_factor * original->translation.x + interpolation_factor * target->translation.x;
		target->translation.y = one_minus_interpolation_factor * original->translation.y + interpolation_factor * target->translation.y;
		target->translation.z = one_minus_interpolation_factor * original->translation.z + interpolation_factor * target->translation.z;
	}
}

short animation_graph_get_animation_by_name(long animation_graph_index, char const *name)
{
	struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, animation_graph_index);
	short animation_index;

	for (animation_index = 0; animation_index < animation_graph->animations.count; animation_index++)
	{
		struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, animation_index, struct animation);

		if (_stricmp(name, animation->name) == 0)
		{
			return animation_index;
		}
	}

	return NONE;
}

static short animation_keyframe_search(short const *keyframe_frame_indices, short keyframe_count, short target_frame_index)
{
	short keyframe_index;
	short lower_index = 0;
	short upper_index = keyframe_count - 1;
	short infinite_loop_killer = 0;

	match_assert(THIS_FILE, 1334, keyframe_count>1);
	match_assert(THIS_FILE, 1335, keyframe_frame_indices);
	match_assert(THIS_FILE, 1336, keyframe_frame_indices[0]>0);
	match_assert(THIS_FILE, 1337, target_frame_index>=0 && target_frame_index<keyframe_frame_indices[keyframe_count-1]);

	while (TRUE)
	{
		keyframe_index = (lower_index + upper_index) >> 1;
		match_assert(THIS_FILE, 1343, keyframe_index>=0 && keyframe_index<keyframe_count);

		if (keyframe_index + 1 < keyframe_count && keyframe_frame_indices[keyframe_index + 1] <= target_frame_index)
		{
			lower_index = keyframe_index;
		}
		else if (keyframe_frame_indices[keyframe_index] > target_frame_index)
		{
			upper_index = keyframe_index;
		}
		else
		{
			break;
		}

		match_assert(THIS_FILE, 1356, ++infinite_loop_killer<200);
	}

	match_assert(THIS_FILE, 1360, keyframe_index>=0 && keyframe_index<keyframe_count-1);
	match_assert(THIS_FILE, 1361, target_frame_index>=keyframe_frame_indices[keyframe_index] && target_frame_index<keyframe_frame_indices[keyframe_index+1]);

	return keyframe_index;
}

void animation_frame_get_xy_translation(struct animation const *animation, short frame_index, real_vector2d *offset)
{
	if (animation->frame_info_type == _animation_frame_info_xy_translation)
	{
		struct animation_frame_info_xy_translation *frame_info = (struct animation_frame_info_xy_translation *)animation_get_frame_info(animation, frame_index, sizeof(struct animation_frame_info_xy_translation));

		*offset = frame_info->offset;
	}
	else
	{
		offset->i = 0.0f;
		offset->j = 0.0f;
	}
}

short animation_choose_random_permutation_internal(long render_or_affects_game_state, long animation_graph_index, short animation_index)
{
	struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, animation_graph_index);
	real random_value;

	if (render_or_affects_game_state == animation_update_kind_affects_game_state)
	{
		random_value = real_seed_random(get_global_random_seed_address());
	}
	else
	{
		random_value = real_seed_random(get_global_local_random_seed_address());
		match_assert(THIS_FILE, 1008, (animation_update_kind_affects_game_state==render_or_affects_game_state) || (animation_update_kind_render_only==render_or_affects_game_state));
	}

	while (animation_index != NONE)
	{
		struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, animation_index, struct animation);

		if (random_value <= animation->runtime_normalized_weight)
		{
			break;
		}

		animation_index = animation->next_animation_index;
	}

	return animation_index;
}

void inverse_kinematics_adjust_matrices(real_matrix4x3 *desired_hand_matrix, real_matrix4x3 *shoulder_matrix, real_matrix4x3 *elbow_matrix, real_matrix4x3 *hand_matrix)
{
	real_vector3d shoulder_to_elbow_hint;
	real_vector3d plane_i;
	real_vector3d plane_j;
	real_vector3d plane_k;
	real shoulder_to_elbow_triangle_base;
	real elbow_to_hand_triangle_base;
	real triangle_height;
	real shoulder_to_elbow_distance = distance3d(&shoulder_matrix->position, &elbow_matrix->position);
	real elbow_to_hand_distance = distance3d(&elbow_matrix->position, &hand_matrix->position);
	real shoulder_to_hand_distance = distance3d(&desired_hand_matrix->position, &shoulder_matrix->position);
	real_point3d elbow_position;

	shoulder_to_elbow_hint.i = elbow_matrix->position.x - shoulder_matrix->position.x;
	shoulder_to_elbow_hint.j = elbow_matrix->position.y - shoulder_matrix->position.y;
	shoulder_to_elbow_hint.k = elbow_matrix->position.z - shoulder_matrix->position.z;

	{
		real one_over_shoulder_to_hand_distance = 1.0f / shoulder_to_hand_distance;

		plane_i.i = (desired_hand_matrix->position.x - shoulder_matrix->position.x) * one_over_shoulder_to_hand_distance;
		plane_i.j = (desired_hand_matrix->position.y - shoulder_matrix->position.y) * one_over_shoulder_to_hand_distance;
		plane_i.k = (desired_hand_matrix->position.z - shoulder_matrix->position.z) * one_over_shoulder_to_hand_distance;
	}

	cross_product3d(&plane_i, &shoulder_to_elbow_hint, &plane_k);
	normalize3d(&plane_k);
	cross_product3d(&plane_k, &plane_i, &plane_j);

	{
		real longest_reach_factor = 0.98f;
		real longest_reach = (shoulder_to_elbow_distance + elbow_to_hand_distance) * longest_reach_factor;

		if (longest_reach < shoulder_to_hand_distance)
		{
			desired_hand_matrix->position.x = plane_i.i * longest_reach + shoulder_matrix->position.x;
			desired_hand_matrix->position.y = plane_i.j * longest_reach + shoulder_matrix->position.y;
			desired_hand_matrix->position.z = plane_i.k * longest_reach + shoulder_matrix->position.z;
			shoulder_to_hand_distance = longest_reach;
		}
	}

	shoulder_to_elbow_triangle_base = (shoulder_to_elbow_distance * shoulder_to_elbow_distance + shoulder_to_hand_distance * shoulder_to_hand_distance - elbow_to_hand_distance * elbow_to_hand_distance) / (2.0f * shoulder_to_hand_distance);
	elbow_to_hand_triangle_base = shoulder_to_hand_distance - shoulder_to_elbow_triangle_base;
	triangle_height = square_root(shoulder_to_elbow_distance * shoulder_to_elbow_distance - shoulder_to_elbow_triangle_base * shoulder_to_elbow_triangle_base);

	{
		real_vector3d *x_axis = &shoulder_matrix->forward;
		real_vector3d *y_axis = &shoulder_matrix->left;
		real_vector3d *z_axis = &shoulder_matrix->up;

		x_axis->i = shoulder_to_elbow_triangle_base * plane_i.i + triangle_height * plane_j.i;
		x_axis->j = shoulder_to_elbow_triangle_base * plane_i.j + triangle_height * plane_j.j;
		x_axis->k = shoulder_to_elbow_triangle_base * plane_i.k + triangle_height * plane_j.k;
		normalize3d(x_axis);
		cross_product3d(x_axis, y_axis, z_axis);
		normalize3d(z_axis);
		cross_product3d(z_axis, x_axis, y_axis);

		elbow_position.x = shoulder_to_elbow_distance * x_axis->i + shoulder_matrix->position.x;
		elbow_position.y = shoulder_to_elbow_distance * x_axis->j + shoulder_matrix->position.y;
		elbow_position.z = shoulder_to_elbow_distance * x_axis->k + shoulder_matrix->position.z;
	}

	{
		real_vector3d *x_axis = &elbow_matrix->forward;
		real_vector3d *y_axis = &elbow_matrix->left;
		real_vector3d *z_axis = &elbow_matrix->up;
		real_point3d *translation = &elbow_matrix->position;

		x_axis->i = elbow_to_hand_triangle_base * plane_i.i - triangle_height * plane_j.i;
		x_axis->j = elbow_to_hand_triangle_base * plane_i.j - triangle_height * plane_j.j;
		x_axis->k = elbow_to_hand_triangle_base * plane_i.k - triangle_height * plane_j.k;
		normalize3d(x_axis);
		cross_product3d(x_axis, y_axis, z_axis);
		normalize3d(z_axis);
		cross_product3d(z_axis, x_axis, y_axis);
		*translation = elbow_position;
	}

	*hand_matrix = *desired_hand_matrix;
}

static void animation_get_keyframe_rotation(struct animation const *animation, real real_frame_index, short adjusted_node_index, short node_index, real_quaternion *result)
{
	struct animation_compression_table_of_contents *compressed_data_header = TAG_DATA_GET_POINTER(&animation->data, animation->compressed_data_offset, 0, struct animation_compression_table_of_contents);
	unsigned long node_count_and_index = ((unsigned long *)(compressed_data_header + 1))[adjusted_node_index];
	struct compressed_quaternion_6byte *default_rotations = (struct compressed_quaternion_6byte *)((byte *)compressed_data_header + compressed_data_header->rotation_first_frame_data_offset);
	short first_keyframe_index = (short)(node_count_and_index >> 12);
	short keyframe_count = (short)(node_count_and_index & 0xFFF);

	match_assert(THIS_FILE, 1428, real_frame_index>=0.0f);
	match_assert(THIS_FILE, 1430, real_frame_index<(real)animation->frame_count);
	match_assert(THIS_FILE, 1432, keyframe_count>=0);

	if (keyframe_count == 0)
	{
		quaternion_decompress_6byte_renormalized(&default_rotations[node_index], result);
	}
	else
	{
		struct compressed_quaternion_6byte *this_keyframe_rotation;
		struct compressed_quaternion_6byte *next_keyframe_rotation;
		struct compressed_quaternion_6byte *keyframe_rotations = (struct compressed_quaternion_6byte *)((byte *)compressed_data_header + compressed_data_header->rotation_keyframe_data_offset) + first_keyframe_index;
		word *keyframe_frame_indices = (word *)((byte *)compressed_data_header + compressed_data_header->rotation_keyframe_indices_offset) + first_keyframe_index;
		short this_keyframe_frame_index;
		short next_keyframe_frame_index;
		short frame_index = (short)fast_ftol((real)floor(real_frame_index));

		match_assert(THIS_FILE, 1451, frame_index>=0 && frame_index<=keyframe_frame_indices[keyframe_count-1]);
		match_assert(THIS_FILE, 1452, keyframe_frame_indices[keyframe_count-1]==animation->frame_count-1);

		if (frame_index < keyframe_frame_indices[0])
		{
			this_keyframe_frame_index = 0;
			this_keyframe_rotation = &default_rotations[node_index];
			next_keyframe_frame_index = keyframe_frame_indices[0];
			next_keyframe_rotation = keyframe_rotations;
		}
		else if (frame_index == keyframe_frame_indices[keyframe_count - 1])
		{
			this_keyframe_frame_index = keyframe_frame_indices[keyframe_count - 1];
			this_keyframe_rotation = &keyframe_rotations[keyframe_count - 1];
			next_keyframe_frame_index = keyframe_frame_indices[keyframe_count - 1] + 1;
			next_keyframe_rotation = &default_rotations[node_index];
		}
		else
		{
			short keyframe_index = animation_keyframe_search((short const *)keyframe_frame_indices, keyframe_count, frame_index);

			match_assert(THIS_FILE, 1472, keyframe_index>=0 && keyframe_index<keyframe_count-1);
			this_keyframe_frame_index = keyframe_frame_indices[keyframe_index];
			this_keyframe_rotation = &keyframe_rotations[keyframe_index];
			next_keyframe_frame_index = keyframe_frame_indices[keyframe_index + 1];
			next_keyframe_rotation = &keyframe_rotations[keyframe_index + 1];
		}

		if (real_frame_index == (real)this_keyframe_frame_index)
		{
			quaternion_decompress_6byte_renormalized(this_keyframe_rotation, result);
		}
		else
		{
			real_quaternion this_rotation;
			real_quaternion next_rotation;
			real t = (real_frame_index - this_keyframe_frame_index) / (next_keyframe_frame_index - this_keyframe_frame_index);

			match_assert(THIS_FILE, 1491, real_frame_index>=(real)this_keyframe_frame_index);
			match_assert(THIS_FILE, 1492, real_frame_index< (real)next_keyframe_frame_index);
			quaternion_decompress_6byte(this_keyframe_rotation, &this_rotation);
			quaternion_decompress_6byte(next_keyframe_rotation, &next_rotation);
			quaternions_interpolate_and_normalize(&this_rotation, &next_rotation, t, result);
		}
	}
}

static void animation_get_keyframe_translation(struct animation const *animation, real real_frame_index, short adjusted_node_index, short node_index, real_point3d *result)
{
	struct animation_compression_table_of_contents *compressed_data_header = TAG_DATA_GET_POINTER(&animation->data, animation->compressed_data_offset, 0, struct animation_compression_table_of_contents);
	real_point3d *default_translations = (real_point3d *)((byte *)compressed_data_header + compressed_data_header->translation_first_frame_data_offset);
	unsigned long node_count_and_index = ((unsigned long *)((byte *)compressed_data_header + compressed_data_header->translation_keyframe_node_info_offset))[adjusted_node_index];
	short first_keyframe_index = (short)(node_count_and_index >> 12);
	short keyframe_count = (short)(node_count_and_index & 0xFFF);

	match_assert(THIS_FILE, 1522, real_frame_index>=0.0f);
	match_assert(THIS_FILE, 1524, real_frame_index<(real)animation->frame_count);
	match_assert(THIS_FILE, 1526, keyframe_count>=0);

	if (keyframe_count == 0)
	{
		*result = default_translations[node_index];
	}
	else
	{
		real_point3d *this_keyframe_translation;
		real_point3d *next_keyframe_translation;
		real_point3d *keyframe_translations = (real_point3d *)((byte *)compressed_data_header + compressed_data_header->translation_keyframe_data_offset) + first_keyframe_index;
		word *keyframe_frame_indices = (word *)((byte *)compressed_data_header + compressed_data_header->translation_keyframe_indices_offset) + first_keyframe_index;
		short this_keyframe_frame_index;
		short next_keyframe_frame_index;
		short frame_index = (short)fast_ftol((real)floor(real_frame_index));

		match_assert(THIS_FILE, 1545, frame_index>=0 && frame_index<=keyframe_frame_indices[keyframe_count-1]);
		match_assert(THIS_FILE, 1546, keyframe_frame_indices[keyframe_count-1]==animation->frame_count-1);

		if (frame_index < keyframe_frame_indices[0])
		{
			this_keyframe_frame_index = 0;
			this_keyframe_translation = &default_translations[node_index];
			next_keyframe_frame_index = keyframe_frame_indices[0];
			next_keyframe_translation = keyframe_translations;
		}
		else if (frame_index == keyframe_frame_indices[keyframe_count - 1])
		{
			this_keyframe_frame_index = keyframe_frame_indices[keyframe_count - 1];
			this_keyframe_translation = &keyframe_translations[keyframe_count - 1];
			next_keyframe_frame_index = keyframe_frame_indices[keyframe_count - 1] + 1;
			next_keyframe_translation = &default_translations[node_index];
		}
		else
		{
			short keyframe_index = animation_keyframe_search((short const *)keyframe_frame_indices, keyframe_count, frame_index);

			match_assert(THIS_FILE, 1566, keyframe_index>=0 && keyframe_index<keyframe_count-1);
			this_keyframe_frame_index = keyframe_frame_indices[keyframe_index];
			this_keyframe_translation = &keyframe_translations[keyframe_index];
			next_keyframe_frame_index = keyframe_frame_indices[keyframe_index + 1];
			next_keyframe_translation = &keyframe_translations[keyframe_index + 1];
		}

		if (real_frame_index == (real)this_keyframe_frame_index)
		{
			*result = *this_keyframe_translation;
		}
		else
		{
			real t = (real_frame_index - this_keyframe_frame_index) / (next_keyframe_frame_index - this_keyframe_frame_index);

			match_assert(THIS_FILE, 1583, real_frame_index>=(real)this_keyframe_frame_index);
			match_assert(THIS_FILE, 1584, real_frame_index< (real)next_keyframe_frame_index);
			points_interpolate(this_keyframe_translation, next_keyframe_translation, t, result);
		}
	}
}

static void animation_get_keyframe_scale(struct animation const *animation, real real_frame_index, short adjusted_node_index, short node_index, real *result)
{
	struct animation_compression_table_of_contents *compressed_data_header = TAG_DATA_GET_POINTER(&animation->data, animation->compressed_data_offset, 0, struct animation_compression_table_of_contents);
	real *default_scales = (real *)((byte *)compressed_data_header + compressed_data_header->scale_first_frame_data_offset);
	unsigned long node_count_and_index = ((unsigned long *)((byte *)compressed_data_header + compressed_data_header->scale_keyframe_node_info_offset))[adjusted_node_index];
	short first_keyframe_index = (short)(node_count_and_index >> 12);
	short keyframe_count = (short)(node_count_and_index & 0xFFF);

	match_assert(THIS_FILE, 1610, real_frame_index>=0.0f);
	match_assert(THIS_FILE, 1612, real_frame_index<(real)animation->frame_count);
	match_assert(THIS_FILE, 1614, keyframe_count>=0);

	if (keyframe_count == 0)
	{
		*result = default_scales[adjusted_node_index];
	}
	else
	{
		real this_keyframe_scale;
		real next_keyframe_scale;
		real *keyframe_scales = (real *)((byte *)compressed_data_header + compressed_data_header->scale_keyframe_data_offset) + first_keyframe_index;
		word *keyframe_frame_indices = (word *)((byte *)compressed_data_header + compressed_data_header->scale_keyframe_indices_offset) + first_keyframe_index;
		short this_keyframe_frame_index;
		short next_keyframe_frame_index;
		short frame_index = (short)fast_ftol((real)floor(real_frame_index));

		match_assert(THIS_FILE, 1634, frame_index>=0 && frame_index<=keyframe_frame_indices[keyframe_count-1]);
		match_assert(THIS_FILE, 1635, keyframe_frame_indices[keyframe_count-1]==animation->frame_count-1);

		if (frame_index < keyframe_frame_indices[0])
		{
			this_keyframe_frame_index = 0;
			this_keyframe_scale = default_scales[adjusted_node_index];
			next_keyframe_frame_index = keyframe_frame_indices[0];
			next_keyframe_scale = keyframe_scales[0];
		}
		else if (frame_index == keyframe_frame_indices[keyframe_count - 1])
		{
			this_keyframe_frame_index = keyframe_frame_indices[keyframe_count - 1];
			this_keyframe_scale = keyframe_scales[keyframe_count - 1];
			next_keyframe_frame_index = keyframe_frame_indices[keyframe_count - 1] + 1;
			next_keyframe_scale = default_scales[adjusted_node_index];
		}
		else
		{
			short keyframe_index = animation_keyframe_search((short const *)keyframe_frame_indices, keyframe_count, frame_index);

			match_assert(THIS_FILE, 1655, keyframe_index>=0 && keyframe_index<keyframe_count-1);
			this_keyframe_frame_index = keyframe_frame_indices[keyframe_index];
			this_keyframe_scale = keyframe_scales[keyframe_index];
			next_keyframe_frame_index = keyframe_frame_indices[keyframe_index + 1];
			next_keyframe_scale = keyframe_scales[keyframe_index + 1];
		}

		if (real_frame_index == (real)this_keyframe_frame_index)
		{
			*result = this_keyframe_scale;
		}
		else
		{
			real t = (real_frame_index - this_keyframe_frame_index) / (next_keyframe_frame_index - this_keyframe_frame_index);

			match_assert(THIS_FILE, 1672, real_frame_index>=(real)this_keyframe_frame_index);
			match_assert(THIS_FILE, 1673, real_frame_index< (real)next_keyframe_frame_index);
			scalars_interpolate(this_keyframe_scale, next_keyframe_scale, t, result);
		}
	}
}

short animation_update_internal(long update_kind, long animation_graph_index, struct animation_state *state, long *triggered_sound_index)
{
	struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, animation_graph_index);
	struct animation *animation;
	short result = _animation_running;

	match_assert(THIS_FILE, 147, state);

	animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, state->index, struct animation);

	if (triggered_sound_index)
	{
		if (animation->sound_index != NONE && animation->private_sound_frame_index == state->frame_index)
		{
			*triggered_sound_index = TAG_BLOCK_GET_ELEMENT(&animation_graph->sound_references, animation->sound_index, struct animation_graph_sound_reference)->sound.index;
		}
		else
		{
			*triggered_sound_index = NONE;
		}
	}

	state->frame_index++;

	if (state->frame_index >= animation->frame_count)
	{
		if (animation->private_loop_frame_index > 0)
		{
			state->frame_index = MIN(animation->private_loop_frame_index, animation->frame_count - 1);
			result = _animation_looped;
		}
		else
		{
			state->index = animation_choose_random_permutation_internal(update_kind, animation_graph_index, animation->runtime_parent_animation_index);
			state->frame_index = 0;
			result = _animation_restarted;
		}
	}
	else if (state->frame_index + 1 == animation->frame_count && animation->private_loop_frame_index == 0)
	{
		result = _animation_will_restart_on_next_frame;
	}
	else if (state->frame_index == animation->private_key_frame_index || state->frame_index == animation->private_second_key_frame_index)
	{
		result = _animation_key_frame;
	}

	return result;
}

void animation_get_node_orientations(struct model const *model, struct animation const *animation, short frame_index, real_orientation *node_orientations)
{
	if (animation->type == _animation_base
		&& (!model || ((!animation->node_list_checksum || animation->node_list_checksum == model->node_list_checksum || !model->node_list_checksum)
			&& model->nodes.count == animation->node_count)))
	{
		boolean compressed = TEST_FLAG(animation->flags, _animation_compressed_bit) && (hs_model_animation_compression_enabled || !animation->compressed_data_offset);
		byte *data = (byte *)animation_get_frame_data(animation, frame_index);
		byte *default_data = (byte *)animation->default_data.address;
		short node_index;
		long rotation_index = 0;
		long translation_index = 0;
		long scale_index = 0;
		unsigned long translation_flags;
		unsigned long rotation_flags;
		unsigned long scale_flags;

		for (node_index = 0; node_index < animation->node_count; node_index++)
		{
			real_orientation *orientation = &node_orientations[node_index];

			if ((node_index & (LONG_BITS - 1)) == 0)
			{
				short long_index = node_index >> LONG_BITS_BITS;

				translation_flags = animation->nodes_with_translation_flags[long_index];
				rotation_flags = animation->nodes_with_rotation_flags[long_index];
				scale_flags = animation->nodes_with_scale_flags[long_index];
			}

			if (rotation_flags & 1)
			{
				if (compressed)
				{
					animation_get_keyframe_rotation(animation, (real)frame_index, (short)rotation_index++, node_index, &orientation->rotation);
				}
				else
				{
					quaternion_decompress_8byte((struct compressed_quaternion_8byte const *)data, &orientation->rotation);
					data += sizeof(struct compressed_quaternion_8byte);
				}
			}
			else
			{
				if (compressed)
				{
					quaternion_decompress_6byte_renormalized(&((struct compressed_quaternion_6byte const *)(data + ((struct animation_compression_table_of_contents *)data)->rotation_first_frame_data_offset))[node_index], &orientation->rotation);
				}
				else
				{
					quaternion_decompress_8byte((struct compressed_quaternion_8byte const *)default_data, &orientation->rotation);
					default_data += sizeof(struct compressed_quaternion_8byte);
				}
			}

			rotation_flags >>= 1;

			if (translation_flags & 1)
			{
				if (compressed)
				{
					animation_get_keyframe_translation(animation, (real)frame_index, (short)translation_index++, node_index, &orientation->translation);
				}
				else
				{
					orientation->translation = *(real_point3d const *)data;
					data += sizeof(real_point3d);
				}
			}
			else
			{
				if (compressed)
				{
					orientation->translation = ((real_point3d const *)(data + ((struct animation_compression_table_of_contents *)data)->translation_first_frame_data_offset))[node_index];
				}
				else
				{
					orientation->translation = *(real_point3d const *)default_data;
					default_data += sizeof(real_point3d);
				}
			}

			translation_flags >>= 1;

			if (scale_flags & 1)
			{
				if (compressed)
				{
					animation_get_keyframe_scale(animation, (real)frame_index, (short)scale_index++, node_index, &orientation->scale);
				}
				else
				{
					orientation->scale = *(real const *)data;
					data += sizeof(real);
				}
			}
			else
			{
				if (compressed)
				{
					orientation->scale = 1.0f;
				}
				else
				{
					orientation->scale = *(real const *)default_data;
					default_data += sizeof(real);
				}
			}

			scale_flags >>= 1;
		}

		if (!compressed)
		{
			match_assert(THIS_FILE, 321, compressed || (byte *)data-(byte *)animation_get_frame_data(animation, frame_index)==animation->frame_size);
			match_assert(THIS_FILE, 322, compressed || (byte *)default_data-(byte *)animation_get_default_data(animation)==animation->default_data.size);
		}
	}
	else
	{
		model_get_node_orientations(model, node_orientations);
	}
}

void replacement_animation_apply(struct animation const *animation, short frame_index, real_orientation *node_orientations)
{
	if (animation->type == _animation_replacement
		&& frame_index >= 0
		&& frame_index < animation->frame_count)
	{
		boolean compressed = animation_is_compressed(animation);
		byte *data = (byte *)animation_get_frame_data(animation, frame_index);
		short node_index;
		long rotation_index = 0;
		long translation_index = 0;
		long scale_index = 0;
		unsigned long translation_flags;
		unsigned long rotation_flags;
		unsigned long scale_flags;

		for (node_index = 0; node_index < animation->node_count; node_index++)
		{
			real_orientation *orientation = &node_orientations[node_index];

			if ((node_index & (LONG_BITS - 1)) == 0)
			{
				short long_index = node_index >> LONG_BITS_BITS;

				translation_flags = animation->nodes_with_translation_flags[long_index];
				rotation_flags = animation->nodes_with_rotation_flags[long_index];
				scale_flags = animation->nodes_with_scale_flags[long_index];
			}

			if (rotation_flags & 1)
			{
				if (compressed)
				{
					animation_get_keyframe_rotation(animation, (real)frame_index, (short)rotation_index++, node_index, &orientation->rotation);
				}
				else
				{
					quaternion_decompress_8byte((struct compressed_quaternion_8byte const *)data, &orientation->rotation);
					data += sizeof(struct compressed_quaternion_8byte);
				}
			}

			rotation_flags >>= 1;

			if (translation_flags & 1)
			{
				if (compressed)
				{
					animation_get_keyframe_translation(animation, (real)frame_index, (short)translation_index++, node_index, &orientation->translation);
				}
				else
				{
					orientation->translation = *(real_point3d const *)data;
					data += sizeof(real_point3d);
				}
			}

			translation_flags >>= 1;

			if (scale_flags & 1)
			{
				if (compressed)
				{
					animation_get_keyframe_scale(animation, (real)frame_index, (short)scale_index++, node_index, &orientation->scale);
				}
				else
				{
					orientation->scale = *(real const *)data;
					data += sizeof(real);
				}
			}

			scale_flags >>= 1;
		}

		match_assert(THIS_FILE, 391, compressed || ((byte *)data-(byte *)animation_get_frame_data(animation, frame_index)==animation->frame_size));
	}
}

void overlay_animation_apply(struct animation const *animation, short frame_index, real_orientation *node_orientations)
{
	if (animation->type == _animation_overlay
		&& frame_index >= 0
		&& frame_index < animation->frame_count)
	{
		boolean compressed = animation_is_compressed(animation);
		byte *data = (byte *)animation_get_frame_data(animation, frame_index);
		short node_index;
		long rotation_index = 0;
		long translation_index = 0;
		long scale_index = 0;
		unsigned long translation_flags;
		unsigned long rotation_flags;
		unsigned long scale_flags;

		for (node_index = 0; node_index < animation->node_count; node_index++)
		{
			real_orientation *orientation = &node_orientations[node_index];

			if ((node_index & (LONG_BITS - 1)) == 0)
			{
				short long_index = node_index >> LONG_BITS_BITS;

				translation_flags = animation->nodes_with_translation_flags[long_index];
				rotation_flags = animation->nodes_with_rotation_flags[long_index];
				scale_flags = animation->nodes_with_scale_flags[long_index];
			}

			if (rotation_flags & 1)
			{
				real_quaternion rotation;

				if (compressed)
				{
					animation_get_keyframe_rotation(animation, (real)frame_index, (short)rotation_index++, node_index, &rotation);
				}
				else
				{
					quaternion_decompress_8byte((struct compressed_quaternion_8byte const *)data, &rotation);
					data += sizeof(struct compressed_quaternion_8byte);
				}

				quaternions_multiply(&rotation, &orientation->rotation, &orientation->rotation);
			}

			rotation_flags >>= 1;

			if (translation_flags & 1)
			{
				real_point3d translation;

				if (compressed)
				{
					animation_get_keyframe_translation(animation, (real)frame_index, (short)translation_index++, node_index, &translation);
				}
				else
				{
					translation = *(real_point3d const *)data;
					data += sizeof(real_point3d);
				}

				orientation->translation.x = translation.x + orientation->translation.x;
				orientation->translation.y = translation.y + orientation->translation.y;
				orientation->translation.z = translation.z + orientation->translation.z;
			}

			translation_flags >>= 1;

			if (scale_flags & 1)
			{
				real node_scale;

				if (compressed)
				{
					animation_get_keyframe_scale(animation, (real)frame_index, (short)scale_index++, node_index, &node_scale);
				}
				else
				{
					node_scale = *(real const *)data;
					data += sizeof(real);
				}

				orientation->scale = node_scale * orientation->scale;
			}

			scale_flags >>= 1;
		}

		match_assert(THIS_FILE, 470, compressed || ((byte *)data-(byte *)animation_get_frame_data(animation, frame_index)==animation->frame_size));
	}
}

void overlay_animation_apply_scaled(struct animation const *animation, short frame_index, real scale, real_orientation *node_orientations)
{
	real one_minus_scale = 1.0f - scale;

	if (animation->type == _animation_overlay
		&& frame_index >= 0
		&& frame_index < animation->frame_count)
	{
		boolean compressed = animation_is_compressed(animation);
		byte *data = (byte *)animation_get_frame_data(animation, frame_index);
		short node_index;
		long rotation_index = 0;
		long translation_index = 0;
		long scale_index = 0;
		unsigned long translation_flags;
		unsigned long rotation_flags;
		unsigned long scale_flags;

		for (node_index = 0; node_index < animation->node_count; node_index++)
		{
			real_orientation *orientation = &node_orientations[node_index];

			if ((node_index & (LONG_BITS - 1)) == 0)
			{
				short long_index = node_index >> LONG_BITS_BITS;

				translation_flags = animation->nodes_with_translation_flags[long_index];
				rotation_flags = animation->nodes_with_rotation_flags[long_index];
				scale_flags = animation->nodes_with_scale_flags[long_index];
			}

			if (rotation_flags & 1)
			{
				real_quaternion rotation;

				if (compressed)
				{
					animation_get_keyframe_rotation(animation, (real)frame_index, (short)rotation_index++, node_index, &rotation);
				}
				else
				{
					quaternion_decompress_8byte((struct compressed_quaternion_8byte const *)data, &rotation);
					data += sizeof(struct compressed_quaternion_8byte);
				}

				quaternions_interpolate(global_identity_quaternion, &rotation, scale, &rotation);
				quaternions_multiply(&rotation, &orientation->rotation, &orientation->rotation);
			}

			rotation_flags >>= 1;

			if (translation_flags & 1)
			{
				real_point3d translation;

				if (compressed)
				{
					animation_get_keyframe_translation(animation, (real)frame_index, (short)translation_index++, node_index, &translation);
				}
				else
				{
					translation = *(real_point3d const *)data;
					data += sizeof(real_point3d);
				}

				orientation->translation.x = translation.x * scale + orientation->translation.x;
				orientation->translation.y = translation.y * scale + orientation->translation.y;
				orientation->translation.z = translation.z * scale + orientation->translation.z;
			}

			translation_flags >>= 1;

			if (scale_flags & 1)
			{
				real node_scale;

				if (compressed)
				{
					animation_get_keyframe_scale(animation, (real)frame_index, (short)scale_index++, node_index, &node_scale);
				}
				else
				{
					node_scale = *(real const *)data;
					data += sizeof(real);
				}

				orientation->scale = (node_scale * scale + one_minus_scale) * orientation->scale;
			}

			scale_flags >>= 1;
		}

		match_assert(THIS_FILE, 554, compressed || ((byte *)data-(byte *)animation_get_frame_data(animation, frame_index)==animation->frame_size));
	}
}

void overlay_animation_apply_continuous(struct animation const *animation, real real_frame_index, real_orientation *node_orientations)
{
	real fraction = (real)fmod(real_frame_index, 1.0);
	short frame_index = (short)fast_ftol((real)floor(fabs(real_frame_index)));

	if (real_frame_index < 0.0f || real_frame_index > animation->frame_count)
	{
		error(_error_silent, "### ERROR animation frame index out of bounds A(%f,%x) -- tell Bernie!!", real_frame_index, *(long *)&real_frame_index);
	}

	if (frame_index >= animation->frame_count)
	{
		frame_index = animation->frame_count - 1;
		real_frame_index = (real)frame_index;
		fraction = 1.0f;
	}

	if (animation->type == _animation_overlay)
	{
		boolean compressed = TEST_FLAG(animation->flags, _animation_compressed_bit) && (hs_model_animation_compression_enabled || !animation->compressed_data_offset);
		short next_frame_index = frame_index == animation->frame_count - 1 ? 0 : frame_index + 1;
		byte *data = (byte *)animation_get_frame_data(animation, frame_index);
		byte *next_data = (byte *)animation_get_frame_data(animation, next_frame_index);
		short node_index;
		long rotation_index = 0;
		long translation_index = 0;
		long scale_index = 0;
		unsigned long translation_flags;
		unsigned long rotation_flags;
		unsigned long scale_flags;

		for (node_index = 0; node_index < animation->node_count; node_index++)
		{
			real_orientation *orientation = &node_orientations[node_index];

			if ((node_index & (LONG_BITS - 1)) == 0)
			{
				short long_index = node_index >> LONG_BITS_BITS;

				translation_flags = animation->nodes_with_translation_flags[long_index];
				rotation_flags = animation->nodes_with_rotation_flags[long_index];
				scale_flags = animation->nodes_with_scale_flags[long_index];
			}

			if (rotation_flags & 1)
			{
				real_quaternion rotation;

				if (compressed)
				{
					animation_get_keyframe_rotation(animation, (real)frame_index, (short)rotation_index++, node_index, &rotation);
				}
				else
				{
					real_quaternion this_rotation;
					real_quaternion next_rotation;

					quaternion_decompress_8byte((struct compressed_quaternion_8byte const *)data, &this_rotation);
					data += sizeof(struct compressed_quaternion_8byte);
					quaternion_decompress_8byte((struct compressed_quaternion_8byte const *)next_data, &next_rotation);
					next_data += sizeof(struct compressed_quaternion_8byte);
					quaternions_interpolate_and_normalize(&this_rotation, &next_rotation, fraction, &rotation);
				}

				quaternions_multiply(&rotation, &orientation->rotation, &orientation->rotation);
			}

			rotation_flags >>= 1;

			if (translation_flags & 1)
			{
				real_point3d translation;

				if (compressed)
				{
					animation_get_keyframe_translation(animation, real_frame_index, (short)translation_index++, node_index, &translation);
				}
				else
				{
					real_point3d const *this_translation = (real_point3d const *)data;
					real_point3d const *next_translation = (real_point3d const *)next_data;

					data += sizeof(real_point3d);
					next_data += sizeof(real_point3d);
					points_interpolate(this_translation, next_translation, fraction, &translation);
				}

				orientation->translation.x = translation.x + orientation->translation.x;
				orientation->translation.y = translation.y + orientation->translation.y;
				orientation->translation.z = translation.z + orientation->translation.z;
			}

			translation_flags >>= 1;

			if (scale_flags & 1)
			{
				real node_scale;

				if (compressed)
				{
					animation_get_keyframe_scale(animation, real_frame_index, (short)scale_index++, node_index, &node_scale);
				}
				else
				{
					real this_scale;
					real next_scale;

					this_scale = *(real const *)data;
					data += sizeof(real);
					next_scale = *(real const *)next_data;
					next_data += sizeof(real);
					scalars_interpolate(this_scale, next_scale, fraction, &node_scale);
				}

				orientation->scale = node_scale * orientation->scale;
			}

			scale_flags >>= 1;
		}

		match_assert(THIS_FILE, 693, compressed || ((byte *)data-(byte *)animation_get_frame_data(animation, frame_index)==animation->frame_size));
		match_assert(THIS_FILE, 694, compressed || ((byte *)next_data-(byte *)animation_get_frame_data(animation, next_frame_index)==animation->frame_size));
	}
}

void overlay_animation_apply_continuous_scaled(struct animation const *animation, real real_frame_index, real scale, real_orientation *node_orientations)
{
	real one_minus_scale = 1.0f - scale;
	real fraction = (real)fmod(real_frame_index, 1.0);
	short frame_index = (short)fast_ftol((real)floor(real_frame_index));

	if (real_frame_index < 0.0f || real_frame_index > animation->frame_count)
	{
#ifdef DEBUG
		error(_error_silent, "### ERROR animation frame index out of bounds B(%f,%x) -- tell Bernie!!", real_frame_index, *(long *)&real_frame_index);
#endif
	}

	if (frame_index >= animation->frame_count)
	{
		frame_index = animation->frame_count - 1;
		real_frame_index = (real)frame_index;
		fraction = 1.0f;
	}

	if (animation->type == _animation_overlay)
	{
		boolean compressed = TEST_FLAG(animation->flags, _animation_compressed_bit) && (hs_model_animation_compression_enabled || !animation->compressed_data_offset);
		short next_frame_index = frame_index == animation->frame_count - 1 ? 0 : frame_index + 1;
		byte *data = (byte *)animation_get_frame_data(animation, frame_index);
		byte *next_data = (byte *)animation_get_frame_data(animation, next_frame_index);
		short node_index;
		long rotation_index = 0;
		long translation_index = 0;
		long scale_index = 0;
		unsigned long translation_flags;
		unsigned long rotation_flags;
		unsigned long scale_flags;

		for (node_index = 0; node_index < animation->node_count; node_index++)
		{
			real_orientation *orientation = &node_orientations[node_index];

			if ((node_index & (LONG_BITS - 1)) == 0)
			{
				short long_index = node_index >> LONG_BITS_BITS;

				translation_flags = animation->nodes_with_translation_flags[long_index];
				rotation_flags = animation->nodes_with_rotation_flags[long_index];
				scale_flags = animation->nodes_with_scale_flags[long_index];
			}

			if (rotation_flags & 1)
			{
				real_quaternion rotation;

				if (compressed)
				{
					animation_get_keyframe_rotation(animation, (real)frame_index, (short)rotation_index++, node_index, &rotation);
				}
				else
				{
					real_quaternion this_rotation;
					real_quaternion next_rotation;

					quaternion_decompress_8byte((struct compressed_quaternion_8byte const *)data, &this_rotation);
					data += sizeof(struct compressed_quaternion_8byte);
					quaternion_decompress_8byte((struct compressed_quaternion_8byte const *)next_data, &next_rotation);
					next_data += sizeof(struct compressed_quaternion_8byte);
					quaternions_interpolate_and_normalize(&this_rotation, &next_rotation, fraction, &rotation);
				}

				quaternions_interpolate_and_normalize(global_identity_quaternion, &rotation, scale, &rotation);
				quaternions_multiply(&rotation, &orientation->rotation, &orientation->rotation);
			}

			rotation_flags >>= 1;

			if (translation_flags & 1)
			{
				real_point3d translation;

				if (compressed)
				{
					animation_get_keyframe_translation(animation, real_frame_index, (short)translation_index++, node_index, &translation);
				}
				else
				{
					real_point3d const *this_translation = (real_point3d const *)data;
					real_point3d const *next_translation = (real_point3d const *)next_data;

					data += sizeof(real_point3d);
					next_data += sizeof(real_point3d);
					points_interpolate(this_translation, next_translation, fraction, &translation);
				}

				orientation->translation.x = translation.x * scale + orientation->translation.x;
				orientation->translation.y = translation.y * scale + orientation->translation.y;
				orientation->translation.z = translation.z * scale + orientation->translation.z;
			}

			translation_flags >>= 1;

			if (scale_flags & 1)
			{
				real node_scale;

				if (compressed)
				{
					animation_get_keyframe_scale(animation, real_frame_index, (short)scale_index++, node_index, &node_scale);
				}
				else
				{
					real this_scale;
					real next_scale;

					this_scale = *(real const *)data;
					data += sizeof(real);
					next_scale = *(real const *)next_data;
					next_data += sizeof(real);
					scalars_interpolate(this_scale, next_scale, fraction, &node_scale);
				}

				orientation->scale = (node_scale * scale + one_minus_scale) * orientation->scale;
			}

			scale_flags >>= 1;
		}

		match_assert(THIS_FILE, 820, compressed || ((byte *)data-(byte *)animation_get_frame_data(animation, frame_index)==animation->frame_size));
		match_assert(THIS_FILE, 821, compressed || ((byte *)next_data-(byte *)animation_get_frame_data(animation, next_frame_index)==animation->frame_size));
	}
}

void aiming_screen_apply(struct animation const *animation, struct animation_aiming_screen_bounds const *bounds, real yaw, real pitch, real_orientation *node_orientations)
{
	short yaw_frame_count = bounds->negative_yaw_frame_count + bounds->positive_yaw_frame_count + 1;
	short pitch_frame_count = bounds->negative_pitch_frame_count + bounds->positive_pitch_frame_count + 1;

	if (animation->type == _animation_overlay
		&& animation->frame_count >= yaw_frame_count * pitch_frame_count)
	{
		boolean compressed = animation_is_compressed(animation);
		real yaw_delta = yaw < 0.0f ? bounds->negative_yaw_delta : bounds->positive_yaw_delta;
		real yaw_offset = yaw_delta == 0.0f ? 0.0f : yaw / yaw_delta;
		short yaw_frame_index = (short)yaw_offset;
		real d0 = (real)fmod(yaw_offset, 1.0);
		real pitch_delta;
		real pitch_offset;
		short pitch_frame_index;
		real d1;

		if (d0 < 0.0f)
		{
			yaw_frame_index--;
			d0 += 1.0f;
		}

		if (yaw_frame_index >= bounds->positive_yaw_frame_count)
		{
			yaw_frame_index = bounds->positive_yaw_frame_count - 1;
			d0 = 1.0f;
		}

		if (yaw_frame_index < -bounds->negative_yaw_frame_count)
		{
			yaw_frame_index = -bounds->negative_yaw_frame_count;
			d0 = 0.0f;
		}

		yaw_frame_index += bounds->negative_yaw_frame_count;

		match_vassert(THIS_FILE, 869, d0>=0.0f && d0<=1.0f, csprintf(temporary, "d0==%f direction(%f) yaw_delta(%f,%f)", d0, yaw, bounds->negative_yaw_delta, bounds->positive_yaw_delta));

		pitch_delta = pitch < 0.0f ? bounds->negative_pitch_delta : bounds->positive_pitch_delta;
		pitch_offset = pitch_delta == 0.0f ? 0.0f : pitch / pitch_delta;
		pitch_frame_index = (short)pitch_offset;
		d1 = (real)fmod(pitch_offset, 1.0);

		if (d1 < 0.0f)
		{
			pitch_frame_index--;
			d1 += 1.0f;
		}

		if (pitch_frame_index >= bounds->positive_pitch_frame_count)
		{
			pitch_frame_index = bounds->positive_pitch_frame_count - 1;
			d1 = 1.0f;
		}

		if (pitch_frame_index < -bounds->negative_pitch_frame_count)
		{
			pitch_frame_index = -bounds->negative_pitch_frame_count;
			d1 = 0.0f;
		}

		pitch_frame_index += bounds->negative_pitch_frame_count;

		if (pitch_frame_index >= 0 && pitch_frame_index < pitch_frame_count
			&& yaw_frame_index >= 0 && yaw_frame_index < yaw_frame_count)
		{
			short next_yaw_frame_index = yaw_frame_index + 1 == yaw_frame_count ? yaw_frame_index : yaw_frame_index + 1;
			short next_pitch_frame_index = pitch_frame_index + 1 == pitch_frame_count ? pitch_frame_index : pitch_frame_index + 1;
			short frame_index00 = pitch_frame_index * yaw_frame_count + yaw_frame_index;
			short frame_index01 = pitch_frame_index * yaw_frame_count + next_yaw_frame_index;
			short frame_index10 = next_pitch_frame_index * yaw_frame_count + yaw_frame_index;
			short frame_index11 = next_pitch_frame_index * yaw_frame_count + next_yaw_frame_index;
			byte *data00 = (byte *)animation_get_frame_data(animation, frame_index00);
			byte *data01 = (byte *)animation_get_frame_data(animation, frame_index01);
			byte *data10 = (byte *)animation_get_frame_data(animation, frame_index10);
			byte *data11 = (byte *)animation_get_frame_data(animation, frame_index11);
			short node_index;
			short rotation_index = 0;
			short translation_index = 0;
			unsigned long translation_flags;
			unsigned long rotation_flags;

			for (node_index = 0; node_index < animation->node_count; node_index++)
			{
				real_orientation *orientation = &node_orientations[node_index];

				if ((node_index & (LONG_BITS - 1)) == 0)
				{
					short long_index = node_index >> LONG_BITS_BITS;

					translation_flags = animation->nodes_with_translation_flags[long_index];
					rotation_flags = animation->nodes_with_rotation_flags[long_index];
				}

				if (rotation_flags & 1)
				{
					real_quaternion rotation00;
					real_quaternion rotation01;
					real_quaternion rotation10;
					real_quaternion rotation11;
					real_quaternion rotation0;
					real_quaternion rotation1;
					real_quaternion rotation;

					if (compressed)
					{
						animation_get_keyframe_rotation(animation, (real)frame_index00, (short)rotation_index, node_index, &rotation00);
						animation_get_keyframe_rotation(animation, (real)frame_index01, (short)rotation_index, node_index, &rotation01);
						animation_get_keyframe_rotation(animation, (real)frame_index10, (short)rotation_index, node_index, &rotation10);
						animation_get_keyframe_rotation(animation, (real)frame_index11, (short)rotation_index, node_index, &rotation11);
						rotation_index++;
					}
					else
					{
						quaternion_decompress_8byte((struct compressed_quaternion_8byte const *)data00, &rotation00);
						data00 += sizeof(struct compressed_quaternion_8byte);
						quaternion_decompress_8byte((struct compressed_quaternion_8byte const *)data01, &rotation01);
						data01 += sizeof(struct compressed_quaternion_8byte);
						quaternion_decompress_8byte((struct compressed_quaternion_8byte const *)data10, &rotation10);
						data10 += sizeof(struct compressed_quaternion_8byte);
						quaternion_decompress_8byte((struct compressed_quaternion_8byte const *)data11, &rotation11);
						data11 += sizeof(struct compressed_quaternion_8byte);
					}

					quaternions_interpolate_and_normalize(&rotation00, &rotation01, d0, &rotation0);
					quaternions_interpolate_and_normalize(&rotation10, &rotation11, d0, &rotation1);
					quaternions_interpolate_and_normalize(&rotation0, &rotation1, d1, &rotation);
					quaternions_multiply(&rotation, &orientation->rotation, &orientation->rotation);
				}

				rotation_flags >>= 1;

				if (translation_flags & 1)
				{
					real_point3d translation00;
					real_point3d translation01;
					real_point3d translation10;
					real_point3d translation11;
					real one_minus_d0 = 1.0f - d0;
					real one_minus_d1 = 1.0f - d1;

					if (compressed)
					{
						animation_get_keyframe_translation(animation, (real)frame_index00, (short)translation_index, node_index, &translation00);
						animation_get_keyframe_translation(animation, (real)frame_index01, (short)translation_index, node_index, &translation01);
						animation_get_keyframe_translation(animation, (real)frame_index10, (short)translation_index, node_index, &translation10);
						animation_get_keyframe_translation(animation, (real)frame_index11, (short)translation_index, node_index, &translation11);
						translation_index++;
					}
					else
					{
						translation00 = *(real_point3d const *)data00;
						data00 += sizeof(real_point3d);
						translation01 = *(real_point3d const *)data01;
						data01 += sizeof(real_point3d);
						translation10 = *(real_point3d const *)data10;
						data10 += sizeof(real_point3d);
						translation11 = *(real_point3d const *)data11;
						data11 += sizeof(real_point3d);
					}

					orientation->translation.x += (translation00.x * one_minus_d0 + translation01.x * d0) * one_minus_d1 + (translation10.x * one_minus_d0 + translation11.x * d0) * d1;
					orientation->translation.y += (translation00.y * one_minus_d0 + translation01.y * d0) * one_minus_d1 + (translation10.y * one_minus_d0 + translation11.y * d0) * d1;
					orientation->translation.z += (translation00.z * one_minus_d0 + translation01.z * d0) * one_minus_d1 + (translation10.z * one_minus_d0 + translation11.z * d0) * d1;
				}

				translation_flags >>= 1;
			}
		}
	}
}

void animation_get_root_matrix(struct model const *model, struct animation const *animation, short frame_index, real_matrix4x3 *matrix)
{
	real_orientation node_orientations[MAXIMUM_NODES_PER_MODEL];

	animation_get_node_orientations(model, animation, frame_index, node_orientations);
	matrix4x3_from_point_and_quaternion(matrix, &node_orientations[0].translation, &node_orientations[0].rotation);
}

void animation_get_root_velocity(struct model const *model, struct animation const *animation, short frame_index, real_vector3d *velocity)
{
	real_orientation node_orientations[MAXIMUM_NODES_PER_MODEL];
	real_orientation previous_node_orientations[MAXIMUM_NODES_PER_MODEL];

	match_assert(THIS_FILE, 221, animation->frame_count>1);

	if (frame_index == 0)
	{
		frame_index = 1;
	}

	animation_get_node_orientations(model, animation, frame_index, node_orientations);
	animation_get_node_orientations(model, animation, (short)(frame_index - 1), previous_node_orientations);

	velocity->i = node_orientations[0].translation.x - previous_node_orientations[0].translation.x;
	velocity->j = node_orientations[0].translation.y - previous_node_orientations[0].translation.y;
	velocity->k = node_orientations[0].translation.z - previous_node_orientations[0].translation.z;
}
