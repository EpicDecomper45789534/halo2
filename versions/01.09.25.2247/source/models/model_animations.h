#ifndef __MODEL_ANIMATIONS_H__
#define __MODEL_ANIMATIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "models/model_animation_definitions.h"

/* ---------- constants */

enum
{
	_animation_running = 0,
	_animation_key_frame,
	_animation_will_restart_on_next_frame,
	_animation_restarted,
	_animation_looped,
	NUMBER_OF_ANIMATION_UPDATE_RESULTS
};

enum
{
	animation_update_kind_render_only = 0,
	animation_update_kind_affects_game_state
};

/* ---------- types */

struct model;

/* ---------- prototypes */

boolean animation_is_compressed(struct animation const *animation);
#ifdef DEBUG
short build_damage_animation_index(short damage_type, short damage_direction, short damage_part);
#else
#define build_damage_animation_index(damage_type, damage_direction, damage_part) \
	(((damage_type) * NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS + (damage_direction)) * NUMBER_OF_DAMAGE_PARTS + (damage_part))
#endif
void animation_get_x_offsets(struct animation const *animation, real *key_frame_offset_reference, real *last_frame_offset_reference);
void animation_frame_get_xy_translation(struct animation const *animation, short frame_index, real_vector2d *offset);
void animation_set_frame_size(struct animation *animation);
void quaternion_decompress_8byte(struct compressed_quaternion_8byte const *compressed, real_quaternion *decompressed);
void quaternion_decompress_6byte(struct compressed_quaternion_6byte const *compressed, real_quaternion *decompressed);
void quaternion_decompress_6byte_renormalized(struct compressed_quaternion_6byte const *compressed, real_quaternion *decompressed);
void quaternion_compress_8byte(real_quaternion const *decompressed, struct compressed_quaternion_8byte *compressed);
void quaternion_compress_6byte(real_quaternion const *decompressed, struct compressed_quaternion_6byte *compressed);
void animation_graph_node_matrices_from_orientations(long animation_graph_index, real_matrix4x3 *node_matrices, real_orientation const *node_orientations, real_point3d const *translation, real_vector3d const *forward, real_vector3d const *up);
void interpolate_node_orientations(short node_count, real_orientation *original_node_orientations, real_orientation *target_node_orientations, short frame_index, short frame_count);
short animation_graph_get_animation_by_name(long animation_graph_index, char const *name);
short animation_choose_random_permutation_internal(long update_kind, long animation_graph_index, short animation_index);
__inline short animation_choose_random_permutation(long animation_graph_index, short animation_index)
{
	return animation_choose_random_permutation_internal(animation_update_kind_affects_game_state, animation_graph_index, animation_index);
}
void inverse_kinematics_adjust_matrices(real_matrix4x3 *desired_hand_matrix, real_matrix4x3 *shoulder_matrix, real_matrix4x3 *elbow_matrix, real_matrix4x3 *hand_matrix);
short animation_update_internal(long update_kind, long animation_graph_index, struct animation_state *state, long *triggered_sound_index);
__inline short animation_update(long animation_graph_index, struct animation_state *state, long *triggered_sound_index)
{
	return animation_update_internal(animation_update_kind_affects_game_state, animation_graph_index, state, triggered_sound_index);
}
void animation_get_node_orientations(struct model const *model, struct animation const *animation, short frame_index, real_orientation *node_orientations);
void replacement_animation_apply(struct animation const *animation, short frame_index, real_orientation *node_orientations);
void overlay_animation_apply(struct animation const *animation, short frame_index, real_orientation *node_orientations);
void overlay_animation_apply_scaled(struct animation const *animation, short frame_index, real scale, real_orientation *node_orientations);
void overlay_animation_apply_continuous(struct animation const *animation, real real_frame_index, real_orientation *node_orientations);
void overlay_animation_apply_continuous_scaled(struct animation const *animation, real real_frame_index, real scale, real_orientation *node_orientations);
void aiming_screen_apply(struct animation const *animation, struct animation_aiming_screen_bounds const *bounds, real yaw, real pitch, real_orientation *node_orientations);
void animation_get_root_matrix(struct model const *model, struct animation const *animation, short frame_index, real_matrix4x3 *matrix);
void animation_get_root_velocity(struct model const *model, struct animation const *animation, short frame_index, real_vector3d *velocity);

#endif
