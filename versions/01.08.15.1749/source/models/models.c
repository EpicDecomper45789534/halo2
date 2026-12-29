/* ---------- headers */

#include <stdio.h>
#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\models\\models.c"

enum
{
	MAXIMUM_FILTHY_PARTS_PER_MODEL = 32
};

enum
{
	_shader_model_two_pass_bit = 3
};

/* ---------- macros */

#define model_definition_get(index) ((struct model *)tag_get(MODEL_DEFINITION_TAG, index))

/* ---------- prototypes */

static void render_model_parts(struct model *model, byte const *region_permutations, struct render_skinning const *skinning, long object_index, short geometry_detail_level_index, short forced_shader_permutation_index, unsigned long flags);
static void model_geometry_part_build_tangent_matrices(struct model_geometry_part *part);

/* ---------- globals */

boolean render_model_no_geometry;
boolean render_model_nodes;
boolean render_model_markers;
boolean render_model_vertex_counts;
boolean render_model_index_counts;

extern boolean rasterizer_model_cortana_hack;

/* ---------- public code */

void model_interpolate_node_orientations(struct model const *model, real_orientation const *previous_orientations, real_orientation *node_orientations, short frame_index, short frame_count)
{
	real t = (real)(frame_index + 1) / (real)frame_count;
	real one_minus_t = 1.0f - t;
	short node_index;

	match_assert(THIS_FILE, 453, frame_count>0);
	match_assert(THIS_FILE, 454, frame_index<frame_count);

	for (node_index = 0; node_index < model->nodes.count; node_index++)
	{
		real_orientation *orientation = &node_orientations[node_index];
		real_orientation const *previous = &previous_orientations[node_index];

		orientation->scale = one_minus_t * previous->scale + t * orientation->scale;
		quaternions_interpolate_and_normalize(&previous->rotation, &orientation->rotation, t, &orientation->rotation);
		orientation->translation.x = one_minus_t * previous->translation.x + t * orientation->translation.x;
		orientation->translation.y = one_minus_t * previous->translation.y + t * orientation->translation.y;
		orientation->translation.z = one_minus_t * previous->translation.z + t * orientation->translation.z;
	}
}

void model_get_node_orientations(struct model const *model, real_orientation *node_orientations)
{
	short node_index;

	for (node_index = 0; node_index < model->nodes.count; node_index++)
	{
		struct model_node const *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, struct model_node);

		node_orientations[node_index].rotation = node->default_rotation;
		node_orientations[node_index].translation = node->default_translation;
		node_orientations[node_index].scale = 1.0f;
	}
}

void model_get_node_matrices(struct model const *model, real_matrix4x3 *node_matrices, real_point3d const *translation, real_vector3d const *forward, real_vector3d const *up)
{
	short node_queue[MAXIMUM_NODES_PER_MODEL];
	short read_index;
	short write_index;

	node_queue[0] = 0;
	read_index = 0;
	write_index = 1;

	do
	{
		short node_index = node_queue[read_index++];
		struct model_node const *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, struct model_node);
		real_matrix4x3 matrix;

		matrix4x3_from_point_and_quaternion(&matrix, &node->default_translation, &node->default_rotation);

		if (node_index == 0)
		{
			matrix4x3_from_point_and_vectors(node_matrices,
				translation ? translation : global_origin3d,
				forward ? forward : global_forward3d,
				up ? up : global_up3d);
			matrix4x3_multiply(node_matrices, &matrix, node_matrices);
		}
		else
		{
			match_assert(THIS_FILE, 524, node->parent_node_index!=NONE);
			matrix4x3_multiply(&node_matrices[node->parent_node_index], &matrix, &node_matrices[node_index]);
		}

		if (node->next_sibling_node_index != NONE)
		{
			node_queue[write_index++] = node->next_sibling_node_index;
		}

		if (node->first_child_node_index != NONE)
		{
			node_queue[write_index++] = node->first_child_node_index;
		}
	}
	while (read_index != write_index);
}

