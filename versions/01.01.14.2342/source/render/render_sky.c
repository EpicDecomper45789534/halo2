/*
RENDER_SKY.C
*/

/* ---------- headers */

#include <math.h>
#include <string.h>

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "objects/object_lights.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "render/render.h"
#include "render/render_sky.h"
#include "scenario/scenario.h"
#include "scenario/sky_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\render\\render_sky.c"

enum
{
	MAXIMUM_SHADER_FUNCTIONS_PER_SKY = 8,
	MAXIMUM_ANIMATIONS_PER_SKY = 8
};

/* ---------- public code */

void render_sky(
	void)
{
	match_assert(THIS_FILE, 38, !render.visible_sky_model || scenario_get_sky(render.visible_sky_index));

	if (render.visible_sky_model)
	{
		struct sky *sky = scenario_get_sky(render.visible_sky_index);
		struct model *model = (struct model *)tag_get('mode', sky->model.index);
		real_orientation node_orientations[MAXIMUM_NODES_PER_MODEL];
		real_matrix4x3 node_matrices[MAXIMUM_NODES_PER_MODEL];
		real shader_values[MAXIMUM_SHADER_FUNCTIONS_PER_SKY];
		short function_index;
		short light_index;
		real_matrix4x3 sky_matrix;
		struct render_lighting lighting;
		short node_index;

		model_get_node_orientations(model, node_orientations);

		if (sky->animation_graph.index!=NONE)
		{
			struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, sky->animation_graph.index);
			short animation_index;

			for (animation_index = 0; animation_index<sky->animations.count; animation_index++)
			{
				struct sky_animation *sky_animation = TAG_BLOCK_GET_ELEMENT(&sky->animations, animation_index, struct sky_animation);

				if (sky_animation->animation_index>=0 &&
					sky_animation->animation_index<animation_graph->animations.count &&
					sky_animation->period!=0.0f)
				{
					struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, sky_animation->animation_index, struct animation);

					if (animation->node_count==model->nodes.count)
					{
						static real animation_times[MAXIMUM_ANIMATIONS_PER_SKY];

						animation_times[animation_index] = (real)fmod(render.time_delta_since_tick_sec/sky_animation->period+animation_times[animation_index], 1.0);
						overlay_animation_apply_continuous(animation, animation->frame_count*animation_times[animation_index], node_orientations);
					}
				}
			}
		}

		model_node_matrices_from_orientations(model, node_matrices, node_orientations, global_origin3d, global_forward3d, global_up3d);

		for (function_index = 0; function_index<sky->shader_functions.count; function_index++)
		{
			struct sky_shader_function *shader_function = TAG_BLOCK_GET_ELEMENT(&sky->shader_functions, function_index, struct sky_shader_function);

			shader_values[function_index] = 1.0f;
		}

		for (light_index = 0; light_index<sky->lights.count; light_index++)
		{
			struct sky_light *light = TAG_BLOCK_GET_ELEMENT(&sky->lights, light_index, struct sky_light);

			if (light->lens_flare.index!=NONE)
			{
				struct object_marker marker;
				real_vector3d offset_vector;
				boolean valid = TRUE;

				if (csstrlen(light->lens_flare_marker_name))
				{
					if (model_get_marker_by_name(sky->model.index, light->lens_flare_marker_name, NULL, NULL, NONE, node_matrices, FALSE, &marker, 1))
					{
						vector_from_points3d(&render.camera.position, &marker.matrix.position, &offset_vector);
						normalize3d(&offset_vector);
					}
					else
					{
						valid = FALSE;
					}
				}
				else
				{
					vector3d_from_euler_angles2d(&offset_vector, &light->radiosity.direction);
				}

				if (valid)
				{
					point_from_line3d(&render.camera.position, &offset_vector, 1023.875f, &marker.matrix.position);
					negate_vector3d(&offset_vector, &marker.matrix.forward);
					perpendicular3d(&marker.matrix.forward, &marker.matrix.up);
					normalize3d(&marker.matrix.up);

					lights_queue_lens_flare(light->lens_flare.index, &marker.matrix.position, &marker.matrix.forward,
						&marker.matrix.up, global_real_rgb_white, 1.0f);
				}
			}
		}

		sky_matrix = *global_identity4x3;
		sky_matrix.position.x = 0.99609375f*render.camera.position.x;
		sky_matrix.position.y = 0.99609375f*render.camera.position.y;
		sky_matrix.position.z = 0.99609375f*render.camera.position.z;
		sky_matrix.scale = 0.0009765625f;

		for (node_index = 0; node_index<model->nodes.count; node_index++)
		{
			matrix4x3_multiply(&sky_matrix, &node_matrices[node_index], &node_matrices[node_index]);
		}

		rasterizer_models_begin(TRUE);
		memset(&lighting, 0, sizeof(lighting));
		lighting.ambient_color = *global_real_rgb_white;
		render_model(sky->model.index, 0.0f, node_matrices, NULL, NULL, shader_values, &lighting, &render.camera.position, 0, NULL, 0, 0, 1);
		rasterizer_models_end();
	}

	return;
}
