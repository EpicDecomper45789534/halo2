#ifndef __MODELS_H__
#define __MODELS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "math/color_math.h"
#include "models/model_definitions.h"

/* ---------- constants */

/* render_model flags */
enum
{
	_render_model_first_person_bit = 0,
	_render_model_shadow_bit
};

/* ---------- forward declarations */

struct object_marker;

/* ---------- prototypes */

void model_get_node_orientations(struct model const *model, real_orientation *node_orientations);
void model_node_matrices_from_orientations(struct model const *model, real_matrix4x3 *node_matrices, real_orientation const *node_orientations, real_point3d const *translation, real_vector3d const *forward, real_vector3d const *up);
short model_find_marker(long model_index, char const *name);
void model_interpolate_node_orientations(struct model const *model, real_orientation const *previous_orientations, real_orientation *node_orientations, short frame_index, short frame_count);
void model_get_node_matrices(struct model const *model, real_matrix4x3 *node_matrices, real_point3d const *translation, real_vector3d const *forward, real_vector3d const *up);
real_matrix4x3 *model_get_default_inverse_matrix(struct model *model, short node_index);
short model_find_node(long model_index, char const *name);
short model_get_marker_by_name(long model_index, char const *name, byte const *region_permutation_indices, short const *node_remapping_table, short node_count, real_matrix4x3 const *node_matrices, boolean mirrored, struct object_marker *markers, short maximum_marker_count);
void model_build_tangent_matrices(struct model *model);
struct render_lighting;
struct render_model_effect;
void render_model(long model_index, real pixels, real_matrix4x3 const *node_matrices, byte const *region_permutations, real_rgb_color const *change_colors, real const *function_values, struct render_lighting const *lighting, real_point3d const *centroid, real radius, struct render_model_effect const *effect, long object_index, short forced_shader_permutation_index, unsigned long flags);

#endif