void model_node_matrices_from_orientations(struct model const *model, real_matrix4x3 *node_matrices, real_orientation const *node_orientations, real_point3d const *translation, real_vector3d const *forward, real_vector3d const *up)
{
	real_matrix4x3 root_matrix;

	matrix4x3_from_point_and_vectors(&root_matrix, translation, forward, up);

	if (model->nodes.count > 0)
	{
		short node_queue[MAXIMUM_NODES_PER_MODEL];
		short read_index = 0;
		short write_index = 1;

		node_queue[0] = 0;

		do
		{
			short node_index = node_queue[read_index++];
			struct model_node const *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, struct model_node);
			real_matrix4x3 const *parent_matrix = node_index == 0 ? &root_matrix : &node_matrices[node->parent_node_index];
			real_matrix4x3 matrix;

			matrix4x3_from_orientation(&matrix, &node_orientations[node_index]);
			matrix4x3_multiply(parent_matrix, &matrix, &node_matrices[node_index]);

			if (node->next_sibling_node_index != NONE)
			{
				node_queue[write_index++] = node->next_sibling_node_index;
			}

			if (node->first_child_node_index != NONE)
			{
				node_queue[write_index++] = node->first_child_node_index;
			}
		}
		while (read_index != write_index);
	}
}

short model_find_marker(long model_index, char const *name)
{
	if (model_index != NONE && name && name[0])
	{
		struct model const *model = model_definition_get(model_index);
		short low = 0;
		short high = (short)model->markers.count - 1;

		while (low <= high)
		{
			short middle = (low + high) / 2;
			struct model_marker const *marker = TAG_BLOCK_GET_ELEMENT(&model->markers, middle, struct model_marker);
			int comparison = _stricmp(name, marker->name);

			if (comparison == 0)
			{
				return middle;
			}

			if (comparison < 0)
			{
				high = middle - 1;
			}
			else
			{
				low = middle + 1;
			}
		}
	}

	return NONE;
}

real_matrix4x3 *model_get_default_inverse_matrix(struct model *model, short node_index)
{
	return &TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, struct model_node)->runtime_default_inverse_matrix;
}

short model_find_node(long model_index, char const *name)
{
	if (model_index != NONE)
	{
		struct model const *model = model_definition_get(model_index);
		short node_index;

		for (node_index = 0; node_index < model->nodes.count; node_index++)
		{
			struct model_node const *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, struct model_node);

			if (csstrcmp(node->name, name) == 0)
			{
				return node_index;
			}
		}
	}

	return NONE;
}

void render_model(long model_index, real pixels, real_matrix4x3 const *node_matrices, byte const *region_permutations, real_rgb_color const *change_colors, real const *function_values, struct render_lighting const *lighting, real_point3d const *centroid, real radius, struct render_model_effect const *effect, long object_index, short forced_shader_permutation_index, unsigned long flags)
{
	struct model *model = model_definition_get(model_index);

	profile_function_enter(render_model)

		match_assert(THIS_FILE, 85, lighting);

		rasterizer_model_cortana_hack = model->node_list_checksum == 0x769C097 && TEST_FLAG(global_scenario_get()->flags, 0);

		if (pixels >= model->detail_cutoff_pixels[0] || TEST_FLAG(flags, _render_model_shadow_bit))
		{
			static byte default_region_permutations[MAXIMUM_REGIONS_PER_MODEL];
			static struct render_model_effect default_effect;
			static real_rgb_color default_change_colors[4];
			static real default_function_values[4];

			real_matrix4x3 skinning_matrices[MAXIMUM_NODES_PER_MODEL];
			short geometry_detail_level_index;
			boolean shadow;

			if (!region_permutations) region_permutations = default_region_permutations;
			if (!effect) effect = &default_effect;
			if (!change_colors) change_colors = default_change_colors;
			if (!function_values) function_values = default_function_values;
			if (!centroid) centroid = &node_matrices->position;

			if (node_matrices)
			{
				short node_index;

				for (node_index = 0; node_index < model->nodes.count; node_index++)
				{
					struct model_node *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, struct model_node);

					matrix4x3_multiply(&node_matrices[node_index], &node->runtime_default_inverse_matrix, &skinning_matrices[node_index]);
				}
			}
			else
			{
				short node_index;

				for (node_index = 0; node_index < model->nodes.count; node_index++)
				{
					skinning_matrices[node_index] = render.frustum.world_to_view;
				}
			}

			geometry_detail_level_index = NUMBER_OF_DETAIL_LEVELS_PER_MODEL - 1;

			while (geometry_detail_level_index > 0 && pixels < model->detail_cutoff_pixels[geometry_detail_level_index])
			{
				geometry_detail_level_index--;
			}

			if (rasterizer_debug_options.debug_model_lod != NONE)
			{
				geometry_detail_level_index = PIN(rasterizer_debug_options.debug_model_lod, 0, NUMBER_OF_DETAIL_LEVELS_PER_MODEL - 1);
			}

			match_assert(THIS_FILE, 165, geometry_detail_level_index>=0 && geometry_detail_level_index<NUMBER_OF_DETAIL_LEVELS_PER_MODEL);

			shadow = TEST_FLAG(flags, _render_model_shadow_bit);

			if (!shadow)
			{
				if (render_model_nodes)
				{
					short node_index;

					for (node_index = 0; node_index < model->nodes.count; node_index++)
					{
						struct model_node *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, struct model_node);

						if (node->parent_node_index != NONE)
						{
							render_debug_line(TRUE, &node_matrices[node_index].position, &node_matrices[node->parent_node_index].position, global_real_argb_white);
						}

						render_debug_matrix(TRUE, &node_matrices[node_index], 0.05f);
					}
				}

				if (render_model_markers)
				{
					short marker_index;

					for (marker_index = 0; marker_index < model->markers.count; marker_index++)
					{
						struct model_marker *marker = TAG_BLOCK_GET_ELEMENT(&model->markers, marker_index, struct model_marker);
						short instance_index;

						for (instance_index = 0; instance_index < marker->instances.count; instance_index++)
						{
							struct model_marker_instance *instance = TAG_BLOCK_GET_ELEMENT(&marker->instances, instance_index, struct model_marker_instance);

							if ((char)region_permutations[instance->region_index] == instance->permutation_index)
							{
								real_matrix4x3 matrix;

								matrix4x3_from_point_and_quaternion(&matrix, &instance->translation, &instance->rotation);
								matrix4x3_multiply(&node_matrices[instance->node_index], &matrix, &matrix);
								render_debug_matrix(FALSE, &matrix, 0.05f);
								render_debug_string_at_point(FALSE, &matrix.position, marker->name, global_real_argb_white);
							}
						}
					}
				}

				if (render_model_vertex_counts || render_model_index_counts)
				{
					short highest_detail_level_index = geometry_detail_level_index;
					boolean triangle_list = FALSE;
					short index_count = 0;
					short vertex_count = 0;
					short region_index;
					real text_height;

					for (region_index = 0; region_index < model->regions.count; region_index++)
					{
						struct model_region *region = TAG_BLOCK_GET_ELEMENT(&model->regions, region_index, struct model_region);
						char permutation_index = region_permutations[region_index];

						if (permutation_index != NONE)
						{
							struct model_region_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, struct model_region_permutation);
							short actual_detail_level_index = geometry_detail_level_index + 1;
							short geometry_index;

							while (actual_detail_level_index < NUMBER_OF_DETAIL_LEVELS_PER_MODEL &&
								permutation->geometry_indices[actual_detail_level_index] == permutation->geometry_indices[geometry_detail_level_index])
							{
								actual_detail_level_index++;
							}

							match_assert(THIS_FILE, 247, actual_detail_level_index > 0);
							actual_detail_level_index--;
							match_assert(THIS_FILE, 249, (actual_detail_level_index >= 0) && (actual_detail_level_index < NUMBER_OF_DETAIL_LEVELS_PER_MODEL));

							highest_detail_level_index = MAX(highest_detail_level_index, actual_detail_level_index);
							geometry_index = permutation->geometry_indices[geometry_detail_level_index];

							if (geometry_index != NONE)
							{
								struct model_geometry *geometry = TAG_BLOCK_GET_ELEMENT(&model->geometries, geometry_index, struct model_geometry);
								short part_index;

								for (part_index = 0; part_index < geometry->parts.count; part_index++)
								{
									struct model_geometry_part *part = TAG_BLOCK_GET_ELEMENT(&geometry->parts, part_index, struct model_geometry_part);

									vertex_count += part->vertex_buffer.count;

									switch (part->triangle_buffer.type)
									{
									case 0:
										index_count += (short)part->triangle_buffer.count * 3;
										triangle_list = TRUE;
										break;

									case 1:
										index_count += (word)part->triangle_buffer.count + 2;
										break;

									default:
										match_assert(THIS_FILE, 276, !"unreachable");
										break;
									}
								}
							}
						}
					}

					text_height = (real)fabs(render.frustum.world_to_view.forward.k * centroid->x +
						render.frustum.world_to_view.left.k * centroid->y +
						render.frustum.world_to_view.up.k * centroid->z +
						render.frustum.world_to_view.position.z) / render.frustum.projection_world_to_screen.i * pixels * 0.5f;

					if (text_height > 0.0001f)
					{
						real_argb_color const *colors[NUMBER_OF_DETAIL_LEVELS_PER_MODEL];
						real_argb_color const *color;
						char string[256];
						real_point3d position;

						colors[0] = global_real_argb_blue;
						colors[1] = global_real_argb_green;
						colors[2] = global_real_argb_yellow;
						colors[3] = global_real_argb_orange;
						colors[4] = global_real_argb_red;

						color = colors[highest_detail_level_index];

						if (triangle_list && (game_time_get() + model_index) % TICKS_PER_SECOND < TICKS_PER_SECOND / 2)
						{
							color = global_real_argb_white;
						}

						csstrcpy(string, "");

						if (render_model_vertex_counts)
						{
							_snprintf(string + csstrlen(string), sizeof(string) - csstrlen(string), "%d", vertex_count);
						}

						if (render_model_vertex_counts && render_model_index_counts)
						{
							_snprintf(string + csstrlen(string), sizeof(string) - csstrlen(string), "/");
						}

						if (render_model_index_counts)
						{
							_snprintf(string + csstrlen(string), sizeof(string) - csstrlen(string), "%d", index_count);
						}

						position = *centroid;
						position.z += text_height;
						render_debug_string_at_point(FALSE, &position, string, color);
					}
				}
			}

			{
				struct rasterizer_model_begin_parameters parameters;

				parameters.unique_id = object_index;
				parameters.lighting = *lighting;
				parameters.centroid = *centroid;
				parameters.radius = radius;
				parameters.effect = *effect;
				parameters.skinning.node_matrices = skinning_matrices;
				parameters.animation.colors = change_colors;
				parameters.skinning.node_matrix_count = (short)model->nodes.count;
				parameters.animation.values = function_values;
				parameters.base_map_scale = model->base_map_scale;

				parameters.geometry_flags = TEST_FLAG(flags, _render_model_first_person_bit) ? 0x1F : 0;
				SET_FLAG(parameters.geometry_flags, 6, TEST_FLAG(flags, 2));
				SET_FLAG(parameters.geometry_flags, 7, TEST_FLAG(flags, 3));

				if (shadow)
				{
					rasterizer_environment_shadow_model_begin(&parameters);
				}
				else
				{
					rasterizer_model_begin(&parameters, FALSE);
				}

				render_model_parts(model, region_permutations, &parameters.skinning, object_index, geometry_detail_level_index, forced_shader_permutation_index, flags);

				if (shadow)
				{
					rasterizer_environment_shadow_model_end();
				}
				else
				{
					rasterizer_model_end();
				}
			}
		}

		rasterizer_model_cortana_hack = FALSE;

	profile_function_exit(render_model)
}

short model_get_marker_by_name(long model_index, char const *name, byte const *region_permutation_indices, short const *node_remapping_table, short node_count, real_matrix4x3 const *node_matrices, boolean mirrored, struct object_marker *markers, short maximum_marker_count)
{
	short marker_count = 0;
	short marker_index = model_find_marker(model_index, name);

	match_assert(THIS_FILE, 634, node_matrices);
	match_assert(THIS_FILE, 635, markers);

	if (marker_index != NONE)
	{
		struct model const *model = model_definition_get(model_index);
		struct model_marker const *marker = TAG_BLOCK_GET_ELEMENT(&model->markers, marker_index, struct model_marker);
		short instance_index;

		for (instance_index = 0; instance_index < marker->instances.count; instance_index++)
		{
			struct model_marker_instance const *instance = TAG_BLOCK_GET_ELEMENT(&marker->instances, instance_index, struct model_marker_instance);

			if (!region_permutation_indices || region_permutation_indices[instance->region_index] == instance->permutation_index)
			{
				struct object_marker *object_marker;

				if (marker_count >= maximum_marker_count)
				{
					break;
				}

				object_marker = &markers[marker_count++];

				object_marker->node_index = node_remapping_table ? node_remapping_table[instance->node_index] : instance->node_index;
				matrix4x3_from_point_and_quaternion(&object_marker->node_matrix, &instance->translation, &instance->rotation);

				match_assert(THIS_FILE, 659, object_marker->node_index>=0 && object_marker->node_index<(node_remapping_table ? node_count : model->nodes.count));
				matrix4x3_multiply(&node_matrices[object_marker->node_index], &object_marker->node_matrix, &object_marker->matrix);

				if (mirrored)
				{
					object_marker->matrix.left.i = -object_marker->matrix.left.i;
					object_marker->matrix.left.j = -object_marker->matrix.left.j;
					object_marker->matrix.left.k = -object_marker->matrix.left.k;
				}
			}
		}
	}

	return marker_count;
}

void model_build_tangent_matrices(struct model *model)
{
	short geometry_index;

	for (geometry_index = 0; geometry_index < model->geometries.count; geometry_index++)
	{
		struct model_geometry *geometry = TAG_BLOCK_GET_ELEMENT(&model->geometries, geometry_index, struct model_geometry);
		short part_index;

		for (part_index = 0; part_index < geometry->parts.count; part_index++)
		{
			model_geometry_part_build_tangent_matrices(TAG_BLOCK_GET_ELEMENT(&geometry->parts, part_index, struct model_geometry_part));
		}
	}
}

/* ---------- private code */

static void model_geometry_part_build_tangent_matrices(struct model_geometry_part *part)
{
}

static void render_model_parts(struct model *model, byte const *region_permutations, struct render_skinning const *skinning, long object_index, short geometry_detail_level_index, short forced_shader_permutation_index, unsigned long flags)
{
	boolean no_filthy_parts = flags & FLAG(_render_model_first_person_bit);
	short last_pass = TEST_FLAG(flags, _render_model_shadow_bit) ? 0 : 2;
	short pass;

	for (pass = 0; pass <= last_pass; pass++)
	{
		struct render_sort_filth filthy_sorts[MAXIMUM_FILTHY_PARTS_PER_MODEL];
		short filthy_count = 0;
		short region_index;
		short filthy_index;

		for (region_index = 0; region_index < model->regions.count; region_index++)
		{
			struct model_region *region = TAG_BLOCK_GET_ELEMENT(&model->regions, region_index, struct model_region);
			char permutation_index = region_permutations[region_index];

			if (permutation_index != NONE)
			{
				struct model_region_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, struct model_region_permutation);
				short geometry_index = permutation->geometry_indices[geometry_detail_level_index];

				if (!render_model_no_geometry && geometry_index != NONE)
				{
					struct model_geometry *geometry = TAG_BLOCK_GET_ELEMENT(&model->geometries, geometry_index, struct model_geometry);
					short part_index;

					for (part_index = 0; part_index < geometry->parts.count; part_index++)
					{
						struct model_geometry_part *part = TAG_BLOCK_GET_ELEMENT(&geometry->parts, part_index, struct model_geometry_part);
						struct model_shader_reference *shader_reference = TAG_BLOCK_GET_ELEMENT(&model->shaders, part->shader_index, struct model_shader_reference);
						struct shader *shader = (struct shader *)tag_get(SHADER_TAG, shader_reference->shader.index);

						if (shader_type_is_valid_for_model(shader->base.type) && !TEST_FLAG(part->flags, 0))
						{
							if (shader_type_is_transparent(shader->base.type))
							{
								if (pass == 2)
								{
									real_point3d centroid;

									match_assert(THIS_FILE, 380, !TEST_FLAG(flags, _render_model_shadow_bit));
									match_assert(THIS_FILE, 383, part->centroid_primary_node_index>=0 && part->centroid_primary_node_index<model->nodes.count);
									match_assert(THIS_FILE, 384, part->centroid_secondary_node_index>=0 && part->centroid_secondary_node_index<model->nodes.count);

									matrix4x3_transform_point(&skinning->node_matrices[part->centroid_primary_node_index], &part->centroid, &centroid);
									rasterizer_model_transparent_geometry_submit(shader,
										forced_shader_permutation_index ? forced_shader_permutation_index : shader_reference->permutation_index,
										&part->triangle_buffer, NONE, part->triangle_buffer.count, &part->vertex_buffer, NONE, &centroid, &filthy_sorts[filthy_count]);

									if (filthy_count < MAXIMUM_FILTHY_PARTS_PER_MODEL && filthy_sorts[filthy_count].group_presorted_index != NONE && !no_filthy_parts &&
										(part->next_filthy_part_index > 0 || part->prev_filthy_part_index > 0))
									{
										filthy_sorts[filthy_count].part_index = part_index;
										filthy_sorts[filthy_count].next_filthy_part_index = part->next_filthy_part_index;
										filthy_count++;
									}
								}
							}
							else if (shader->base.type == _shader_type_model && TEST_FLAG(((struct shader_model *)shader_get_and_verify_type(shader, _shader_type_model))->model.flags, _shader_model_two_pass_bit))
							{
								if (pass == 1)
								{
									match_assert(THIS_FILE, 407, !TEST_FLAG(flags, _render_model_shadow_bit));

									rasterizer_model_draw(shader,
										forced_shader_permutation_index ? forced_shader_permutation_index : shader_reference->permutation_index,
										&part->triangle_buffer, NONE, part->triangle_buffer.count, &part->vertex_buffer, NONE);
								}
							}
							else if (pass == 0)
							{
								if (TEST_FLAG(flags, _render_model_shadow_bit))
								{
									rasterizer_environment_shadow_model_draw(shader,
										forced_shader_permutation_index ? forced_shader_permutation_index : shader_reference->permutation_index,
										&part->triangle_buffer, &part->vertex_buffer);
								}
								else
								{
									rasterizer_model_draw(shader,
										forced_shader_permutation_index ? forced_shader_permutation_index : shader_reference->permutation_index,
										&part->triangle_buffer, NONE, part->triangle_buffer.count, &part->vertex_buffer, NONE);
									rasterizer_debug_model_vertices(object_index, skinning, part);
								}
							}
						}
					}
				}
			}
		}

		for (filthy_index = 0; filthy_index < filthy_count; filthy_index++)
		{
			short next_part_index = filthy_sorts[filthy_index].next_filthy_part_index;
			short other_index;

			for (other_index = 0; other_index < filthy_count; other_index++)
			{
				if (next_part_index == filthy_sorts[other_index].part_index && next_part_index > 0)
				{
					*filthy_sorts[filthy_index].next_group_presorted_index = filthy_sorts[other_index].group_presorted_index;
					*filthy_sorts[other_index].prev_group_presorted_index = filthy_sorts[filthy_index].group_presorted_index;
					break;
				}
			}
		}
	}
}
